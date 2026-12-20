# MidiSurface — Backlog

| | |
|---|---|
| Purpose | The implementation backlog. Every task of Stage 0 (proof of concept) and Stage 1 (MVP) is a complete work order for one coding-agent session: scope, module, dependencies, requirements, specification to read, tests written first, measurable acceptance criteria and who verifies them. Stage 2 (V1) is planned as epics with stories, Stage 3 (Future) as epics with goals. |
| Status | Draft 1 |
| Owns | Epic ids `E-NN`, task ids `T-NNN`, story ids `E-NN.n`, task states |
| Related documents | `ROADMAP.md` (stages, milestones, gate decision points, maintenance rules), `PRD.md` (requirements `REQ-*`), `ARCHITECTURE.md` (modules, ports, presets, ADRs), `DATA_MODEL.md`, `MIDI_SPEC.md`, `UI_UX_SPEC.md`, `DESIGN_SYSTEM.md`, `PLATFORM_SUPPORT.md`, `TESTING.md` (test kinds, commands, gate procedures, device scenarios `DT-NN`, release acceptance), `RISKS.md` |

---

## How to read a task

Each task is a block `### T-NNN — Title` with these fields, in this order:

| Field | Meaning |
|---|---|
| **Stage** | 0 or 1. Stages 2 and 3 have no task blocks yet. |
| **Epic** | The epic the task belongs to. |
| **Module** | The one module the task changes: `ms_<name>` (ARCHITECTURE.md §6.1), `` `app` `` (composition root), `build` (CMake, CI, tooling including `gate_bench` and `midi_peer`, cross-module test executables) or `docs`. A port's test double and a registration line in another module belong to the task; any other change in a second module is a separate task. |
| **Depends on** | Tasks that must be `done` first. Only lower numbers, so file order is a valid build order. |
| **Requirements** | `PRD.md` requirements the task implements or enforces. |
| **Spec** | Sections to read before starting. They are the design; the task does not restate them. |
| **Scope** | What to build, with the type and file names of the architecture, and what is out of scope. |
| **Tests first** | Tests to write and see fail before any production code. Vector ids (`ENC-`, `DEC-`, `ASM-`, `VAL-`, `CTL-`, `FB-`, `LRN-`, `RT-`) come from MIDI_SPEC.md, validation codes from DATA_MODEL.md §11.2, rule ids (`UX-<AREA>-NN`) from UI_UX_SPEC.md, notice codes from UI_UX_SPEC.md §11.6. Test kinds, tags and labels follow TESTING.md. `docs` tasks state their check instead. |
| **Acceptance criteria** | Yes/no checks. All are required. |
| **Verified by** | `agent` with the commands, `human on device` with the gate or device scenario `DT-NN` of TESTING.md, or both with the split stated. |

**Command abbreviations** (presets of ARCHITECTURE.md §15.4, commands of TESTING.md section "Commands"):

| Short form | Command |
|---|---|
| module tests of `<m>` | `cmake --build --preset macos-debug && ctest --preset macos-debug -R '^<m>\.'` |
| label run `<l>` | `ctest --preset macos-debug -L <l>`; labels `unit`, `contract`, `stress`, `integration`, `adapter`, `snapshot`, `golden`, `architecture` |
| stress under TSan of `<m>` | `cmake --build --preset macos-tsan && ctest --preset macos-tsan -R '^<m>\.' -L stress` |
| core builds | `ctest --preset core-linux-gcc` (CI job Linux GCC) and `ctest --preset core-windows-msvc` (CI job Windows MSVC) |

**Order of Stage 1.** Stage 1 epic sections appear in milestone order (M1 to M5, ROADMAP.md), not in id order, and an epic section may hold tasks of several modules. The lowest-numbered open task therefore always advances the current milestone.

---

## Definition of done

Applies to every task; tasks do not repeat it.

1. The tests named in **Tests first** were written before the production code, were seen failing for the stated reason, and pass.
2. Every agent-verified acceptance criterion is met; the change description quotes the command output.
3. `ctest --preset macos-coverage` passes `coverage_gate`: every pure module ≥ 90 % lines and ≥ 80 % branches (adapters are reported, not gated).
4. `ctest --preset macos-asan` and `ctest --preset macos-tsan` pass with no sanitizer report.
5. `format_check`, `colour_literal_check` and clang-tidy report nothing; the build has no warnings (warnings are errors).
6. `ctest --preset macos-debug -L architecture` passes.
7. CI is green on every job, including Linux GCC and Windows MSVC for pure modules.
8. Documents are updated in the same change when behaviour, an interface or a name changed; a new port adds its line to `tests/architecture/ports.txt`.
9. The change contains nothing outside the task's scope: no unrelated edits, no dead or commented-out code, no new dependency.

## Human-verified criteria

- A criterion verified by "human on device" is marked done only by the person who ran it, in the result file under `docs/gates/` (`Gn-YYYY-MM-DD.md`) or `docs/device-tests/` (`YYYY-MM-DD-<device>.md`), using the templates of TESTING.md.
- An agent never writes a measurement, a verdict or a PASS. It may create the result file from its template, fill the commit, preset and build fields, and copy a recorded verdict into `ARCHITECTURE.md` §16.0 or `PLATFORM_SUPPORT.md` after the human has written it.
- A task verified by both is `done` when both parts pass. Its dependants may start when its agent criteria pass (state `awaiting human`), except dependants of a "Run gate Gn" task, which wait until that task is `done`.

## Picking the next task

An agent takes the lowest-numbered task in state `todo` whose dependencies are all `done` (or `awaiting human` where the rule above allows it). For a human-only task the agent prepares the result file, sets the state to `awaiting human` and moves on. Task states are defined in ROADMAP.md (backlog maintenance).

## Status register

Tasks not listed are `todo`. Agents add or update a row when a task changes state; rows are never deleted.

| Task | State | Date | Note |
|---|---|---|---|

---

# Stage 0 — Foundation and proof of concept

Stage 0 code in production modules is production code: it is kept and meets every rule above. Only the synthetic surface and the measurement code inside `tools/gate_bench` and `tools/midi_peer` are tooling.

## E-01 — Repository, build and quality foundation

**Goal:** the repository builds, tests and checks itself on three compilers from the first commit, and gate G1 is measured. **Exit condition:** T-009 is `done`.

### T-001 — Root build, presets and pinned dependencies
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** —
**Requirements:** REQ-DEV-001, REQ-DEV-002, REQ-DEV-004, REQ-DEV-006, REQ-DEV-007, REQ-DEV-011, REQ-ARCH-019, REQ-ARCH-024
**Spec:** ARCHITECTURE.md §3.1, §15.0, §15.1, §15.4, ADR-07, ADR-18; PLATFORM_SUPPORT.md §2
**Scope:** Root `CMakeLists.txt` (C++20, extensions off, option `MS_CORE_ONLY`), `CMakePresets.json` with exactly the nine presets of §15.4 (`ios-device` takes the signing team from an uncommitted `CMakeUserPresets.json`), `.gitignore`. Git submodules in `external/`: JUCE at a 9.0.x release tag, Catch2 v3 and nlohmann/json at release tags; each licence is read before adding, and `external/README.md` lists dependency, tag and licence. One smoke test in `tests/smoke`. Out of scope: modules, adapters, `app`, CI.
**Tests first:** `Toolchain compiles C++20` (`static_assert(__cplusplus >= 202002L)` and a runtime use of `std::span`), registered before the presets exist so the first configure fails.
**Acceptance criteria:**
- AC1 After `git submodule update --init`, `cmake --preset macos-debug && cmake --build --preset macos-debug && ctest --preset macos-debug` exits 0 with the network disabled.
- AC2 `git submodule status` lists exactly three submodules, each at a release tag.
- AC3 `cmake --list-presets` lists exactly the nine presets of §15.4.
- AC4 `external/README.md` names the three dependencies with tag and licence.
**Verified by:** agent — commands of AC1 to AC4.

### T-002 — Module helper, dependency matrix and test registration
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** T-001
**Requirements:** REQ-ARCH-002, REQ-ARCH-005, REQ-QUAL-016, REQ-QUAL-018, REQ-QUAL-022, REQ-QUAL-001
**Spec:** ARCHITECTURE.md §5 (introduction), §6.1–§6.3, §15.2, §15.4, §15.6; TESTING.md (test kinds, commands)
**Scope:** `cmake/ModuleMatrix.cmake` with all 19 rows of §6.1 in layer order; `cmake/MsModule.cmake` with `ms_add_module` doing everything §6.3 lists (warnings of §15.2, sanitizer and coverage flags per preset, `ms_<name>_tests`, `ms_<name>_doubles`, `catch_discover_tests(... TEST_PREFIX "<name>.")`, CTest labels from Catch2 tags, manifest `ms_module_manifest.txt`). Incremental build-up: modules are added in matrix order and a matrix dependency is linked when its target already exists, so later tasks need no change here; a dependency outside the matrix row is a configure error. `adapters/` and `app/` are skipped when `MS_CORE_ONLY=ON`. Each module's `README.md` states its one responsibility (checked by AR-10 in T-004). Out of scope: the architecture test.
**Tests first:** CTest tests that configure fixture trees in `tests/cmake/fixtures/`: `module_not_in_matrix` and `objcxx_in_pure_module` and `third_party_in_pure_module` (each must fail), `warning_is_error` (a `-Wconversion` violation fails the build), `manifest_written`, `test_prefix` (`ctest -N` lists `fixture.` names).
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -R '^cmake\.'` runs the six fixture tests and all pass.
- AC2 The manifest has one line per module with module, layer, allowed dependencies and source roots.
- AC3 `cmake --preset core-linux-gcc` configures on the Mac without reading `adapters/` or `app/` (configure log).
**Verified by:** agent — AC1 to AC3.

### T-003 — Result, Error and ValidationIssue
**Stage:** 0
**Epic:** E-01
**Module:** `ms_foundation`
**Depends on:** T-002
**Requirements:** REQ-QUAL-015, REQ-ARCH-001
**Spec:** ARCHITECTURE.md §5.1, §11, ADR-15; DATA_MODEL.md §11.1
**Scope:** Creates `modules/foundation`. `Result<T, E = Error>` (`ok`, `value`, `error`, `map`, `andThen`, `Result<void>`, `[[nodiscard]]`), `Error{category, code, message, path, issues}`, `ErrorCategory`, `ValidationIssue`, `IssueSeverity`, `hasErrors`. No exceptions. Out of scope: other foundation types.
**Tests first:** `Result holds a value`, `Result holds an error`, `map transforms only values`, `andThen stops at the first error`, `Result of void succeeds and fails`, `Error keeps issues in order`, `hasErrors ignores warnings`; compile-fail fixture `discarded_result` (`WILL_FAIL`).
**Acceptance criteria:**
- AC1 Module tests of `foundation` pass.
- AC2 `ctest --preset macos-debug -R discarded_result` passes (the fixture fails to compile).
**Verified by:** agent — AC1, AC2.

### T-004 — Architecture test with self-test fixtures
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** T-003
**Requirements:** REQ-QUAL-009, REQ-ARCH-001, REQ-ARCH-002, REQ-ARCH-003, REQ-ARCH-008, REQ-ARCH-020, REQ-ARCH-022, REQ-ARCH-023, REQ-QUAL-005, REQ-QUAL-013, REQ-QUAL-018, REQ-QUAL-020
**Spec:** ARCHITECTURE.md §6.1, §6.2, §6.4, §7.1, §7.2; TESTING.md (architecture tests)
**Scope:** `tests/architecture/` builds `tests_architecture` (label `architecture`), built in every preset including the core-only ones. It reads `ms_module_manifest.txt` and implements AR-1 to AR-10. AR-9 reads port names from `tests/architecture/ports.txt` (one per line, mirroring §7.2; starts empty; each task that adds a port adds its line). Fixtures in `tests/architecture/fixtures/`: one tree per rule with exactly one violation, plus one clean tree.
**Tests first:** one case per rule on its fixture (`AR-1 reports an include outside the matrix row` … `AR-10 reports a module without tests`), each asserting file, line and rule id in the message; `Clean fixture passes every rule`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L architecture` passes on the repository.
- AC2 All 11 fixture cases pass, each message naming file, line and rule id.
- AC3 `core-linux-gcc` configures the `tests_architecture` target (configure log).
**Verified by:** agent — AC1 to AC3.

### T-005 — Formatter, linter and colour-literal check
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** T-003
**Requirements:** REQ-QUAL-014, REQ-QUAL-016, REQ-QUAL-017, REQ-UX-005, REQ-ARCH-016
**Spec:** ARCHITECTURE.md §15.3, ADR-16, ADR-17; DESIGN_SYSTEM.md §1, §15.3; TESTING.md (static checks)
**Scope:** `.clang-format`, `.clang-tidy` as §15.3 states (exclusions documented in the file); clang-tidy through `CMAKE_CXX_CLANG_TIDY` in `macos-debug`, `.mm` excluded; CTest test `format_check` (`clang-format --dry-run --Werror`); CTest test `colour_literal_check` (script in `tools/` rejecting hexadecimal colour literals and literal-built `juce::Colour` under `adapters/ui_juce/src`).
**Tests first:** `WILL_FAIL` fixture tests `format_violation`, `colour_literal`, `global_mutable` (clang-tidy reports `cppcoreguidelines-avoid-non-const-global-variables`).
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -R 'format_check|colour_literal_check'` passes.
- AC2 The three fixture tests pass.
- AC3 The verbose `macos-debug` build log shows clang-tidy running on `ms_foundation` sources.
**Verified by:** agent — AC1 to AC3.

### T-006 — Coverage report and coverage gate
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** T-003
**Requirements:** REQ-QUAL-002, REQ-QUAL-003, REQ-QUAL-004
**Spec:** ARCHITECTURE.md §15.5; TESTING.md (coverage policy)
**Scope:** `tools/coverage_report.sh` (`llvm-profdata` merge, `llvm-cov` report per module, test sources and doubles excluded, exclusion rule of TESTING.md) and CTest test `coverage_gate` in `macos-coverage`. The preset builds every macOS module; the gate fails when a pure module is below 90 % lines or 80 % branches and prints adapter coverage without gating it.
**Tests first:** fixture module `tests/cmake/fixtures/undercovered` with an untested branch and a `WILL_FAIL` gate test.
**Acceptance criteria:**
- AC1 `cmake --preset macos-coverage && cmake --build --preset macos-coverage && ctest --preset macos-coverage` exits 0 and prints line and branch percentages for `foundation`.
- AC2 The undercovered fixture makes the gate fail.
- AC3 Adapter rows are printed and marked as not gated.
**Verified by:** agent — AC1 to AC3.

### T-007 — Continuous integration workflows
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** T-004, T-005, T-006
**Requirements:** REQ-QUAL-010, REQ-QUAL-012, REQ-QUAL-022, REQ-DATA-020
**Spec:** ARCHITECTURE.md §15.7; TESTING.md (continuous integration, schema check of the example files); DATA_MODEL.md §13.2
**Scope:** `.github/workflows/` with the jobs of §15.7 (macOS full, ASan/UBSan, TSan, coverage, iOS simulator build, Linux GCC, Windows MSVC, Format, Tools) and the "Schema check" job running the copy-to-`.json` check of DATA_MODEL.md §13.2 with `ajv-cli@5.0.0`, pinned by exact version in the workflow and not vendored (ADR-07). Submodules are checked out; nothing else is downloaded except `ajv-cli`. The Tools job builds the tool targets that exist (from E-03 on). `tools/ci_local.sh` runs the macOS presets locally in the same order. Needs the repository host decided by the owner (RISKS.md §6 question 5).
**Tests first:** `tools/ci_local.sh` written and run locally first; it is the check of the workflow content.
**Acceptance criteria:**
- AC1 On a pushed branch every job succeeds (`gh run view <id> --exit-status` exits 0).
- AC2 On a throwaway branch a GCC-only warning fails the Linux job and an invalid example fails the Schema check job; both run ids are quoted.
- AC3 `tools/ci_local.sh` exits 0 on the Mac.
**Verified by:** agent — AC1 to AC3.

### T-008 — Application target skeleton for macOS and iOS
**Stage:** 0
**Epic:** E-01
**Module:** `app`
**Depends on:** T-003
**Requirements:** REQ-DEV-002, REQ-DEV-003, REQ-PLAT-001, REQ-PLAT-002, REQ-ARCH-019
**Spec:** ARCHITECTURE.md §5.19, §15.0, §15.4, ADR-16, ADR-19; PLATFORM_SUPPORT.md §2; TESTING.md (gate procedure G1)
**Scope:** `app/` with JUCE GUI target `MidiSurface` (one fixed bundle identifier), `MidiSurfaceApplication` and an empty `CompositionRoot` opening one main window; deployment targets iPadOS/iOS 16 and macOS 12 (ADR-19, provisional); all iPad orientations. `tests/integration/` builds `tests_integration` with its first case. Out of scope: usage descriptions and capabilities (E-05), any feature.
**Tests first:** `CompositionRoot constructs and shuts down cleanly` (label `integration`).
**Acceptance criteria:**
- AC1 `cmake --build --preset macos-debug` builds `MidiSurface.app`; `ctest --preset macos-debug -L integration` passes.
- AC2 `cmake --preset ios-sim && cmake --build --preset ios-sim` exits 0.
- AC3 `xcrun simctl install booted <app>` and `xcrun simctl launch booted <bundle id>` start the app and it still runs 10 s later.
**Verified by:** agent — AC1 to AC3; the device build is part of T-009.

### T-009 — Run gate G1 and record the result
**Stage:** 0
**Epic:** E-01
**Module:** docs
**Depends on:** T-007, T-008
**Requirements:** REQ-DEV-002, REQ-DEV-003, REQ-DEV-005, REQ-QUAL-012, REQ-PLAT-001, REQ-PLAT-002
**Spec:** TESTING.md (gate procedure G1, device scenario DT-01, gate record template); ARCHITECTURE.md §16.0, ADR-07
**Scope:** The owner runs G1 from a clean clone on the Mac and the iPad with a free Apple account. The agent first creates `docs/gates/G1-YYYY-MM-DD.md` from the template. Result recorded in: that file (measurements and verdict, by the human); `docs/device-tests/YYYY-MM-DD-ipad.md` (DT-01); afterwards, by the agent, the G1 row of ARCHITECTURE.md §16.0, the exact build commands in AGENTS.md section 7 and the dependency tags in ADR-07, copied from the record (TESTING.md §13.1 step 6).
**Tests first:** — (check: the record has every template field filled and a verdict).
**Acceptance criteria:**
- AC1 Every G1 step succeeds from a clean clone without the Xcode GUI, except the one-time trust of the developer profile (G1 pass rule).
- AC2 The Linux GCC and Windows MSVC jobs are green on the same commit.
- AC3 DT-01 is PASS and the profile expiry date is recorded.
- AC4 Record, §16.0 row, AGENTS.md section 7 and ADR-07 are updated in one commit.
**Verified by:** human on device — gate G1 and DT-01 (AC1 to AC3); agent — AC4 after the human has filled the record.

## E-02 — Core slices for the gates

**Goal:** the production foundation, the MIDI codec for the MVP message kinds, the lock-free value store and the routing ports with fakes and the JUCE backend exist and are tested, so that the gate tools measure production code. **Exit condition:** T-022 passes in CI.

### T-010 — Ids, geometry and signals
**Stage:** 0
**Epic:** E-02
**Module:** `ms_foundation`
**Depends on:** T-003
**Requirements:** REQ-ARCH-001, REQ-QUAL-014
**Spec:** ARCHITECTURE.md §5.1; DATA_MODEL.md §1 (id rule)
**Scope:** `Id<Tag>` (strong string id, comparison, hash), `Point`, `Size`, `Rect` (contains, intersects, union, inset), `clamp01`, `TimePoint`, `Signal` and `Connection` (RAII disconnect, main-thread only). Out of scope: Clock, Logger, queues.
**Tests first:** `Ids of different tags do not convert`, `Rect contains its edges as specified`, `Rect union and intersection`, `clamp01 clamps NaN to 0`, `Connection disconnects on destruction`, `Signal delivers in connection order`.
**Acceptance criteria:**
- AC1 Module tests of `foundation` pass.
- AC2 A compile-fail fixture assigning `Id<A>` to `Id<B>` fails to compile (`WILL_FAIL` test passes).
**Verified by:** agent — module tests of `foundation`.

### T-011 — Clock and Logger ports with doubles and contracts
**Stage:** 0
**Epic:** E-02
**Module:** `ms_foundation`
**Depends on:** T-004, T-010
**Requirements:** REQ-QUAL-005, REQ-QUAL-019, REQ-QUAL-020, REQ-ARCH-016
**Spec:** ARCHITECTURE.md §7.1–§7.3 (Clock, Logger); TESTING.md (contract tests, test doubles)
**Scope:** Ports `Clock` and `Logger` with `LogLevel`; `SteadyClock`; doubles `ManualClock`, `RecordingLogger` in `ms_foundation_doubles`; contract suites `tests/contract/ClockContract.h` and `tests/contract/LoggerContract.h` run against every implementation that exists (real Logger sinks join in E-21). Adds `Clock` and `Logger` to `tests/architecture/ports.txt`.
**Tests first:** `contract.Clock` (monotonic, non-decreasing over 10 000 reads), `contract.Logger` (accepts every level, never throws, concurrent calls from two threads are safe); `ManualClock advances only when told`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L contract` runs both suites against every implementation and passes.
- AC2 `ports.txt` lists `Clock` and `Logger`; the architecture test passes.
**Verified by:** agent — label run `contract`, label run `architecture`.

