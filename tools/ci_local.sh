#!/bin/sh
# tools/ci_local.sh      (ARCHITECTURE.md §15.7, TESTING.md §11.2, §12)
# Runs on the Mac the macOS jobs of .github/workflows/ci.yml in the same order, with the same
# commands: macOS full (includes the Format job's format_check), ASan/UBSan, TSan, coverage, iOS
# simulator, Tools; then the Schema check. The Linux GCC and Windows MSVC jobs run in CI only.
# A step whose toolchain is absent is SKIPPED loudly and listed in the summary; it never passes
# silently. MS_CI_REQUIRE_ALL=1 turns every skip into a failure (use it where full Xcode and Node.js
# are installed, e.g. before the owner's G1 run).
# Needs ruby (workflow check), python3 (coverage_gate) and Node.js (schema check).
set -u
cd "$(dirname "$0")/.." || exit 2
skipped=""

step() { printf '\n=== %s ===\n' "$*"; }
skip() {
    printf 'SKIPPED %s: %s\n' "$1" "$2"
    skipped="$skipped\n  $1: $2"
}

preset() { # configure, build, test
    step "$1"
    cmake --preset "$1" && cmake --build --preset "$1" && ctest --preset "$1" || exit 1
}

step "workflow files"
if command -v ruby >/dev/null 2>&1; then
    ruby tools/check_workflows.rb . .github/workflows || exit 1
else
    skip "workflow files" "ruby not found"
fi

for p in macos-debug macos-asan macos-tsan macos-coverage; do preset "$p"; done

step ios-sim
if xcodebuild -version >/dev/null 2>&1; then
    cmake --preset ios-sim && cmake --build --preset ios-sim -- -sdk iphonesimulator || exit 1
else
    skip ios-sim "full Xcode not installed (xcodebuild unavailable); the CI job and the owner run it"
fi

step "Tools (macos-release)"
cmake --preset macos-release && cmake --build --preset macos-release || exit 1

step "Schema check"
if command -v npx >/dev/null 2>&1; then
    tmp=$(mktemp -d) || exit 1
    for f in docs/examples/*.midisurface; do cp "$f" "$tmp/$(basename "$f" .midisurface).json"; done
    npx --yes ajv-cli@5.0.0 validate --spec=draft2020 -s docs/schema/project.schema.json -d "$tmp/*.json"
    rc=$?
    rm -rf "$tmp"
    [ $rc -eq 0 ] || exit 1
else
    skip "Schema check" "npx (Node.js) not found"
fi

printf '\n=== ci_local: done ===\n'
if [ -n "$skipped" ]; then
    printf 'Skipped (not run here):%b\n' "$skipped"
    [ "${MS_CI_REQUIRE_ALL:-0}" = 1 ] && { echo "MS_CI_REQUIRE_ALL=1: skips are failures"; exit 1; }
fi
exit 0
