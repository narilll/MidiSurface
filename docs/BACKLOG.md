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
| **Acceptance criteria** | Yes/no checks. All are required. A criterion marked **[iOS]** needs full Xcode (the iOS SDK and simulator), which the Xcode command-line tools do not include. On a Mac without it the agent finishes every other criterion, prepares the hand-off and leaves the task `awaiting human` for the [iOS] criteria only; they never block the task's other criteria or tasks that depend only on those. |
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
| T-001 | done | 2026-12-20 | AC1 to AC5 pass on macOS (AppleClang 21, CMake 4.5). AC6 `[iOS]`: `cmake --preset ios-sim` configures in the CI job `iOS simulator`, on a hosted macOS runner with full Xcode (run 50682164575); it cannot run on the development Mac, which has the command-line tools only. |
| T-002 | done | 2026-12-20 | AC1 to AC4 pass on macOS (fixture tests `cmake.*`, core-only configure, asan and coverage flags). Correction: `address` adds `-fno-sanitize-recover=all`, `thread` adds `-O1`, the `ASAN_OPTIONS` and `TSAN_OPTIONS` of TESTING.md §3.8 are the `environment` of the `macos-asan` and `macos-tsan` test presets, and fixtures `cmake.ubsan_overflow_fails` and `cmake.tsan_struct_race_fails` run a sanitizer finding. |
| T-003 | done | 2026-12-20 | AC1 and AC2 pass on macOS (9 foundation tests; `discarded_result` fails to compile as expected). GCC and MSVC not run here (CI later). Compile-fail fixtures use `modules/foundation/compile_fail/expect_compile_fail.cmake` (build must fail with a matching diagnostic) instead of a bare `WILL_FAIL`; the CTest name is `foundation.discarded_result`. |
| T-004 | done | 2026-12-20 | AC1 to AC3 pass on macOS (16 `architecture.*` tests over 36 fixture trees: one case per rule, evasion, manifest and CRLF cases, clean, repository). AR-4 and AR-8 each check two fixtures (header and `.mm` file; cycle and edge to an outer layer). Only modules in the manifest are scanned, over their whole folder (§6.4); `.gitattributes` keeps fixtures byte-exact (`-text`). `core-linux-gcc` was configured here with AppleClang, not GCC (CI later). |
| T-005 | done | 2026-12-20 | AC1 to AC3 pass on macOS. The fixture tests are `lint.format_violation`, `lint.global_mutable`, `lint.colour_literal_{hex_string,hex_int,juce_ctor,juce_factory}` and the passing `lint.colour_clean`; `tests/lint/expect_fail.cmake` demands a non-zero exit and the expected message instead of a bare `WILL_FAIL`, so a fixture cannot pass for another reason. `colour_literal_check` scans `adapters/ui_juce/src`, which does not exist yet (it passes with a note). Existing sources were reformatted to the new `.clang-format` (no behaviour change). |
| T-006 | done | 2026-12-20 | AC1 to AC3 pass on macOS. `coverage_gate` runs each module's own tests with its own profile and passes the module's static library to `llvm-cov`, so a source file no test references counts at 0 %; `foundation` is 100.0 % lines and 100.0 % branches. Branches of `assert(...)` statements are not counted (TESTING.md §6; ruling of the controlling agent, reported to the owner): the span is found by a scanner that skips comments, literals and digit separators and fails the report when a statement is unterminated. The gate fixtures are the `cmake.coverage_gate_*` tests, which run the gate on a built fixture and check its outcome and message instead of a bare `WILL_FAIL` (same deviation as T-003, T-005). Needs python3 (reads the JSON of `llvm-cov export`). Adapters are measured from their own test executable only until the first adapter task (TESTING.md §6). |
| T-007 | done | 2026-12-20 | AC1: on the pushed branch `stage-0` all ten jobs succeed (`gh run view 50682164575 --exit-status` exits 0; the two runs before it each failed one job, a Windows-only fixture defect and the coverage gate on `app`, both fixed). AC2: on the throwaway branch `ci-probe-gcc-warning` a comparison GCC alone warns about (`-Wtype-limits`) fails the job `Linux GCC` while `macOS full` and `Windows MSVC` pass (run 50682595966); on the throwaway branch `ci-probe-invalid-example` an example with a wrong `schemaVersion` fails the job `Schema check` (run 50682595728); both branches were deleted afterwards. AC3 passes: `tools/ci_local.sh` exits 0 on the Mac (ios-sim reported as SKIPPED, no full Xcode). The owner chose GitHub as the repository host on 2026-12-20 (RISKS.md §6 question 5). `.github/workflows/ci.yml` holds the ten jobs of §15.7; `tools/check_workflows.rb` (CTest `ci.workflows`, `ci.mutation_*`) checks it locally. Seed: `MS_TEST_SEED`; compiler check: `MS_EXPECT_COMPILER_ID` (§15.4); because of it, AC3 of T-002 and T-004 were reworded to configure with `-DMS_EXPECT_COMPILER_ID=` on the Mac (ruling of the controlling agent, reported to the owner). **Owner decisions and hand-off:** (1) approve the two actions `actions/checkout@v7.0.1` and `actions/upload-artifact@v7.0.2` (pinned by commit; AGENTS.md §4, ADR-07); (2) with the host chosen, pin the runner image labels and select Xcode 26 on the macOS jobs (workflow uses `*-latest`; §15.1 says the images are fixed at G1); (3) after the first push, set the ten job names as required status checks so that every job blocks merge (TESTING.md §12, REQ-QUAL-012); (4) the task that adds the first tool target switches the Tools step to `--target gate_bench midi_peer`. |
| T-008 | awaiting human | 2026-12-20 | AC1 passes on macOS: `cmake --build --preset macos-debug` builds `MidiSurface.app`, `ctest --preset macos-debug -L integration` passes. The integration test constructs `CompositionRoot` exactly as the application does and asserts the main window is visible, so it needs a GUI session with a screen; hosted macOS runners have one (the test passes in the CI job `macOS full`, run 50682164575). AC2 `[iOS]`: `cmake --preset ios-sim` and `cmake --build --preset ios-sim -- -sdk iphonesimulator` exit 0 in the CI job `iOS simulator` (run 50682164575). AC3 `[iOS]` (install and launch in the simulator) is left for the owner: needs full Xcode; the iOS settings (deployment targets in the root `CMakeLists.txt`, four iPad orientations and bundle id in `app/CMakeLists.txt`, full-screen window on iOS) are built but have never run. Bundle identifier `org.midisurface.app` was provisional; the owner decided `io.github.narilll.midisurface` on 2026-12-27. `app` is a matrix module (`ms_app`; row gained `ms_juce`, AR-10 exempts the composition layer) and the architecture test scans it. |
| T-054 | awaiting human | 2026-12-20 | AC2 passes (agent): every dependency of `external/README.md` is in `docs/LICENSING.md` with version and licence read from its licence file. AC1 (owner decision): Apache-2.0 recorded as decided 2026-12-20 in `docs/LICENSING.md`, the root `LICENSE` and RISKS.md §6 question 1; the owner confirms the record. The JUCE written confirmation is recorded as absent: not requested, repository already public, RISK-03 and question 2 stay open. |
| T-010 | done | 2026-12-20 | AC1 and AC2 pass on macOS (the module tests of `foundation` under macos-debug, asan and coverage; `foundation.id_conversion` fails to compile as expected, with one expected diagnostic per compiler). The rulings on the semantics the documents left open (F1 to F8 and their amendments from the review: NaN size is empty, `clamp01` for `float` and `double`, slot destructors may use the `Signal`; made by the controlling agent as architect, reported to the owner) are recorded as the operations of foundation in ARCHITECTURE.md §5.1. `foundation` coverage: 100.0 % lines, 89.5 % branches. GCC and MSVC build and test this module in CI on the pushed branch. |
| T-011 | done | 2026-12-21 | AC1 and AC2 pass on macOS; fix round 1 applied (rulings R1 to R7 of the controlling agent as architect, reported to the owner). `-L contract`: 3 cases (`Clock` against `SteadyClock` and `ManualClock`, `Logger` against `RecordingLogger`; the `Clock` suite also runs two threads released by a `std::latch`); `-L architecture`: 18 cases. R1: `ManualClock` stores an atomic, readable from any thread while one advances it, and asserts that time never goes back. R3: `ms_add_module` puts `tests/contract` on every `ms_<name>_tests` include path and links `Threads::Threads` (Module field widened to `cmake/MsModule.cmake`). R4: one `<Implementation>ContractTests.cpp` per implementation, test case `contract.<Port>: <Implementation>`, tags `[contract][<Port>]`; TESTING.md §3.2 adds the `[adapter]` tag and the `[interactive]` second function. R5: AR-9 now also requires a double and a `contract.<Port>: <Class>` test case for every class deriving from a listed port (Module field widened to `tests/architecture/`; fixtures `ar9_nodouble`, `ar9_localfake`, `ar9_norun`, `ar9_realnorun`). Fix round 2: TESTING.md has one §3.2; AR-9 recognises `Outer::Impl`, skips raw strings, looks for the run in the class's own module and ignores `std`/`juce`/`Catch`/`nlohmann` bases, its limits are in the `ponytail:` comment and the §6.4 row; the `ManualClock` thread test is a stress test (`ManualClockStressTests.cpp`), seen red under `macos-tsan` with the unsynchronised `ManualClock` after the T-002 sanitizer correction; T-012 carries the `Clock::now` allocation case. Real `Logger` sinks join in T-146. CI on 0f45276: Linux GCC, Windows MSVC and iOS simulator passed. |
| T-012 | done | 2026-12-21 | AC1 to AC4 pass on macOS (rulings G1 to G8 of the controlling agent as architect). `SpscQueue` (G3, G4: `tryPop` returns `std::optional`, exactly `Capacity` items, power of two, plain-data `T`, `dropped()`), `SnapshotSlot` (G1, G5: spin lock held only for the pointer copy and the swap, `collect` returns the number destroyed), `AllocationScope` with the global `operator new`/`delete` replacement in `ms_foundation_doubles` (G6, G7), `StressConfig.h`. Stress tests follow TESTING.md §9 (G2, G8): 4 readers, iteration counts, self-checking payloads, zero allocations asserted on every real-time side under contention. `contract.Clock` has the section `now makes no allocation`. `modules/foundation/tests/doubles/.clang-tidy` turns off one check for the allocator's file (clang-tidy compares the replacement functions with the library declarations' reserved parameter names). Fix round 1 (review, rulings H1 to H10): the replacement runs in every test executable that links the library; `SnapshotSlot` and `Signal` assert their thread in debug builds; stress defaults 1 000 000 items and 200 000 versions; allocator tests read counts before asserting (`-s` passes); hot-path checks assert zero deallocations too. Final: macos-debug 193/193, macos-asan 193/193, macos-tsan 193/193, macos-coverage 194/194; coverage of `foundation`: lines 100.0 %, branches 90.9 %. GCC and MSVC run in CI only; `[iOS]` simulator build not run here (no Xcode). |
| T-013 | done | 2026-12-21 | AC1 and AC2 pass on macOS (`ctest --preset macos-debug -R '^midi\.'`: 19 cases after the T-013 follow-ups of ruling N1 (17 when T-013 was first marked done); also asan, tsan, coverage all green). `modules/midi` holds `MidiEvent` (trivially copyable), `MessageKind`, `Channel`, `EventFlag`, `SysExView`, `kSysExMaxBytes` and one static factory per kind returning `Result<MidiEvent>`. Rulings where MIDI_SPEC.md §3 is silent: parameters are `int` so out-of-range numbers are representable; an error has category `midi`, code `midi.<field>_out_of_range` (or `midi.flags_invalid`, `midi.bits_invalid`, `midi.status_invalid`, `midi.total_size_invalid`, `midi.data_missing`, `midi.data_not_7bit`) and the field name as `path`; the factories take a single `EventFlag` (cc14: `lsbPending`; nrpn/rpn: `dataIncrement` or `dataDecrement` with value 0, or `lsbPending` with 14 bits; sysEx sets `truncated` itself); fix round 1 (rulings K1 to K7, recorded in ARCHITECTURE.md §5.2 Operations (T-013)); `realtime` accepts F8, FA, FB, FC, FE, FF (the send restriction to FA to FC is the encoder's); `sysEx` rejects size above `kSysExMaxBytes`, `totalSize` below `size`, a null pointer with size above 0, and any byte above 127. `midi` coverage: 100.0 % lines, 100.0 % branches. GCC and MSVC run in CI only; `[iOS]` simulator build not run here (no Xcode). |
| T-014 | done | 2026-12-21 | AC1 and AC2 pass on macOS (`ctest --preset macos-debug -R '^midi\.'`; also asan, tsan and coverage: 39 cases; the full suite is 246 tests, 247 under coverage, all green, `coverage_gate` included). `modules/midi` gains `EncodedBytes` (514-byte inline buffer), `MidiCodec` (a strategy per ARCHITECTURE.md §7.4, so no contract suite), `Midi1Codec` and `MidiEncoder`; one test case per vector ENC-01 to ENC-05, ENC-08 to ENC-10, ENC-16 to ENC-23, plus `each V1 kind reports unsupported` and a zero-allocation case. Rulings: N2 (`unsupported` category widened in ARCHITECTURE.md §11; code `midi.kind_unsupported`, path `kind`; operations recorded in §5.2 "Operations (T-014)"); `noteOff` encodes the event's release velocity (T1: the `8n kk 40` guarantee belongs to the producers; MIDI_SPEC.md §4.1 and TESTING.md §8.2/§8.7 say so); fix round 1: running-status test uses one codec, encoder asserts the event invariants, nrpn/rpn flags needing 14 bits report `midi.bits_invalid`. GCC and MSVC run in CI only; `[iOS]` simulator build not run here (no Xcode). |
| T-016 | done | 2026-12-21 | AC1 to AC4 pass on macOS (`ctest --preset macos-debug -R control_engine`: 13 cases, 1 stress; also asan, tsan and coverage green; `control_engine` coverage 100.0 % lines, 85.7 % branches). `modules/control_engine` holds `ValueStore`, `ValueOrigin` (factory calls `gesture()`, `preset()`, `inbound(binding)`; kind `none` before any write), `PointerEvent`, `PointerPhase`, `PointerKind`, `PointerId` (`std::uint32_t`), `Modifiers`, `WheelEvent`; the operations are listed in ARCHITECTURE.md §5.9. Rulings: stress test per TESTING.md §9 (ruling V1; BACKLOG wording aligned): the main-role thread writes gestures and drains (ARCHITECTURE.md §9.2 gives the drain to main), two threads write inbound. `drainDirty` takes its visitor by value (clang-tidy). The input event aggregates define no `operator==` (defaulted comparisons count unreachable branches against the coverage gate). GCC and MSVC run in CI only; `[iOS]` simulator build not run here (no Xcode). Fix round 1 (review, rulings L1 to L7): the stress test runs in barrier rounds (writers and main meet before and after each burst; main drains after each own write and once at the end of the burst, then checks that the last report equals the store and that no bit is left), main also toggles touched flags of a second channel group while inbound reads them; unit test for `set` inside the drain visitor; `setTouched` is main-only (§9.2 row split); `ValueStore` uses `foundation::clamp01`; §5.9 states the drain guarantees and that a value/origin pair can persist mixed. |
| T-015 | in progress | 2026-12-21 | Built by the fast track, merge WP-01a 4260452. MVP kinds only; the decoder emits sysEx, the pipeline drops it. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-017 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200. Contract suites for the new ports deferred (FAST_TRACK.md). Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-018 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200. Contract suites for the new ports deferred (FAST_TRACK.md). Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-019 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200. Contract suites for the new ports deferred (FAST_TRACK.md). Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-020 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200; R2-02 c86dc14. [iOS] AC2 met: ios-sim build exit 0 (docs/gates/G1-2026-12-21.md). Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-021 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200; R2-02 c86dc14. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-023 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. Tokens are looked up by name; no TokenId, resolveTheme or theme overrides. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-024 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. Tokens are looked up by name; no TokenId, resolveTheme or theme overrides. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-025 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. Tokens are looked up by name; no TokenId, resolveTheme or theme overrides. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-026 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. Tokens are looked up by name; no TokenId, resolveTheme or theme overrides. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-027 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. DrawList has no Path and Icon. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-028 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. DrawList has no Path and Icon. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-029 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. DrawList has no Path and Icon. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-030 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-031 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-041 | in progress | 2026-12-21 | Built by the fast track, merge R2-04 fc30ebd. NetworkMidiSession port in application; contract suite and ports.txt line deferred; no BluetoothMidiUi port. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-042 | in progress | 2026-12-21 | Built by the fast track, merge R2-10 7c43354. Two network-session tests skip in the agent shell (defaultSession is nil); [iOS] AC2 met: ios-sim build exit 0 (docs/gates/G1-2026-12-21.md). Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-043 | in progress | 2026-12-21 | Built by the fast track, merge R2-09 0b1e02e. No port: ui_juce calls juce::BluetoothMidiDevicePairingDialogue directly. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-044 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200. Not built as written: Router has one selected input and output, no PortMap. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-045 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200; R2-02 c86dc14. One selected input and output, no PortMap; connectionEpoch added in round 2. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-046 | in progress | 2026-12-21 | Built by the fast track, merge R2-10 7c43354. AC1 not met: no plist test exists; usage texts and Bonjour keys are set in app/CMakeLists.txt. [iOS] AC3 (free-account signing) for the owner, DT-01. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-056 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Model is plain aggregates with std::vector and one validateProject, not the builder types the task names. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-057 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Model is plain aggregates with std::vector and one validateProject, not the builder types the task names. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-058 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Model is plain aggregates with std::vector and one validateProject, not the builder types the task names. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-059 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Model is plain aggregates with std::vector and one validateProject, not the builder types the task names. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-060 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Model is plain aggregates with std::vector and one validateProject, not the builder types the task names. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-061 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Model is plain aggregates with std::vector and one validateProject, not the builder types the task names. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-064 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. registry::validate accepts integral doubles for integer properties. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-065 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. registry::validate accepts integral doubles for integer properties. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-066 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. registry::validate accepts integral doubles for integer properties. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-067 | in progress | 2026-12-21 | Built by the fast track, merge WP-04 336c2f5. Linear and invert only; no CurveRegistry. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-068 | in progress | 2026-12-21 | Built by the fast track, merge WP-04 336c2f5. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-069 | in progress | 2026-12-21 | Built by the fast track, merge WP-04 336c2f5. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-070 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-071 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-072 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-073 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Touch-race repair (MIDI_SPEC 9.1) not implemented: inbound is applied on main once per frame. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-074 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec; R2-02 c86dc14. Wheel, double tap and fine adjustment added in round 2. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-075 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-076 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-077 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-078 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-079 | in progress | 2026-12-21 | Built by the fast track, merge WP-05 c3538ec. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-080 | in progress | 2026-12-21 | Built by the fast track, merge WP-04 336c2f5. Fit is an enum. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-081 | in progress | 2026-12-21 | Built by the fast track, merge WP-04 336c2f5. Snap only; variant selection not built. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-082 | in progress | 2026-12-21 | Built by the fast track, merge WP-08 0799a69. Inbound MIDI applied on main once per frame; no Scheduler or io-worker. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-083 | in progress | 2026-12-21 | Built by the fast track, merge WP-08 0799a69. Inbound MIDI applied on main once per frame; no Scheduler or io-worker. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-085 | in progress | 2026-12-21 | Built by the fast track, merge WP-08 0799a69. Inbound MIDI applied on main once per frame; no Scheduler or io-worker. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-086 | in progress | 2026-12-21 | Built by the fast track, merge WP-01b 26dc200; WP-08 0799a69. Virtual ports and port status; own virtual ports are not offered in the endpoint menus. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-087 | in progress | 2026-12-21 | Built by the fast track, merge R2-04 fc30ebd. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-088 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. DrawList has no Path and Icon. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-090 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. DrawList has no Path and Icon. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-091 | in progress | 2026-12-21 | Built by the fast track, merge WP-06 f394d22. DrawList has no Path and Icon. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-092 | in progress | 2026-12-21 | Built by the fast track, merge WP-09 7757805; R2-07 42d76a6. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-093 | in progress | 2026-12-21 | Built by the fast track, merge WP-09 7757805; R2-07 42d76a6. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-094 | in progress | 2026-12-21 | Built by the fast track, merge WP-09 7757805; R2-07 42d76a6. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-095 | in progress | 2026-12-21 | Built by the fast track, merge WP-09 7757805; R2-07 42d76a6. Summary and notices only; the minimal connections model is not built (the view reads the facade). Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-096 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-097 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-098 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-099 | in progress | 2026-12-21 | Built by the fast track, merge WP-12 2fb9b89; R2-08 c278d4c; R2-09 0b1e02e. No view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-100 | awaiting human | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b. AC1 passes as `ctest -L integration`, but the test it names (a gesture to a virtual destination) is not written under that name; [iOS] AC2 for the owner (docs/device-tests/2026-12-21-ipad.md, DT-01). Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-102 | in progress | 2026-12-21 | Built by the fast track, merge WP-07 6c7479b; R2-01 f0b1e67. Subset of the task scope (FAST_TRACK.md WP-07); theme V1 keys refused. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-104 | in progress | 2026-12-21 | Built by the fast track, merge WP-07 6c7479b; R2-01 f0b1e67. Subset of the task scope (FAST_TRACK.md WP-07); theme V1 keys refused. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-105 | in progress | 2026-12-21 | Built by the fast track, merge WP-07 6c7479b; R2-01 f0b1e67. Subset of the task scope (FAST_TRACK.md WP-07); theme V1 keys refused. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-106 | in progress | 2026-12-21 | Built by the fast track, merge WP-07 6c7479b; R2-01 f0b1e67. Subset of the task scope (FAST_TRACK.md WP-07); theme V1 keys refused. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-107 | in progress | 2026-12-21 | Built by the fast track, merge WP-07 6c7479b; R2-01 f0b1e67. Subset of the task scope (FAST_TRACK.md WP-07); theme V1 keys refused. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-108 | in progress | 2026-12-21 | Built by the fast track, merge WP-07 6c7479b; R2-01 f0b1e67. Subset of the task scope (FAST_TRACK.md WP-07); theme V1 keys refused. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-110 | in progress | 2026-12-21 | Built by the fast track, merge WP-07 6c7479b; R2-01 f0b1e67. Subset of the task scope (FAST_TRACK.md WP-07); theme V1 keys refused. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-113 | in progress | 2026-12-21 | Built by the fast track, merge WP-08 0799a69. AppPaths only; scheduler port not built. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-114 | in progress | 2026-12-21 | Built by the fast track, merge WP-08 0799a69. Inbound MIDI applied on main once per frame; no Scheduler or io-worker. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-115 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-116 | in progress | 2026-12-21 | Built by the fast track, merge WP-09 7757805; R2-07 42d76a6. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-117 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-118 | in progress | 2026-12-21 | Built by the fast track, merge WP-11 d846d8b; R2-09 0b1e02e. Strip metrics were constants, tokens from round 2; no view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-120 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-121 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-122 | in progress | 2026-12-21 | Built by the fast track, merge WP-03 4a05805. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-123 | in progress | 2026-12-21 | Built by the fast track, merge R2-03 a12b9fd. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-124 | in progress | 2026-12-21 | Built by the fast track, merge R2-03 a12b9fd. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-125 | in progress | 2026-12-21 | Built by the fast track, merge WP-08 0799a69. Inbound MIDI applied on main once per frame; no Scheduler or io-worker. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-126 | in progress | 2026-12-21 | Built by the fast track, merge WP-08 0799a69; R2-04 fc30ebd. Saves are synchronous; runtime state saved 2 s after the last change. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-127 | in progress | 2026-12-21 | Built by the fast track, merge WP-10 cb01239; R2-06 bcef8ab. No group scope; inspector shows raw 0-1 values. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-128 | in progress | 2026-12-21 | Built by the fast track, merge WP-10 cb01239; R2-06 bcef8ab. No group scope; inspector shows raw 0-1 values. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-129 | in progress | 2026-12-21 | Built by the fast track, merge WP-10 cb01239; R2-06 bcef8ab. No group scope; inspector shows raw 0-1 values. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-130 | in progress | 2026-12-21 | Built by the fast track, merge WP-10 cb01239; R2-06 bcef8ab. No group scope; inspector shows raw 0-1 values. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-131 | in progress | 2026-12-21 | Built by the fast track, merge WP-10 cb01239; R2-06 bcef8ab. No group scope; inspector shows raw 0-1 values. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-132 | in progress | 2026-12-21 | Built by the fast track, merge R2-05 348cf1f. Not built as written: the learn detector lives in `application`, not `mapping`. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-133 | in progress | 2026-12-21 | Built by the fast track, merge R2-05 348cf1f. Not built as written: learn candidates go through the facade, not the engine. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-136 | in progress | 2026-12-21 | Built by the fast track, merge WP-10 cb01239; R2-06 bcef8ab; R2-08 c278d4c. Shortcuts live in the editor view. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-137 | in progress | 2026-12-21 | Built by the fast track, merge WP-12 2fb9b89; R2-08 c278d4c; R2-09 0b1e02e. No view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-138 | in progress | 2026-12-21 | Built by the fast track, merge WP-12 2fb9b89; R2-08 c278d4c; R2-09 0b1e02e. No view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-139 | in progress | 2026-12-21 | Built by the fast track, merge WP-12 2fb9b89; R2-08 c278d4c; R2-09 0b1e02e. No view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-150 | in progress | 2026-12-21 | Built by the fast track, merge R2-04 fc30ebd; R2-09 0b1e02e. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |
| T-152 | in progress | 2026-12-21 | Built by the fast track, merge WP-12 2fb9b89; R2-08 c278d4c; R2-09 0b1e02e. No view tests for the ui_juce screens. Open: Definition of done 4 (asan and tsan not run on the fast track), 5 (clang-tidy not clean: 309 findings left, fast3/tidy-report.md), 7 (GCC and MSVC jobs not confirmed); tests written with the code, no red step. Coverage gate passes (79e280e). |

**AUv3 mode (fast track, no task numbers).** The AUv3 MIDI-processor mode (ADR-21, REQ-PLAT-009 to REQ-PLAT-012) was built as packages P0 to P5 outside this task list; see FAST_TRACK.md "AUv3 mode". Gate G8 passed (`docs/gates/G8-2026-12-22.md`). Open: device scenario DT-26, prepared in `docs/device-tests/2026-12-22-ipad-auv3.md` and waiting for the owner; the AUv3 debts in FAST_TRACK.md.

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
**Spec:** ARCHITECTURE.md §3.1, §15.0, §15.1, §15.3, §15.4 (cache variables, configure, build and test presets), §15.6 (`tests/smoke/`), ADR-07, ADR-18; PLATFORM_SUPPORT.md §2; TESTING.md §5, §11, §13.1 (set-up)
**Scope:** Root `CMakeLists.txt` (C++20, extensions off, CMake ≥ 3.25; the cache variables `MS_CORE_ONLY`, `MS_SANITIZER`, `MS_COVERAGE`, `MS_CLANG_TIDY` and `BUILD_TESTING` of §15.4 declared with their defaults; `external/JUCE` and `tools/` skipped when `MS_CORE_ONLY=ON`; `tests/` added only when `BUILD_TESTING=ON`). `CMakePresets.json` (schema version 6) with all nine configure presets of §15.4, exactly the cache variables §15.4 lists for each (`macos-debug` sets `MS_CLANG_TIDY=ON`; the variable takes effect when T-005 adds its wiring), `ios-device` reading the signing team from the environment variable `MS_DEVELOPMENT_TEAM`, one build preset per configure preset and the six test presets of §15.4. `.gitignore` (`build/`). Git submodules in `external/`: JUCE at a 9.0.x release tag, Catch2 v3 and nlohmann/json at release tags; each licence is read before adding, and `external/README.md` lists dependency, tag and licence. `tests/smoke/` builds `tests_smoke` (CTest prefix `smoke.`, label `unit`). No `FetchContent` or `ExternalProject` anywhere. Out of scope: modules, adapters, `app`, the clang-tidy wiring (T-005), CI.
**Tests first:** `Toolchain compiles C++20` in `tests/smoke/` (`static_assert(__cplusplus >= 202002L)` and a runtime sum over a `std::span`). Red step, an exception to "fails on its own assertion" (TESTING.md §5): written before `CMakePresets.json` exists, so `cmake --preset macos-debug` fails for the missing preset.
**Acceptance criteria:**
- AC1 After `git submodule update --init`, `cmake --preset macos-debug && cmake --build --preset macos-debug && ctest --preset macos-debug` exits 0 and runs `smoke.Toolchain compiles C++20`.
- AC2 `grep -rE 'FetchContent|ExternalProject' --include=CMakeLists.txt --include='*.cmake' .` (excluding `external/`) finds nothing, and the configure of AC1 succeeds with nothing but the submodules.
- AC3 `git submodule status` lists exactly three submodules, each at a release tag.
- AC4 `cmake --list-presets` lists the nine configure presets of §15.4; `ctest --list-presets` lists the six test presets.
- AC5 `external/README.md` names the three dependencies with tag and licence.
- [iOS] AC6 `cmake --preset ios-sim` configures (needs full Xcode).
**Verified by:** agent — AC1 to AC5; AC6 by the agent where full Xcode is installed, otherwise by the owner in T-009.

### T-002 — Module helper, dependency matrix and test registration
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** T-001
**Requirements:** REQ-ARCH-002, REQ-ARCH-005, REQ-QUAL-016, REQ-QUAL-022, REQ-QUAL-001
**Spec:** ARCHITECTURE.md §5 (introduction), §6.1–§6.3, §15.2, §15.4 (how `MS_SANITIZER`, `MS_COVERAGE` and `BUILD_TESTING` are read), §15.6; TESTING.md §3, §11.1
**Scope:** `cmake/ModuleMatrix.cmake` with all 19 rows of §6.1 in layer order; `cmake/MsModule.cmake` with `ms_add_module` doing everything §6.3 lists: targets and alias, matrix linking with incremental build-up, warnings of §15.2 (`cmake/Warnings.cmake`), `MS_SANITIZER` and `MS_COVERAGE` as compile and link options (`cmake/Sanitizers.cmake`, `cmake/Coverage.cmake`), and only when `BUILD_TESTING` is `ON` the targets `ms_<name>_doubles` and `ms_<name>_tests` registered with `catch_discover_tests(... TEST_PREFIX "<name>.")` and the labels of §6.3; the manifest `ms_module_manifest.txt`. The root adds `modules/`, then `adapters/` and `app/` unless `MS_CORE_ONLY=ON`. Out of scope: the architecture test (T-004), `MS_CLANG_TIDY` (T-005).
**Tests first:** CTest tests that configure fixture trees in `tests/cmake/fixtures/`: `module_not_in_matrix`, `objcxx_in_pure_module`, `third_party_in_pure_module` (each must fail), `warning_is_error` (a `-Wconversion` violation fails the build), `manifest_written`, `test_prefix` (`ctest -N` lists `fixture.` names), `no_tests_without_build_testing` (with `BUILD_TESTING=OFF` no `_tests` target exists).
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -R '^cmake\.'` runs the seven fixture tests and all pass.
- AC2 The manifest has one line per module with module, layer, allowed dependencies and source roots.
- AC3 `cmake --preset core-linux-gcc -DMS_EXPECT_COMPILER_ID=` configures on the Mac without reading `adapters/` or `app/` (configure log; the empty value switches off the preset's compiler check, ARCHITECTURE.md §15.4).
- AC4 `cmake --preset macos-asan` puts `-fsanitize=address,undefined` on a fixture module's compile line and `macos-coverage` puts `-fprofile-instr-generate -fcoverage-mapping` (verbose build log).
**Verified by:** agent — AC1 to AC4.

### T-003 — Result, Error and ValidationIssue
**Stage:** 0
**Epic:** E-01
**Module:** `ms_foundation`
**Depends on:** T-002
**Requirements:** REQ-QUAL-015, REQ-ARCH-001
**Spec:** ARCHITECTURE.md §5.1, §11, ADR-15; DATA_MODEL.md §11.1 (issue format); TESTING.md §8.1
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
**Spec:** ARCHITECTURE.md §6.1, §6.2, §6.4, §7.1, §7.2; TESTING.md §3.7
**Scope:** `tests/architecture/` builds `tests_architecture` (label `architecture`), built in every preset including the core-only ones. It reads `ms_module_manifest.txt` and implements AR-1 to AR-10. AR-9 reads port names from `tests/architecture/ports.txt` (one per line, mirroring §7.2; starts empty; each task that adds a port adds its line). Fixtures in `tests/architecture/fixtures/`: one tree per rule with exactly one violation, plus one clean tree.
**Tests first:** one case per rule on its fixture (`AR-1 reports an include outside the matrix row` … `AR-10 reports a module without tests`), each asserting file, line and rule id in the message; `Clean fixture passes every rule`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L architecture` passes on the repository.
- AC2 All 11 fixture cases pass, each message naming file, line and rule id.
- AC3 `core-linux-gcc` configures the `tests_architecture` target (configure log; on the Mac with `-DMS_EXPECT_COMPILER_ID=`).
**Verified by:** agent — AC1 to AC3.

### T-005 — Formatter, linter and colour-literal check
**Stage:** 0
**Epic:** E-01
**Module:** build
**Depends on:** T-003
**Requirements:** REQ-QUAL-014, REQ-QUAL-016, REQ-QUAL-017, REQ-UX-005, REQ-ARCH-016
**Spec:** ARCHITECTURE.md §15.3, §15.4 (`MS_CLANG_TIDY`), ADR-16, ADR-17; DESIGN_SYSTEM.md §1, §15.3; TESTING.md §3.11, §13.1 (set-up)
**Scope:** `.clang-format`, `.clang-tidy` as §15.3 states (exclusions documented in the file). Both tools come from Homebrew `llvm@22` (the Xcode command-line tools ship no clang-tidy); the root finds them there. Wiring of `MS_CLANG_TIDY` as §15.4 states: `CMAKE_CXX_CLANG_TIDY` set after `external/` is added, so only own C++ sources are checked, `.mm` excluded; CTest test `format_check` (`clang-format --dry-run --Werror`); CTest test `colour_literal_check` (script in `tools/` rejecting hexadecimal colour literals and literal-built `juce::Colour` under `adapters/ui_juce/src`).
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
**Spec:** ARCHITECTURE.md §15.4 (`MS_COVERAGE`, `LLVM_PROFILE_FILE`), §15.5; TESTING.md §6
**Scope:** `tools/coverage_report.sh` (`xcrun llvm-profdata` merge and `xcrun llvm-cov` report per module, from the Xcode toolchain so they match AppleClang; test sources and doubles excluded, exclusion rule of TESTING.md) and CTest test `coverage_gate` in `macos-coverage`. The preset builds every macOS module; the gate fails when a pure module is below 90 % lines or 80 % branches and prints adapter coverage without gating it.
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
**Spec:** ARCHITECTURE.md §15.7, ADR-07; TESTING.md §11.2, §11.3, §12; DATA_MODEL.md §13.2
**Scope:** `.github/workflows/` with the jobs of §15.7 (macOS full, ASan/UBSan, TSan, coverage, iOS simulator build, Linux GCC, Windows MSVC, Format, Tools); the macOS jobs install `llvm@22` from Homebrew as T-005 requires and the "Schema check" job running the copy-to-`.json` check of DATA_MODEL.md §13.2 with `ajv-cli@5.0.0`, pinned by exact version in the workflow and not vendored (ADR-07). Submodules are checked out; nothing else is downloaded except `ajv-cli`. The Tools job builds the tool targets that exist (from E-03 on). `tools/ci_local.sh` runs the macOS presets locally in the same order. Needs the repository host decided by the owner (RISKS.md §6 question 5).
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
**Spec:** ARCHITECTURE.md §5.19, §15.0, §15.4, ADR-16, ADR-19; PLATFORM_SUPPORT.md §2; TESTING.md §8.19, §13.1
**Scope:** `app/` with JUCE GUI target `MidiSurface` (one fixed bundle identifier), `MidiSurfaceApplication` and an empty `CompositionRoot` opening one main window; deployment targets iPadOS/iOS 16 and macOS 12 (ADR-19, provisional); all iPad orientations. `tests/integration/` builds `tests_integration` with its first case. Out of scope: usage descriptions and capabilities (E-05), any feature.
**Tests first:** `CompositionRoot constructs and shuts down cleanly` (label `integration`).
**Acceptance criteria:**
- AC1 `cmake --build --preset macos-debug` builds `MidiSurface.app`; `ctest --preset macos-debug -L integration` passes.
- [iOS] AC2 `cmake --preset ios-sim && cmake --build --preset ios-sim` exits 0 (needs full Xcode).
- [iOS] AC3 `xcrun simctl install booted <app>` and `xcrun simctl launch booted <bundle id>` start the app and it still runs 10 s later (needs full Xcode).
**Verified by:** agent — AC1; AC2 and AC3 by the agent where full Xcode is installed, otherwise by the owner in T-009; the device build is part of T-009.

### T-009 — Run gate G1 and record the result
**Stage:** 0
**Epic:** E-01
**Module:** docs
**Depends on:** T-007, T-008
**Requirements:** REQ-DEV-002, REQ-DEV-003, REQ-DEV-005, REQ-QUAL-012, REQ-PLAT-001, REQ-PLAT-002
**Spec:** TESTING.md §13.0, §13.1, §14 (DT-01); ARCHITECTURE.md §16.0, ADR-07
**Scope:** The owner runs G1 from a clean clone on the Mac and the iPad with a free Apple account. The agent first creates `docs/gates/G1-YYYY-MM-DD.md` from the template. Result recorded in: that file (measurements and verdict, by the human); `docs/device-tests/YYYY-MM-DD-ipad.md` (DT-01); afterwards, by the agent, the G1 row of ARCHITECTURE.md §16.0, the exact build commands in AGENTS.md section 7 and the dependency tags in ADR-07, copied from the record (TESTING.md §13.1 step 6).
**Tests first:** — (check: the record has every template field filled and a verdict).
**Acceptance criteria:**
- AC1 Every G1 step succeeds from a clean clone without the Xcode GUI, except the one-time trust of the developer profile (G1 pass rule).
- AC2 The Linux GCC and Windows MSVC jobs are green on the same commit.
- AC3 DT-01 is PASS and the profile expiry date is recorded.
- AC4 Record, §16.0 row, AGENTS.md section 7 and ADR-07 are updated in one commit.
- AC5 The [iOS] criteria of T-001 and T-008 are confirmed on the owner's Mac with full Xcode and noted in the record.
**Verified by:** human on device — gate G1 and DT-01 (AC1 to AC3, AC5); agent — AC4 after the human has filled the record.

## E-02 — Core slices for the gates

**Goal:** the production foundation, the MIDI codec for the MVP message kinds, the lock-free value store and the routing ports with fakes and the JUCE backend exist and are tested, so that the gate tools measure production code. **Exit condition:** T-022 passes in CI.

### T-010 — Ids, geometry and signals
**Stage:** 0
**Epic:** E-02
**Module:** `ms_foundation`
**Depends on:** T-003
**Requirements:** REQ-ARCH-001, REQ-QUAL-014
**Spec:** ARCHITECTURE.md §5.1; DATA_MODEL.md §1 (id rule); TESTING.md §8.1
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
**Spec:** ARCHITECTURE.md §7.1–§7.3 (Clock, Logger); TESTING.md §8.1, §3.2, §7, §8.1
**Scope:** Ports `Clock` and `Logger` with `LogLevel`; `SteadyClock`; doubles `ManualClock`, `RecordingLogger` in `ms_foundation_doubles`; contract suites `tests/contract/ClockContract.h` and `tests/contract/LoggerContract.h` run against every implementation that exists (real Logger sinks join in E-21). Adds `Clock` and `Logger` to `tests/architecture/ports.txt`.
**Tests first:** `contract.Clock` (monotonic, non-decreasing over 10 000 reads), `contract.Logger` (accepts every level, never throws, concurrent calls from two threads are safe); `ManualClock advances only when told`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L contract` runs both suites against every implementation and passes.
- AC2 `ports.txt` lists `Clock` and `Logger`; the architecture test passes.
**Verified by:** agent — label run `contract`, label run `architecture`.

### T-012 — SPSC queue, snapshot slot and the counting allocator
**Stage:** 0
**Epic:** E-02
**Module:** `ms_foundation`
**Depends on:** T-010
**Requirements:** REQ-ARCH-011, REQ-ARCH-012, REQ-QUAL-010
**Spec:** ARCHITECTURE.md §5.1, §9, §10; MIDI_SPEC.md §15.2; TESTING.md §8.1, §8.2 (counting allocator), §9
**Scope:** `SpscQueue<T, Capacity>` (fixed capacity, no allocation after construction, `tryPush` reports full) and `SnapshotSlot<T>` (`publish` on the main thread, `acquire` on any thread without allocation under the spin lock of ARCHITECTURE.md §9.3 held only for the pointer copy, `collect` frees retired snapshots on the main thread), both `noexcept` on the hot path. The counting allocator that TESTING.md §8.2 asks for, as test support in `ms_foundation_doubles` so that every module's tests can use it: replacement global `operator new`/`operator delete` that count per thread, and a scope object that reports the allocations made inside it. TESTING.md names no location for it; this task records the location in TESTING.md §7.
**Tests first:** unit: `tryPush fails when full and keeps order`, `acquire returns the last published snapshot`, `collect frees only unreferenced snapshots`, `the counting allocator counts one new`; stress (tag `stress`, TESTING.md §9: work bounded by an iteration count, default under 2 s, `MS_STRESS_ITERATIONS`, `MS_STRESS_SEED`): one producer and one consumer exchange items with checked order and counted drops; one publisher/collector and 4 readers with no torn read, no destroyed snapshot held and no reader as last owner; zero allocations on the real-time sides under contention. Contract section `now makes no allocation` of `contract.Clock` (with the counting allocator).
**Acceptance criteria:**
- AC1 Module tests of `foundation` pass.
- AC2 Stress under TSan of `foundation` passes with no report.
- AC3 With the counting allocator, `tryPush`, `tryPop`, `acquire` and `Clock::now` make zero allocations; the `Clock` case is a section of `contract.Clock`, so it runs against `SteadyClock` and `ManualClock`.
- AC4 TESTING.md §7 names the counting allocator and its library.
**Verified by:** agent — AC1 to AC4.

### T-013 — MIDI event model
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi`
**Depends on:** T-010
**Requirements:** REQ-MIDI-001, REQ-ARCH-007, REQ-ARCH-009, REQ-ARCH-010
**Spec:** MIDI_SPEC.md §2.1, §3; ARCHITECTURE.md §5.2, §14.2; TESTING.md §8.2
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
**Depends on:** T-012, T-013
**Requirements:** REQ-MIDI-002, REQ-MIDI-004, REQ-MIDI-005, REQ-MIDI-006, REQ-MIDI-007, REQ-ARCH-009, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §4.1, §4.3, §4.5, §4.7–§4.9, §15.3 (`kEncodedBytesCapacity`); ARCHITECTURE.md §5.2, §7.4 (`MidiCodec`); TESTING.md §8.2
**Scope:** `MidiCodec` interface, `Midi1Codec`, `MidiEncoder`, `EncodedBytes` (inline buffer of `kEncodedBytesCapacity`) for note on and off, 7-bit cc, program change, channel pressure and pitch bend. The V1 kinds (§4.4, §4.6, §4.10–§4.12) return an `unsupported` error until E-31.
**Tests first:** table-driven vectors ENC-01 to ENC-05, ENC-08 to ENC-10, ENC-16 to ENC-23 (all `MVP`); `each V1 kind reports unsupported`.
**Acceptance criteria:**
- AC1 Module tests of `midi` pass with each listed vector id in a test name.
- AC2 Encoding makes zero allocations (counting allocator, T-012).
**Verified by:** agent — module tests of `midi`.

### T-015 — Decoder with running status, SysEx and real-time interleaving
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi`
**Depends on:** T-014
**Requirements:** REQ-MIDI-014, REQ-ARCH-009, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §4.2 (D1–D11), §4.11 (decoding), §4.12, §4.13, §15.3 (`kSysExMaxBytes`); TESTING.md §8.2
**Scope:** `MidiDecoder`: stateful per input, every rule D1–D11 including SysEx reassembly into a buffer of `kSysExMaxBytes` allocated at construction (a `sysEx` event with the `truncated` flag), interleaved real-time, and the counters of §4.2. Decoding SysEx is `MVP` (§4.13); showing it in the monitor is V1 (E-31). Assemblers are out of scope (E-31).
**Tests first:** every vector of §4.13 (all `MVP`: DEC-01, DEC-02, DEC-05 to DEC-17) with its emitted events and counters; `decoder state is per instance`; 10⁶ random bytes without crash.
**Acceptance criteria:**
- AC1 Module tests of `midi` pass with each listed vector id in a test name.
- AC2 After construction, decoding makes zero allocations (counting allocator).
- AC3 The random-bytes test passes under `ctest --preset macos-asan -R '^midi\.'`.
**Verified by:** agent — AC1 to AC3.

### T-016 — Value store with touched flags
**Stage:** 0
**Epic:** E-02
**Module:** `ms_control_engine`
**Depends on:** T-012
**Requirements:** REQ-ARCH-012, REQ-ARCH-013, REQ-MAP-004, REQ-CTRL-017
**Spec:** ARCHITECTURE.md §5.9, §7.4 (event types), §9.2, §9.3, §10; MIDI_SPEC.md §15.2; TESTING.md §8.9, §9
**Scope:** Creates `modules/control_engine`. `ValueStore` over channel indices `0..N-1` fixed at construction (plain integers; from T-069 `mapping::ChannelIndex` assigns them, and `mapping` does not exist in Stage 0): atomic normalised values, touched flags, dirty flags, `ValueOrigin`; `set` (ARCHITECTURE.md §8 (a)) and the reads and flag operations the flows of §8 need; ARCHITECTURE.md names only `set`, so the task records the operations it adds in §5.9. No allocation after construction. Also the input value types `PointerEvent`, `PointerPhase`, `Modifiers` and `WheelEvent` of ARCHITECTURE.md §7.4, which `ui_juce` produces from Stage 0 on. Out of scope: `Engine`.
**Tests first:** `set marks dirty once until drained`, `values are clamped to 0..1`, `origin is recorded`, `touched flag is per channel`; stress (tag `stress`, TESTING.md §9: work bounded by an iteration count, default under 2 s, `MS_STRESS_ITERATIONS`, `MS_STRESS_SEED`): one gesture writer in the main role, which also drains, and 2 inbound writer threads; no torn value, every write reported, every final value observed, touched flags set by main never cleared, zero allocations on every side.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
- AC2 Stress under TSan of `control_engine` passes.
- AC3 Writing, reading and draining make zero allocations (counting allocator).
- AC4 ARCHITECTURE.md §5.9 lists the `ValueStore` operations.
**Verified by:** agent — AC1 to AC4.

### T-017 — Endpoint directory and virtual endpoint ports
**Stage:** 0
**Epic:** E-02
**Module:** `ms_routing`
**Depends on:** T-011, T-013
**Requirements:** REQ-CONN-001, REQ-CONN-006, REQ-QUAL-005, REQ-QUAL-019, REQ-QUAL-020
**Spec:** ARCHITECTURE.md §5.8, §7.1–§7.3 (EndpointDirectory, VirtualEndpointHost), §7.4 (`EndpointListener`); MIDI_SPEC.md §12.2; TESTING.md §8.8, §3.2, §7, §8.8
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
**Spec:** ARCHITECTURE.md §7.3 (MidiSender, MidiReceiver), §7.4 (`RawMidiHandler`), §9.2; TESTING.md §8.8, §3.2, §7, §8.8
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
**Spec:** ARCHITECTURE.md §5.8, §8 (b) steps 1–2, §9.2; MIDI_SPEC.md §12.2, §15.1–§15.3; TESTING.md §8.8
**Scope:** `InputPipeline`: one per opened input, implements `RawMidiHandler`, decodes with its own `MidiDecoder`, stamps time and logical port, and delivers `RoutedMidiEvent` to a `RoutedMidiHandler`. No allocation, lock or UI call on the input thread.
**Tests first:** `bytes split across callbacks decode as one event`, `events carry the logical port`, `two pipelines keep separate running status`; a counting-allocator test over 10 000 messages.
**Acceptance criteria:**
- AC1 Module tests of `routing` pass.
- AC2 Zero allocations on the input path after construction (counting allocator).
**Verified by:** agent — module tests of `routing`.

### T-020 — JUCE backend: endpoints, hot-plug and virtual ports
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi_juce`
**Depends on:** T-017
**Requirements:** REQ-CONN-001, REQ-CONN-006, REQ-CONN-008, REQ-CONN-010, REQ-CONN-015, REQ-ARCH-019
**Spec:** ARCHITECTURE.md §5.16, §7.3; PLATFORM_SUPPORT.md (transport matrix); TESTING.md §8.16, §3.4, §8.16
**Scope:** Creates `adapters/midi_juce`. `JuceMidiBackend` implementing `EndpointDirectory` (listing both directions across transports, change listener on device changes) and `VirtualEndpointHost` (macOS and iOS). Out of scope: sending and receiving.
**Tests first:** adapter tests (label `adapter`, macOS): `contract.EndpointDirectory` and `contract.VirtualEndpointHost` run against `JuceMidiBackend`; `own virtual source appears and disappears in the list`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter` passes.
- [iOS] AC2 `cmake --build --preset ios-sim` builds the adapter (needs full Xcode; otherwise the owner checks it in T-048).
**Verified by:** agent — AC1; AC2 as stated.

### T-021 — JUCE backend: sending and receiving
**Stage:** 0
**Epic:** E-02
**Module:** `ms_midi_juce`
**Depends on:** T-018, T-020
**Requirements:** REQ-CONN-002, REQ-CONN-008, REQ-ARCH-009, REQ-ARCH-012
**Spec:** ARCHITECTURE.md §5.16, §7.3, §9.1; MIDI_SPEC.md §13; TESTING.md §8.16, §3.4, §8.16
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
**Spec:** ARCHITECTURE.md §15.6; TESTING.md §3.4, §4, §9 (soak); MIDI_SPEC.md §15.3
**Scope:** Integration test in `tests_integration` (labels `integration`, `adapter`): `JuceMidiBackend` virtual source → virtual destination → `InputPipeline` → counter check, at 1,000 messages per second, CC on channel 16 encoding a counter modulo 16384. Duration 60 s in CI, configurable for device soak.
**Tests first:** the test itself, first run against a deliberately dropping fake to see it fail.
**Acceptance criteria:**
- AC1 60 s run: zero lost, zero reordered, zero duplicated messages.
- AC2 Passes in the macOS full and TSan CI jobs.
**Verified by:** agent — `ctest --preset macos-debug -L adapter -R loopback`; CI run id.

## E-03 — Rendering proof

**Goal:** production display lists, the generic control view and the renderer draw knobs, XY pads and meters, and gate G2 decides whether the JUCE rendering path is kept (ADR-01, ADR-19). **Exit condition:** T-034 is `done`.

### T-023 — Colour values, token ids and contrast
**Stage:** 0
**Epic:** E-03
**Module:** `ms_design`
**Depends on:** T-010
**Requirements:** REQ-UX-004, REQ-UX-005
**Spec:** DESIGN_SYSTEM.md §3.1, §3.2, §5.4, §15.1; ARCHITECTURE.md §5.3; TESTING.md §8.3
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
**Spec:** DESIGN_SYSTEM.md §4 (colour primitives), §5.1–§5.5, §15.1; TESTING.md §8.3
**Scope:** Primitive and semantic colour tokens of `builtin.dark` (§4, §5.1), the user accent palette (§5.2), `SlotColours` (`base`, `dim`, `bright`, `onColor`) and `deriveSlotColours` (§5.3), as plain values; resolution into a theme comes in T-026.
**Tests first:** `every colour of §5.1 equals the table`, `every text pair has contrast ≥ 4.5 and every value indication ≥ 3` (§5.4), `the §5.2 table is regenerated from §5.3`, `deriveSlotColours is deterministic`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
- AC2 The contrast tests cover every pair listed in §5.4.
**Verified by:** agent — module tests of `design`.

### T-025 — Typography, space, shape, depth and motion tokens
**Stage:** 0
**Epic:** E-03
**Module:** `ms_design`
**Depends on:** T-024
**Requirements:** REQ-UX-005, REQ-UX-006, REQ-LAYOUT-012
**Spec:** DESIGN_SYSTEM.md §3.2, §4, §6.1–§6.4, §7.1–§7.5, §8, §9.1; ARCHITECTURE.md §5.3 (`TokenValue`); TESTING.md §8.3
**Scope:** The primitive and semantic tokens of §4 and §6 to §9.1 (type sizes and weights, spacing, radii, strokes, grid defaults, touch targets and control sizes, depth, motion durations and easings) as `TokenValue`s keyed by `TokenId`. Component tokens and theme resolution: T-026.
**Tests first:** table-driven test asserting every token of §4 and §6 to §9.1 against a table copied from DESIGN_SYSTEM.md; `minimum touch target equals §7.5`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass; every token name of §4 and §6 to §9.1 is in the table test.
**Verified by:** agent — module tests of `design`.

### T-026 — Component tokens and the resolved built-in theme
**Stage:** 0
**Epic:** E-03
**Module:** `ms_design`
**Depends on:** T-025
**Requirements:** REQ-UX-003, REQ-UX-005, REQ-DATA-008
**Spec:** DESIGN_SYSTEM.md §3.1, §3.3, §3.5, §13, §15.1; ARCHITECTURE.md §5.3; TESTING.md §8.3
**Scope:** The component tokens of §3.5 for the control types of Stage 0 and the MVP (`component.control.*`, `knob`, `fader`, `button`, `xyPad`, `drumPad`, `group`, and `meter` for `gate_bench`); `Theme` holding only `baseTheme` for now (the overrides `id`, `name`, `colors`, `palette`, `typeface` come in T-062); `ResolvedTheme` (every semantic and component token with a value, palette slots as `SlotColours`); `resolveTheme(const Theme&)` and `builtinDark()`. V1 component tokens are added by the V1 tasks of their types.
**Tests first:** `every MVP and meter component token of §3.5 resolves to its table value` (table copied from §3.5), `a token defined as a semantic token resolves to that token's value` (e.g. `component.button.borderWidth` = `stroke.hairline`), `builtinDark resolves every semantic token`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass; every `MVP` row of §3.5 and every `component.meter.*` row is in the table test.
**Verified by:** agent — module tests of `design`.

### T-027 — Display lists, paint inputs and painter registry
**Stage:** 0
**Epic:** E-03
**Module:** `ms_presentation`
**Depends on:** T-026
**Requirements:** REQ-ARCH-006, REQ-ARCH-014, REQ-ARCH-015, REQ-QUAL-007
**Spec:** ARCHITECTURE.md §5.15, §7.4 (`ControlPainter`, paint inputs, `DrawCommand`); DESIGN_SYSTEM.md §2 (R1–R13), §6.4, §11.0, §15.2; TESTING.md §8.15, §3.5, §8.15, §10.1
**Scope:** Creates `modules/presentation` (in Stage 0 it links only the modules that exist, §6.3). `DrawList`, `DrawCommand`, `Paint`, `FontSpec`, `ControlVisualState`, `SizeClass`, `TextAlign`, `StaticPaintInput`, `DynamicPaintInput` and `ControlPainter` (with `anatomyProperty`) exactly as §7.4 defines them; `PainterRegistry`; `toText(const DrawList&)` (stable text form at fixed precision for snapshots); a test helper that checks a dynamic list against R4/R5 (including the event-driven class of R4), used by every painter task. `SurfaceAnimator` is Stage 1 (E-16). Out of scope: concrete painters.
**Tests first:** `toText is stable and complete for every command kind`, `registry rejects a duplicate type`, `lookup of an unknown type fails`, `the R4 checker rejects a forbidden command and accepts the event-driven extras only for button and drumPad`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
- AC2 `toText` of one list holding every command kind matches a committed snapshot (label `snapshot`).
**Verified by:** agent — module tests of `presentation`.

### T-028 — Knob painter
**Stage:** 0
**Epic:** E-03
**Module:** `ms_presentation`
**Depends on:** T-027
**Requirements:** REQ-CTRL-001, REQ-UX-007, REQ-QUAL-007
**Spec:** DESIGN_SYSTEM.md §2, §3.5 (`component.control.*`, `component.knob.*`), §5.1, §5.2, §6.4, §7.2, §7.3, §7.5, §9.3, §11.0, §11.1; ARCHITECTURE.md §7.4; TESTING.md §8.15, §10.1
**Scope:** Knob `ControlPainter` (one anatomy): static layer (backdrop, body, track, label row) and dynamic layer (value arc, cap dot, value text, feedback tick) per §11.1, every dimension from component tokens. Learn-armed and selected are editor overlays, not painter states.
**Tests first:** snapshots `knob/default-default-<state>-v<value>-<size>` for states `idle`, `touched`, `feedback`, values 0, 0.5, 1, sizes minimum and default of §7.5; `showValue false draws no value text`; R4/R5 checker on every dynamic list.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed under the TESTING.md §10.1 names.
- AC2 The R4/R5 checker passes on every knob dynamic list.
**Verified by:** agent — module tests of `presentation`.

### T-029 — XY pad and meter painters
**Stage:** 0
**Epic:** E-03
**Module:** `ms_presentation`
**Depends on:** T-027
**Requirements:** REQ-CTRL-007, REQ-UX-007, REQ-QUAL-007
**Spec:** DESIGN_SYSTEM.md §2, §3.5 (`component.xyPad.*`, `component.meter.*`), §5.1, §5.2, §6.4, §9.3, §11.0, §11.5, §11.10; ARCHITECTURE.md §7.4; TESTING.md §8.15, §10.1
**Scope:** XY pad painter (field, grid, crosshair, puck, readout from `valueText`) and meter painter (default variant and `colourMode` of §11.10). The meter painter is production code but `meter` is a V1 type: `registerBuiltinPainters` registers it only in E-30; `gate_bench` calls it directly.
**Tests first:** snapshots per TESTING.md §10.1: XY pad for `idle`, `touched`, `feedback` at positions (0,0), (0.5,0.5), (1,1); meter at 0, 0.5, 1 and in each zone of §11.10; R4/R5 checker on every dynamic list.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed.
- AC2 The R4/R5 checker passes for both painters.
**Verified by:** agent — module tests of `presentation`.

### T-030 — Display-list renderer
**Stage:** 0
**Epic:** E-03
**Module:** `ms_ui_juce`
**Depends on:** T-027
**Requirements:** REQ-LAYOUT-011, REQ-ARCH-020
**Spec:** ARCHITECTURE.md §5.18, §7.4 (`DrawCommand`); DESIGN_SYSTEM.md §2, §15.3; TESTING.md §8.18, §3.4, §8.18
**Scope:** Creates `adapters/ui_juce`. `DrawListRenderer`: every `DrawCommand` onto `juce::Graphics` at the display scale, fonts from `FontSpec`, colours only from resolved values.
**Tests first:** adapter tests rendering each command into a `juce::Image` at scale 1 and 2 and checking pixels at known positions.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
- AC2 `colour_literal_check` passes.
**Verified by:** agent — AC1, AC2.

### T-031 — Control view and frame tick
**Stage:** 0
**Epic:** E-03
**Module:** `ms_ui_juce`
**Depends on:** T-016, T-030
**Requirements:** REQ-ARCH-013, REQ-ARCH-015, REQ-PERF-004
**Spec:** ARCHITECTURE.md §5.18, §7.4 (`PointerEvent`, `WheelEvent`), §8 (a) step 1, (b) step 5, §9; DESIGN_SYSTEM.md §2 (R2, R3, R7, R8); TESTING.md §8.18
**Scope:** `ControlView`: one generic component for every control type; caches the static layer, repaints only dynamic bounds; converts JUCE mouse and touch input to `PointerEvent` and `WheelEvent` and forwards them to a callback. A VBlank-driven frame tick (`juce::VBlankAttachment`) calling an `onFrame` callback.
**Tests first:** adapter tests: `static layer is painted once for 100 dynamic updates`, `repaint area equals dynamic bounds`, `two touches produce two pointer ids`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
- AC2 No control-type-specific code in `ControlView` (review of the diff: no type name appears).
**Verified by:** agent — AC1, AC2.

### T-032 — Golden image harness
**Stage:** 0
**Epic:** E-03
**Module:** build
**Depends on:** T-028, T-029, T-031
**Requirements:** REQ-QUAL-008, REQ-UX-007
**Spec:** ARCHITECTURE.md §15.6; TESTING.md §3.6, §10.1–§10.4; DESIGN_SYSTEM.md §15.4
**Scope:** `tests_golden` (label `golden`, macOS): renders a control through `ControlView` and `DrawListRenderer` with JUCE's software renderer into an image at scales 1 and 2, compares with `tests/golden/images/` at the §10.3 tolerance, writes a diff image on failure, regenerates with `MS_UPDATE_GOLDENS=1` (§10.4), and keeps the manifest of §10.1. First goldens: knob and XY pad in the painter states `idle`, `touched`, `feedback` (the overlay states `learnArmed` and `selected` come with the editor overlay, E-19).
**Tests first:** `a one-pixel change beyond tolerance fails`, then the knob and XY pad goldens.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L golden` passes.
- AC2 The deliberate-change test fails as expected and writes a diff image.
**Verified by:** agent — AC1, AC2.

### T-033 — gate_bench: render scenario
**Stage:** 0
**Epic:** E-03
**Module:** build
**Depends on:** T-016, T-031, T-032
**Requirements:** REQ-NFR-001, REQ-PERF-004
**Spec:** ARCHITECTURE.md §15.0 (`gate_bench`); TESTING.md §13.0, §13.2; DESIGN_SYSTEM.md §2
**Scope:** `tools/gate_bench` app target for macOS, iOS simulator and device. Scenario `render`: the synthetic surface of §15.0 (64 knobs, 16 meters, 8 XY pads; the bench fills the paint inputs itself), values animated at the G2 inbound rate through a `ValueStore` and `SnapshotSlot`, frame times and main-thread work per frame logged as CSV to the logs directory. The bench window uses JUCE's kiosk mode on iPadOS, so the G2 run also shows what kiosk mode covers of the Performance Mode window chrome (status bar, home indicator, edge gestures; RISKS.md U27). The synthetic surface and its mapping are tooling.
**Tests first:** a headless test of the CSV writer and the missed-frame computation (`interval > 1.5 × period counts as missed`).
**Acceptance criteria:**
- AC1 `gate_bench` builds with the `macos-release` preset.
- AC2 A 10 s run on the Mac writes a CSV with one row per frame and the summary of the G2 pass rule.
- AC3 The CI Tools job builds `gate_bench`.
- [iOS] AC4 `gate_bench` builds with the `ios-device` preset (needs full Xcode and `MS_DEVELOPMENT_TEAM`; otherwise the owner builds it in T-034).
**Verified by:** agent — AC1 to AC3; AC4 as stated.

### T-034 — Run gate G2 and record the result
**Stage:** 0
**Epic:** E-03
**Module:** docs
**Depends on:** T-033
**Requirements:** REQ-NFR-001, REQ-PLAT-001, REQ-LAYOUT-011, REQ-UX-006
**Spec:** TESTING.md §13.0, §13.2; ARCHITECTURE.md §16.0, ADR-01, ADR-19; RISKS.md (U27)
**Scope:** The owner runs `gate_bench render` on the reference iPad (and the Mac). Result recorded in `docs/gates/G2-YYYY-MM-DD.md` with raw data under `docs/gates/data/G2-YYYY-MM-DD/`, including a note of which window-chrome items kiosk mode covered on the iPad; afterwards the agent copies the verdict to the G2 row of ARCHITECTURE.md §16.0 and the status of ADR-01 and ADR-19.
**Tests first:** — (check: record complete, raw CSV committed).
**Acceptance criteria:**
- AC1 ≥ 99 % of refresh intervals present a new frame (a missed frame is an interval > 1.5 × refresh period).
- AC2 The 99th percentile of main-thread work per frame is ≤ the refresh period.
- AC3 §16.0, ADR-01 and ADR-19 updated in one commit with the record.
**Verified by:** human on device — gate G2 (AC1, AC2); agent — AC3.

## E-04 — Latency and feedback proof

**Goal:** the measurement peer and the gate scenarios exist, and gates G3 (touch-to-send latency, ADR-08) and G7 (feedback without loops or jumps, ADR-14) are decided. **Exit condition:** T-038 and T-040 are `done`.

### T-035 — midi_peer: list, send, receive and round trip
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-021
**Requirements:** REQ-NFR-002, REQ-NFR-005, REQ-MIDI-014
**Spec:** ARCHITECTURE.md §15.0 (`midi_peer`); TESTING.md §4, §13.0 (`midi_peer` modes and test sequences)
**Scope:** `tools/midi_peer` command-line tool for macOS: modes `list`, `send`, `receive`, `roundtrip`; can create its own virtual ports; test sequences are CC on channel 16 encoding a counter modulo 16384; `receive` reports loss, reordering, duplicates and inter-arrival statistics. Uses `ms_midi_juce` and `ms_midi`.
**Tests first:** headless tests of the sequence generator and the loss/reorder analyser with scripted input.
**Acceptance criteria:**
- AC1 `midi_peer roundtrip` over its own virtual ports for 60 s at 1,000 msg/s reports zero loss and zero reordering.
- AC2 The CI Tools job builds `midi_peer` and runs the analyser tests.
**Verified by:** agent — AC1, AC2.

### T-036 — midi_peer: echo with delay
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-035
**Requirements:** REQ-MAP-003, REQ-MAP-004
**Spec:** TESTING.md §13.0 (`midi_peer` echo), §13.7
**Scope:** Mode `echo`: returns every received channel-voice message after a configurable delay and jitter, optionally rewriting values as a host that quantises would; logs every message with timestamps.
**Tests first:** headless test: echo order equals input order for delays 0, 5 and 50 ms with jitter.
**Acceptance criteria:**
- AC1 Echo on virtual ports with 20 ms delay returns 10,000 messages in order with measured delay 20 ms ± 2 ms (p99).
**Verified by:** agent — AC1 (command and output in the change description).

### T-037 — gate_bench: touch-to-send timing and stall detector
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-033, T-035
**Requirements:** REQ-NFR-002
**Spec:** TESTING.md §13.0, §13.3; MIDI_SPEC.md §6.1, §15.4; ARCHITECTURE.md §8 (a), ADR-08
**Scope:** In `gate_bench`: a timing decorator around the `MidiSender` used by the synthetic surface, recording the pointer event timestamp and the return of `send`; a main-thread stall detector logging every callback longer than its threshold; both to CSV. Synthetic touch-to-value-to-MIDI path follows MIDI_SPEC.md §6 for linear CC only.
**Tests first:** headless tests of the decorator with `ManualClock` and of the percentile computation.
**Acceptance criteria:**
- AC1 A Mac run under the G2 load writes the G3 CSV and prints p50, p99 and the longest main-thread callback.
- AC2 The decorator adds no allocation on the send path (counting allocator).
**Verified by:** agent — AC1, AC2.

### T-038 — Run gate G3 and record the result
**Stage:** 0
**Epic:** E-04
**Module:** docs
**Depends on:** T-034, T-037
**Requirements:** REQ-NFR-002, REQ-PERF-003
**Spec:** TESTING.md §13.0, §13.3; ARCHITECTURE.md §16.0, ADR-08
**Scope:** The owner runs the G3 procedure on the reference iPad with USB MIDI to the Mac running `midi_peer receive`. Result in `docs/gates/G3-YYYY-MM-DD.md` with raw data; the agent then updates §16.0 and the status of ADR-08.
**Tests first:** — (check: record complete).
**Acceptance criteria:**
- AC1 p99 touch-to-send latency < 4 ms under the G2 load.
- AC2 The longest main-thread callback is ≤ 8 ms.
- AC3 §16.0 and ADR-08 updated with the record.
**Verified by:** human on device — gate G3 (AC1, AC2); agent — AC3.

### T-039 — gate_bench: feedback scenario
**Stage:** 0
**Epic:** E-04
**Module:** build
**Depends on:** T-036, T-037
**Requirements:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004
**Spec:** TESTING.md §13.0, §13.7; MIDI_SPEC.md §9.1, §9.3; ADR-14
**Scope:** Scenario `feedback` in `gate_bench`: the synthetic surface receives through `InputPipeline`, applies inbound values to untouched channels only, never sends an inbound value, and logs per channel the outgoing messages with their cause, inbound values applied while touched, the final value and step-backs with their duration. Tooling only: the production rules come in E-12.
**Tests first:** headless tests of the step-back detector (`> 2 % for ≥ 2 frames`) and of cause tagging.
**Acceptance criteria:**
- AC1 A Mac run against `midi_peer echo` writes the G7 CSV and prints the four G7 counters.
**Verified by:** agent — AC1.

### T-040 — Run gate G7 and record the result
**Stage:** 0
**Epic:** E-04
**Module:** docs
**Depends on:** T-039
**Requirements:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004
**Spec:** TESTING.md §13.0, §13.7; MIDI_SPEC.md §9.3 (`kReleaseHold`); ARCHITECTURE.md §16.0, ADR-14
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

**Goal:** every MVP transport is proven in both directions, reconnection and resume work without a restart, and the free Apple account is shown to be sufficient (gates G4, G5, G6). **Exit condition:** T-048, T-049 and T-050 are `done`.

### T-041 — Network session and Bluetooth pairing ports
**Stage:** 0
**Epic:** E-05
**Module:** `ms_application`
**Depends on:** T-011
**Requirements:** REQ-CONN-003, REQ-CONN-004, REQ-QUAL-005, REQ-QUAL-019
**Spec:** ARCHITECTURE.md §5.14, §7.1–§7.3 (NetworkMidiSession, BluetoothMidiUi); TESTING.md §8.14, §3.2, §7, §8.14
**Scope:** Creates `modules/application`. Ports `NetworkMidiSession` (`NetworkSessionState`, `NetworkPeer`, listener) and `BluetoothMidiUi`; doubles `FakeNetworkMidiSession`, `FakeBluetoothMidiUi`; contract suites; both added to `ports.txt`.
**Tests first:** `contract.NetworkMidiSession` (unavailable session ignores `setEnabled`, enabling reports state, peers listed, connect and disconnect change `connected`, listener fires), `contract.BluetoothMidiUi` (pairing callback fires exactly once).
**Acceptance criteria:**
- AC1 Both contract suites pass against the fakes.
- AC2 `ports.txt` lists both; the architecture test passes.
**Verified by:** agent — label runs `contract` and `architecture`.

### T-042 — Apple network MIDI session
**Stage:** 0
**Epic:** E-05
**Module:** `ms_platform_apple`
**Depends on:** T-041
**Requirements:** REQ-CONN-003, REQ-CONN-008, REQ-ARCH-022
**Spec:** ARCHITECTURE.md §5.17, §7.3; PLATFORM_SUPPORT.md (network MIDI); MIDI_SPEC.md §12.5; TESTING.md §8.17, §3.4, §8.17
**Scope:** Creates `adapters/platform_apple` (Objective-C++). `AppleNetworkMidiSession` over `MIDINetworkSession`: enable, session name, connections, discovered peers, connect, disconnect, change notifications on the main thread.
**Tests first:** adapter test on macOS: `contract.NetworkMidiSession` against `AppleNetworkMidiSession` (peer discovery cases skipped when no peer exists, reported as skipped).
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^platform_apple\.'` passes.
- [iOS] AC2 `cmake --build --preset ios-sim` builds the adapter (needs full Xcode; otherwise the owner checks it in T-048).
**Verified by:** agent — AC1; AC2 as stated.

### T-043 — JUCE Bluetooth pairing dialogue
**Stage:** 0
**Epic:** E-05
**Module:** `ms_ui_juce`
**Depends on:** T-031, T-041
**Requirements:** REQ-CONN-004, REQ-CONN-008
**Spec:** ARCHITECTURE.md §5.18, §7.3 (BluetoothMidiUi); PLATFORM_SUPPORT.md (Bluetooth central); TESTING.md §8.18
**Scope:** `JuceBluetoothMidiUi` over `juce::BluetoothMidiDevicePairingDialogue`; `centralPairingAvailable` false where the platform has none.
**Tests first:** adapter test: `contract.BluetoothMidiUi` against `JuceBluetoothMidiUi` in its non-interactive cases.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
**Verified by:** agent — AC1; the dialogue itself is exercised in T-048.

### T-044 — Port map and endpoint matching
**Stage:** 0
**Epic:** E-05
**Module:** `ms_routing`
**Depends on:** T-017
**Requirements:** REQ-CONN-011, REQ-CONN-015, REQ-CONN-016, REQ-CONN-017, REQ-NFR-003
**Spec:** MIDI_SPEC.md §12.1–§12.4 (RT-01 to RT-04); ARCHITECTURE.md §5.8, §8 (e); TESTING.md §8.8
**Scope:** `PortMap`, `PortStatus` and the pure matching function (system id first, then name) that `Router::reconcile` uses.
**Tests first:** vectors RT-01 to RT-04; `own virtual endpoints are never matched`, `a missing endpoint gives status missing`.
**Acceptance criteria:**
- AC1 Module tests of `routing` pass with every RT vector.
**Verified by:** agent — module tests of `routing`.

### T-045 — Router
**Stage:** 0
**Epic:** E-05
**Module:** `ms_routing`
**Depends on:** T-019, T-044
**Requirements:** REQ-CONN-011, REQ-CONN-015, REQ-CONN-016, REQ-NFR-003, REQ-NFR-004
**Spec:** ARCHITECTURE.md §5.8, §8 (e), (g); MIDI_SPEC.md §12.2 (the `Router` allocates the `InputPipeline` before `MidiReceiver::open`), §12.3, §13; TESTING.md §8.8, §9
**Scope:** `Router`: `applyPortMap`, `reconcile` on directory changes, `refresh` (reopen handles reporting gone or failed), `statusChanged` signal, `send(port, bytes)` to the mapped output, one `InputPipeline` per mapped input. Uses the routing ports only.
**Tests first:** with fakes: `unplug then replug reopens and reports connected`, `send to an unmapped port reports unmapped`, `refresh reopens a failed handle`, `statusChanged fires once per change`.
**Acceptance criteria:**
- AC1 Module tests of `routing` pass.
- AC2 Stress under TSan of `routing`: hot-plug events during 10⁶ sends, no report.
**Verified by:** agent — AC1, AC2.

### T-046 — Usage descriptions and capabilities
**Stage:** 0
**Epic:** E-05
**Module:** `app`
**Depends on:** T-008
**Requirements:** REQ-DEV-005, REQ-CONN-003, REQ-CONN-004, REQ-PLAT-007, REQ-PLAT-008
**Spec:** PLATFORM_SUPPORT.md (capabilities, free-account limits); TESTING.md §13.6
**Scope:** One shared Info.plist fragment and entitlements used by `MidiSurface` and `gate_bench`: Bluetooth and local-network usage descriptions, Bonjour service for network MIDI, only capabilities a free account may sign. No network access other than local MIDI.
**Tests first:** a CTest script test that checks the built app's plist for each required key.
**Acceptance criteria:**
- AC1 The plist test passes for the macOS build.
- [iOS] AC2 The plist test passes for the `ios-sim` build (needs full Xcode; otherwise the owner checks it in T-050).
- [iOS] AC3 The `ios-device` build signs with a free account (needs full Xcode; the owner confirms it in T-050).
**Verified by:** agent — AC1; AC2 as stated; AC3 in T-050.

### T-047 — gate_bench: echo scenario, transport panel and lifecycle log
**Stage:** 0
**Epic:** E-05
**Module:** build
**Depends on:** T-037, T-042, T-043, T-045, T-046
**Requirements:** REQ-CONN-002, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-NFR-003, REQ-NFR-004
**Spec:** TESTING.md §13.0, §13.4, §13.5, §13.6
**Scope:** Scenario `echo` in `gate_bench`: a transport panel listing endpoints, toggling the network session and connecting peers, opening Bluetooth pairing and showing its own virtual ports; sends and checks counter sequences in both directions; logs `Router` status changes, suspend and resume times and time to first message per direction.
**Tests first:** headless tests of the per-direction loss and order checker and of the reconnect timer.
**Acceptance criteria:**
- AC1 On the Mac, echo through `midi_peer echo` over virtual ports reports zero loss both ways.
- [iOS] AC2 The `ios-device` build of `gate_bench` installs from the command line (needs full Xcode; otherwise the owner does it in T-048).
**Verified by:** agent — AC1; AC2 as stated.

### T-048 — Run gate G4 and record the result
**Stage:** 0
**Epic:** E-05
**Module:** docs
**Depends on:** T-047
**Requirements:** REQ-CONN-002, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-NFR-005, REQ-MIDI-014
**Spec:** TESTING.md §13.0, §13.4, §14 (DT-02 to DT-06, DT-08, DT-09); PLATFORM_SUPPORT.md (register)
**Scope:** The owner runs G4 per transport: USB on iPad and Mac, IDAM, network session, Bluetooth central, virtual ports on macOS and iPadOS. Results in `docs/gates/G4-YYYY-MM-DD.md` and in the device-test files for DT-02, DT-03, DT-04, DT-05, DT-06, DT-08, DT-09.
**Tests first:** — (check: one verdict per transport).
**Acceptance criteria:**
- AC1 Per transport, both directions deliver every message in order.
- AC2 The 30-minute soak per transport has zero loss and zero reordering.
- AC3 Each of DT-02 to DT-06, DT-08 and DT-09 has a recorded verdict.
**Verified by:** human on device — gate G4 and the listed scenarios.

### T-049 — Run gate G5 and record the result
**Stage:** 0
**Epic:** E-05
**Module:** docs
**Depends on:** T-047
**Requirements:** REQ-NFR-003, REQ-NFR-004, REQ-CONN-015, REQ-CONN-016
**Spec:** TESTING.md §13.0, §13.5, §14 (DT-10, DT-11)
**Scope:** The owner runs G5: unplug and replug, sleep and wake, background and foreground, 10 repetitions per case and transport. Results in `docs/gates/G5-YYYY-MM-DD.md`, DT-10 and DT-11.
**Tests first:** — (check: 10 rows per case).
**Acceptance criteria:**
- AC1 First message in both directions within 3 s after each event, in all repetitions.
- AC2 No restart of the app was needed.
- AC3 DT-10 and DT-11 have recorded verdicts.
**Verified by:** human on device — gate G5, DT-10, DT-11.

### T-050 — Run gate G6 and record the result
**Stage:** 0
**Epic:** E-05
**Module:** docs
**Depends on:** T-047
**Requirements:** REQ-DEV-005, REQ-PLAT-007, REQ-PLAT-008
**Spec:** TESTING.md §13.0, §13.6; PLATFORM_SUPPORT.md (free-account limits)
**Scope:** The owner checks every MVP feature that `gate_bench` and the app skeleton exercise (signing, Bluetooth, local network, virtual ports, background behaviour) with a free account and without internet. Result in `docs/gates/G6-YYYY-MM-DD.md`.
**Tests first:** — (check: one row per MVP feature of the G6 list).
**Acceptance criteria:**
- AC1 Every MVP feature of the G6 list works on the free account.
- AC2 Every feature works with Wi-Fi internet access disabled (local network only).
**Verified by:** human on device — gate G6.

## E-06 — Stage 0 close-out

**Goal:** gate outcomes are recorded everywhere they matter, owner decisions due at the end of Stage 0 are taken, and the MVP backlog is re-validated. **Exit condition:** T-055 is `done`; Stage 1 starts.

### T-051 — Update platform support from the gate records
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-009, T-034, T-038, T-040, T-048, T-049, T-050
**Requirements:** REQ-CONN-009, REQ-DEV-005
**Spec:** PLATFORM_SUPPORT.md (matrix, register §10); TESTING.md §13.0 (gate records)
**Scope:** Copy every gate verdict into the PLATFORM_SUPPORT.md matrix and close the register items the gates settle; list every transport that failed G4 as limited; list the features that need a paid account (none if G6 passed).
**Tests first:** — (check: every register item 1–26 is either closed with a gate record link or still open with a reason).
**Acceptance criteria:**
- AC1 Every closed register item links a `docs/gates/` record.
- AC2 Every G4 failure appears as limited.
**Verified by:** agent — AC1, AC2 (links resolve, check script clean).

### T-052 — Decide the minimum OS versions
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-051
**Requirements:** REQ-PLAT-006
**Spec:** RISKS.md §6 question 7; ARCHITECTURE.md ADR-19; PLATFORM_SUPPORT.md §2
**Scope:** The owner decides the minimum OS versions from the gate records; the agent records the decision in PLATFORM_SUPPORT.md §2 and ADR-19 and changes the deployment targets of T-008 if they differ.
**Tests first:** — (check: the decision is dated and names its evidence).
**Acceptance criteria:**
- AC1 The owner's decision is recorded in PLATFORM_SUPPORT.md §2 and ADR-19.
- AC2 The deployment targets in the build equal the recorded versions (`cmake --build` log).
**Verified by:** human — owner decision (AC1); agent — AC2.

### T-053 — Record gate outcomes and update risks
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-051
**Requirements:** REQ-DEV-013, REQ-DEV-012
**Spec:** ARCHITECTURE.md §16.0, ADR-01, ADR-08, ADR-14, ADR-19; RISKS.md (register, §7 review)
**Scope:** Complete ARCHITECTURE.md §16.0 for G1 to G7 with adopted fallbacks; set ADR statuses; draft the ADR for the window-chrome items kiosk mode did not cover in T-034 (documented limitation in PLATFORM_SUPPORT.md, or a new `application` port implemented by `ms_platform_apple`), for the owner to decide; update RISKS.md probabilities and statuses for every risk a gate touched.
**Tests first:** — (check: seven rows filled; every risk touched by a gate has a dated note).
**Acceptance criteria:**
- AC1 §16.0 has a verdict and record link for every gate.
- AC2 No ADR tied to a gate is still `Provisional`.
**Verified by:** agent — AC1, AC2.

### T-054 — Document licence terms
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

### T-055 — Stage 0 device session and backlog re-validation
**Stage:** 0
**Epic:** E-06
**Module:** docs
**Depends on:** T-052, T-053, T-054
**Requirements:** REQ-DEV-008, REQ-DEV-012, REQ-QUAL-011
**Spec:** ROADMAP.md §3, §7, §9; RISKS.md §6 questions 10, 11, 17; TESTING.md §14 (device-test template)
**Scope:** The agent re-validates every Stage 1 task against the gate outcomes: adds contingency tasks from ROADMAP.md for each adopted fallback, marks affected tasks, and lists the owner questions due before MVP UI work (RISKS.md §6 questions 10, 11 and 17). The owner approves the result. The Stage 0 device-session summary is recorded in `docs/device-tests/`.
**Tests first:** — (check: check script clean; every adopted fallback has its tasks).
**Acceptance criteria:**
- AC1 Every adopted fallback has its contingency tasks in this backlog.
- AC2 The owner's approval and answers to questions 10, 11 and 17 are recorded in RISKS.md.
- AC3 The Stage 0 device-session summary links every gate and DT record of Stage 0.
**Verified by:** agent — AC1, AC3; human — owner approval (AC2).

# Stage 1 — MVP

Tasks of this stage whose only prerequisite is the end of Stage 0 depend on T-055. Sections follow the milestones: M1 (E-10, E-11, E-12, E-13, E-22, E-16, E-17), M2 (E-14), M3 (E-18, E-19), M4 (E-20, E-21, E-15), M5 (E-23).

## E-10 — Domain: model, registry and design tokens

**Goal:** the immutable project model with its factories, theme resolution and the control-type registry with its validation exist. **Exit condition:** T-066 is `done`.

### T-056 — Model building blocks
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-055
**Requirements:** REQ-ARCH-011, REQ-ARCH-021, REQ-DATA-027
**Spec:** DATA_MODEL.md §1, §12.1; ARCHITECTURE.md §5.4, ADR-04; TESTING.md §8.4
**Scope:** Creates `modules/model`. Id types (`ProjectId`, `PageId`, `ControlId`, `BindingId`, `LogicalPortId`, `LayoutVariantId`, `PresetId`), `ControlType`, value-channel names and property keys, `List<T>` and `Map<K, V>` (immutable, structural sharing), MIDI channel, `PropertyValue`, `PropertyBag`. Type names follow ARCHITECTURE.md §5.4; types it does not name follow DATA_MODEL.md §12.1.
**Tests first:** `id pattern accepts and rejects per §12.1`, `withReplaced shares unchanged elements` (pointer equality), `Map keeps insertion order`, `PropertyValue accessor of the wrong kind fails`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
- AC2 Copying a `List` of 1,000 elements copies no element (counting allocator, T-012).
**Verified by:** agent — module tests of `model`.

### T-057 — Bindings and binding targets for the MVP
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-013, T-056
**Requirements:** REQ-CFG-022, REQ-MAP-006, REQ-MAP-007, REQ-DATA-007, REQ-MIDI-002, REQ-MIDI-004, REQ-MIDI-005, REQ-MIDI-006, REQ-MIDI-007
**Spec:** DATA_MODEL.md §5.1, §5.3, §10.4, §11.1 (stage 2a), §11.2, §12.2; TESTING.md §8.4
**Scope:** `Binding` (`id`, `source`, `direction`, target, `range`) with `valueKind()` (DATA_MODEL.md §5.3, §12.2: `note` is a value message and returns `value`; `programChange` with a fixed `program` returns `event`), `BindingValueKind`, and `BindingTarget` with the MVP message alternatives only (note, cc, programChange, pitchBend, channelPressure), with the local invariants of §12.2 in their factories. The MVP build has no member for `outputPort`, `inputPort`, `relative` and `maxRate` (§10.4); E-31 and E-32 add them.
**Tests first:** one test per stage-2a code the binding factories report (DATA_MODEL.md §11.2: resolution, range on event messages, direction of event messages, duplicate binding id), each asserting the JSON Pointer path; `valueKind of note is value`, `valueKind of cc is value`, `valueKind of programChange with program is event`, `an in or inout note binding is accepted`; `three faults give three issues`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
- AC2 Every factory reports all violations, not only the first.
**Verified by:** agent — module tests of `model`.

### T-058 — Controls and styles
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-025, T-057
**Requirements:** REQ-DATA-004, REQ-DATA-005, REQ-DATA-008, REQ-CFG-002, REQ-CFG-003, REQ-CFG-005, REQ-CFG-009, REQ-CFG-025
**Spec:** DATA_MODEL.md §3.6, §7.2, §12.2; DESIGN_SYSTEM.md §3.4, §6.4; TESTING.md §8.4
**Scope:** `Control` (`id`, `type`, `name`, `props`, `style`, `bindings`, `children`), `Style` with the members of §7.2 that the MVP uses (colour, show value, font size and weight, align, variant, fill origin) and their factories. Whether a member is allowed for a type is a registry rule (T-065), not a model rule.
**Tests first:** `a control keeps the order of its children`, `style colour accepts a palette slot and an Rgba`, `font size and weight accept the tokens of §6.4`, `align accepts only the values of §7.2`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
**Verified by:** agent — module tests of `model`.

### T-059 — Pages, layout variants, ports and presets
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-058
**Requirements:** REQ-DATA-002, REQ-DATA-003, REQ-DATA-006, REQ-DATA-011, REQ-LAYOUT-013, REQ-EDIT-005
**Spec:** DATA_MODEL.md §3.2–§3.5, §6.1, §6.2, §8, §12.2; TESTING.md §8.4
**Scope:** Project metadata, `LogicalPortDecl`, project defaults, `LayoutVariant` (canvas, fit, grid, match), `Page`, page layout, `Placement`, `Preset` (value type only; preset features are V1) with their local invariants.
**Tests first:** `placement size must be positive`, `grid size within §6.1`, `canvas size within §6.1`, `page keeps controls and layouts`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
**Verified by:** agent — module tests of `model`.

### T-060 — Project factory with cross-reference rules
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-059
**Requirements:** REQ-DATA-026, REQ-DATA-027, REQ-ARCH-011
**Spec:** DATA_MODEL.md §11.1 (stage 2a), §11.2, §12.2 (factories and invariants); TESTING.md §8.4
**Scope:** `Project` and `Project::create` checking every cross-reference rule of §12.2 and returning warnings beside the value.
**Tests first:** one test per stage-2a code of §11.2 raised by `Project::create` (`E_DUPLICATE_ID`, `E_REF_PORT`, `E_REF_VARIANT`, `E_REF_CONTROL`, `E_PLACEMENT_OUT_OF_BOUNDS`, `E_PLACEMENT_PARENT_MISSING`, `E_NESTING_TOO_DEEP`, `E_TOO_MANY_CONTROLS`, `W_PAGE_LAYOUT_MISSING`, `W_CONTROL_UNPLACED`, `W_THEME_UNKNOWN_TOKEN`), each with its path; `issues are capped at 100`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass, one test per listed code.
- AC2 The model of `docs/examples/mixer.midisurface`, built in code, is accepted with no issue.
**Verified by:** agent — module tests of `model`.

### T-061 — Queries and with-operations
**Stage:** 1
**Epic:** E-10
**Module:** `ms_model`
**Depends on:** T-060
**Requirements:** REQ-ARCH-011, REQ-DATA-027
**Spec:** DATA_MODEL.md §12.2 (queries and with-operations); ARCHITECTURE.md ADR-04; TESTING.md §8.4
**Scope:** The queries and with-operations of §12.2 and those editing needs (insert, remove and reorder controls and pages, replace a control at a path, set a placement); each returns `Result` where an invariant could break.
**Tests first:** `findControl finds a nested child`, `withPlacement leaves other pages shared` (pointer equality), `removing a group removes its children`, `an operation breaking an invariant returns the issue`.
**Acceptance criteria:**
- AC1 Module tests of `model` pass.
**Verified by:** agent — module tests of `model`.

### T-062 — Theme overrides
**Stage:** 1
**Epic:** E-10
**Module:** `ms_design`
**Depends on:** T-055, T-026
**Requirements:** REQ-UX-003, REQ-UX-005, REQ-DATA-008
**Spec:** DESIGN_SYSTEM.md §3.3, §5.2, §13, §15.1; DATA_MODEL.md §7.1, §10.4 (theme keys in an MVP build), §11.2 (`W_THEME_UNKNOWN_TOKEN`); TESTING.md §8.3
**Scope:** `Theme` gains `id`, `name` and the sparse overrides `colors`, `palette`, `typeface`; `resolveTheme` applies them over `builtin.dark` as §3.3 states and reports unknown token keys for the warning. An MVP build applies overrides read from a file but offers no editor for them (E-36).
**Tests first:** `a colour override replaces the semantic token`, `a palette override re-derives the slot colours`, `an unknown token key is reported`, `no override resolves to builtinDark`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
**Verified by:** agent — module tests of `design`.

### T-063 — Chrome icon set
**Stage:** 1
**Epic:** E-10
**Module:** `ms_design`
**Depends on:** T-062
**Requirements:** REQ-UX-001, REQ-UX-005
**Spec:** DESIGN_SYSTEM.md §10.1, §10.2; TESTING.md §8.3
**Scope:** `IconSet` with the built-in chrome icons of §10.2 as path data.
**Tests first:** `every icon of §10.2 exists`, `icons lie within their unit box`.
**Acceptance criteria:**
- AC1 Module tests of `design` pass.
**Verified by:** agent — module tests of `design`.

### T-064 — Control-type registry core
**Stage:** 1
**Epic:** E-10
**Module:** `ms_registry`
**Depends on:** T-061
**Requirements:** REQ-CTRL-017, REQ-CFG-001, REQ-ARCH-006
**Spec:** DATA_MODEL.md §4.0, §4.1, §12.4; ARCHITECTURE.md §5.5, §14.1; TESTING.md §8.5
**Scope:** Creates `modules/registry`. `ControlTypeDefinition`, `ValueChannelDecl` (accepted `BindingValueKind`s), `PropertyDescriptor`, `PropertyConstraint`, `Capabilities`, `ControlCategory`, `ControlTypeRegistry`.
**Tests first:** `a duplicate type is rejected`, `channels keep declaration order`, `a descriptor default satisfies its constraint`.
**Acceptance criteria:**
- AC1 Module tests of `registry` pass.
**Verified by:** agent — module tests of `registry`.

### T-065 — Registry validation: per-type rules
**Stage:** 1
**Epic:** E-10
**Module:** `ms_registry`
**Depends on:** T-064
**Requirements:** REQ-CFG-001, REQ-DATA-025, REQ-DATA-026
**Spec:** DATA_MODEL.md §10.4, §11.1 (stage 2b), §11.2, §12.4; ARCHITECTURE.md §5.5; TESTING.md §8.5
**Scope:** `validate(const model::Project&, const ControlTypeRegistry&)` with every per-type rule: type registered (`E_TYPE_NOT_SUPPORTED`, whether or not the format defines the type), `props` and `style` keys and values against the descriptors, `bindings` only on types with value channels, `children` only on container types, `source` exists, value kind accepted by the source, direction allowed for the type. `storage` holds no per-type rule.
**Tests first:** one test per stage-2b code of §11.2 for these rules, each asserting its path; `a key of a later release and a misspelt key give the same code`.
**Acceptance criteria:**
- AC1 Module tests of `registry` pass, one test per stage-2b code covered here.
**Verified by:** agent — module tests of `registry`.

### T-066 — Registry validation: sizes and presets
**Stage:** 1
**Epic:** E-10
**Module:** `ms_registry`
**Depends on:** T-065
**Requirements:** REQ-LAYOUT-012, REQ-DATA-026
**Spec:** DATA_MODEL.md §11.2, §12.4; DESIGN_SYSTEM.md §7.5; TESTING.md §8.5
**Scope:** `validate` part 2: `W_PLACEMENT_BELOW_MINIMUM` and the preset rules (`E_PRESET_SOURCE`, `E_PRESET_VALUE`). In `ms_registry_doubles`: `fixtureControlTypeRegistry()` (TESTING.md §8.5, §8.12): a continuous single-channel type, a binary type and a container type with full descriptors, for the tests of modules that must not link `controls`.
**Tests first:** one test per listed code with its path; `fixtureControlTypeRegistry validates a project using each fixture type`.
**Acceptance criteria:**
- AC1 Module tests of `registry` pass; every stage-2b code of §11.2 has a test in T-065 or here.
**Verified by:** agent — module tests of `registry`.

## E-11 — MIDI codec and mapping

**Goal:** a compiled surface maps every channel to its bindings in both directions with the MVP value pipeline. **Exit condition:** T-069 is `done`.

### T-067 — Value transforms and the curve registry
**Stage:** 1
**Epic:** E-11
**Module:** `ms_mapping`
**Depends on:** T-066
**Requirements:** REQ-CFG-013, REQ-CFG-014, REQ-ARCH-006, REQ-ARCH-007
**Spec:** ARCHITECTURE.md §5.7, §14.3; DATA_MODEL.md §2.1, §4.0 (`invert`, `curve`, `steps`), §10.4; UI_UX_SPEC.md §7.1 (UX-CTL-01, UX-CTL-06); TESTING.md §8.7
**Scope:** Creates `modules/mapping`. `ValueTransform`, `TransformChain` (forward and inverse of the control's invert; curve and steps are V1, E-33), `CurveRegistry` and `registerBuiltinCurves` registering `linear` only. MIDI_SPEC.md §6.3 has no vector for this stage.
**Tests first:** own cases: `linear is identity`, `invert maps 0.2 to 0.8 and back`, `inverse of forward returns the input over 0..1 in steps of 0.001`, `an unregistered curve id is not found`.
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass.
**Verified by:** agent — module tests of `mapping`.

### T-068 — Range mapping
**Stage:** 1
**Epic:** E-11
**Module:** `ms_mapping`
**Depends on:** T-014, T-067
**Requirements:** REQ-MAP-007, REQ-MIDI-002, REQ-MIDI-004, REQ-MIDI-006
**Spec:** ARCHITECTURE.md §5.7 (range mapping); MIDI_SPEC.md §6.1 (stages 1–2, `note` rule), §6.2 (stage 2, round-trip property), §6.3, §8.5 (CTL-10, CTL-11); DATA_MODEL.md §5.1 (`range`), §5.3 (default ranges per message type); TESTING.md §8.7
**Scope:** `RangeMapping` exactly as §5.7 defines it: `toRaw`, `toNormalised`, `noteVelocity` (at least 1, only for v > 0). Pure and stateless. Out of scope: note state and press-only events (VAL-12, VAL-23, VAL-24 are tested in T-071), the channel-kind stage of §6.2 (T-073), displayed values (`presentation`, T-088).
**Tests first:** VAL-01 to VAL-06, VAL-13 to VAL-17 and VAL-19 (all `MVP`), each id in a test name; the velocity part of CTL-10 (range 20–100, v 1 → 100) and CTL-11 (range 100–0, v 1 → 1); the round-trip property of §6.2 over 0–127, 127–0, 0–16383, 16383–0 and 5–9; `min = max` in both directions. VAL-07 and VAL-22 are `V1` (E-31, E-33).
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass with every listed vector id.
- AC2 The round-trip property holds for every raw value of the five ranges.
**Verified by:** agent — module tests of `mapping`.

### T-069 — Surface compilation
**Stage:** 1
**Epic:** E-11
**Module:** `ms_mapping`
**Depends on:** T-068
**Requirements:** REQ-MAP-002, REQ-MAP-006, REQ-ARCH-012, REQ-MIDI-014
**Spec:** ARCHITECTURE.md §5.7, §8 (a) step 4, (b) step 4, (d) step 3; MIDI_SPEC.md §6, §12.1; DATA_MODEL.md §5.3; TESTING.md §8.7
**Scope:** `compile(const Project&, const ControlTypeRegistry&, const CurveRegistry&) -> Result<CompiledSurface>` with `ChannelIndex` (dense index per value channel, plus each channel's kind from its `ValueChannelDecl`), each control's `TransformChain`, the `OutgoingBinding` table per channel (each with its `RangeMapping`), `BindingIndex` per binding, `generation`, `cc14Pairs()` (empty in an MVP build) and the allocation-free `IncomingMatch` lookup by logical port, kind, channel and number.
**Tests first:** with `fixtureControlTypeRegistry()`: `every channel gets one dense index`, `a channel with three bindings yields three outgoing bindings in order`, `incoming lookup finds every in and inout binding`, `each compile has a new generation`; lookup with the counting allocator.
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass.
- AC2 `IncomingMatch` lookup makes zero allocations (counting allocator).
**Verified by:** agent — module tests of `mapping`.

## E-12 — Control engine and built-in MVP control types

**Goal:** gestures become values and MIDI, inbound MIDI becomes values under the feedback rules, and the seven MVP control types are registered. **Exit condition:** T-079 is `done`.

### T-070 — MIDI event sink port
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-016, T-069
**Requirements:** REQ-QUAL-005, REQ-QUAL-020, REQ-ARCH-008
**Spec:** ARCHITECTURE.md §7.2, §7.3 (MidiEventSink); TESTING.md §8.9
**Scope:** `OutgoingMidi{port, event, cause}`, port `MidiEventSink`, double `RecordingMidiEventSink`, contract suite; `MidiEventSink` added to `ports.txt`.
**Tests first:** `contract.MidiEventSink` (accepts every MVP kind, `noexcept`, keeps order).
**Acceptance criteria:**
- AC1 The contract suite passes against the double; the architecture test passes.
**Verified by:** agent — label runs `contract` and `architecture`.

### T-071 — Engine gesture path with deduplication
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-070
**Requirements:** REQ-MAP-006, REQ-MAP-008, REQ-PERF-003, REQ-ARCH-006, REQ-MIDI-004
**Spec:** ARCHITECTURE.md §5.9, §7.4 (`ControlBehavior`, `BehaviorContext`), §8 (a); MIDI_SPEC.md §6.1 (message rules), §6.3 (VAL-12, VAL-23, VAL-24), §8.1, §10.1, §10.3; TESTING.md §8.9
**Scope:** `PointerState`, `ControlBehavior`, `BehaviorContext`, `BehaviorOutput`, `BehaviorRegistry`; `Engine` built from a `CompiledSurface`; `Engine::pointer`: behaviour output → `ValueStore::set(…, gesture)` and touched flags → one `OutgoingMidi` per binding, skipped when the quantised value equals `lastRaw`. Message rules of MIDI_SPEC.md §6.1: note bindings send note on with `noteVelocity` when the source leaves 0 and note off when it returns to 0, whatever the range; event messages are sent once on press (0 → above 0), never on release.
**Tests first:** with a scripted behaviour and `RecordingMidiEventSink`: `one change sends one message per binding`, `an equal quantised value is not sent again`, `down sets and up clears the touched flag`, `messages of one change keep binding order`, `a note binding with range 20–100 sends note off at 0`; VAL-12, VAL-23 and VAL-24 (`MVP`), each id in a test name.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-072 — Frame pull, snapshots and scheduled values
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-071
**Requirements:** REQ-ARCH-013, REQ-PERF-004, REQ-CFG-021
**Spec:** ARCHITECTURE.md §8 (b) step 5, §10; MIDI_SPEC.md §8.2 (trigger timing), §15.3 (`kTriggerPulse`, `kUiEventQueueCapacity`); TESTING.md §8.9
**Scope:** `Engine::pullFrame` → `FrameChanges` (each changed channel once), `Engine::publish` of `EngineSnapshot` through `SnapshotSlot`, UI-event queue draining, drop and error counters, automatic values applied at the first `pullFrame` at or after their due time (used by the trigger behaviour).
**Tests first:** `a channel changed 50 times between frames is reported once`, `a scheduled value is applied at the first pullFrame at or after its time` (`ManualClock`), `queue overflow increments the drop counter`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-073 — Inbound values, touch priority and the touch-race repair
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-072
**Requirements:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004, REQ-ARCH-012, REQ-QUAL-010
**Spec:** MIDI_SPEC.md §6.2, §6.3 (VAL-20, VAL-21), §9.1–§9.4; ARCHITECTURE.md §8 (b), §9.3 (named race); TESTING.md §8.9, §9
**Scope:** `InboundEvent`, `Engine::applyIncoming` (input thread, allocation-free): match, `RangeMapping::toNormalised` and the inverse `TransformChain`, the channel-kind stage of MIDI_SPEC.md §6.2 (binary channels: v > 0 → 1; `steps` is V1), skip touched channels, set with origin inbound, update `lastRaw`, never send. The engine keeps the last gesture value of every touched channel on the main thread; at the start of `Engine::pullFrame`, before dirty values are collected, every touched channel whose stored value differs from its gesture value is rewritten with that value (origin gesture, nothing sent). `kReleaseHold` is not implemented (G7 fallback only).
**Tests first:** FB-01 to FB-03 and FB-05 to FB-11 (the `MVP` rows of §9.4; FB-04 and FB-12 are `V1`, E-32 and E-34), each id in a test name; VAL-20 and VAL-21 (binary channel kind); the deterministic race test of TESTING.md (touch at g, write an inbound value straight into the `ValueStore`, call `pullFrame`: stored value is g, nothing sent, the frame reports g); the TSan stress test of TESTING.md (main role applies gestures and calls `pullFrame`, two input threads apply inbound events to the same channels; after every `pullFrame` each touched channel equals its last gesture value and the correction sends nothing); `the MVP has no release hold-off`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass with every listed vector and the deterministic race test.
- AC2 Stress under TSan of `control_engine` passes with no report and no failed assertion.
- AC3 `applyIncoming` makes zero allocations (counting allocator).
**Verified by:** agent — AC1 to AC3.

### T-074 — Note state, pointer cancel, wheel and double tap
**Stage:** 1
**Epic:** E-12
**Module:** `ms_control_engine`
**Depends on:** T-073
**Requirements:** REQ-CTRL-008, REQ-PERF-003, REQ-LAYOUT-008, REQ-MIDI-004
**Spec:** MIDI_SPEC.md §6.1 (`note`), §8.4, §13; ARCHITECTURE.md §5.9, §8 (a) (wheel, double tap), §8 (f); UI_UX_SPEC.md §1.1 (`kDoubleTap`, `kWheelStep`), §7.1 (UX-CTL-07, UX-CTL-08, UX-CTL-11), §8; TESTING.md §8.9
**Scope:** Note bookkeeping so every note on gets its note off; `Engine::cancelAllPointers` (behaviours emit their cancel output); `WheelEvent` and `Engine::wheel` (no touched flag); `lastRaw` reset when a port connects; double tap: the engine keeps the last tap (time and position) per control and sets `BehaviorContext::doubleTap` on the second `down` within `kDoubleTap` (UI_UX_SPEC.md §1.1), so behaviours stay stateless across gestures.
**Tests first:** `cancelAllPointers releases every held note`, `cancel sends the off value of a held momentary button`, `wheel changes the value without touching`, `lastRaw reset makes the next value send`, `two taps within the section 1.1 limits are a double tap`, `taps on two controls are not a double tap`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-075 — Definitions of knob, fader and button
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-066, T-071
**Requirements:** REQ-CTRL-001, REQ-CTRL-003, REQ-CTRL-004, REQ-CTRL-005, REQ-CTRL-006, REQ-CTRL-017, REQ-CFG-001, REQ-CFG-009, REQ-CFG-010, REQ-CFG-011, REQ-CFG-012, REQ-CFG-017, REQ-CFG-018, REQ-CFG-019, REQ-CFG-020, REQ-CFG-021
**Spec:** DATA_MODEL.md §4.0, §4.1, §4.2, §4.4, §4.5; ARCHITECTURE.md §5.10, §14.1; TESTING.md §8.10
**Scope:** Creates `modules/controls`. `KnobDefinition()`, `FaderDefinition()`, `ButtonDefinition()` with channels, descriptors, constraints, default and minimum sizes and capabilities exactly as DATA_MODEL.md states; `registerBuiltinControls` registers them.
**Tests first:** table-driven test per type comparing every descriptor (key, type, default, constraint) with DATA_MODEL.md; `the applicability row matches §4.1`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass.
**Verified by:** agent — module tests of `controls`.

### T-076 — Definitions of XY pad, drum pad, label and group
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-075
**Requirements:** REQ-CTRL-007, REQ-CTRL-008, REQ-CTRL-013, REQ-CTRL-015, REQ-CTRL-017, REQ-CFG-025
**Spec:** DATA_MODEL.md §4.1, §4.6, §4.7, §4.12, §4.14, §7.2; TESTING.md §8.10
**Scope:** `XyPadDefinition()`, `DrumPadDefinition()`, `LabelDefinition()` (text size, weight and alignment through `style.font` and `style.align`), `GroupDefinition()` (container); added to `registerBuiltinControls`.
**Tests first:** table-driven descriptor tests per type; `label accepts font size, weight and align`, `label has no value channel and rejects bindings`, `only group accepts children`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass.
**Verified by:** agent — module tests of `controls`.

### T-077 — Knob and fader behaviours
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-074, T-076
**Requirements:** REQ-CTRL-001, REQ-CTRL-003, REQ-CTRL-004, REQ-CFG-012, REQ-CFG-013, REQ-CFG-017, REQ-CFG-018
**Spec:** UI_UX_SPEC.md §1.1 (`kFineHold`, `kFineFactor`, `kWheelStep`, `kDoubleTap`), §7.1 (UX-CTL-01 to UX-CTL-04, UX-CTL-06 to UX-CTL-08, UX-CTL-11), §7.2, §7.4; MIDI_SPEC.md §8.1; DATA_MODEL.md §4.2, §4.4; ARCHITECTURE.md §7.4 (`ControlBehavior`); TESTING.md §8.10
**Scope:** `KnobBehavior`, `FaderBehavior` (absolute and relative touch modes, sensitivity, orientation, fine adjustment, wheel, reset to default on double tap, cancel), registered in the `BehaviorRegistry` by `registerBuiltinControls`. MIDI_SPEC.md §8.5 has no knob or fader vector; the UX-CTL rules are the specification.
**Tests first:** one test per listed UX-CTL rule for each type; `a relative drag of the sensitivity distance covers the full range`, `absolute touch jumps to the touched position`, `double tap resets to defaultValue`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass; every listed UX-CTL rule has a test per type.
**Verified by:** agent — module tests of `controls`.

### T-078 — Button and drum pad behaviours
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-072, T-077
**Requirements:** REQ-CTRL-005, REQ-CTRL-006, REQ-CTRL-008, REQ-CFG-019, REQ-CFG-020, REQ-CFG-021, REQ-MIDI-004
**Spec:** MIDI_SPEC.md §6.1 (`note`), §8.2, §8.4, §8.5; UI_UX_SPEC.md §7.1 (UX-CTL-11), §7.5, §7.7; DATA_MODEL.md §4.5, §4.7; TESTING.md §8.10
**Scope:** `ButtonBehavior` (momentary, toggle, trigger with `kTriggerPulse`), `DrumPadBehavior` (value on touch, 0 on lift or cancel, so its note bindings send note on and note off).
**Tests first:** CTL-01 to CTL-06, CTL-10 and CTL-11 (`MVP`), each id in a test name; `a trigger press during an active pulse sends off then on`, `drum pad cancel sends note off`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass with the listed vectors.
**Verified by:** agent — module tests of `controls`.

### T-079 — XY pad behaviour
**Stage:** 1
**Epic:** E-12
**Module:** `ms_controls`
**Depends on:** T-077
**Requirements:** REQ-CTRL-007, REQ-PERF-003, REQ-MAP-004
**Spec:** UI_UX_SPEC.md §7.1 (UX-CTL-01 to UX-CTL-04, UX-CTL-06, UX-CTL-11), §7.6; MIDI_SPEC.md §8.1, §9.1 (multi-channel touch priority, FB-07 is tested in T-073); DATA_MODEL.md §4.6; TESTING.md §8.10
**Scope:** `XyPadBehavior`: channels `x` and `y`, absolute and relative modes, per-axis invert, both channels touched while held.
**Tests first:** one test per listed UX-CTL rule; `both axes are touched while held`, `invertY inverts only y`.
**Acceptance criteria:**
- AC1 Module tests of `controls` pass.
**Verified by:** agent — module tests of `controls`.

## E-13 — Layout engine

**Goal:** a page resolves to rectangles in any area in contain and stretch modes, with hit testing and grid snapping. **Exit condition:** T-081 is `done`.

### T-080 — Fit, resolve and hit test
**Stage:** 1
**Epic:** E-13
**Module:** `ms_layout`
**Depends on:** T-061
**Requirements:** REQ-LAYOUT-004, REQ-LAYOUT-005, REQ-LAYOUT-006, REQ-LAYOUT-013
**Spec:** DATA_MODEL.md §6; ARCHITECTURE.md §5.6, §7.4 (`FitStrategy`); TESTING.md §8.6
**Scope:** Creates `modules/layout`. `FitStrategy`, `ContainFit`, `StretchFit`, `resolvePage` → `ResolvedLayout` (children placed relative to their group), `hitTest` (topmost control, children before their group).
**Tests first:** `contain keeps proportions and centres`, `stretch scales axes independently`, `children follow their group`, `hitTest returns the topmost`, `an area of zero size resolves to nothing`.
**Acceptance criteria:**
- AC1 Module tests of `layout` pass.
**Verified by:** agent — module tests of `layout`.

### T-081 — Grid snapping and variant selection
**Stage:** 1
**Epic:** E-13
**Module:** `ms_layout`
**Depends on:** T-080
**Requirements:** REQ-EDIT-005, REQ-EDIT-006, REQ-LAYOUT-012
**Spec:** DATA_MODEL.md §6.1; UI_UX_SPEC.md §5.6 (UX-SNAP-01 to UX-SNAP-06); DESIGN_SYSTEM.md §7.4, §7.5; TESTING.md §8.6
**Scope:** `snapToGrid` for positions and sizes, `DeviceClass`, `selectVariant` (MVP: the first variant; matching by device class is V1, E-35).
**Tests first:** the UX-SNAP rules as tests; `snapping never shrinks below the minimum size`.
**Acceptance criteria:**
- AC1 Module tests of `layout` pass.
**Verified by:** agent — module tests of `layout`.

## E-22 — Application state machine, lifecycle and settings

**Goal:** one facade drives modes, project session, MIDI wiring, notices and the lifecycle, so that presentation models never touch lower modules directly. **Exit condition:** T-087 is `done` (the M1 part); later application tasks sit in the epics of their milestone.

### T-082 — Keep-awake port
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-055, T-041
**Requirements:** REQ-PERF-008, REQ-QUAL-005
**Spec:** ARCHITECTURE.md §7.2, §7.3 (KeepAwake); TESTING.md §8.14
**Scope:** Port `KeepAwake`, double `FakeKeepAwake`, contract suite, line in `ports.txt`.
**Tests first:** `contract.KeepAwake` (idempotent on and off, last call wins).
**Acceptance criteria:**
- AC1 The contract suite passes against the double; the architecture test passes.
**Verified by:** agent — label runs `contract` and `architecture`.

### T-083 — Facade, modes and project session
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-074, T-078, T-079, T-081, T-082
**Requirements:** REQ-EDIT-020, REQ-PERF-002, REQ-PERF-008, REQ-ARCH-016, REQ-ARCH-014
**Spec:** ARCHITECTURE.md §5.14, §8 (a), (b) step 5, (f), §10; TESTING.md §8.14
**Scope:** `AppFacade`, `AppMode` (`LibraryMode`, `EditMode`, `PerformanceMode`), `ProjectSession` (project, `CompiledSurface`, `Engine`), `AppFacade::pointer`, `wheel`, `pullFrame`, `enterPerformance`, `enterEdit` as flow (f) describes, and `AppFacade::openProjectFromMemory(model::Project)`, which opens a project held in memory (used by M1 and tests). Every behaviour arrives through constructor injection.
**Tests first:** `Performance Mode offers no editing operation`, `enterPerformance sets keep-awake on and enterEdit sets it off`, `enterEdit cancels active pointers`, `pointer in Performance Mode reaches the engine`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-084 — Device settings values
**Stage:** 1
**Epic:** E-22
**Module:** `ms_storage`
**Depends on:** T-059
**Requirements:** REQ-CONN-012, REQ-DATA-019
**Spec:** DATA_MODEL.md §9.2, §12.3 (settings value types); ARCHITECTURE.md §5.12; TESTING.md §8.12
**Scope:** Creates `modules/storage`. `DeviceSettings` and its parts (`StoredEndpointRef` and the value types of DATA_MODEL.md §12.3) as plain data with equality. Out of scope: files (T-112).
**Tests first:** `settings compare by value`, `a project port map is keyed by project and logical port`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-085 — MIDI wiring: router sink and inbound dispatcher
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-045, T-083, T-084
**Requirements:** REQ-MAP-002, REQ-CONN-011, REQ-CONN-012, REQ-ARCH-012, REQ-NFR-002
**Spec:** ARCHITECTURE.md §5.14, §8 (a), (b); MIDI_SPEC.md §12.1, §15.1; DATA_MODEL.md §10.4 (MVP build and logical ports); TESTING.md §8.14
**Scope:** `RouterSink` (`MidiEventSink` → encoder → `Router::send`; monitor recording comes in E-21), `InboundDispatcher` (`RoutedMidiHandler` → `Engine::applyIncoming`), the `PortMap` built from `DeviceSettings`. An MVP build maps only the project's default logical port (`defaults.port`); other declared ports are kept in the project and not mapped.
**Tests first:** with routing fakes: `a gesture reaches the fake sender as bytes`, `inbound bytes change the value store`, `an MVP build maps only the default port`, `changing the endpoint of the default port re-applies the port map`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
- AC2 An integration test (`tests_integration`, label `integration`) plays a gesture to a `RecordingMidiSender` and an inbound message back to the screen values.
**Verified by:** agent — module tests of `application`; `ctest --preset macos-debug -L integration -LE adapter`.

### T-086 — Virtual ports at start-up, port status and notices
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-085
**Requirements:** REQ-CONN-006, REQ-CONN-015, REQ-CONN-017, REQ-UX-002
**Spec:** ARCHITECTURE.md §8 (e); MIDI_SPEC.md §12.3, §12.4; UI_UX_SPEC.md §11 (UX-NOTE rules), §11.6 (notice codes); TESTING.md §8.14
**Scope:** The app's virtual source and destination created at start-up; `Router::statusChanged` → `UserNotice` values with the codes of §11.6 for missing and unmapped ports; status queries for the connections screen.
**Tests first:** `virtual endpoints exist after start-up`, `unplugging the mapped endpoint raises the §11.6 notice`, `reconnect clears it`, `an unmapped default port raises its notice`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-087 — Suspend and resume
**Stage:** 1
**Epic:** E-22
**Module:** `ms_application`
**Depends on:** T-086, T-042
**Requirements:** REQ-NFR-004, REQ-PERF-008
**Spec:** ARCHITECTURE.md §8 (g); MIDI_SPEC.md §13; TESTING.md §8.14
**Scope:** `AppFacade::suspend` and `resume` without storage (saving is added in T-126): keep-awake off and restored, network session re-asserted, `Router::refresh`, status emitted. MIDI handles stay open across suspend.
**Tests first:** with fakes: `resume reopens a handle that reports gone`, `resume in Performance Mode restores keep-awake`, `resume re-enables the network session`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

## E-16 — Presentation: display lists and surface models

**Goal:** every MVP control type paints through its painter, and the Performance surface, notices and the minimal connections screen exist as GUI-free models. **Exit condition:** T-095 is `done`.

### T-088 — Value text
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-027
**Requirements:** REQ-CFG-009, REQ-CFG-010, REQ-UX-007
**Spec:** ARCHITECTURE.md §5.15, §7.4 (`DynamicPaintInput::valueText`); DATA_MODEL.md §4.0 (`displayMin`, `displayMax`, `decimals`, `unit`); UI_UX_SPEC.md §5.9 (UX-INSP-03), §7.1 (UX-CTL-01, UX-CTL-04), §7.6; DESIGN_SYSTEM.md §6.4 (number format, fit rule), §11.5 (readout format), §11.6 (velocity text); TESTING.md §8.15
**Scope:** The one function in `presentation` that turns a channel value into the displayed text: `displayMin + v × (displayMax − displayMin)` with `decimals` and `unit`, the fit rule of DESIGN_SYSTEM.md §6.4 (at most 12 glyphs, unit dropped first); the XY pad readout in the §11.5 format; the drum pad velocity text of §11.6 (0–127). `mapping` computes no displayed values. Rounding and number format follow DESIGN_SYSTEM.md §6.4.
**Tests first:** `0.5 of 0..100 with 0 decimals is "50"`, `0.125 of 0..1 with 2 decimals is "0.13"`, `a value that rounds to zero has no sign`, `decimals 2 and unit "dB"`, `negative display range`, `displayMin greater than displayMax`, `a 13-glyph value drops its unit`, `XY readout matches the §11.5 example`, `drum pad velocity 1.0 is "127"`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-089 — Surface animator
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-027, T-072
**Requirements:** REQ-UX-006, REQ-PERF-004, REQ-ARCH-013
**Spec:** ARCHITECTURE.md §5.15, §7.4 (paint inputs, animation paragraph); DESIGN_SYSTEM.md §2 (R11), §9.1, §9.3, §9.5, §11.4, §11.6; TESTING.md §8.15, §10.1 (animation points)
**Scope:** `SurfaceAnimator`: receives press, release, hit and inbound events from `FrameChanges`, computes `pressHighlight`, `padLevel` and the feedback-tick visibility once per frame from `foundation::Clock` and the `motion.*` tokens exactly as §9.5 states, holds an entry only while an animation runs (`isRunning()` false when idle).
**Tests first:** with `ManualClock`: `momentary release fades 1 → 0 over motion.duration.release`, `trigger holds 1 for triggerMin then fades`, `toggle has no fade`, `padLevel decays over padDecay`, `feedback tick shows while values arrive and for feedbackHold after`, `no tick while touched`, `isRunning is false when idle`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-090 — Fader and button painters
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-028
**Requirements:** REQ-CTRL-003, REQ-CTRL-004, REQ-CTRL-005, REQ-CTRL-006, REQ-UX-007, REQ-QUAL-007
**Spec:** DESIGN_SYSTEM.md §2 (R4 including the event-driven class), §3.5 (`component.control.*`, `component.fader.*`, `component.button.*`), §5.1, §5.2, §6.4, §7.2, §7.3, §7.5, §9.1, §9.3, §9.5, §11.0, §11.3, §11.4; ARCHITECTURE.md §7.4 (paint inputs, `anatomyProperty`); UI_UX_SPEC.md §7.1, §7.4, §7.5; DATA_MODEL.md §4.4, §4.5; TESTING.md §8.15, §10.1
**Scope:** Fader painter (anatomy `vertical` and `horizontal` through `anatomyProperty` "orientation"; fill from the minimum end; a fader has no fill origin) and button painter (anatomy `momentary`, `toggle`, `trigger` through "behavior"; body fill, border and label driven by `pressHighlight` as §11.4 states; the event-driven allowance of R4). Every dimension from component tokens.
**Tests first:** snapshots named per TESTING.md §10.1: fader {`vertical`, `horizontal`} × {`idle`, `touched`, `feedback`} × v {0, 0.5, 1} × sizes minimum and default of §7.5; button {`momentary`, `toggle`, `trigger`} × the three states × v {0, 1}, plus the animation points `press1`, `press0.5`, `press0`; the R4/R5 checker of T-027 on every dynamic list.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed under the §10.1 names.
- AC2 The R4/R5 checker passes on every fader and button dynamic list.
**Verified by:** agent — module tests of `presentation`.

### T-091 — Drum pad, label and group painters and painter registration
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-090, T-029
**Requirements:** REQ-CTRL-008, REQ-CTRL-013, REQ-CTRL-015, REQ-CFG-025, REQ-UX-007, REQ-ARCH-006
**Spec:** DESIGN_SYSTEM.md §2 (R4 event-driven class, R9), §3.5 (`component.drumPad.*`, `component.group.*`), §5.1, §5.2, §6.4, §7.2, §9.5, §11.0, §11.6, §11.11, §11.13; ARCHITECTURE.md §7.4, §14.1; DATA_MODEL.md §4.7, §4.12, §4.14, §7.2; TESTING.md §8.15, §10.1
**Scope:** Drum pad painter (body driven by `padLevel` and the last velocity in `position[0]`), label painter (text from `label`, `labelFont`, `align`, `textColour`; no component tokens), group painter (fill, outline, title row); `registerBuiltinPainters` registering the seven MVP painters (knob, fader, button, XY pad, drum pad, label, group).
**Tests first:** snapshots per TESTING.md §10.1: drum pad in the three states with animation points `pad1`, `pad0.5`, `pad0`; label for each `TextAlign` and two weights; group with and without title; `registerBuiltinPainters registers exactly the seven MVP types`; the R4/R5 checker on every dynamic list.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass, snapshots committed.
**Verified by:** agent — module tests of `presentation`.

### T-092 — Performance surface model: layout and visuals
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-083, T-091, T-088, T-089
**Requirements:** REQ-PERF-001, REQ-PERF-004, REQ-ARCH-013, REQ-ARCH-014, REQ-ARCH-015, REQ-UX-007
**Spec:** UI_UX_SPEC.md §6.1, §6.2 (UX-PERF rules), §7.1 (UX-CTL-09, UX-CTL-10); ARCHITECTURE.md §7.4 (paint inputs), §8 (b) step 5; DESIGN_SYSTEM.md §2 (R3, R7, R8), §6.4 (size class); TESTING.md §8.15
**Scope:** `PerformanceSurfaceModel`: resolved layout for the viewport, `StaticPaintInput` and `DynamicPaintInput` per control filled from the control, its type definition, the resolved theme, the frame values, the value text (T-088) and `SurfaceAnimator` (T-089) as ARCHITECTURE.md §7.4 states, static and dynamic `DrawList`s with static-cache keys (R3), `onFrame` → `AppFacade::pullFrame` → regenerate dynamic lists of changed controls only, visual states (touched, feedback).
**Tests first:** `a value change regenerates only that control's dynamic list`, `viewport change re-resolves the layout`, `touched state appears in the next frame`, UX-PERF layout rules as tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-093 — Performance surface model: multitouch routing
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-092
**Requirements:** REQ-PERF-003, REQ-LAYOUT-007
**Spec:** UI_UX_SPEC.md §8 (UX-TOUCH-01 to UX-TOUCH-10); TESTING.md §8.15
**Scope:** Pointer capture per pointer id, routing to the captured control, cancel handling, the UX-TOUCH rules.
**Tests first:** one test per UX-TOUCH rule; `five simultaneous pointers drive five controls independently`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-094 — Performance strip, page tabs and exit hold
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-093
**Requirements:** REQ-PERF-005, REQ-PERF-007, REQ-EDIT-019, REQ-LAYOUT-012
**Spec:** UI_UX_SPEC.md §6 (strip, page tabs, exit gesture), §1.1; DESIGN_SYSTEM.md §7.5, §12; TESTING.md §8.15
**Scope:** The Performance strip and page tabs (44 pt high), one-tap page switch, the exit hold gesture with its progress state.
**Tests first:** the UX-PERF rules for strip, tabs and exit; `tabs are 44 pt high`, `exit requires the full hold`, `a released hold does not exit`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-095 — Notice model and minimal connections model
**Stage:** 1
**Epic:** E-16
**Module:** `ms_presentation`
**Depends on:** T-086, T-092
**Requirements:** REQ-CONN-001, REQ-CONN-011, REQ-CONN-017, REQ-UX-002
**Spec:** UI_UX_SPEC.md §9.1 (UX-CONN-01 to UX-CONN-03), §11 (UX-NOTE rules), §11.6; TESTING.md §8.15
**Scope:** `NoticeModel` (queue, priority, dismissal per UX-NOTE) and a first `ConnectionsModel`: endpoint lists and input and output selection for the default logical port.
**Tests first:** UX-NOTE rules as tests; UX-CONN-01 to UX-CONN-03 as tests; `selecting an endpoint maps the default port`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

## E-17 — UI adapter: shell and Performance Mode

**Goal:** the app plays a surface on iPad and Mac in both directions (milestone M1). **Exit condition:** T-101 is `done`.

### T-096 — Look and feel and application chrome
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-030, T-063
**Requirements:** REQ-UX-001, REQ-UX-003, REQ-UX-005, REQ-ARCH-020
**Spec:** DESIGN_SYSTEM.md §12, §15.3; ARCHITECTURE.md §5.18; TESTING.md §8.18
**Scope:** `MsLookAndFeel` built from resolved tokens, `AppChrome` (bars and buttons of §12).
**Tests first:** adapter tests: `every look-and-feel colour comes from a token`; golden of the chrome bar.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass; `colour_literal_check` passes.
**Verified by:** agent — AC1.

### T-097 — Main window, keep-awake and scheduler
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-096, T-082
**Requirements:** REQ-PERF-008, REQ-LAYOUT-006, REQ-LAYOUT-011
**Spec:** ARCHITECTURE.md §5.18, §7.3 (KeepAwake); PLATFORM_SUPPORT.md (keep-awake); TESTING.md §8.18
**Scope:** `MainWindow` (resizable on macOS with live re-fit, full screen on iPadOS), `JuceKeepAwake`.
**Tests first:** adapter test: `contract.KeepAwake` against `JuceKeepAwake`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
**Verified by:** agent — AC1.

### T-098 — Performance view and window chrome
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-097, T-094
**Requirements:** REQ-PERF-001, REQ-PERF-003, REQ-PERF-007, REQ-LAYOUT-003, REQ-LAYOUT-006, REQ-ARCH-015
**Spec:** ARCHITECTURE.md §5.18, §8 (a), (b) step 5; UI_UX_SPEC.md §6; TESTING.md §8.18
**Scope:** `PerformanceView`: one `ControlView` per control from `PerformanceSurfaceModel`, frame tick to `onFrame`, strip and tabs; on iPadOS the window chrome through JUCE's kiosk mode only (no Objective-C++ in `ui_juce`); gaps follow the ADR decided in T-053.
**Tests first:** adapter tests: `view creates one ControlView per control`, `rotation re-resolves the layout`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
- AC2 No `.mm` file exists under `adapters/ui_juce`.
**Verified by:** agent — AC1, AC2.

### T-099 — Minimal connections view and notice banner
**Stage:** 1
**Epic:** E-17
**Module:** `ms_ui_juce`
**Depends on:** T-095, T-098
**Requirements:** REQ-CONN-001, REQ-CONN-011, REQ-CONN-017
**Spec:** UI_UX_SPEC.md §9.1, §11; TESTING.md §8.18
**Scope:** `ConnectionsView` over the minimal `ConnectionsModel`; notice banner over `NoticeModel` in `AppChrome`.
**Tests first:** adapter test: `selecting an endpoint in the view calls the model`; goldens of the connections screen and a notice.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-100 — Composition root with a demonstration surface
**Stage:** 1
**Epic:** E-17
**Module:** `app`
**Depends on:** T-087, T-099, T-021, T-043, T-046
**Requirements:** REQ-ARCH-016, REQ-ARCH-004, REQ-PLAT-001, REQ-PLAT-002, REQ-PLAT-007, REQ-PLAT-008
**Spec:** ARCHITECTURE.md §5.19, §8; TESTING.md §8.19
**Scope:** `CompositionRoot` constructs every real implementation and injects it; a temporary in-code demonstration project (one page with every MVP control type) opened with `AppFacade::openProjectFromMemory` straight into Performance Mode, with Edit Mode unavailable; removed in T-118.
**Tests first:** integration test: `composition root starts, plays one gesture to a virtual destination and shuts down`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
- [iOS] AC2 The `ios-device` build installs and launches from the command line (needs full Xcode and `MS_DEVELOPMENT_TEAM`; otherwise the owner does it in T-101).
**Verified by:** agent — AC1; AC2 as stated.

### T-101 — Milestone M1 device check
**Stage:** 1
**Epic:** E-17
**Module:** docs
**Depends on:** T-100
**Requirements:** REQ-PERF-001, REQ-PERF-003, REQ-PERF-004, REQ-PERF-005, REQ-PERF-007, REQ-PERF-008, REQ-LAYOUT-003, REQ-LAYOUT-007, REQ-LAYOUT-008, REQ-LAYOUT-011, REQ-MIDI-014
**Spec:** TESTING.md §14 (DT-02, DT-03, DT-12, DT-19; device-test template)
**Scope:** The owner plays the demonstration surface on the iPad and the Mac with a USB MIDI device and a DAW. Results in `docs/device-tests/`.
**Tests first:** — (check: one verdict per scenario).
**Acceptance criteria:**
- AC1 DT-02 and DT-03 PASS with the app instead of `gate_bench`.
- AC2 DT-12 PASS (five or more controls at once).
- AC3 DT-19 PASS (exit hold, display stays awake, orientation change, window chrome).
**Verified by:** human on device — DT-02, DT-03, DT-12, DT-19.

## E-14 — Storage

**Goal:** projects, runtime state and settings are read, validated, migrated and written atomically, and the app opens surfaces from project files (milestone M2). **Exit condition:** T-119 is `done`.

### T-102 — Project codec: read stage
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-084, T-066
**Requirements:** REQ-DATA-020, REQ-DATA-021, REQ-DATA-026, REQ-ARCH-023
**Spec:** DATA_MODEL.md §1, §10.1, §11.1 (stage 0), §11.2; ARCHITECTURE.md §5.12, §11; TESTING.md §8.12
**Scope:** The root adds `external/nlohmann_json` in its third-party block, before `modules/` (the helper refuses a matrix library whose target does not exist, ARCHITECTURE.md §6.3). `ProjectCodec` skeleton with nlohmann/json linked privately: size limit, UTF-8, JSON syntax, duplicate keys, `format`, `schemaVersion`. Every refusal is an `Error` of category validation carrying `E_*` issues.
**Tests first:** one fixture per stage-0 code (`E_FILE_TOO_LARGE`, `E_ENCODING`, `E_JSON_SYNTAX`, `E_DUPLICATE_KEY`, `E_NOT_A_PROJECT`, `E_VERSION_INVALID`); `no nlohmann header is visible in public headers` (architecture test).
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-103 — Migration framework
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-102
**Requirements:** REQ-DATA-021, REQ-DATA-022, REQ-DATA-023
**Spec:** DATA_MODEL.md §10.1, §10.2, §10.5; ARCHITECTURE.md §14.5; TESTING.md §8.12
**Scope:** `Migrator` with an ordered list of `Migration`s over JSON (empty for version 1), `kCurrentSchemaVersion`; a newer file is refused with the single issue `E_VERSION_NEWER`; `E_MIGRATION_FAILED`; `W_MIGRATION_LOSSY`.
**Tests first:** with a test-only migration from version 0: `an older file migrates`, `a failing step gives E_MIGRATION_FAILED`, `a newer file gives exactly one issue E_VERSION_NEWER`, `lossy migration warns`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-104 — Structural validation: document level
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-103
**Requirements:** REQ-DATA-002, REQ-DATA-003, REQ-DATA-011, REQ-DATA-020, REQ-DATA-026
**Spec:** DATA_MODEL.md §3.1–§3.5, §6.1, §7.1, §11.1 (stage 1), §11.2; TESTING.md §8.12
**Scope:** Hand-written stage-1 checks for top level, `meta`, `ports`, `defaults`, `theme`, `layoutVariants` and `presets`, collecting up to 100 issues with JSON Pointer paths.
**Tests first:** fixtures for `E_TYPE`, `E_REQUIRED`, `E_UNKNOWN_KEY`, `E_ENUM`, `E_RANGE`, `E_PATTERN`, `E_LENGTH`, `E_UNIQUE` at document level, each with its path.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-105 — Structural validation: pages, controls and placements
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-104
**Requirements:** REQ-DATA-004, REQ-DATA-005, REQ-DATA-006, REQ-DATA-026
**Spec:** DATA_MODEL.md §3.5, §3.6, §6.2, §11.1 (stage 1); ARCHITECTURE.md §5.12; TESTING.md §8.12
**Scope:** Stage-1 checks of pages, page layouts and placements, and of the type-independent structure of a control: `id`, `type` (a string; whether it is registered is a registry rule), `name`, `props` object, `style` object, `bindings` array, `children` array. `storage` has no table of control types and never inspects the content of `props` or `style`.
**Tests first:** fixtures for the stage-1 codes at page, placement and control level, each with its path; `unknown props keys pass stage 1`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
- AC2 No control type name appears in `modules/storage/src` (grep in the test).
**Verified by:** agent — module tests of `storage`.

### T-106 — Structural validation: bindings and build support
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-105
**Requirements:** REQ-DATA-007, REQ-DATA-025, REQ-DATA-026
**Spec:** DATA_MODEL.md §5.1, §5.3, §10.4, §11.1 (stage 1), §11.2; TESTING.md §8.12
**Scope:** Every binding checked in full (fields, per-message fields, conditional rules, `E_NOT_ALLOWED`, `E_UNKNOWN_MESSAGE_TYPE`); `E_MESSAGE_NOT_SUPPORTED` for message types without an alternative in this build; `E_FEATURE_NOT_SUPPORTED` for the binding fields the MVP model has no member for (`outputPort`, `inputPort`, `relative`, `maxRate`).
**Tests first:** one fixture per listed code with its path; `an MVP build rejects each of the four binding fields`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
**Verified by:** agent — module tests of `storage`.

### T-107 — Decode pipeline
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-106
**Requirements:** REQ-DATA-025, REQ-DATA-026, REQ-DATA-027
**Spec:** DATA_MODEL.md §10.1, §11.1, §11.2, §12.3; ARCHITECTURE.md §8 (d), §11; TESTING.md §8.12, §10.1
**Scope:** `ProjectCodec::decode`: stages 0 and 1, then the `model` factories (descriptor-guided choice of the `PropertyValue` alternative), then `registry::validate`; `LoadedProject` with warnings; a file is accepted only without errors.
**Tests first:** with `fixtureControlTypeRegistry()` and fixture files under `modules/storage/tests/fixtures/` that use only its types: `a valid fixture decodes`, `a stage-2a fault is reported with the JSON path`, `warnings do not block loading`, `any error loads nothing`; one validation fixture per §11.2 code an MVP build can raise (`fixtures/validation/<CODE>.json` with `<CODE>.expected.txt`, TESTING.md §10.1).
**Acceptance criteria:**
- AC1 Module tests of `storage` pass.
- AC2 Every §11.2 code an MVP build can raise has a validation fixture.
**Verified by:** agent — module tests of `storage`.

### T-108 — Canonical encoding
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-107
**Requirements:** REQ-DATA-001, REQ-DATA-019, REQ-DATA-020, REQ-DATA-021
**Spec:** DATA_MODEL.md §3.8 (content, order, layout, number format, reference and writer), §7.1, §7.2, §8, §12.2, §12.3; TESTING.md §8.12, §10.1 (codec goldens)
**Scope:** `ProjectCodec::encode` producing the canonical form of §3.8 with the writer §3.8 names: key order, `style` keys in the row order of §7.2 and `font` keys as `size`, `weight`, `family`, the `theme` rule, integers and doubles (preset values always with a fraction), escaping, empty containers, final newline; `bindings` only for types with value channels and `children` only for containers (asked of the registry); no device-specific data. The byte-identity round trip of `docs/examples/` needs the built-in controls and is in T-109.
**Tests first:** with `fixtureControlTypeRegistry()`: codec goldens in `fixtures/codec/` encode byte for byte (`encode(decode(f)) == f`); `decode(encode(p)) == p` for generated projects; number cases of §3.8 (`0.0`, `1.0`, `0.5`, `1e-05`, `1e+16`, integers); `style keys follow §7.2 order whatever the input order`; `encoded file contains no endpoint data`.
**Acceptance criteria:**
- AC1 Module tests of `storage` pass with byte identity for every codec golden.
- AC2 Each codec golden equals Python's `json.dumps(obj, indent=2, ensure_ascii=False) + "\n"` of itself (a CTest script test).
**Verified by:** agent — AC1, AC2.

### T-109 — Schema agreement and example round trip
**Stage:** 1
**Epic:** E-14
**Module:** build
**Depends on:** T-108, T-076
**Requirements:** REQ-DATA-020, REQ-DATA-025, REQ-DATA-026, REQ-CTRL-017, REQ-CFG-001
**Spec:** DATA_MODEL.md §3.8, §12.4 (`SchemaMatchesRegistry`), §13.2; ARCHITECTURE.md §15.6; TESTING.md §3.3, §8.5, §8.12, §11.3
**Scope:** In `tests/integration/` with the registry of `registerBuiltinControls`: `SchemaMatchesRegistry` (for every registered type the schema defines the same `props` keys, value types, defaults and constraints, `style` keys and binding sources; the schema may define more) and the byte-identity round trip `encode(decode(f)) == f` of `docs/examples/minimal.midisurface` and `docs/examples/mixer.midisurface`.
**Tests first:** both tests, first run with one deliberately wrong descriptor and one altered byte to see them fail.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration -LE adapter` passes, including byte identity for both examples.
**Verified by:** agent — AC1.

### T-110 — Project repository
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-108
**Requirements:** REQ-DATA-001, REQ-DATA-013, REQ-DATA-015, REQ-QUAL-005
**Spec:** ARCHITECTURE.md §7.3 (ProjectRepository), §5.12; DATA_MODEL.md §1, §10.2 (backup of migrated files); TESTING.md §8.12
**Scope:** Port `ProjectRepository` (`list`, `load`, `save`, `remove`), `ProjectSummary`, `InMemoryProjectRepository`, `FileProjectRepository` (temporary file plus rename; migrated files keep a `<projectId>.v<old>.bak` backup). A project is stored as `<projectId>.midisurface`; project ids are compared ignoring ASCII case (DATA_MODEL.md §1, "Project file name"). Line in `ports.txt`.
**Tests first:** `contract.ProjectRepository` against both implementations (`save then load is equal`, `list shows name and modifiedAt`, `remove deletes`, `an interrupted save leaves the old file intact` with a failure-injecting file system hook).
**Acceptance criteria:**
- AC1 The contract suite passes against both implementations.
**Verified by:** agent — label run `contract`.

### T-111 — Runtime state store
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-110
**Requirements:** REQ-DATA-024, REQ-DATA-015, REQ-QUAL-005
**Spec:** DATA_MODEL.md §9.1; ARCHITECTURE.md §7.3 (RuntimeStateStore); TESTING.md §8.12
**Scope:** `RuntimeState`, port `RuntimeStateStore`, `InMemoryRuntimeStateStore`, `FileRuntimeStateStore` (atomic), line in `ports.txt`. An unreadable state file is ignored with a warning.
**Tests first:** `contract.RuntimeStateStore` against both (`round trip`, `missing file gives empty state`, `corrupt file gives empty state and a warning`).
**Acceptance criteria:**
- AC1 The contract suite passes against both implementations.
**Verified by:** agent — label run `contract`.

### T-112 — Settings store
**Stage:** 1
**Epic:** E-14
**Module:** `ms_storage`
**Depends on:** T-111
**Requirements:** REQ-CONN-012, REQ-DATA-015, REQ-QUAL-005
**Spec:** DATA_MODEL.md §9.2; ARCHITECTURE.md §7.3 (SettingsStore); TESTING.md §8.12
**Scope:** Port `SettingsStore`, `InMemorySettingsStore`, `FileSettingsStore` (atomic; an invalid file is renamed aside and defaults are used, as §9.2 states), line in `ports.txt`.
**Tests first:** `contract.SettingsStore` against both (`round trip`, `invalid file is renamed and defaults load`).
**Acceptance criteria:**
- AC1 The contract suite passes against both implementations.
**Verified by:** agent — label run `contract`.

### T-113 — Application paths and scheduler ports
**Stage:** 1
**Epic:** E-14
**Module:** `ms_application`
**Depends on:** T-082
**Requirements:** REQ-QUAL-005, REQ-QUAL-020, REQ-DATA-013
**Spec:** ARCHITECTURE.md §7.2, §7.3 (AppPaths, Scheduler); TESTING.md §8.14
**Scope:** Ports `AppPaths` and `Scheduler`, doubles `TempDirAppPaths` and `ManualScheduler`, contract suites, lines in `ports.txt`.
**Tests first:** `contract.AppPaths` (directories exist and differ), `contract.Scheduler` (posted work runs on main, delayed work after its delay, cancel prevents running, `waitForBackgroundIdle` returns when idle).
**Acceptance criteria:**
- AC1 Both contract suites pass against the doubles.
**Verified by:** agent — label run `contract`.

### T-114 — Open a project from the repository
**Stage:** 1
**Epic:** E-14
**Module:** `ms_application`
**Depends on:** T-087, T-112, T-113
**Requirements:** REQ-DATA-022, REQ-DATA-023, REQ-DATA-024, REQ-DATA-026, REQ-CFG-011
**Spec:** ARCHITECTURE.md §8 (d); DATA_MODEL.md §9.1; UI_UX_SPEC.md §11.6; TESTING.md §8.14
**Scope:** `AppFacade::openProject(id)`: load on the background, compile, restore values from runtime state (control defaults where none), current page, port map from settings; refusals become notices with the §11.6 codes; library state during loading.
**Tests first:** with in-memory stores: `open restores saved values`, `missing state uses defaults`, `a newer file shows the version notice and stays in the library`, `an invalid file shows the first issue path`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-115 — JUCE application paths and scheduler
**Stage:** 1
**Epic:** E-14
**Module:** `ms_ui_juce`
**Depends on:** T-097, T-113
**Requirements:** REQ-DATA-013, REQ-QUAL-006
**Spec:** ARCHITECTURE.md §5.18, §7.3; TESTING.md §8.18
**Scope:** `JuceAppPaths` (application support directories on macOS and iOS) and `JuceScheduler` (message thread and one background worker).
**Tests first:** adapter tests: `contract.AppPaths` and `contract.Scheduler` against the JUCE implementations.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L adapter -R '^ui_juce\.'` passes.
**Verified by:** agent — AC1.

### T-116 — Library model: list and open
**Stage:** 1
**Epic:** E-14
**Module:** `ms_presentation`
**Depends on:** T-095, T-114
**Requirements:** REQ-DATA-012
**Spec:** UI_UX_SPEC.md §3 (UX-LIB rules for listing and opening); TESTING.md §8.15
**Scope:** `LibraryModel` showing the project list (name, modified time, sort order) and opening a project; empty-library state.
**Tests first:** the UX-LIB rules for list, sort, empty state and open as tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-117 — Library view: list and open
**Stage:** 1
**Epic:** E-14
**Module:** `ms_ui_juce`
**Depends on:** T-115, T-116
**Requirements:** REQ-DATA-012, REQ-LAYOUT-007, REQ-LAYOUT-008
**Spec:** UI_UX_SPEC.md §3; DESIGN_SYSTEM.md §12; TESTING.md §8.18
**Scope:** `LibraryView` over the list-and-open part of `LibraryModel`.
**Tests first:** adapter test `tapping a row opens it`; goldens of the empty and filled library.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-118 — Composition root with storage; demonstration surface removed
**Stage:** 1
**Epic:** E-14
**Module:** `app`
**Depends on:** T-117
**Requirements:** REQ-DATA-013, REQ-ARCH-016, REQ-PLAT-008
**Spec:** ARCHITECTURE.md §5.19
**Scope:** `CompositionRoot` constructs the file stores in the directories of `JuceAppPaths` and starts in the library; the demonstration project of T-100 is deleted.
**Tests first:** integration test: `start, open a project file from a temporary directory, play one gesture, quit`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
- AC2 No demonstration project remains in `app/` (grep in the test).
**Verified by:** agent — AC1, AC2.

### T-119 — Milestone M2 device check
**Stage:** 1
**Epic:** E-14
**Module:** docs
**Depends on:** T-118
**Requirements:** REQ-DATA-013, REQ-DATA-025, REQ-DATA-026
**Spec:** TESTING.md §14 (DT-02, DT-03; device-test template)
**Scope:** The owner copies `docs/examples/mixer.midisurface` and one invalid file into the app's projects directory on iPad and Mac, opens both, and plays the mixer with a USB MIDI device.
**Tests first:** — (check: verdicts recorded).
**Acceptance criteria:**
- AC1 DT-02 and DT-03 PASS with the mixer loaded from its file.
- AC2 The invalid file is refused with a notice naming its failing location, without a crash.
**Verified by:** human on device — DT-02, DT-03 (with a project file).

## E-18 — Editing core

**Goal:** every MVP edit is a validated, undoable command, and edits are saved automatically. **Exit condition:** T-126 is `done`.

### T-120 — Edit commands, history and selection
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-081
**Requirements:** REQ-EDIT-014, REQ-EDIT-007
**Spec:** ARCHITECTURE.md §5.11, §7.4 (`EditCommand`), §8 (c), ADR-04; UI_UX_SPEC.md §5.3 (UX-SEL rules); TESTING.md §8.11
**Scope:** Creates `modules/editing`. `EditCommand`, `DocumentHistory` (snapshots, ≥ 100 steps, `CoalesceKey` replaces the top entry, a command with an error issue is refused and history is unchanged), `Selection`.
**Tests first:** `101 commands keep 100 undo steps`, `coalesced commands undo in one step`, `a failing command leaves history unchanged`, `redo is cleared by a new command`, UX-SEL rules that are model rules.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-121 — Add, delete, move and resize commands
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-120
**Requirements:** REQ-EDIT-001, REQ-EDIT-003, REQ-EDIT-004, REQ-EDIT-013, REQ-CTRL-015
**Spec:** ARCHITECTURE.md §5.11; UI_UX_SPEC.md §5.5 (UX-EDIT rules for these operations); DATA_MODEL.md §6.2; TESTING.md §8.11
**Scope:** `AddControlCommand` (type defaults from the registry, new unique id), `DeleteControlsCommand` (a group with its children), `MoveControlsCommand`, `ResizeControlCommand`; each through the model factories and `registry::validate`.
**Tests first:** `add uses the type's default size`, `deleting a group deletes its children`, `moving a group moves its children`, `resizing below the minimum is refused or clamped as UX-EDIT states`.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-122 — Property and binding commands
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-121
**Requirements:** REQ-EDIT-015, REQ-EDIT-016, REQ-EDIT-017, REQ-CFG-002, REQ-CFG-003, REQ-CFG-004, REQ-CFG-005, REQ-CFG-025, REQ-CFG-022
**Spec:** ARCHITECTURE.md §5.11; DATA_MODEL.md §4, §5.1, §7.2; TESTING.md §8.11
**Scope:** `SetPropertyCommand` (name, label, position and size as numbers, props, style including label font and alignment) and `SetBindingCommand` (add, change, remove a binding); multi-selection applies to every selected control that supports the property.
**Tests first:** `setting a property on two controls is one undo step`, `an invalid value is refused with its issue`, `adding a third binding to a channel keeps the others`, `label alignment change round-trips through undo`.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-123 — Page commands
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-121
**Requirements:** REQ-EDIT-018, REQ-EDIT-005
**Spec:** ARCHITECTURE.md §5.11; UI_UX_SPEC.md §5.7 (UX-PAGE rules); TESTING.md §8.11
**Scope:** `AddPageCommand`, `RenamePageCommand`, `MovePageCommand`, `DeletePageCommand` and `SetGridCommand` (the grid of the layout variant), as ARCHITECTURE.md §5.11 lists them.
**Tests first:** `the last page cannot be deleted`, `reorder keeps page ids`, `grid size change is undoable`, UX-PAGE rules that are model rules.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass; §5.11 lists the new command names.
**Verified by:** agent — module tests of `editing`.

### T-124 — Clipboard, paste and duplicate
**Stage:** 1
**Epic:** E-18
**Module:** `ms_editing`
**Depends on:** T-122
**Requirements:** REQ-EDIT-010, REQ-EDIT-011
**Spec:** ARCHITECTURE.md §5.11; UI_UX_SPEC.md §5.5 (copy, paste, duplicate rules); TESTING.md §8.11
**Scope:** `Clipboard` (controls with bindings and children), `PasteControlsCommand` with id remapping onto the same page, another page or another project; duplicate as copy plus paste with the offset of UX-EDIT.
**Tests first:** `paste remaps every id including children and bindings`, `paste into another project keeps bindings`, `duplicate offsets as specified`, `paste outside the canvas is clamped into it`.
**Acceptance criteria:**
- AC1 Module tests of `editing` pass.
**Verified by:** agent — module tests of `editing`.

### T-125 — Editing through the facade
**Stage:** 1
**Epic:** E-18
**Module:** `ms_application`
**Depends on:** T-114, T-123, T-124
**Requirements:** REQ-EDIT-014, REQ-EDIT-020, REQ-PERF-002
**Spec:** ARCHITECTURE.md §8 (c), (f); TESTING.md §8.14
**Scope:** `AppFacade::execute(command, key)`, `undo`, `redo`, entering Edit Mode from the library and from Performance Mode; after each accepted command the surface is recompiled and values of unchanged channels are kept.
**Tests first:** `execute in Performance Mode is refused`, `undo restores the previous document and recompiles`, `values survive a recompile`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-126 — Autosave and state saving
**Stage:** 1
**Epic:** E-18
**Module:** `ms_application`
**Depends on:** T-125
**Requirements:** REQ-DATA-014, REQ-DATA-015, REQ-DATA-024
**Spec:** ARCHITECTURE.md §8 (c), (f), (g); DATA_MODEL.md §9.1; TESTING.md §8.14
**Scope:** `Autosaver`: a save starts no later than 2 s after an edit, coalesces bursts, runs on the background through `Scheduler`; saves immediately on entering Performance Mode and on suspend; runtime state saved on suspend and on project close.
**Tests first:** with `ManualScheduler` and `ManualClock`: `a save starts within 2 s of an edit`, `ten edits in 1 s give one save`, `suspend saves document and state`, `a failed save raises the §11.6 notice and retries`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

## E-19 — Edit Mode user interface

**Goal:** a surface can be built, configured, bound and learned by touch on iPad and by mouse and keyboard on Mac (milestone M3). **Exit condition:** T-140 is `done`.

### T-127 — Editor canvas model: drawing, hit testing and selection
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-092, T-125
**Requirements:** REQ-EDIT-007, REQ-EDIT-020, REQ-ARCH-015
**Spec:** UI_UX_SPEC.md §5.1 (UX-CANVAS rules), §5.2 (UX-HIT rules), §5.3 (UX-SEL rules); TESTING.md §8.15
**Scope:** `EditorCanvasModel`: the same control `DrawList`s as Performance Mode, selection overlay, handles, grid, tap and modifier selection, marquee.
**Tests first:** UX-CANVAS, UX-HIT and UX-SEL rules as tests; `edit and performance draw lists of a control are equal`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-128 — Editor canvas model: move, resize and snapping
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-127
**Requirements:** REQ-EDIT-003, REQ-EDIT-004, REQ-EDIT-006, REQ-LAYOUT-012
**Spec:** UI_UX_SPEC.md §5.4 (UX-GEST rules), §5.5 (UX-EDIT rules for move and resize), §5.6 (UX-SNAP rules); ARCHITECTURE.md §8 (c); TESTING.md §8.15
**Scope:** Gesture state machine (idle, pressing, dragging, resizing, marquee), `MoveControlsCommand` and `ResizeControlCommand` with one `CoalesceKey` per gesture, snapping on and off, minimum size, canvas scroll by wheel.
**Tests first:** UX-GEST and UX-SNAP rules as tests; `one drag is one undo step`, `snap off moves freely`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-129 — Palette and toolbar models
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-128
**Requirements:** REQ-EDIT-001, REQ-EDIT-002, REQ-EDIT-005, REQ-EDIT-014, REQ-UX-002
**Spec:** UI_UX_SPEC.md §4.3, §4.4 (UX-PAL rules), UX-EDIT-01, UX-EDIT-02; TESTING.md §8.15
**Scope:** Palette listing the registered MVP types, add by drag onto the canvas and by tap; toolbar (mode switch, undo, redo, grid and snap, connections, monitor).
**Tests first:** UX-PAL rules and UX-EDIT-01, UX-EDIT-02 as tests; `palette lists exactly the registered types`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-130 — Inspector model
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-128
**Requirements:** REQ-EDIT-015, REQ-EDIT-016, REQ-CFG-001, REQ-CFG-002, REQ-CFG-003, REQ-CFG-004, REQ-CFG-005, REQ-CFG-009, REQ-CFG-010, REQ-CFG-011, REQ-CFG-012, REQ-CFG-013, REQ-CFG-017, REQ-CFG-018, REQ-CFG-019, REQ-CFG-020, REQ-CFG-021, REQ-CFG-025
**Spec:** UI_UX_SPEC.md §5.9 (UX-INSP rules); DATA_MODEL.md §4.1; TESTING.md §8.15
**Scope:** `InspectorModel`: fields derived from the registry descriptors of the selection (only applicable properties), mixed values in multi-selection, numeric position and size, colour from the accent palette, label text size, weight and alignment; edits become `SetPropertyCommand`s.
**Tests first:** UX-INSP rules as tests; `a label shows text size, weight and alignment`, `a knob shows no alignment`, `mixed values show as mixed`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-131 — Binding editor model
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-130
**Requirements:** REQ-EDIT-017, REQ-CFG-022, REQ-MAP-006, REQ-MAP-007
**Spec:** UI_UX_SPEC.md §5.10 (UX-BIND rules); DATA_MODEL.md §5; TESTING.md §8.15
**Scope:** `BindingEditorModel`: list per value channel, add, edit (message type of the MVP, channel, number, range, direction), remove; only the default logical port in an MVP build.
**Tests first:** UX-BIND rules as tests; `event messages offer no range`, `the MVP shows no port field`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-132 — Learn detector
**Stage:** 1
**Epic:** E-19
**Module:** `ms_mapping`
**Depends on:** T-069
**Requirements:** REQ-MAP-001
**Spec:** MIDI_SPEC.md §11 (state machine, qualification, LRN vectors marked MVP), §15.3 (`kLearnSettle`, `kLearnTimeout`); TESTING.md §8.7
**Scope:** `LearnDetector` (main thread, stateful) and `LearnCandidate`; result is message type, channel and number; it never writes ports in an MVP build; timeout reported as `learnTimedOut`.
**Tests first:** LRN-01, LRN-02, LRN-03, LRN-08, LRN-09.
**Acceptance criteria:**
- AC1 Module tests of `mapping` pass with the listed vectors.
**Verified by:** agent — module tests of `mapping`.

### T-133 — Learn candidates through the engine
**Stage:** 1
**Epic:** E-19
**Module:** `ms_control_engine`
**Depends on:** T-132, T-074
**Requirements:** REQ-MAP-001, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §11; ARCHITECTURE.md §8 (b) step 4; TESTING.md §8.9
**Scope:** While learn is armed, the input path pushes every channel-voice wire event as a `LearnCandidate` to its producer's UI-event queue; `Engine::pullFrame` feeds them to the `LearnDetector` in time order and reports the result in `FrameChanges`.
**Tests first:** `armed learn reports a CC within one frame after settle`, `disarmed learn pushes nothing`, `pushing candidates allocates nothing`.
**Acceptance criteria:**
- AC1 Module tests of `control_engine` pass.
**Verified by:** agent — module tests of `control_engine`.

### T-134 — Learn in the editor
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-131, T-133
**Requirements:** REQ-MAP-001, REQ-EDIT-017
**Spec:** UI_UX_SPEC.md §5.11 (UX-LEARN rules), §11.6 (`learnTimedOut`); DESIGN_SYSTEM.md §11.0 (learn-armed); TESTING.md §8.15
**Scope:** Arm learn on a control or binding, learn-armed overlay (drawn outside the painter, covered by golden images), result written through `SetBindingCommand`, cancel and timeout.
**Tests first:** UX-LEARN rules as tests; `timeout shows learnTimedOut`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-135 — Pages and groups in the editor
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-128, T-123
**Requirements:** REQ-EDIT-018, REQ-EDIT-019, REQ-CTRL-015
**Spec:** UI_UX_SPEC.md §5.7 (UX-PAGE rules), §5.8 (UX-GRP rules); TESTING.md §8.15
**Scope:** Page tabs in Edit Mode with create, rename, reorder and delete; dragging controls into and out of a group; group selection and move.
**Tests first:** UX-PAGE and UX-GRP rules as tests.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-136 — Keyboard shortcuts and edit actions
**Stage:** 1
**Epic:** E-19
**Module:** `ms_presentation`
**Depends on:** T-129, T-124
**Requirements:** REQ-LAYOUT-009, REQ-EDIT-010, REQ-EDIT-011, REQ-EDIT-013
**Spec:** UI_UX_SPEC.md §12; UX-EDIT rules for copy, paste, duplicate, delete and select all; TESTING.md §8.15
**Scope:** Shortcut table of §12 mapped to editor actions; the same actions from the touch context menu.
**Tests first:** one test per shortcut of §12 for Edit Mode.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-137 — Editor view and overlay
**Stage:** 1
**Epic:** E-19
**Module:** `ms_ui_juce`
**Depends on:** T-134, T-135, T-136, T-117
**Requirements:** REQ-LAYOUT-007, REQ-LAYOUT-008, REQ-LAYOUT-009, REQ-EDIT-002, REQ-ARCH-015
**Spec:** ARCHITECTURE.md §5.18, §8 (c); UI_UX_SPEC.md §4, §5; TESTING.md §8.18
**Scope:** `EditorView` with the same `ControlView`s, `EditorOverlay` forwarding pointer (with modifiers), wheel and key events to `EditorCanvasModel`, palette and toolbar views.
**Tests first:** adapter tests: `a drag in the overlay moves a control`, `command-Z undoes`; goldens of the editor with a selection.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-138 — Inspector and binding editor views
**Stage:** 1
**Epic:** E-19
**Module:** `ms_ui_juce`
**Depends on:** T-137
**Requirements:** REQ-EDIT-015, REQ-EDIT-016, REQ-EDIT-017, REQ-CFG-025
**Spec:** UI_UX_SPEC.md §5.9, §5.10, §5.11; TESTING.md §8.18
**Scope:** `InspectorView` and `BindingEditorView` over their models, including learn controls.
**Tests first:** adapter tests: `editing a field issues the model call`; goldens of the inspector for a knob and a label and of the binding editor.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-139 — Edit Mode in the composition root
**Stage:** 1
**Epic:** E-19
**Module:** `app`
**Depends on:** T-138, T-126
**Requirements:** REQ-EDIT-020, REQ-DATA-014
**Spec:** ARCHITECTURE.md §5.19, §8 (f)
**Scope:** Wire `EditorView`, mode switching and autosave in `CompositionRoot`.
**Tests first:** integration test: `open, add a knob, switch to Performance Mode, the file on disk contains the knob`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
**Verified by:** agent — AC1.

### T-140 — Milestone M3 device check
**Stage:** 1
**Epic:** E-19
**Module:** docs
**Depends on:** T-139
**Requirements:** REQ-EDIT-001, REQ-EDIT-002, REQ-EDIT-003, REQ-EDIT-004, REQ-EDIT-006, REQ-EDIT-007, REQ-EDIT-014, REQ-EDIT-018, REQ-EDIT-020, REQ-LAYOUT-001, REQ-LAYOUT-007, REQ-LAYOUT-008, REQ-LAYOUT-009, REQ-DATA-014
**Spec:** TESTING.md §14 (DT-17, DT-18, DT-22)
**Scope:** The owner builds a surface by touch on the iPad and by mouse, trackpad and keyboard on the Mac, and checks autosave, termination and state restore.
**Tests first:** — (check: verdicts recorded).
**Acceptance criteria:**
- AC1 DT-17 PASS.
- AC2 DT-18 PASS.
- AC3 DT-22 PASS.
**Verified by:** human on device — DT-17, DT-18, DT-22.

## E-20 — Project library, import and export

**Goal:** the library manages projects completely and exchanges files with other devices. **Exit condition:** T-144 is `done`.

### T-141 — Library operations
**Stage:** 1
**Epic:** E-20
**Module:** `ms_application`
**Depends on:** T-126
**Requirements:** REQ-DATA-012, REQ-DATA-018
**Spec:** UI_UX_SPEC.md §3 (UX-LIB rules); ARCHITECTURE.md §5.14; TESTING.md §8.14
**Scope:** `AppFacade` operations new (from an empty template with one page, one variant and the default port), rename, duplicate (new ids, name suffix per UX-LIB), delete (with its runtime state).
**Tests first:** `new project validates`, `duplicate gets a new project id and keeps controls`, `delete removes the state file`, `rename changes only meta.name`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-142 — File exchange port, import and export
**Stage:** 1
**Epic:** E-20
**Module:** `ms_application`
**Depends on:** T-141
**Requirements:** REQ-DATA-016, REQ-DATA-017, REQ-DATA-019, REQ-DATA-025, REQ-QUAL-005
**Spec:** ARCHITECTURE.md §7.3 (FileExchangeUi); DATA_MODEL.md §1 (import of `.json`); UI_UX_SPEC.md §3, §11.6; TESTING.md §8.14
**Scope:** Port `FileExchangeUi`, double `ScriptedFileExchangeUi`, contract suite, line in `ports.txt`; import (decode, a new project id when the id already exists, notices with the first issue path), export (canonical bytes, file name from the project name).
**Tests first:** `contract.FileExchangeUi` (cancel is the error `user.cancelled`); `import of an invalid file adds nothing`, `import of an existing id gets a new id`, `export bytes decode to the same project`.
**Acceptance criteria:**
- AC1 Module tests of `application` and the contract suite pass.
**Verified by:** agent — module tests of `application`; label run `contract`.

### T-143 — Library model: full
**Stage:** 1
**Epic:** E-20
**Module:** `ms_presentation`
**Depends on:** T-116, T-142
**Requirements:** REQ-DATA-012, REQ-DATA-016, REQ-DATA-017, REQ-DATA-018
**Spec:** UI_UX_SPEC.md §3 (UX-LIB-01 to UX-LIB-17); TESTING.md §8.15
**Scope:** `LibraryModel` with new, rename, duplicate, delete with confirmation, import, export and entry to the connections screen.
**Tests first:** every UX-LIB rule not covered by T-116 as a test.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass; every UX-LIB rule has a test.
**Verified by:** agent — module tests of `presentation`.

### T-144 — File exchange and library views
**Stage:** 1
**Epic:** E-20
**Module:** `ms_ui_juce`
**Depends on:** T-143
**Requirements:** REQ-DATA-016, REQ-DATA-017, REQ-PLAT-008
**Spec:** ARCHITECTURE.md §5.18, §7.3 (FileExchangeUi); UI_UX_SPEC.md §3; TESTING.md §8.18
**Scope:** `JuceFileExchangeUi` (system file chooser and share sheet, no cloud API) and the full `LibraryView`.
**Tests first:** adapter tests: `contract.FileExchangeUi` non-interactive cases against `JuceFileExchangeUi`; goldens of the library actions.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

## E-21 — MIDI monitor, logging and settings

**Goal:** incoming and outgoing MIDI is visible, logs are written, and device settings are editable. **Exit condition:** T-149 is `done`.

### T-145 — MIDI monitor rings
**Stage:** 1
**Epic:** E-21
**Module:** `ms_diagnostics`
**Depends on:** T-055, T-012, T-013
**Requirements:** REQ-MAP-010, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §14.1, §14.2, §15.3 (`kMonitorRingCapacity`, `kMonitorHistory`, `kMonitorInlineBytes`, `kMaxProducerSlots`); ARCHITECTURE.md §5.13; TESTING.md §8.13
**Scope:** Creates `modules/diagnostics`. `MidiMonitor`, `MonitorEntry` (time, direction, logical port, event or inline bytes, compiled binding index and surface generation; no `model` ids), `Direction`, `ProducerSlot` (one lock-free ring per producer, drop counter), draining into a bounded history on the main thread.
**Tests first:** `entries of one producer keep order`, `a full ring counts drops`, `history keeps the last kMonitorHistory entries`; stress: `kMaxProducerSlots` producers for 10 s.
**Acceptance criteria:**
- AC1 Module tests of `diagnostics` pass.
- AC2 Stress under TSan of `diagnostics` passes.
**Verified by:** agent — AC1, AC2.

### T-146 — Log sinks
**Stage:** 1
**Epic:** E-21
**Module:** `ms_diagnostics`
**Depends on:** T-145
**Requirements:** REQ-QUAL-005
**Spec:** ARCHITECTURE.md §5.13, §7.3 (Logger); TESTING.md §8.13
**Scope:** `RingLogSink` (in-memory, bounded) and `StreamLogSink` (to an `std::ostream` provided by the composition root).
**Tests first:** `contract.Logger` against both sinks; `ring keeps the newest lines`.
**Acceptance criteria:**
- AC1 The contract suite passes against both sinks.
**Verified by:** agent — label run `contract`.

### T-147 — Monitor recording in the MIDI wiring
**Stage:** 1
**Epic:** E-21
**Module:** `ms_application`
**Depends on:** T-145, T-126
**Requirements:** REQ-MAP-010, REQ-ARCH-012
**Spec:** MIDI_SPEC.md §14.2; ARCHITECTURE.md §5.13, §8 (a), (b); TESTING.md §8.14
**Scope:** `RouterSink` records outgoing and `InboundDispatcher` records incoming entries in their producer slots, with the compiled binding index and generation where a binding matched.
**Tests first:** `a gesture produces one out entry per message`, `an inbound message produces an in entry with its binding index`, `recording allocates nothing`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-148 — Monitor and settings models
**Stage:** 1
**Epic:** E-21
**Module:** `ms_presentation`
**Depends on:** T-147, T-143
**Requirements:** REQ-MAP-010, REQ-CONN-012, REQ-DEV-010
**Spec:** UI_UX_SPEC.md §9.2 (UX-MON rules), §9.3 (UX-SET rules), §9.4; MIDI_SPEC.md §14.3; ARCHITECTURE.md §5.15; TESTING.md §8.15
**Scope:** `MonitorModel` (rows drained once per frame, control and binding names resolved from the current compiled surface, rows of an older generation without names, filters and format of §14.3, pause, clear) and `SettingsModel` (default endpoints, app version, build, project format version, licence notices from `BuildInfo`).
**Tests first:** UX-MON and UX-SET rules as tests; `an entry of an older generation shows no name`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-149 — Monitor and settings views
**Stage:** 1
**Epic:** E-21
**Module:** `ms_ui_juce`
**Depends on:** T-148, T-137
**Requirements:** REQ-MAP-010
**Spec:** UI_UX_SPEC.md §9.2, §9.3; TESTING.md §8.18
**Scope:** `MonitorView` and `SettingsView` over their models.
**Tests first:** goldens of the monitor with in and out rows and of the settings screen.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

## E-15 — Routing and connections

**Goal:** every MVP transport is reachable from the connections screen, and mapping survives restarts and reconnections (milestone M4). **Exit condition:** T-154 is `done`.

### T-150 — Connection actions and persisted port maps
**Stage:** 1
**Epic:** E-15
**Module:** `ms_application`
**Depends on:** T-114
**Requirements:** REQ-CONN-003, REQ-CONN-004, REQ-CONN-012, REQ-CONN-016, REQ-CONN-017
**Spec:** MIDI_SPEC.md §12.3–§12.5; ARCHITECTURE.md §8 (e); DATA_MODEL.md §9.2; TESTING.md §8.14
**Scope:** Network session enable, peer list, connect and disconnect; Bluetooth pairing entry; every port-map change saved through `SettingsStore`; on reconnect, a match by name updates the stored identifier.
**Tests first:** with fakes: `mapping is saved and restored after restart`, `a name match updates the stored identifier`, `enabling the network session is remembered`.
**Acceptance criteria:**
- AC1 Module tests of `application` pass.
**Verified by:** agent — module tests of `application`.

### T-151 — Connections model: complete
**Stage:** 1
**Epic:** E-15
**Module:** `ms_presentation`
**Depends on:** T-150, T-095
**Requirements:** REQ-CONN-001, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-CONN-017
**Spec:** UI_UX_SPEC.md §9.1 (UX-CONN-04 to UX-CONN-09); DESIGN_SYSTEM.md §11.0 (disconnected badge); TESTING.md §8.15
**Scope:** `ConnectionsModel`: Bluetooth pairing row, network session rows (enable, peers, connect), virtual-ports row, opening from the library, port banners, disconnected badges on controls whose port is missing; only the default logical port in an MVP build.
**Tests first:** UX-CONN-04 to UX-CONN-09 as tests; `a missing endpoint shows the badge state on bound controls`.
**Acceptance criteria:**
- AC1 Module tests of `presentation` pass.
**Verified by:** agent — module tests of `presentation`.

### T-152 — Connections view: complete
**Stage:** 1
**Epic:** E-15
**Module:** `ms_ui_juce`
**Depends on:** T-151, T-144
**Requirements:** REQ-CONN-003, REQ-CONN-004, REQ-CONN-006
**Spec:** UI_UX_SPEC.md §9.1; TESTING.md §8.18
**Scope:** `ConnectionsView` with every row of the model.
**Tests first:** goldens of the connections screen with network peers, Bluetooth row and a missing port.
**Acceptance criteria:**
- AC1 Label runs `adapter` and `golden` pass.
**Verified by:** agent — AC1.

### T-153 — Composition root: monitor, settings, exchange and logs
**Stage:** 1
**Epic:** E-15
**Module:** `app`
**Depends on:** T-149, T-152, T-146
**Requirements:** REQ-ARCH-016, REQ-DEV-010
**Spec:** ARCHITECTURE.md §5.19
**Scope:** Wire `MidiMonitor`, `StreamLogSink` to a file in the logs directory, `JuceFileExchangeUi`, settings and connections screens, and `BuildInfo` with version, build and licence notices.
**Tests first:** integration test: `the monitor shows a played gesture`, `settings shows the format version`.
**Acceptance criteria:**
- AC1 `ctest --preset macos-debug -L integration` passes.
**Verified by:** agent — AC1.

### T-154 — Milestone M4 device check
**Stage:** 1
**Epic:** E-15
**Module:** docs
**Depends on:** T-153
**Requirements:** REQ-DATA-016, REQ-DATA-017, REQ-MAP-001, REQ-MAP-010, REQ-CONN-003, REQ-CONN-004, REQ-CONN-006, REQ-CONN-007, REQ-CONN-015, REQ-CONN-016
**Spec:** TESTING.md §14 (DT-04, DT-05, DT-06, DT-08, DT-09, DT-10, DT-11, DT-16, DT-23)
**Scope:** The owner runs the listed scenarios with the app (not `gate_bench`).
**Tests first:** — (check: verdicts recorded).
**Acceptance criteria:**
- AC1 DT-16 and DT-23 PASS.
- AC2 DT-04, DT-05, DT-06, DT-08, DT-09, DT-10 and DT-11 PASS with the app, or the transport is listed as limited after G4.
**Verified by:** human on device — the listed scenarios.

## E-23 — MVP hardening and acceptance

**Goal:** the MVP checklist of TESTING.md §15.1 is met (milestone M5). **Exit condition:** T-160 is `done`.

### T-155 — Golden matrix completion
**Stage:** 1
**Epic:** E-23
**Module:** build
**Depends on:** T-154
**Requirements:** REQ-QUAL-008, REQ-UX-001, REQ-UX-004, REQ-UX-007, REQ-LAYOUT-011
**Spec:** TESTING.md §10.2; DESIGN_SYSTEM.md §15.4
**Scope:** Every MVP control type in every applicable state, every MVP screen, at scales 1 and 2; the owner reviews the matrix once.
**Tests first:** the missing goldens of the matrix.
**Acceptance criteria:**
- AC1 Label run `golden` passes and the matrix of TESTING.md has no empty MVP cell.
- AC2 The owner's review is recorded in `docs/device-tests/`.
**Verified by:** agent — AC1; human — AC2.

### T-156 — Traceability and port completeness checks
**Stage:** 1
**Epic:** E-23
**Module:** build
**Depends on:** T-154
**Requirements:** REQ-QUAL-001, REQ-QUAL-011, REQ-QUAL-005, REQ-QUAL-009, REQ-ARCH-005
**Spec:** TESTING.md §15.1, §16; ARCHITECTURE.md §7.2
**Scope:** A CTest script test that fails when an MVP requirement of PRD.md is referenced by no test name, tag or device scenario; an architecture-test case asserting that `ports.txt` lists the 16 ports of §7.2 that the MVP implements (`BluetoothPeripheral` joins in E-37).
**Tests first:** both checks run against a fixture with one missing reference and fail.
**Acceptance criteria:**
- AC1 Both checks pass on the repository.
**Verified by:** agent — `ctest --preset macos-debug -R traceability`; label run `architecture`.

### T-157 — Headless soak and whole-app stress
**Stage:** 1
**Epic:** E-23
**Module:** build
**Depends on:** T-154
**Requirements:** REQ-NFR-005, REQ-NFR-006, REQ-QUAL-010, REQ-ARCH-012
**Spec:** TESTING.md §9
**Scope:** An integration test that runs the composition of `application` with real routing over virtual ports, 1,000 msg/s in, gestures out, for 60 s in CI and 30 min on demand; memory growth measured between minute 5 and the end.
**Tests first:** the test itself, first against a leaking fake to see the memory check fail.
**Acceptance criteria:**
- AC1 The 60 s run has zero loss and reordering and passes under TSan.
- AC2 A 30-minute run on the Mac shows ≤ 10 MB growth between minute 5 and the end.
**Verified by:** agent — AC1, AC2.

### T-158 — Re-run gates on the release build
**Stage:** 1
**Epic:** E-23
**Module:** docs
**Depends on:** T-155, T-156, T-157
**Requirements:** REQ-NFR-001, REQ-NFR-002, REQ-NFR-003, REQ-NFR-004, REQ-NFR-005, REQ-MAP-003, REQ-MAP-004, REQ-CONN-009
**Spec:** TESTING.md §13, §15.1; PLATFORM_SUPPORT.md
**Scope:** The owner re-runs G2, G3, G5 and G7 with the app and G4 on every MVP transport. Results in new `docs/gates/Gn-YYYY-MM-DD.md` records; the agent then updates §16.0 and lists every transport that failed G4 as limited.
**Tests first:** — (check: five new records).
**Acceptance criteria:**
- AC1 Each re-run meets its pass rule, or its fallback is in place and recorded.
- AC2 PLATFORM_SUPPORT.md lists every G4 failure as limited.
**Verified by:** human on device — G2, G3, G4, G5, G7; agent — AC2.

### T-159 — MVP acceptance device sessions
**Stage:** 1
**Epic:** E-23
**Module:** docs
**Depends on:** T-158
**Requirements:** REQ-DEV-008, REQ-QUAL-011, REQ-PLAT-001, REQ-PLAT-002, REQ-PLAT-006, REQ-LAYOUT-001, REQ-MIDI-014, REQ-NFR-006
**Spec:** TESTING.md §15.1, §14 (DT-01 to DT-06, DT-08 to DT-19, DT-22, DT-23)
**Scope:** The owner runs every MVP scenario on the release build on the iPad and the Mac with a USB MIDI device, including DT-13, DT-14 and the 30-minute DT-15. Results in `docs/device-tests/`; the final minimum OS is recorded in PLATFORM_SUPPORT.md.
**Tests first:** — (check: one verdict per scenario).
**Acceptance criteria:**
- AC1 DT-01 to DT-06, DT-08 to DT-19, DT-22 and DT-23 PASS.
- AC2 PLATFORM_SUPPORT.md states the final minimum OS versions.
**Verified by:** human on device — the listed scenarios.

### T-160 — Inspection review, licence re-check and release decisions
**Stage:** 1
**Epic:** E-23
**Module:** docs
**Depends on:** T-159
**Requirements:** REQ-ARCH-004, REQ-ARCH-005, REQ-ARCH-017, REQ-ARCH-018, REQ-QUAL-014, REQ-QUAL-017, REQ-QUAL-018, REQ-QUAL-019, REQ-QUAL-021, REQ-UX-001, REQ-UX-002, REQ-UX-006, REQ-DEV-010, REQ-DEV-011, REQ-CONN-010, REQ-PLAT-007, REQ-PLAT-008
**Spec:** TESTING.md §4, §15.1; RISKS.md §6 questions 3 and 8; docs/LICENSING.md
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
| E-30.1 Endless encoder | REQ-CTRL-002 | `ms_controls`, `ms_presentation` | Definition matches DATA_MODEL.md §4.3; turning past either end continues (UI_UX_SPEC.md §7.3; MIDI_SPEC.md §8.5 has no encoder vector); goldens per state. |
| E-30.2 Keyboard | REQ-CTRL-009 | `ms_controls`, `ms_presentation`, `ms_control_engine` | Configurable note range; four keys held at once sound and release independently (DT-25 step 1); keyboard binding form of DATA_MODEL.md §5.2; CTL-07 passes. |
| E-30.3 Value display, LED and meter | REQ-CTRL-010, REQ-CTRL-011, REQ-CTRL-012 | `ms_controls`, `ms_presentation` | Display-only: no gesture changes a value and no binding may be `out`; meter painter of T-029 registered; goldens per state. |
| E-30.4 Divider | REQ-CTRL-014 | `ms_controls`, `ms_presentation` | No value channel; horizontal and vertical; golden. |
| E-30.5 Page selector | REQ-CTRL-016 | `ms_controls`, `ms_presentation`, `ms_application` | Operating it switches pages in Performance Mode; goldens. |
| E-30.6 Device check | REQ-CTRL-009, REQ-CTRL-016 | docs | DT-25 steps 1 and 5 PASS on the iPad. |

## E-31 — Advanced MIDI

**Goal:** every V1 message kind, relative encoders and rate limiting. **Prerequisites:** E-30 for the encoder; ARCHITECTURE.md §14.2 for each message kind; the format step where the model gains binding members.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-31.1 14-bit Control Change | REQ-MIDI-003 | `ms_midi`, `ms_model`, `ms_mapping`, `ms_routing`, `ms_application`, `ms_storage` | ENC-11 to ENC-15, VAL-07, CTL-09 and ASM-01 to ASM-06 pass; `application` calls `Router::setCc14Declarations` with the `Cc14Declarations` of the compiled surface after every compile and port-map change (ARCHITECTURE.md §5.8). |
| E-31.2 Polyphonic pressure | REQ-MIDI-008 | `ms_midi`, `ms_model`, `ms_mapping` | ENC-06, ENC-07 pass; decode and binding round trip. |
| E-31.3 NRPN and RPN | REQ-MIDI-009, REQ-MIDI-010 | `ms_midi`, `ms_model`, `ms_mapping` | ENC-24 to ENC-29 and ASM-07 to ASM-16 pass. |
| E-31.4 System Exclusive | REQ-MIDI-011, REQ-MIDI-012 | `ms_midi`, `ms_model`, `ms_diagnostics`, `ms_presentation` | `sysex` bindings are `out` only (others rejected); ENC-30, ENC-31 pass; received SysEx up to `kSysExMaxBytes` is shown in the monitor only. |
| E-31.5 Real-time messages | REQ-MIDI-013 | `ms_midi`, `ms_model`, `ms_controls` | Start, Continue and Stop sent from a button; ENC-32 and CTL-08 pass. |
| E-31.6 Relative encodings | REQ-MAP-005 | `ms_mapping`, `ms_model`, `ms_control_engine`, `ms_storage` | REL-01 to REL-08 pass; `relative` accepted by a V1 build. |
| E-31.7 Rate limiting | REQ-MAP-009 | `ms_control_engine`, `ms_model`, `ms_storage` | RL-01 to RL-06 pass; `maxRate` rejected on event messages; the latest value is always sent. |
| E-31.8 Learn of V1 kinds | REQ-MAP-001, REQ-MIDI-003, REQ-MIDI-009 | `ms_mapping` | LRN-04 to LRN-07 pass. |

## E-32 — Several logical ports and simultaneous devices

**Goal:** a project declares several logical ports, each binding chooses its ports, and several endpoints work at once. **Prerequisites:** Stage 1 routing; the format step for `outputPort` and `inputPort` in the model.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-32.1 Ports per binding | REQ-CFG-023, REQ-CFG-024 | `ms_model`, `ms_storage`, `ms_mapping`, `ms_presentation` | Binding editor sets input and output port; learn writes the ports in a V1 build; files with these fields load; FB-04 and LRN-10 pass. |
| E-32.2 Several ports mapped | REQ-CONN-013, REQ-CONN-014 | `ms_application`, `ms_routing`, `ms_presentation`, `ms_ui_juce` | Connections screen shows and maps every declared port; sending to and receiving from three endpoints at once loses nothing in a 60 s loopback. |
| E-32.3 Device check | REQ-CONN-013, REQ-CONN-014 | docs | DT-24 PASS. |

## E-33 — Editor completion

**Goal:** alignment, distribution, group command, curves, steps, styles, fonts and icons. **Prerequisites:** Stage 1 editor; DESIGN_SYSTEM.md §10.3 icons.

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-33.1 Align and distribute | REQ-EDIT-008, REQ-EDIT-009 | `ms_layout`, `ms_editing`, `ms_presentation` | `AlignControlsCommand` for six alignments; distribution of three or more controls with equal spacing; one undo step each. |
| E-33.2 Group and ungroup | REQ-EDIT-012 | `ms_editing`, `ms_presentation` | `GroupControlsCommand` wraps and unwraps keeping absolute positions; undoable. |
| E-33.3 Curves and steps | REQ-CFG-015, REQ-CFG-016 | `ms_mapping`, `ms_controls`, `ms_presentation` | The control's `props.curve` with the registered curve ids and quantisation to n steps; VAL-22 passes. |
| E-33.4 Style, font and icon | REQ-CFG-006, REQ-CFG-007, REQ-CFG-008 | `ms_controls`, `ms_presentation`, `ms_design` | Inspector offers the theme's styles, the design-system fonts for every text-bearing type and the per-control icon set; goldens. |

## E-34 — Presets

**Goal:** named presets store and recall control values. **Prerequisites:** E-31.7 (recall honours rate limits).

| Story | Requirements | Modules | Acceptance criteria |
|---|---|---|---|
| E-34.1 Store, rename, delete | REQ-DATA-009 | `ms_editing`, `ms_presentation` | A preset stores every persistent channel; rename and delete are undoable. |
| E-34.2 Recall | REQ-DATA-010 | `ms_control_engine`, `ms_application`, `ms_presentation` | Recall applies values as gestures and sends them; touched channels are skipped (neither applied nor sent); FB-12 passes; DT-25 step 5 PASS. |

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
| REQ-PLAT-001 | `MVP` | T-008, T-009, T-034, T-100, T-159 |
| REQ-PLAT-002 | `MVP` | T-008, T-009, T-100, T-159 |
| REQ-PLAT-003 | `V1` | E-35.2, E-35.3 |
| REQ-PLAT-004 | `FUT` | E-50 |
| REQ-PLAT-005 | `FUT` | E-51 |
| REQ-PLAT-006 | `MVP` | T-052, T-159 |
| REQ-PLAT-007 | `MVP` | T-046, T-050, T-100, T-160 |
| REQ-PLAT-008 | `MVP` | T-046, T-050, T-100, T-118, T-144, T-160 |
| REQ-PLAT-009 | `V1` | no task: fast-track AUv3 packages P1 to P5 (FAST_TRACK.md), DT-26 |
| REQ-PLAT-010 | `V1` | no task: fast-track AUv3 packages P1, P3, P4, DT-26 |
| REQ-PLAT-011 | `V1` | no task: fast-track AUv3 packages P1, P3, DT-26 |
| REQ-PLAT-012 | `V1` | no task: fast-track AUv3 packages P2, P3, DT-26 |
| REQ-EDIT-001 | `MVP` | T-121, T-129, T-140 |
| REQ-EDIT-002 | `MVP` | T-129, T-137, T-140 |
| REQ-EDIT-003 | `MVP` | T-121, T-128, T-140 |
| REQ-EDIT-004 | `MVP` | T-121, T-128, T-140 |
| REQ-EDIT-005 | `MVP` | T-059, T-081, T-123, T-129 |
| REQ-EDIT-006 | `MVP` | T-081, T-128, T-140 |
| REQ-EDIT-007 | `MVP` | T-120, T-127, T-140 |
| REQ-EDIT-008 | `V1` | E-33.1 |
| REQ-EDIT-009 | `V1` | E-33.1 |
| REQ-EDIT-010 | `MVP` | T-124, T-136 |
| REQ-EDIT-011 | `MVP` | T-124, T-136 |
| REQ-EDIT-012 | `V1` | E-33.2 |
| REQ-EDIT-013 | `MVP` | T-121, T-136 |
| REQ-EDIT-014 | `MVP` | T-120, T-125, T-129, T-140 |
| REQ-EDIT-015 | `MVP` | T-122, T-130, T-138 |
| REQ-EDIT-016 | `MVP` | T-122, T-130, T-138 |
| REQ-EDIT-017 | `MVP` | T-122, T-131, T-134, T-138 |
| REQ-EDIT-018 | `MVP` | T-123, T-135, T-140 |
| REQ-EDIT-019 | `MVP` | T-094, T-135 |
| REQ-EDIT-020 | `MVP` | T-083, T-125, T-127, T-139, T-140 |
| REQ-PERF-001 | `MVP` | T-092, T-098, T-101 |
| REQ-PERF-002 | `MVP` | T-083, T-125 |
| REQ-PERF-003 | `MVP` | T-038, T-071, T-074, T-079, T-093, T-098, T-101 |
| REQ-PERF-004 | `MVP` | T-031, T-033, T-072, T-089, T-092, T-101 |
| REQ-PERF-005 | `MVP` | T-094, T-101 |
| REQ-PERF-006 | `V1` | E-39.1 |
| REQ-PERF-007 | `MVP` | T-094, T-098, T-101 |
| REQ-PERF-008 | `MVP` | T-082, T-083, T-087, T-097, T-101 |
| REQ-CTRL-001 | `MVP` | T-028, T-075, T-077 |
| REQ-CTRL-002 | `V1` | E-30.1 |
| REQ-CTRL-003 | `MVP` | T-075, T-077, T-090 |
| REQ-CTRL-004 | `MVP` | T-075, T-077, T-090 |
| REQ-CTRL-005 | `MVP` | T-075, T-078, T-090 |
| REQ-CTRL-006 | `MVP` | T-075, T-078, T-090 |
| REQ-CTRL-007 | `MVP` | T-029, T-076, T-079 |
| REQ-CTRL-008 | `MVP` | T-074, T-076, T-078, T-091 |
| REQ-CTRL-009 | `V1` | E-30.2, E-30.6 |
| REQ-CTRL-010 | `V1` | E-30.3 |
| REQ-CTRL-011 | `V1` | E-30.3 |
| REQ-CTRL-012 | `V1` | E-30.3 |
| REQ-CTRL-013 | `MVP` | T-076, T-091 |
| REQ-CTRL-014 | `V1` | E-30.4 |
| REQ-CTRL-015 | `MVP` | T-076, T-091, T-121, T-135 |
| REQ-CTRL-016 | `V1` | E-30.5, E-30.6 |
| REQ-CTRL-017 | `MVP` | T-016, T-064, T-075, T-076, T-109 |
| REQ-CFG-001 | `MVP` | T-064, T-065, T-075, T-109, T-130 |
| REQ-CFG-002 | `MVP` | T-058, T-122, T-130 |
| REQ-CFG-003 | `MVP` | T-058, T-122, T-130 |
| REQ-CFG-004 | `MVP` | T-122, T-130 |
| REQ-CFG-005 | `MVP` | T-024, T-058, T-122, T-130 |
| REQ-CFG-006 | `V1` | E-33.4 |
| REQ-CFG-007 | `V1` | E-33.4 |
| REQ-CFG-008 | `V1` | E-33.4 |
| REQ-CFG-009 | `MVP` | T-058, T-075, T-088, T-130 |
| REQ-CFG-010 | `MVP` | T-075, T-088, T-130 |
| REQ-CFG-011 | `MVP` | T-075, T-114, T-130 |
| REQ-CFG-012 | `MVP` | T-075, T-077, T-130 |
| REQ-CFG-013 | `MVP` | T-067, T-077, T-130 |
| REQ-CFG-014 | `MVP` | T-067 |
| REQ-CFG-015 | `V1` | E-33.3 |
| REQ-CFG-016 | `V1` | E-33.3 |
| REQ-CFG-017 | `MVP` | T-075, T-077, T-130 |
| REQ-CFG-018 | `MVP` | T-075, T-077, T-130 |
| REQ-CFG-019 | `MVP` | T-075, T-078, T-130 |
| REQ-CFG-020 | `MVP` | T-075, T-078, T-130 |
| REQ-CFG-021 | `MVP` | T-072, T-075, T-078, T-130 |
| REQ-CFG-022 | `MVP` | T-057, T-122, T-131 |
| REQ-CFG-023 | `V1` | E-32.1 |
| REQ-CFG-024 | `V1` | E-32.1 |
| REQ-CFG-025 | `MVP` | T-058, T-076, T-091, T-122, T-130, T-138 |
| REQ-MIDI-001 | `MVP` | T-013 |
| REQ-MIDI-002 | `MVP` | T-014, T-057, T-068 |
| REQ-MIDI-003 | `V1` | E-31.1, E-31.8 |
| REQ-MIDI-004 | `MVP` | T-014, T-057, T-068, T-071, T-074, T-078 |
| REQ-MIDI-005 | `MVP` | T-014, T-057 |
| REQ-MIDI-006 | `MVP` | T-014, T-057, T-068 |
| REQ-MIDI-007 | `MVP` | T-014, T-057 |
| REQ-MIDI-008 | `V1` | E-31.2 |
| REQ-MIDI-009 | `V1` | E-31.3, E-31.8 |
| REQ-MIDI-010 | `V1` | E-31.3 |
| REQ-MIDI-011 | `V1` | E-31.4 |
| REQ-MIDI-012 | `V1` | E-31.4 |
| REQ-MIDI-013 | `V1` | E-31.5 |
| REQ-MIDI-014 | `MVP` | T-015, T-019, T-035, T-048, T-069, T-101, T-159 |
| REQ-MIDI-015 | `FUT` | E-52 |
| REQ-MAP-001 | `MVP` | T-132, T-133, T-134, T-154, E-31.8 |
| REQ-MAP-002 | `MVP` | T-039, T-040, T-069, T-073, T-085 |
| REQ-MAP-003 | `MVP` | T-036, T-039, T-040, T-073, T-158 |
| REQ-MAP-004 | `MVP` | T-016, T-036, T-039, T-040, T-073, T-079, T-158 |
| REQ-MAP-005 | `V1` | E-31.6 |
| REQ-MAP-006 | `MVP` | T-057, T-069, T-071, T-131 |
| REQ-MAP-007 | `MVP` | T-057, T-068, T-131 |
| REQ-MAP-008 | `MVP` | T-071 |
| REQ-MAP-009 | `V1` | E-31.7 |
| REQ-MAP-010 | `MVP` | T-145, T-147, T-148, T-149, T-154 |
| REQ-CONN-001 | `MVP` | T-017, T-020, T-095, T-099, T-151 |
| REQ-CONN-002 | `MVP` | T-021, T-047, T-048 |
| REQ-CONN-003 | `MVP` | T-041, T-042, T-046, T-047, T-048, T-150, T-151, T-152, T-154 |
| REQ-CONN-004 | `MVP` | T-041, T-043, T-046, T-047, T-048, T-150, T-151, T-152, T-154 |
| REQ-CONN-005 | `V1` | E-37.1 |
| REQ-CONN-006 | `MVP` | T-017, T-020, T-047, T-048, T-086, T-151, T-152, T-154 |
| REQ-CONN-007 | `MVP` | T-047, T-048, T-151, T-154 |
| REQ-CONN-008 | `MVP` | T-020, T-021, T-042, T-043 |
| REQ-CONN-009 | `MVP` | T-051, T-158 |
| REQ-CONN-010 | `MVP` | T-020, T-160 |
| REQ-CONN-011 | `MVP` | T-044, T-045, T-085, T-095, T-099 |
| REQ-CONN-012 | `MVP` | T-084, T-085, T-112, T-148, T-150 |
| REQ-CONN-013 | `V1` | E-32.2, E-32.3 |
| REQ-CONN-014 | `V1` | E-32.2, E-32.3 |
| REQ-CONN-015 | `MVP` | T-020, T-044, T-045, T-049, T-086, T-154 |
| REQ-CONN-016 | `MVP` | T-044, T-045, T-049, T-150, T-154 |
| REQ-CONN-017 | `MVP` | T-044, T-086, T-095, T-099, T-150, T-151 |
| REQ-LAYOUT-001 | `MVP` | T-140, T-159 |
| REQ-LAYOUT-002 | `V1` | E-35.2 |
| REQ-LAYOUT-003 | `MVP` | T-098, T-101 |
| REQ-LAYOUT-004 | `MVP` | T-080 |
| REQ-LAYOUT-005 | `MVP` | T-080 |
| REQ-LAYOUT-006 | `MVP` | T-080, T-097, T-098 |
| REQ-LAYOUT-007 | `MVP` | T-093, T-101, T-117, T-137, T-140 |
| REQ-LAYOUT-008 | `MVP` | T-074, T-101, T-117, T-137, T-140 |
| REQ-LAYOUT-009 | `MVP` | T-136, T-137, T-140 |
| REQ-LAYOUT-010 | `V1` | E-38.1 |
| REQ-LAYOUT-011 | `MVP` | T-030, T-034, T-097, T-101, T-155 |
| REQ-LAYOUT-012 | `MVP` | T-025, T-066, T-081, T-094, T-128 |
| REQ-LAYOUT-013 | `MVP` | T-059, T-080 |
| REQ-LAYOUT-014 | `V1` | E-35.1 |
| REQ-LAYOUT-015 | `V1` | E-35.1 |
| REQ-LAYOUT-016 | `FUT` | E-53 |
| REQ-UX-001 | `MVP` | T-024, T-063, T-096, T-155, T-160 |
| REQ-UX-002 | `MVP` | T-086, T-095, T-129, T-160 |
| REQ-UX-003 | `MVP` | T-024, T-026, T-062, T-096 |
| REQ-UX-004 | `MVP` | T-023, T-024, T-155 |
| REQ-UX-005 | `MVP` | T-005, T-023, T-025, T-026, T-062, T-063, T-096 |
| REQ-UX-006 | `MVP` | T-025, T-034, T-089, T-160 |
| REQ-UX-007 | `MVP` | T-028, T-029, T-032, T-088, T-090, T-091, T-092, T-155 |
| REQ-UX-008 | `V1` | E-36.1 |
| REQ-DATA-001 | `MVP` | T-108, T-110 |
| REQ-DATA-002 | `MVP` | T-059, T-104 |
| REQ-DATA-003 | `MVP` | T-059, T-104 |
| REQ-DATA-004 | `MVP` | T-058, T-105 |
| REQ-DATA-005 | `MVP` | T-058, T-105 |
| REQ-DATA-006 | `MVP` | T-059, T-105 |
| REQ-DATA-007 | `MVP` | T-057, T-106 |
| REQ-DATA-008 | `MVP` | T-026, T-058, T-062 |
| REQ-DATA-009 | `V1` | E-34.1 |
| REQ-DATA-010 | `V1` | E-34.2 |
| REQ-DATA-011 | `MVP` | T-059, T-104 |
| REQ-DATA-012 | `MVP` | T-116, T-117, T-141, T-143 |
| REQ-DATA-013 | `MVP` | T-110, T-113, T-115, T-118, T-119 |
| REQ-DATA-014 | `MVP` | T-126, T-139, T-140 |
| REQ-DATA-015 | `MVP` | T-110, T-111, T-112, T-126 |
| REQ-DATA-016 | `MVP` | T-142, T-143, T-144, T-154 |
| REQ-DATA-017 | `MVP` | T-142, T-143, T-144, T-154 |
| REQ-DATA-018 | `MVP` | T-141, T-143 |
| REQ-DATA-019 | `MVP` | T-084, T-108, T-142 |
| REQ-DATA-020 | `MVP` | T-007, T-102, T-104, T-108, T-109 |
| REQ-DATA-021 | `MVP` | T-102, T-103, T-108 |
| REQ-DATA-022 | `MVP` | T-103, T-114 |
| REQ-DATA-023 | `MVP` | T-103, T-114 |
| REQ-DATA-024 | `MVP` | T-111, T-114, T-126 |
| REQ-DATA-025 | `MVP` | T-065, T-106, T-107, T-109, T-119, T-142 |
| REQ-DATA-026 | `MVP` | T-060, T-065, T-066, T-102, T-104, T-105, T-106, T-107, T-109, T-114, T-119 |
| REQ-DATA-027 | `MVP` | T-056, T-060, T-061, T-107 |
| REQ-ARCH-001 | `MVP` | T-003, T-004, T-010 |
| REQ-ARCH-002 | `MVP` | T-002, T-004 |
| REQ-ARCH-003 | `MVP` | T-004 |
| REQ-ARCH-004 | `MVP` | T-100, T-160 |
| REQ-ARCH-005 | `MVP` | T-002, T-156, T-160 |
| REQ-ARCH-006 | `MVP` | T-027, T-064, T-067, T-071, T-091 |
| REQ-ARCH-007 | `MVP` | T-013, T-067, E-52 |
| REQ-ARCH-008 | `MVP` | T-004, T-070 |
| REQ-ARCH-009 | `MVP` | T-013, T-014, T-015, T-018, T-019, T-021 |
| REQ-ARCH-010 | `MVP` | T-013 |
| REQ-ARCH-011 | `MVP` | T-012, T-056, T-060, T-061 |
| REQ-ARCH-012 | `MVP` | T-012, T-014, T-015, T-016, T-018, T-019, T-021, T-069, T-073, T-085, T-133, T-145, T-147, T-157 |
| REQ-ARCH-013 | `MVP` | T-016, T-031, T-072, T-089, T-092 |
| REQ-ARCH-014 | `MVP` | T-027, T-083, T-092 |
| REQ-ARCH-015 | `MVP` | T-027, T-031, T-092, T-098, T-127, T-137 |
| REQ-ARCH-016 | `MVP` | T-005, T-011, T-083, T-100, T-118, T-153 |
| REQ-ARCH-017 | `MVP` | T-160 |
| REQ-ARCH-018 | `MVP` | T-160 |
| REQ-ARCH-019 | `MVP` | T-001, T-008, T-020 |
| REQ-ARCH-020 | `MVP` | T-004, T-030, T-096 |
| REQ-ARCH-021 | `MVP` | T-056 |
| REQ-ARCH-022 | `MVP` | T-004, T-042 |
| REQ-ARCH-023 | `MVP` | T-004, T-102 |
| REQ-ARCH-024 | `MVP` | T-001 |
| REQ-QUAL-001 | `MVP` | T-002, T-156 |
| REQ-QUAL-002 | `MVP` | T-006 |
| REQ-QUAL-003 | `MVP` | T-006 |
| REQ-QUAL-004 | `MVP` | T-006 |
| REQ-QUAL-005 | `MVP` | T-004, T-011, T-017, T-018, T-041, T-070, T-082, T-110, T-111, T-112, T-113, T-142, T-146, T-156 |
| REQ-QUAL-006 | `MVP` | T-022, T-115 |
| REQ-QUAL-007 | `MVP` | T-027, T-028, T-029, T-090 |
| REQ-QUAL-008 | `MVP` | T-032, T-155 |
| REQ-QUAL-009 | `MVP` | T-004, T-156 |
| REQ-QUAL-010 | `MVP` | T-007, T-012, T-073, T-157 |
| REQ-QUAL-011 | `MVP` | T-055, T-156, T-159, E-40.2 |
| REQ-QUAL-012 | `MVP` | T-007, T-009, E-50 |
| REQ-QUAL-013 | `MVP` | T-004 |
| REQ-QUAL-014 | `MVP` | T-005, T-010, T-160 |
| REQ-QUAL-015 | `MVP` | T-003 |
| REQ-QUAL-016 | `MVP` | T-002, T-005 |
| REQ-QUAL-017 | `MVP` | T-005, T-160 |
| REQ-QUAL-018 | `MVP` | T-004, T-160 |
| REQ-QUAL-019 | `MVP` | T-011, T-017, T-041, T-160 |
| REQ-QUAL-020 | `MVP` | T-004, T-011, T-017, T-070, T-113 |
| REQ-QUAL-021 | `MVP` | T-160 |
| REQ-QUAL-022 | `MVP` | T-002, T-007 |
| REQ-DEV-001 | `MVP` | T-001 |
| REQ-DEV-002 | `MVP` | T-001, T-008, T-009 |
| REQ-DEV-003 | `MVP` | T-008, T-009 |
| REQ-DEV-004 | `MVP` | T-001 |
| REQ-DEV-005 | `MVP` | T-009, T-046, T-050, T-051 |
| REQ-DEV-006 | `MVP` | T-001 |
| REQ-DEV-007 | `MVP` | T-001 |
| REQ-DEV-008 | `MVP` | T-055, T-159, E-40.2 |
| REQ-DEV-009 | `V1` | E-40.1 |
| REQ-DEV-010 | `MVP` | T-054, T-148, T-153, T-160 |
| REQ-DEV-011 | `MVP` | T-001, T-054, T-160 |
| REQ-DEV-012 | `MVP` | T-053, T-055 |
| REQ-DEV-013 | `MVP` | T-053 |
| REQ-NFR-001 | `MVP` | T-033, T-034, T-158 |
| REQ-NFR-002 | `MVP` | T-035, T-037, T-038, T-085, T-158 |
| REQ-NFR-003 | `MVP` | T-044, T-045, T-047, T-049, T-158 |
| REQ-NFR-004 | `MVP` | T-045, T-047, T-049, T-087, T-158 |
| REQ-NFR-005 | `MVP` | T-022, T-035, T-048, T-157, T-158 |
| REQ-NFR-006 | `MVP` | T-157, T-159 |
