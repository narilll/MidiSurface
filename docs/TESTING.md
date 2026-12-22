# MidiSurface — Testing Strategy

| | |
|---|---|
| Purpose | Defines what is tested, how, where the evidence lives and what "verified" means for every requirement. Coding agents build MidiSurface test-first from this document; the owner runs the device scenarios and gate procedures it defines. |
| Status | Draft 1 — specification phase, no code yet |
| Owns | Test kinds and their conventions, the meaning of each `Verification` value of `PRD.md`, the test-related conditions of the definition of done (the list itself is in `BACKLOG.md`), coverage policy, golden tolerances, gate procedures G1–G7, the soak duration and memory bound (REQ-NFR-005, REQ-NFR-006), device scenarios `DT-NN`, release acceptance checklists |
| Related documents | `PRD.md` (requirements, verification values), `ARCHITECTURE.md` (modules, ports §7, threading §9, presets and CI §15, ADRs), `MIDI_SPEC.md` (normative test vectors), `DATA_MODEL.md` (examples, validation codes §11), `UI_UX_SPEC.md` (behaviour rules `UX-*`), `DESIGN_SYSTEM.md` (rendering rules §2, golden matrix §15.4), `PLATFORM_SUPPORT.md` (unverified items §10), `ROADMAP.md`, `BACKLOG.md`, `RISKS.md`, `../AGENTS.md`, `BRIEF.md` (§15, §16) |

**Conventions.** "shall" is mandatory. Release labels `MVP`, `V1`, `FUT` as in `PRD.md` §6. Module, port, type and preset names are those of `ARCHITECTURE.md`. Vector families of `MIDI_SPEC.md` are cited by prefix (`ENC-`, `DEC-`, `ASM-`, `VAL-`, `REL-`, `CTL-`, `FB-`, `RL-`, `LRN-`, `RT-`); a test that implements a vector carries the vector id as a Catch2 tag. `UI_UX_SPEC.md` rules are cited by family (`UX-PERF-*`) and section.

---

## 2. Principles

1. Every normative vector of `MIDI_SPEC.md`, every code of `DATA_MODEL.md` §11.2 and every `UX-*` rule has a test that names it.
2. Test first (REQ-QUAL-001); behaviour asserted through public interfaces only.
3. Deterministic: no wall-clock time, sleeping, network, test order or installed MIDI devices, except adapter integration and device scenarios.
4. Fakes with observable state, each passing its port's contract suite (REQ-QUAL-005).
5. What cannot be asserted automatically is measured by a gate or a device scenario with a recorded result (REQ-QUAL-011).
6. Pure-module tests pass on AppleClang, GCC and MSVC (REQ-QUAL-012).

---

## 3. Test kinds

CTest labels: module tests carry `unit`, `contract`, `stress` or `integration` (`ARCHITECTURE.md` §6.3); the cross-module executables add `adapter`, `golden` and `architecture`; snapshot cases add `snapshot`. CTest test names are prefixed with the module or executable name (`catch_discover_tests(... TEST_PREFIX "<name>.")`). Exact label names are fixed in Stage 0 together with the presets.

Catch2 naming for every kind: the test case name is `<Subject> <behaviour>[ when <condition>]` in plain English; tags are `[<kind>][<module>]` plus vector ids, rule ids or validation codes the case proves.

### 3.1 Unit
- **Purpose:** prove one behaviour of one pure module.
- **Location:** `modules/<name>/tests/<Subject>Tests.cpp`, built into `ms_<name>_tests`. The toolchain smoke test is in `tests/smoke/` → `tests_smoke` (CTest prefix `smoke.`, label `unit`), built in every preset with tests.
- **May touch:** the module's public headers, its allowed dependencies, doubles of its own ports and of ports of modules it may depend on. **Must not:** do I/O (except `storage` tests on a per-test temporary directory), sleep, read the clock, start threads (stress tests excepted), include another module's `src/`.
- **Example:** `TEST_CASE("MidiDecoder keeps running status across note ons", "[unit][midi][DEC-05]")`.
- **Runs:** locally on every build; CI jobs macOS full, ASan/UBSan, TSan, coverage, Linux GCC, Windows MSVC.

### 3.2 Contract
- **Purpose:** prove that every implementation of a port, real or double, is substitutable (REQ-QUAL-005).
- **Location:** suite `tests/contract/<Port>Contract.h` exposing `run<Port>Contract(Factory)`; its behaviours are `SECTION`s. Every implementation, real or double, proves its contracts in `<Implementation>ContractTests.cpp` of the implementer's test target (doubles in the owner module, real implementations in their module or adapter): one test case per port it implements, named `contract.<Port>: <Implementation>`, tags `[contract][<Port>]`. The test case of an adapter implementation adds the tag `[adapter]`. Cases a real implementation cannot run unattended (section 7) are a second function of the same header, `run<Port>InteractiveContract(Factory)`, instantiated in a test case named `contract.<Port>: <Implementation> (interactive)` with tags `[contract][<Port>][interactive]`. `ms_add_module` gives every test target the include path `tests/contract/`.
- **May touch:** only the port interface. Real implementations of file-backed ports use a fresh temporary directory per case. **Must not:** depend on implementation details or on a specific implementation's timing.
- **Example:** test case `"contract.MidiReceiver: JuceMidiBackend"`, tags `[contract][MidiReceiver][adapter]`, section `"no callback runs after close returns"`.
- **Runs:** doubles and pure implementations on all CI jobs; adapter implementations on macOS only (label `adapter`).

### 3.3 Integration (headless)
- **Purpose:** prove flows across several pure modules wired as in `CompositionRoot`, with port doubles: gesture in → MIDI bytes out; MIDI bytes in → value and frame changes; project file → compiled surface; edit command → saved file; lifecycle events of `MIDI_SPEC.md` §13.
- **Location:** `modules/application/tests/scenarios/` (through `AppFacade`) and `modules/presentation/tests/scenarios/` (through presentation models over a real `AppFacade`).
- **May touch:** every pure module; all ports as doubles; `ManualClock`, `ManualScheduler`. **Must not:** link JUCE or adapters.
- **Example:** `"Scenario: knob drag sends B0 07 40 through RouterSink to RecordingMidiSender"`, tags `[integration][application][VAL-02]`.
- **Runs:** like unit tests, on all CI jobs.

### 3.4 Adapter integration
- **Purpose:** prove `midi_juce` (and the automatable parts of `platform_apple` and `ui_juce`) against real CoreMIDI and JUCE: the four routing contract suites against `JuceMidiBackend`, virtual-port loopback, hot-plug of virtual endpoints, `close` without late callbacks (`ARCHITECTURE.md` §17 question 2), atomic file writes, composition-root smoke test, the byte-identity round trip `encode(decode(f)) == f` of both `docs/examples/` files with the registry filled by `registerBuiltinControls` (`DATA_MODEL.md` §3.8), and `SchemaMatchesRegistry` (for every type registered by `controls`, `docs/schema/project.schema.json` defines the same `props` keys, value types, defaults and constraints, `style` keys and binding sources; the schema may define types and keys the build does not register).
- **Location:** `tests/integration/` → `tests_integration`; adapter contract instantiations in `adapters/<name>/tests/`.
- **May touch:** CoreMIDI virtual endpoints created by the test, temporary directories, JUCE message loop. **Must not:** depend on hardware devices or on endpoints it did not create.
- **Example:** `"midi_juce loopback: 60 s at 1000 msg/s through virtual ports loses and reorders nothing"`, tags `[integration][adapter]`.
- **Runs:** macOS only: locally and on macOS full, ASan/UBSan and TSan jobs.

### 3.5 Snapshot
- **Purpose:** freeze text outputs whose exact form is specified: display lists of every control type × variant × anatomy × `ControlVisualState` (idle, touched, feedback) × value × size, plus the animation points of section 10.1 (`presentation::toText`), canonical project JSON from the codec, migration outputs.
- **Location:** display lists in `modules/presentation/tests/snapshots/<type>/<variant>-<anatomy>-<state>-v<value>-<size>.txt` (section 10.1); codec and migration goldens in `modules/storage/tests/fixtures/` (`codec/`, `migrations/v<N>/`, `validation/<CODE>.json`).
- **May touch:** as unit tests. **Must not:** contain timestamps, pointers or platform-dependent float formatting (`toText` prints coordinates with fixed precision).
- **Example:** `"KnobPainter dynamic list matches snapshot for touched at 0.5, default size"`, tags `[unit][snapshot][presentation]`.
- **Runs:** as unit tests, on all CI jobs; identical output on all three compilers is part of the test.

### 3.6 Golden image
- **Purpose:** prove pixels: every control type in every implemented visual state (REQ-QUAL-008) and whole screens, rendered off-screen through `ui_juce`'s `DrawListRenderer` with JUCE's software renderer (`DESIGN_SYSTEM.md` §15.4).
- **Location:** `tests/golden/` → `tests_golden`; images in `tests/golden/images/` (section 10).
- **May touch:** `ui_juce` rendering classes, presentation models, the built-in theme. **Must not:** create windows or depend on display scale of the machine.
- **Example:** `"Golden: fader vertical touched v0.5 default 2x"`, tags `[golden][fader]`.
- **Runs:** macOS only: locally and on macOS full.

### 3.7 Architecture
- **Purpose:** enforce the dependency matrix and the purity rules AR-1 to AR-10 of `ARCHITECTURE.md` §6.4 (REQ-QUAL-009).
- **Location:** `tests/architecture/` → `tests_architecture`, with violation fixtures in `tests/architecture/fixtures/`.
- **May touch:** the source tree and `ms_module_manifest.txt` (read only).
- **Example:** `"AR-2: no JUCE include in pure modules"`, tags `[architecture][AR-2]`.
- **Runs:** every preset, including Linux GCC and Windows MSVC.

### 3.8 Sanitizers and stress
- **Purpose:** find memory errors, undefined behaviour and data races (REQ-QUAL-010, REQ-ARCH-012). The whole suite runs in `macos-asan` (`MS_SANITIZER=address`: AddressSanitizer + UndefinedBehaviorSanitizer, `-fno-sanitize-recover=all`, so a finding fails the test; `ASAN_OPTIONS=halt_on_error=1:detect_stack_use_after_return=1`) and `macos-tsan` (`MS_SANITIZER=thread`, built at `-O1`, ThreadSanitizer's recommended level: ThreadSanitizer on macOS (AppleClang 21, Homebrew LLVM 22; arm64 and x86_64; `-O1` to `-O3`) was observed to report no race when the racy access is a `memcpy` or `memmove` range, and `-O1` lets the compiler emit small copies as loads and stores, which are reported (at `-O0` an 8-byte struct copy was not). Whether a struct copy becomes a `memcpy` depends on the type and its context: an 8-byte struct was reported, 16- to 64-byte structs assigned into array slots were not, the 16-byte two-field item of the `SpscQueue` stress test was; a test may rely on neither outcome, so section 9 rule 6 applies; `TSAN_OPTIONS=halt_on_error=1:second_deadlock_stack=1`). The `*SAN_OPTIONS` are the `environment` of the test presets, so `ctest --preset` sets them for developers and CI alike. Leak detection is not relied on (not supported by AppleClang's AddressSanitizer on macOS); memory growth is bounded by the soak (section 13.0).
- **Location:** stress tests `modules/<name>/tests/<Subject>StressTests.cpp` in `foundation`, `control_engine`, `routing` and `diagnostics`, label `stress` (section 9).
- **Suppressions:** only for frames inside JUCE or Apple frameworks, in one file under `tools/`, one reason per entry. Our code is never suppressed. With `-fno-sanitize-recover=all` a suppressions file cannot exempt an UndefinedBehaviorSanitizer finding; a finding inside JUCE is handled by switching that check off on `ms_juce` alone (`-fno-sanitize=<check>`, reason in `cmake/MsJuce.cmake`).
- **Runs:** stress tests run in every build; they are meaningful under TSan. CI jobs ASan/UBSan and TSan.

### 3.9 Device scenarios
- **Purpose:** verify what needs real hardware, real transports or a human (REQ-QUAL-011, REQ-DEV-008).
- **Location:** procedures in section 14 (`DT-NN`); results in `docs/device-tests/YYYY-MM-DD-<device>.md`.
- **Runs:** by the owner on the owner's devices at the end of each stage and when a task's acceptance criteria name a scenario. Agents prepare the result file; only the human who ran the scenario fills in results.