### T-012 — SPSC queue and snapshot slot
**Stage:** 0
**Epic:** E-02
**Module:** `ms_foundation`
**Depends on:** T-010
**Requirements:** REQ-ARCH-011, REQ-ARCH-012, REQ-QUAL-010
**Spec:** ARCHITECTURE.md §5.1, §9, §10; MIDI_SPEC.md §15.2; TESTING.md (concurrency testing)
**Scope:** `SpscQueue<T, N>` (fixed capacity, no allocation after construction, `tryPush` reports full) and `SnapshotSlot<T>` (`publish` on the main thread, wait-free `acquire` on any thread, `collect` frees retired snapshots on the main thread). Both `noexcept` on the hot path.
**Tests first:** unit: `tryPush fails when full and keeps order`, `acquire returns the last published snapshot`, `collect frees only unreferenced snapshots`; stress (tag `stress`): one producer and one consumer exchange 10⁷ items with checked order; publisher and 3 readers for 10 s with no torn read.
**Acceptance criteria:**
- AC1 Module tests of `foundation` pass.
- AC2 Stress under TSan of `foundation` passes with no report.
- AC3 An allocation-counting test hook shows zero allocations in `tryPush`, `tryPop` and `acquire`.
**Verified by:** agent — AC1 to AC3.

### T-013 — MIDI event model
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi`
**Depends on:** T-010
**Requirements:** REQ-MIDI-001, REQ-ARCH-007, REQ-ARCH-009, REQ-ARCH-010
**Spec:** MIDI_SPEC.md §2.1, §3; ARCHITECTURE.md §5.2, §14.2
**Scope:** Creates `modules/midi`. `MidiEvent`, `MessageKind`, `Channel` and the validating factories of MIDI_SPEC.md §3 for every message kind (MVP and V1 kinds are values only; their encoding comes later). Out of scope: encoding, decoding.
**Tests first:** one test per factory with valid and out-of-range input (`Channel 17 is rejected`, `cc number 128 is rejected`, `pitch bend value keeps 14 bits`), `MidiEvent carries its bit depth`.
**Acceptance criteria:**
- AC1 Module tests of `midi` pass.
- AC2 Every factory returns `Result` with `ErrorCategory::midi` on invalid input (tested).
**Verified by:** agent — module tests of `midi`.

### T-014 — Encoder for the MVP message kinds
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi`
**Depends on:** T-013
**Requirements:** REQ-MIDI-002, REQ-MIDI-004, REQ-MIDI-005, REQ-MIDI-006, REQ-MIDI-007, REQ-ARCH-009, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §4.1, §4.3, §4.5, §4.7–§4.9, §15.3 (`kEncodedBytesCapacity`); ARCHITECTURE.md §7.4 (`MidiCodec`)
**Scope:** `MidiCodec` interface, `Midi1Codec`, `MidiEncoder`, `EncodedBytes` (inline buffer of `kEncodedBytesCapacity`, no allocation) for note on/off, 7-bit cc, program change, channel pressure, pitch bend. Other kinds return `unsupported` until E-31.
**Tests first:** vectors ENC-01 to ENC-05, ENC-08 to ENC-10, ENC-16 to ENC-23 as table-driven tests; `V1 kinds report unsupported`.
**Acceptance criteria:**
- AC1 Module tests of `midi` pass with every listed vector.
- AC2 Encoding performs no allocation (allocation-counting hook).
**Verified by:** agent — module tests of `midi`.

### T-015 — Decoder with running status and real-time interleaving
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi`
**Depends on:** T-014
**Requirements:** REQ-MIDI-014, REQ-ARCH-009, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §4.2 (D1–D11), §4.12, §4.13
**Scope:** `MidiDecoder` (stateful per input, running status, interleaved real-time, discards malformed data per D1–D11, SysEx skipped until E-31). No allocation.
**Tests first:** vectors DEC-01, DEC-02 and DEC-05 to DEC-17; `decoder state is per instance`; fuzz-style test feeding 10⁶ random bytes without crash or allocation.
**Acceptance criteria:**
- AC1 Module tests of `midi` pass with every listed vector.
- AC2 The random-bytes test passes under `macos-asan`.
**Verified by:** agent — module tests of `midi`; `ctest --preset macos-asan -R '^midi\.'`.

### T-016 — Value store with touched flags
**Stage:** 0
**Epic:** E-02
**Module:** `ms_control_engine`
**Depends on:** T-012
**Requirements:** REQ-ARCH-012, REQ-ARCH-013, REQ-MAP-004, REQ-CTRL-017
**Spec:** ARCHITECTURE.md §5.9, §9.2, §9.3, §10; MIDI_SPEC.md §15.2
**Scope:** Creates `modules/control_engine`. `ValueStore` over a dense channel index fixed at construction (assigned later by `mapping::ChannelIndex`): atomic normalised values, touched flags, dirty flags, `ValueOrigin`; `set`, `get`, `setTouched`, `isTouched`, `drainDirty`. No allocation after construction. Out of scope: `Engine`.
**Tests first:** `set marks dirty once until drained`, `values are clamped to 0..1`, `origin is recorded`, `touched flag is per channel`; stress: 2 writer threads and one draining thread for 10 s, every final value observed.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
- AC2 Stress under TSan of `control_engine` passes.
**Verified by:** agent — AC1, AC2.

### T-017 — Endpoint directory and virtual endpoint ports
**Stage:** 0
**Epic:** E-02
**Module:** `ms_routing`
**Depends on:** T-011, T-013
**Requirements:** REQ-CONN-001, REQ-CONN-006, REQ-QUAL-005, REQ-QUAL-019, REQ-QUAL-020
**Spec:** ARCHITECTURE.md §5.8, §7.2, §7.3 (EndpointDirectory, VirtualEndpointHost), §7.4 (`EndpointListener`); MIDI_SPEC.md §12.2
**Scope:** Creates `modules/routing`. `EndpointRef`, `EndpointInfo`, ports `EndpointDirectory` and `VirtualEndpointHost`, doubles `FakeEndpointDirectory` and `FakeVirtualEndpointHost`, contract suites for both. Adds both to `ports.txt`.
**Tests first:** `contract.EndpointDirectory` (list is stable without changes, listener fires on add and remove, own virtual endpoints are flagged), `contract.VirtualEndpointHost` (created source appears in the directory, destination handler receives bytes, destruction removes them).
**Acceptance criteria:**
- AC1 Both contract suites pass against the fakes.
- AC2 `ports.txt` lists both ports; the architecture test passes.
**Verified by:** agent — label run `contract`; label run `architecture`.

### T-018 — MIDI sender and receiver ports
**Stage:** 0
**Epic:** E-02
**Module:** `ms_routing`
**Depends on:** T-017
**Requirements:** REQ-ARCH-009, REQ-ARCH-012, REQ-QUAL-005
**Spec:** ARCHITECTURE.md §7.3 (MidiSender, MidiReceiver), §7.4 (`RawMidiHandler`), §9.2
**Scope:** Ports `MidiSender` (`SendStatus`), `MidiReceiver`, interface `RawMidiHandler`, doubles `RecordingMidiSender`, `ScriptedMidiReceiver`, contract suites. Adds both to `ports.txt`.
**Tests first:** `contract.MidiSender` (send on an open handle returns `ok`, on a closed endpoint `endpointGone`, `send` is `noexcept`), `contract.MidiReceiver` (bytes arrive in order, no callback after `close` returns).
**Acceptance criteria:**
- AC1 Both contract suites pass against the doubles.
- AC2 `ports.txt` lists both ports; the architecture test passes.
**Verified by:** agent — label run `contract`; label run `architecture`.

### T-019 — Input pipeline
**Stage:** 0
**Epic:** E-02
**Module:** `ms_routing`
**Depends on:** T-015, T-018
**Requirements:** REQ-ARCH-009, REQ-ARCH-012, REQ-MIDI-014
**Spec:** ARCHITECTURE.md §5.8, §8 (b), §9.2; MIDI_SPEC.md §15.1–§15.3
**Scope:** `InputPipeline`: one per opened input, implements `RawMidiHandler`, decodes with its own `MidiDecoder`, stamps time and logical port, and delivers `RoutedMidiEvent` to a `RoutedMidiHandler`. No allocation, lock or UI call on the input thread.
**Tests first:** `bytes split across callbacks decode as one event`, `events carry the logical port`, `two pipelines keep separate running status`; allocation-counting test over 10 000 messages.
**Acceptance criteria:**
- AC1 Module tests of `routing` pass.
- AC2 Zero allocations on the input path (allocation hook).
**Verified by:** agent — module tests of `routing`.

### T-020 — JUCE backend: endpoints, hot-plug and virtual ports
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi_juce`
**Depends on:** T-017
**Requirements:** REQ-CONN-001, REQ-CONN-006, REQ-CONN-008, REQ-CONN-010, REQ-CONN-015, REQ-ARCH-019
**Spec:** ARCHITECTURE.md §5.16, §7.3; PLATFORM_SUPPORT.md (transport matrix); TESTING.md (adapter integration)
**Scope:** Creates `adapters/midi_juce`. `JuceMidiBackend` implementing `EndpointDirectory` (listing both directions across transports, change listener on device changes) and `VirtualEndpointHost` (macOS and iOS). Out of scope: sending and receiving.
**Tests first:** adapter tests (label `adapter`, macOS): `contract.EndpointDirectory` and `contract.VirtualEndpointHost` run against `JuceMidiBackend`; `own virtual source appears and disappears in the list`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter` passes.
- AC2 `cmake --build --preset ios-sim` builds the adapter.
**Verified by:** agent — AC1, AC2.

### T-021 — JUCE backend: sending and receiving
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi_juce`
**Depends on:** T-018, T-020
**Requirements:** REQ-CONN-002, REQ-CONN-008, REQ-ARCH-009, REQ-ARCH-012
**Spec:** ARCHITECTURE.md §5.16, §7.3, §9.1; MIDI_SPEC.md §13
**Scope:** `JuceMidiBackend` implements `MidiSender` and `MidiReceiver`: raw bytes only, no decoding; `send` reports `endpointGone` when the device vanished; receiver callbacks pass bytes straight to the `RawMidiHandler`.
**Tests first:** adapter tests: `contract.MidiSender` and `contract.MidiReceiver` against `JuceMidiBackend` through its own virtual ports.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter` passes.
- AC2 `ctest --preset macos-tsan -L adapter` passes with no report.
**Verified by:** agent — AC1, AC2.

### T-022 — Loopback soak through virtual ports
**Stage:** 0
**Epic:** E-02
**Module:** build
**Depends on:** T-016, T-019, T-021
**Requirements:** REQ-QUAL-006, REQ-NFR-005
**Spec:** TESTING.md (adapter integration, verification values, soak); MIDI_SPEC.md §15.3
**Scope:** Integration test in `tests_integration` (labels `integration`, `adapter`): `JuceMidiBackend` virtual source → virtual destination → `InputPipeline` → counter check, at 1,000 messages per second, CC on channel 16 encoding a counter modulo 16384. Duration 60 s in CI, configurable for device soak.
**Tests first:** the test itself, first run against a deliberately dropping fake to see it fail.
**Acceptance criteria:**
- AC1 60 s run: zero lost, zero reordered, zero duplicated messages.
- AC2 Passes in the macOS full and TSan CI jobs.
**Verified by:** agent — `ctest --preset macos-debug -L adapter -R loopback`; CI run id.

## E-03 — Rendering proof

**Goal:** production display lists, the generic control view and the renderer draw knobs, XY pads and meters, and gate G2 decides whether the JUCE rendering path is kept (ADR-01, ADR-19). **Exit condition:** T-033 is `done`.

### T-023 — Colour values, token ids and contrast
**Stage:** 0
**Epic:** E-03
**Module:** `ms_design`
**Depends on:** T-010
**Requirements:** REQ-UX-004, REQ-UX-005
**Spec:** DESIGN_SYSTEM.md §3.1, §3.2, §5.4, §15.1; ARCHITECTURE.md §5.3
**Scope:** Creates `modules/design`. `Rgba` (sRGB, parsing of `#RRGGBB[AA]` for token tables only), `TokenId`, `TokenValue`, `contrastRatio` (WCAG relative luminance).
**Tests first:** `contrast of white on black is 21`, `contrast is symmetric`, `parse rejects malformed hex`, `TokenId follows the naming convention`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
- AC2 `contrastRatio` matches 5 reference pairs from WCAG to 0.01.
**Verified by:** agent — module tests of `design`.

### T-024 — Colour tokens, accent palette and derived colours
**Stage:** 0
**Epic:** E-03
**Module:** `ms_design`
**Depends on:** T-023
**Requirements:** REQ-UX-001, REQ-UX-003, REQ-UX-004, REQ-CFG-005
**Spec:** DESIGN_SYSTEM.md §4, §5.1–§5.5
**Scope:** Primitive colour tokens, the `builtinDark` colour set, the user accent palette and `deriveSlotColours` (§5.3).
**Tests first:** `every text pair of builtinDark has contrast ≥ 4.5`, `every value indication has contrast ≥ 3`, `derived colours of every palette entry meet §5.4`, `deriveSlotColours is deterministic`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
- AC2 The contrast tests cover every pair listed in §5.4.
**Verified by:** agent — module tests of `design`.

### T-025 — Typography, space, shape and motion tokens
**Stage:** 0
**Epic:** E-03
**Module:** `ms_design`
**Depends on:** T-024
**Requirements:** REQ-UX-005, REQ-UX-006, REQ-LAYOUT-012
**Spec:** DESIGN_SYSTEM.md §6, §7 (including §7.5 touch targets), §8, §9.1
**Scope:** Size scale, weights, spacing, radii, strokes, grid defaults, minimum touch target, depth and motion tokens as typed constants in `builtinDark`.
**Tests first:** `every token of §6 to §9 resolves`, `minimum touch target equals §7.5`, `motion durations are within §9.1`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
- AC2 A table-driven test lists every token name of §4 to §9 and finds each.
**Verified by:** agent — module tests of `design`.

### T-026 — Display lists and painter registry
**Stage:** 0
**Epic:** E-03
**Module:** `ms_presentation`
**Depends on:** T-016, T-025
**Requirements:** REQ-ARCH-006, REQ-ARCH-014, REQ-ARCH-015, REQ-QUAL-007
**Spec:** ARCHITECTURE.md §5.15, §7.4 (`ControlPainter`, `DrawCommand`); DESIGN_SYSTEM.md §2 (R1–R13), §11.0, §15.2
**Scope:** Creates `modules/presentation`. `DrawList`, `DrawCommand`, `Paint`, `FontSpec`, `ControlVisualState`, `StaticPaintInput`, `DynamicPaintInput`, `ControlPainter`, `PainterRegistry`, `toText(const DrawList&)` (stable text form for snapshot tests). Out of scope: concrete painters.
**Tests first:** `toText is stable and complete for every command`, `registry rejects a duplicate type`, `lookup of an unknown type fails`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
- AC2 `toText` output of one list of every command kind matches a committed snapshot (label `snapshot`).
**Verified by:** agent — module tests of `presentation`.

### T-027 — Knob painter
**Stage:** 0
**Epic:** E-03
**Module:** `ms_presentation`
**Depends on:** T-026
**Requirements:** REQ-CTRL-001, REQ-UX-007, REQ-QUAL-007
**Spec:** DESIGN_SYSTEM.md §2, §11.0, §11.1; UI_UX_SPEC.md §7.2
**Scope:** Knob `ControlPainter`: static layer (body, track, label) and dynamic layer (value arc, pointer, value text) for every state of §11.0 that applies.
**Tests first:** snapshot tests per state (idle, touched, feedback, learn-armed, selected) at values 0, 0.5, 1; `dynamic layer uses only commands R4 allows`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed.
- AC2 The R4/R5 rule test passes for the knob.
**Verified by:** agent — module tests of `presentation`.

### T-028 — XY pad and meter painters
**Stage:** 0
**Epic:** E-03
**Module:** `ms_presentation`
**Depends on:** T-026
**Requirements:** REQ-CTRL-007, REQ-UX-007, REQ-QUAL-007
**Spec:** DESIGN_SYSTEM.md §2, §11.5, §11.10; UI_UX_SPEC.md §7
**Scope:** XY pad painter and meter painter. The meter painter is production code but is registered in `registerBuiltinPainters` only by E-30 (`meter` is a V1 type); `gate_bench` calls it directly.
**Tests first:** snapshot tests for XY pad per state and corner values; meter at 0, 0.5, 1 and peak hold; R4/R5 rule tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed.
- AC2 The R4/R5 rule tests pass for both painters.
**Verified by:** agent — module tests of `presentation`.

### T-029 — Display-list renderer
**Stage:** 0
**Epic:** E-03
**Module:** `ms_ui_juce`
**Depends on:** T-026
**Requirements:** REQ-LAYOUT-011, REQ-ARCH-020
**Spec:** ARCHITECTURE.md §5.18; DESIGN_SYSTEM.md §2, §15.3
**Scope:** Creates `adapters/ui_juce`. `DrawListRenderer`: every `DrawCommand` onto `juce::Graphics` at the display scale, fonts from `FontSpec`, colours only from resolved values.
**Tests first:** adapter tests rendering each command into a `juce::Image` at scale 1 and 2 and checking pixels at known positions.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
- AC2 `colour_literal_check` passes.
**Verified by:** agent — AC1, AC2.

### T-030 — Control view and frame tick
**Stage:** 0
**Epic:** E-03
**Module:** `ms_ui_juce`
**Depends on:** T-029
**Requirements:** REQ-ARCH-013, REQ-ARCH-015, REQ-PERF-004
**Spec:** ARCHITECTURE.md §8 (a), (b) step 5, §9; DESIGN_SYSTEM.md §2 (R7, R8)
**Scope:** `ControlView`: one generic component for every control type; caches the static layer, repaints only dynamic bounds; converts JUCE mouse and touch input to `PointerEvent` and `WheelEvent` and forwards them to a callback. A VBlank-driven frame tick (`juce::VBlankAttachment`) calling an `onFrame` callback.
**Tests first:** adapter tests: `static layer is painted once for 100 dynamic updates`, `repaint area equals dynamic bounds`, `two touches produce two pointer ids`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
- AC2 No control-type-specific code in `ControlView` (review of the diff: no type name appears).
**Verified by:** agent — AC1, AC2.

