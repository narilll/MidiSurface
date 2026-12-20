#!/bin/sh
# tools/coverage_report.sh [--gate] <build-dir>      (ARCHITECTURE.md §15.5, TESTING.md §6)
# Per module of <build-dir>/ms_module_manifest.txt: runs the module's own test executable
# ms_<name>_tests with a profile of its own, merges it with llvm-profdata and measures the module's
# source roots with llvm-cov. Test code and doubles are outside the roots, so they never count.
# Pure modules (every layer but "adapter") are held to 90 % lines and 80 % branches with --gate;
# adapters are printed and never gated. A pure module without coverage data fails the gate.
# Regions between "// coverage-exclude: <reason>" and "// coverage-exclude-end" are left out of the
# figures; a marker without a reason, or without its end, is an error.
# Needs python3 (JSON of llvm-cov export, which keeps every condition of a line apart).
# HTML reports are written to <build-dir>/coverage/html/<module>.
set -u
export LC_ALL=C # decimal point

gate=0
if [ "${1:-}" = "--gate" ]; then gate=1; shift; fi
build=${1:?usage: coverage_report.sh [--gate] <build-dir>}
manifest=$build/ms_module_manifest.txt
[ -f "$manifest" ] || { echo "coverage_report: $manifest not found" >&2; exit 2; }
src=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$build/CMakeCache.txt")
[ -d "$src" ] || { echo "coverage_report: source directory not found in $build/CMakeCache.txt" >&2; exit 2; }
build=$(cd "$build" && pwd -P)
src=$(cd "$src" && pwd -P)

# The tools that match the compiler: from the Xcode toolchain on Apple, else the PATH.
if command -v xcrun >/dev/null 2>&1; then
    llvm_cov=$(xcrun --find llvm-cov) && llvm_profdata=$(xcrun --find llvm-profdata) ||
        { echo "coverage_report: llvm-cov or llvm-profdata not found by xcrun" >&2; exit 2; }
else
    llvm_cov=$(command -v llvm-cov) && llvm_profdata=$(command -v llvm-profdata) ||
        { echo "coverage_report: llvm-cov or llvm-profdata not on the PATH" >&2; exit 2; }
fi

out=$build/coverage
rm -rf "$out"
mkdir -p "$out"