### 3.10 Gate procedures
- **Purpose:** measure the Stage 0 assumptions G1–G7; re-run before the MVP release.
- **Location:** procedures in section 13; tools `gate_bench` (`tools/gate_bench/`) and `midi_peer` (`tools/midi_peer/`); results in `docs/gates/Gn-YYYY-MM-DD.md`, outcome copied to the gate outcome log of `ARCHITECTURE.md` §16.0 (REQ-DEV-013).
- **Runs:** manually on the owner's devices. CI only builds the tools.

### 3.11 Static checks
`format_check` (clang-format), clang-tidy with warnings as errors, compiler warnings as errors, the hex-colour lint `colour_literal_check` in `ui_juce` (`ARCHITECTURE.md` §15.3), and the schema check of the example files (section 11.3). They are not tests of behaviour but are conditions of the definition of done in `BACKLOG.md`.

---

## 4. Verification values

`PRD.md` combines values with `+`; a requirement is verified only when the evidence of every listed value exists.

| Value | Meaning | Test kinds | Evidence |
|---|---|---|---|
| `unit` | Automated tests in the owning modules prove the behaviour, including contract, headless integration and snapshot tests where they apply. | 3.1, 3.2, 3.3, 3.5 | Passing CI run; test names tagged with the requirement or its spec rows |
| `unit (architecture test)` | A rule of `tests_architecture` fails the build on violation. | 3.7 | AR rule and its violation fixture |
| `unit (coverage)` | `coverage_gate` passes for every pure module. | section 6 | Coverage job output |
| `unit (sanitizer)` | The suite including stress tests is clean under ASan/UBSan and TSan. | 3.8 | ASan/UBSan and TSan jobs |
| `unit (CI)` | Pure modules build and pass on AppleClang, GCC and MSVC. | 3.1 on three jobs | Linux GCC and Windows MSVC jobs |
| `integration` | Headless integration for flows between pure modules; adapter integration where the requirement involves files on disk or CoreMIDI. | 3.3, 3.4 | Passing CI run |
| `golden` | Golden images (and, for layout and identity rules, image comparisons between modes or sizes) pass. | 3.6 | macOS full job; reviewed image files |
| `device` | A device scenario naming the requirement passed on the owner's devices. | 3.9 | `docs/device-tests/` entry with PASS |
| `inspection` | A named reviewer checks the stated property in code or documents; where a tool can check it (clang-tidy, a lint), the tool is the evidence. | 3.11, review | Review note in the change or release checklist (section 15) |
| `inspection (clang-tidy)` | clang-tidy with the configured checks reports nothing. | 3.11 | macOS full job |
| `gate Gn` | The gate procedure passed, or its fallback is adopted and recorded. | 3.10 | `docs/gates/Gn-YYYY-MM-DD.md` and `ARCHITECTURE.md` §16.0 |

---

## 5. Test-first workflow

Every backlog task names its tests under "Tests first". An agent follows these steps for every task:

1. Read the task, the requirements it cites and the specification rows it names (vectors, validation codes, `UX-*` rules).
2. Write the named tests through public interfaces only: no `friend` test access, no macro tricks to reach private members, no includes of `src/` of another module. A private helper is tested through the public behaviour that uses it.
3. Build and run the tests; confirm each new test fails, and fails for the stated reason (an assertion, not a compile error in unrelated code). A test that passes before the implementation is wrong or redundant and is rewritten.
4. Write the minimum production code that makes the tests pass.
5. Refactor production and test code with all tests green.
6. Run the pre-commit check (section 11.2).
7. If the task changes visuals or file output on purpose, regenerate the affected snapshots or golden images (section 10) and list every changed file in the task report.
8. If the task's acceptance criteria include a device scenario, add its `DT-NN` to the next device-test session file with an empty result and set the task state to `awaiting human` (`BACKLOG.md`).
9. Report: tests added, red output observed in step 3, pre-commit result, coverage of touched modules, changed snapshots and goldens.

**Independence rules.** No test depends on another test or its order (CI runs the tests in random order: `ctest --schedule-random`, §12); no global state survives a test case; time comes from `ManualClock`, scheduling from `ManualScheduler`; no network; no installed MIDI device except in adapter integration (virtual endpoints the test creates) and device scenarios.

**Definition of done.** The single list is `BACKLOG.md`, section "Definition of done". This document supplies the test conditions it relies on: what "seen failing" means (step 3), the coverage thresholds (section 6), the sanitizer builds (section 3.8), the static checks (section 3.11), the CI matrix (section 12) and the rule that changed snapshots and goldens are listed and justified (step 7, section 10.4). Device and gate criteria are recorded only by the person who ran them (sections 13.0, 14).

---

## 6. Coverage policy

| Item | Rule |
|---|---|
| Tool | `xcrun llvm-cov` on macOS (`macos-coverage` sets `MS_COVERAGE=ON`: `-fprofile-instr-generate -fcoverage-mapping`), report merged by `tools/coverage_report.sh` with `xcrun llvm-profdata` (`ARCHITECTURE.md` §15.5). |
| Scope | Each pure module (`foundation`, `midi`, `design`, `model`, `registry`, `layout`, `mapping`, `routing`, `control_engine`, `controls`, `editing`, `storage`, `diagnostics`, `application`, `presentation`), measured over its `src/` and `include/`. |
| Source of the figure | The module's own test executable `ms_<name>_tests` only. Coverage earned by another module's tests does not count, so each module proves itself. `tools/coverage_report.sh` runs that executable itself with a profile of its own (it does not read the profiles the other tests wrote under `LLVM_PROFILE_FILE`). A pure module with no test executable, no profile or no instrumented line under its source roots fails the gate; it never passes for lack of data. |
| Thresholds | Per module: line coverage ≥ 90 %, branch coverage ≥ 80 % (REQ-QUAL-002, REQ-QUAL-003). Aggregate figures are reported but do not replace per-module ones. |
| Enforcement | CTest test `coverage_gate` fails the build when any module is below a threshold (REQ-QUAL-004). |
| Adapters and `app` | `midi_juce`, `platform_apple`, `ui_juce` and the composition layer `app` are measured from their contract, adapter integration and golden tests and reported, not gated. `macos-coverage` builds every macOS module, adapters included (`ARCHITECTURE.md` §15.4); `coverage_gate` enforces the thresholds on the pure modules only and prints adapter coverage without a threshold. Until the first adapter task, the script measures an adapter from its own `ms_<name>_tests` only; adding `tests_integration` and `tests_golden` to that figure belongs to that task. |
| Excluded | `tools/`, test code and `tests/doubles/`. `app` has no `ms_app_tests` (its test is `tests_integration`), so the script lists it as not gated, without figures. |
| Exclusions in code | Only for lines that cannot execute in a test (for example a debug-only assertion handler). Written as a region `// coverage-exclude: <reason>` … `// coverage-exclude-end`, which `tools/coverage_report.sh` removes from the figures; a marker without a reason fails the report. File-level exclusions are listed in the script with a reason per entry. Reviewers reject exclusions used to hide untested logic. |
| Assertions | The branches of an `assert(...)` statement are not counted: its failing side aborts the process and cannot execute in a test (`ARCHITECTURE.md` §11, programming errors). `tools/coverage_report.sh` applies this to every measured file; the line itself still counts for line coverage. Only a literal `assert(` statement is recognised (comments, string and character literals do not count); a project macro that wraps `assert` keeps its branches, so use a plain `assert` or a coverage-exclude region. A statement whose closing parenthesis cannot be found fails the report. |
| Folded branch sides | A branch side that `llvm-cov show` marks `Folded` is not counted: the compiler gave it no counter, so no test can reach it (a constant condition, a template parameter, a defaulted hidden-friend `operator==` or `operator<=>`). `tools/coverage_report.sh` reads the text view for this, because `llvm-cov export` writes such a side as 0. A side folded in one view only, such as one template instantiation, still counts. If the text view shows no branch for a file that has branches, the report fails instead of guessing. |

Run the report:

```
cmake --preset macos-coverage
cmake --build --preset macos-coverage
ctest --preset macos-coverage                 # runs the tests and coverage_gate
tools/coverage_report.sh build/macos-coverage # per-module table and HTML report
```

---

## 7. Test doubles

One double per port, in the owner module's `tests/doubles/` (`ms_<owner>_doubles`, linkable by test targets only; `ARCHITECTURE.md` §5), reused by every test that needs the port. Each double's owner test target instantiates the port's contract suite against it. A double records observable state (bytes sent, files stored, tasks queued); tests assert that state, not call sequences.

| Port | Owner | Double | What the double offers | Contract suite |
|---|---|---|---|---|
| `Clock` | foundation | `ManualClock` | `advance(duration)`, `set(TimePoint)` | `contract.Clock` |
| `Logger` | foundation | `RecordingLogger` | list of (level, message) | `contract.Logger` |
| `EndpointDirectory` | routing | `FakeEndpointDirectory` | scriptable endpoint list, `add`, `remove`, `rename`; fires `endpointsChanged` | `contract.EndpointDirectory` |
| `MidiSender` | routing | `RecordingMidiSender` | per-handle list of sent spans; scriptable `endpointGone`/`failed` | `contract.MidiSender` |
| `MidiReceiver` | routing | `ScriptedMidiReceiver` | `inject(handle, bytes, time)` delivers to the open handler; optional delivery on a test thread for stress tests | `contract.MidiReceiver` |
| `VirtualEndpointHost` | routing | `FakeVirtualEndpointHost` | creates endpoints visible in `FakeEndpointDirectory`; scriptable creation failure; loopback from source to a peer input | `contract.VirtualEndpointHost` |
| `MidiEventSink` | control_engine | `RecordingMidiEventSink` | ordered list of `OutgoingMidi` | `contract.MidiEventSink` |
| `ProjectRepository` | storage | `InMemoryProjectRepository` | map of id → encoded bytes; scriptable save failure | `contract.ProjectRepository` |
| `RuntimeStateStore` | storage | `InMemoryRuntimeStateStore` | map of id → state | `contract.RuntimeStateStore` |
| `SettingsStore` | storage | `InMemorySettingsStore` | one stored value; scriptable load error | `contract.SettingsStore` |
| `AppPaths` | application | `TempDirAppPaths` | fresh temporary directories, removed at destruction | `contract.AppPaths` |
| `Scheduler` | application | `ManualScheduler` | `runMainUntilIdle()`, `runBackgroundUntilIdle()`, timers fired by a `ManualClock` | `contract.Scheduler` |
| `KeepAwake` | application | `FakeKeepAwake` | current state, history of changes | `contract.KeepAwake` |
| `BluetoothMidiUi` | application | `FakeBluetoothMidiUi` | availability flag; completes with a scripted result | `contract.BluetoothMidiUi` |
| `BluetoothPeripheral` | application | `FakeBluetoothPeripheral` | availability flag; scripted completion | `contract.BluetoothPeripheral` |
| `NetworkMidiSession` | application | `FakeNetworkMidiSession` | scriptable state, discovered peers, connect results; fires the listener | `contract.NetworkMidiSession` |
| `FileExchangeUi` | application | `ScriptedFileExchangeUi` | scripted import file or cancellation; captured exports | `contract.FileExchangeUi` |

**Test support that is not a port double.** The counting allocator (`AllocationScope`, `modules/foundation/tests/doubles/CountingAllocator.h`, library `ms_foundation_doubles`) counts allocations and deallocations per thread through a replacement of the global `operator new` and `operator delete`, so a test can assert that a hot path neither allocates nor frees (`const AllocationScope scope; ...; const auto allocations = scope.allocations(); const auto deallocations = scope.deallocations(); REQUIRE(allocations == 0); REQUIRE(deallocations == 0);`; read both into variables first, because the assertion macros, and a reporter under `-s`, allocate inside the scope). The scope counts the calls of `operator new` and `operator delete` made on its own thread (it asserts that it is read there); `malloc` and its relatives, platform allocators and other threads are outside it. Every test executable that links `ms_foundation_doubles` runs on the replacement, because the library's only object file defines `operator new`; the cost is that an over-aligned block is a larger `malloc` block, so AddressSanitizer loses up to the alignment in overflow precision behind it. The test target of every module that depends on `foundation` links the library. `StressConfig.h` in the same library carries `stressIterations` and `stressSeed` for the stress tests of section 9.

Real implementations that show system UI (`JuceFileExchangeUi`, `JuceBluetoothMidiUi`, `AppleBluetoothPeripheral`, `AppleNetworkMidiSession`) run only the non-interactive cases of their suites (cases tagged `[interactive]` are excluded from automated runs); the interactive behaviour is covered by device scenarios.

---

## 8. What to test, per module

Each entry lists the behaviours that must have tests, the kinds used and notable edge cases. Specification rows are referenced, not copied.