### T-031 — Golden image harness
**Stage:** 0
**Epic:** E-03
**Module:** build
**Depends on:** T-027, T-028, T-030
**Requirements:** REQ-QUAL-008, REQ-UX-007
**Spec:** TESTING.md (golden and snapshot management, tolerance, updating); DESIGN_SYSTEM.md §15.4
**Scope:** `tests_golden` (label `golden`, macOS): renders a control through `ControlView` into an image at scales 1 and 2, compares with `tests/golden/` at the TESTING.md tolerance, writes a diff image on failure, and an explicit update mode. First goldens: knob and XY pad in every applicable state.
**Tests first:** `a one-pixel change beyond tolerance fails`, then the knob and XY pad goldens.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L golden` passes.
- AC2 The deliberate-change test fails as expected and writes a diff image.
**Verified by:** agent — AC1, AC2.

### T-032 — gate_bench: render scenario
**Stage:** 0
**Epic:** E-03
**Module:** build
**Depends on:** T-016, T-030, T-031
**Requirements:** REQ-NFR-001, REQ-PERF-004
**Spec:** TESTING.md (gate procedure G2, `gate_bench` scenarios and log format); DESIGN_SYSTEM.md §2
**Scope:** `tools/gate_bench` app target for macOS, iOS simulator and device. Scenario `render`: a synthetic surface of knobs, XY pads and meters as G2 specifies, values animated at the G2 inbound rate through a `ValueStore` and `SnapshotSlot`, frame times and main-thread work per frame logged as CSV to the logs directory. The bench window uses JUCE's kiosk mode on iPadOS, so the G2 run also shows what kiosk mode covers of the Performance Mode window chrome (status bar, home indicator, edge gestures; RISKS.md U27). The synthetic surface and its mapping are tooling.
**Tests first:** a headless test of the CSV writer and the missed-frame computation (`interval > 1.5 × period counts as missed`).
**Acceptance criteria:**
- AC1 `gate_bench` builds with `macos-release` and `ios-device` presets.
- AC2 A 10 s run on the Mac writes a CSV with one row per frame and the summary of the G2 pass rule.
- AC3 The CI Tools job builds `gate_bench`.
**Verified by:** agent — AC1 to AC3.

### T-033 — Run gate G2 and record the result
**Stage:** 0
**Epic:** E-03
**Module:** docs
**Depends on:** T-032
**Requirements:** REQ-NFR-001, REQ-PLAT-001, REQ-LAYOUT-011, REQ-UX-006
**Spec:** TESTING.md (gate procedure G2, gate record template); ARCHITECTURE.md §16.0, ADR-01, ADR-19
**Scope:** The owner runs `gate_bench render` on the reference iPad (and the Mac). Result recorded in `docs/gates/G2-YYYY-MM-DD.md` with raw data under `docs/gates/data/G2-YYYY-MM-DD/`, including a note of which window-chrome items kiosk mode covered on the iPad; afterwards the agent copies the verdict to the G2 row of ARCHITECTURE.md §16.0 and the status of ADR-01 and ADR-19.
**Tests first:** — (check: record complete, raw CSV committed).
**Acceptance criteria:**
- AC1 ≥ 99 % of refresh intervals present a new frame (a missed frame is an interval > 1.5 × refresh period).
- AC2 The 99th percentile of main-thread work per frame is ≤ the refresh period.
- AC3 §16.0, ADR-01 and ADR-19 updated in one commit with the record.
**Verified by:** human on device — gate G2 (AC1, AC2); agent — AC3.

## E-04 — Latency and feedback proof

**Goal:** the measurement peer and the gate scenarios exist, and gates G3 (touch-to-send latency, ADR-08) and G7 (feedback without loops or jumps, ADR-14) are decided. **Exit condition:** T-037 and T-039 are `done`.

### T-034 — midi_peer: list, send, receive and round trip
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-021
**Requirements:** REQ-NFR-002, REQ-NFR-005, REQ-MIDI-014
**Spec:** TESTING.md (`midi_peer` modes and test sequences, verification values)
**Scope:** `tools/midi_peer` command-line tool for macOS: modes `list`, `send`, `receive`, `roundtrip`; can create its own virtual ports; test sequences are CC on channel 16 encoding a counter modulo 16384; `receive` reports loss, reordering, duplicates and inter-arrival statistics. Uses `ms_midi_juce` and `ms_midi`.
**Tests first:** headless tests of the sequence generator and the loss/reorder analyser with scripted input.
**Acceptance criteria:**
- AC1 `midi_peer roundtrip` over its own virtual ports for 60 s at 1,000 msg/s reports zero loss and zero reordering.
- AC2 The CI Tools job builds `midi_peer` and runs the analyser tests.
**Verified by:** agent — AC1, AC2.

### T-035 — midi_peer: echo with delay
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-034
**Requirements:** REQ-MAP-003, REQ-MAP-004
**Spec:** TESTING.md (`midi_peer` echo mode, gate procedure G7)
**Scope:** Mode `echo`: returns every received channel-voice message after a configurable delay and jitter, optionally rewriting values as a host that quantises would; logs every message with timestamps.
**Tests first:** headless test: echo order equals input order for delays 0, 5 and 50 ms with jitter.
**Acceptance criteria:**
- AC1 Echo on virtual ports with 20 ms delay returns 10,000 messages in order with measured delay 20 ms ± 2 ms (p99).
**Verified by:** agent — AC1 (command and output in the change description).

### T-036 — gate_bench: touch-to-send timing and stall detector
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-032, T-034
**Requirements:** REQ-NFR-002
**Spec:** TESTING.md (gate procedure G3, timing decorator); MIDI_SPEC.md §15.4; ARCHITECTURE.md §8 (a), ADR-08
**Scope:** In `gate_bench`: a timing decorator around the `MidiSender` used by the synthetic surface, recording the pointer event timestamp and the return of `send`; a main-thread stall detector logging every callback longer than its threshold; both to CSV. Synthetic touch-to-value-to-MIDI path follows MIDI_SPEC.md §6 for linear CC only.
**Tests first:** headless tests of the decorator with `ManualClock` and of the percentile computation.
**Acceptance criteria:**
- AC1 A Mac run under the G2 load writes the G3 CSV and prints p50, p99 and the longest main-thread callback.
- AC2 The decorator adds no allocation on the send path (allocation hook).
**Verified by:** agent — AC1, AC2.

### T-037 — Run gate G3 and record the result
**Stage:** 0
**Epic:** E-04
**Module:** docs
**Depends on:** T-033, T-036
**Requirements:** REQ-NFR-002, REQ-PERF-003
**Spec:** TESTING.md (gate procedure G3, gate record template); ARCHITECTURE.md §16.0, ADR-08
**Scope:** The owner runs the G3 procedure on the reference iPad with USB MIDI to the Mac running `midi_peer receive`. Result in `docs/gates/G3-YYYY-MM-DD.md` with raw data; the agent then updates §16.0 and the status of ADR-08.
**Tests first:** — (check: record complete).
**Acceptance criteria:**
- AC1 p99 touch-to-send latency < 4 ms under the G2 load.
- AC2 The longest main-thread callback is ≤ 8 ms.
- AC3 §16.0 and ADR-08 updated with the record.
**Verified by:** human on device — gate G3 (AC1, AC2); agent — AC3.

### T-038 — gate_bench: feedback scenario
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-035, T-036
**Requirements:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004
**Spec:** TESTING.md (gate procedure G7); MIDI_SPEC.md §9, §9.3; ADR-14
**Scope:** Scenario `feedback` in `gate_bench`: the synthetic surface receives through `InputPipeline`, applies inbound values to untouched channels only, never sends an inbound value, and logs per channel the outgoing messages with their cause, inbound values applied while touched, the final value and step-backs with their duration. Tooling only: the production rules come in E-12.
**Tests first:** headless tests of the step-back detector (`> 2 % for ≥ 2 frames`) and of cause tagging.
**Acceptance criteria:**
- AC1 A Mac run against `midi_peer echo` writes the G7 CSV and prints the four G7 counters.
**Verified by:** agent — AC1.

### T-039 — Run gate G7 and record the result
**Stage:** 0
**Epic:** E-04
**Module:** docs
**Depends on:** T-038
**Requirements:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004
**Spec:** TESTING.md (gate procedure G7, gate record template); MIDI_SPEC.md §9.3 (`kReleaseHold`); ARCHITECTURE.md §16.0, ADR-14
**Scope:** The owner runs G7 on the iPad against `midi_peer echo` and a host on the Mac. Result in `docs/gates/G7-YYYY-MM-DD.md`; the agent then updates §16.0 and ADR-14. If G7 fails, the fallback is the release hold-off `kReleaseHold` (ROADMAP.md, gate decision points).
**Tests first:** — (check: record complete).
**Acceptance criteria:**
- AC1 Zero outgoing messages caused by inbound values.
- AC2 Zero inbound changes applied to a touched channel.
- AC3 After release the final value equals the last value sent.
- AC4 No step-back larger than 2 % lasting 2 frames or more.
- AC5 §16.0 and ADR-14 updated with the record.
**Verified by:** human on device — gate G7 (AC1 to AC4); agent — AC5.

## E-05 — Transports and lifecycle proof

**Goal:** every MVP transport is proven in both directions, reconnection and resume work without a restart, and the free Apple account is shown to be sufficient (gates G4, G5, G6). **Exit condition:** T-047, T-048 and T-049 are `done`.

### T-040 — Network session and Bluetooth pairing ports
**Stage:** 0
**Epic:** E-05
**Module:** `ms_application`
**Depends on:** T-011
**Requirements:** REQ-CONN-003, REQ-CONN-004, REQ-QUAL-005, REQ-QUAL-019
**Spec:** ARCHITECTURE.md §5.14, §7.2, §7.3 (NetworkMidiSession, BluetoothMidiUi)
**Scope:** Creates `modules/application`. Ports `NetworkMidiSession` (`NetworkSessionState`, `NetworkPeer`, listener) and `BluetoothMidiUi`; doubles `FakeNetworkMidiSession`, `FakeBluetoothMidiUi`; contract suites; both added to `ports.txt`.
**Tests first:** `contract.NetworkMidiSession` (unavailable session ignores `setEnabled`, enabling reports state, peers listed, connect and disconnect change `connected`, listener fires), `contract.BluetoothMidiUi` (pairing callback fires exactly once).
**Acceptance criteria:**
- AC1 Both contract suites pass against the fakes.
- AC2 `ports.txt` lists both; the architecture test passes.
**Verified by:** agent — label runs `contract` and `architecture`.

### T-041 — Apple network MIDI session
**Stage:** 0
**Epic:** E-05
**Module:** `ms_platform_apple`
**Depends on:** T-040
**Requirements:** REQ-CONN-003, REQ-CONN-008, REQ-ARCH-022
**Spec:** ARCHITECTURE.md §5.17, §7.3; PLATFORM_SUPPORT.md (network MIDI); MIDI_SPEC.md §12.5
**Scope:** Creates `adapters/platform_apple` (Objective-C++). `AppleNetworkMidiSession` over `MIDINetworkSession`: enable, session name, connections, discovered peers, connect, disconnect, change notifications on the main thread.
**Tests first:** adapter test on macOS: `contract.NetworkMidiSession` against `AppleNetworkMidiSession` (peer discovery cases skipped when no peer exists, reported as skipped).
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^platform_apple\.'` passes.
- AC2 `cmake --build --preset ios-sim` builds the adapter.
**Verified by:** agent — AC1, AC2.

### T-042 — JUCE Bluetooth pairing dialogue
**Stage:** 0
**Epic:** E-05
**Module:** `ms_ui_juce`
**Depends on:** T-030, T-040
**Requirements:** REQ-CONN-004, REQ-CONN-008
**Spec:** ARCHITECTURE.md §5.18, §7.3 (BluetoothMidiUi); PLATFORM_SUPPORT.md (Bluetooth central)
**Scope:** `JuceBluetoothMidiUi` over `juce::BluetoothMidiDevicePairingDialogue`; `centralPairingAvailable` false where the platform has none.
**Tests first:** adapter test: `contract.BluetoothMidiUi` against `JuceBluetoothMidiUi` in its non-interactive cases.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
**Verified by:** agent — AC1; the dialogue itself is exercised in T-047.

### T-043 — Port map and endpoint matching
**Stage:** 0
**Epic:** E-05
**Module:** `ms_routing`
**Depends on:** T-017
**Requirements:** REQ-CONN-011, REQ-CONN-015, REQ-CONN-016, REQ-CONN-017, REQ-NFR-003
**Spec:** MIDI_SPEC.md §12.1–§12.4; ARCHITECTURE.md §5.8, §8 (e)
**Scope:** `PortMap`, `PortStatus` and the pure matching function (system id first, then name) that `Router::reconcile` uses.
**Tests first:** vectors RT-01 to RT-04; `own virtual endpoints are never matched`, `a missing endpoint gives status missing`.
**Acceptance criteria:**
- AC1 Module tests of `routing` pass with every RT vector.
**Verified by:** agent — module tests of `routing`.

### T-044 — Router
**Stage:** 0
**Epic:** E-05
**Module:** `ms_routing`
**Depends on:** T-019, T-043
**Requirements:** REQ-CONN-011, REQ-CONN-015, REQ-CONN-016, REQ-NFR-003, REQ-NFR-004
**Spec:** ARCHITECTURE.md §5.8, §8 (e), (g); MIDI_SPEC.md §12.3, §13
**Scope:** `Router`: `applyPortMap`, `reconcile` on directory changes, `refresh` (reopen handles reporting gone or failed), `statusChanged` signal, `send(port, bytes)` to the mapped output, one `InputPipeline` per mapped input. Uses the routing ports only.
**Tests first:** with fakes: `unplug then replug reopens and reports connected`, `send to an unmapped port reports unmapped`, `refresh reopens a failed handle`, `statusChanged fires once per change`.
**Acceptance criteria:**
- AC1 Module tests of `routing` pass.
- AC2 Stress under TSan of `routing`: hot-plug events during 10⁶ sends, no report.
**Verified by:** agent — AC1, AC2.

### T-045 — Usage descriptions and capabilities
**Stage:** 0
**Epic:** E-05
**Module:** `app`
**Depends on:** T-008
**Requirements:** REQ-DEV-005, REQ-CONN-003, REQ-CONN-004, REQ-PLAT-007, REQ-PLAT-008
**Spec:** PLATFORM_SUPPORT.md (capabilities, free-account limits); TESTING.md (gate procedure G6)
**Scope:** One shared Info.plist fragment and entitlements used by `MidiSurface` and `gate_bench`: Bluetooth and local-network usage descriptions, Bonjour service for network MIDI, only capabilities a free account may sign. No network access other than local MIDI.
**Tests first:** a CTest script test that checks the built app's plist for each required key.
**Acceptance criteria:**
- AC1 The plist test passes for the macOS and iOS simulator builds.
- AC2 The `ios-device` build signs with a free account (owner confirms in T-049).
**Verified by:** agent — AC1; AC2 in T-049.

### T-046 — gate_bench: echo scenario, transport panel and lifecycle log
**Stage:** 0
**Epic:** E-05
**Module:** build
**Depends on:** T-036, T-041, T-042, T-044, T-045
**Requirements:** REQ-CONN-002, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-NFR-003, REQ-NFR-004
**Spec:** TESTING.md (gate procedures G4, G5, G6; `gate_bench` scenarios)
**Scope:** Scenario `echo` in `gate_bench`: a transport panel listing endpoints, toggling the network session and connecting peers, opening Bluetooth pairing and showing its own virtual ports; sends and checks counter sequences in both directions; logs `Router` status changes, suspend and resume times and time to first message per direction.
**Tests first:** headless tests of the per-direction loss and order checker and of the reconnect timer.
**Acceptance criteria:**
- AC1 On the Mac, echo through `midi_peer echo` over virtual ports reports zero loss both ways.
- AC2 The iOS device build installs from the command line.
**Verified by:** agent — AC1, AC2.

### T-047 — Run gate G4 and record the result
**Stage:** 0
**Epic:** E-05
**Module:** docs
**Depends on:** T-046
**Requirements:** REQ-CONN-002, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-NFR-005, REQ-MIDI-014
**Spec:** TESTING.md (gate procedure G4; DT-02 to DT-06, DT-08, DT-09); PLATFORM_SUPPORT.md (register)
**Scope:** The owner runs G4 per transport: USB on iPad and Mac, IDAM, network session, Bluetooth central, virtual ports on macOS and iPadOS. Results in `docs/gates/G4-YYYY-MM-DD.md` and in the device-test files for DT-02, DT-03, DT-04, DT-05, DT-06, DT-08, DT-09.
**Tests first:** — (check: one verdict per transport).
**Acceptance criteria:**
- AC1 Per transport, both directions deliver every message in order.
- AC2 The 30-minute soak per transport has zero loss and zero reordering.
- AC3 Each of DT-02 to DT-06, DT-08 and DT-09 has a recorded verdict.
**Verified by:** human on device — gate G4 and the listed scenarios.

### T-048 — Run gate G5 and record the result
**Stage:** 0
**Epic:** E-05
**Module:** docs
**Depends on:** T-046
**Requirements:** REQ-NFR-003, REQ-NFR-004, REQ-CONN-015, REQ-CONN-016
**Spec:** TESTING.md (gate procedure G5; DT-10, DT-11)
**Scope:** The owner runs G5: unplug and replug, sleep and wake, background and foreground, 10 repetitions per case and transport. Results in `docs/gates/G5-YYYY-MM-DD.md`, DT-10 and DT-11.
**Tests first:** — (check: 10 rows per case).
**Acceptance criteria:**
- AC1 First message in both directions within 3 s after each event, in all repetitions.
- AC2 No restart of the app was needed.
- AC3 DT-10 and DT-11 have recorded verdicts.
**Verified by:** human on device — gate G5, DT-10, DT-11.

### T-049 — Run gate G6 and record the result
**Stage:** 0
**Epic:** E-05
**Module:** docs
**Depends on:** T-046
**Requirements:** REQ-DEV-005, REQ-PLAT-007, REQ-PLAT-008
**Spec:** TESTING.md (gate procedure G6); PLATFORM_SUPPORT.md (free-account limits)
**Scope:** The owner checks every MVP feature that `gate_bench` and the app skeleton exercise (signing, Bluetooth, local network, virtual ports, background behaviour) with a free account and without internet. Result in `docs/gates/G6-YYYY-MM-DD.md`.
**Tests first:** — (check: one row per MVP feature of the G6 list).
**Acceptance criteria:**
- AC1 Every MVP feature of the G6 list works on the free account.
- AC2 Every feature works with Wi-Fi internet access disabled (local network only).
**Verified by:** human on device — gate G6.

## E-06 — Stage 0 close-out

**Goal:** gate outcomes are recorded everywhere they matter, owner decisions due at the end of Stage 0 are taken, and the MVP backlog is re-validated. **Exit condition:** T-054 is `done`; Stage 1 starts.

### T-050 — Update platform support from the gate records
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-009, T-033, T-037, T-039, T-047, T-048, T-049
**Requirements:** REQ-CONN-009, REQ-DEV-005
**Spec:** PLATFORM_SUPPORT.md (matrix, unverified register §10); TESTING.md (gate records)
**Scope:** Copy every gate verdict into the PLATFORM_SUPPORT.md matrix and close the register items the gates settle; list every transport that failed G4 as limited; list the features that need a paid account (none if G6 passed).
**Tests first:** — (check: every register item 1–26 is either closed with a gate record link or still open with a reason).
**Acceptance criteria:**
- AC1 Every closed register item links a `docs/gates/` record.
- AC2 Every G4 failure appears as limited.
**Verified by:** agent — AC1, AC2 (links resolve, check script clean).

### T-051 — Decide the minimum OS versions
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-050
**Requirements:** REQ-PLAT-006
**Spec:** RISKS.md §6 question 7; ARCHITECTURE.md ADR-19; PLATFORM_SUPPORT.md §2
**Scope:** The owner decides the minimum OS versions from the gate records; the agent records the decision in PLATFORM_SUPPORT.md §2 and ADR-19 and changes the deployment targets of T-008 if they differ.
**Tests first:** — (check: the decision is dated and names its evidence).
**Acceptance criteria:**
- AC1 The owner's decision is recorded in PLATFORM_SUPPORT.md §2 and ADR-19.
- AC2 The deployment targets in the build equal the recorded versions (`cmake --build` log).
**Verified by:** human — owner decision (AC1); agent — AC2.

### T-052 — Record gate outcomes and update risks
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-050
**Requirements:** REQ-DEV-013, REQ-DEV-012
**Spec:** ARCHITECTURE.md §16.0, ADR-01, ADR-08, ADR-14, ADR-19; RISKS.md (register, §7 review)
**Scope:** Complete ARCHITECTURE.md §16.0 for G1 to G7 with adopted fallbacks; set ADR statuses; draft the ADR for the window-chrome items kiosk mode did not cover in T-033 (documented limitation in PLATFORM_SUPPORT.md, or a new `application` port implemented by `ms_platform_apple`), for the owner to decide; update RISKS.md probabilities and statuses for every risk a gate touched.
**Tests first:** — (check: seven rows filled; every risk touched by a gate has a dated note).
**Acceptance criteria:**
- AC1 §16.0 has a verdict and record link for every gate.
- AC2 No ADR tied to a gate is still `Provisional`.
**Verified by:** agent — AC1, AC2.

### T-053 — Document licence terms
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-001
**Requirements:** REQ-DEV-010, REQ-DEV-011
**Spec:** RISKS.md §6 questions 1 and 2; ARCHITECTURE.md ADR-07, ADR-18
**Scope:** `docs/LICENSING.md`: licence of the project's own code (owner decision), JUCE licence terms that apply, Apple Developer Program terms that apply, licences of Catch2 and nlohmann/json, and the re-check rule before each release.
**Tests first:** — (check: each dependency in `external/README.md` appears with its licence).
**Acceptance criteria:**
- AC1 The owner's licence decision and the JUCE written confirmation (or its absence) are recorded.
- AC2 Every dependency is listed with licence and version.
**Verified by:** human — owner decision (AC1); agent — AC2.

### T-054 — Stage 0 device session and backlog re-validation
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-051, T-052, T-053
**Requirements:** REQ-DEV-008, REQ-DEV-012, REQ-QUAL-011
**Spec:** ROADMAP.md (Stage 0 exit criteria, gate decision points, backlog maintenance); RISKS.md §6 questions 10, 11, 17
**Scope:** The agent re-validates every Stage 1 task against the gate outcomes: adds contingency tasks from ROADMAP.md for each adopted fallback, marks affected tasks, and lists the owner questions due before MVP UI work (RISKS.md §6 questions 10, 11 and 17). The owner approves the result. The Stage 0 device-session summary is recorded in `docs/device-tests/`.
**Tests first:** — (check: check script clean; every adopted fallback has its tasks).
**Acceptance criteria:**
- AC1 Every adopted fallback has its contingency tasks in this backlog.
- AC2 The owner's approval and answers to questions 10, 11 and 17 are recorded in RISKS.md.
- AC3 The Stage 0 device-session summary links every gate and DT record of Stage 0.
**Verified by:** agent — AC1, AC3; human — owner approval (AC2).

# Stage 1 — MVP

Tasks of this stage whose only prerequisite is the end of Stage 0 depend on T-054. Sections follow the milestones: M1 (E-10, E-11, E-12, E-13, E-22, E-16, E-17), M2 (E-14), M3 (E-18, E-19), M4 (E-20, E-21, E-15), M5 (E-23).

## E-10 — Domain: model, registry and design tokens

**Goal:** the immutable project model with its factories, theme resolution and the control-type registry with its validation exist. **Exit condition:** T-065 is `done`.

### T-055 — Model building blocks
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-054
**Requirements:** REQ-ARCH-011, REQ-ARCH-021, REQ-DATA-027
**Spec:** DATA_MODEL.md §1, §12.1; ARCHITECTURE.md §5.4, ADR-04
**Scope:** Creates `modules/model`. Id types (`ProjectId`, `PageId`, `ControlId`, `BindingId`, `LogicalPortId`, `LayoutVariantId`, `PresetId`), `ControlType`, value-channel names and property keys, `List<T>` and `Map<K, V>` (immutable, structural sharing), MIDI channel, `PropertyValue`, `PropertyBag`. Type names follow ARCHITECTURE.md §5.4; types it does not name follow DATA_MODEL.md §12.1.
**Tests first:** `id pattern accepts and rejects per §12.1`, `withReplaced shares unchanged elements` (pointer equality), `Map keeps insertion order`, `PropertyValue accessor of the wrong kind fails`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
- AC2 Copying a `List` of 1,000 elements copies no element (allocation hook).
**Verified by:** agent — module tests of `model`.

### T-056 — Bindings and binding targets for the MVP
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-013, T-055
**Requirements:** REQ-CFG-022, REQ-MAP-006, REQ-MAP-007, REQ-DATA-007, REQ-MIDI-002, REQ-MIDI-004, REQ-MIDI-005, REQ-MIDI-006, REQ-MIDI-007
**Spec:** DATA_MODEL.md §5.1, §5.3, §10.4, §11.1 (stage 2a), §11.2, §12.2
**Scope:** `Binding` (`id`, `source`, `direction`, target, `range`) with `valueKind()`, `BindingValueKind`, and `BindingTarget` with the MVP message alternatives only (note, cc, programChange, pitchBend, channelPressure), with the local invariants of §12.2 in their factories. The MVP build has no member for `outputPort`, `inputPort`, `relative` and `maxRate` (§10.4); E-31 and E-32 add them.
**Tests first:** one test per stage-2a code the binding factories report (DATA_MODEL.md §11.2: resolution, range on event messages, direction of event messages, duplicate binding id), each asserting the JSON Pointer path; `valueKind of note is event`, `valueKind of cc is value`; `three faults give three issues`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
- AC2 Every factory reports all violations, not only the first.
**Verified by:** agent — module tests of `model`.

