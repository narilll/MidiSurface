#!/bin/sh
# tools/coverage_report.sh [--gate] <build-dir>      (ARCHITECTURE.md §15.5, TESTING.md §6)
# Per module of <build-dir>/ms_module_manifest.txt: runs the module's own test executable
# ms_<name>_tests with a profile of its own, merges it with llvm-profdata and measures the module's
# source roots with llvm-cov. Test code and doubles are outside the roots, so they never count.
# Pure modules (every layer but "adapter" and "composition") are held to 90 % lines and 80 % branches
# with --gate; adapters and the composition layer (app) are printed and never gated. A pure module without coverage data fails the gate.
# Regions between "// coverage-exclude: <reason>" and "// coverage-exclude-end" are left out of the
# figures; a marker without a reason, or without its end, is an error.
# The module's static library is handed to llvm-cov as a second object, so a source file that no test
# references (the linker drops it from the executable) still shows up, at 0 %.
# Branches of an assert(...) statement are not counted (TESTING.md §6); a statement whose end cannot
# be found fails the report. Branch sides llvm-cov show marks "Folded" in every view are not counted
# either (TESTING.md §6). A "total" row sums the pure modules and is never gated.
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

command -v python3 >/dev/null 2>&1 || { echo "coverage_report: python3 not found" >&2; exit 2; }

out=$build/coverage
rm -rf "$out"
mkdir -p "$out"