printf '%-18s %-9s %9s %9s  %s\n' module layer lines branches result
status=0
while read -r name layer _deps roots; do
    [ -n "$name" ] || continue
    gated=1; [ "$layer" = adapter ] && gated=0
    tag=$(if [ $gated = 1 ]; then echo PASS; else echo "not gated"; fi)
    bin=$(find "$build" -name "ms_${name}_tests" -type f -perm -u+x 2>/dev/null | head -n 1)
    fail=""
    lines="-"; branches="-"
    if [ -z "$bin" ]; then
        fail="no coverage data (no ms_${name}_tests built)"
    else
        LLVM_PROFILE_FILE="$out/$name.%p.profraw" "$bin" >"$out/$name.log" 2>&1 ||
            fail="tests failed, see $out/$name.log"
        # shellcheck disable=SC2046
        if [ -z "$fail" ]; then
            set -- "$out"/"$name".*.profraw
            if [ ! -f "$1" ]; then
                fail="no coverage data (the test run wrote no profile)"
            elif ! "$llvm_profdata" merge -sparse "$@" -o "$out/$name.profdata" 2>"$out/$name.err"; then
                fail="no coverage data (profile unreadable: $(head -n 1 "$out/$name.err"))"
            fi
        fi
    fi
    if [ -z "$fail" ]; then
        "$llvm_cov" export -format=lcov -instr-profile="$out/$name.profdata" "$bin" >"$out/$name.lcov" 2>"$out/$name.err" ||
            fail="no coverage data (llvm-cov: $(head -n 1 "$out/$name.err"))"
    fi
    if [ -z "$fail" ]; then
        # roots as absolute paths for the awk filter
        abs=$(echo "$roots" | tr ',' '\n' | while read -r r; do echo "$src/$r"; done | tr '\n' ',')
        "$llvm_cov" export -instr-profile="$out/$name.profdata" "$bin" >"$out/$name.json" 2>>"$out/$name.err"
        res=$(python3 -I - "$abs" "$out/$name.lcov" "$out/$name.json" <<'PY'
import json, re, sys
def die(m):
    print("ERROR " + m)
    sys.exit(0)
roots = [r for r in sys.argv[1].split(",") if r]
def inroots(f): return any(f.startswith(r + "/") for r in roots)
text = {}
skip = {}    # file -> lines left out of the figures (coverage-exclude regions)
noassert = {}  # file -> lines of assert(...) statements: their branches are not counted
def scan(f):
    if f in text: return
    lines = open(f, encoding="utf-8", errors="replace").read().split("\n")
    text[f] = lines
    ex, asr, is_open = set(), set(), False
    for n, l in enumerate(lines, 1):
        if re.search(r"//\s*coverage-exclude-end", l):
            if not is_open: die("%s:%d: coverage-exclude-end without a start" % (f, n))
            is_open = False; ex.add(n); continue
        if re.search(r"//\s*coverage-exclude", l):
            if not re.search(r"coverage-exclude:\s*\S", l): die("%s:%d: coverage-exclude needs a reason" % (f, n))
            is_open = True
        if is_open: ex.add(n)
    if is_open: die("%s: coverage-exclude without coverage-exclude-end" % f)
    # assert( ... ): from the line it starts on to the line whose parenthesis closes it
    src = "\n".join(lines)
    for m in re.finditer(r"(?<![A-Za-z0-9_])assert\s*\(", src):
        i, depth, q = m.end(), 1, None
        while i < len(src) and depth:
            c = src[i]
            if q:
                if c == "\\": i += 1
                elif c == q: q = None
            elif c in "\"'": q = c
            elif src.startswith("//", i): i = src.find("\n", i) - 1
            elif src.startswith("/*", i): i = src.find("*/", i) + 1
            elif c == "(": depth += 1
            elif c == ")": depth -= 1
            i += 1
        asr.update(range(src.count("\n", 0, m.start()) + 1, src.count("\n", 0, i) + 2))
    skip[f], noassert[f] = ex, asr
da = {}
f = None
for l in open(sys.argv[2]):
    l = l.rstrip("\n")
    if l.startswith("SF:"):
        f = l[3:]
        if inroots(f): scan(f)
    elif l.startswith("DA:") and f and inroots(f):
        n, c = l[3:].split(",")[:2]
        n = int(n)
        if n not in skip[f]: da[(f, n)] = max(da.get((f, n), 0), int(c))
br = {}
d = json.load(open(sys.argv[3]))["data"][0]
for fn in d["functions"]:
    seen = {}   # conditions of one line can share coordinates (macro expansions): number them
    for b in fn.get("branches", []):
        f = fn["filenames"][b[6]]
        if not inroots(f): continue
        scan(f)
        if b[0] in skip[f] or b[0] in noassert[f]: continue
        c = (f,) + tuple(b[:4]) + (b[8],)
        seen[c] = seen.get(c, 0) + 1
        k = c + (seen[c],)
        t, e = br.get(k, (0, 0))
        br[k] = (max(t, b[4]), max(e, b[5]))   # instantiations of one template count once
bt = 2 * len(br)
bc = sum((t > 0) + (e > 0) for t, e in br.values())
print(len(da), sum(1 for c in da.values() if c > 0), bt, bc)
PY
)
        case $res in
            ERROR*) fail="${res#ERROR }" ;;
            *)
                set -- $res
                if [ "$1" -eq 0 ]; then
                    fail="no coverage data (no instrumented line under the module's source roots)"
                else
                    lines=$(awk -v c="$2" -v t="$1" 'BEGIN { printf "%.1f%%", 100 * c / t }')
                    if [ "$3" -eq 0 ]; then branches="n/a"; else branches=$(awk -v c="$4" -v t="$3" 'BEGIN { printf "%.1f%%", 100 * c / t }'); fi
                    if [ $gated = 1 ]; then
                        if [ $(( $2 * 100 )) -lt $(( $1 * 90 )) ]; then fail="FAIL lines below 90 %"; fi
                        if [ -z "$fail" ] && [ "$3" -gt 0 ] && [ $(( $4 * 100 )) -lt $(( $3 * 80 )) ]; then fail="FAIL branches below 80 %"; fi
                    fi
                fi
                ;;
        esac
        "$llvm_cov" show -format=html -output-dir="$out/html/$name" -instr-profile="$out/$name.profdata" "$bin" >/dev/null 2>&1 || true
    fi
    if [ -n "$fail" ]; then
        case $fail in FAIL*) ;; *) fail="FAIL $fail" ;; esac
        if [ $gated = 1 ]; then tag=$fail; status=1; else tag="not gated ($fail)"; fi
    fi
    printf '%-18s %-9s %9s %9s  %s\n' "$name" "$layer" "$lines" "$branches" "$tag"
done <"$manifest"

if [ $gate = 1 ] && [ $status != 0 ]; then
    echo "coverage_gate: a pure module is below its threshold or has no coverage data" >&2
    exit 1
fi
exit 0