### T-057 — Controls and styles
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-025, T-056
**Requirements:** REQ-DATA-004, REQ-DATA-005, REQ-DATA-008, REQ-CFG-002, REQ-CFG-003, REQ-CFG-005, REQ-CFG-009, REQ-CFG-025
**Spec:** DATA_MODEL.md §3.6, §7.2, §12.2; DESIGN_SYSTEM.md §3.4, §6.4
**Scope:** `Control` (`id`, `type`, `name`, `props`, `style`, `bindings`, `children`), `Style` with the members of §7.2 that the MVP uses (colour, show value, font size and weight, align, variant, fill origin) and their factories. Whether a member is allowed for a type is a registry rule (T-064), not a model rule.
**Tests first:** `a control keeps the order of its children`, `style colour accepts a palette slot and an Rgba`, `font size and weight accept the tokens of §6.4`, `align accepts only the values of §7.2`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
**Verified by:** agent — module tests of `model`.

### T-058 — Pages, layout variants, ports and presets
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-057
**Requirements:** REQ-DATA-002, REQ-DATA-003, REQ-DATA-006, REQ-DATA-011, REQ-LAYOUT-013, REQ-EDIT-005
**Spec:** DATA_MODEL.md §3.2–§3.5, §6.1, §6.2, §8, §12.2
**Scope:** Project metadata, `LogicalPortDecl`, project defaults, `LayoutVariant` (canvas, fit, grid, match), `Page`, page layout, `Placement`, `Preset` (value type only; preset features are V1) with their local invariants.
**Tests first:** `placement size must be positive`, `grid size within §6.1`, `canvas size within §6.1`, `page keeps controls and layouts`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
**Verified by:** agent — module tests of `model`.

### T-059 — Project factory with cross-reference rules
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-058
**Requirements:** REQ-DATA-026, REQ-DATA-027, REQ-ARCH-011
**Spec:** DATA_MODEL.md §11.1 (stage 2a), §11.2, §12.2 (factories and invariants)
**Scope:** `Project` and `Project::create` checking every cross-reference rule of §12.2 and returning warnings beside the value.
**Tests first:** one test per stage-2a code of §11.2 raised by `Project::create` (`E_DUPLICATE_ID`, `E_REF_PORT`, `E_REF_VARIANT`, `E_REF_CONTROL`, `E_PLACEMENT_OUT_OF_BOUNDS`, `E_PLACEMENT_PARENT_MISSING`, `E_NESTING_TOO_DEEP`, `E_TOO_MANY_CONTROLS`, `W_PAGE_LAYOUT_MISSING`, `W_CONTROL_UNPLACED`, `W_THEME_UNKNOWN_TOKEN`), each with its path; `issues are capped at 100`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass, one test per listed code.
- AC2 The model of `docs/examples/mixer.midisurface`, built in code, is accepted with no issue.
**Verified by:** agent — module tests of `model`.

### T-060 — Queries and with-operations
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-059
**Requirements:** REQ-ARCH-011, REQ-DATA-027
**Spec:** DATA_MODEL.md §12.2 (queries and with-operations); ARCHITECTURE.md ADR-04
**Scope:** The queries and with-operations of §12.2 and those editing needs (insert, remove and reorder controls and pages, replace a control at a path, set a placement); each returns `Result` where an invariant could break.
**Tests first:** `findControl finds a nested child`, `withPlacement leaves other pages shared` (pointer equality), `removing a group removes its children`, `an operation breaking an invariant returns the issue`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
**Verified by:** agent — module tests of `model`.

### T-061 — Theme resolution
**Stage:** 1
**Epic:** E-10
**Module:** `ms_design`
**Depends on:** T-054
**Requirements:** REQ-UX-003, REQ-UX-005, REQ-DATA-008
**Spec:** DESIGN_SYSTEM.md §3.3, §13, §15.1; DATA_MODEL.md §7.1
**Scope:** `Theme`, `ResolvedTheme`, `resolveTheme` for `builtin.dark` with no overrides (custom overrides are V1, E-36).
**Tests first:** `resolveTheme of builtin.dark yields every token`, `an unknown token key is reported for the warning`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
**Verified by:** agent — module tests of `design`.

### T-062 — Chrome icon set
**Stage:** 1
**Epic:** E-10
**Module:** `ms_design`
**Depends on:** T-061
**Requirements:** REQ-UX-001, REQ-UX-005
**Spec:** DESIGN_SYSTEM.md §10.1, §10.2
**Scope:** `IconSet` with the built-in chrome icons of §10.2 as path data.
**Tests first:** `every icon of §10.2 exists`, `icons lie within their unit box`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
**Verified by:** agent — module tests of `design`.

### T-063 — Control-type registry core
**Stage:** 1
**Epic:** E-10
**Module:** `ms_registry`
**Depends on:** T-060
**Requirements:** REQ-CTRL-017, REQ-CFG-001, REQ-ARCH-006
**Spec:** DATA_MODEL.md §4.0, §4.1, §12.4; ARCHITECTURE.md §5.5, §14.1
**Scope:** Creates `modules/registry`. `ControlTypeDefinition`, `ValueChannelDecl` (accepted `BindingValueKind`s), `PropertyDescriptor`, `PropertyConstraint`, `Capabilities`, `ControlCategory`, `ControlTypeRegistry`.
**Tests first:** `a duplicate type is rejected`, `channels keep declaration order`, `a descriptor default satisfies its constraint`.
**Acceptance criteria:**
- AC1 Module tests of `registry` pass.
**Verified by:** agent — module tests of `registry`.

### T-064 — Registry validation: per-type rules
**Stage:** 1
**Epic:** E-10
**Module:** `ms_registry`
**Depends on:** T-063
**Requirements:** REQ-CFG-001, REQ-DATA-025, REQ-DATA-026
**Spec:** DATA_MODEL.md §10.4, §11.1 (stage 2b), §11.2, §12.4; ARCHITECTURE.md §5.5
**Scope:** `validate(const model::Project&, const ControlTypeRegistry&)` with every per-type rule: type registered (`E_TYPE_NOT_SUPPORTED`, whether or not the format defines the type), `props` and `style` keys and values against the descriptors, `bindings` only on types with value channels, `children` only on container types, `source` exists, value kind accepted by the source, direction allowed for the type. `storage` holds no per-type rule.
**Tests first:** one test per stage-2b code of §11.2 for these rules, each asserting its path; `a key of a later release and a misspelt key give the same code`.
**Acceptance criteria:**
- AC1 Module tests of `registry` pass, one test per stage-2b code covered here.
**Verified by:** agent — module tests of `registry`.

### T-065 — Registry validation: sizes and presets
**Stage:** 1
**Epic:** E-10
**Module:** `ms_registry`
**Depends on:** T-064
**Requirements:** REQ-LAYOUT-012, REQ-DATA-026
**Spec:** DATA_MODEL.md §11.2, §12.4; DESIGN_SYSTEM.md §7.5
**Scope:** `validate` part 2: `W_PLACEMENT_BELOW_MINIMUM` and the preset rules (`E_PRESET_SOURCE`, `E_PRESET_VALUE`).
**Tests first:** one test per listed code with its path.
**Acceptance criteria:**
- AC1 Module tests of `registry` pass; every stage-2b code of §11.2 has a test in T-064 or here.
**Verified by:** agent — module tests of `registry`.

## E-11 — MIDI codec and mapping

**Goal:** a compiled surface maps every channel to its bindings in both directions with the MVP value pipeline. **Exit condition:** T-068 is `done`.

### T-066 — Value transforms
**Stage:** 1
**Epic:** E-11
**Module:** `ms_mapping`
**Depends on:** T-065
**Requirements:** REQ-CFG-013, REQ-CFG-014, REQ-ARCH-006, REQ-ARCH-007
**Spec:** MIDI_SPEC.md §6.1, §6.2; DATA_MODEL.md §2.1; ARCHITECTURE.md §5.7, §14.3
**Scope:** Creates `modules/mapping`. `ValueTransform`, `TransformChain`, `TransformRegistry` with the linear transform and invert (curves and steps are V1, E-33).
**Tests first:** the MVP `VAL-` vectors of MIDI_SPEC.md §6.3 for linear mapping and invert; `chain applies transforms in order`.
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass with the listed vectors.
**Verified by:** agent — module tests of `mapping`.

### T-067 — Range mapping in both directions
**Stage:** 1
**Epic:** E-11
**Module:** `ms_mapping`
**Depends on:** T-014, T-066
**Requirements:** REQ-MAP-007, REQ-CFG-010, REQ-MIDI-004, REQ-MIDI-006
**Spec:** MIDI_SPEC.md §6 (all), §4.3, §4.9; DATA_MODEL.md §2.1, §5.3
**Scope:** Forward mapping normalised → raw within the binding range and message resolution (`v = Q(C(I(p)))`), inverse raw → normalised, display minimum and maximum. For `note` bindings the range maps velocity only (at least 1; a reversed range reverses it), and inbound note off or velocity 0 maps to 0.
**Tests first:** every MVP `VAL-` vector of §6.3 not covered by T-066; the vectors for a note binding with range 20–100 and with a reversed range.
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass; every MVP `VAL-` vector is covered by T-066 or this task.
**Verified by:** agent — module tests of `mapping`.

### T-068 — Surface compilation
**Stage:** 1
**Epic:** E-11
**Module:** `ms_mapping`
**Depends on:** T-067
**Requirements:** REQ-MAP-002, REQ-MAP-006, REQ-ARCH-012, REQ-MIDI-014
**Spec:** ARCHITECTURE.md §5.7, §8 (a), (b); MIDI_SPEC.md §6, §12.1
**Scope:** `compile` → `CompiledSurface` with `ChannelIndex` (dense index per value channel), `OutgoingBinding` table per channel, compiled binding indexes (used by the monitor, ARCHITECTURE.md §5.13), a surface generation number, and an allocation-free `IncomingMatch` lookup by logical port, kind, channel and number.
**Tests first:** `every channel gets one dense index`, `a channel with three bindings yields three outgoing bindings`, `incoming lookup finds every in and inout binding`, `lookup allocates nothing`, `each compile has a new generation`.
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass.
- AC2 Compiling `mixer.midisurface` built in code yields the binding counts of the file.
**Verified by:** agent — module tests of `mapping`.

## E-12 — Control engine and built-in MVP control types

**Goal:** gestures become values and MIDI, inbound MIDI becomes values under the feedback rules, and the seven MVP control types are registered. **Exit condition:** T-078 is `done`.

### T-069 — MIDI event sink port
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-016, T-068
**Requirements:** REQ-QUAL-005, REQ-QUAL-020, REQ-ARCH-008
**Spec:** ARCHITECTURE.md §7.2, §7.3 (MidiEventSink)
**Scope:** `OutgoingMidi{port, event, cause}`, port `MidiEventSink`, double `RecordingMidiEventSink`, contract suite; `MidiEventSink` added to `ports.txt`.
**Tests first:** `contract.MidiEventSink` (accepts every MVP kind, `noexcept`, keeps order).
**Acceptance criteria:**
- AC1 The contract suite passes against the double; the architecture test passes.
**Verified by:** agent — label runs `contract` and `architecture`.

### T-070 — Engine gesture path with deduplication
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-069
**Requirements:** REQ-MAP-006, REQ-MAP-008, REQ-PERF-003, REQ-ARCH-006, REQ-MIDI-004
**Spec:** ARCHITECTURE.md §5.9, §7.4 (`ControlBehavior`), §8 (a); MIDI_SPEC.md §6.1 (note bindings), §8.1, §10.1, §10.3
**Scope:** `PointerEvent`, `PointerPhase`, `Modifiers`, `PointerState`, `ControlBehavior`, `BehaviorContext`, `BehaviorOutput`, `BehaviorRegistry`; `Engine` built from a `CompiledSurface`; `Engine::pointer`: behaviour output → `ValueStore::set(…, gesture)` and touched flags → one `OutgoingMidi` per binding, skipped when the quantised value equals `lastRaw`. Note bindings send note on when the source leaves 0 and note off when it returns to 0, whatever the range.
**Tests first:** with a scripted behaviour and `RecordingMidiEventSink`: `one change sends one message per binding`, `an equal quantised value is not sent again`, `down sets and up clears the touched flag`, `messages of one change keep binding order`, `a note binding with range 20–100 sends note off at 0`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-071 — Frame pull, snapshots and scheduled values
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-070
**Requirements:** REQ-ARCH-013, REQ-PERF-004, REQ-CFG-021
**Spec:** ARCHITECTURE.md §8 (b) step 5, §10; MIDI_SPEC.md §8.2 (trigger timing), §15.3 (`kTriggerPulse`, `kUiEventQueueCapacity`)
**Scope:** `Engine::pullFrame` → `FrameChanges` (each changed channel once), `Engine::publish` of `EngineSnapshot` through `SnapshotSlot`, UI-event queue draining, drop and error counters, automatic values applied at the first `pullFrame` at or after their due time (used by the trigger behaviour).
**Tests first:** `a channel changed 50 times between frames is reported once`, `a scheduled value is applied at the first pullFrame at or after its time` (`ManualClock`), `queue overflow increments the drop counter`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-072 — Inbound values, touch priority and the touch-race repair
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-071
**Requirements:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004, REQ-ARCH-012, REQ-QUAL-010
**Spec:** MIDI_SPEC.md §9.1–§9.4 (FB vectors); ARCHITECTURE.md §8 (b), §9.3 (named race); TESTING.md (`control_engine`: touch versus inbound race; concurrency testing)
**Scope:** `InboundEvent`, `Engine::applyIncoming` (input thread, allocation-free): match, inverse map, skip touched channels, set with origin inbound, update `lastRaw`, never send. The engine keeps the last gesture value of every touched channel on the main thread; at the start of `Engine::pullFrame`, before dirty values are collected, every touched channel whose stored value differs from its gesture value is rewritten with that value (origin gesture, nothing sent). `kReleaseHold` is not implemented (G7 fallback only).
**Tests first:** every FB vector of MIDI_SPEC.md §9.4 including FB-11; the deterministic race test of TESTING.md (touch at g, write an inbound value straight into the `ValueStore`, call `pullFrame`: stored value is g, nothing sent, the frame reports g); the TSan stress test of TESTING.md (main role applies gestures and calls `pullFrame`, two input threads apply inbound events to the same channels; after every `pullFrame` each touched channel equals its last gesture value and the correction sends nothing); `the MVP has no release hold-off`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass with every FB vector and the deterministic race test.
- AC2 Stress under TSan of `control_engine` passes with no report and no failed assertion.
- AC3 `applyIncoming` allocates nothing (allocation hook).
**Verified by:** agent — AC1 to AC3.

### T-073 — Note state, pointer cancel, wheel and double tap
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-072
**Requirements:** REQ-CTRL-008, REQ-PERF-003, REQ-LAYOUT-008, REQ-MIDI-004
**Spec:** MIDI_SPEC.md §8.4, §13; ARCHITECTURE.md §8 (a) (wheel and double tap), §8 (f); UI_UX_SPEC.md §1.1, §8
**Scope:** Note bookkeeping so every note on gets its note off; `Engine::cancelAllPointers` (behaviours emit their cancel output); `WheelEvent` and `Engine::wheel` (no touched flag); `lastRaw` reset when a port connects; double tap: the engine keeps the last tap (time and position) per control and sets `BehaviorContext::doubleTap` on the second `down`, so behaviours stay stateless across gestures.
**Tests first:** `cancelAllPointers releases every held note`, `cancel sends the off value of a held momentary button`, `wheel changes the value without touching`, `lastRaw reset makes the next value send`, `two taps within the §1.1 limits are a double tap`, `taps on two controls are not a double tap`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-074 — Definitions of knob, fader and button
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-065, T-070
**Requirements:** REQ-CTRL-001, REQ-CTRL-003, REQ-CTRL-004, REQ-CTRL-005, REQ-CTRL-006, REQ-CTRL-017, REQ-CFG-001, REQ-CFG-009, REQ-CFG-010, REQ-CFG-011, REQ-CFG-012, REQ-CFG-017, REQ-CFG-018, REQ-CFG-019, REQ-CFG-020, REQ-CFG-021
**Spec:** DATA_MODEL.md §4.0, §4.1, §4.2, §4.4, §4.5; ARCHITECTURE.md §5.10, §14.1
**Scope:** Creates `modules/controls`. `KnobDefinition()`, `FaderDefinition()`, `ButtonDefinition()` with channels, descriptors, constraints, default and minimum sizes and capabilities exactly as DATA_MODEL.md states; `registerBuiltinControls` registers them.
**Tests first:** table-driven test per type comparing every descriptor (key, type, default, constraint) with DATA_MODEL.md; `the applicability row matches §4.1`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass.
**Verified by:** agent — module tests of `controls`.

### T-075 — Definitions of XY pad, drum pad, label and group
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-074
**Requirements:** REQ-CTRL-007, REQ-CTRL-008, REQ-CTRL-013, REQ-CTRL-015, REQ-CTRL-017, REQ-CFG-025
**Spec:** DATA_MODEL.md §4.1, §4.6, §4.7, §4.12, §4.14, §7.2
**Scope:** `XyPadDefinition()`, `DrumPadDefinition()`, `LabelDefinition()` (text size, weight and alignment through `style.font` and `style.align`), `GroupDefinition()` (container); added to `registerBuiltinControls`.
**Tests first:** table-driven descriptor tests per type; `label accepts font size, weight and align`, `label has no value channel and rejects bindings`, `only group accepts children`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass.
**Verified by:** agent — module tests of `controls`.

### T-076 — Knob and fader behaviours
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-075
**Requirements:** REQ-CTRL-001, REQ-CTRL-003, REQ-CTRL-004, REQ-CFG-012, REQ-CFG-013, REQ-CFG-017, REQ-CFG-018
**Spec:** MIDI_SPEC.md §8.1, §8.5 (CTL vectors); UI_UX_SPEC.md §1.1, §7 (knob, fader)
**Scope:** `KnobBehavior`, `FaderBehavior` (absolute and relative touch modes, sensitivity, orientation, wheel), registered in the `BehaviorRegistry` by `registerBuiltinControls`.
**Tests first:** the CTL vectors for knob and fader; `a relative drag of the sensitivity distance covers the full range`, `absolute touch jumps to the touched position`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass with the listed vectors.
**Verified by:** agent — module tests of `controls`.

### T-077 — Button and drum pad behaviours
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-071, T-076
**Requirements:** REQ-CTRL-005, REQ-CTRL-006, REQ-CTRL-008, REQ-CFG-019, REQ-CFG-020, REQ-CFG-021, REQ-MIDI-004
**Spec:** MIDI_SPEC.md §8.2, §8.4, §8.5; UI_UX_SPEC.md §7 (button, drum pad)
**Scope:** `ButtonBehavior` (momentary, toggle, trigger with `kTriggerPulse`), `DrumPadBehavior` (value on touch, 0 on lift or cancel, so its note bindings send note on and note off).
**Tests first:** CTL vectors for button and drum pad, including the note vectors for range 20–100 and a reversed range; `a trigger press during an active pulse sends off then on`, `drum pad cancel sends note off`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass with the listed vectors.
**Verified by:** agent — module tests of `controls`.

### T-078 — XY pad behaviour
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-076
**Requirements:** REQ-CTRL-007, REQ-PERF-003, REQ-MAP-004
**Spec:** MIDI_SPEC.md §8.1, §8.5, §9.1 (multi-channel touch priority); UI_UX_SPEC.md §7 (XY pad)
**Scope:** `XyPadBehavior`: two channels, absolute and relative modes, both channels touched while held.
**Tests first:** CTL vectors for the XY pad; `both axes are touched while held`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass with the listed vectors.
**Verified by:** agent — module tests of `controls`.

## E-13 — Layout engine

**Goal:** a page resolves to rectangles in any area in contain and stretch modes, with hit testing and grid snapping. **Exit condition:** T-080 is `done`.

### T-079 — Fit, resolve and hit test
**Stage:** 1
**Epic:** E-13
**Module:** `ms_layout`
**Depends on:** T-060
**Requirements:** REQ-LAYOUT-004, REQ-LAYOUT-005, REQ-LAYOUT-006, REQ-LAYOUT-013
**Spec:** DATA_MODEL.md §6; ARCHITECTURE.md §5.6, §7.4 (`FitStrategy`)
**Scope:** Creates `modules/layout`. `FitStrategy`, `ContainFit`, `StretchFit`, `resolvePage` → `ResolvedLayout` (children placed relative to their group), `hitTest` (topmost control, children before their group).
**Tests first:** `contain keeps proportions and centres`, `stretch scales axes independently`, `children follow their group`, `hitTest returns the topmost`, `an area of zero size resolves to nothing`.
**Acceptance criteria:**
- AC1 Module tests of `layout` pass.
**Verified by:** agent — module tests of `layout`.

### T-080 — Grid snapping and variant selection
**Stage:** 1
**Epic:** E-13
**Module:** `ms_layout`
**Depends on:** T-079
**Requirements:** REQ-EDIT-005, REQ-EDIT-006, REQ-LAYOUT-012
**Spec:** DATA_MODEL.md §6.1; UI_UX_SPEC.md §5.6 (UX-SNAP-01 to UX-SNAP-06); DESIGN_SYSTEM.md §7.4, §7.5
**Scope:** `snapToGrid` for positions and sizes, `DeviceClass`, `selectVariant` (MVP: the first variant; matching by device class is V1, E-35).
**Tests first:** the UX-SNAP rules as tests; `snapping never shrinks below the minimum size`.
**Acceptance criteria:**
- AC1 Module tests of `layout` pass.
**Verified by:** agent — module tests of `layout`.

## E-22 — Application state machine, lifecycle and settings

**Goal:** one facade drives modes, project session, MIDI wiring, notices and the lifecycle, so that presentation models never touch lower modules directly. **Exit condition:** T-086 is `done` (the M1 part); later application tasks sit in the epics of their milestone.

### T-081 — Keep-awake port
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-054, T-040
**Requirements:** REQ-PERF-008, REQ-QUAL-005
**Spec:** ARCHITECTURE.md §7.2, §7.3 (KeepAwake)
**Scope:** Port `KeepAwake`, double `FakeKeepAwake`, contract suite, line in `ports.txt`.
**Tests first:** `contract.KeepAwake` (idempotent on and off, last call wins).
**Acceptance criteria:**
- AC1 The contract suite passes against the double; the architecture test passes.
**Verified by:** agent — label runs `contract` and `architecture`.