printf '%-18s %-9s %9s %9s  %s\n' module layer lines branches result
status=0; measured=0; tl=0; tc=0; tbt=0; tbc=0
while read -r name layer _deps roots; do
    [ -n "$name" ] || continue
    case $layer in adapter|composition) gated=0 ;; *) gated=1 ;; esac
    tag=$(if [ $gated = 1 ]; then echo PASS; else echo "not gated"; fi)
    # not under <build>/tests: the CMake fixture builds there declare modules of the same names
    bin=$(find "$build" -path "$build/tests" -prune -o -name "ms_${name}_tests" -type f -perm -u+x -print 2>/dev/null | head -n 1)
    lib=$(find "$build" -path "$build/tests" -prune -o -name "libms_${name}.a" -type f -print 2>/dev/null | head -n 1)
    fail=""
    lines="-"; branches="-"
    if [ -z "$bin" ]; then
        fail="no coverage data (no ms_${name}_tests built)"
    elif [ -z "$lib" ]; then
        fail="no coverage data (no libms_${name}.a built)"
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
        "$llvm_cov" export -format=lcov -instr-profile="$out/$name.profdata" "$bin" -object "$lib" >"$out/$name.lcov" 2>"$out/$name.err" ||
            fail="no coverage data (llvm-cov: $(head -n 1 "$out/$name.err"))"
    fi
    if [ -z "$fail" ]; then
        # roots as absolute paths for the awk filter
        abs=$(echo "$roots" | tr ',' '\n' | while read -r r; do echo "$src/$r"; done | tr '\n' ',')
        "$llvm_cov" export -instr-profile="$out/$name.profdata" "$bin" -object "$lib" >"$out/$name.json" 2>>"$out/$name.err" ||
            fail="no coverage data (llvm-cov export failed)"
    fi
    if [ -z "$fail" ]; then
        # The text view is the only output that marks a branch side "Folded" (no counter: the
        # compiler decided it, e.g. a constant condition or a defaulted operator==); export shows 0.
        set --
        for r in $(echo "$roots" | tr ',' ' '); do [ -e "$src/$r" ] && set -- "$@" "$src/$r"; done
        "$llvm_cov" show -format=text -show-branches=count -output-dir="$out/$name.show" -instr-profile="$out/$name.profdata" "$bin" -object "$lib" "$@" >/dev/null 2>>"$out/$name.err" ||
            fail="no coverage data (llvm-cov show failed)"
    fi
    if [ -z "$fail" ]; then
        res=$(python3 -I - "$abs" "$out/$name.lcov" "$out/$name.json" "$out/$name.show" <<'PY'
import bisect, json, re, sys
def die(m):
    print("ERROR " + m)
    sys.exit(0)
roots = [r for r in sys.argv[1].split(",") if r]
folds = {}  # file -> ({(line, col): (true side folded, false side folded)}, branch lines seen)
def folded(f):
    # llvm-cov show prints a branch once per view (merged and per instantiation); a side counts as
    # folded only if every view marks it so, so a side that is live in one instantiation stays.
    if f not in folds:
        res, n = {}, 0
        try:
            view = open(sys.argv[4] + "/coverage" + f + ".txt", encoding="utf-8", errors="replace")
        except OSError:
            die("%s: no llvm-cov show text, cannot tell folded branch sides" % f)
        for l in view:
            m = re.match(r"[ |]*Branch \((\d+):(\d+)\): \[(.*)\]\s*$", l)
            if not m: continue
            n += 1
            sides = ["Folded", "Folded"] if m.group(3).startswith("Folded - Ignored") else m.group(3).split(", ")
            if len(sides) != 2: die("%s: unexpected llvm-cov branch line: %s" % (f, l.strip()))
            k = (int(m.group(1)), int(m.group(2)))
            t, e = res.get(k, (True, True))
            res[k] = (t and sides[0] == "Folded", e and sides[1] == "Folded")
        folds[f] = (res, n)
    return folds[f]
def inroots(f): return any(f.startswith(r + "/") for r in roots)
text = {}
skip = {}    # file -> lines left out of the figures (coverage-exclude regions)
noassert = {}  # file -> lines of assert(...) statements: their branches are not counted
def mask(t):
    # same length and line structure, with comments, string and character literals blanked
    o, i, n = list(t), 0, len(t)
    def blank(a, b):
        for k in range(a, min(b, n)):
            if o[k] != "\n": o[k] = " "
    while i < n:
        c = t[i]
        if t.startswith("//", i):
            j = t.find("\n", i); j = n if j < 0 else j
            blank(i, j); i = j
        elif t.startswith("/*", i):
            j = t.find("*/", i + 2); j = n if j < 0 else j + 2
            blank(i, j); i = j
        elif c == '"':
            j = i + 1
            m = re.search(r"(?<![A-Za-z0-9_])(?:u8|u|U|L)?R$", t[max(0, i - 4):i])
            if m:   # raw string R"delim( ... )delim"
                p = t.find("(", i)
                end = t.find(")" + t[i + 1:p] + '"', p) if p > 0 else -1
                j = n if end < 0 else end + len(t[i + 1:p]) + 2
            else:
                while j < n and t[j] != '"' and t[j] != "\n":
                    j += 2 if t[j] == "\\" else 1
                j += 1
            blank(i, j); i = j
        elif c == "'":
            k = i
            while k > 0 and re.match(r"[0-9A-Za-z_'.]", t[k - 1]): k -= 1
            if k < i and t[k].isdigit():   # digit separator inside a number
                i += 1
                continue
            j = i + 1
            while j < n and t[j] != "'" and t[j] != "\n":
                j += 2 if t[j] == "\\" else 1
            j += 1
            blank(i, j); i = j
        else:
            i += 1
    return "".join(o)
def scan(f):
    if f in text: return
    lines = open(f, encoding="utf-8", errors="replace").read().split("\n")
    text[f] = lines
    ex, asr, is_open = set(), [], False
    for n, l in enumerate(lines, 1):
        if re.search(r"//\s*coverage-exclude-end", l):
            if not is_open: die("%s:%d: coverage-exclude-end without a start" % (f, n))
            is_open = False; ex.add(n); continue
        if re.search(r"//\s*coverage-exclude", l):
            if not re.search(r"coverage-exclude:\s*\S", l): die("%s:%d: coverage-exclude needs a reason" % (f, n))
            is_open = True
        if is_open: ex.add(n)
    if is_open: die("%s: coverage-exclude without coverage-exclude-end" % f)
    # assert( ... ): the span from "assert" to its closing parenthesis, found on the source with
    # comments, string and character literals (raw ones too) blanked out; digit separators are no quotes.
    src = "\n".join(lines)
    masked = mask(src)
    starts = [0]
    for l in lines[:-1]: starts.append(starts[-1] + len(l) + 1)
    def pos(i):
        n = bisect.bisect_right(starts, i) - 1
        return (n + 1, i - starts[n] + 1)
    for m in re.finditer(r"(?<![A-Za-z0-9_])assert\s*\(", masked):
        i, depth, braces = m.end(), 1, 0
        while i < len(masked) and depth:
            c = masked[i]
            if c == "(": depth += 1
            elif c == ")": depth -= 1
            elif c == "{": braces += 1
            elif c == "}": braces -= 1
            elif c == ";" and braces == 0: break
            i += 1
        if depth: die("%s:%d: assert( without its closing parenthesis" % (f, pos(m.start())[0]))
        asr.append((pos(m.start()), pos(i - 1)))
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
        if b[0] in skip[f] or any(a <= (b[0], b[1]) <= e for a, e in noassert[f]): continue
        c = (f,) + tuple(b[:4]) + (b[8],)
        seen[c] = seen.get(c, 0) + 1
        k = c + (seen[c],)
        t, e = br.get(k, (0, 0))
        br[k] = (max(t, b[4]), max(e, b[5]))   # instantiations of one template count once
bt = bc = 0
for k, (t, e) in br.items():
    res, n = folded(k[0])
    if n == 0: die("%s: llvm-cov show printed no branch, cannot tell folded branch sides" % k[0])
    ft, fe = res.get((k[1], k[2]), (False, False))
    if not ft: bt += 1; bc += t > 0   # a folded side cannot run in this build: not counted
    if not fe: bt += 1; bc += e > 0
print(len(da), sum(1 for c in da.values() if c > 0), bt, bc)
PY
)
        case $res in
            "") fail="no coverage data (the measurement failed, see $out/$name.err)" ;;
            ERROR*) fail="${res#ERROR }" ;;
            *)
                set -- $res
                if [ "$1" -eq 0 ]; then
                    fail="no coverage data (no instrumented line under the module's source roots)"
                else
                    lines=$(awk -v c="$2" -v t="$1" 'BEGIN { printf "%.1f%%", int(1000 * c / t) / 10 }')
                    if [ "$3" -eq 0 ]; then branches="n/a"; else branches=$(awk -v c="$4" -v t="$3" 'BEGIN { printf "%.1f%%", int(1000 * c / t) / 10 }'); fi
                    if [ $gated = 1 ]; then tl=$((tl + $1)); tc=$((tc + $2)); tbt=$((tbt + $3)); tbc=$((tbc + $4)); fi
                    if [ $gated = 1 ]; then
                        if [ $(( $2 * 100 )) -lt $(( $1 * 90 )) ]; then fail="FAIL lines below 90 %"; fi
                        if [ -z "$fail" ] && [ "$3" -gt 0 ] && [ $(( $4 * 100 )) -lt $(( $3 * 80 )) ]; then fail="FAIL branches below 80 %"; fi
                    fi
                fi
                ;;
        esac
        "$llvm_cov" show -format=html -output-dir="$out/html/$name" -instr-profile="$out/$name.profdata" "$bin" -object "$lib" >/dev/null 2>&1 || true
    fi
    if [ -n "$fail" ]; then
        case $fail in FAIL*) ;; *) fail="FAIL $fail" ;; esac
        if [ $gated = 1 ]; then tag=$fail; status=1; else tag="not gated ($fail)"; fi
    fi
    [ $gated = 1 ] && measured=$((measured + 1))
    printf '%-18s %-9s %9s %9s  %s\n' "$name" "$layer" "$lines" "$branches" "$tag"
done <"$manifest"
# aggregate of the pure modules: reported, never gated (TESTING.md §6)
if [ "$tl" -gt 0 ]; then
    tlp=$(awk -v c="$tc" -v t="$tl" 'BEGIN { printf "%.1f%%", int(1000 * c / t) / 10 }')
    tbp=n/a; [ "$tbt" -gt 0 ] && tbp=$(awk -v c="$tbc" -v t="$tbt" 'BEGIN { printf "%.1f%%", int(1000 * c / t) / 10 }')
    printf '%-18s %-9s %9s %9s  %s\n' total pure "$tlp" "$tbp" "not gated"
fi
if [ $gate = 1 ] && [ $measured = 0 ]; then
    echo "coverage_gate: the manifest lists no pure module" >&2
    status=1
fi

if [ $gate = 1 ] && [ $status != 0 ]; then
    echo "coverage_gate: a pure module is below its threshold or has no coverage data" >&2
    exit 1
fi
exit 0