### 8.1 `foundation`
- **Behaviours:** `Result` (`map`, `andThen`, `Result<void>`, `[[nodiscard]]` compile check); `Error` and `ValidationIssue` fields; `Id<Tag>` distinct types; geometry (`Rect` containment, intersection, union, inset); `clamp01`; `Signal`/`Connection` disconnect on destruction; `SnapshotSlot` publish/acquire/collect; `SpscQueue` FIFO, capacity, overflow drops newest and counts.
- **Kinds:** unit, contract (`Clock`, `Logger`), stress.
- **Edge cases:** `SpscQueue` wrap-around at capacity; `collect` with a reader holding a retired snapshot; `clamp01` of NaN (defined result asserted); `is_always_lock_free` for every atomic type used (`MIDI_SPEC.md` §15.2).

### 8.2 `midi`
- **Behaviours:** `MidiEvent` factories reject every invariant violation of `MIDI_SPEC.md` §3; encoder byte output for every kind (`ENC-` family), never running status, the release velocity of a note off written unchanged; decoder state machine rules D1–D11 (`DEC-` family) including split input; `Cc14Assembler` and `ParameterNumberAssembler` (`ASM-` family); SysEx templates; constants equal `MIDI_SPEC.md` §15.3.
- **Kinds:** unit, table-driven; round-trip property (every encodable event decodes to itself).
- **Edge cases:** real-time bytes inside SysEx and inside a channel message; SysEx longer than `kSysExMaxBytes`; velocity-0 note on; RPN null; no allocation in encode/decode (asserted by a counting allocator in the test binary).

### 8.3 `design`
- **Behaviours:** every token of `DESIGN_SYSTEM.md` §4–§9 against copied tables; `resolveTheme` overrides and unknown-token warnings; `deriveSlotColours` regenerates the §5.2 table; `contrastRatio` recomputes every §5.4 guarantee (REQ-UX-004); `Rgba` parse/format.
- **Kinds:** unit.
- **Edge cases:** malformed hex; alpha handling in contrast; override of a token that does not exist.

### 8.4 `model`
- **Behaviours:** every registry-independent invariant has a passing and a failing construction test asserting code and JSON Pointer path (`DATA_MODEL.md` §11.2 codes with stage 2a); several violations in one document are all reported; with-copies leave the original unchanged and share untouched parts (pointer equality); `Binding::valueKind()`; warnings `W_THEME_UNKNOWN_TOKEN`, `W_PAGE_LAYOUT_MISSING`, `W_CONTROL_UNPLACED` returned beside a successful value.
- **Kinds:** unit.
- **Edge cases:** nesting depth exactly 8 and 9; 1000 and 1001 controls on a page; duplicate id across pages; placement exactly on the canvas edge; issue count capped at 100; a curve id is a validated string, not an enumeration (registration is checked in `registry`).

### 8.5 `registry`
- **Behaviours:** registration, duplicate-id rejection, lookup; `effectiveProperty`, `isPersistent`; `validate` owns every per-type rule (`DATA_MODEL.md` §11.1 stage 2b) and has one fixture per code that §11.2 assigns to stage 2b, asserting code and path: `E_TYPE_NOT_SUPPORTED` (a type the format defines but the build does not register, and an unknown type name), `E_UNKNOWN_KEY`, `E_TYPE`, `E_ENUM` (including an unregistered curve id), `E_RANGE`, `E_PATTERN`, `E_LENGTH` for `props` and `style`, `E_PROP_CONSTRAINT`, `E_SOURCE_UNKNOWN`, `E_DIRECTION_INVALID`, `E_MESSAGE_INCOMPATIBLE`, `E_RELATIVE_INVALID`, `E_PRESET_SOURCE`, `E_PRESET_VALUE`, `W_PLACEMENT_BELOW_MINIMUM`.
- **Kinds:** unit; `SchemaMatchesRegistry` is an integration test in `tests/integration/` (section 3.4). The registry's doubles library `ms_registry_doubles` provides `fixtureControlTypeRegistry()` for the tests of `storage` and other modules that must not link `controls`; its own tests assert that it validates.
- **Edge cases:** a misspelt `props` key and a key of a later release give the same `E_UNKNOWN_KEY`; `bindings` on a type without value channels and `children` on a non-container (`E_UNKNOWN_KEY` at `…/bindings`, `…/children`); `W_PLACEMENT_BELOW_MINIMUM` at exactly the minimum; button `value` persistence by `behavior`.

### 8.6 `layout`
- **Behaviours:** `resolvePage` with `ContainFit` (aspect ratio preserved, letterbox centred) and `StretchFit` (full coverage); `selectVariant` by device class and orientation (V1); `snapToGrid`, `align`, `distribute` tables; `hitTest` topmost order with groups and non-interactive controls (`UI_UX_SPEC.md` hit-testing section, `UX-HIT-*`).
- **Kinds:** unit, property-style over generated viewports.
- **Edge cases:** viewport smaller than the canvas; zero-area viewport; distribute with fewer than three controls; child placement relative to its group.

### 8.7 `mapping`
- **Behaviours:** `compile` of both `docs/examples/` files; dense channel index and `BindingIndex`; outgoing and incoming tables; `cc14Pairs()` (V1); `generation` increases with every compile; each control's `TransformChain` from its `props` (curve, steps, invert; there is no per-binding transform) followed by the binding's range and resolution; value pipeline in both directions (`VAL-` family), a `note` binding building every note off with release velocity 64 (`MIDI_SPEC.md` §4.1 rule 3, §8.2), including the round-trip property of `MIDI_SPEC.md` §6.2; `CurveRegistry` and `registerBuiltinCurves` (curves V1); relative encodings and accumulator (`REL-` family, V1); `LearnDetector` state machine and qualification (`LRN-` family) driven by `ManualClock`, writing `inputPort`/`outputPort` only in a V1 build.
- **Kinds:** unit, property.
- **Edge cases:** `min = max` ranges; reversed ranges; event messages bypassing range; `sysex` bindings are send-only (received SysEx reaches the monitor only); learn timeout and settle windows at exactly the boundary.

### 8.8 `routing`
- **Behaviours:** `PortMap` building; `Router::reconcile` matching by identifier, then unique name (`RT-` family); status transitions `Unmapped`/`Connected`/`Missing`/`Failed`; `InputPipeline` decode and source tagging with port masks; unresolved-port drop without queueing (`MIDI_SPEC.md` §12.4); own virtual ports never opened as a self-loop (§12.2); `Router` allocates the `InputPipeline` before `MidiReceiver::open`; `Cc14Declarations` replaced by `Router::setCc14Declarations` and read by the pipeline through routing's `SnapshotSlot` (V1; `ASM-` 14-bit rows); handle closed before an endpoint is reported gone.
- **Kinds:** unit with `FakeEndpointDirectory`, `ScriptedMidiReceiver`, `RecordingMidiSender`; contract suites for its four ports; stress (section 9).
- **Edge cases:** two endpoints with the same name; endpoint renamed while open; endpoint mapped to several logical ports opened once; reconnect during an inbound burst.

### 8.9 `control_engine`
- **Behaviours:** gesture → `OutgoingMidi` with a `RecordingMidiEventSink`; one message per binding (REQ-MAP-006); dedup (REQ-MAP-008); feedback rules of `MIDI_SPEC.md` §9 (`FB-` family): no send-back, touch priority with dropped values discarded, no forwarding, late echoes applied in order; rate limiting (`RL-` family, V1); preset recall as gestures that skips touched channels (FB-12, V1); wheel input does not set the touched flag; `BehaviorContext::doubleTap` set on the second down within the double-tap window (the engine keeps the last tap per control); `KeyEvent` routed to `ControlBehavior::onKey` without setting the touched flag (V1); `applyIncoming` returns the first matched binding for the monitor entry; `pullFrame` delivers each changed channel once per frame (REQ-ARCH-013); `cancelAllPointers` outputs; `lastRaw` reset on connect; counters for drops.
- **Kinds:** unit, stress.
- **Touch versus inbound race** (`ARCHITECTURE.md` threading section, `MIDI_SPEC.md` §9, FB-11): (a) deterministic unit test: touch a control at gesture value g, write an inbound value straight into the `ValueStore` to simulate an inbound event already past its touched check, call `pullFrame`; assert the stored value is g, nothing was sent and the frame's changes report g. (b) ThreadSanitizer stress test (section 9).
- **Edge cases:** an inbound value equal to the next gesture value (FB-08); multi-channel control touched on one axis; snapshot publication while an inbound event is applied; `kReleaseHold` is not implemented unless G7 fails (a test asserts the MVP behaviour of §9.3).

### 8.10 `controls`
- **Behaviours:** per type: definition invariants (channels, descriptors, sizes, capabilities); behaviour gesture tables (`CTL-` family): absolute and relative touch, sensitivity, fine adjustment, momentary/toggle/trigger, drum pad note on/off with note off regardless of range (CTL-10, CTL-11), `onKey` behaviour per type (V1), multi-pointer rules of `UI_UX_SPEC.md` multitouch section (`UX-TOUCH-*`) and control interaction reference (`UX-CTL-*`); `ControlBehavior` contract over every registered behaviour (stateless, outputs only declared channels).
- **Kinds:** unit.
- **Edge cases:** a second touch on a held continuous control is ignored; last-up semantics on buttons with several touches; trigger pulse end with `ManualClock`; cancel during a drag.

### 8.11 `editing`
- **Behaviours:** every command: resulting document, invariants kept, failure leaves history unchanged; `DocumentHistory` depth ≥ 100 (REQ-EDIT-014), coalescing by `CoalesceKey`, redo invalidation; `Selection` (add, marquee, select all); clipboard with id remapping across pages and projects (REQ-EDIT-010); grouping and alignment (V1); editing rules of `UI_UX_SPEC.md` editing sections (`UX-EDIT-*`, `UX-SEL-*`, `UX-SNAP-*`, `UX-GRP-*`, `UX-PAGE-*`).
- **Kinds:** unit.
- **Edge cases:** paste producing a placement out of bounds; deleting a group with nested children; undo across a page deletion; the 101st undo step drops the oldest.

### 8.12 `storage`
- **Fixture registry:** `storage` tests cannot link `controls`. They use `fixtureControlTypeRegistry()` from `ms_registry_doubles` (`modules/registry/tests/doubles/`): a small `ControlTypeRegistry` with a few fixture types (one continuous single-channel type, one binary type, one container type) and full descriptors. Every fixture file under `modules/storage/tests/fixtures/` uses only these types. The byte-identity round trip of the two example files needs the real types and is an integration test in `tests/integration/` (section 3.4).
- **Behaviours:** `encode(decode(f)) == f` byte for byte for canonical fixture files and `decode(encode(p)) == p` for generated projects, all with the fixture registry; stage 0 and the type-independent stage 1 only (`DATA_MODEL.md` §11.1): one fixture per code that §11.2 assigns to stages 0 and 1, including `E_UNKNOWN_KEY` for a `style` key outside the closed set of `model::Style`; `storage` has no table of control types and never judges `props` content (a test loads a file with an unknown type and arbitrary `props` and expects only the stage-2b issues from `registry`); end-to-end fixtures showing that model and registry issues surface with their paths (REQ-DATA-026); `E_MESSAGE_NOT_SUPPORTED` and `E_FEATURE_NOT_SUPPORTED` (binding fields `outputPort`, `inputPort`, `relative`, `maxRate`) for V1 content in an MVP build; every refusal is an `Error` of category `validation` carrying the `E_*` issues, a newer file the single issue `E_VERSION_NEWER`, file untouched (REQ-DATA-023); warnings do not block loading; one fixture per migration and the chain from the oldest version, through `ProjectCodec` (public API), with `.bak` copy (REQ-DATA-022); runtime state file rules (discard on any problem, clamping); settings file round trip, migration and invalid-file rename; atomic writes (interrupted write leaves the old file intact, REQ-DATA-015); contract suites for its three ports against the file implementations.
- **Kinds:** unit, snapshot, contract; atomic-write crash simulation in adapter integration.
- **Edge cases:** BOM accepted on read; duplicate keys; 16 MiB + 1 byte; `7.0` in an integer field; issue cap at 100; nlohmann exceptions never escape (fuzz-style table of truncated inputs).

### 8.13 `diagnostics`
- **Behaviours:** `MidiMonitor` per-producer order, bounded rings, drop counters, merge by time; real-time filter flag; `MonitorEntry` trivially copyable, carrying the compiled binding index and `CompiledSurface` generation and no `model` ids; log sinks implement `Logger`; no allocation on `record`.
- **Kinds:** unit, contract (`Logger` for both sinks), stress.
- **Edge cases:** all slots full; merge with equal timestamps (stable by slot index).