### T-082 — Facade, modes and project session
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-073, T-077, T-078, T-080, T-081
**Requirements:** REQ-EDIT-020, REQ-PERF-002, REQ-PERF-008, REQ-ARCH-016, REQ-ARCH-014
**Spec:** ARCHITECTURE.md §5.14, §8 (a), (b) step 5, (f), §10
**Scope:** `AppFacade`, `AppMode` (`LibraryMode`, `EditMode`, `PerformanceMode`), `ProjectSession` (project, `CompiledSurface`, `Engine`), `AppFacade::pointer`, `wheel`, `pullFrame`, `enterPerformance`, `enterEdit` as flow (f) describes, and `AppFacade::openProjectFromMemory(model::Project)`, which opens a project held in memory (used by M1 and tests). Every behaviour arrives through constructor injection.
**Tests first:** `Performance Mode offers no editing operation`, `enterPerformance sets keep-awake on and enterEdit sets it off`, `enterEdit cancels active pointers`, `pointer in Performance Mode reaches the engine`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-083 — Device settings values
**Stage:** 1
**Epic:** E-22
**Module:** `ms_storage`
**Depends on:** T-058
**Requirements:** REQ-CONN-012, REQ-DATA-019
**Spec:** DATA_MODEL.md §9.2, §12.3 (settings value types); ARCHITECTURE.md §5.12
**Scope:** Creates `modules/storage`. `DeviceSettings` and its parts (`StoredEndpointRef` and the value types of DATA_MODEL.md §12.3) as plain data with equality. Out of scope: files (T-109).
**Tests first:** `settings compare by value`, `a project port map is keyed by project and logical port`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-084 — MIDI wiring: router sink and inbound dispatcher
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-044, T-082, T-083
**Requirements:** REQ-MAP-002, REQ-CONN-011, REQ-CONN-012, REQ-ARCH-012, REQ-NFR-002
**Spec:** ARCHITECTURE.md §5.14, §8 (a), (b); MIDI_SPEC.md §12.1, §15.1; DATA_MODEL.md §10.4 (MVP build and logical ports)
**Scope:** `RouterSink` (`MidiEventSink` → encoder → `Router::send`; monitor recording comes in E-21), `InboundDispatcher` (`RoutedMidiHandler` → `Engine::applyIncoming`), the `PortMap` built from `DeviceSettings`. An MVP build maps only the project's default logical port (`defaults.port`); other declared ports are kept in the project and not mapped.
**Tests first:** with routing fakes: `a gesture reaches the fake sender as bytes`, `inbound bytes change the value store`, `an MVP build maps only the default port`, `changing the endpoint of the default port re-applies the port map`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
- AC2 An integration test (`tests_integration`, label `integration`) plays a gesture to a `RecordingMidiSender` and an inbound message back to the screen values.
**Verified by:** agent — module tests of `application`; `ctest --preset macos-debug -L integration -LE adapter`.

### T-085 — Virtual ports at start-up, port status and notices
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-084
**Requirements:** REQ-CONN-006, REQ-CONN-015, REQ-CONN-017, REQ-UX-002
**Spec:** ARCHITECTURE.md §8 (e); MIDI_SPEC.md §12.3, §12.4; UI_UX_SPEC.md §11 (UX-NOTE rules), §11.6 (notice codes)
**Scope:** The app's virtual source and destination created at start-up; `Router::statusChanged` → `UserNotice` values with the codes of §11.6 for missing and unmapped ports; status queries for the connections screen.
**Tests first:** `virtual endpoints exist after start-up`, `unplugging the mapped endpoint raises the §11.6 notice`, `reconnect clears it`, `an unmapped default port raises its notice`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-086 — Suspend and resume
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-085, T-041
**Requirements:** REQ-NFR-004, REQ-PERF-008
**Spec:** ARCHITECTURE.md §8 (g); MIDI_SPEC.md §13
**Scope:** `AppFacade::suspend` and `resume` without storage (saving is added in T-123): keep-awake off and restored, network session re-asserted, `Router::refresh`, status emitted. MIDI handles stay open across suspend.
**Tests first:** with fakes: `resume reopens a handle that reports gone`, `resume in Performance Mode restores keep-awake`, `resume re-enables the network session`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

## E-16 — Presentation: display lists and surface models

**Goal:** every MVP control type paints through its painter, and the Performance surface, notices and the minimal connections screen exist as GUI-free models. **Exit condition:** T-092 is `done`.

### T-087 — Fader and button painters
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-027
**Requirements:** REQ-CTRL-003, REQ-CTRL-004, REQ-CTRL-005, REQ-CTRL-006, REQ-UX-007, REQ-QUAL-007
**Spec:** DESIGN_SYSTEM.md §2, §11.0, §11.3, §11.4; UI_UX_SPEC.md §7
**Scope:** Fader painter (both orientations, fill origin) and button painter (momentary, toggle, trigger looks).
**Tests first:** snapshot tests per state and value; R4/R5 rule tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed.
**Verified by:** agent — module tests of `presentation`.

### T-088 — Drum pad, label and group painters and painter registration
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-087, T-028
**Requirements:** REQ-CTRL-008, REQ-CTRL-013, REQ-CTRL-015, REQ-CFG-025, REQ-UX-007, REQ-ARCH-006
**Spec:** DESIGN_SYSTEM.md §6.4, §11.6, §11.11, §11.13; ARCHITECTURE.md §14.1
**Scope:** Drum pad, label (text size, weight and alignment from the style) and group painters; `registerBuiltinPainters` registering the seven MVP painters (knob, fader, button, XY pad, drum pad, label, group).
**Tests first:** snapshot tests per state; `label draws each alignment and weight`; `registerBuiltinPainters registers exactly the seven MVP types`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed.
**Verified by:** agent — module tests of `presentation`.

### T-089 — Performance surface model: layout and visuals
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-082, T-088
**Requirements:** REQ-PERF-001, REQ-PERF-004, REQ-ARCH-013, REQ-ARCH-014, REQ-ARCH-015, REQ-UX-007
**Spec:** UI_UX_SPEC.md §6 (UX-PERF rules); ARCHITECTURE.md §8 (b) step 5; DESIGN_SYSTEM.md §2 (R3, R7, R8)
**Scope:** `PerformanceSurfaceModel`: resolved layout for the viewport, static and dynamic `DrawList`s per control with static-cache keys, `onFrame` → `AppFacade::pullFrame` → regenerate dynamic lists of changed controls only, visual states (touched, feedback).
**Tests first:** `a value change regenerates only that control's dynamic list`, `viewport change re-resolves the layout`, `touched state appears in the next frame`, UX-PERF layout rules as tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-090 — Performance surface model: multitouch routing
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-089
**Requirements:** REQ-PERF-003, REQ-LAYOUT-007
**Spec:** UI_UX_SPEC.md §8 (UX-TOUCH-01 to UX-TOUCH-10)
**Scope:** Pointer capture per pointer id, routing to the captured control, cancel handling, the UX-TOUCH rules.
**Tests first:** one test per UX-TOUCH rule; `five simultaneous pointers drive five controls independently`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-091 — Performance strip, page tabs and exit hold
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-090
**Requirements:** REQ-PERF-005, REQ-PERF-007, REQ-EDIT-019, REQ-LAYOUT-012
**Spec:** UI_UX_SPEC.md §6 (strip, page tabs, exit gesture), §1.1; DESIGN_SYSTEM.md §7.5, §12
**Scope:** The Performance strip and page tabs (44 pt high), one-tap page switch, the exit hold gesture with its progress state.
**Tests first:** the UX-PERF rules for strip, tabs and exit; `tabs are 44 pt high`, `exit requires the full hold`, `a released hold does not exit`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-092 — Notice model and minimal connections model
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-085, T-089
**Requirements:** REQ-CONN-001, REQ-CONN-011, REQ-CONN-017, REQ-UX-002
**Spec:** UI_UX_SPEC.md §9.1 (UX-CONN-01 to UX-CONN-03), §11 (UX-NOTE rules), §11.6
**Scope:** `NoticeModel` (queue, priority, dismissal per UX-NOTE) and a first `ConnectionsModel`: endpoint lists and input and output selection for the default logical port.
**Tests first:** UX-NOTE rules as tests; UX-CONN-01 to UX-CONN-03 as tests; `selecting an endpoint maps the default port`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

## E-17 — UI adapter: shell and Performance Mode

**Goal:** the app plays a surface on iPad and Mac in both directions (milestone M1). **Exit condition:** T-098 is `done`.

### T-093 — Look and feel and application chrome
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-029, T-062
**Requirements:** REQ-UX-001, REQ-UX-003, REQ-UX-005, REQ-ARCH-020
**Spec:** DESIGN_SYSTEM.md §12, §15.3; ARCHITECTURE.md §5.18
**Scope:** `MsLookAndFeel` built from resolved tokens, `AppChrome` (bars and buttons of §12).
**Tests first:** adapter tests: `every look-and-feel colour comes from a token`; golden of the chrome bar.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass; `colour_literal_check` passes.
**Verified by:** agent — AC1.

### T-094 — Main window, keep-awake and scheduler
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-093, T-081
**Requirements:** REQ-PERF-008, REQ-LAYOUT-006, REQ-LAYOUT-011
**Spec:** ARCHITECTURE.md §5.18, §7.3 (KeepAwake); PLATFORM_SUPPORT.md (keep-awake)
**Scope:** `MainWindow` (resizable on macOS with live re-fit, full screen on iPadOS), `JuceKeepAwake`.
**Tests first:** adapter test: `contract.KeepAwake` against `JuceKeepAwake`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
**Verified by:** agent — AC1.

### T-095 — Performance view and window chrome
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-094, T-091
**Requirements:** REQ-PERF-001, REQ-PERF-003, REQ-PERF-007, REQ-LAYOUT-003, REQ-LAYOUT-006, REQ-ARCH-015
**Spec:** ARCHITECTURE.md §5.18, §8 (a), (b) step 5; UI_UX_SPEC.md §6
**Scope:** `PerformanceView`: one `ControlView` per control from `PerformanceSurfaceModel`, frame tick to `onFrame`, strip and tabs; on iPadOS the window chrome through JUCE's kiosk mode only (no Objective-C++ in `ui_juce`); gaps follow the ADR decided in T-052.
**Tests first:** adapter tests: `view creates one ControlView per control`, `rotation re-resolves the layout`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
- AC2 No `.mm` file exists under `adapters/ui_juce`.
**Verified by:** agent — AC1, AC2.

### T-096 — Minimal connections view and notice banner
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-092, T-095
**Requirements:** REQ-CONN-001, REQ-CONN-011, REQ-CONN-017
**Spec:** UI_UX_SPEC.md §9.1, §11
**Scope:** `ConnectionsView` over the minimal `ConnectionsModel`; notice banner over `NoticeModel` in `AppChrome`.
**Tests first:** adapter test: `selecting an endpoint in the view calls the model`; goldens of the connections screen and a notice.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-097 — Composition root with a demonstration surface
**Stage:** 1
**Epic:** E-17
**Module:** `app`
**Depends on:** T-086, T-096, T-021, T-042, T-045
**Requirements:** REQ-ARCH-016, REQ-ARCH-004, REQ-PLAT-001, REQ-PLAT-002, REQ-PLAT-007, REQ-PLAT-008
**Spec:** ARCHITECTURE.md §5.19, §8; TESTING.md (`app` tests)
**Scope:** `CompositionRoot` constructs every real implementation and injects it; a temporary in-code demonstration project (one page with every MVP control type) opened through the in-memory open operation of T-082 straight into Performance Mode, with Edit Mode unavailable; removed in T-115.
**Tests first:** integration test: `composition root starts, plays one gesture to a virtual destination and shuts down`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
- AC2 `ios-device` build installs and launches from the command line.
**Verified by:** agent — AC1, AC2.

### T-098 — Milestone M1 device check
**Stage:** 1
**Epic:** E-17
**Module:** docs
**Depends on:** T-097
**Requirements:** REQ-PERF-001, REQ-PERF-003, REQ-PERF-004, REQ-PERF-005, REQ-PERF-007, REQ-PERF-008, REQ-LAYOUT-003, REQ-LAYOUT-007, REQ-LAYOUT-008, REQ-LAYOUT-011, REQ-MIDI-014
**Spec:** TESTING.md (DT-02, DT-03, DT-12, DT-19; device-test template)
**Scope:** The owner plays the demonstration surface on the iPad and the Mac with a USB MIDI device and a DAW. Results in `docs/device-tests/`.
**Tests first:** — (check: one verdict per scenario).
**Acceptance criteria:**
- AC1 DT-02 and DT-03 PASS with the app instead of `gate_bench`.
- AC2 DT-12 PASS (five or more controls at once).
- AC3 DT-19 PASS (exit hold, display stays awake, orientation change, window chrome).
**Verified by:** human on device — DT-02, DT-03, DT-12, DT-19.

## E-14 — Storage

**Goal:** projects, runtime state and settings are read, validated, migrated and written atomically, and the app opens surfaces from project files (milestone M2). **Exit condition:** T-116 is `done`.

### T-099 — Project codec: read stage
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-083, T-065
**Requirements:** REQ-DATA-020, REQ-DATA-021, REQ-DATA-026, REQ-ARCH-023
**Spec:** DATA_MODEL.md §1, §10.1, §11.1 (stage 0), §11.2; ARCHITECTURE.md §5.12, §11
**Scope:** `ProjectCodec` skeleton with nlohmann/json linked privately: size limit, UTF-8, JSON syntax, duplicate keys, `format`, `schemaVersion`. Every refusal is an `Error` of category validation carrying `E_*` issues.
**Tests first:** one fixture per stage-0 code (`E_FILE_TOO_LARGE`, `E_ENCODING`, `E_JSON_SYNTAX`, `E_DUPLICATE_KEY`, `E_NOT_A_PROJECT`, `E_VERSION_INVALID`); `no nlohmann header is visible in public headers` (architecture test).
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-100 — Migration framework
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-099
**Requirements:** REQ-DATA-021, REQ-DATA-022, REQ-DATA-023
**Spec:** DATA_MODEL.md §10.1, §10.2, §10.5; ARCHITECTURE.md §14.5
**Scope:** `Migrator` with an ordered list of `Migration`s over JSON (empty for version 1), `kCurrentSchemaVersion`; a newer file is refused with the single issue `E_VERSION_NEWER`; `E_MIGRATION_FAILED`; `W_MIGRATION_LOSSY`.
**Tests first:** with a test-only migration from version 0: `an older file migrates`, `a failing step gives E_MIGRATION_FAILED`, `a newer file gives exactly one issue E_VERSION_NEWER`, `lossy migration warns`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-101 — Structural validation: document level
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-100
**Requirements:** REQ-DATA-002, REQ-DATA-003, REQ-DATA-011, REQ-DATA-020, REQ-DATA-026
**Spec:** DATA_MODEL.md §3.1–§3.5, §6.1, §7.1, §11.1 (stage 1), §11.2
**Scope:** Hand-written stage-1 checks for top level, `meta`, `ports`, `defaults`, `theme`, `layoutVariants` and `presets`, collecting up to 100 issues with JSON Pointer paths.
**Tests first:** fixtures for `E_TYPE`, `E_REQUIRED`, `E_UNKNOWN_KEY`, `E_ENUM`, `E_RANGE`, `E_PATTERN`, `E_LENGTH`, `E_UNIQUE` at document level, each with its path.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-102 — Structural validation: pages, controls and placements
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-101
**Requirements:** REQ-DATA-004, REQ-DATA-005, REQ-DATA-006, REQ-DATA-026
**Spec:** DATA_MODEL.md §3.5, §3.6, §6.2, §11.1 (stage 1); ARCHITECTURE.md §5.12
**Scope:** Stage-1 checks of pages, page layouts and placements, and of the type-independent structure of a control: `id`, `type` (a string; whether it is registered is a registry rule), `name`, `props` object, `style` object, `bindings` array, `children` array. `storage` has no table of control types and never inspects the content of `props` or `style`.
**Tests first:** fixtures for the stage-1 codes at page, placement and control level, each with its path; `unknown props keys pass stage 1`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
- AC2 No control type name appears in `modules/storage/src` (grep in the test).
**Verified by:** agent — module tests of `storage`.

### T-103 — Structural validation: bindings and build support
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-102
**Requirements:** REQ-DATA-007, REQ-DATA-025, REQ-DATA-026
**Spec:** DATA_MODEL.md §5.1, §5.3, §10.4, §11.1 (stage 1), §11.2
**Scope:** Every binding checked in full (fields, per-message fields, conditional rules, `E_NOT_ALLOWED`, `E_UNKNOWN_MESSAGE_TYPE`); `E_MESSAGE_NOT_SUPPORTED` for message types without an alternative in this build; `E_FEATURE_NOT_SUPPORTED` for the binding fields the MVP model has no member for (`outputPort`, `inputPort`, `relative`, `maxRate`).
**Tests first:** one fixture per listed code with its path; `an MVP build rejects each of the four binding fields`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-104 — Decode pipeline
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-103
**Requirements:** REQ-DATA-025, REQ-DATA-026, REQ-DATA-027
**Spec:** DATA_MODEL.md §11.1, §12.3; ARCHITECTURE.md §8 (d)
**Scope:** `ProjectCodec::decode`: stages 0 and 1, then the `model` factories (descriptor-guided choice of the `PropertyValue` alternative), then `registry::validate`; `LoadedProject` with warnings; a file is accepted only without errors.
**Tests first:** `minimal example decodes`, `a stage-2a fault is reported with the JSON path`, `warnings do not block loading`, `any error loads nothing`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-105 — Canonical encoding and round trip
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-104
**Requirements:** REQ-DATA-001, REQ-DATA-019, REQ-DATA-020, REQ-DATA-021
**Spec:** DATA_MODEL.md §3.8, §12.3
**Scope:** `ProjectCodec::encode` in the canonical layout of §3.8 (key order, indentation, number format, final newline; `bindings` only for types with value channels, `children` only for `group`); no device-specific data.
**Tests first:** `encode(decode(f)) == f` byte for byte for `docs/examples/minimal.midisurface` and `docs/examples/mixer.midisurface`; `decode(encode(p)) == p` for generated projects; `encoded file contains no endpoint data`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass with byte identity for both examples.
**Verified by:** agent — module tests of `storage`.

