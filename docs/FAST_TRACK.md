# Fast track

In force from 2026-12-21 until the owner ends it. While it is in force, work packages follow this
document instead of AGENTS.md §2 steps 3 to 8. Everything else in the documents still holds.

## Ground rules

- Work is split into work packages (WP). Each has its own branch `fast/wp-NN-<slug>` and its own
  git worktree under `.worktrees/`; `stage-0` is the integration branch.
- Each package writes only in the directories it owns. Shared files (`docs/`, `cmake/`, the root
  `CMakeLists.txt`, `tests/architecture/`, `tests/CMakeLists.txt`) belong to the integrator.
- Code and its unit tests are written together, in the same commit, not red-then-green per task.
- Only the `macos-debug` preset is built and tested per package; the other presets and compilers
  are not run until the end.
- clang-tidy is off (`-DMS_CLANG_TIDY=OFF`); warnings as errors stay on.
- Tests that cannot pass yet are tagged `[.pending]` so they are skipped, not deleted.
- One integration pass at the end merges the packages, runs the full pre-commit check
  (TESTING.md §11.2) once, then one review and verification pass.
- CI jobs for Linux GCC, Windows MSVC and macOS coverage are informational
  (`continue-on-error`); the targets are iOS and iPadOS.
- A package that needs a change outside its directories lists it in its report instead of making it.

## Departures

(Filled in the evening.)

## Debts

(Filled in the evening.)