### 8.14 `application`
- **Behaviours:** `AppMode` transitions (`UI_UX_SPEC.md` application map, `UX-APP-*`); project lifecycle, a save started no later than 2 s after an edit and before suspend (REQ-DATA-014) with `ManualScheduler`; `Router::setCc14Declarations` called after every compile and port-map change (V1); `InboundDispatcher` and `RouterSink` write binding index and generation into monitor entries; an MVP build shows and maps only `defaults.port`, other declared ports are preserved; runtime state save and restore; port map from `DeviceSettings`, default endpoints for unmapped ports; hot-plug and resume flows (`ARCHITECTURE.md` §8e, §8g); lifecycle table of `MIDI_SPEC.md` §13; `KeepAwake` on in Performance Mode only (REQ-PERF-008); `UserNotice` for every failure path; Performance Mode offers no editing (REQ-PERF-002).
- **Kinds:** headless integration (scenarios through `AppFacade`), contract suites for its seven ports' doubles.
- **Edge cases:** save failure then retry; suspend during a pending save; project closed with a held drum pad (note off sent); virtual port creation failure notice.

### 8.15 `presentation`
- **Behaviours:** every screen model (`LibraryModel`, `EditorCanvasModel`, `InspectorModel`, `BindingEditorModel`, `ConnectionsModel`, `MonitorModel`, `SettingsModel`, `PerformanceSurfaceModel`, `NoticeModel`) asserts the rules of its `UI_UX_SPEC.md` section (REQ-QUAL-007); editor gesture state machine; exit gesture (`UX-PERF-*`, exit protection section) with `ManualClock`; network session join from discovered peers in `ConnectionsModel` (REQ-CONN-003); monitor formatting (`MIDI_SPEC.md` §14.3) and name resolution of binding index and generation once per frame, an entry of an old generation shown without a name; painters: display-list snapshots for every type × variant × anatomy × `ControlVisualState` (idle, touched, feedback only; learn-armed and selected are editor overlays covered by golden images, section 10.2) × value 0/0.5/1 × minimum/default size, and the fade points 1, 0.5, 0 of `pressHighlight` and `padLevel`; `SurfaceAnimator` computes those values and the feedback-tick visibility from `ManualClock` (tested at the start, midpoint and end of each `motion.duration` token); `fineAdjust` shown; dynamic-layer primitive budget R4–R6 per painter (`DESIGN_SYSTEM.md` §2), static-cache key changes only on R3 inputs; user-facing text for every notice code of `UI_UX_SPEC.md` §11.6.
- **Kinds:** unit, snapshot, headless integration over a real `AppFacade`.
- **Edge cases:** controls smaller than the label row; value strings longer than 12 glyphs; exit hold cancelled by leaving the margin; minimum touch target enforced in the editor (REQ-LAYOUT-012).

### 8.16 `midi_juce`
- **Behaviours:** the four routing contract suites against `JuceMidiBackend`; loopback through virtual ports (REQ-QUAL-006): 60 s at 1,000 messages per second, zero loss, zero reordering (REQ-NFR-005, CI duration); virtual endpoint appearance and removal reaches `EndpointListener` on main; `close` returns only after the last callback; bytes passed through unchanged.
- **Kinds:** adapter integration, contract.
- **Edge cases:** SysEx larger than one CoreMIDI packet; endpoint removed while a callback runs.

### 8.17 `platform_apple`
- **Behaviours:** non-interactive contract cases of `contract.NetworkMidiSession` on macOS (enable/disable, state reporting, peer list updates); `contract.BluetoothPeripheral` availability (V1).
- **Kinds:** contract (macOS); device scenarios DT-05 and DT-07 for the rest.

### 8.18 `ui_juce`
- **Behaviours:** golden images (section 10); `DrawListRenderer` maps every `DrawCommand` alternative; `ControlView` repaints only dynamic bounds (R7) and re-renders the static cache only on key change (asserted with a counting renderer); contract suites for `JuceAppPaths`, `JuceScheduler`, `JuceKeepAwake` and the non-interactive cases of `JuceFileExchangeUi` and `JuceBluetoothMidiUi`; Performance Mode window chrome (status bar, home indicator, edge gestures) only on devices (DT-19).
- **Kinds:** golden, contract, adapter integration; `gate_bench` for G2 and G3.

### 8.19 `app`
- **Behaviours:** `CompositionRoot` builds with the macOS backends, opens a project from a temporary directory and shuts down cleanly (adapter integration smoke test); no logic to test otherwise.
- **Kinds:** adapter integration, device scenarios.
- **Plug-in (fast track, ADR-21):** `PluginProcessorTest` (macOS, `tests_integration`, no host: the processor is driven with a `MidiBuffer`, a fake play head and an injected clock) covers: a CC on the host input sets the control; a pointer gesture comes out as a CC in the next block at offset 0; 12 blocks of 2000 samples at 120 BPM drive `live.synced`; no clock while stopped, the host's own F8 passes while stopped and is dropped while playing; no thru; the 30 Hz timer runs the frames only while no editor stamps display refreshes; the state blob round trips project and page, a rejected or pending blob is kept byte for byte, a session whose file was deleted comes back under its old id, a changed file gives one "(AUM)" copy and not one per reload; two processors stay independent, also two on one group folder; the editor keeps the default look and feel untouched; the fallback library seeds the built-ins, a group does not; `UiDeps::hosted` and `libraryShared`. Item visibility of the hosted UI has no harness (screenshots with `MS_DEBUG_HOSTED=1`, FAST_TRACK). `CompositionRootTest` stays green through the `ModeRoot` extraction; `PersistenceTest` has the library-sync hook case.

### 8.20 `midi_host`
- **Behaviours:** `HostMidiBackend`: send→pull bytes and order, the `max` of a pull, a full queue fails and recovers, more than 16 bytes fails (16 is fine), the stale-pull guard (100 ms boundary; backlog note-ons are dropped, everything else is delivered), unknown or closed handles, no endpoints and `open` errors, `pushIncoming` reaches the handler until `close`, `close` waits for a running callback, `Router` over the backend in both directions (`send` reaches `pullOutgoing`, `pushIncoming` reaches `drainInbound`, no echo). `HostClock`: one beat is 24 F8 and one FA, nothing while stopped and FA after a restart, no drift over 20 000 fractional-ppq blocks, FA on a backward and on a forward jump, degenerate blocks (inf, NaN, negative, huge) send nothing and are capped at 96 F8.
- **Kinds:** unit; stress (two threads, 1e6 packets below capacity, in order, 60 s deadline; run under `macos-tsan`).

---

## 9. Concurrency testing

**ThreadSanitizer covers** every test in `macos-tsan`: the stress tests below, headless integration scenarios that inject inbound MIDI from a test thread through `ScriptedMidiReceiver`, and the adapter integration tests in which CoreMIDI delivers on its own thread. A TSan report fails the job.

**Stress tests** (label `stress`):

| Subject | Module | Threads | Invariants asserted after join |
|---|---|---|---|
| `SnapshotSlot` | foundation | 1 publisher/collector (main role), 4 readers | every acquired snapshot is internally consistent (a version stored twice is equal); no snapshot is destroyed while held (destruction counter and ASan); after the final `collect` only the current snapshot is alive |
| `SpscQueue` | foundation | 1 producer, 1 consumer | every consumed element is self-consistent; consumed sequence is the produced sequence minus counted drops, in order |
| `ValueStore` | control_engine | 1 gesture writer (main role), 2 inbound writers | no torn value (every read value is one of the written values); every write sets its dirty bit; a drained dirty bit is reported once; touched flags set by main are never cleared by inbound writers |
| `Engine::applyIncoming` vs gestures and `publish` | control_engine | main role publishes new `CompiledSurface`s and applies gestures; 2 input threads apply inbound events | no data race; counters equal injected minus applied; outgoing events come only from gestures |
| Touch versus inbound race | control_engine | main role applies gestures and calls `pullFrame`; 2 input threads apply inbound events to the same channels | after every `pullFrame` (checked on the main-role thread), each touched channel's stored value equals its last gesture value; nothing is sent by the correction |
| `InputPipeline` with open/close | routing | main opens and closes handles; one input thread per endpoint delivers bytes | no callback after `close` returns; decoder state never shared between endpoints |
| `MidiMonitor` | diagnostics | 4 producer slots, 1 drainer | per-producer order kept; recorded + dropped = produced; merged output ordered by time |

**Rules for deterministic multithreaded tests:**

1. Threads start together through `std::latch` or `std::barrier`; never through sleeps.
2. Work is bounded by iteration counts, never by elapsed time. The count has a default that keeps the test under 2 s in `macos-debug` and can be raised locally through the environment variable `MS_STRESS_ITERATIONS`.
3. Assertions run after `join`, on recorded results; worker threads only record (preallocated buffers, no Catch2 macros on worker threads).
4. Inputs are seeded; the seed is printed and settable (`MS_STRESS_SEED`) so a failure can be replayed.
5. Single-threaded interleavings of the same rules (touch priority, publish during apply) have their own deterministic unit tests; stress tests add race detection, not rule coverage.
6. A stress test whose shared payload is copied as a block asserts a torn-copy invariant after `join` (the payload checks itself), because ThreadSanitizer on macOS does not report races through `memcpy`.
7. A stress test that fails intermittently is a bug, never a retry candidate. CI does not retry tests.

---

## 10. Golden and snapshot management

### 10.1 Files

| Kind | Location | Format |
|---|---|---|
| Display-list snapshots | `modules/presentation/tests/snapshots/<type>/<variant>-<anatomy>-<state>[-<animation>]-v<value>-<size>.txt` | `presentation::toText` output, fixed precision. `<anatomy>` is the value of the property named by `ControlPainter::anatomyProperty` (fader `vertical`/`horizontal`, button `momentary`/`toggle`/`trigger`), `default` for types without one. `<state>` is `idle`, `touched` or `feedback`. `<animation>` names a fade point: `press1`, `press0.5`, `press0` for `pressHighlight` and `pad1`, `pad0.5`, `pad0` for `padLevel` (button and drum pad only), set directly in `DynamicPaintInput` as `SurfaceAnimator` would compute it. |
| Codec goldens | `modules/storage/tests/fixtures/codec/` | canonical `.midisurface` files (`DATA_MODEL.md` §3.8) |
| Migration fixtures | `modules/storage/tests/fixtures/migrations/v<N>/` | input of version N, expected current-version output |
| Validation fixtures | `modules/storage/tests/fixtures/validation/<CODE>.json` | one minimal file per code, expected issues (code, path) in a sibling `<CODE>.expected.txt` |
| Control golden images | `tests/golden/images/controls/<type>/<variant>-<anatomy>/<state>-v<value>-<size>-<scale>x.png` | 8-bit RGBA PNG; `<state>` adds `learnArmed` and `selected` to the three painter states |
| Screen golden images | `tests/golden/images/screens/<screen>-<form>-<orientation>.png` | 8-bit RGBA PNG |
| Golden manifest | `tests/golden/images/manifest.txt` | macOS version, JUCE tag, resolved UI typeface, date of last regeneration |

### 10.2 Golden image matrix

Per `DESIGN_SYSTEM.md` §15.4: every control type of the release × each variant × states idle, touched, updating from MIDI feedback, learn-armed, selected × values 0, 0.5, 1 × minimum and default size × scale 1x and 2x. The disabled state is reserved and not part of the matrix (`DESIGN_SYSTEM.md` §11.0). Overlay states render the control's layers and then the `EditorOverlay` output into the same off-screen image. For `label` the matrix also covers every text size, weight and alignment the descriptors allow (REQ-CFG-025), at default size and 2x.

Computed checks on the same renders, without stored files:

- **Greyscale distinctness** (`DESIGN_SYSTEM.md` §14.2): each image is converted to greyscale (Rec. 709 luminance); two states of the same type, variant, value and size whose greyscale images are equal fail.
- **WYSIWYG** (REQ-EDIT-020, REQ-ARCH-015): for each example project page, the Performance Mode render and the Edit Mode render at 100 % zoom with the overlay switched off are pixel-identical inside the surface.
- **Value visible in every state** (REQ-UX-007): images at values 0 and 1 differ for every state of every value-carrying type.

Screens: Project Library, Edit Mode with inspector, binding editor, Connections, MIDI Monitor, Settings, Performance Mode; each for iPad regular width in landscape and portrait, and a Mac window at 1280 × 800; V1 adds iPhone compact width. Screens use the two example projects and fixed fake data (endpoint names, monitor entries, clock).

### 10.3 Tolerance