### T-106 — Schema agreement and code fixtures
**Stage:** 1
**Epic:** E-14
**Module:** build
**Depends on:** T-105, T-075
**Requirements:** REQ-DATA-020, REQ-DATA-025, REQ-DATA-026, REQ-CTRL-017, REQ-CFG-001
**Spec:** DATA_MODEL.md §11.2, §12.4 (`SchemaMatchesRegistry`), §13.2; TESTING.md (schema check)
**Scope:** In `tests/integration/`: `SchemaMatchesRegistry` (for every registered type the schema defines the same `props` keys, value types, defaults, constraints, `style` keys and binding sources; the schema may define more); a fixture directory with one invalid file per code of §11.2, each decoded with the registry of `registerBuiltinControls` and expected to report exactly that code.
**Tests first:** the two tests themselves, first run with one deliberately wrong descriptor to see them fail.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration -LE adapter` passes.
- AC2 Every code of §11.2 that an MVP build can raise has a fixture.
**Verified by:** agent — AC1, AC2.

### T-107 — Project repository
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-105
**Requirements:** REQ-DATA-001, REQ-DATA-013, REQ-DATA-015, REQ-QUAL-005
**Spec:** ARCHITECTURE.md §7.3 (ProjectRepository), §5.12; DATA_MODEL.md §1, §10.2 (backup of migrated files)
**Scope:** Port `ProjectRepository` (`list`, `load`, `save`, `remove`), `ProjectSummary`, `InMemoryProjectRepository`, `FileProjectRepository` (temporary file plus rename; migrated files keep a `<projectId>.v<old>.bak` backup). A project is stored as `<projectId>.midisurface`; project ids are compared ignoring ASCII case (DATA_MODEL.md §1, "Project file name"). Line in `ports.txt`.
**Tests first:** `contract.ProjectRepository` against both implementations (`save then load is equal`, `list shows name and modifiedAt`, `remove deletes`, `an interrupted save leaves the old file intact` with a failure-injecting file system hook).
**Acceptance criteria:**
- AC1 The contract suite passes against both implementations.
- AC2 DATA_MODEL.md §1 names the file name rule.
**Verified by:** agent — label run `contract`.

### T-108 — Runtime state store
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-107
**Requirements:** REQ-DATA-024, REQ-DATA-015, REQ-QUAL-005
**Spec:** DATA_MODEL.md §9.1; ARCHITECTURE.md §7.3 (RuntimeStateStore)
**Scope:** `RuntimeState`, port `RuntimeStateStore`, `InMemoryRuntimeStateStore`, `FileRuntimeStateStore` (atomic), line in `ports.txt`. An unreadable state file is ignored with a warning.
**Tests first:** `contract.RuntimeStateStore` against both (`round trip`, `missing file gives empty state`, `corrupt file gives empty state and a warning`).
**Acceptance criteria:**
- AC1 The contract suite passes against both implementations.
**Verified by:** agent — label run `contract`.

### T-109 — Settings store
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-108
**Requirements:** REQ-CONN-012, REQ-DATA-015, REQ-QUAL-005
**Spec:** DATA_MODEL.md §9.2; ARCHITECTURE.md §7.3 (SettingsStore)
**Scope:** Port `SettingsStore`, `InMemorySettingsStore`, `FileSettingsStore` (atomic; an invalid file is renamed aside and defaults are used, as §9.2 states), line in `ports.txt`.
**Tests first:** `contract.SettingsStore` against both (`round trip`, `invalid file is renamed and defaults load`).
**Acceptance criteria:**
- AC1 The contract suite passes against both implementations.
**Verified by:** agent — label run `contract`.

### T-110 — Application paths and scheduler ports
**Stage:** 1
**Epic:** E-14
**Module:** `ms_application`
**Depends on:** T-081
**Requirements:** REQ-QUAL-005, REQ-QUAL-020, REQ-DATA-013
**Spec:** ARCHITECTURE.md §7.2, §7.3 (AppPaths, Scheduler)
**Scope:** Ports `AppPaths` and `Scheduler`, doubles `TempDirAppPaths` and `ManualScheduler`, contract suites, lines in `ports.txt`.
**Tests first:** `contract.AppPaths` (directories exist and differ), `contract.Scheduler` (posted work runs on main, delayed work after its delay, cancel prevents running, `waitForBackgroundIdle` returns when idle).
**Acceptance criteria:**
- AC1 Both contract suites pass against the doubles.
**Verified by:** agent — label run `contract`.

### T-111 — Open a project from the repository
**Stage:** 1
**Epic:** E-14
**Module:** `ms_application`
**Depends on:** T-086, T-109, T-110
**Requirements:** REQ-DATA-022, REQ-DATA-023, REQ-DATA-024, REQ-DATA-026, REQ-CFG-011
**Spec:** ARCHITECTURE.md §8 (d); DATA_MODEL.md §9.1; UI_UX_SPEC.md §11.6
**Scope:** `AppFacade::openProject(id)`: load on the background, compile, restore values from runtime state (control defaults where none), current page, port map from settings; refusals become notices with the §11.6 codes; library state during loading.
**Tests first:** with in-memory stores: `open restores saved values`, `missing state uses defaults`, `a newer file shows the version notice and stays in the library`, `an invalid file shows the first issue path`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-112 — JUCE application paths and scheduler
**Stage:** 1
**Epic:** E-14
**Module:** `ms_ui_juce`
**Depends on:** T-094, T-110
**Requirements:** REQ-DATA-013, REQ-QUAL-006
**Spec:** ARCHITECTURE.md §5.18, §7.3
**Scope:** `JuceAppPaths` (application support directories on macOS and iOS) and `JuceScheduler` (message thread and one background worker).
**Tests first:** adapter tests: `contract.AppPaths` and `contract.Scheduler` against the JUCE implementations.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
**Verified by:** agent — AC1.

### T-113 — Library model: list and open
**Stage:** 1
**Epic:** E-14
**Module:** `ms_presentation`
**Depends on:** T-092, T-111
**Requirements:** REQ-DATA-012
**Spec:** UI_UX_SPEC.md §3 (UX-LIB rules for listing and opening)
**Scope:** `LibraryModel` showing the project list (name, modified time, sort order) and opening a project; empty-library state.
**Tests first:** the UX-LIB rules for list, sort, empty state and open as tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-114 — Library view: list and open
**Stage:** 1
**Epic:** E-14
**Module:** `ms_ui_juce`
**Depends on:** T-112, T-113
**Requirements:** REQ-DATA-012, REQ-LAYOUT-007, REQ-LAYOUT-008
**Spec:** UI_UX_SPEC.md §3; DESIGN_SYSTEM.md §12
**Scope:** `LibraryView` over the list-and-open part of `LibraryModel`.
**Tests first:** adapter test `tapping a row opens it`; goldens of the empty and filled library.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-115 — Composition root with storage; demonstration surface removed
**Stage:** 1
**Epic:** E-14
**Module:** `app`
**Depends on:** T-114
**Requirements:** REQ-DATA-013, REQ-ARCH-016, REQ-PLAT-008
**Spec:** ARCHITECTURE.md §5.19
**Scope:** `CompositionRoot` constructs the file stores in the directories of `JuceAppPaths` and starts in the library; the demonstration project of T-097 is deleted.
**Tests first:** integration test: `start, open a project file from a temporary directory, play one gesture, quit`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
- AC2 No demonstration project remains in `app/` (grep in the test).
**Verified by:** agent — AC1, AC2.

### T-116 — Milestone M2 device check
**Stage:** 1
**Epic:** E-14
**Module:** docs
**Depends on:** T-115
**Requirements:** REQ-DATA-013, REQ-DATA-025, REQ-DATA-026
**Spec:** TESTING.md (DT-02, DT-03; device-test template)
**Scope:** The owner copies `docs/examples/mixer.midisurface` and one invalid file into the app's projects directory on iPad and Mac, opens both, and plays the mixer with a USB MIDI device.
**Tests first:** — (check: verdicts recorded).
**Acceptance criteria:**
- AC1 DT-02 and DT-03 PASS with the mixer loaded from its file.
- AC2 The invalid file is refused with a notice naming its failing location, without a crash.
**Verified by:** human on device — DT-02, DT-03 (with a project file).

## E-18 — Editing core

**Goal:** every MVP edit is a validated, undoable command, and edits are saved automatically. **Exit condition:** T-123 is `done`.

### T-117 — Edit commands, history and selection
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-080
**Requirements:** REQ-EDIT-014, REQ-EDIT-007
**Spec:** ARCHITECTURE.md §5.11, §7.4 (`EditCommand`), §8 (c), ADR-04; UI_UX_SPEC.md §5.3 (UX-SEL rules)
**Scope:** Creates `modules/editing`. `EditCommand`, `DocumentHistory` (snapshots, ≥ 100 steps, `CoalesceKey` replaces the top entry, a command with an error issue is refused and history is unchanged), `Selection`.
**Tests first:** `101 commands keep 100 undo steps`, `coalesced commands undo in one step`, `a failing command leaves history unchanged`, `redo is cleared by a new command`, UX-SEL rules that are model rules.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-118 — Add, delete, move and resize commands
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-117
**Requirements:** REQ-EDIT-001, REQ-EDIT-003, REQ-EDIT-004, REQ-EDIT-013, REQ-CTRL-015
**Spec:** ARCHITECTURE.md §5.11; UI_UX_SPEC.md §5.5 (UX-EDIT rules for these operations); DATA_MODEL.md §6.2
**Scope:** `AddControlCommand` (type defaults from the registry, new unique id), `DeleteControlsCommand` (a group with its children), `MoveControlsCommand`, `ResizeControlCommand`; each through the model factories and `registry::validate`.
**Tests first:** `add uses the type's default size`, `deleting a group deletes its children`, `moving a group moves its children`, `resizing below the minimum is refused or clamped as UX-EDIT states`.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-119 — Property and binding commands
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-118
**Requirements:** REQ-EDIT-015, REQ-EDIT-016, REQ-EDIT-017, REQ-CFG-002, REQ-CFG-003, REQ-CFG-004, REQ-CFG-005, REQ-CFG-025, REQ-CFG-022
**Spec:** ARCHITECTURE.md §5.11; DATA_MODEL.md §4, §5.1, §7.2
**Scope:** `SetPropertyCommand` (name, label, position and size as numbers, props, style including label font and alignment) and `SetBindingCommand` (add, change, remove a binding); multi-selection applies to every selected control that supports the property.
**Tests first:** `setting a property on two controls is one undo step`, `an invalid value is refused with its issue`, `adding a third binding to a channel keeps the others`, `label alignment change round-trips through undo`.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-120 — Page commands
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-118
**Requirements:** REQ-EDIT-018, REQ-EDIT-005
**Spec:** ARCHITECTURE.md §5.11; UI_UX_SPEC.md §5.7 (UX-PAGE rules)
**Scope:** `AddPageCommand`, `RenamePageCommand`, `MovePageCommand`, `DeletePageCommand` and `SetGridCommand` (the grid of the layout variant), as ARCHITECTURE.md §5.11 lists them.
**Tests first:** `the last page cannot be deleted`, `reorder keeps page ids`, `grid size change is undoable`, UX-PAGE rules that are model rules.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass; §5.11 lists the new command names.
**Verified by:** agent — module tests of `editing`.

### T-121 — Clipboard, paste and duplicate
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-119
**Requirements:** REQ-EDIT-010, REQ-EDIT-011
**Spec:** ARCHITECTURE.md §5.11; UI_UX_SPEC.md §5.5 (copy, paste, duplicate rules)
**Scope:** `Clipboard` (controls with bindings and children), `PasteControlsCommand` with id remapping onto the same page, another page or another project; duplicate as copy plus paste with the offset of UX-EDIT.
**Tests first:** `paste remaps every id including children and bindings`, `paste into another project keeps bindings`, `duplicate offsets as specified`, `paste outside the canvas is clamped into it`.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-122 — Editing through the facade
**Stage:** 1
**Epic:** E-18
**Module:** `ms_application`
**Depends on:** T-111, T-120, T-121
**Requirements:** REQ-EDIT-014, REQ-EDIT-020, REQ-PERF-002
**Spec:** ARCHITECTURE.md §8 (c), (f)
**Scope:** `AppFacade::execute(command, key)`, `undo`, `redo`, entering Edit Mode from the library and from Performance Mode; after each accepted command the surface is recompiled and values of unchanged channels are kept.
**Tests first:** `execute in Performance Mode is refused`, `undo restores the previous document and recompiles`, `values survive a recompile`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-123 — Autosave and state saving
**Stage:** 1
**Epic:** E-18
**Module:** `ms_application`
**Depends on:** T-122
**Requirements:** REQ-DATA-014, REQ-DATA-015, REQ-DATA-024
**Spec:** ARCHITECTURE.md §8 (c), (f), (g); DATA_MODEL.md §9.1
**Scope:** `Autosaver`: a save starts no later than 2 s after an edit, coalesces bursts, runs on the background through `Scheduler`; saves immediately on entering Performance Mode and on suspend; runtime state saved on suspend and on project close.
**Tests first:** with `ManualScheduler` and `ManualClock`: `a save starts within 2 s of an edit`, `ten edits in 1 s give one save`, `suspend saves document and state`, `a failed save raises the §11.6 notice and retries`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

## E-19 — Edit Mode user interface

**Goal:** a surface can be built, configured, bound and learned by touch on iPad and by mouse and keyboard on Mac (milestone M3). **Exit condition:** T-137 is `done`.

### T-124 — Editor canvas model: drawing, hit testing and selection
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-089, T-122
**Requirements:** REQ-EDIT-007, REQ-EDIT-020, REQ-ARCH-015
**Spec:** UI_UX_SPEC.md §5.1 (UX-CANVAS rules), §5.2 (UX-HIT rules), §5.3 (UX-SEL rules)
**Scope:** `EditorCanvasModel`: the same control `DrawList`s as Performance Mode, selection overlay, handles, grid, tap and modifier selection, marquee.
**Tests first:** UX-CANVAS, UX-HIT and UX-SEL rules as tests; `edit and performance draw lists of a control are equal`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-125 — Editor canvas model: move, resize and snapping
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-124
**Requirements:** REQ-EDIT-003, REQ-EDIT-004, REQ-EDIT-006, REQ-LAYOUT-012
**Spec:** UI_UX_SPEC.md §5.4 (UX-GEST rules), §5.5 (UX-EDIT rules for move and resize), §5.6 (UX-SNAP rules); ARCHITECTURE.md §8 (c)
**Scope:** Gesture state machine (idle, pressing, dragging, resizing, marquee), `MoveControlsCommand` and `ResizeControlCommand` with one `CoalesceKey` per gesture, snapping on and off, minimum size, canvas scroll by wheel.
**Tests first:** UX-GEST and UX-SNAP rules as tests; `one drag is one undo step`, `snap off moves freely`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-126 — Palette and toolbar models
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-125
**Requirements:** REQ-EDIT-001, REQ-EDIT-002, REQ-EDIT-005, REQ-EDIT-014, REQ-UX-002
**Spec:** UI_UX_SPEC.md §4.3, §4.4 (UX-PAL rules), UX-EDIT-01, UX-EDIT-02
**Scope:** Palette listing the registered MVP types, add by drag onto the canvas and by tap; toolbar (mode switch, undo, redo, grid and snap, connections, monitor).
**Tests first:** UX-PAL rules and UX-EDIT-01, UX-EDIT-02 as tests; `palette lists exactly the registered types`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-127 — Inspector model
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-125
**Requirements:** REQ-EDIT-015, REQ-EDIT-016, REQ-CFG-001, REQ-CFG-002, REQ-CFG-003, REQ-CFG-004, REQ-CFG-005, REQ-CFG-009, REQ-CFG-010, REQ-CFG-011, REQ-CFG-012, REQ-CFG-013, REQ-CFG-017, REQ-CFG-018, REQ-CFG-019, REQ-CFG-020, REQ-CFG-021, REQ-CFG-025
**Spec:** UI_UX_SPEC.md §5.9 (UX-INSP rules); DATA_MODEL.md §4.1
**Scope:** `InspectorModel`: fields derived from the registry descriptors of the selection (only applicable properties), mixed values in multi-selection, numeric position and size, colour from the accent palette, label text size, weight and alignment; edits become `SetPropertyCommand`s.
**Tests first:** UX-INSP rules as tests; `a label shows text size, weight and alignment`, `a knob shows no alignment`, `mixed values show as mixed`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-128 — Binding editor model
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-127
**Requirements:** REQ-EDIT-017, REQ-CFG-022, REQ-MAP-006, REQ-MAP-007
**Spec:** UI_UX_SPEC.md §5.10 (UX-BIND rules); DATA_MODEL.md §5
**Scope:** `BindingEditorModel`: list per value channel, add, edit (message type of the MVP, channel, number, range, direction), remove; only the default logical port in an MVP build.
**Tests first:** UX-BIND rules as tests; `event messages offer no range`, `the MVP shows no port field`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-129 — Learn detector
**Stage:** 1
**Epic:** E-19
**Module:** `ms_mapping`
**Depends on:** T-068
**Requirements:** REQ-MAP-001
**Spec:** MIDI_SPEC.md §11 (state machine, qualification, LRN vectors marked MVP), §15.3 (`kLearnSettle`, `kLearnTimeout`)
**Scope:** `LearnDetector` (main thread, stateful) and `LearnCandidate`; result is message type, channel and number; it never writes ports in an MVP build; timeout reported as `learnTimedOut`.
**Tests first:** LRN-01, LRN-02, LRN-03, LRN-08, LRN-09.
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass with the listed vectors.
**Verified by:** agent — module tests of `mapping`.

### T-130 — Learn candidates through the engine
**Stage:** 1
**Epic:** E-19
**Module:** `ms_control_engine`
**Depends on:** T-129, T-073
**Requirements:** REQ-MAP-001, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §11; ARCHITECTURE.md §8 (b) step 4
**Scope:** While learn is armed, the input path pushes every channel-voice wire event as a `LearnCandidate` to its producer's UI-event queue; `Engine::pullFrame` feeds them to the `LearnDetector` in time order and reports the result in `FrameChanges`.
**Tests first:** `armed learn reports a CC within one frame after settle`, `disarmed learn pushes nothing`, `pushing candidates allocates nothing`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-131 — Learn in the editor
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-128, T-130
**Requirements:** REQ-MAP-001, REQ-EDIT-017
**Spec:** UI_UX_SPEC.md §5.11 (UX-LEARN rules), §11.6 (`learnTimedOut`); DESIGN_SYSTEM.md §11.0 (learn-armed)
**Scope:** Arm learn on a control or binding, learn-armed visual state, result written through `SetBindingCommand`, cancel and timeout.
**Tests first:** UX-LEARN rules as tests; `timeout shows learnTimedOut`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-132 — Pages and groups in the editor
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-125, T-120
**Requirements:** REQ-EDIT-018, REQ-EDIT-019, REQ-CTRL-015
**Spec:** UI_UX_SPEC.md §5.7 (UX-PAGE rules), §5.8 (UX-GRP rules)
**Scope:** Page tabs in Edit Mode with create, rename, reorder and delete; dragging controls into and out of a group; group selection and move.
**Tests first:** UX-PAGE and UX-GRP rules as tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-133 — Keyboard shortcuts and edit actions
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-126, T-121
**Requirements:** REQ-LAYOUT-009, REQ-EDIT-010, REQ-EDIT-011, REQ-EDIT-013
**Spec:** UI_UX_SPEC.md §12; UX-EDIT rules for copy, paste, duplicate, delete and select all
**Scope:** Shortcut table of §12 mapped to editor actions; the same actions from the touch context menu.
**Tests first:** one test per shortcut of §12 for Edit Mode.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-134 — Editor view and overlay
**Stage:** 1
**Epic:** E-19
**Module:** `ms_ui_juce`
**Depends on:** T-131, T-132, T-133, T-114
**Requirements:** REQ-LAYOUT-007, REQ-LAYOUT-008, REQ-LAYOUT-009, REQ-EDIT-002, REQ-ARCH-015
**Spec:** ARCHITECTURE.md §5.18, §8 (c); UI_UX_SPEC.md §4, §5
**Scope:** `EditorView` with the same `ControlView`s, `EditorOverlay` forwarding pointer (with modifiers), wheel and key events to `EditorCanvasModel`, palette and toolbar views.
**Tests first:** adapter tests: `a drag in the overlay moves a control`, `command-Z undoes`; goldens of the editor with a selection.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-135 — Inspector and binding editor views
**Stage:** 1
**Epic:** E-19
**Module:** `ms_ui_juce`
**Depends on:** T-134
**Requirements:** REQ-EDIT-015, REQ-EDIT-016, REQ-EDIT-017, REQ-CFG-025
**Spec:** UI_UX_SPEC.md §5.9, §5.10, §5.11
**Scope:** `InspectorView` and `BindingEditorView` over their models, including learn controls.
**Tests first:** adapter tests: `editing a field issues the model call`; goldens of the inspector for a knob and a label and of the binding editor.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-136 — Edit Mode in the composition root
**Stage:** 1
**Epic:** E-19
**Module:** `app`
**Depends on:** T-135, T-123
**Requirements:** REQ-EDIT-020, REQ-DATA-014
**Spec:** ARCHITECTURE.md §5.19, §8 (f)
**Scope:** Wire `EditorView`, mode switching and autosave in `CompositionRoot`.
**Tests first:** integration test: `open, add a knob, switch to Performance Mode, the file on disk contains the knob`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
**Verified by:** agent — AC1.

### T-137 — Milestone M3 device check
**Stage:** 1
**Epic:** E-19
**Module:** docs
**Depends on:** T-136
**Requirements:** REQ-EDIT-001, REQ-EDIT-002, REQ-EDIT-003, REQ-EDIT-004, REQ-EDIT-006, REQ-EDIT-007, REQ-EDIT-014, REQ-EDIT-018, REQ-EDIT-020, REQ-LAYOUT-001, REQ-LAYOUT-007, REQ-LAYOUT-008, REQ-LAYOUT-009, REQ-DATA-014
**Spec:** TESTING.md (DT-17, DT-18, DT-22)
**Scope:** The owner builds a surface by touch on the iPad and by mouse, trackpad and keyboard on the Mac, and checks autosave, termination and state restore.
**Tests first:** — (check: verdicts recorded).
**Acceptance criteria:**
- AC1 DT-17 PASS.
- AC2 DT-18 PASS.
- AC3 DT-22 PASS.
**Verified by:** human on device — DT-17, DT-18, DT-22.

## E-20 — Project library, import and export

**Goal:** the library manages projects completely and exchanges files with other devices. **Exit condition:** T-141 is `done`.

### T-138 — Library operations
**Stage:** 1
**Epic:** E-20
**Module:** `ms_application`
**Depends on:** T-123
**Requirements:** REQ-DATA-012, REQ-DATA-018
**Spec:** UI_UX_SPEC.md §3 (UX-LIB rules); ARCHITECTURE.md §5.14
**Scope:** `AppFacade` operations new (from an empty template with one page, one variant and the default port), rename, duplicate (new ids, name suffix per UX-LIB), delete (with its runtime state).
**Tests first:** `new project validates`, `duplicate gets a new project id and keeps controls`, `delete removes the state file`, `rename changes only meta.name`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-139 — File exchange port, import and export
**Stage:** 1
**Epic:** E-20
**Module:** `ms_application`
**Depends on:** T-138
**Requirements:** REQ-DATA-016, REQ-DATA-017, REQ-DATA-019, REQ-DATA-025, REQ-QUAL-005
**Spec:** ARCHITECTURE.md §7.3 (FileExchangeUi); DATA_MODEL.md §1 (import of `.json`); UI_UX_SPEC.md §3, §11.6
**Scope:** Port `FileExchangeUi`, double `ScriptedFileExchangeUi`, contract suite, line in `ports.txt`; import (decode, a new project id when the id already exists, notices with the first issue path), export (canonical bytes, file name from the project name).
**Tests first:** `contract.FileExchangeUi` (cancel is the error `user.cancelled`); `import of an invalid file adds nothing`, `import of an existing id gets a new id`, `export bytes decode to the same project`.
**Acceptance criteria:**
- AC1 Module tests of `application` and the contract suite pass.
**Verified by:** agent — module tests of `application`; label run `contract`.

### T-140 — Library model: full
**Stage:** 1
**Epic:** E-20
**Module:** `ms_presentation`
**Depends on:** T-113, T-139
**Requirements:** REQ-DATA-012, REQ-DATA-016, REQ-DATA-017, REQ-DATA-018
**Spec:** UI_UX_SPEC.md §3 (UX-LIB-01 to UX-LIB-17)
**Scope:** `LibraryModel` with new, rename, duplicate, delete with confirmation, import, export and entry to the connections screen.
**Tests first:** every UX-LIB rule not covered by T-113 as a test.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass; every UX-LIB rule has a test.
**Verified by:** agent — module tests of `presentation`.

### T-141 — File exchange and library views
**Stage:** 1
**Epic:** E-20
**Module:** `ms_ui_juce`
**Depends on:** T-140
**Requirements:** REQ-DATA-016, REQ-DATA-017, REQ-PLAT-008
**Spec:** ARCHITECTURE.md §5.18, §7.3 (FileExchangeUi); UI_UX_SPEC.md §3
**Scope:** `JuceFileExchangeUi` (system file chooser and share sheet, no cloud API) and the full `LibraryView`.
**Tests first:** adapter tests: `contract.FileExchangeUi` non-interactive cases against `JuceFileExchangeUi`; goldens of the library actions.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

## E-21 — MIDI monitor, logging and settings

**Goal:** incoming and outgoing MIDI is visible, logs are written, and device settings are editable. **Exit condition:** T-146 is `done`.

