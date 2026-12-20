#!/bin/sh
# tools/coverage_report.sh [--gate] <build-dir>      (ARCHITECTURE.md §15.5, TESTING.md §6)
# Per module of <build-dir>/ms_module_manifest.txt: runs the module's own test executable
# ms_<name>_tests with a profile of its own, merges it with llvm-profdata and measures the module's
# source roots with llvm-cov. Test code and doubles are outside the roots, so they never count.
# Pure modules (every layer but "adapter") are held to 90 % lines and 80 % branches with --gate;
# adapters are printed and never gated. A pure module without coverage data fails the gate.
# Regions between "// coverage-exclude: <reason>" and "// coverage-exclude-end" are left out of the
# figures; a marker without a reason, or without its end, is an error.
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
        res=$(awk -v roots="$abs" '
            BEGIN { n = split(roots, R, ","); }
            function inroots(f,   i) { for (i = 1; i < n; i++) if (index(f, R[i] "/") == 1) return 1; return 0 }
            function scan(f,   l, no, open, reason) {   # fills ex[f, line]
                no = 0; open = 0
                while ((getline l < f) > 0) {
                    no++
                    if (l ~ /\/\/ *coverage-exclude-end/) { if (!open) { err = f ":" no ": coverage-exclude-end without a start"; } open = 0; ex[f, no] = 1; continue }
                    if (l ~ /\/\/ *coverage-exclude/) {
                        reason = l; sub(/.*coverage-exclude:?/, "", reason); gsub(/[ \t]/, "", reason)
                        if (l !~ /coverage-exclude:/ || reason == "") err = f ":" no ": coverage-exclude needs a reason"
                        open = 1
                    }
                    if (open) ex[f, no] = 1
                }
                close(f)
                if (open) err = f ": coverage-exclude without coverage-exclude-end"
            }
            /^SF:/ { file = substr($0, 4); use = inroots(file); if (use) scan(file); next }
            !use { next }
            /^DA:/ { split(substr($0, 4), a, ","); if (!((file, a[1]) in ex)) { k = file SUBSEP a[1]; if (!(k in da) || a[2] + 0 > da[k]) da[k] = a[2] + 0 } next }
            /^BRDA:/ { split(substr($0, 6), b, ","); if (!((file, b[1]) in ex)) { k = file SUBSEP b[1] SUBSEP b[2] SUBSEP b[3]; t = (b[4] == "-") ? 0 : b[4] + 0; if (!(k in br) || t > br[k]) br[k] = t } next }
            END {
                if (err != "") { print "ERROR " err; exit }
                for (k in da) { lt++; if (da[k] > 0) lc++ }
                for (k in br) { bt++; if (br[k] > 0) bc++ }
                printf "%d %d %d %d\n", lt, lc, bt, bc
            }' "$out/$name.lcov")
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