A pixel matches when every channel differs by at most 2 of 255. An image passes when its size is equal and at most 0.1 % of its pixels do not match. On failure the test writes `actual`, `expected` and a `diff` image (mismatches in magenta) under `build/<preset>/golden-failures/`. Display-list and JSON snapshots have no tolerance: they compare exactly.

Text in golden images uses the system UI typeface (`DESIGN_SYSTEM.md` §6.1), whose outlines can change between macOS versions. The macOS full CI job is authoritative. When the local macOS version differs from the manifest, `tests_golden` reports mismatches as warnings and passes; CI still fails.

### 10.4 Updating and review

1. Snapshots and goldens are regenerated only by running the tests with `MS_UPDATE_GOLDENS=1` (writes all mismatching files), never by hand.
2. An update is allowed only in a change whose task intends a visual or format change; the task report lists every changed file and why.
3. Text snapshots are reviewed as diffs. Golden images are reviewed visually (actual, expected, diff) by the owner; before MVP UI work the owner reviews the full control matrix once (`DESIGN_SYSTEM.md` §16, question 1).
4. Regeneration after a macOS or JUCE update is its own change, with the manifest updated and no other code change.
5. A test may never be made to pass by updating its golden in the same change that introduced an unexplained mismatch.

---

## 11. Commands

Exact preset names, labels and commands are fixed in Stage 0 (gate G1) and must match `ARCHITECTURE.md` §15.4; `AGENTS.md` records the final forms. Build directories are `build/<preset>`.

### 11.1 Per test kind

| Kind | Command (after `cmake --preset <p>` and `cmake --build --preset <p>`) |
|---|---|
| All tests (REQ-QUAL-022) | `ctest --preset macos-debug` |
| Unit | `ctest --preset macos-debug -L unit` |
| Contract | `ctest --preset macos-debug -L contract` |
| Headless integration | `ctest --preset macos-debug -L integration -LE adapter` |
| Adapter integration | `ctest --preset macos-debug -L adapter` |
| Snapshot | `ctest --preset macos-debug -L snapshot` |
| Golden image | `ctest --preset macos-debug -L golden` |
| Architecture | `ctest --preset macos-debug -L architecture` |
| One module | `ctest --preset macos-debug -R '^<module>\.'` |
| ASan/UBSan | `ctest --preset macos-asan` |
| ThreadSanitizer | `ctest --preset macos-tsan` (stress only: `-L stress`) |
| Coverage | section 6 |
| Pure modules only, as on Linux/Windows | `ctest --preset core-linux-gcc` / `core-windows-msvc` (CI) |
| iOS simulator build | `cmake --preset ios-sim` then `cmake --build --preset ios-sim -- -sdk iphonesimulator` |
| Tools | `cmake --build --preset macos-release --target gate_bench midi_peer` |

### 11.2 Pre-commit check

Run from the repository root on the Mac; all must succeed:

```
for p in macos-debug macos-asan macos-tsan macos-coverage; do
  cmake --preset "$p" && cmake --build --preset "$p" && ctest --preset "$p" || exit 1
done
cmake --preset ios-sim && cmake --build --preset ios-sim -- -sdk iphonesimulator
```

During the fast track (`docs/FAST_TRACK.md`) the pre-commit check is the `macos-debug` build and `ctest` without the `cmake.*` tests; the full check runs once at the end of the day.

`macos-debug` includes clang-tidy, `format_check`, the architecture test and golden tests; `macos-coverage` includes `coverage_gate`. GCC and MSVC builds run in CI only; a change is not mergeable until they are green. Changes to `docs/schema/` or `docs/examples/` also run the schema check (11.3).

### 11.3 Schema check of the example files

Documentation check and CI step (`DATA_MODEL.md` §13.2). `ajv-cli` 5.0.0 chooses its parser by file extension and cannot read `.midisurface`, so the examples are copied to `.json` first:

```
tmp=$(mktemp -d)
for f in docs/examples/*.midisurface; do cp "$f" "$tmp/$(basename "$f" .midisurface).json"; done
npx --yes ajv-cli@5.0.0 validate --spec=draft2020 -s docs/schema/project.schema.json -d "$tmp/*.json"
```

It needs Node.js; the first run downloads `ajv-cli`. It is not part of the build. The application validates with its own code in `storage` (no JSON Schema library, REQ-DEV-007), tested against the same example files and against one fixture per code of `DATA_MODEL.md` §11.2 in the module that owns its stage (sections 8.4, 8.5, 8.12).

---

## 12. Continuous integration

GitHub Actions, using the same presets as local commands. A change is mergeable only when every job is green on macOS, Ubuntu and Windows (REQ-QUAL-012).

| Job | Runner | Preset | Runs | Blocks merge |
|---|---|---|---|---|
| macOS full | macOS | `macos-debug` | build of everything with clang-tidy; all unit, smoke, contract, stress, headless and adapter integration, snapshot, golden and architecture tests | yes |
| Format | macOS | — | `format_check` with `clang-format` from Homebrew `llvm@22` | yes |
| macOS ASan/UBSan | macOS | `macos-asan` | all tests | yes |
| macOS TSan | macOS | `macos-tsan` | all tests | yes |
| macOS coverage | macOS | `macos-coverage` | all macOS modules and tests, `coverage_gate` (thresholds on pure modules, adapter figures printed), report as artifact | yes |
| iOS simulator | macOS | `ios-sim` | build of the app | yes |
| Linux GCC | Ubuntu | `core-linux-gcc` | pure modules, their tests, architecture test | yes |
| Windows MSVC | Windows | `core-windows-msvc` | pure modules, their tests, architecture test | yes |
| Tools | macOS | `macos-release` | build `gate_bench` and `midi_peer` (no gate run) | yes |
| Schema check | Ubuntu | — | validates `docs/examples/*.midisurface` against `docs/schema/project.schema.json` with `npx --yes ajv-cli@5.0.0` (section 11.3) | yes |

Catch2 runs with `--rng-seed <run number>`; failures print the seed. The workflow configures with `-DMS_TEST_SEED=<run number>` (ARCHITECTURE.md §15.4), which passes the seed to every test executable; it feeds Catch2's generators and `Catch::rngSeed()`. `catch_discover_tests` runs each test case as its own CTest test and already passes `--order decl`; Catch2 rejects a second `--order`, so test order comes from `ctest --schedule-random`. ctest has no order seed: an order-dependent failure is reproduced from the logged order. CI never retries a failed test. Adapter integration needs a working CoreMIDI server on the hosted macOS runner; if Stage 0 finds it missing, the adapter tests run in the local pre-commit check only, the CI job marks them skipped, and the decision is recorded in `ARCHITECTURE.md` §16.0 under G1. `ios-device` builds, gate runs and device scenarios are local (REQ-DEV-004).

---

## 13. Gate procedures

### 13.0 Common definitions

**Tools.** `gate_bench` is the device-side application for gates G2 to G5 and G7, a GUI application composed from the real modules and adapters with the `CompositionRoot` wiring. Scenarios: `render` (synthetic surface of 64 knobs, 16 meters and 8 XY pads, frame and latency instrumentation; G2, G3, DT-14, DT-15), `echo` (every received message is sent back unchanged on the same logical port; G4, G5) and `feedback` (one fader and one knob bound `inout` to CC 7 and CC 8 on channel 1, instrumented value log; G7). It writes its logs as CSV into `AppPaths::logsDirectory()`, retrievable from an iPad through the Files app. `midi_peer` is a command-line tool on the Mac with modes `list`, `send` (N messages per second for a duration), `receive` (verify a sequence), `echo` (optional fixed delay) and `roundtrip` (send, receive the echo, measure round-trip time, loss and reordering); it can create its own virtual source and destination. Sequences are Control Change messages on channel 16 whose controller and value encode a counter modulo 16,384. Exact flag names are fixed by the tools' backlog tasks; these behaviours are binding.

**Thresholds** (plan gate table, `PRD.md` §7.15):

| Quantity | Value |
|---|---|
| G2 load | 64 knobs, 16 meters, 8 XY pads, 1,000 incoming messages per second, five simultaneous moving touches |
| Frame budget | the measured display refresh period: 16.7 ms at 60 Hz, 8.3 ms at 120 Hz |
| Touch-to-send | p99 < 4 ms under G2 load (REQ-NFR-002) |
| Main-thread stall | none over 8 ms under G2 load |
| Reconnect and resume | ≤ 3 s, no restart (REQ-NFR-003, REQ-NFR-004) |
| Soak duration (REQ-NFR-005, REQ-NFR-006) | 30 minutes on devices and in gate runs; 60 seconds for the automated loopback in CI |
| Memory bound (REQ-NFR-006) | resident memory grows by no more than 10 MB between minute 5 and the end of the soak |

**Result files.** One file per run: `docs/gates/Gn-YYYY-MM-DD.md` (a second run on the same day appends `-2`). Raw logs are attached under `docs/gates/data/Gn-YYYY-MM-DD/`. After the run the verdict is copied into the gate outcome log of `ARCHITECTURE.md` §16.0 and the ADR status (REQ-DEV-013). Agents prepare the file from the template; the human who ran the gate fills in measurements and verdict.

**Common result-log template:**

```
# Gn — <gate title> — YYYY-MM-DD

| Field | Value |
|---|---|
| Gate | Gn (TESTING.md §13.n) |
| Run by | |
| Commit | |
| Preset and configuration | |
| JUCE tag, Xcode version | |
| Devices (model, OS version, refresh rate) | |
| Peer (Mac model, macOS version) | |
| Apple account (free/paid), profile expiry | |

## Measurements
<gate-specific table, see the gate's section>

## Raw data
<paths under docs/gates/data/Gn-YYYY-MM-DD/>

## Verdict
PASS | FAIL | FALLBACK ADOPTED: <fallback>

## Notes and deviations from the procedure
```

The gate-specific tables below replace the "Measurements" placeholder.

### 13.1 G1 — Build from the command line

- **Objective:** the app builds and runs from the command line for macOS, the iOS simulator and the owner's iPad on a free account (REQ-DEV-002, REQ-DEV-003); pure modules build on GCC and MSVC from Stage 0 (REQ-QUAL-012).
- **Setup:** clean clone; full Xcode 26 (the iOS presets need `xcodebuild` and the iOS SDK; without it only the macOS presets and the core-only presets can be built and tested); `python3` (command-line tools; read by `tools/coverage_report.sh`); from Homebrew: CMake ≥ 3.25, Ninja and `llvm@22` (`clang-tidy` and `clang-format`; the Xcode command-line tools ship no `clang-tidy`, and one source keeps formatting identical locally and in CI); `llvm-cov` and `llvm-profdata` from the Xcode toolchain through `xcrun`, because they must match AppleClang; iPad registered under the free personal team; the team id in the environment variable `MS_DEVELOPMENT_TEAM`, read by the committed `ios-device` preset (all nine presets are committed, `ARCHITECTURE.md` §15.4).
- **Steps:**
  1. `git submodule update --init` (no other download).
  2. Configure, build and test `macos-debug`; build `macos-release`.
  3. Build `ios-sim`; install and launch on a simulator with `xcrun simctl`.
  4. Build `ios-device`; install with `xcrun devicectl device install app`; trust the developer profile on the iPad once; launch.
  5. Confirm the Linux GCC and Windows MSVC CI jobs pass on the same commit.
  6. Record every command in `AGENTS.md` and the dependency tags in `ARCHITECTURE.md` (ADR-07).
- **Data recorded:** each command, exit status, duration, tool versions, manual steps needed.
- **Pass rule:** every step succeeds from a clean clone without the Xcode GUI, except the one-time profile trust on the device.
- **Fallback:** adjust the build procedure (for example a generated Xcode project for the device build only); if signing is impossible on a free account, move to the paid account earlier.
- **Measurements table:** `| Step | Command | Result | Duration | Manual action |`.

### 13.2 G2 — Rendering performance

- **Objective:** frames stay within budget under G2 load on the owner's iPad (REQ-NFR-001, ADR-01, ADR-12, ADR-19). Measured first, directly after G1.
- **Setup:** `gate_bench` `render` built with `ios-device` in release configuration; iPad charged, Low Power Mode off, brightness fixed; Mac running `midi_peer send` at 1,000 messages per second into the iPad over any transport that works on the day (network session or USB); the run record names it, and `midi_peer`'s rate and loss counters together with `gate_bench`'s received-message count from the same run prove the load was delivered. The incoming messages target the meters and half of the knobs.
- **Steps:**
  1. Launch, wait 10 s, start recording.
  2. Move five fingers continuously on five different controls (three knobs, two XY pads) for 60 s.
  3. Repeat three times; then once in portrait.
  4. Repeat one run with the Metal layer macro toggled (`PLATFORM_SUPPORT.md` §10 item 3) and record both.