### T-142 — MIDI monitor rings
**Stage:** 1
**Epic:** E-21
**Module:** `ms_diagnostics`
**Depends on:** T-054, T-012, T-013
**Requirements:** REQ-MAP-010, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §14.1, §14.2, §15.3 (`kMonitorRingCapacity`, `kMonitorHistory`, `kMonitorInlineBytes`, `kMaxProducerSlots`); ARCHITECTURE.md §5.13
**Scope:** Creates `modules/diagnostics`. `MidiMonitor`, `MonitorEntry` (time, direction, logical port, event or inline bytes, compiled binding index and surface generation; no `model` ids), `Direction`, `ProducerSlot` (one lock-free ring per producer, drop counter), draining into a bounded history on the main thread.
**Tests first:** `entries of one producer keep order`, `a full ring counts drops`, `history keeps the last kMonitorHistory entries`; stress: `kMaxProducerSlots` producers for 10 s.
**Acceptance criteria:**
- AC1 Module tests of `diagnostics` pass.
- AC2 Stress under TSan of `diagnostics` passes.
**Verified by:** agent — AC1, AC2.

### T-143 — Log sinks
**Stage:** 1
**Epic:** E-21
**Module:** `ms_diagnostics`
**Depends on:** T-142
**Requirements:** REQ-QUAL-005
**Spec:** ARCHITECTURE.md §5.13, §7.3 (Logger)
**Scope:** `RingLogSink` (in-memory, bounded) and `StreamLogSink` (to an `std::ostream` provided by the composition root).
**Tests first:** `contract.Logger` against both sinks; `ring keeps the newest lines`.
**Acceptance criteria:**
- AC1 The contract suite passes against both sinks.
**Verified by:** agent — label run `contract`.

### T-144 — Monitor recording in the MIDI wiring
**Stage:** 1
**Epic:** E-21
**Module:** `ms_application`
**Depends on:** T-142, T-123
**Requirements:** REQ-MAP-010, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §14.2; ARCHITECTURE.md §5.13, §8 (a), (b)
**Scope:** `RouterSink` records outgoing and `InboundDispatcher` records incoming entries in their producer slots, with the compiled binding index and generation where a binding matched.
**Tests first:** `a gesture produces one out entry per message`, `an inbound message produces an in entry with its binding index`, `recording allocates nothing`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-145 — Monitor and settings models
**Stage:** 1
**Epic:** E-21
**Module:** `ms_presentation`
**Depends on:** T-144, T-140
**Requirements:** REQ-MAP-010, REQ-CONN-012, REQ-DEV-010
**Spec:** UI_UX_SPEC.md §9.2 (UX-MON rules), §9.3 (UX-SET rules), §9.4; MIDI_SPEC.md §14.3; ARCHITECTURE.md §5.15
**Scope:** `MonitorModel` (rows drained once per frame, control and binding names resolved from the current compiled surface, rows of an older generation without names, filters and format of §14.3, pause, clear) and `SettingsModel` (default endpoints, app version, build, project format version, licence notices from `BuildInfo`).
**Tests first:** UX-MON and UX-SET rules as tests; `an entry of an older generation shows no name`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-146 — Monitor and settings views
**Stage:** 1
**Epic:** E-21
**Module:** `ms_ui_juce`
**Depends on:** T-145, T-134
**Requirements:** REQ-MAP-010
**Spec:** UI_UX_SPEC.md §9.2, §9.3
**Scope:** `MonitorView` and `SettingsView` over their models.
**Tests first:** goldens of the monitor with in and out rows and of the settings screen.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

## E-15 — Routing and connections

**Goal:** every MVP transport is reachable from the connections screen, and mapping survives restarts and reconnections (milestone M4). **Exit condition:** T-151 is `done`.

### T-147 — Connection actions and persisted port maps
**Stage:** 1
**Epic:** E-15
**Module:** `ms_application`
**Depends on:** T-111
**Requirements:** REQ-CONN-003, REQ-CONN-004, REQ-CONN-012, REQ-CONN-016, REQ-CONN-017
**Spec:** MIDI_SPEC.md §12.3–§12.5; ARCHITECTURE.md §8 (e); DATA_MODEL.md §9.2
**Scope:** Network session enable, peer list, connect and disconnect; Bluetooth pairing entry; every port-map change saved through `SettingsStore`; on reconnect, a match by name updates the stored identifier.
**Tests first:** with fakes: `mapping is saved and restored after restart`, `a name match updates the stored identifier`, `enabling the network session is remembered`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-148 — Connections model: complete
**Stage:** 1
**Epic:** E-15
**Module:** `ms_presentation`
**Depends on:** T-147, T-092
**Requirements:** REQ-CONN-001, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-CONN-017
**Spec:** UI_UX_SPEC.md §9.1 (UX-CONN-04 to UX-CONN-09); DESIGN_SYSTEM.md §11.0 (disconnected badge)
**Scope:** `ConnectionsModel`: Bluetooth pairing row, network session rows (enable, peers, connect), virtual-ports row, opening from the library, port banners, disconnected badges on controls whose port is missing; only the default logical port in an MVP build.
**Tests first:** UX-CONN-04 to UX-CONN-09 as tests; `a missing endpoint shows the badge state on bound controls`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-149 — Connections view: complete
**Stage:** 1
**Epic:** E-15
**Module:** `ms_ui_juce`
**Depends on:** T-148, T-141
**Requirements:** REQ-CONN-003, REQ-CONN-004, REQ-CONN-006
**Spec:** UI_UX_SPEC.md §9.1
**Scope:** `ConnectionsView` with every row of the model.
**Tests first:** goldens of the connections screen with network peers, Bluetooth row and a missing port.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-150 — Composition root: monitor, settings, exchange and logs
**Stage:** 1
**Epic:** E-15
**Module:** `app`
**Depends on:** T-146, T-149, T-143
**Requirements:** REQ-ARCH-016, REQ-DEV-010
**Spec:** ARCHITECTURE.md §5.19
**Scope:** Wire `MidiMonitor`, `StreamLogSink` to a file in the logs directory, `JuceFileExchangeUi`, settings and connections screens, and `BuildInfo` with version, build and licence notices.
**Tests first:** integration test: `the monitor shows a played gesture`, `settings shows the format version`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
**Verified by:** agent — AC1.

### T-151 — Milestone M4 device check
**Stage:** 1
**Epic:** E-15
**Module:** docs
**Depends on:** T-150
**Requirements:** REQ-DATA-016, REQ-DATA-017, REQ-MAP-001, REQ-MAP-010, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-CONN-015, REQ-CONN-016
**Spec:** TESTING.md (DT-04, DT-05, DT-06, DT-08, DT-09, DT-10, DT-11, DT-16, DT-23)
**Scope:** The owner runs the listed scenarios with the app (not `gate_bench`).
**Tests first:** — (check: verdicts recorded).
**Acceptance criteria:**
- AC1 DT-16 and DT-23 PASS.
- AC2 DT-04, DT-05, DT-06, DT-08, DT-09, DT-10 and DT-11 PASS with the app, or the transport is listed as limited after G4.
**Verified by:** human on device — the listed scenarios.

## E-23 — MVP hardening and acceptance

**Goal:** the MVP checklist of TESTING.md (release acceptance) is met (milestone M5). **Exit condition:** T-157 is `done`.

### T-152 — Golden matrix completion
**Stage:** 1
**Epic:** E-23
**Module:** build
**Depends on:** T-151
**Requirements:** REQ-QUAL-008, REQ-UX-001, REQ-UX-004, REQ-UX-007, REQ-LAYOUT-011
**Spec:** TESTING.md (golden image matrix); DESIGN_SYSTEM.md §15.4
**Scope:** Every MVP control type in every applicable state, every MVP screen, at scales 1 and 2; the owner reviews the matrix once.
**Tests first:** the missing goldens of the matrix.
**Acceptance criteria:**
- AC1 Label run `golden` passes and the matrix of TESTING.md has no empty MVP cell.
- AC2 The owner's review is recorded in `docs/device-tests/`.
**Verified by:** agent — AC1; human — AC2.

### T-153 — Traceability and port completeness checks
**Stage:** 1
**Epic:** E-23
**Module:** build
**Depends on:** T-151
**Requirements:** REQ-QUAL-001, REQ-QUAL-011, REQ-QUAL-005, REQ-QUAL-009, REQ-ARCH-005
**Spec:** TESTING.md (traceability, release acceptance); ARCHITECTURE.md §7.2
**Scope:** A CTest script test that fails when an MVP requirement of PRD.md is referenced by no test name, tag or device scenario; an architecture-test case asserting that `ports.txt` lists the 16 ports of §7.2 that the MVP implements (`BluetoothPeripheral` joins in E-37).
**Tests first:** both checks run against a fixture with one missing reference and fail.
**Acceptance criteria:**
- AC1 Both checks pass on the repository.
**Verified by:** agent — `ctest --preset macos-debug -R traceability`; label run `architecture`.

### T-154 — Headless soak and whole-app stress
**Stage:** 1
**Epic:** E-23
**Module:** build
**Depends on:** T-151
**Requirements:** REQ-NFR-005, REQ-NFR-006, REQ-QUAL-010, REQ-ARCH-012
**Spec:** TESTING.md (soak, concurrency testing)
**Scope:** An integration test that runs the composition of `application` with real routing over virtual ports, 1,000 msg/s in, gestures out, for 60 s in CI and 30 min on demand; memory growth measured between minute 5 and the end.
**Tests first:** the test itself, first against a leaking fake to see the memory check fail.
**Acceptance criteria:**
- AC1 The 60 s run has zero loss and reordering and passes under TSan.
- AC2 A 30-minute run on the Mac shows ≤ 10 MB growth between minute 5 and the end.
**Verified by:** agent — AC1, AC2.

### T-155 — Re-run gates on the release build
**Stage:** 1
**Epic:** E-23
**Module:** docs
**Depends on:** T-152, T-153, T-154
**Requirements:** REQ-NFR-001, REQ-NFR-002, REQ-NFR-003, REQ-NFR-004, REQ-NFR-005, REQ-MAP-003, REQ-MAP-004, REQ-CONN-009
**Spec:** TESTING.md (gate procedures, release acceptance); PLATFORM_SUPPORT.md
**Scope:** The owner re-runs G2, G3, G5 and G7 with the app and G4 on every MVP transport. Results in new `docs/gates/Gn-YYYY-MM-DD.md` records; the agent then updates §16.0 and lists every transport that failed G4 as limited.
**Tests first:** — (check: five new records).
**Acceptance criteria:**
- AC1 Each re-run meets its pass rule, or its fallback is in place and recorded.
- AC2 PLATFORM_SUPPORT.md lists every G4 failure as limited.
**Verified by:** human on device — G2, G3, G4, G5, G7; agent — AC2.

### T-156 — MVP acceptance device sessions
**Stage:** 1
**Epic:** E-23
**Module:** docs
**Depends on:** T-155
**Requirements:** REQ-DEV-008, REQ-QUAL-011, REQ-PLAT-001, REQ-PLAT-002, REQ-PLAT-006, REQ-LAYOUT-001, REQ-MIDI-014, REQ-NFR-006
**Spec:** TESTING.md (release acceptance, MVP checklist; DT-01 to DT-06, DT-08 to DT-19, DT-22, DT-23)
**Scope:** The owner runs every MVP scenario on the release build on the iPad and the Mac with a USB MIDI device, including DT-13, DT-14 and the 30-minute DT-15. Results in `docs/device-tests/`; the final minimum OS is recorded in PLATFORM_SUPPORT.md.
**Tests first:** — (check: one verdict per scenario).
**Acceptance criteria:**
- AC1 DT-01 to DT-06, DT-08 to DT-19, DT-22 and DT-23 PASS.
- AC2 PLATFORM_SUPPORT.md states the final minimum OS versions.
**Verified by:** human on device — the listed scenarios.

### T-157 — Inspection review, licence re-check and release decisions
**Stage:** 1
**Epic:** E-23
**Module:** docs
**Depends on:** T-156
**Requirements:** REQ-ARCH-004, REQ-ARCH-005, REQ-ARCH-017, REQ-ARCH-018, REQ-QUAL-014, REQ-QUAL-017, REQ-QUAL-018, REQ-QUAL-019, REQ-QUAL-021, REQ-UX-001, REQ-UX-002, REQ-UX-006, REQ-DEV-010, REQ-DEV-011, REQ-CONN-010, REQ-PLAT-007, REQ-PLAT-008
**Spec:** TESTING.md (release acceptance, inspection); RISKS.md §6 questions 3 and 8; docs/LICENSING.md
**Scope:** The agent prepares a review record with one row per MVP requirement verified by inspection (evidence: file and line references); the owner reviews it, re-checks licences, and decides free or paid distribution and the keep-awake behaviour.
**Tests first:** — (check: every inspection requirement has a row and a verdict).
**Acceptance criteria:**
- AC1 Every MVP requirement whose verification includes inspection has a reviewed row.
- AC2 The licence re-check and the owner decisions of questions 3 and 8 are recorded.
- AC3 The MVP checklist of TESTING.md has every box ticked.
**Verified by:** agent — review record; human — owner review and decisions (AC1 to AC3).

# Stage 2 — V1

Stories become task blocks when Stage 2 is planned (ROADMAP.md, backlog maintenance). Each story lists its requirements, the modules it changes and its acceptance criteria; device scenarios are those of TESTING.md marked `V1`.

## E-30 — Remaining control types

**Goal:** the seven V1 control types work in Edit and Performance Mode. **Prerequisites:** Stage 1 done; for every type ARCHITECTURE.md §14.1 (new definition, behaviour, painter and registration; the format step only if the schema changes).

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-30.1 Endless encoder | REQ-CTRL-002 | `ms_controls`, `ms_presentation` | Definition matches DATA_MODEL.md §4.3; turning past either end continues; CTL vectors pass; goldens per state. |
| E-30.2 Keyboard | REQ-CTRL-009 | `ms_controls`, `ms_presentation`, `ms_control_engine` | Configurable note range; four keys held at once sound and release independently (DT-25 step 1); keyboard binding form of DATA_MODEL.md §5.2; CTL-07 passes. |
| E-30.3 Value display, LED and meter | REQ-CTRL-010, REQ-CTRL-011, REQ-CTRL-012 | `ms_controls`, `ms_presentation` | Display-only: no gesture changes a value and no binding may be `out`; meter painter of T-028 registered; goldens per state. |
| E-30.4 Divider | REQ-CTRL-014 | `ms_controls`, `ms_presentation` | No value channel; horizontal and vertical; golden. |
| E-30.5 Page selector | REQ-CTRL-016 | `ms_controls`, `ms_presentation`, `ms_application` | Operating it switches pages in Performance Mode; goldens. |
| E-30.6 Device check | REQ-CTRL-009, REQ-CTRL-016 | docs | DT-25 steps 1 and 5 PASS on the iPad. |

## E-31 — Advanced MIDI

**Goal:** every V1 message kind, relative encoders and rate limiting. **Prerequisites:** E-30 for the encoder; ARCHITECTURE.md §14.2 for each message kind; the format step where the model gains binding members.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-31.1 14-bit Control Change | REQ-MIDI-003 | `ms_midi`, `ms_model`, `ms_mapping`, `ms_routing`, `ms_application`, `ms_storage` | ENC-11 to ENC-15 and ASM-01 to ASM-06 pass; `application` calls `Router::setCc14Declarations` with the `Cc14Declarations` of the compiled surface after every compile and port-map change (ARCHITECTURE.md §5.8). |
| E-31.2 Polyphonic pressure | REQ-MIDI-008 | `ms_midi`, `ms_model`, `ms_mapping` | ENC-06, ENC-07 pass; decode and binding round trip. |
| E-31.3 NRPN and RPN | REQ-MIDI-009, REQ-MIDI-010 | `ms_midi`, `ms_model`, `ms_mapping` | ENC-24 to ENC-29 and ASM-07 to ASM-16 pass. |
| E-31.4 System Exclusive | REQ-MIDI-011, REQ-MIDI-012 | `ms_midi`, `ms_model`, `ms_diagnostics`, `ms_presentation` | `sysex` bindings are `out` only (others rejected); ENC-30, ENC-31 pass; received SysEx up to `kSysExMaxBytes` is shown in the monitor only. |
| E-31.5 Real-time messages | REQ-MIDI-013 | `ms_midi`, `ms_model`, `ms_controls` | Start, Continue and Stop sent from a button; ENC-32 and CTL-08 pass. |
| E-31.6 Relative encodings | REQ-MAP-005 | `ms_mapping`, `ms_model`, `ms_control_engine`, `ms_storage` | REL-01 to REL-08 pass; `relative` accepted by a V1 build. |
| E-31.7 Rate limiting | REQ-MAP-009 | `ms_control_engine`, `ms_model`, `ms_storage` | RL-01 to RL-06 pass; `maxRate` rejected on event messages; the latest value is always sent. |
| E-31.8 Learn of V1 kinds | REQ-MAP-001, REQ-MIDI-003, REQ-MIDI-009 | `ms_mapping` | V1 LRN vectors pass. |

## E-32 — Several logical ports and simultaneous devices

**Goal:** a project declares several logical ports, each binding chooses its ports, and several endpoints work at once. **Prerequisites:** Stage 1 routing; the format step for `outputPort` and `inputPort` in the model.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-32.1 Ports per binding | REQ-CFG-023, REQ-CFG-024 | `ms_model`, `ms_storage`, `ms_mapping`, `ms_presentation` | Binding editor sets input and output port; learn writes the ports in a V1 build; files with these fields load. |
| E-32.2 Several ports mapped | REQ-CONN-013, REQ-CONN-014 | `ms_application`, `ms_routing`, `ms_presentation`, `ms_ui_juce` | Connections screen shows and maps every declared port; sending to and receiving from three endpoints at once loses nothing in a 60 s loopback. |
| E-32.3 Device check | REQ-CONN-013, REQ-CONN-014 | docs | DT-24 PASS. |

## E-33 — Editor completion

**Goal:** alignment, distribution, group command, curves, steps, styles, fonts and icons. **Prerequisites:** Stage 1 editor; DESIGN_SYSTEM.md §10.3 icons.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-33.1 Align and distribute | REQ-EDIT-008, REQ-EDIT-009 | `ms_layout`, `ms_editing`, `ms_presentation` | `AlignControlsCommand` for six alignments; distribution of three or more controls with equal spacing; one undo step each. |
| E-33.2 Group and ungroup | REQ-EDIT-012 | `ms_editing`, `ms_presentation` | `GroupControlsCommand` wraps and unwraps keeping absolute positions; undoable. |
| E-33.3 Curves and steps | REQ-CFG-015, REQ-CFG-016 | `ms_mapping`, `ms_controls`, `ms_presentation` | The control's `props.curve` with the registered curve ids and quantisation to n steps; V1 VAL vectors pass. |
| E-33.4 Style, font and icon | REQ-CFG-006, REQ-CFG-007, REQ-CFG-008 | `ms_controls`, `ms_presentation`, `ms_design` | Inspector offers the theme's styles, the design-system fonts for every text-bearing type and the per-control icon set; goldens. |

## E-34 — Presets

**Goal:** named presets store and recall control values. **Prerequisites:** E-31.7 (recall honours rate limits).

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-34.1 Store, rename, delete | REQ-DATA-009 | `ms_editing`, `ms_presentation` | A preset stores every persistent channel; rename and delete are undoable. |
| E-34.2 Recall | REQ-DATA-010 | `ms_control_engine`, `ms_application`, `ms_presentation` | Recall applies values as gestures and sends them; touched channels are skipped (neither applied nor sent); DT-25 step 5 PASS. |

## E-35 — Adaptive layout variants and iPhone

**Goal:** separate phone, tablet and desktop variants, and the app on iPhone. **Prerequisites:** Stage 1; RISKS.md §6 question 6 (paid Apple account) if needed for iPhone testing.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-35.1 Variants per device class | REQ-LAYOUT-014, REQ-LAYOUT-015 | `ms_layout`, `ms_editing`, `ms_presentation` | `selectVariant` by device class and orientation; editor creates and edits variants sharing controls and bindings; DT-25 step 3 PASS. |
| E-35.2 iPhone build and screens | REQ-PLAT-003, REQ-LAYOUT-002 | `app`, `ms_ui_juce`, `ms_presentation` | Every function works on iPhone; goldens of iPhone screens; DT-20 PASS; DT-12, DT-14, DT-15, DT-17 and DT-19 repeated on iPhone. |
| E-35.3 Gates on iPhone | REQ-PLAT-003 | docs | G2, G3 and G5 re-run on iPhone and recorded. |

## E-36 — Custom themes

**Goal:** a user theme overrides design tokens per project. **Prerequisites:** RISKS.md §6 question 11 answers.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-36.1 Theme editor | REQ-UX-008 | `ms_design`, `ms_editing`, `ms_presentation`, `ms_ui_juce` | Overrides stored in `theme`; contrast rules of DESIGN_SYSTEM.md §5.4 enforced; goldens with a custom theme. |

## E-37 — Bluetooth peripheral

**Goal:** the iPad or iPhone advertises itself as a Bluetooth LE MIDI peripheral. **Prerequisites:** `BluetoothPeripheral` port of ARCHITECTURE.md §7.2.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-37.1 Peripheral advertising | REQ-CONN-005 | `ms_application`, `ms_platform_apple`, `ms_presentation`, `ms_ui_juce` | Port, double, contract and `AppleBluetoothPeripheral`; `ports.txt` lists all 17 ports; DT-07 PASS; G4 includes the peripheral role. |

## E-38 — Keyboard operation of controls

**Goal:** focus and adjust controls with the keyboard in Performance Mode. **Prerequisites:** ARCHITECTURE.md §5.9, §5.15, §8 (a) (`KeyEvent`, focus in `PerformanceSurfaceModel`).

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-38.1 Focus and keys | REQ-LAYOUT-010 | `ms_control_engine`, `ms_controls`, `ms_presentation`, `ms_ui_juce` | `KeyEvent` path of ARCHITECTURE.md §8 (a) from `PerformanceSurfaceModel` focus to `ControlBehavior::onKey`; focus order and keys of UI_UX_SPEC.md §12; key input does not set the touched flag; DT-25 step 2 PASS. |