- **Data recorded:** per display refresh: refresh timestamp from the display link, whether a new frame was presented, main-thread work for the tick including paint (start/end from `Clock`); measured refresh period; dynamic-layer paint time per control (`DESIGN_SYSTEM.md` R13); incoming message count.
- **Pass rule:** in every run, (a) at least 99 % of refresh intervals present a new frame (a frame is missed when the interval between presented frames exceeds 1.5 × the refresh period), and (b) the 99th percentile of main-thread work per frame is within the refresh period. Interpretation: display-refresh timestamps are quantised to the refresh period, so "within 16.7 ms" is evaluated as "no missed refresh" plus a work-time check.
- **Fallback:** in order, each only after the previous fails: (1) optimise caching and the Metal layer; (2) GPU-backed `DrawListRenderer` inside `ui_juce`; (3) native Swift UI over the same core (`ARCHITECTURE.md` §14.6). The minimum OS (ADR-19) is set from these results.
- **Measurements table:** `| Run | Orientation | Refresh period | Frames | Missed % | p50/p99/max work (ms) | p99 control paint (ms) | Load source |`.

### 13.3 G3 — Touch-to-send latency

- **Objective:** p99 touch-to-send under 4 ms under G2 load; no main-thread stall over 8 ms (REQ-NFR-002, ADR-08).
- **Setup:** as G2, same runs.
- **Steps:** recorded during the G2 runs; plus one 60 s run where only one finger moves one knob, as a baseline.
- **Data recorded:** for every outgoing message, start = `PointerEvent` timestamp taken with `Clock` when `ControlView` receives the touch from JUCE (carried as `OutgoingMidi.cause`); end = `Clock` time when the `MidiEventSink::send` call to `RouterSink` returns (encode and `MidiSender::send` to CoreMIDI included). `gate_bench` wraps the sink with a timing decorator; production code is unchanged. Main-thread stalls: duration of every message-loop callback (touch handling, VBlank tick, paint, timers). Time from the digitiser to the app is outside the app and not measured.
- **Pass rule:** p99 latency < 4 ms in every G2 run and the longest main-thread callback ≤ 8 ms.
- **Fallback:** sender thread fed by an SPSC queue and per-frame coalescing of feedback (ADR-08).
- **Measurements table:** `| Run | Messages | p50/p99/max latency (ms) | Callbacks > 8 ms | Longest callback (ms) |`.

### 13.4 G4 — Transports in both directions

- **Objective:** every MVP transport works in both directions on the owner's devices (REQ-CONN-002 to REQ-CONN-007), and the virtual-port loopback loses and reorders nothing at 1,000 messages per second for 30 minutes (REQ-NFR-005).
- **Setup:** `gate_bench` `echo` on the iPad (and on the Mac for Mac-local transports); `midi_peer` on the Mac; the owner's USB MIDI device; USB cable for IDAM; same Wi-Fi network; Mac Bluetooth on.
- **Steps:** for each row below: map the logical port to the endpoint, run `midi_peer roundtrip` with 1,000 messages at 100 messages per second, then `midi_peer send`/`receive` one direction at a time. For the USB device, which cannot echo, send from the device's controls into the app (monitor shows them) and from the app's surface to the device (device reacts or shows input).

| Transport | Devices | Peer |
|---|---|---|
| USB | iPad, Mac | owner's USB MIDI device |
| IDAM | iPad ↔ Mac | `midi_peer` on the IDAM endpoint |
| Network session | iPad ↔ Mac | `midi_peer` on the Mac's network session endpoint; the iPad joins from the app |
| BLE central (MVP) | iPad as central, Mac advertising | `midi_peer` on the Mac's Bluetooth endpoint |
| BLE peripheral (V1) | iPad as peripheral, Mac connects | as above |
| Virtual ports | Mac: app ↔ `midi_peer`; iPad: app ↔ another CoreMIDI app | — |
| Virtual-port soak | Mac | `midi_peer roundtrip` at 1,000 messages per second for 30 minutes |

- **Data recorded:** per transport and direction: sent, received, lost, reordered, round-trip p50/p99/max; plist keys or permissions prompted; user steps outside the app.
- **Pass rule:** per transport, both directions deliver every message in order; the soak has zero loss and zero reordering.
- **Fallback:** the failing transport is listed as limited in `PLATFORM_SUPPORT.md` before the release ships (REQ-CONN-009).
- **Measurements table:** `| Transport | Device | Direction | Sent | Received | Lost | Reordered | RTT p50/p99/max (ms) | Notes |`.

### 13.5 G5 — Reconnection and resume

- **Objective:** sending and receiving resume within 3 s of an endpoint reappearing and of resume, without restart (REQ-NFR-003, REQ-NFR-004, REQ-CONN-016).
- **Setup:** `gate_bench` `echo` (diagnostic log of `EndpointListener` calls, port status transitions and first message per direction, with `Clock` times); `midi_peer roundtrip` at 10 messages per second running throughout.
- **Steps (10 repetitions each):**
  1. Unplug the USB MIDI device from the iPad for 5 s, replug (the owner turns a device control continuously; the app surface is moved to send).
  2. Same on the Mac.
  3. Unplug and replug the IDAM cable.
  4. Disable Wi-Fi on the iPad for 10 s (network session), re-enable.
  5. Turn Bluetooth off on the Mac for 10 s, on again.
  6. Quit and restart `midi_peer`'s virtual port on the Mac.
  7. Put the app in the background for 10 s and for 5 minutes; return.
  8. Lock the iPad for 1 minute and for 10 minutes; unlock.
- **Data recorded:** time of the first `endpointsChanged` whose list contains the endpoint (or of `AppFacade::resume`), time of `Connected`, time of the first message received and of the first message sent on the port; whether the identifier changed (RISK-10); messages lost during the outage (informational).
- **Pass rule:** every repetition reaches first message in both directions within 3 s of the reference time, without restarting the app. A repetition in which the app never notices the endpoint within 10 s fails.
- **Fallback:** a manual "reconnect now" action calling `Router::refresh()` (`MIDI_SPEC.md` §12.5), and closing and reopening all ports on resume (`ARCHITECTURE.md` §8g).
- **Measurements table:** `| Case | Repetition | Reference event | t Connected (ms) | t first in (ms) | t first out (ms) | Identifier changed | Pass |`.

### 13.6 G6 — Free Apple account limits

- **Objective:** find which features work on a free account (REQ-DEV-005; `PLATFORM_SUPPORT.md` §7, §10 items 9, 15).
- **Setup:** iPad (and iPhone for V1) provisioned with the free personal team; app built with `ios-device`.
- **Steps:**
  1. Install; record the profile expiry date.
  2. Virtual ports: confirm the app's source and destination appear in another CoreMIDI app (needs the audio background mode).
  3. BLE central: open the pairing dialogue; confirm the Bluetooth permission prompt and pairing with the Mac.
  4. Network session: enable, join the Mac; confirm local-network prompt behaviour.
  5. Import and export a project through the Files app.
  6. After expiry (day 7 or later), launch without reinstalling; record the behaviour; reinstall.
- **Data recorded:** per feature: works / fails / prompt shown / error text.
- **Pass rule:** every MVP feature works on the free account.
- **Fallback:** the paid programme for the failing features; listed in `PLATFORM_SUPPORT.md`.
- **Measurements table:** `| Feature | Works | Prompt | Error | Notes |`.

### 13.7 G7 — Feedback without loops or jumps

- **Objective:** feedback from a Mac host causes no loop and no visible jump during or after touch (REQ-MAP-002 to REQ-MAP-004, ADR-14, `MIDI_SPEC.md` §9).
- **Setup:** `gate_bench` `feedback` on the iPad, connected to the Mac over the network session and over IDAM. Hosts: (a) `midi_peer echo` with delays 0, 10, 30 and 100 ms; (b) a DAW of the owner's choice on the Mac with a parameter mapped to CC 7 that echoes its value. `gate_bench` logs every `ValueStore` write with origin, every outgoing message, and the value drawn in each frame.
- **Steps (per host setting):**
  1. 20 fast flicks of the fader, release mid-motion.
  2. 20 slow drags with a hold of 1 s before release.
  3. While holding the fader, have the host send independent changes (`midi_peer send` at 20 messages per second, or DAW automation) for 5 s; release.
  4. Move the knob while the host automates CC 7 (two controls, one message family).
  5. On the Mac (macOS build of `gate_bench` `feedback`, same hosts): adjust the fader by mouse wheel and by trackpad scroll for 10 s while the peer echoes the value; record whether the drawn value jitters (moves back against the scroll direction).
- **Data recorded:** outgoing messages not caused by a gesture; inbound writes applied to a touched channel; per release: the final value 500 ms after release, the largest step-back (a drawn value after release that lies back along the gesture direction), and the number of frames it stayed visible.
- **Pass rule:** for every host setting: zero outgoing messages caused by inbound values; zero inbound changes applied to a touched channel; the final value equals the last value sent; wheel and scroll adjustment shows no jitter visible for two or more frames. For the owner's real setup (DAW over the transport the owner will use): no release shows a step-back larger than 2 % of the range for two or more frames. The `midi_peer` delay sweep is recorded to size `kReleaseHold`.
- **Fallback:** the release hold-off `kReleaseHold` of `MIDI_SPEC.md` §9.3, applied after release and after wheel input alike, implemented in `control_engine` with its own `FB-`-style tests; module structure unchanged.
- **Measurements table:** `| Host | Delay / transport | Case | Releases | Loops | Touched changes | Max step-back (% range) | Frames visible | Pass |`.

### 13.8 G8 — AUv3 in AUM (fast track)

- **Objective:** the AUv3 appex is signed, installs and loads in AUM on a free account, sends and receives MIDI, reads the host transport and shares the App Group with the app (ADR-21; the riskiest facts first, so that nothing else is built on a wrong assumption).
- **Setup:** `ios-device` Release build with `MS_BUNDLE_ID` and `MS_DEVELOPMENT_TEAM`, installed on the iPad; AUM with a synth in an audio channel. A spike build (throwaway processor: one note per host beat, an inbound counter, a group probe label) is enough.
- **Steps:**
  1. S1: install; the app launches as before; the plug-in is listed in AUM's MIDI slot and loads.
  2. S2: the plug-in's MIDI out reaches a synth in AUM (note per beat from the play head; every 500 ms when stopped).
  3. S3: a CC routed from another AUM source raises the inbound counter; BPM and playing state show while AUM plays.
  4. S4: the app writes a probe file in the App Group container; the appex reads it. (Optional: `flock` between app and appex; covered by DT-26.)
- **Data recorded:** per step OK or not, the profile expiry, the host and OS.
- **Pass rule:** S1 to S3 pass. S4 may fail: the plug-in then uses its own library and says so (ADR-21 fallback).
- **Fallback:** if S1 fails, AUv3 mode stops (no other work depends on it). If S4 fails, no library sync.
- **Measurements table:** `| Step | What | Result |`.
- **Outcome:** passed 2026-12-22, `docs/gates/G8-2026-12-22.md`; verdict in ARCHITECTURE.md §16.0.

Before the MVP release G2, G3, G5 and G7 are re-run on the release build and G4 on all MVP transports; results go to new files.

---

## 14. Device scenarios

**Owner's hardware** (`PRD.md` §6): a Mac, an iPad, an iPhone (`V1`) and a class-compliant USB MIDI device. There is no Bluetooth MIDI hardware: BLE is tested between the Mac and the iPad/iPhone. Network MIDI is tested between the Mac and the iPad/iPhone on the same Wi-Fi. IDAM is tested with a USB cable to the Mac. Virtual ports are tested on the Mac against `midi_peer` and on iPadOS against any other CoreMIDI app. Device models and OS versions are recorded in each result log.

**Free account limits.** Profiles expire after 7 days: each session records the installed profile's expiry and reinstalls first when less than one day remains. At most 3 devices can be registered: the iPad and the iPhone use two, one stays free. At most 10 App IDs: the bundle identifiers of the app and `gate_bench` are fixed and never varied per build.

**Result file** `docs/device-tests/YYYY-MM-DD-<device>.md`, one per session and device:

```
# Device tests YYYY-MM-DD — <device>

| Field | Value |
|---|---|
| Device model, OS version | |
| Peer devices (model, OS) | |
| USB MIDI device (model) | |
| Commit, preset, configuration | |
| Profile expiry | |
| Tested by | |

| DT | Title | Result (PASS / FAIL / BLOCKED / N/A) | Notes, deviations, issue links |
|---|---|---|---|
```

Every scenario starts from a build of the commit under test installed on the device, the example projects available, and the MIDI Monitor reachable from Edit Mode.

### DT-01 — Build, install and launch on iPad with a free Apple account
- **Release:** `MVP`. **Requirements:** REQ-PLAT-001, REQ-DEV-003, REQ-DEV-005. **Gate:** G1, G6.
- **Preconditions:** free personal team; iPad registered; `MS_DEVELOPMENT_TEAM` set to the team id.
- **Steps:** 1. Build `ios-device` from the command line (section 13.1). 2. Install with `xcrun devicectl`. 3. Trust the developer profile on the iPad. 4. Launch. 5. Record the profile expiry date.
- **Expected:** the app launches into the Project Library with no account, sign-in or network prompt; the expiry date is 7 days ahead.

### DT-02 — USB MIDI device connected to the iPad, both directions
- **Release:** `MVP`. **Requirements:** REQ-CONN-001, REQ-CONN-002, REQ-CONN-011, REQ-MIDI-014, REQ-PLAT-007, REQ-PLAT-008. **Gate:** G4.
- **Preconditions:** iPad in airplane mode; USB MIDI device and adapter; no bridge, plug-in or companion app running on any computer.
- **Steps:** 1. Connect the device. 2. Open Connections; map the logical port to the device. 3. Open the mixer example in Performance Mode; move a fader. 4. Operate a device control. 5. Check the monitor.
- **Expected:** the device is listed in both directions; it reacts to the fader; the monitor shows outgoing and incoming messages with decoded type, channel and data; nothing needed the network.

### DT-03 — USB MIDI device connected to the Mac, both directions
- **Release:** `MVP`. **Requirements:** REQ-PLAT-002, REQ-PLAT-007, REQ-CONN-001, REQ-CONN-002. **Gate:** G4.
- **Preconditions:** Mac with Wi-Fi off.
- **Steps:** as DT-02 on the Mac, operating the surface with mouse and trackpad.
- **Expected:** as DT-02.

### DT-04 — IDAM between iPad and Mac over a USB cable
- **Release:** `MVP`. **Requirements:** REQ-CONN-007. **Gate:** G4.
- **Preconditions:** IDAM enabled for the iPad in Audio MIDI Setup on the Mac.
- **Steps:** 1. Connect the cable. 2. Map the app's logical port to the IDAM endpoint. 3. Run `midi_peer receive` on the Mac; move a knob. 4. Run `midi_peer send` 100 messages; watch a bound meter or fader.
- **Expected:** both directions deliver every message in order; if IDAM does not work, the scenario is FAIL and `PLATFORM_SUPPORT.md` lists IDAM as limited (REQ-CONN-009).

### DT-05 — Network MIDI session between iPad and Mac, both directions
- **Release:** `MVP`. **Requirements:** REQ-CONN-003, REQ-CONN-008. **Gate:** G4, G6.
- **Preconditions:** Mac network session enabled in Audio MIDI Setup; both on the same Wi-Fi.
- **Steps:** 1. In Connections enable the network session (accept any local-network prompt). 2. Join the Mac from the list of discovered peers. 3. Map the logical port to the session endpoint. 4. Send and receive as in DT-04. 5. Disconnect from the peer in the app; then start a session from the Mac side and accept it.
- **Expected:** the Mac appears as a discovered peer; joining from the app works without Audio MIDI Setup on the iPad; both directions work; disconnecting removes the connection; a session started by the Mac also works.

### DT-06 — Bluetooth MIDI with the app as central and the Mac advertising
- **Release:** `MVP`. **Requirements:** REQ-CONN-004. **Gate:** G4, G6.
- **Preconditions:** Mac advertising as a Bluetooth MIDI peripheral (Audio MIDI Setup, Bluetooth configuration).
- **Steps:** 1. Open the BLE pairing dialogue from Connections. 2. Pair with the Mac; accept the Bluetooth permission. 3. Map the endpoint. 4. Send and receive as in DT-04 at 100 messages per second. 5. Move several controls quickly for 30 s (RISK-16).
- **Expected:** pairing works; both directions deliver all sequence messages in order; fast movement does not build up a growing delay.

### DT-07 — Bluetooth MIDI with the app as peripheral
- **Release:** `V1`. **Requirements:** REQ-CONN-005. **Gate:** G4.
- **Steps:** 1. Start advertising from Connections. 2. Connect from the Mac's Bluetooth MIDI configuration. 3. Send and receive as in DT-04.
- **Expected:** the Mac connects; both directions work.

### DT-08 — Virtual ports on macOS
- **Release:** `MVP`. **Requirements:** REQ-CONN-006, REQ-NFR-005. **Gate:** G4.
- **Steps:** 1. Launch the app; confirm the `MidiSurface` source and destination in `midi_peer list`. 2. Map the app's port to `midi_peer`'s virtual port; send and receive. 3. Run `midi_peer roundtrip` against `gate_bench` `echo` for 30 minutes at 1,000 messages per second.
- **Expected:** the app's own ports are visible to other apps and never loop back into the app; the 30-minute run has zero loss and zero reordering.

### DT-09 — Virtual ports on iPadOS
- **Release:** `MVP`. **Requirements:** REQ-CONN-006. **Gate:** G4, G6.
- **Preconditions:** another CoreMIDI app on the iPad.
- **Steps:** 1. Launch MidiSurface, then the other app. 2. Select MidiSurface's source in the other app; move a fader. 3. Send from the other app to MidiSurface's destination. 4. Switch between the apps (split view if available).
- **Expected:** the ports exist (or, if creation fails, the app shows the notice `virtualPortsUnavailable` (`UI_UX_SPEC.md` §11.6) and the scenario is FAIL); both directions work while both apps are on screen.

### DT-10 — Hot-plug and automatic reconnection
- **Release:** `MVP`. **Requirements:** REQ-CONN-015, REQ-CONN-016, REQ-CONN-017, REQ-NFR-003. **Gate:** G5.
- **Steps:** 1. With DT-02's setup in Performance Mode, unplug the device; keep playing. 2. Replug after 5 s. 3. Repeat with the app in Edit Mode and the Connections screen open. 4. Replug into another USB port.
- **Expected:** play continues while disconnected; the Performance capsule shows the lost port (`UI_UX_SPEC.md` lost and unmapped ports section); within 3 s of replug both directions work without user action; the endpoint list updates without restart.

### DT-11 — Sleep, background and resume
- **Release:** `MVP`. **Requirements:** REQ-NFR-004, REQ-DATA-014. **Gate:** G5.
- **Steps:** 1. Connected over network session and USB, in Performance Mode, hold a drum pad and send the app to the background. 2. Return after 10 s. 3. Lock the iPad for 10 minutes; unlock. 4. On the Mac, sleep the computer for 2 minutes; wake.
- **Expected:** the held note is released on backgrounding (note off received by the peer); within 3 s of returning both directions work on every mapped port without restart; values and page are unchanged.

### DT-12 — Multitouch play with five or more controls
- **Release:** `MVP`. **Requirements:** REQ-PERF-003, REQ-PERF-004, REQ-PERF-005, REQ-LAYOUT-007. **Gate:** G2.
- **Steps:** 1. In the mixer example, move five faders with five fingers at once. 2. Hold two drum pads and move an XY pad and two knobs. 3. Slide a finger from one fader across another. 4. Tap a page tab with one finger while others hold controls.
- **Expected:** each touch moves only its own control (`UI_UX_SPEC.md` multitouch section); the monitor shows interleaved messages from all controls; touched state appears on the next frame; the page switches with one tap and the held controls on the old page are released.

### DT-13 — Feedback from a host without loops or jumps
- **Release:** `MVP`. **Requirements:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004. **Gate:** G7.
- **Preconditions:** a DAW on the Mac with two parameters mapped to CC 7 and CC 8, echoing values, connected over the network session or IDAM.
- **Steps:** 1. Move the DAW parameter with the mouse; watch the fader. 2. Move the fader; watch the DAW. 3. Hold the fader while the DAW automates the parameter; release. 4. Flick the fader quickly and release. 5. Watch the monitor for 10 s with nothing touched.
- **Expected:** the surface follows the DAW; the DAW follows the surface; while held, the fader does not move; after release it stays at the user's last value; no message is sent when nothing is touched; no visible jump after release.

### DT-14 — Rendering smoothness and touch-to-send latency under load
- **Release:** `MVP` (repeated on iPhone in `V1`). **Requirements:** REQ-NFR-001, REQ-NFR-002. **Gate:** G2, G3.
- **Steps:** run the G2 and G3 procedures (sections 13.2, 13.3) on the release build.
- **Expected:** the G2 and G3 pass rules hold; results are recorded as gate files and referenced from the session file.

### DT-15 — Long-run stability (soak)
- **Release:** `MVP` (repeated on iPhone in `V1`). **Requirements:** REQ-NFR-005, REQ-NFR-006. **Gate:** G2, G4.
- **Steps:** 1. Run `gate_bench` `render` for 30 minutes with G2 load and touches at least once per minute; read resident memory (Xcode memory report on a release-configuration run) at minute 5 and minute 30. 2. Repeat with the app itself: import the G2 surface exported by `gate_bench`, play it in Performance Mode for 30 minutes under the same `midi_peer` load. 3. On the Mac, repeat step 2 and read memory with `footprint`.
- **Expected:** no crash, no hang (frames keep being presented, touches keep sending); resident memory grows by no more than 10 MB between minute 5 and minute 30.

### DT-16 — Project export, transfer and import on another device
- **Release:** `MVP`. **Requirements:** REQ-DATA-016, REQ-DATA-017, REQ-DATA-019, REQ-CONN-012, REQ-CONN-017. **Gate:** —. **Risk:** RISK-21.
- **Steps:** 1. On the iPad, export the mixer project through the share sheet in landscape and in portrait; check the popover is anchored to the export control (RISK-21); save to Files and AirDrop it to the Mac. 2. Import it on the Mac. 3. Import a `.json` copy and a file with a deliberate error (wrong channel 0). 4. Import `docs/examples/minimal.midisurface`, a file not written by the app.
- **Expected:** the surface looks identical; the logical port appears unmapped (or mapped to the default endpoints) and can be mapped; the faulty file is refused with the notice `importInvalid` listing the failing location (`UI_UX_SPEC.md` §11.6) and the library is unchanged.

### DT-17 — Edit Mode by touch on iPad
- **Release:** `MVP`. **Requirements:** REQ-EDIT-001 to REQ-EDIT-004, REQ-EDIT-007, REQ-EDIT-015, REQ-EDIT-017, REQ-EDIT-018, REQ-EDIT-019, REQ-EDIT-020, REQ-LAYOUT-001, REQ-LAYOUT-007, REQ-CFG-025. **Gate:** —.
- **Steps:** 1. Create a project; drag a knob, a fader, a button, an XY pad, a drum pad, a label and a group from the palette. 2. Move and resize with handles; toggle snapping. 3. Marquee-select three controls; copy, paste, duplicate, delete; undo and redo each. 4. Edit colour, label and range in the inspector. 5. Add a binding with the binding editor; switch to Performance Mode and back. 6. With the on-screen keyboard: enter a project name, rename a page tab, edit a label's text and set its text size, weight and alignment (RISK-21). 7. Add, rename, reorder and delete pages; check the tabs in both modes.
- **Expected:** every operation works by touch alone as in `UI_UX_SPEC.md` Edit Mode sections; the on-screen keyboard does not cover the field being edited and text is committed as typed; pages appear as named tabs in Edit and Performance Mode; the surface looks the same in both modes; every change is undoable.

### DT-18 — Edit Mode by mouse, trackpad and keyboard on Mac
- **Release:** `MVP`. **Requirements:** REQ-LAYOUT-001, REQ-LAYOUT-006, REQ-LAYOUT-008, REQ-LAYOUT-009, REQ-LAYOUT-011, REQ-EDIT-019. **Gate:** —.
- **Steps:** 1. Repeat DT-17 with mouse and trackpad. 2. Use the shortcuts for undo, redo, copy, paste, duplicate, delete and select all. 3. Resize the window continuously in Edit and Performance Mode. 4. Move the window between a Retina and a non-Retina display if available.
- **Expected:** every operation works with the pointer; shortcuts act as listed in `UI_UX_SPEC.md` keyboard shortcuts section; the surface re-fits during resizing; drawing is sharp at native pixel density.