## E-39 — Project switching in Performance Mode

**Goal:** switch projects without entering Edit Mode. **Prerequisites:** E-20.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-39.1 Project menu | REQ-PERF-006 | `ms_application`, `ms_presentation`, `ms_ui_juce` | The other project opens in Performance Mode with its values; the current project is saved first; DT-25 step 4 PASS. |

## E-40 — App Store preparation

**Goal:** a signed build validates for App Store submission. **Prerequisites:** paid Apple account (RISKS.md §6 question 6); name check (question 12); question 3 decided.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-40.1 Signing and metadata | REQ-DEV-009 | `app`, build, docs | Signing, usage descriptions and Xcode version requirements met; DT-21 PASS; paid-account features listed in PLATFORM_SUPPORT.md. |
| E-40.2 V1 acceptance | REQ-DEV-008, REQ-QUAL-011 | docs | The V1 checklist of TESTING.md is met: DT-01 to DT-25 PASS. |

# Stage 3 — Future

## E-50 — Windows

**Goal:** the app runs on Windows (REQ-PLAT-004). **Prerequisites:** MVP and V1 done; pure modules already build with MSVC (REQ-QUAL-012); a Windows MIDI adapter and UI adapter per ARCHITECTURE.md §14.4. **Open questions:** which Windows MIDI API (classic or Windows MIDI Services); virtual ports on Windows; network MIDI support; touch hardware for testing.

## E-51 — Android

**Goal:** the app runs on Android (REQ-PLAT-005). **Prerequisites:** E-50 shows the adapter pattern on a second platform. **Open questions:** Android MIDI API through JUCE; USB host and Bluetooth MIDI support per device; build toolchain in CI.

## E-52 — MIDI 2.0

**Goal:** send and receive Universal MIDI Packet messages (REQ-MIDI-015). **Prerequisites:** MIDI_SPEC.md §16 path; a `MidiCodec` for UMP (REQ-ARCH-007). **Open questions:** MIDI-CI property exchange; per-note controllers; which transports carry UMP on each OS.

## E-53 — Responsive containers

**Goal:** containers that arrange their controls to fit the available area (REQ-LAYOUT-016). **Prerequisites:** E-35 variants; DATA_MODEL.md §6.3. **Open questions:** layout rules (row, column, grid, wrap); interplay with fixed placements; editor interaction.

## E-54 — OSC

**Goal:** send and receive Open Sound Control in addition to MIDI. **Prerequisites:** a PRD requirement for OSC (none exists yet); a routing transport through an adapter. **Open questions:** address scheme of bindings; network discovery; whether OSC belongs in the binding model or a separate target kind.

# Appendix — Requirement coverage

Each requirement with the tasks (`T-NNN`), stories (`E-NN.n`) or Stage 3 epics that name it. Generated from the **Requirements** lines and story tables of this file; regenerate when they change.

| Requirement | Release | Covered by |
|---|---|---|
| REQ-PLAT-001 | `MVP` | T-008, T-009, T-033, T-097, T-156 |
| REQ-PLAT-002 | `MVP` | T-008, T-009, T-097, T-156 |
| REQ-PLAT-003 | `V1` | E-35.2, E-35.3 |
| REQ-PLAT-004 | `FUT` | E-50 |
| REQ-PLAT-005 | `FUT` | E-51 |
| REQ-PLAT-006 | `MVP` | T-051, T-156 |
| REQ-PLAT-007 | `MVP` | T-045, T-049, T-097, T-157 |
| REQ-PLAT-008 | `MVP` | T-045, T-049, T-097, T-115, T-141, T-157 |
| REQ-EDIT-001 | `MVP` | T-118, T-126, T-137 |
| REQ-EDIT-002 | `MVP` | T-126, T-134, T-137 |
| REQ-EDIT-003 | `MVP` | T-118, T-125, T-137 |
| REQ-EDIT-004 | `MVP` | T-118, T-125, T-137 |
| REQ-EDIT-005 | `MVP` | T-058, T-080, T-120, T-126 |
| REQ-EDIT-006 | `MVP` | T-080, T-125, T-137 |
| REQ-EDIT-007 | `MVP` | T-117, T-124, T-137 |
| REQ-EDIT-008 | `V1` | E-33.1 |
| REQ-EDIT-009 | `V1` | E-33.1 |
| REQ-EDIT-010 | `MVP` | T-121, T-133 |
| REQ-EDIT-011 | `MVP` | T-121, T-133 |
| REQ-EDIT-012 | `V1` | E-33.2 |
| REQ-EDIT-013 | `MVP` | T-118, T-133 |
| REQ-EDIT-014 | `MVP` | T-117, T-122, T-126, T-137 |
| REQ-EDIT-015 | `MVP` | T-119, T-127, T-135 |
| REQ-EDIT-016 | `MVP` | T-119, T-127, T-135 |
| REQ-EDIT-017 | `MVP` | T-119, T-128, T-131, T-135 |
| REQ-EDIT-018 | `MVP` | T-120, T-132, T-137 |
| REQ-EDIT-019 | `MVP` | T-091, T-132 |
| REQ-EDIT-020 | `MVP` | T-082, T-122, T-124, T-136, T-137 |
| REQ-PERF-001 | `MVP` | T-089, T-095, T-098 |
| REQ-PERF-002 | `MVP` | T-082, T-122 |
| REQ-PERF-003 | `MVP` | T-037, T-070, T-073, T-078, T-090, T-095, T-098 |
| REQ-PERF-004 | `MVP` | T-030, T-032, T-071, T-089, T-098 |
| REQ-PERF-005 | `MVP` | T-091, T-098 |
| REQ-PERF-006 | `V1` | E-39.1 |
| REQ-PERF-007 | `MVP` | T-091, T-095, T-098 |
| REQ-PERF-008 | `MVP` | T-081, T-082, T-086, T-094, T-098 |
| REQ-CTRL-001 | `MVP` | T-027, T-074, T-076 |
| REQ-CTRL-002 | `V1` | E-30.1 |
| REQ-CTRL-003 | `MVP` | T-074, T-076, T-087 |
| REQ-CTRL-004 | `MVP` | T-074, T-076, T-087 |
| REQ-CTRL-005 | `MVP` | T-074, T-077, T-087 |
| REQ-CTRL-006 | `MVP` | T-074, T-077, T-087 |
| REQ-CTRL-007 | `MVP` | T-028, T-075, T-078 |
| REQ-CTRL-008 | `MVP` | T-073, T-075, T-077, T-088 |
| REQ-CTRL-009 | `V1` | E-30.2, E-30.6 |
| REQ-CTRL-010 | `V1` | E-30.3 |
| REQ-CTRL-011 | `V1` | E-30.3 |
| REQ-CTRL-012 | `V1` | E-30.3 |
| REQ-CTRL-013 | `MVP` | T-075, T-088 |
| REQ-CTRL-014 | `V1` | E-30.4 |
| REQ-CTRL-015 | `MVP` | T-075, T-088, T-118, T-132 |
| REQ-CTRL-016 | `V1` | E-30.5, E-30.6 |
| REQ-CTRL-017 | `MVP` | T-016, T-063, T-074, T-075, T-106 |
| REQ-CFG-001 | `MVP` | T-063, T-064, T-074, T-106, T-127 |
| REQ-CFG-002 | `MVP` | T-057, T-119, T-127 |
| REQ-CFG-003 | `MVP` | T-057, T-119, T-127 |
| REQ-CFG-004 | `MVP` | T-119, T-127 |
| REQ-CFG-005 | `MVP` | T-024, T-057, T-119, T-127 |
| REQ-CFG-006 | `V1` | E-33.4 |
| REQ-CFG-007 | `V1` | E-33.4 |
| REQ-CFG-008 | `V1` | E-33.4 |
| REQ-CFG-009 | `MVP` | T-057, T-074, T-127 |
| REQ-CFG-010 | `MVP` | T-067, T-074, T-127 |
| REQ-CFG-011 | `MVP` | T-074, T-111, T-127 |
| REQ-CFG-012 | `MVP` | T-074, T-076, T-127 |
| REQ-CFG-013 | `MVP` | T-066, T-076, T-127 |
| REQ-CFG-014 | `MVP` | T-066 |
| REQ-CFG-015 | `V1` | E-33.3 |
| REQ-CFG-016 | `V1` | E-33.3 |
| REQ-CFG-017 | `MVP` | T-074, T-076, T-127 |
| REQ-CFG-018 | `MVP` | T-074, T-076, T-127 |
| REQ-CFG-019 | `MVP` | T-074, T-077, T-127 |
| REQ-CFG-020 | `MVP` | T-074, T-077, T-127 |
| REQ-CFG-021 | `MVP` | T-071, T-074, T-077, T-127 |
| REQ-CFG-022 | `MVP` | T-056, T-119, T-128 |
| REQ-CFG-023 | `V1` | E-32.1 |
| REQ-CFG-024 | `V1` | E-32.1 |
| REQ-CFG-025 | `MVP` | T-057, T-075, T-088, T-119, T-127, T-135 |
| REQ-MIDI-001 | `MVP` | T-013 |
| REQ-MIDI-002 | `MVP` | T-014, T-056 |
| REQ-MIDI-003 | `V1` | E-31.1, E-31.8 |
| REQ-MIDI-004 | `MVP` | T-014, T-056, T-067, T-070, T-073, T-077 |
| REQ-MIDI-005 | `MVP` | T-014, T-056 |
| REQ-MIDI-006 | `MVP` | T-014, T-056, T-067 |
| REQ-MIDI-007 | `MVP` | T-014, T-056 |
| REQ-MIDI-008 | `V1` | E-31.2 |
| REQ-MIDI-009 | `V1` | E-31.3, E-31.8 |
| REQ-MIDI-010 | `V1` | E-31.3 |
| REQ-MIDI-011 | `V1` | E-31.4 |
| REQ-MIDI-012 | `V1` | E-31.4 |
| REQ-MIDI-013 | `V1` | E-31.5 |
| REQ-MIDI-014 | `MVP` | T-015, T-019, T-034, T-047, T-068, T-098, T-156 |
| REQ-MIDI-015 | `FUT` | E-52 |
| REQ-MAP-001 | `MVP` | T-129, T-130, T-131, T-151, E-31.8 |
| REQ-MAP-002 | `MVP` | T-038, T-039, T-068, T-072, T-084 |
| REQ-MAP-003 | `MVP` | T-035, T-038, T-039, T-072, T-155 |
| REQ-MAP-004 | `MVP` | T-016, T-035, T-038, T-039, T-072, T-078, T-155 |
| REQ-MAP-005 | `V1` | E-31.6 |
| REQ-MAP-006 | `MVP` | T-056, T-068, T-070, T-128 |
| REQ-MAP-007 | `MVP` | T-056, T-067, T-128 |
| REQ-MAP-008 | `MVP` | T-070 |
| REQ-MAP-009 | `V1` | E-31.7 |
| REQ-MAP-010 | `MVP` | T-142, T-144, T-145, T-146, T-151 |
| REQ-CONN-001 | `MVP` | T-017, T-020, T-092, T-096, T-148 |
| REQ-CONN-002 | `MVP` | T-021, T-046, T-047 |
| REQ-CONN-003 | `MVP` | T-040, T-041, T-045, T-046, T-047, T-147, T-148, T-149, T-151 |
| REQ-CONN-004 | `MVP` | T-040, T-042, T-045, T-046, T-047, T-147, T-148, T-149, T-151 |
| REQ-CONN-005 | `V1` | E-37.1 |
| REQ-CONN-006 | `MVP` | T-017, T-020, T-046, T-047, T-085, T-148, T-149, T-151 |
| REQ-CONN-007 | `MVP` | T-046, T-047, T-148, T-151 |
| REQ-CONN-008 | `MVP` | T-020, T-021, T-041, T-042 |
| REQ-CONN-009 | `MVP` | T-050, T-155 |
| REQ-CONN-010 | `MVP` | T-020, T-157 |
| REQ-CONN-011 | `MVP` | T-043, T-044, T-084, T-092, T-096 |
| REQ-CONN-012 | `MVP` | T-083, T-084, T-109, T-145, T-147 |
| REQ-CONN-013 | `V1` | E-32.2, E-32.3 |
| REQ-CONN-014 | `V1` | E-32.2, E-32.3 |
| REQ-CONN-015 | `MVP` | T-020, T-043, T-044, T-048, T-085, T-151 |
| REQ-CONN-016 | `MVP` | T-043, T-044, T-048, T-147, T-151 |
| REQ-CONN-017 | `MVP` | T-043, T-085, T-092, T-096, T-147, T-148 |
| REQ-LAYOUT-001 | `MVP` | T-137, T-156 |
| REQ-LAYOUT-002 | `V1` | E-35.2 |
| REQ-LAYOUT-003 | `MVP` | T-095, T-098 |
| REQ-LAYOUT-004 | `MVP` | T-079 |
| REQ-LAYOUT-005 | `MVP` | T-079 |
| REQ-LAYOUT-006 | `MVP` | T-079, T-094, T-095 |
| REQ-LAYOUT-007 | `MVP` | T-090, T-098, T-114, T-134, T-137 |
| REQ-LAYOUT-008 | `MVP` | T-073, T-098, T-114, T-134, T-137 |
| REQ-LAYOUT-009 | `MVP` | T-133, T-134, T-137 |
| REQ-LAYOUT-010 | `V1` | E-38.1 |
| REQ-LAYOUT-011 | `MVP` | T-029, T-033, T-094, T-098, T-152 |
| REQ-LAYOUT-012 | `MVP` | T-025, T-065, T-080, T-091, T-125 |
| REQ-LAYOUT-013 | `MVP` | T-058, T-079 |
| REQ-LAYOUT-014 | `V1` | E-35.1 |
| REQ-LAYOUT-015 | `V1` | E-35.1 |
| REQ-LAYOUT-016 | `FUT` | E-53 |
| REQ-UX-001 | `MVP` | T-024, T-062, T-093, T-152, T-157 |
| REQ-UX-002 | `MVP` | T-085, T-092, T-126, T-157 |
| REQ-UX-003 | `MVP` | T-024, T-061, T-093 |
| REQ-UX-004 | `MVP` | T-023, T-024, T-152 |
| REQ-UX-005 | `MVP` | T-005, T-023, T-025, T-061, T-062, T-093 |
| REQ-UX-006 | `MVP` | T-025, T-033, T-157 |
| REQ-UX-007 | `MVP` | T-027, T-028, T-031, T-087, T-088, T-089, T-152 |
| REQ-UX-008 | `V1` | E-36.1 |
| REQ-DATA-001 | `MVP` | T-105, T-107 |
| REQ-DATA-002 | `MVP` | T-058, T-101 |
| REQ-DATA-003 | `MVP` | T-058, T-101 |
| REQ-DATA-004 | `MVP` | T-057, T-102 |
| REQ-DATA-005 | `MVP` | T-057, T-102 |
| REQ-DATA-006 | `MVP` | T-058, T-102 |
| REQ-DATA-007 | `MVP` | T-056, T-103 |
| REQ-DATA-008 | `MVP` | T-057, T-061 |
| REQ-DATA-009 | `V1` | E-34.1 |
| REQ-DATA-010 | `V1` | E-34.2 |
| REQ-DATA-011 | `MVP` | T-058, T-101 |
| REQ-DATA-012 | `MVP` | T-113, T-114, T-138, T-140 |
| REQ-DATA-013 | `MVP` | T-107, T-110, T-112, T-115, T-116 |
| REQ-DATA-014 | `MVP` | T-123, T-136, T-137 |
| REQ-DATA-015 | `MVP` | T-107, T-108, T-109, T-123 |
| REQ-DATA-016 | `MVP` | T-139, T-140, T-141, T-151 |
| REQ-DATA-017 | `MVP` | T-139, T-140, T-141, T-151 |
| REQ-DATA-018 | `MVP` | T-138, T-140 |
| REQ-DATA-019 | `MVP` | T-083, T-105, T-139 |
| REQ-DATA-020 | `MVP` | T-007, T-099, T-101, T-105, T-106 |
| REQ-DATA-021 | `MVP` | T-099, T-100, T-105 |
| REQ-DATA-022 | `MVP` | T-100, T-111 |
| REQ-DATA-023 | `MVP` | T-100, T-111 |
| REQ-DATA-024 | `MVP` | T-108, T-111, T-123 |
| REQ-DATA-025 | `MVP` | T-064, T-103, T-104, T-106, T-116, T-139 |
| REQ-DATA-026 | `MVP` | T-059, T-064, T-065, T-099, T-101, T-102, T-103, T-104, T-106, T-111, T-116 |
| REQ-DATA-027 | `MVP` | T-055, T-059, T-060, T-104 |
| REQ-ARCH-001 | `MVP` | T-003, T-004, T-010 |
| REQ-ARCH-002 | `MVP` | T-002, T-004 |
| REQ-ARCH-003 | `MVP` | T-004 |
| REQ-ARCH-004 | `MVP` | T-097, T-157 |
| REQ-ARCH-005 | `MVP` | T-002, T-153, T-157 |
| REQ-ARCH-006 | `MVP` | T-026, T-063, T-066, T-070, T-088 |
| REQ-ARCH-007 | `MVP` | T-013, T-066, E-52 |
| REQ-ARCH-008 | `MVP` | T-004, T-069 |
| REQ-ARCH-009 | `MVP` | T-013, T-014, T-015, T-018, T-019, T-021 |
| REQ-ARCH-010 | `MVP` | T-013 |
| REQ-ARCH-011 | `MVP` | T-012, T-055, T-059, T-060 |
| REQ-ARCH-012 | `MVP` | T-012, T-014, T-015, T-016, T-018, T-019, T-021, T-068, T-072, T-084, T-130, T-142, T-144, T-154 |
| REQ-ARCH-013 | `MVP` | T-016, T-030, T-071, T-089 |
| REQ-ARCH-014 | `MVP` | T-026, T-082, T-089 |
| REQ-ARCH-015 | `MVP` | T-026, T-030, T-089, T-095, T-124, T-134 |
| REQ-ARCH-016 | `MVP` | T-005, T-011, T-082, T-097, T-115, T-150 |
| REQ-ARCH-017 | `MVP` | T-157 |
| REQ-ARCH-018 | `MVP` | T-157 |
| REQ-ARCH-019 | `MVP` | T-001, T-008, T-020 |
| REQ-ARCH-020 | `MVP` | T-004, T-029, T-093 |
| REQ-ARCH-021 | `MVP` | T-055 |
| REQ-ARCH-022 | `MVP` | T-004, T-041 |
| REQ-ARCH-023 | `MVP` | T-004, T-099 |
| REQ-ARCH-024 | `MVP` | T-001 |
| REQ-QUAL-001 | `MVP` | T-002, T-153 |
| REQ-QUAL-002 | `MVP` | T-006 |
| REQ-QUAL-003 | `MVP` | T-006 |
| REQ-QUAL-004 | `MVP` | T-006 |
| REQ-QUAL-005 | `MVP` | T-004, T-011, T-017, T-018, T-040, T-069, T-081, T-107, T-108, T-109, T-110, T-139, T-143, T-153 |
| REQ-QUAL-006 | `MVP` | T-022, T-112 |
| REQ-QUAL-007 | `MVP` | T-026, T-027, T-028, T-087 |
| REQ-QUAL-008 | `MVP` | T-031, T-152 |
| REQ-QUAL-009 | `MVP` | T-004, T-153 |
| REQ-QUAL-010 | `MVP` | T-007, T-012, T-072, T-154 |
| REQ-QUAL-011 | `MVP` | T-054, T-153, T-156, E-40.2 |
| REQ-QUAL-012 | `MVP` | T-007, T-009, E-50 |
| REQ-QUAL-013 | `MVP` | T-004 |
| REQ-QUAL-014 | `MVP` | T-005, T-010, T-157 |
| REQ-QUAL-015 | `MVP` | T-003 |
| REQ-QUAL-016 | `MVP` | T-002, T-005 |
| REQ-QUAL-017 | `MVP` | T-005, T-157 |
| REQ-QUAL-018 | `MVP` | T-002, T-004, T-157 |
| REQ-QUAL-019 | `MVP` | T-011, T-017, T-040, T-157 |
| REQ-QUAL-020 | `MVP` | T-004, T-011, T-017, T-069, T-110 |
| REQ-QUAL-021 | `MVP` | T-157 |
| REQ-QUAL-022 | `MVP` | T-002, T-007 |
| REQ-DEV-001 | `MVP` | T-001 |
| REQ-DEV-002 | `MVP` | T-001, T-008, T-009 |
| REQ-DEV-003 | `MVP` | T-008, T-009 |
| REQ-DEV-004 | `MVP` | T-001 |
| REQ-DEV-005 | `MVP` | T-009, T-045, T-049, T-050 |
| REQ-DEV-006 | `MVP` | T-001 |
| REQ-DEV-007 | `MVP` | T-001 |
| REQ-DEV-008 | `MVP` | T-054, T-156, E-40.2 |
| REQ-DEV-009 | `V1` | E-40.1 |
| REQ-DEV-010 | `MVP` | T-053, T-145, T-150, T-157 |
| REQ-DEV-011 | `MVP` | T-001, T-053, T-157 |
| REQ-DEV-012 | `MVP` | T-052, T-054 |
| REQ-DEV-013 | `MVP` | T-052 |
| REQ-NFR-001 | `MVP` | T-032, T-033, T-155 |
| REQ-NFR-002 | `MVP` | T-034, T-036, T-037, T-084, T-155 |
| REQ-NFR-003 | `MVP` | T-043, T-044, T-046, T-048, T-155 |
| REQ-NFR-004 | `MVP` | T-044, T-046, T-048, T-086, T-155 |
| REQ-NFR-005 | `MVP` | T-022, T-034, T-047, T-154, T-155 |
| REQ-NFR-006 | `MVP` | T-154, T-156 |