### DT-19 — Performance Mode protections: exit hold, display stays awake, orientation change
- **Release:** `MVP`. **Requirements:** REQ-PERF-001, REQ-PERF-002, REQ-PERF-007, REQ-PERF-008, REQ-LAYOUT-003. **Gate:** —.
- **Preconditions:** iPad auto-lock set to 1 minute.
- **Steps:** 1. Enter Performance Mode; check that the status bar is hidden, the home indicator auto-hides and a single edge swipe does not leave the app (system edge gestures deferred). 2. Tap the exit control briefly; release early during a hold; slide off it. 3. Swipe from a control into the exit control. 4. Hold the exit control for the full duration. 5. Re-enter; leave the iPad untouched for 3 minutes. 6. Rotate between portrait and landscape while holding a fader. 7. Try every editing gesture on the surface.
- **Expected:** step 1 chrome as stated; steps 2–3 do not exit; step 4 enters Edit Mode; the screen does not dim or lock in Performance Mode and does after leaving it; rotation re-fits the surface; no editing is possible in Performance Mode.

### DT-20 — iPhone layout and operation
- **Release:** `V1`. **Requirements:** REQ-PLAT-003, REQ-LAYOUT-002, REQ-LAYOUT-015, REQ-DEV-008. **Gate:** G1, G6.
- **Steps:** 1. Install on the iPhone (DT-01 procedure). 2. Open a project with phone, tablet and desktop variants. 3. Repeat DT-02, DT-12, DT-17 and DT-19 on the iPhone. 4. Run DT-14 and DT-15 on the iPhone.
- **Expected:** the phone variant is shown; every function of the release works by touch at compact width (`UI_UX_SPEC.md` responsive behaviour section); NFR results hold.

### DT-21 — App Store readiness
- **Release:** `V1`. **Requirements:** REQ-DEV-009, REQ-DEV-010, REQ-ARCH-018. **Gate:** —.
- **Preconditions:** paid Apple Developer Program membership.
- **Steps:** 1. Archive a signed release build with the Xcode version Apple requires. 2. Validate it in Xcode Organizer (no upload unless the owner decides). 3. Check every usage description string appears with its feature (Bluetooth, local network). 4. Check the licence notices of JUCE and nlohmann/json in the app (`docs/LICENSING.md` §5; Catch2 is test-only and is not in the app). 5. Run DT-01 to DT-19 on the archive build.
- **Expected:** validation passes with no errors; every permission prompt shows a clear purpose string; licence terms re-checked and recorded.

### DT-22 — Autosave, termination and state restore
- **Release:** `MVP`. **Requirements:** REQ-DATA-012, REQ-DATA-013, REQ-DATA-014, REQ-DATA-018, REQ-DATA-024. **Gate:** —.
- **Steps:** 1. Edit a project; within 2 s force-quit from the app switcher; relaunch. 2. Move faders in Performance Mode; send to background; terminate from Xcode; relaunch. 3. Create, rename, duplicate and delete projects in the library.
- **Expected:** every edit made more than 2 s plus the save duration before the quit survives; values and current page are restored after termination; library operations work and a duplicate has no runtime state of its own.

### DT-23 — MIDI Learn and MIDI Monitor against a Mac
- **Release:** `MVP`. **Requirements:** REQ-MAP-001, REQ-MAP-010, REQ-EDIT-017. **Gate:** —.
- **Steps:** 1. Arm learn on a knob binding; move a DAW parameter (or `midi_peer send` one CC). 2. Arm learn on a button; send a program change. 3. Arm and wait 30 s. 4. Filter the monitor by direction and channel; pause it while traffic continues.
- **Expected:** bindings take the received type, channel and number (`MIDI_SPEC.md` §11); the timeout shows the notice `learnTimedOut` (`UI_UX_SPEC.md` §11.6); the monitor shows time, direction, port, endpoint, type, channel and data, and recording continues while paused.

### DT-24 — Several logical ports and devices at once
- **Release:** `V1`. **Requirements:** REQ-CONN-013, REQ-CONN-014, REQ-CFG-023, REQ-CFG-024. **Gate:** —.
- **Steps:** 1. Declare ports `main` and `synth`; map `main` to the network session and `synth` to the USB device. 2. Bind one fader output to `synth` and input from `main`. 3. Play while traffic flows on both.
- **Expected:** each binding sends and receives only on its ports; both devices work at the same time.

### DT-25 — V1 controls and adaptive variants on device
- **Release:** `V1`. **Requirements:** REQ-CTRL-009, REQ-LAYOUT-010, REQ-LAYOUT-015, REQ-PERF-006, REQ-DATA-010. **Gate:** —.
- **Steps:** 1. Hold four keys on a keyboard control. 2. On the Mac, focus and adjust controls with the keyboard in Performance Mode. 3. Rotate and resize between device classes. 4. Switch projects from the Performance menu. 5. Recall a preset.
- **Expected:** all held keys sound and release independently; keyboard focus works; the matching variant is shown; the other project opens in Performance Mode; preset values are sent as gestures.

### DT-26 — AUv3 plug-in in AUM
- **Release:** `V1` (fast track). **Requirements:** REQ-PLAT-009, REQ-PLAT-010, REQ-PLAT-011, REQ-PLAT-012. **Gate:** G8 (passed).
- **Preconditions:** iPad with the app and the appex installed (G8 procedure); AUM with a synth channel and a MIDI source that can send CC; the library has at least the two built-in projects.
- **Steps:** 1. Load the plug-in in an AUM MIDI slot routed to the synth; open its window: it starts in Library when the session has no project; open the Live Set in Performance. Play pads and keys: the synth sounds; note offs arrive. 2. Route a CC from another AUM source into the plug-in: the mapped control moves. Close the plug-in window (AUM hides it) and send more CC; reopen: the control shows the latest value. 3. Resize the window with AUM's size options and by dragging, down to the smallest size: the layout stays usable; record the sizes AUM offers. 4. Start the AUM transport at a known tempo; turn REPEAT on and hold a pad: hits are on the host grid at the chosen rate; stop and start again, relocate and loop: the grid follows; with the transport stopped the Settings repeat tempo applies. 5. Add a second instance with another project: both play and receive independently; the first keeps its own values. 6. Save the AUM session, close AUM, reopen it: both instances come back with their project and page. Delete one of the projects in the app first and reopen: the instance plays its embedded copy and, once edited and saved, the project reappears (and in the app). 7. App and AUM side by side (split view): edit a project in the app; within 5 s the plug-in's Library shows the change. Edit another in the plug-in; it reaches the app on foreground. Delete one in each: the deletion arrives on the other side. Edit the same project on both sides: an "(AUM)" copy appears and nothing is lost. Files shows the app's library unchanged. 8. In the plug-in open a "…" menu, the rename dialog and a delete confirmation: popups and alerts use the app's look (colours, fonts), not the system default; closing the window with a menu open does not crash. 9. Settings in the plug-in: no Input/Output, no Connections, no Import or Export; the monitor says "Host". Force-quit the app while the plug-in is loaded and back: nothing is lost, and AUM does not hang (the exchange lock is held only inside one call).
- **Expected:** every step as stated; no stuck notes after the transport stops; no data lost in step 7; no crash or hang.

### Fast-track haptics scenarios H1–H4
Not DT-numbered; run on an iPhone (and once on an iPad) from `docs/device-tests/2026-12-22-iphone.md`: ticks on pads, keys, toggles, octave/HOLD/RPT/RATE buttons, the default detent and end stops of faders and knobs; silent with "Haptic feedback" off and with iOS System Haptics off; no switch and no feel on an iPad.

---

## 15. Release acceptance

A requirement is verified when the evidence named by its `Verification` value exists (section 4). A release is accepted when every requirement of the release is verified, every gate passes on the owner's devices or its documented fallback is in place, and every device scenario of the release passes.


### 15.1 MVP checklist

- [ ] Stage 0 complete: G1–G7 recorded in `docs/gates/`, outcomes and adopted fallbacks in `ARCHITECTURE.md` §16.0 (REQ-DEV-012, REQ-DEV-013).
- [ ] Every `MVP` requirement of `PRD.md` §7 has its evidence; the traceability check finds no requirement without a test or scenario reference.
- [ ] CI green on the release commit: all jobs of section 12.
- [ ] Per-module coverage ≥ 90 % lines and ≥ 80 % branches for every pure module.
- [ ] Golden matrix complete for every `MVP` control type and screen; owner review of the matrix recorded.
- [ ] Every `MIDI_SPEC.md` vector whose release column is `MVP` (75 vectors) and every `DATA_MODEL.md` §11.2 code has a passing test.
- [ ] Gates G2, G3, G4, G5 and G7 re-run on the release build (section 13).
- [ ] Device scenarios DT-01 to DT-06, DT-08 to DT-19, DT-22 and DT-23 PASS on the owner's iPad and Mac, recorded in `docs/device-tests/` (REQ-DEV-008).
- [ ] Every transport that failed G4 is listed as limited in `PLATFORM_SUPPORT.md` (REQ-CONN-009); final minimum OS recorded there (REQ-PLAT-006).
- [ ] Every `MVP` requirement whose verification includes `inspection` has a review note in the release record; the licence re-check (REQ-DEV-010) is recorded.
- [ ] Schema check passes on `docs/examples/`.

### 15.2 V1 checklist

- [ ] Everything in 15.1 still holds on the V1 release commit.
- [ ] Every `V1` requirement has its evidence; golden matrix extended to the `V1` control types, variants and iPhone screens.
- [ ] Every `MIDI_SPEC.md` vector whose release column is `V1` (58 vectors) has a passing test.
- [ ] Device scenarios DT-01 to DT-25 PASS; DT-12, DT-14, DT-15, DT-17 and DT-19 repeated on the iPhone (DT-20).
- [ ] G2, G3 and G5 re-run on the iPhone; G4 includes BLE peripheral.
- [ ] DT-21 PASS: signed build validated for App Store submission (REQ-DEV-009); paid-account features listed in `PLATFORM_SUPPORT.md`.

---

## 16. Traceability

| Requirement area | Test kinds | Evidence |
|---|---|---|
| PLAT | device, gate G1/G2/G6/G8, inspection | `docs/device-tests/` (DT-01, DT-02, DT-03, DT-20, DT-26), `docs/gates/` |
| EDIT | unit (`editing`, `presentation`), golden, device | `ms_editing_tests`, `ms_presentation_tests`, `tests_golden`; device: DT-17, DT-18 (REQ-EDIT-019 tabs in DT-17, DT-18) |
| PERF | unit (`presentation`, `application`, `controls`), golden, device, gate G2 | `ms_presentation_tests`, `ms_application_tests`, DT-12, DT-19 |
| CTRL | unit (`controls`, `registry`), snapshot, golden, device | `ms_controls_tests`, `presentation` snapshots, `tests_golden`; device: DT-25 (REQ-CTRL-009) |
| CFG | unit (`registry`, `controls`, `mapping`, `presentation`), golden | `ms_registry_tests`, `ms_controls_tests`, `ms_mapping_tests`, `presentation` snapshots and `tests_golden` (colour, label text style REQ-CFG-025, value visibility) |
| MIDI | unit (`midi`, `mapping`), headless and adapter integration, inspection, device | `ms_midi_tests` (`ENC-`, `DEC-`, `ASM-`), `ms_mapping_tests` (`VAL-`), `tests_integration`; device: DT-02, DT-03 (REQ-MIDI-014) |
| MAP | unit (`control_engine`, `mapping`, `diagnostics`), integration, gate G7, device | `ms_control_engine_tests` (`FB-`, `RL-`), `ms_mapping_tests` (`LRN-`, `REL-`), DT-13, DT-23 |
| CONN | unit (`routing`, `application`), contract, adapter integration, device, gates G4/G5 | `ms_routing_tests` (`RT-`), `tests_integration`, DT-02 to DT-10, DT-24 |
| LAYOUT | unit (`layout`, `presentation`), golden, device | `ms_layout_tests`, `tests_golden`; device: DT-17, DT-18 (REQ-LAYOUT-001), DT-19, DT-20, DT-25 |
| UX | unit (`design`, `presentation`), golden, inspection | `ms_design_tests`, `tests_golden`, review record |
| DATA | unit (`model`, `registry`, `storage`), snapshot, integration, device | `ms_storage_tests` fixtures, `tests_integration` (atomic writes), DT-16, DT-22 |
| ARCH | architecture, sanitizer, inspection | `tests_architecture`, ASan/UBSan and TSan jobs, review record |
| QUAL | coverage, contract, CI matrix, static checks, inspection | coverage job, contract suites, Linux/Windows jobs, `format_check`, clang-tidy |
| DEV | gates G1/G6, device, inspection | `docs/gates/`, DT-01, DT-21, `AGENTS.md` commands |
| NFR | gates G2–G5, adapter integration, device | `docs/gates/`, `tests_integration` (60 s loopback), DT-14, DT-15 |
