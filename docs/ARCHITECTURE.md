# MidiSurface — Architecture

| | |
|---|---|
| Purpose | Defines the technical architecture of MidiSurface: the technology verdict, layers and modules, dependency rules and how the build enforces them, ports and their contracts, runtime flows, threading, state, error handling, SOLID and pattern rules, extension recipes, build and quality infrastructure, and the architecture decision records (ADRs). Coding agents implement from this document and never re-decide anything it fixes. |
| Status | Draft 1 — specification phase, no code yet |
| Owns | Module names, CMake target names, port names, principal type names, thread rules, `ADR-NN` |
| Related documents | `PRD.md` (requirements `REQ-*`, glossary), `DATA_MODEL.md` (types, JSON keys, schema, migrations), `MIDI_SPEC.md` (encodings, feedback rules, learn, reconnect details), `UI_UX_SPEC.md` (screens, gestures), `DESIGN_SYSTEM.md` (tokens, rendering budget §2, `ms_design` types §15), `PLATFORM_SUPPORT.md` (platform facts), `ROADMAP.md`, `BACKLOG.md`, `TESTING.md` (procedures, thresholds, gates), `RISKS.md`, `../AGENTS.md`, `BRIEF.md` |

**ADR status.** `Accepted` — binding now. `Provisional → Gn` — binding now; gate `Gn` in Stage 0 confirms it. If the gate fails, the fallback named in the ADR is adopted and recorded in the gate outcome log (§16.0) before MVP work starts (REQ-DEV-012, REQ-DEV-013). Nothing else in this document changes because of a gate unless the ADR says so.

**Conventions.** "shall" is mandatory. Release labels: `MVP`, `V1`, `FUT` (PRD §6). Glossary terms (Surface, Project, Page, Control, Control type, Value channel, Binding, Logical port, Device settings, Endpoint, Transport, Layout variant, Placement, Preset, Runtime state, Edit Mode, Performance Mode, Feedback) have the meanings of PRD §5. Signatures below are outlines: names, parameter and return types are binding; omitted overloads and helpers are left to the implementer. JSON field names belong to `DATA_MODEL.md`; MIDI encoding rules belong to `MIDI_SPEC.md`.

---

## 2. Architectural drivers

The owner's priorities (plan, "Engineering principles"): clean code, correct architecture, strictly separated modules, everything covered by tests, portability, purposeful design patterns, SOLID. The requirements below shape the design most.

| Driver | Requirements | Architectural response |
|---|---|---|
| Portable core, platform code only in adapters | REQ-ARCH-001, REQ-ARCH-003, REQ-ARCH-004, REQ-ARCH-024, REQ-QUAL-012, REQ-QUAL-013 | 15 pure ISO C++20 modules; 3 adapter modules; pure modules built with AppleClang, GCC and MSVC from Stage 0 (§4, §15) |
| Dependencies point inward and are enforced | REQ-ARCH-002, REQ-ARCH-008, REQ-QUAL-009, REQ-QUAL-020 | Exact dependency matrix, CMake link visibility, include-scanning architecture test (§6) |
| Renderer risk on iPad | REQ-NFR-001, REQ-ARCH-014, REQ-ARCH-015, REQ-ARCH-020, gate G2 | Control visuals are pure display lists; JUCE only executes them; `ui_juce` is the only module G2 can replace (ADR-01, ADR-12) |
| Touch-to-MIDI latency | REQ-NFR-002, REQ-ARCH-012, gate G3 | Synchronous send on the main thread, real-time-safe input path (ADR-08) |
| Thread safety and state | REQ-ARCH-011, REQ-ARCH-012, REQ-ARCH-013, REQ-QUAL-010 | Immutable snapshots, atomic `ValueStore`, lock-free queues, per-frame pull, ThreadSanitizer build (§9) |
| Feedback without loops | REQ-MAP-002, REQ-MAP-003, REQ-MAP-004, gate G7 | Value-origin tagging and touch priority in `control_engine`; nothing in `routing` (ADR-14) |
| Extensibility by registration | REQ-ARCH-006, REQ-ARCH-007, PRD §4 "Extensible" | Registries for control types, behaviours, painters, curves, relative encodings, migrations; `MidiCodec` strategy (§14) |
| Open, versioned file format | REQ-DATA-020 to REQ-DATA-026 | `storage` pipeline: parse → migrate → structural check → `model` factories → `registry::validate`; JSON library confined to `storage` (ADR-05) |
| Undo/redo, at least 100 steps | REQ-EDIT-014 | Commands over immutable snapshots (ADR-04) |
| Device-independent projects | REQ-CONN-012, REQ-DATA-019 | Logical ports in the project, endpoint mapping in device settings (ADR-10) |
| Reconnect and resume within 3 s | REQ-CONN-015, REQ-CONN-016, REQ-NFR-003, REQ-NFR-004, gate G5 | Hot-plug reconciliation and resume refresh in `routing` (§8e, §8g) |
| Testable everything | REQ-QUAL-001 to REQ-QUAL-008, REQ-QUAL-022 | Per-module test executables, contract suites per port, presentation models without GUI, golden images (ADR-06) |
| Narrow interfaces, no globals | REQ-QUAL-019, REQ-ARCH-016 | 17 client-shaped ports (§7), one composition root (ADR-16) |
| Few, pinned dependencies | REQ-DEV-006, REQ-DEV-007, REQ-ARCH-019, REQ-ARCH-023 | JUCE, Catch2, nlohmann/json only, pinned in `external/` (ADR-07) |
| No target-specific code, no channel dependency | REQ-ARCH-017, REQ-ARCH-018, REQ-MIDI-014 | No vendor names anywhere in code or data; distribution concerns live only in `app` packaging |

---

## 3. Technology verdict

### 3.1 Stack

| Area | Decision | Reason |
|---|---|---|
| Framework | JUCE 9.0.x, pinned tag, git submodule `external/JUCE`, adapters only (9.0.7 is latest stable at 2026-12-20) | JUCE 9 keeps JUCE 8 licence and prices and adds the UMP device API, the MIDI disconnect listener and Windows MIDI Services support. Replaces "JUCE 8" of brief §3 (REQ-ARCH-019). |
| Language, build | C++20, CMake, Xcode generator for iOS | JUCE's CMake API supports iOS with the Xcode generator; Android is not supported by it (risk for `FUT`). |
| GUI | JUCE Components rendering pure display lists | CPU CoreGraphics rendering on iOS is the largest project risk (gate G2). |
| Data model | Own typed immutable C++20 model, not `juce::ValueTree` | Compile-time types, safe sharing across threads, JUCE-free core (REQ-ARCH-021). |
| JSON | nlohmann/json, only inside `storage` | Portable, no JUCE; `ValueTree` has no official JSON conversion (REQ-ARCH-023). |
| Tests | Catch2 v3 and CTest | Better diagnostics than `juce::UnitTest`; tests are the agents' main feedback loop. |
| MIDI I/O | `juce::MidiInput`/`juce::MidiOutput` in `midi_juce`; Objective-C++ in `platform_apple` where JUCE does not cover the platform (network session on a device, BLE peripheral) | REQ-CONN-008, REQ-ARCH-022. |
| Licence | Own code Apache-2.0; JUCE under the free Starter licence | AGPLv3 JUCE is doubtful on the App Store (ADR-18). |

### 3.2 Framework comparison

Independent evaluation (research, 2026-12-20). Scores 1–5, 5 best. Criteria: **a** GPU rendering / 120 Hz / multitouch; **b** MIDI coverage and native glue; **c** touch-to-MIDI path; **d** code shared across five platforms; **e** licence cost (closed / open source); **f** maturity and risk; **g** fit for AI coding agents; **h** mobile platform integration.

| Option | a | b | c | d | e | f | g | h |
|---|---|---|---|---|---|---|---|---|
| JUCE 9 | 2 — CoreGraphics on CPU, 120 Hz unverified, multitouch works | 4 — CoreMIDI, virtual ports, BLE dialogue, UMP, opt-in Windows MIDI Services; network-session and BLE-peripheral glue needed | 5 — main thread straight to CoreMIDI | 5 — about 90 % | 3 — free to USD 20k, USD 800 to 300k, USD 3,500 Pro; AGPLv3 doubtful on App Store | 3 — active, plugins first, mobile second | 3 — CMake + Xcode generator from CLI, docs mostly forum posts | 3 — file chooser, share sheet, safe areas, accessibility exist; non-native look |
| Native Swift + C++ core | 5 — system compositor animates layers, full 120 Hz | 5 on Apple; Windows/Android MIDI written later | 5 | 2–3 — about 50–65 % if editor logic lives in the core | 5 — free, any licence | 5 Apple / 3 elsewhere | 4 — xcodebuild, swift test, large corpus; Swift–C++ interop less documented | 5 |
| Flutter (Impeller) | 4 — Metal GPU; multi-pointer pitfalls | 2 — nothing built in; community plugin or own FFI + native glue | 4 — open issue: one frame of touch latency | 4 — about 85 % | 5 — BSD | 4 | 5 — headless widget tests | 4 — third-party plugins |
| Qt 6 + libremidi | 4 — GPU scene graph on Metal; 120 Hz unverified | 3 — libremidi covers CoreMIDI, WMS, Android; BLE/network UI is native glue | 5 | 4 | 2 — LGPL + iOS static linking pushes to commercial licence | 4 — mobile second-class | 3 — QML loosely typed | 3 |
| Compose Multiplatform | 3 — Skia on Metal; frame-pacing complaints | 2 — per-platform interop | 4 — GC pauses | 3–4 | 5 — Apache 2.0 | 3 | 3 | 3 |
| Rust + Slint + midir | 2 — iOS tech preview; 120 Hz blocks UI thread (open issue) | 3 | 5 | 4 in theory | 4 | 2 | 4 | 1 — IME bugs, no file picker |

Dropped early: React Native + Skia (JavaScript runtime in the latency path), .NET MAUI/Avalonia (mobile second-class, thin MIDI bindings), Web/PWA/Tauri/Capacitor (Web MIDI in iOS Safari unverified, believed absent), Godot/Unity (text input, accessibility, file handling), Dear ImGui (no accessibility).

Evaluator's ranking: 1. native Swift on Apple over a portable C++20 core; 2. JUCE 9, which "wins if one proof of concept shows its iOS renderer keeps up on the oldest iPad you plan to support" and if Windows/Android are firmly planned; 3. Flutter + C++ core via FFI; then Qt, Compose Multiplatform, Slint.

Sources: github.com/juce-framework/JUCE (releases, CHANGE_LIST.md, docs/CMake API.md), juce.com/legal/juce-9-licence, forum.juce.com/t/hardware-accelerated-drawing-on-apple-silicon/66477, forum.juce.com/t/midi-2-0-preview-branch/66453, developer.apple.com/documentation/coremidi/midi-networking, swift.org/blog/swift-6.3-released, github.com/flutter/flutter/issues/110431, pub.dev/packages/flutter_midi_command, doc.qt.io/qt-6/whatsnew611.html, qt.io/pricing/qt-for-small-business, github.com/celtera/libremidi, github.com/Boddlnagg/midir, blog.jetbrains.com (Compose Multiplatform 1.8.0), slint.dev/blog/slint-1.12-released; full list in `PLATFORM_SUPPORT.md` §11.

### 3.3 Decision and conditions

**Owner's decision (2026-12-20): JUCE 9 with measurement in Stage 0** (ADR-01). Conditions:

1. JUCE is used only in `midi_juce`, `ui_juce` and `app`. Model, command stack, MIDI engine and all presentation logic are JUCE-free libraries (the evaluator's advice, adopted either way).
2. Gate G2 is measured first after G1. Unverified facts it settles: 120 Hz behaviour, effect of the Metal layer (`JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS`, default value unverified), usability of `juce_opengl` on current iOS.
3. Fallback ladder if G2 fails: (1) optimise caching and the Metal layer; (2) render display lists with a GPU-backed renderer inside JUCE; (3) native Swift UI over the same core. Each rung replaces or changes only `ui_juce` (§14.6).
4. Native code is planned from the start where JUCE does not cover a platform function (REQ-CONN-008): `MIDINetworkSession` on a device and BLE peripheral advertising.

---

## 4. System overview

| Layer | Modules | Rules |
|---|---|---|
| Domain | `foundation`, `midi`, `design`, `model`, `registry`, `layout` | Pure ISO C++20. Values and pure functions. No I/O. |
| Application logic | `mapping`, `routing`, `control_engine`, `controls`, `editing`, `storage`, `diagnostics`, `application` | Pure ISO C++20. Use cases, state, and the ports they need. |
| Presentation | `presentation` | Pure ISO C++20. Presentation models and display lists for every screen and control. |
| Adapters | `midi_juce`, `platform_apple`, `ui_juce` | Implement ports with JUCE, Apple frameworks, Objective-C++. The only place for platform code. |
| Composition | `app` | `main`, composition root, packaging. |

Dependency direction (an arrow points from a module to a module it may use; the exact edges are in the matrix, §6.1):

```
 COMPOSITION      app  ------------------------------------------> (everything)
                   |
 ADAPTERS         ui_juce              midi_juce            platform_apple
                   |  (JUCE GUI)        |  (JUCE MIDI)        |  (Obj-C++, Apple)
                   v                    |                     |
 PRESENTATION     presentation          |                     |
                   |                    |                     |
                   v                    |                     v
 APPLICATION      application  <--------+---------------------+
 LOGIC             |                    |
                   +--> controls ---> control_engine ---> mapping
                   +--> editing                             |
                   +--> storage                             |
                   +--> diagnostics                         |
                   +--> routing  <------+ (midi_juce implements routing ports)
                   |                                        |
                   v                                        v
 DOMAIN           layout ---> model <--- registry      (mapping, control_engine,
                               |  \                     controls, editing, storage
                               v   v                    use model and registry)
                             midi  design
                               \    /
                                v  v
                             foundation  <---- every module
```

Three ideas carry the design: (1) everything that decides anything — model, editing, MIDI encoding, mapping, gestures, layout, control visuals — is portable C++20; adapters only translate (REQ-ARCH-004, REQ-ARCH-014); (2) a module that needs an outside capability declares a narrow port, an outer module implements it, `app` connects them (REQ-QUAL-020); (3) the document and its compiled form are immutable values shared across threads; the only mutable shared state is the atomic `ValueStore` and single-producer queues (REQ-ARCH-011).

---

## 5. Module catalogue

Every module is a static library `ms_<name>` in namespace `ms::<name>`, public headers under `include/ms/<name>/`, tests in its own `tests/` folder built into `ms_<name>_tests` (ADR-06). Test doubles of a module's ports live in `tests/doubles/` and build into `ms_<name>_doubles`, linkable only by test targets.

Each entry names the brief §12 module it implements; together they record the mapping REQ-ARCH-005 asks for.

**Operations of a type.** Ports are fixed in §7. For any other type whose operations this catalogue does not list, the task that first builds the type defines them inside the entry's stated responsibilities and records them in the entry (BACKLOG.md names that task); later tasks use the recorded names. The brief's "Automated Tests" module is each module's `tests/` plus the cross-module suites in `tests/` (`contract/`, `integration/`, `architecture/`, `golden/`).

### 5.1 `foundation` — domain
- **Purpose:** vocabulary types and primitives every module shares.
- **Responsibilities:** `Result<T, E>` and `Error`; strong id template; geometry; numeric helpers; `Clock` and `Logger` abstractions; concurrency primitives for the snapshot hand-off and single-producer queues; main-thread observer utility.
- **Must not:** contain domain concepts (controls, MIDI, themes), do I/O, own any global state.
- **Types:** `Result<T, E = Error>`, `Error`, `ErrorCategory`, `ValidationIssue`, `IssueSeverity`, `Id<Tag>`, `Point`, `Size`, `Rect`, `clamp01`, `TimePoint` (monotonic nanoseconds), `Clock`, `SteadyClock`, `Logger`, `LogLevel`, `SnapshotSlot<T>`, `SpscQueue<T, Capacity>`, `Signal<Args...>`, `Connection`.
- **Depends on:** —
- **Brief §12:** none (shared base).
- **Operations (T-010):**
  - `Id<Tag>`: wraps a `std::string`, validates nothing (the pattern of DATA_MODEL.md §1 is checked by `model` and `storage`); `value()`, `isEmpty()` (a default id is empty), `==`, `<=>`, `std::hash`; different tags do not convert.
  - `Point{x, y}`, `Size{width, height}`, `Rect{x, y, width, height}`: `float` aggregates, construction normalises nothing. `Rect::isEmpty()` is true unless width > 0 and height > 0 (a zero, negative or NaN size is empty; a NaN in `x` or `y` is not handled and propagates). `contains(Point)` is half-open: x ≤ px < x + width, y ≤ py < y + height; an empty rect contains nothing. `intersects` is true only for an overlap of positive area (touching and empty rects: false). `intersection` is the overlap, or `Rect{}` when `intersects` is false. `united` is the smallest rect covering both and ignores an empty operand (both empty: the first comes back). `inset(amount)` moves each side inwards (negative grows); an axis smaller than twice the amount gets size 0 and keeps its centre. Also `right()`, `bottom()`.
  - `template <std::floating_point T> clamp01(T)` (tested for `float` and `double`; the value path of the project is `double`): NaN and −∞ give 0, +∞ gives 1, otherwise the value clamped to [0, 1].
  - `TimePoint`: strong type over `std::int64_t` nanoseconds from an unspecified monotonic origin; `nanoseconds()`, `<=>`; `TimePoint − TimePoint` is `std::chrono::nanoseconds`, `TimePoint ± std::chrono::nanoseconds` is a `TimePoint`. No project duration type.
  - `Signal<Args...>` / `Connection`, main thread only: `connect(slot)` returns a `Connection`; `emit(args...)` delivers in connection order. During a delivery a slot disconnected (by itself or another) is not called later in it; a slot connected is first called by the next emit (a nested emit inside that delivery counts as the next emit); a nested emit is allowed (also destroying the `Signal` inside one: the outer delivery skips the rest); destroying the `Signal` skips the slots not yet called. A `Connection` that outlives its `Signal` is inert. `Connection` is move-only, a moved-from one is empty, move-assignment first disconnects what the target held, `disconnect()` is idempotent. `Signal` is neither copyable nor movable. Slot destructors run after the `Signal`'s storage is consistent, so they may connect to, disconnect from or destroy that `Signal`. `emit` takes `const Args&...`, so move-only argument types are not carried. `emit` may allocate (off the real-time path, §9.3). `connect`, `emit` and the disconnection of a slot assert in debug builds that they run on the thread that constructed the `Signal` (§9.3).
  - `Clock`, `Logger`, `LogLevel` as in §7.3, both non-copyable and non-movable. `SteadyClock` reads `std::chrono::steady_clock` as `TimePoint` nanoseconds. Doubles (`ms_foundation_doubles`): `ManualClock(start = TimePoint{})` with `advance(std::chrono::nanoseconds)` and `set(TimePoint)` (time moves only through them and never goes back, asserted; safe to read from any thread while one thread advances it); `RecordingLogger` with `entries()`, a copy of the (level, message) list in call order, safe to call from several threads.
  - `SpscQueue<T, Capacity>`: one producer thread (`tryPush`) and one consumer thread (`tryPop`); lock-free, no allocation after construction, `noexcept`. Holds exactly `Capacity` items; `Capacity` is a power of two and `T` trivially copyable and default-constructible (`static_assert`s), because what crosses a queue on the real-time path is plain data and the storage is a plain array. `tryPush(const T&)` [producer] returns `true`, or `false` when the queue is full: the newest item is dropped and `dropped()` [any thread] counts it (a lock-free `std::atomic<std::uint64_t>`, never reset). `tryPop()` [consumer] returns `std::optional<T>`, empty when the queue is empty. Items come out in push order. The two indices share a cache line (`ponytail:` comment: pad them if gate G3 shows the queue on the critical path).
  - `SnapshotSlot<T>`: `publish(std::shared_ptr<const T>)` [main; null is a precondition violation, `assert`] swaps the current snapshot under the spin lock and moves the previous one to a retired list; the lock is held only for the pointer swap, the growth of the retired list happens outside it, so `publish` may allocate. `acquire()` [any thread, `noexcept`] returns a `std::shared_ptr<const T>` copied under the same lock (held only for that copy, no allocation; a waiting thread spins and never yields, sleeps or blocks), null before the first `publish`. `collect()` [main] destroys the retired snapshots whose `use_count()` is 1 and returns how many it destroyed; a retired snapshot cannot be acquired any more, so a reader that holds one is never the last owner while the slot lives. Any number of readers. The destructor releases the current and the retired snapshots; a snapshot a reader still holds then dies on the reader's thread, so the owner closes the readers before it destroys the slot. `publish` and `collect` assert in debug builds that they run on the thread that constructed the slot (§9.3); a snapshot's destructor must not call `publish` or `collect` on its own slot (it may call `acquire`).
  - Test support in `ms_foundation_doubles` (not port doubles): `AllocationScope` (`CountingAllocator.h`), whose translation unit also replaces the global `operator new` and `operator delete` (plain, array, `nothrow`, over-aligned and sized forms, malloc-based) with versions that count per thread; the scope reports the allocations and deallocations made on its own thread since its construction, scopes nest, other threads are not seen. Every test executable that links `ms_foundation_doubles` runs on the replacement (the library's only object file defines `operator new`, which every executable references), whether or not it uses the scope; an over-aligned block is a larger `malloc` block, so AddressSanitizer loses up to the alignment in overflow precision behind it. A scope is created and read on one thread (asserted); it counts `operator new` and `operator delete` calls only, so `malloc`, platform allocators and other threads are outside a zero count. `stressIterations(default)` and `stressSeed()` (`StressConfig.h`) read `MS_STRESS_ITERATIONS` and `MS_STRESS_SEED` (TESTING.md §9).
- **Tests:** unit tests for every type; stress tests for `SnapshotSlot` and `SpscQueue` under ThreadSanitizer (label `stress`); contract suites `contract.Clock`, `contract.Logger`.

### 5.2 `midi` — domain
- **Purpose:** the typed MIDI message model and MIDI 1.0 byte encoding (REQ-ARCH-009, REQ-ARCH-010).
- **Responsibilities:** `MidiEvent` (kind, channel, index, value, value bit width, SysEx payload view); encoder and stream decoder between `MidiEvent` and bytes; stateful assemblers for 14-bit CC pairs and NRPN/RPN sequences; SysEx templates; the `MidiCodec` strategy.
- **Must not:** do I/O, know endpoints, ports, bindings or threads; allocate in encode/decode.
- **Types:** `MidiEvent`, `MessageKind`, `Channel`, `MidiCodec`, `Midi1Codec`, `MidiEncoder`, `MidiDecoder`, `Cc14Assembler`, `ParameterNumberAssembler` (NRPN/RPN), `SysExTemplate`, `EncodedBytes` (fixed capacity).
- **Depends on:** foundation.
- **Brief §12:** MIDI Engine.
- **Operations (T-013):**
  - `MidiEvent::noteOn`, `noteOff`, `polyPressure`, `controlChange`, `controlChange14`, `programChange`, `channelPressure`, `pitchBend`, `nrpn`, `rpn`, `sysEx`, `realtime`: static factories returning `Result<MidiEvent>`, one per row of MIDI_SPEC.md §3. Every parameter except `Channel` (the §3 struct) is `int`, so an out-of-range number is representable and callers holding a `std::uint8_t` or `std::uint16_t` pass it without a cast; `sysEx` takes `(const std::uint8_t*, std::uint32_t size, std::uint32_t totalSize)`.
  - Errors: category `midi` (§11), `path` = the parameter name (`channel`, `note`, `velocity`, `controller`, `parameter`, `pressure`, `program`, `value`, `bits`, `flags`, `status`, `size`, `totalSize`, `data`). Codes: `midi.<parameter>_out_of_range`; `midi.flags_invalid`, `midi.bits_invalid`, `midi.status_invalid`, `midi.total_size_invalid`; `midi.data_missing` (null `data` with `size` above 0), `midi.data_not_7bit` (a byte above 127, `F7` included). `kSysExMaxBytes` is 4096.
  - Flags: one `EventFlag` per call; which kinds accept which flag is the "Flags" column of the table in MIDI_SPEC.md §3. A flag not allowed gives `midi.flags_invalid`; `lsbPending`, `dataIncrement` or `dataDecrement` on `nrpn` or `rpn` with `bits` 7 gives `midi.bits_invalid` (path `bits`), and an increment or decrement event with a `value` other than 0 gives `midi.value_out_of_range`.
  - `realtime` accepts all six statuses (`F8`, `FA`, `FB`, `FC`, `FE`, `FF`); the rule that the app sends only `FA` to `FC` belongs to the encoder.
  - A default-constructed `MidiEvent` (a `noteOn` on channel 0) is filler for queues and arrays, not a valid event.
  - Only the error path allocates (the `Error` strings). §11 keeps `Error` off the midi-input thread, so the decoder and the assemblers call a factory only with values already in range; the success path is allocation-free.
  - `operator==` is deferred. When the round-trip tests add it, `sysEx` events compare their bytes, not the `data` pointer.
- **Operations (T-014):**
  - `MidiCodec` is a strategy (§7.4, not a port): `virtual Result<EncodedBytes> encode(const MidiEvent&) const`; T-015 adds decoding. `Midi1Codec` implements it by delegating to the `MidiEncoder` it owns; `MidiEncoder::encode` has the same signature and is stateless.
  - `EncodedBytes`: inline buffer of `kEncodedBytesCapacity` (514) bytes, `size_t size()`, `std::span<const std::uint8_t> bytes()`, and `push(std::uint8_t)` for encoders (asserts capacity in debug builds). Encoding allocates nothing on success.
  - The encoder relies on the factory invariants (MIDI_SPEC.md §3) and does not re-validate; it masks data bytes to 7 bits. `noteOff` carries the release velocity of the event (the app's producers pass 64, §4.1); the decoder's round trip (`noteOff` with value 0) needs it unchanged.
  - Encoded now (`MVP`): `noteOn`, `noteOff`, `controlChange`, `programChange`, `channelPressure`, `pitchBend`. `polyPressure`, `controlChange14`, `nrpn`, `rpn`, `sysEx` and `realtime` (the `V1` kinds) return an `Error` of category `unsupported`, code `midi.kind_unsupported`, path `kind`, until E-31.
- **Tests:** table-driven round-trip tests for every `MessageKind`; running status, interleaved real-time bytes, partial SysEx; assemblers fed byte sequences from `MIDI_SPEC.md`.

### 5.3 `design` — domain
- **Purpose:** design tokens and themes as data (`DESIGN_SYSTEM.md` §15.1).
- **Responsibilities:** token values, including the component tokens `component.<type>.<name>` of `DESIGN_SYSTEM.md` §3.5 as plain data (every anatomy dimension a painter uses comes from them); theme resolution; derived slot colours; contrast maths; built-in dark theme; accent palette; built-in icon path data.
- **Must not:** draw, know controls' anatomy, contain literal colours outside the token tables.
- **Types:** `Rgba`, `TokenId`, `TokenValue`, `Theme`, `ResolvedTheme`, `resolveTheme(const Theme&) -> Result<ResolvedTheme>`, `SlotColours` (base, dim, bright, onColor), `deriveSlotColours`, `contrastRatio`, `builtinDark()`, `IconSet`.
- **Depends on:** foundation.
- **Brief §12:** Theme and Design System.
- **Tests:** every token asserted against the tables of `DESIGN_SYSTEM.md`; contrast guarantees recomputed (REQ-UX-004).

### 5.4 `model` — domain
- **Purpose:** the immutable typed project document (REQ-ARCH-011, REQ-ARCH-021, REQ-DATA-027).
- **Responsibilities:** `Project`, `Page`, `Control` (id, type, name, property bag, style, bindings, children for containers), `Binding`, `LayoutVariant`, `Placement`, `Preset`, logical port declarations; all registry-independent semantic rules enforced in the factories — local invariants in the value-type factories, cross-references in one project-level factory `Project::create(...)` (ids unique in scope; references to ports, layout variants, placements→controls and preset values→controls resolve; nesting depth; range within the message resolution; message compatible with the binding's direction); each factory reports **every** violation as a `foundation::ValidationIssue` with the JSON Pointer path of the offending element (the model mirrors the JSON structure); queries and "with-" copy operations with structural sharing (`std::shared_ptr<const T>` for pages and controls).
- **Must not:** contain behaviour beyond queries and with-copies; know JSON, registries, values, threads or rendering.
- **Types:** `Project`, `Page`, `Control`, `ControlType` (type id), `PropertyBag`, `PropertyValue`, `Style` (typed, closed set of keys: the union over all control types), `Binding`, `BindingTarget`, `LayoutVariant`, `Placement`, `Preset`, `LogicalPortDecl`, ids `ProjectId`, `PageId`, `ControlId`, `BindingId`, `LayoutVariantId`, `LogicalPortId`, `PresetId`. Factories return `Result` (e.g. `Project::create(...) -> Result<Project>`; on failure the `Error` carries all issues). `Binding::valueKind() -> BindingValueKind { value, event, noteStream }` (`DATA_MODEL.md` §5.2, §5.3: `value` for value messages, `event` for messages sent on press only, `noteStream` for the keyboard binding form) gives `registry` a model-level vocabulary for compatibility checks. The factories also raise the warning `W_THEME_UNKNOWN_TOKEN` through `design`.
- **Depends on:** foundation, midi, design.
- **Brief §12:** Project Model.
- **Tests:** every invariant has a passing and a failing construction test asserting code and path; several violations in one document are all reported; with-copies leave the original unchanged and share untouched parts.

### 5.5 `registry` — domain
- **Purpose:** the catalogue of control types as data (REQ-ARCH-006, REQ-CFG-001, REQ-CTRL-017).
- **Responsibilities:** `ControlTypeDefinition` (type id, category, value channels, property descriptors with type, default and constraints, default and minimum size, capabilities; each value-channel declaration lists the `model::BindingValueKind`s it accepts: `noteEvents` channels accept `noteStream` only, `continuous`, `binary` and `gate` channels accept `value` and `event`); lookup by type id; the set of registered curve ids (`registerCurveId`, `curveIds()`; filled by `mapping::registerBuiltinCurves`, §14.3); every per-type rule as one pure function `validate(const model::Project&, const ControlTypeRegistry&) -> std::vector<foundation::ValidationIssue>` (stage 2b): the type is registered (`E_TYPE_NOT_SUPPORTED`, whether or not the format defines the type), `props` keys and values against the descriptors (an undeclared key has one code, whatever its release), `style` keys allowed for the type and their values, `bindings` only on types with value channels, `children` only on container types, binding `source` exists for the type, binding value kind accepted by the source, curve ids registered (`PropertyConstraint::registeredCurve`), minimum size. Descriptors have no `release` field and there is no build-features record: "not supported" means "not registered".
- **Must not:** contain behaviour beyond lookup and validation, rendering, or MIDI encoding logic; name `midi` types (compatibility is expressed through `model::BindingValueKind`).
- **Types:** `ControlTypeDefinition`, `ValueChannelDecl`, `PropertyDescriptor`, `PropertyConstraint`, `Capabilities`, `ControlCategory`, `ControlTypeRegistry`, `validate`.
- **Depends on:** foundation, model.
- **Brief §12:** Component Registry.
- **Tests:** registration, duplicate-id rejection, lookup; one fixture per registry-dependent validation code with expected issues and paths. `SchemaMatchesRegistry` lives in `tests/integration/` (it needs `controls`): for every registered type the schema defines the same `props` keys, value types, defaults and constraints, `style` keys and binding sources; the schema may define types and keys this build does not register.

### 5.6 `layout` — domain
- **Purpose:** geometry of pages (REQ-LAYOUT-004, -005, -006, -013, -014, -015).
- **Responsibilities:** resolve placements of a page for a layout variant and viewport into rectangles; fit modes `contain` and `stretch` as strategies; variant selection by device class; snapping, alignment and distribution; hit-test and paint order.
- **Must not:** know values, MIDI, JUCE or editing history.
- **Types:** `FitStrategy`, `ContainFit`, `StretchFit`, `ResolvedLayout`, `resolvePage(const model::Page&, LayoutVariantId, Size viewport, const FitStrategy&) -> ResolvedLayout`, `DeviceClass`, `selectVariant`, `snapToGrid`, `align`, `distribute`, `hitTest(const ResolvedLayout&, Point) -> std::optional<ControlId>`.
- **Depends on:** foundation, model.
- **Brief §12:** Layout Engine.
- **Tests:** property-style geometry tests (aspect ratio preserved in `contain`, full coverage in `stretch`), snapping and distribution tables, hit-test order with groups.

### 5.7 `mapping` — application logic
- **Purpose:** turn a project into an executable MIDI mapping.
- **Responsibilities:** `compile(const Project&, const ControlTypeRegistry&, const CurveRegistry&) -> Result<CompiledSurface>`: dense value-channel index, outgoing binding table, incoming lookup table, declared `cc14` pairs (`cc14Pairs()`), a `generation` number per compile; each control's `TransformChain` from its `props` (curve through a registered `ValueTransform`, steps, invert — there is no per-binding transform) followed by each binding's `RangeMapping`; relative-encoder modes as strategies; `CurveRegistry` (curve id → `ValueTransform`); the MIDI learn detector.
- **Range mapping:** `struct RangeMapping { std::uint16_t min; std::uint16_t max; }` (the binding's `range`, defaults the message's full range; `min > max` reverses) with `toRaw(double v) const -> std::uint16_t` (`MIDI_SPEC.md` §6.1 stages 1–2: scale, round half up, clamp), `toNormalised(std::uint16_t raw) const -> double` (§6.2 range inverse) and `noteVelocity(double v) const -> std::uint8_t` (`toRaw`, at least 1; only for `v > 0`, the engine sends note off at 0). Every `OutgoingBinding` and `IncomingMatch` holds one; all three are pure and stateless.
- **Must not:** hold runtime values, perform I/O or compute displayed values. `CompiledSurface` is immutable after compile; `LearnDetector` is the one stateful object here and is used on the main thread only (fed by `Engine::pullFrame`).
- **Types:** `CompiledSurface`, `ChannelIndex`, `BindingIndex`, `OutgoingBinding`, `IncomingMatch`, `Cc14Pair`, `RangeMapping`, `ValueTransform`, `TransformChain`, `CurveRegistry`, `registerBuiltinCurves`, `RelativeEncoding`, `RelativeEncodingRegistry`, `LearnDetector`, `LearnCandidate`.
- **Depends on:** foundation, midi, model, registry.
- **Brief §12:** MIDI Mapping Engine.
- **Tests:** compile fixtures from `docs/examples/`; transform forward/inverse property tests; every row of the `MIDI_SPEC.md` value tables; learn detector state transitions.

### 5.8 `routing` — application logic
- **Purpose:** connect logical ports to endpoints and move bytes (REQ-CONN-011 to REQ-CONN-017).
- **Responsibilities:** `PortMap` (logical port → endpoint references); `Router`: open/close, reconnect policy (identifier first, then name), per-input decode pipeline, source tagging (logical port, endpoint), port status; the declared 14-bit controller pairs as `Cc14Declarations` (value type: sorted fixed-capacity set of `{LogicalPortId, channel, msbController}`), replaced by `Router::setCc14Declarations(Cc14Declarations)` [main], which `application` calls after every compile (from `CompiledSurface::cc14Pairs()`) and every port-map change; the input pipeline reads it through routing's own `SnapshotSlot<Cc14Declarations>` (the snapshot hand-off of §9.3, no other lock); owns the MIDI I/O ports `EndpointDirectory`, `MidiSender`, `MidiReceiver`, `VirtualEndpointHost`.
- **Must not:** depend on JUCE; map values; call UI; allocate or lock on the input path.
- **Types:** `PortMap`, `EndpointRef` (identifier, name), `EndpointInfo`, `PortStatus`, `Router`, `InputPipeline`, `Cc14Declarations`, `RoutedMidiEvent`, `RoutedMidiHandler`, `RawMidiHandler`, `EndpointListener`, handles `InputHandle`, `OutputHandle`.
- **Depends on:** foundation, midi, model.
- **Brief §12:** MIDI Routing.
- **Tests:** reconnect matching tables, hot-plug sequences and status transitions against doubles; contract suites for its four ports.

### 5.9 `control_engine` — application logic
- **Purpose:** the live loop: gestures → values → mapping → outgoing events, and incoming events → values (REQ-MAP-002 to REQ-MAP-004, REQ-MAP-006 to REQ-MAP-009, REQ-PERF-003).
- **Responsibilities:** `ValueStore` (atomic normalised values, dirty flags, touched flags); `PointerEvent` (with `Modifiers`), `WheelEvent` and `KeyEvent` (V1, REQ-LAYOUT-010); double-tap detection (the engine keeps the last tap time and position per control and sets `BehaviorContext::doubleTap` on the second `down`; behaviours stay stateless across gestures); `ControlBehavior` interface; `BehaviorRegistry`; `Engine` that applies gestures, sends through the `MidiEventSink` port, applies incoming events with feedback and touch priority, runs learn, and produces the per-frame change set.
- **`ValueStore` operations (T-016):** channels are the plain indices `0..channelCount()-1` fixed at construction (from T-069 `mapping::ChannelIndex` assigns them); a channel out of range is a programming error. `ValueStore(channelCount)` [main] allocates; every other operation allocates nothing. `set(channel, value, origin)` [any thread] clamps to 0..1 (NaN becomes 0), records the origin and sets the channel's dirty bit; a channel that is already dirty only has its value replaced. `value(channel)`, `origin(channel)`, `isDirty(channel)`, `touched(channel)` and `channelCount()` [any thread] read. `setTouched(channel, bool)` [main] writes the touched flag; no other thread writes it, so an inbound write can never clear it (asserted in debug builds). `drainDirty(visitor)` [main, once per frame] calls `visitor(channel, value, origin)` for every dirty channel in ascending order, clears the bits and returns the count. A `set` that lands while a drain runs is reported by that drain or by the next, never lost, and can be reported by both with the same value; the visitor may call `set` but not `drainDirty`. "[main]" means the thread that constructed the store, asserted in debug builds. `ValueOrigin` has the kinds `none` (never written), `gesture`, `inbound(binding)` and `preset`, built by the factory calls `ValueOrigin::gesture()`, `::preset()` and `::inbound(binding)` (this document and `MIDI_SPEC.md` write `ValueOrigin::gesture` for short); `binding` is a `std::uint32_t` (the compiled binding index from T-069). Value and origin are separate atomics: until the next write of a channel the store can hold the value of one concurrent writer and the origin of another. The origin is display information only; no decision to send or to skip may be based on it. `PointerId` is `std::uint32_t` and `PointerKind` is `touch`, `mouse` or `pen`; `KeyEvent` and its types come with the V1 keyboard task.
- **Touch-priority repair:** the engine keeps, on the main thread, the last gesture value of every touched channel; `Engine::pullFrame` first rewrites every touched channel whose stored value differs from its gesture value (origin gesture, nothing sent), then collects dirty values. This repairs the bounded touch/inbound race of §9.3.
- **Must not:** depend on `routing` (it emits to `MidiEventSink`; `application` connects the sink to the router); know screens or JUCE.
- **Types:** `ValueStore`, `ValueOrigin`, `PointerEvent`, `PointerPhase`, `Modifiers`, `WheelEvent`, `KeyEvent`, `KeyCode`, `KeyPhase`, `PointerState`, `ControlBehavior`, `BehaviorContext`, `BehaviorOutput`, `BehaviorRegistry`, `Engine`, `EngineSnapshot`, `InboundEvent`, `OutgoingMidi`, `MidiEventSink`, `FrameChanges`.
- **Depends on:** foundation, midi, model, registry, mapping.
- **Brief §12:** Control Engine.
- **Tests:** gesture → MIDI scenarios with a recording sink; feedback, touch priority, no-send-back and dedup rules; stress test of concurrent `applyIncoming` and gestures under ThreadSanitizer.

### 5.10 `controls` — application logic
- **Purpose:** the built-in control types (REQ-CTRL-001 to REQ-CTRL-016; the label's text size, weight and alignment, REQ-CFG-025).
- **Responsibilities:** one definition and one behaviour per type; one registration function `registerBuiltinControls(registry::ControlTypeRegistry&, control_engine::BehaviorRegistry&)`.
- **Must not:** draw (display lists live in `presentation`), send MIDI, keep state across gestures outside `PointerState`.
- **Types:** per type `<Type>Definition()` and `<Type>Behavior` (e.g. `KnobBehavior`, `FaderBehavior`, `ButtonBehavior`, `XyPadBehavior`, `DrumPadBehavior`), `registerBuiltinControls`.
- **Depends on:** foundation, model, registry, control_engine.
- **Brief §12:** Control Engine (built-in types).
- **Tests:** per type: definition invariants; gesture tables (absolute/relative touch, sensitivity, momentary/toggle/trigger, multi-pointer independence).

### 5.11 `editing` — application logic
- **Purpose:** every operation that changes the document (REQ-EDIT-001 to REQ-EDIT-018).
- **Responsibilities:** `EditCommand` interface and concrete commands (pure functions document → new document, built through the `model` factories and checked with `registry::validate`; a command producing any error-severity issue fails and the history does not accept it); `DocumentHistory` (undo/redo over snapshots, gesture coalescing, ≥ 100 steps); `Selection`; clipboard of controls with id remapping on paste.
- **Must not:** perform I/O, know values or MIDI I/O, know screens; re-implement any validation rule (it uses the `model` factories and `registry::validate`, never `storage`).
- **Types:** `EditCommand`, commands such as `AddControlCommand`, `MoveControlsCommand`, `ResizeControlCommand`, `SetPropertyCommand`, `SetBindingCommand`, `DeleteControlsCommand`, `PasteControlsCommand`, `AddPageCommand`, `RenamePageCommand`, `MovePageCommand` (reorder; page ids unchanged), `DeletePageCommand` (fails on the last page), `SetGridCommand` (grid of a layout variant), `GroupControlsCommand` (V1), `AlignControlsCommand` (V1); `DocumentHistory`, `CoalesceKey`, `Selection`, `Clipboard`.
- **Depends on:** foundation, model, registry, layout.
- **Brief §12:** Surface Editor (logic).
- **Tests:** every command: result document, invariants kept, failure cases; history depth, coalescing, redo invalidation.

### 5.12 `storage` — application logic
- **Purpose:** every persisted file: projects, runtime state, device settings (REQ-DATA-013 to REQ-DATA-026, REQ-CONN-012).
- **Responsibilities:** `ProjectCodec` (JSON ↔ model); `Migrator` (ordered migrations over JSON); the read and structural validation stages on JSON (stages 0 and 1), type-independent only: for a control the common keys and their JSON types (`id`, `type`, `name`, `props` object, `style` object, `bindings` array with every binding checked in full, `children` array) — `storage` has no table of control types and never inspects the content of `props`; it maps `style` onto the typed `model::Style` and reports any key outside its closed set as `E_UNKNOWN_KEY`, while whether a style key is allowed for the control's type is a stage 2b rule of `registry::validate`; stage 1 includes `E_MESSAGE_NOT_SUPPORTED`, reported by `ProjectCodec` when a `message.type` valid in the schema has no `model::BindingTarget` alternative in this build (an MVP build has only the MVP message types); semantic validation by decoding through the `model` factories and then calling `registry::validate` (no rule re-implemented here); all issues (up to 100) are collected as `foundation::ValidationIssue` (severity, code, JSON Pointer path, message; `DATA_MODEL.md` §11.1) — any error fails the load with an `Error` carrying the issue list, warnings never block loading; the ports `ProjectRepository`, `RuntimeStateStore` and `SettingsStore` and their `std::filesystem` implementations with atomic writes (temporary file plus rename: protects against termination of the process, not against sudden power loss, because pure modules cannot call `fsync`; RISKS.md U29); `DeviceSettings` as plain data (`DATA_MODEL.md` §9.2).
- **Library exchange (ADR-21):** `ExchangeLock` (port) with an RAII `ExchangeGuard`; `syncExchange` (three-way merge of the app library and the plug-in exchange folder against a ledger of FNV-1a-64 file hashes, pure and idempotent, all under one lock); `GuardedProjectRepository` (a `ProjectRepository` for plug-in instances: base hash of every project it loaded, saved or listed, a stale save becomes a copy "<name> (AUM)", a stale remove is refused, `noteBase`, `placementOf`). Layout and rules: DATA_MODEL §9.3.
- **Must not:** let nlohmann/json types or exceptions leave the module (headers in `include/` never include nlohmann); interpret endpoints or build port maps (`DeviceSettings` holds endpoint references as data only).
- **Types:** `ProjectCodec`, `Migrator`, `Migration` (private), `ProjectRepository`, `FileProjectRepository`, `LoadedProject` (project + warning issues), `ProjectSummary` (id, name, optional `modifiedAt` from `meta.modifiedAt`; nothing else), `RuntimeState`, `RuntimeStateStore`, `FileRuntimeStateStore`, `DeviceSettings`, `StoredEndpointRef`, `SettingsStore`, `FileSettingsStore`, `ExchangeLock`, `ExchangeGuard`, `ExchangeLedger`, `GuardedProjectRepository`, `kCurrentSchemaVersion`. The file stores take their directory as a constructor argument from the composition root.
- **Depends on:** foundation, midi, design, model, registry; nlohmann/json (private).
- **Brief §12:** Project Storage.
- **Tests:** byte-identical round trip of both examples, `encode(decode(f)) == f`; one fixture per migration; one fixture per read and structural validation code, plus end-to-end fixtures showing that model and registry issues surface with their paths (REQ-DATA-026); warnings do not block loading; newer-version refusal (REQ-DATA-023); settings file round trip and invalid-file handling; atomic write integration test.

### 5.13 `diagnostics` — application logic
- **Purpose:** observability without disturbing the live path (REQ-MAP-010).
- **Responsibilities:** `MidiMonitor` (one lock-free ring per producer for in/out entries, bounded, drop counter); log sinks implementing `Logger`. `MonitorEntry` is fixed-size and trivially copyable and carries no `model` ids: besides time, direction, port and endpoint indices and the event, it holds the compiled binding index (`std::uint32_t`, or none) and the `CompiledSurface` generation. `application` writes them: `InboundDispatcher` takes them from the result of `Engine::applyIncoming` (first matched binding), `RouterSink` from `OutgoingMidi`. `MonitorModel` resolves index and generation to control and binding names once per frame when it drains the rings; an entry of a generation that is no longer current is shown without a name.
- **Must not:** format for display (presentation does), block producers, allocate on record.
- **Types:** `MidiMonitor`, `MonitorEntry`, `Direction`, `ProducerSlot`, `RingLogSink`, `StreamLogSink`.
- **Depends on:** foundation, midi.
- **Brief §12:** Diagnostics.
- **Tests:** ordering per producer, overflow accounting, merge by time; stress test under ThreadSanitizer.

### 5.14 `application` — application logic
- **Purpose:** the use cases and their wiring (Application Core).
- **Responsibilities:** application state machine (library, Edit Mode, Performance Mode); project lifecycle and autosave; runtime state save/restore; wiring of `Engine`, `Router` and `MidiMonitor` (`RouterSink`, `InboundDispatcher`); device-local settings in use: reads `storage::DeviceSettings` and builds the `routing::PortMap`, writes changes back through `storage::SettingsStore`; owns the platform ports `AppPaths`, `Scheduler`, `KeepAwake`, `Haptics`, `BluetoothMidiUi`, `BluetoothPeripheral`, `NetworkMidiSession`, `FileExchangeUi`; exposes one facade, `AppFacade`, to `presentation`. Besides `openProject(id)` (flow d), `AppFacade::openProjectFromMemory(model::Project)` opens a project held in memory (milestone M1 and tests): no `ProjectRepository` read; `registry::validate` runs as in flow (d) and any error-severity issue returns an `Error{validation}`; then flow (d) continues from step 3 with values from control defaults. Autosave then treats it like any open project.
- **Must not:** contain screen logic or text formatting; know JUCE or JSON; hold global state.
- **Types:** `AppFacade`, `AppMode` (`std::variant<LibraryMode, EditMode, PerformanceMode>`), `ProjectSession`, `Autosaver`, `RouterSink`, `InboundDispatcher`, `UserNotice`, `BuildInfo` (version, build, licence notices; supplied by `app`), the seven platform port interfaces.
- **Depends on:** all domain and all application-logic modules above.
- **Brief §12:** Application Core, Platform Abstraction (ports).
- **Tests:** use-case scenarios through `AppFacade` with all ports as doubles and a `ManualScheduler` + `ManualClock` (deterministic autosave, suspend/resume, hot-plug, mode switching).

### 5.15 `presentation` — presentation
- **Purpose:** everything the user sees, as testable data (REQ-ARCH-014, REQ-ARCH-015, REQ-QUAL-007).
- **Responsibilities:** presentation models for every screen (library, editor canvas, inspector, binding editor, connections, monitor, settings, performance surface); `SettingsModel` edits the default endpoints of the device settings and shows app version, build, project format version (`storage::kCurrentSchemaVersion`) and the licence notices of bundled components (from `application::BuildInfo`, injected by `app`); gesture recognition for the editor and for the Performance Mode exit gesture; keyboard focus in Performance Mode (V1): `PerformanceSurfaceModel` holds the focused control and routes `KeyEvent`s to it; per control type a painter that produces a static and a dynamic `DrawList` from `StaticPaintInput` and `DynamicPaintInput` (§7.4), which `PerformanceSurfaceModel` fills from model, registry, resolved theme, values and `SurfaceAnimator`; the displayed value text (from `displayMin`, `displayMax`, `decimals`, `unit` and the channel value); static-cache keys (DESIGN_SYSTEM R3); user-facing text for errors.
- **Must not:** include JUCE or any platform header; draw pixels; call ports directly (only through `AppFacade`).
- **Types:** `LibraryModel`, `EditorCanvasModel`, `InspectorModel`, `BindingEditorModel`, `ConnectionsModel`, `MonitorModel`, `SettingsModel`, `PerformanceSurfaceModel`, `NoticeModel`; `DrawList`, `DrawCommand`, `Paint` (`Fill`/`Stroke`), `FontSpec`, `ControlVisualState`, `SizeClass`, `TextAlign`, `StaticPaintInput`, `DynamicPaintInput`, `SurfaceAnimator`, `ControlPainter`, `PainterRegistry`, `registerBuiltinPainters`, `toText(const DrawList&)`.
- **Depends on:** application and every module below it.
- **Brief §12:** Surface Renderer (geometry, state), Surface Editor (models).
- **Tests:** screen models driven through a real `AppFacade` with port doubles; display-list text snapshots per control type × anatomy × visual state (idle, touched, feedback) × value, and at fixed animation progress points (REQ-QUAL-007); learn-armed and selected overlays are covered by golden images only.

### 5.16 `midi_juce` — adapter
- **Purpose:** MIDI I/O through JUCE (Transport Adapters).
- **Responsibilities:** implement `EndpointDirectory`, `MidiSender`, `MidiReceiver`, `VirtualEndpointHost` with `juce::MidiInput`/`juce::MidiOutput`, `MidiDeviceListConnection` and the disconnection listener; pass raw bytes only.
- **Must not:** decode or interpret MIDI (REQ-ARCH-009); include JUCE GUI modules; call `application`.
- **Types:** `JuceMidiBackend` (implements the four ports).
- **Depends on:** foundation, midi, routing; JUCE non-GUI modules (`juce_core`, `juce_events`, `juce_audio_basics`, `juce_audio_devices`).
- **Brief §12:** Transport Adapters.
- **Tests:** the four routing contract suites against the real backend on macOS; virtual-port loopback soak (REQ-QUAL-006, REQ-NFR-005).

### 5.17 `platform_apple` — adapter
- **Purpose:** Apple APIs JUCE does not cover (REQ-CONN-003, REQ-CONN-005, REQ-CONN-008, REQ-ARCH-022).
- **Responsibilities:** `NetworkMidiSession` via `MIDINetworkSession`; `BluetoothPeripheral` (V1) via `CABTMIDILocalPeripheralViewController`; on Apple platforms the four routing ports straight over CoreMIDI, because JUCE 9 leaves every endpoint of a multi-group UMP device (the network session among them) out of its `MidiInput`/`MidiOutput` lists (device finding 2026-12-21).
- **Must not:** use JUCE; contain logic beyond API translation.
- **Types:** `AppleNetworkMidiSession`, `AppleHaptics`, `AppleBluetoothPeripheral`, `CoreMidiBackend`, `resolveAppGroup` (`AppGroup.h`: the App Group id of the process: the compiled `MS_APP_GROUP_ID`, or the `<id>.<TEAM>` entry of the Info.plist array `ALTAppGroups` when AltStore re-signed the app), `FileExchangeLock` (`flock` on a lock file in the exchange folder; `LOCK_NB` retried every 10 ms until a 1 s deadline, then an error; a `.mm` file on purpose: a `.cpp` makes the target multi-language and the Xcode generator then drops `-fobjc-arc`).
- **Depends on:** foundation, routing, application, storage; Apple system frameworks (CoreMIDI, CoreAudioKit, UIKit/AppKit) through Objective-C++ `.mm` files.
- **Brief §12:** Platform Abstraction, Transport Adapters.
- **Tests:** contract suites `contract.NetworkMidiSession`, `contract.BluetoothPeripheral` where automatable on macOS; device scenarios otherwise (REQ-QUAL-011).

### 5.18 `ui_juce` — adapter
- **Purpose:** the JUCE user interface and JUCE-backed platform services.
- **Responsibilities:** one generic `ControlView` (static layer cached as an image, dynamic layer repainted, forwards pointer events); `DrawListRenderer`; `MsLookAndFeel` built from tokens; screens as thin views over presentation models; `EditorOverlay`, `AppChrome`; per-frame tick via VBlank; Performance Mode window chrome on iPadOS and iOS: while `PerformanceView` is shown, hide the status bar, let the home indicator auto-hide and defer system edge gestures on all edges (REQ-PERF-001, REQ-PERF-007) — through JUCE's kiosk mode only; `ui_juce` never contains Objective-C++. Whatever kiosk mode does not cover (Stage 0 check, RISKS.md U27, device scenario DT-19) is decided then by an ADR: a limitation documented in PLATFORM_SUPPORT.md, or a new port in `application` implemented by `platform_apple`; implementations of `AppPaths`, `Scheduler`, `KeepAwake`, `FileExchangeUi` and `BluetoothMidiUi` (JUCE's BLE central pairing dialogue). `UiDeps::hosted` (constructor-injected, set by `PluginRoot`) switches the views to the plug-in's reduced surface (UI_UX_SPEC §9, Hosted); popups and alerts take the editor's own look, never the process default.
- **Must not:** contain any per-control-type code (REQ-ARCH-006), any decision a presentation model can make, literal colours or sizes (DESIGN_SYSTEM P5).
- **Types:** `ControlView`, `DrawListRenderer`, `MsLookAndFeel`, `EditorOverlay`, `AppChrome`, `MainWindow`, `LibraryView`, `EditorView`, `InspectorView`, `BindingEditorView`, `ConnectionsView`, `MonitorView`, `SettingsView`, `PerformanceView` (forwards key presses as `KeyEvent`s, V1), `JuceAppPaths`, `JuceScheduler`, `JuceKeepAwake`, `JuceFileExchangeUi`, `JuceBluetoothMidiUi`.
- **Depends on:** presentation and public types of lower modules; JUCE GUI modules.
- **Brief §12:** Surface Renderer and Surface Editor (views), Theme and Design System (LookAndFeel).
- **Tests:** golden images through `DrawListRenderer` (REQ-QUAL-008); contract suites for its port implementations; frame-time harness for G2.

### 5.19 `app` — composition
- **Purpose:** build and start the application.
- **Responsibilities:** `main` (JUCE application class), `CompositionRoot` that constructs every object and injects dependencies through constructors; bundle and plist configuration. A second root builds the AUv3 plug-in (ADR-21): `PluginRoot` (one per plug-in instance: its own `AppFacade`, `Router` over a `HostMidiBackend`, `Engine`, settings and state stores; the library is the exchange folder behind a `GuardedProjectRepository`, or an own library when the App Group is unavailable), `PluginProcessor` (JUCE `AudioProcessor`: `processBlock` on the render thread, a 30 Hz timer for frames while no editor draws, the session blob) and `PluginEditor` (the `ModeRoot` with `UiDeps::hosted`). `ModeRoot` (view per mode, notices, deferred swap) is shared by `MainWindow` and `PluginEditor`; `LibrarySync` runs the app's library sync (§5.12, DATA_MODEL §9.3). These classes live in `ms_app`, so macOS tests build them; `app/plugin/PluginMain.cpp` holds only `createPluginFilter()` and belongs to the plug-in target `MidiSurfacePlugin`.
- **Must not:** contain logic; create singletons, service locators or global mutable state.
- **Types:** `MidiSurfaceApplication`, `CompositionRoot`, `ModeRoot`, `LibrarySync`, `PluginRoot`, `PluginProcessor`, `PluginEditor`.
- **Depends on:** everything.
- **Brief §12:** Application Core (composition).
- **Tests:** a smoke test that constructs `CompositionRoot` with the macOS backends and shuts down cleanly (integration); `PluginProcessorTest` drives the processor without a host (a `MidiBuffer` and a fake play head): CC in, pointer to CC out at offset 0, host transport to `live.synced`, no thru, the state blob round trip, independent instances, the 30 Hz frames, the hosted flags.

### 5.20 `midi_host` — adapter
- **Purpose:** the AUv3 host MIDI bus as the app's MIDI I/O (ADR-21).
- **Responsibilities:** implement `EndpointDirectory` (empty list), `MidiSender`, `MidiReceiver` and `VirtualEndpointHost` so the unchanged `Router` works inside the plug-in: `createSource` is the host MIDI out, `createDestination` stores the handler fed from the host MIDI in. `send` (main) queues a `Packet` (at most 16 bytes) in an `SpscQueue` of 1024; a larger packet, a full queue, or a host that has not pulled for 100 ms (stale-pull guard) gives `failed`. The render thread calls `pushIncoming` (it takes the role of "midi-input") and `pullOutgoing` once per block; `MidiReceiver::close` waits until no callback runs. `pullOutgoing` drops backlog note-ons (velocity above 0) when the previous pull is more than 100 ms old. `HostClock` turns `{playing, ppqStart, bpm, blockSeconds}` into FA on a stopped→playing edge or any jump of `ppqStart` away from the previous block's end by more than 1/24 beat, and one F8 per 1/24 boundary in [ppqStart, ppqEnd) (at most 96 per block; non-finite or non-positive input sends nothing); nothing while stopped. The adapter is driven by `PluginProcessor::processBlock` (§5.19).
- **Must not:** include JUCE or OS headers; allocate or lock on the render side; interpret MIDI.
- **Types:** `HostMidiBackend` (implements the four ports), `Packet`, `HostClock`, `HostTransport`.
- **Depends on:** foundation, midi, routing.
- **Tests:** send→pull bytes and order, full queue, over-long packet, stale-pull guard, close waits for the callback, `Router` over the backend in both directions, `HostClock` cases, a two-thread stress test (1e6 packets, TSan).

---

## 6. Dependency rules and enforcement

### 6.1 Matrix

A module may include public headers only of the modules listed; CMake links only these; anything else fails to build.

| Module | Layer | May depend on |
|---|---|---|
| `foundation` | domain | — |
| `midi` | domain | foundation |
| `design` | domain | foundation |
| `model` | domain | foundation, midi, design |
| `registry` | domain | foundation, model |
| `layout` | domain | foundation, model |
| `mapping` | application logic | foundation, midi, model, registry |
| `routing` | application logic | foundation, midi, model |
| `control_engine` | application logic | foundation, midi, model, registry, mapping |
| `controls` | application logic | foundation, model, registry, control_engine |
| `editing` | application logic | foundation, model, registry, layout |
| `storage` | application logic | foundation, midi, design, model, registry; third-party nlohmann/json (private) |
| `diagnostics` | application logic | foundation, midi |
| `application` | application logic | all domain modules and all application-logic modules above |
| `presentation` | presentation | application and every module below it |
| `midi_juce` | adapter | foundation, midi, routing; JUCE non-GUI modules (through `ms_juce`) |
| `midi_host` | adapter | foundation, midi, routing |
| `platform_apple` | adapter | foundation, routing, application, storage; Apple system frameworks (link items `-framework <Name>`) |
| `ui_juce` | adapter | presentation and public types of lower modules; JUCE GUI modules (through `ms_juce`) |
| `app` | composition | everything; JUCE (through `ms_juce`, ADR-01); the bundled fonts as BinaryData target `ms_fonts` (private, ADR-20) |

### 6.2 Rules

1. Pure modules (domain, application logic, presentation) use ISO C++20 and the standard library only: no platform `#if`/`#ifdef`, no JUCE, no Objective-C, no OS headers (REQ-ARCH-001, REQ-QUAL-013).
2. A module's public headers may include only its own headers, standard headers and public headers of its allowed dependencies. Third-party headers stay in `src/` (nlohmann/json in `storage`), except JUCE in adapter headers.
3. No cycles. A module never includes another module's `src/` or `tests/`.
4. Test targets may additionally link Catch2, `tests/contract/` suites and `ms_<name>_doubles` of the modules they are allowed to depend on.
5. Changing the matrix requires an ADR and updates of §6.1 and `cmake/ModuleMatrix.cmake` in the same change.

### 6.3 CMake helper

The matrix has one machine-readable copy, `cmake/ModuleMatrix.cmake`, which mirrors §6.1:

```cmake
# cmake/ModuleMatrix.cmake  (one entry per module; order = layer order)
ms_matrix_entry(foundation     LAYER domain            DEPENDS "")
ms_matrix_entry(midi           LAYER domain            DEPENDS foundation)
ms_matrix_entry(mapping        LAYER application_logic DEPENDS foundation midi model registry)
ms_matrix_entry(storage        LAYER application_logic DEPENDS foundation midi design model registry
                               THIRD_PARTY_PRIVATE nlohmann_json::nlohmann_json)
ms_matrix_entry(midi_juce      LAYER adapter           DEPENDS foundation midi routing
                               THIRD_PARTY juce::juce_audio_devices)
# ... every row of §6.1
```

Each module's `CMakeLists.txt` declares itself with one call:

```cmake
ms_add_module(NAME mapping)                        # pure modules
ms_add_module(NAME midi_juce OBJCXX OFF)           # adapters; OBJCXX ON only for platform_apple
```

The root adds modules with `ms_add_modules_from(<dir> <layers...>)`, which calls `add_subdirectory` for every matrix module whose `<dir>/<name>/CMakeLists.txt` exists, in matrix order; modules not yet present are skipped, but a folder under `<dir>` with a `CMakeLists.txt` that is not a matrix module of those layers is a configure error.

`ms_add_module` (in `cmake/MsModule.cmake`):

- creates `ms_<name>` and alias `ms::<name>`; `include/` PUBLIC, `src/` private;
- links `ms_<dep>` PUBLIC as the matrix says; third-party libraries of the row are linked PRIVATE and, for `THIRD_PARTY` (not `THIRD_PARTY_PRIVATE`), their include paths and compile definitions are re-exported as INTERFACE; the rows of `midi_juce`, `ui_juce` and `app` name `ms_juce` (below), never a JUCE module; a row flagged `APPLE_FRAMEWORKS` (`platform_apple` only, mirroring §6.1) may also link items of the form `"-framework <Name>"` in its module's own `CMakeLists.txt`, which every other row may not; a module missing from the matrix is a configure error, and so is any link of `ms_<name>` to a library outside its matrix row, checked at the end of configure (also when a module's own `CMakeLists.txt` adds it) and a third-party target that does not exist; `OBJCXX ON` is refused for every module but `platform_apple`, and the root enables `OBJC OBJCXX` at file scope on Apple hosts;
- supports incremental build-up: modules are added in matrix order, and a matrix dependency is linked only if its target already exists, so adding a later module never changes this helper or an earlier module's `CMakeLists.txt`; `adapters/` and `app/` are skipped when `MS_CORE_ONLY=ON`;
- applies warnings (§15.2) and the preset's cache variables `MS_SANITIZER` and `MS_COVERAGE` (§15.4) as compile and link options of `ms_<name>`, `ms_<name>_doubles` and `ms_<name>_tests`;
- only when `BUILD_TESTING` is `ON`: builds `ms_<name>_doubles` from `tests/doubles/` and `ms_<name>_tests` from `tests/*.cpp` with `Catch2::Catch2WithMain`, registered by `catch_discover_tests(... TEST_PREFIX "<name>." ADD_TAGS_AS_LABELS)`: every Catch2 tag becomes a CTest label (`unit`, `contract`, `stress`, `integration`, `adapter`, `snapshot`, ids);
- gives `ms_<name>_tests` the include path `tests/contract/` of the repository (the contract suites of §7.1) and links the thread library, so any test target can instantiate a contract suite;
- writes `<build>/ms_module_manifest.txt` (module, layer, allowed dependencies, source roots) for the architecture test: one line per added module, four columns separated by one space: `<module> <layer> <dependencies comma-separated, - if none> <source roots comma-separated, relative to the source root>`, for example `midi domain foundation modules/midi/include,modules/midi/src`.

**JUCE is built once.** `cmake/MsJuce.cmake`, included by the root right after `add_subdirectory(external/JUCE juce SYSTEM)` (never with `MS_CORE_ONLY=ON`), defines the static library `ms_juce`: it links the JUCE modules listed in `MS_JUCE_MODULES` PRIVATE (default `juce_core`, `juce_events`, `juce_audio_basics`, `juce_audio_devices`, `juce_graphics`, `juce_gui_basics`, `juce_audio_utils`), carries none of the project's warning or coverage flags (JUCE sources are not our own code, §15.2) but the `MS_SANITIZER` flags, exports its include directories as `SYSTEM INTERFACE` and its compile definitions as `INTERFACE` (JUCE's documented pattern for static libraries), and is `EXCLUDE_FROM_ALL`, so it compiles only once a target links it. A `midi_juce`, `ui_juce` or `app` task that needs another JUCE module adds it to `MS_JUCE_MODULES` in `cmake/MsJuce.cmake`; this is within that task's scope. Which JUCE headers a module may include is not a linking matter: the architecture test enforces it (AR-2, AR-3).

CMake alone cannot enforce the matrix: PUBLIC linkage is transitive, so `layout` (allowed: foundation, model) sees the include path of `midi` through `model`. The architecture test closes this gap.

### 6.4 Architecture test

`tests/architecture/` builds `tests_architecture`, a Catch2 program in C++20 (`std::filesystem`, `std::regex`; no extra tool dependency), run by CTest on every preset. It reads the manifest and scans `modules/`, `adapters/` and `app/`: every file under the folder of each manifest module, in every subfolder, whatever its extension (only `CMakeLists.txt`, `*.cmake`, `*.md`, `*.txt` and `*.json` are skipped). In a module's test folders (`tests/`, `tests/doubles/`, `compile_fail/`) the module's own rules apply, with two additions: Catch2 headers are allowed, and so are the doubles of the modules its matrix row allows. Include paths are normalised (`./`, `..`) and a path that reaches another module's files is checked like `<ms/X/...>`; JUCE, `nlohmann` and OS names are matched on any path component (OS headers case-insensitively). `tools/` and the root `tests/` folder are composition-level code and stay outside AR-1 to AR-10. A manifest line that cannot be read (wrong column count, unknown layer, missing module folder) is a violation, and the repository case fails if it scanned no module or no file. Each failure names file, line and rule.

| Rule | Check | Requirement |
|---|---|---|
| AR-1 | `#include <ms/X/...>` in module M only if X = M or X is an allowed dependency of M | REQ-ARCH-002 |
| AR-2 | No `<juce_*` or `JuceHeader.h` include in pure modules | REQ-ARCH-001 |
| AR-3 | JUCE GUI modules (`juce_graphics`, `juce_gui_basics`, `juce_gui_extra`, `juce_audio_utils`, `juce_opengl`) only in `ui_juce` and `app` | REQ-ARCH-020 |
| AR-4 | No OS or Apple headers (`<CoreMIDI/`, `<Foundation/`, `<UIKit/`, `<AppKit/`, `<CoreAudioKit/`, `<windows.h>`, `<unistd.h>`, `<pthread.h>`, `<dispatch/`) in pure modules; CoreMIDI headers and `.mm` files only in `platform_apple` | REQ-ARCH-022, REQ-ARCH-024 |
| AR-5 | `nlohmann/` only under `modules/storage/src/` | REQ-ARCH-023 |
| AR-6 | No conditional compilation on `__APPLE__`, `_WIN32`, `_MSC_VER`, `__ANDROID__`, `__linux__`, `TARGET_OS_*`, `JUCE_*` in pure modules | REQ-QUAL-013 |
| AR-7 | `midi`, `routing` and `midi_juce` have no path to `presentation` or `ui_juce` in the manifest graph | REQ-ARCH-008 |
| AR-8 | The manifest graph is acyclic and every edge points to the same or an inner layer | REQ-ARCH-002 |
| AR-9 | Every port listed in `tests/architecture/ports.txt` (one name per line, mirroring §7.2; the task that adds a port adds its line) has `tests/contract/<Port>Contract.h`, has a double (a class under a module's `tests/doubles/` that derives from it), and every class in the non-test sources and doubles that derives directly from it has a test case named `contract.<Port>: <Class>` (that literal occurs in a `.cpp` or `.mm` file of the module that holds the class); each missing item is its own violation, at the class for the third; a port that refines a port is exempt from the third, a base in `std`, `juce`, `Catch` or `nlohmann` is never a port, and a class head the scan does not recognise passes (its limits are listed in the comment at `findClassHeads`) | REQ-QUAL-005 |
| AR-10 | Every module has a `tests/` folder with at least one test file; the composition layer (`app`) is exempt, its tests are in `tests/integration/` (§15.6) | REQ-QUAL-001 |

Self-test: `tests/architecture/fixtures/` holds a miniature tree with one deliberate violation per rule; the test asserts each is detected.

The header and macro names in AR-4 and AR-6 are the enforced set, not a list of every platform name. Other platform-specific code in a pure module is caught by building the pure modules with three compilers (§15.4, the `core-*` presets).

---

## 7. Ports catalogue

### 7.1 Conventions

- A port is an abstract class with a public virtual destructor, non-copyable, in its owner's public headers (`include/ms/<owner>/<Port>.h`). Implementations live in an outer module, except where a pure standard-library implementation exists (`SteadyClock`, `FileProjectRepository`, `FileRuntimeStateStore`, `FileSettingsStore`). The file stores receive their directories through their constructors; `app` takes them from `AppPaths`.
- Fallible operations return `Result`; operations on the real-time path return a status enum and are `noexcept`.
- Every operation has a thread annotation in its header comment: `// Thread: main`, `any`, `io-worker`, or `midi-input`.
- Each port has one contract suite, `tests/contract/<Port>Contract.h`, exposing `template <class Factory> void run<Port>Contract(Factory makeSubject)`; Catch2 tags `[contract][<Port>]`. Every implementation, real or double, instantiates it in its owner's test target in a test case named `contract.<Port>: <Implementation>` (REQ-QUAL-005). Real adapters run their suites on macOS.

### 7.2 Summary

| Port | Owner | Purpose | Threading contract | Real implementation | Test double | Contract suite |
|---|---|---|---|---|---|---|
| `Clock` | foundation | Monotonic time | any thread incl. MIDI input; `noexcept`, no allocation | `foundation::SteadyClock` | `ManualClock` | `contract.Clock` |
| `Logger` | foundation | Developer log | main and io-worker only; never MIDI input | `diagnostics::RingLogSink`, `diagnostics::StreamLogSink` | `RecordingLogger` | `contract.Logger` |
| `EndpointDirectory` | routing | List endpoints, notify changes | main; listener invoked on main | `midi_juce::JuceMidiBackend`; on Apple `platform_apple::CoreMidiBackend`; in the AUv3 plug-in `midi_host::HostMidiBackend` | `FakeEndpointDirectory` | `contract.EndpointDirectory` |
| `MidiSender` | routing | Open outputs, send bytes | main (G3 fallback: one sender thread); never concurrently per handle | `midi_juce::JuceMidiBackend`; on Apple `platform_apple::CoreMidiBackend`; in the AUv3 plug-in `midi_host::HostMidiBackend` | `RecordingMidiSender` | `contract.MidiSender` |
| `MidiReceiver` | routing | Open inputs, deliver bytes | open/close on main; handler on backend thread, serialised per handle; no callback after `close` returns | `midi_juce::JuceMidiBackend`; on Apple `platform_apple::CoreMidiBackend`; in the AUv3 plug-in `midi_host::HostMidiBackend` | `ScriptedMidiReceiver` | `contract.MidiReceiver` |
| `VirtualEndpointHost` | routing | Publish the app's virtual source and destination | main | `midi_juce::JuceMidiBackend`; on Apple `platform_apple::CoreMidiBackend`; in the AUv3 plug-in `midi_host::HostMidiBackend` | `FakeVirtualEndpointHost` | `contract.VirtualEndpointHost` |
| `MidiEventSink` | control_engine | Outgoing typed events | main (G3 fallback: enqueue only); `noexcept` | `application::RouterSink` | `RecordingMidiEventSink` | `contract.MidiEventSink` |
| `ProjectRepository` | storage | Project library persistence | io-worker only, never concurrent | `storage::FileProjectRepository` | `InMemoryProjectRepository` | `contract.ProjectRepository` |
| `RuntimeStateStore` | storage | State file per project | io-worker only, never concurrent | `storage::FileRuntimeStateStore` | `InMemoryRuntimeStateStore` | `contract.RuntimeStateStore` |
| `SettingsStore` | storage | Device settings file (`DATA_MODEL.md` §9.2) | io-worker only, never concurrent | `storage::FileSettingsStore` | `InMemorySettingsStore` | `contract.SettingsStore` |
| `AppPaths` | application | Data directories | any; immutable after construction | `ui_juce::JuceAppPaths` | `TempDirAppPaths` | `contract.AppPaths` |
| `Scheduler` | application | Main-thread dispatch, I/O worker, timers | `postToMain`, `runInBackground` from main or io-worker; never MIDI input | `ui_juce::JuceScheduler` | `ManualScheduler` | `contract.Scheduler` |
| `KeepAwake` | application | Keep display awake (REQ-PERF-008) | main | `ui_juce::JuceKeepAwake` | `FakeKeepAwake` | `contract.KeepAwake` |
| `Haptics` | application | Taptic feedback for a pointer event (`control_engine::Feel`); `NoHaptics` where unavailable (fast track) | main | `platform_apple::AppleHaptics` (iPhone only), `application::NoHaptics` | `RecordingHaptics` | — |
| `BluetoothMidiUi` | application | BLE central pairing dialogue (MVP, REQ-CONN-004) | main; completion on main | `ui_juce::JuceBluetoothMidiUi` | `FakeBluetoothMidiUi` | `contract.BluetoothMidiUi` |
| `BluetoothPeripheral` | application | Offer the app as a BLE MIDI peripheral (V1, REQ-CONN-005) | main; completion on main | `platform_apple::AppleBluetoothPeripheral` | `FakeBluetoothPeripheral` | `contract.BluetoothPeripheral` |
| `NetworkMidiSession` | application | RTP-MIDI session control (REQ-CONN-003) | main; state changes reported on main | `platform_apple::AppleNetworkMidiSession` | `FakeNetworkMidiSession` | `contract.NetworkMidiSession` |
| `ExchangeLock` | storage | Exclusive lock on the exchange folder (`lock()` returns `Result`, `unlock()`, RAII `ExchangeGuard`), held inside one main-thread call only | main | `platform_apple::FileExchangeLock` (`flock`) | `MutexExchangeLock` (storage tests) | — (`FileExchangeLockTests`: two descriptors exclude each other) |
| `FileExchangeUi` | application | Import picker, export/share | main; completion on main | `ui_juce::JuceFileExchangeUi` | `ScriptedFileExchangeUi` | `contract.FileExchangeUi` |

### 7.3 Operations

```cpp
namespace ms::foundation {
class Clock {
public:
    virtual ~Clock() = default;
    [[nodiscard]] virtual TimePoint now() const noexcept = 0;          // Thread: any
};
enum class LogLevel { debug, info, warning, error };
class Logger {
public:
    virtual ~Logger() = default;
    virtual void log(LogLevel level, std::string_view message) = 0;  // Thread: main, io-worker
};
}

namespace ms::routing {
struct EndpointInfo { EndpointRef ref; Direction direction; bool ownVirtual; };
class EndpointListener {                      // callback interface
public:
    virtual ~EndpointListener() = default;
    virtual void endpointsChanged() = 0;      // Thread: main
};
class EndpointDirectory {
public:
    virtual ~EndpointDirectory() = default;
    [[nodiscard]] virtual std::vector<EndpointInfo> list() const = 0;   // Thread: main
    virtual void setListener(EndpointListener* listener) = 0;          // Thread: main
};
enum class SendStatus { ok, endpointGone, failed };
class MidiSender {
public:
    virtual ~MidiSender() = default;
    [[nodiscard]] virtual foundation::Result<OutputHandle> open(const EndpointRef&) = 0;     // main
    virtual void close(OutputHandle) noexcept = 0;                                         // main
    [[nodiscard]] virtual SendStatus send(OutputHandle, std::span<const std::uint8_t>) noexcept = 0;
};
class RawMidiHandler {                        // callback interface, implemented by InputPipeline
public:
    virtual ~RawMidiHandler() = default;
    virtual void bytesReceived(std::span<const std::uint8_t>, foundation::TimePoint) noexcept = 0; // midi-input
};
class MidiReceiver {
public:
    virtual ~MidiReceiver() = default;
    [[nodiscard]] virtual foundation::Result<InputHandle> open(const EndpointRef&, RawMidiHandler&) = 0; // main
    virtual void close(InputHandle) noexcept = 0;   // main; returns only when no callback runs or will run
};
class VirtualEndpointHost {
public:
    virtual ~VirtualEndpointHost() = default;
    [[nodiscard]] virtual foundation::Result<OutputHandle> createSource(std::string_view name) = 0;   // main
    [[nodiscard]] virtual foundation::Result<InputHandle>  createDestination(std::string_view name,
                                                                             RawMidiHandler&) = 0;  // main
};   // handles are valid with MidiSender/MidiReceiver of the same backend object
}

namespace ms::control_engine {
struct OutgoingMidi {
    model::LogicalPortId port; midi::MidiEvent event; foundation::TimePoint cause;
    mapping::BindingIndex binding; std::uint32_t generation;   // for the monitor entry (§5.13)
};
class MidiEventSink {
public:
    virtual ~MidiEventSink() = default;
    virtual void send(const OutgoingMidi&) noexcept = 0;   // Thread: main; preserves call order
};
}

namespace ms::storage {
class ProjectRepository {
public:
    virtual ~ProjectRepository() = default;
    [[nodiscard]] virtual foundation::Result<std::vector<ProjectSummary>> list() = 0;
    // ProjectSummary { model::ProjectId id; std::string name; std::optional<std::string> modifiedAt; } (ISO 8601 text from meta.modifiedAt)
    [[nodiscard]] virtual foundation::Result<LoadedProject> load(model::ProjectId) = 0;   // project + warnings
    [[nodiscard]] virtual foundation::Result<void> save(const model::Project&) = 0;    // atomic
    [[nodiscard]] virtual foundation::Result<void> remove(model::ProjectId) = 0;
};   // Thread: io-worker for all operations
class RuntimeStateStore {
public:
    virtual ~RuntimeStateStore() = default;
    [[nodiscard]] virtual foundation::Result<std::optional<RuntimeState>> load(model::ProjectId) = 0;
    [[nodiscard]] virtual foundation::Result<void> save(model::ProjectId, const RuntimeState&) = 0; // atomic
    [[nodiscard]] virtual foundation::Result<void> remove(model::ProjectId) = 0;
};   // Thread: io-worker
class SettingsStore {
public:
    virtual ~SettingsStore() = default;
    [[nodiscard]] virtual foundation::Result<DeviceSettings> load() = 0;              // migrates old versions
    [[nodiscard]] virtual foundation::Result<void> save(const DeviceSettings&) = 0;   // atomic
};   // Thread: io-worker; DeviceSettings is plain data (endpoint references as strings)
}

namespace ms::application {
class AppPaths {
public:
    virtual ~AppPaths() = default;
    [[nodiscard]] virtual std::filesystem::path projectsDirectory() const = 0;
    [[nodiscard]] virtual std::filesystem::path stateDirectory() const = 0;
    [[nodiscard]] virtual std::filesystem::path settingsDirectory() const = 0;
    [[nodiscard]] virtual std::filesystem::path logsDirectory() const = 0;
};
using Task = std::function<void()>;
class Scheduler {
public:
    virtual ~Scheduler() = default;
    virtual void postToMain(Task) = 0;                                    // FIFO
    virtual void runInBackground(Task) = 0;                               // one serial io-worker, FIFO
    virtual TimerId scheduleOnMain(std::chrono::milliseconds delay, Task) = 0;
    virtual void cancel(TimerId) = 0;
    [[nodiscard]] virtual bool waitForBackgroundIdle(std::chrono::milliseconds timeout) = 0; // main
};
class KeepAwake {
public:
    virtual ~KeepAwake() = default;
    virtual void setKeepAwake(bool on) = 0;                                // main; idempotent
};
class Haptics {
public:
    virtual ~Haptics() = default;
    [[nodiscard]] virtual bool available() const = 0;                      // main
    virtual void play(control_engine::Feel feel) = 0;                      // main; Feel::none: nothing
};
class BluetoothMidiUi {
public:
    virtual ~BluetoothMidiUi() = default;
    [[nodiscard]] virtual bool centralPairingAvailable() const = 0;
    virtual void openCentralPairing(std::function<void(bool paired)> done) = 0;
};   // Thread: main
class BluetoothPeripheral {                                                  // V1
public:
    virtual ~BluetoothPeripheral() = default;
    [[nodiscard]] virtual bool available() const = 0;
    virtual void openAdvertising(std::function<void()> done) = 0;
};   // Thread: main
class NetworkMidiSession {
public:
    virtual ~NetworkMidiSession() = default;
    [[nodiscard]] virtual bool available() const = 0;
    virtual void setEnabled(bool) = 0;
    [[nodiscard]] virtual NetworkSessionState state() const = 0;
    [[nodiscard]] virtual foundation::Result<void> connect(const NetworkPeer&) = 0;   // a peer from state().peers
    virtual void disconnect(const NetworkPeer&) = 0;
    virtual void setListener(std::function<void()> stateChanged) = 0; // on main; also when peers change
    // Fast track (UX-CONN-11): macOS "who may connect"; defaults: nullopt / unsupported.
    [[nodiscard]] virtual std::optional<bool> acceptsEveryone() const;
    [[nodiscard]] virtual foundation::Result<void> acceptEveryone();
};   // Thread: main
struct NetworkPeer {
    std::string name;          // display name
    std::string address;       // host:port or service identity, as the platform gives it
    bool connected;
};
struct NetworkSessionState {
    bool enabled;
    std::string sessionName;
    std::vector<NetworkPeer> connections;   // established connections
    std::vector<NetworkPeer> peers;         // discovered peers (REQ-CONN-003: join from within the app)
};
class FileExchangeUi {
public:
    virtual ~FileExchangeUi() = default;
    virtual void chooseImportFile(std::function<void(foundation::Result<ImportedFile>)> done) = 0;
    virtual void exportFile(std::string suggestedName, std::string bytes,
                            std::function<void(foundation::Result<void>)> done) = 0;
};   // Thread: main; completions on main; cancellation is an Error with code "user.cancelled"
}
```

**`midi_host::HostMidiBackend` (AUv3, ADR-21).** It implements all four ports, so the plug-in reuses `Router` unchanged. `list()` is empty; `createSource` is the host MIDI out and `createDestination` stores the handler as host MIDI in (a second destination, `open(...)` of either kind and a send on an unknown or closed handle fail); `send` copies at most 16 bytes into an `SpscQueue<Packet, 1024>` and returns `failed` for a longer packet, a full queue, or when the host has not pulled for 100 ms. `MidiReceiver::close` clears the handler and waits until no callback runs. The render side is not a port: `pushIncoming(bytes, time)` calls the handler on the host's thread and `pullOutgoing(emit, max)` drains the queue. `SendStatus::endpointGone` is not used by this backend for a closed source.

### 7.4 Callback and extension interfaces (not ports)

| Interface | Owner | Implemented by | Purpose |
|---|---|---|---|
| `RawMidiHandler` | routing | `routing::InputPipeline` | Bytes from `MidiReceiver` (midi-input thread) |
| `RoutedMidiHandler` | routing | `application::InboundDispatcher` | Decoded, tagged inbound events (midi-input thread, `noexcept`, real-time safe) |
| `EndpointListener` | routing | `routing::Router` | Endpoint list changed (main) |
| `ControlBehavior` | control_engine | `controls::<Type>Behavior` | Gestures → value changes and events |
| `EditCommand` | editing | `editing::<Name>Command` | Document → new document |
| `ValueTransform` | mapping | curve, step, invert transforms | Normalised value shaping, forward and inverse |
| `RelativeEncoding` | mapping | one class per relative mode (V1) | Delta ↔ MIDI value |
| `FitStrategy` | layout | `ContainFit`, `StretchFit` | Variant canvas → viewport |
| `MidiCodec` | midi | `Midi1Codec` (MIDI 2.0 later) | Protocol encoding (ADR-09) |
| `Migration` | storage (private) | one class per schema step | JSON N → N+1 |
| `ControlPainter` | presentation | one per control type | (inputs) → static and dynamic `DrawList` |

```cpp
namespace ms::control_engine {
class ControlBehavior {
public:
    virtual ~ControlBehavior() = default;
    // Stateless; per-pointer state lives in PointerState owned by the Engine. Thread: main.
    [[nodiscard]] virtual BehaviorOutput onPointer(const PointerEvent&, const BehaviorContext&,
                                                   PointerState&) const = 0;
    virtual void onCancel(const BehaviorContext&, PointerState&, BehaviorOutput&) const = 0;
    // Mouse wheel / trackpad scroll over the control; default: no change. Thread: main.
    [[nodiscard]] virtual BehaviorOutput onWheel(const WheelEvent&, const BehaviorContext&) const { return {}; }
    // Key press for the focused control (V1, REQ-LAYOUT-010); default: no change. Thread: main.
    [[nodiscard]] virtual BehaviorOutput onKey(const KeyEvent&, const BehaviorContext&) const { return {}; }
};
// BehaviorContext carries, among others, bool doubleTap: set by the Engine on the second down of a double-tap.
struct Modifiers { bool shift; bool alt; bool command; bool control; };   // alt = Option on Apple
struct PointerEvent {
    PointerId pointerId; PointerPhase phase;          // down, move, up, cancel
    Point position; Size controlSize;                 // control-local logical points
    foundation::TimePoint timestamp; PointerKind kind; // touch, mouse, pen
    Modifiers modifiers;
};
struct WheelEvent {
    Point position;                                   // control-local (or canvas-local in the editor)
    float deltaX; float deltaY;                       // logical points; positive = right / down
    bool precise;                                     // true for trackpad scroll, false for wheel notches
    Modifiers modifiers;
    foundation::TimePoint timestamp;
};
struct KeyEvent {                                     // V1
    KeyCode key;                                      // arrows, page up/down, home, end, space, return
    KeyPhase phase;                                   // down, up (auto-repeat sends repeated downs)
    Modifiers modifiers; foundation::TimePoint timestamp;
};
}
namespace ms::editing {
class EditCommand {
public:
    virtual ~EditCommand() = default;
    [[nodiscard]] virtual foundation::Result<model::Project> apply(const model::Project&) const = 0;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;   // for undo menu text keys
};
}
namespace ms::presentation {
struct ControlPainter {               // pure functions; no allocation beyond DrawList capacity growth
    void (*paintStatic)(const StaticPaintInput&, DrawList& out);
    void (*paintDynamic)(const DynamicPaintInput&, DrawList& out);
    std::string_view anatomyProperty;  // props key that selects the anatomy ("orientation" for fader,
                                       // "behavior" for button); empty if the type has one anatomy
};
}
```

**Paint inputs.** Plain values owned by `presentation`; they name no `model` or `registry` type, so painters and their snapshot tests exist before `model` (Stage 0). `PerformanceSurfaceModel` (and `EditorCanvasModel` for the canvas) fills them from the control, its type definition, the resolved theme, the values of the frame and `SurfaceAnimator`. All lengths are logical points in control-local coordinates (origin at the frame's top-left).

```cpp
namespace ms::presentation {
enum class ControlVisualState : std::uint8_t { idle, touched, feedback };  // learn-armed and selected are
                                                                            // editor overlays, not states here
enum class SizeClass : std::uint8_t { compact, regular, large };           // DESIGN_SYSTEM §6.4
enum class TextAlign : std::uint8_t { left, center, right };

struct StaticPaintInput {                    // every field is an input of the static-cache key (R3)
    foundation::Size size;                   // the control's frame
    const design::ResolvedTheme* theme;      // never null; semantic and component tokens (component.<type>.*)
    design::SlotColours slot;                // style.color resolved: base, dim, bright, onColor
    design::Rgba textColour;                 // label control: style.color or color.text.primary; others text.primary
    SizeClass sizeClass;                     // from the body's short side
    std::string label;                       // label row text, group title, or the label control's text; "" = none
    FontSpec labelFont;                      // from size class, or style.font where the type has it
    FontSpec valueFont;                      // from size class
    TextAlign align;                         // label control (style.align); others left
    std::string anatomy;                     // value of ControlPainter::anatomyProperty ("vertical", "toggle", ...)
    std::string variant;                     // style.variant; "" = the type's default
    std::string colourMode;                  // style.colorMode (meter); "" = default
    bool showValue;                          // style.showValue resolved with the type's default
    bool hasInboundBinding;                  // any binding with direction in or inout (feedback tick possible)
};

struct DynamicPaintInput {
    const StaticPaintInput* control;         // the same control's static input, never null
    std::array<float, 2> position;           // drawn positions p, 0-1 (UX-CTL-01): [0] value or x, [1] y;
                                             // drum pad: [0] = last velocity, 0-1
    ControlVisualState state;                // feedback exactly while the feedback tick is shown (§9.3 of
                                             // DESIGN_SYSTEM); never feedback while touched
    std::string valueText;                   // formatted by presentation (display range, decimals, unit,
                                             // at most 12 glyphs); "" = not drawn; filled when showValue or
                                             // fineAdjust; xyPad: the readout "X64 Y100"
    bool fineAdjust;                         // fine adjustment active (UX-CTL-04)
    float pressHighlight;                    // button: 1 while on, fades 1 -> 0 over motion.duration.release
                                             // after release (trigger: held for triggerMin first); eased
    float padLevel;                          // drum pad: 1 at a hit or while held, decays to 0 over
                                             // motion.duration.padDecay with easing.exit
};
}
```

Animation is an input, never painter state. `SurfaceAnimator` (in `presentation`, owned by `PerformanceSurfaceModel`) is the one animator of the surface: it receives press, release, hit and inbound events from `FrameChanges`, computes `pressHighlight`, `padLevel` and the feedback-tick visibility once per frame from `foundation::Clock` and the `motion.*` tokens, and holds an entry only while an animation runs (`isRunning()` false when idle, DESIGN_SYSTEM R11; `DESIGN_SYSTEM.md` §9.5). The value text is formatted only by `presentation`; `mapping` computes no display values. Painters take every anatomy dimension from the component tokens of `theme` (`DESIGN_SYSTEM.md` §3.5), never from literals.

**`V1` additions.** Three `V1` control types need inputs these structs do not carry yet: the encoder's accumulated rotation, the keyboard's sounding keys, and the page selector's active page and page names. They are known extensions of the paint inputs and are defined when the `V1` stories of those controls are broken into tasks (`ROADMAP.md`). A field for a new control type is added there, in one place (this section and the paint-input header), by the task that adds the painter.

`DrawCommand` is a closed `std::variant` of: `Rectangle{Rect, Paint}`, `RoundedRectangle{Rect, float radius, Paint}`, `Ellipse{Rect, Paint}`, `Arc{Point centre, float radius, float startRadians, float endRadians, Stroke}`, `Line{Point, Point, Stroke}`, `Path{PathData, Paint}`, `Text{Rect, std::string, FontSpec, design::Rgba, Justification}`, `Icon{Rect, IconId, design::Rgba}`; `Paint` is `Fill{Rgba}` or `Stroke{Rgba, float width}`. Colours and fonts are resolved values. Which commands are allowed in the dynamic layer is governed by `DESIGN_SYSTEM.md` §2 (R4, R5) and checked by a unit test per painter.

---

## 8. Runtime behaviour

Thread in brackets. All flows are covered by scenario tests in `application` with port doubles; the device-dependent parts by gates.

### (a) Touch → MIDI out (REQ-PERF-003, REQ-MAP-006, REQ-MAP-008, REQ-NFR-002)

1. [main] JUCE delivers a touch (each touch is its own `MouseInputSource`) to the `ControlView` under it, which converts it to `PointerEvent{pointerId, phase, position (control-local points), controlSize, timestamp, kind, modifiers}` and calls `PerformanceSurfaceModel::pointer(controlId, event)` → `AppFacade::pointer` → `Engine::pointer`.
2. [main] `Engine` finds the control in its current `EngineSnapshot` and calls its `ControlBehavior::onPointer` with the pointer's `PointerState` and a `BehaviorContext`; on a `down` the engine compares time and position with the control's last tap and sets `BehaviorContext::doubleTap` if this is the second tap of a double-tap (thresholds in `MIDI_SPEC.md`), then stores the tap. Output: value-channel changes and discrete events (note on/off, trigger).
3. [main] On `down`/`up` the engine sets/clears the channel's touched flag (touch priority). Each change is written with `ValueStore::set(channel, value, ValueOrigin::gesture)`, and the engine records it as the channel's last gesture value for the touch-priority repair (§9.3).
4. [main] For every outgoing binding of the channel: `TransformChain::forward`, `RangeMapping::toRaw` (`noteVelocity` for note bindings), skip if equal to the binding's last sent value (REQ-MAP-008), apply the V1 rate limiter, call `MidiEventSink::send`.
5. [main] `RouterSink` calls `Router::send(port, event)`: per open output of the logical port, `Midi1Codec` encodes into `EncodedBytes` and `MidiSender::send` hands them to JUCE (`sendMessageNow`). `RouterSink` records a `MonitorEntry` (with the binding index and generation from `OutgoingMidi`, §5.13) in the main-thread producer slot.
6. [main, next display frame] The frame pull (flow b, step 5) repaints the control's dynamic layer (REQ-PERF-004).

Mouse wheel and trackpad scroll take the same path as `WheelEvent`: `ControlView` → `PerformanceSurfaceModel::wheel(controlId, event)` → `AppFacade::wheel` → `Engine::wheel` → `ControlBehavior::onWheel`; wheel adjustments do not set the touched flag. Keys (V1, REQ-LAYOUT-010) take the same path as `KeyEvent{key, phase, modifiers, timestamp}`: `PerformanceView` → `PerformanceSurfaceModel::key(event)`, which moves focus on Tab and arrow keys between controls and otherwise sends the event to the focused control → `AppFacade::key(controlId, event)` → `Engine::key` → `ControlBehavior::onKey` (default empty); key input does not set the touched flag. In Edit Mode, `EditorOverlay` forwards `WheelEvent`s to `EditorCanvasModel`, which scrolls the canvas. Steps 1–5 are synchronous; nothing waits for a frame. Gate G3 measures them. Fallback (ADR-08): step 5 moves to a sender thread fed by an SPSC queue.

### (b) MIDI in → screen (REQ-MAP-002 to REQ-MAP-004, REQ-ARCH-012, REQ-ARCH-013)

1. [midi-input] The backend calls `JuceMidiBackend`'s input callback, which passes the raw bytes and a `Clock` timestamp to the endpoint's `RawMidiHandler` (no interpretation, REQ-ARCH-009).
2. [midi-input] The endpoint's `InputPipeline` (owned by `Router`, preallocated at open) decodes with running status and SysEx reassembly into a fixed buffer, runs the 14-bit CC and NRPN/RPN assemblers, and tags each `MidiEvent` with its source as `RoutedMidiEvent{logical ports, endpoint index, producer slot}`. There is no echo filter.
3. [midi-input] `InboundDispatcher` calls `Engine::applyIncoming(InboundEvent)` and then records a `MonitorEntry` in the endpoint's producer slot, with the binding index and generation of the first match returned by the engine (none if nothing matched).
4. [midi-input] `Engine` acquires the current snapshot from its `SnapshotSlot`, looks up matching bindings in the incoming table (port, kind, channel, number). If learn is armed, a `LearnCandidate` is pushed to the producer's UI-event queue (the main thread feeds it to `LearnDetector` in `pullFrame`). Otherwise, per match: drop only if the channel is touched (REQ-MAP-004; a write that races a new touch is repaired at the next frame pull, §9.3); else `RangeMapping::toNormalised` and the inverse `TransformChain`, `ValueStore::set(channel, value, ValueOrigin::inbound(binding))`, and store the received raw value as the binding's last-sent value for deduplication. A value with origin `inbound(binding)` never runs that binding's outgoing pipeline (REQ-MAP-003). Note events for display go to the UI-event queue. The snapshot reference is released; the reader is never the last owner (§9.3).
5. [main, once per display frame] `PerformanceView` (or `EditorView`) receives the VBlank tick and calls its presentation model's `onFrame()`, which calls `AppFacade::pullFrame()`. `Engine::pullFrame` first applies the touch-priority repair (§9.3), then drains dirty flags and UI-event queues into `FrameChanges` and feeds `LearnCandidate`s to `LearnDetector`, runs `SnapshotSlot::collect`, and reports drop and error counters; `MidiMonitor` is drained for the monitor screen. The model regenerates dynamic `DrawList`s for changed controls only; `ControlView` repaints only its dynamic bounds (DESIGN_SYSTEM R7, R8).

### (c) Edit command → new document → UI and autosave (REQ-EDIT-014, REQ-DATA-014)

1. [main] `EditorOverlay` forwards pointer events (with modifiers) and wheel events to `EditorCanvasModel`, whose gesture state machine (idle → pressing → dragging/resizing/marquee) produces a command, e.g. `MoveControlsCommand` with a `CoalesceKey` for the gesture.
2. [main] `AppFacade::execute(command, key)` → `DocumentHistory::apply`: `command.apply(current)` builds the new `Project` through the `model` factories and runs `registry::validate`; any error-severity issue returns an `Error` carrying the issues and the history is unchanged. A command of the same `CoalesceKey` replaces the top history entry instead of pushing.
3. [main] On success: `mapping::compile(project, registry, curves)` → new `CompiledSurface`; `Router::setCc14Declarations` with its `cc14Pairs()` (also after every port-map change); the `ValueStore` is reused if the channel layout is unchanged, otherwise a new one is built and values are copied by (control id, channel); `Engine::publish(EngineSnapshot)`.
4. [main] `AppFacade` emits `changed(ChangeSet)`. Presentation models refresh; `ControlView`s whose static-cache key changed re-render their static layer.
5. [main] `Autosaver` marks the document dirty and, if no save is pending, schedules one with `Scheduler::scheduleOnMain(2 s)` from the first unsaved edit (not sliding), so the save starts no later than 2 s after an edit (REQ-DATA-014).
6. [io-worker] The task saves the captured `shared_ptr<const Project>` with `ProjectRepository::save` (temporary file plus rename, REQ-DATA-015); the result is posted to main, a failure becomes a `UserNotice`. A failed command (step 2) changes nothing; its `Error` is shown by the presentation model.

### (d) Project load (REQ-DATA-022 to REQ-DATA-026)

1. [main] `LibraryModel` calls `AppFacade::openProject(id)`; the state machine enters a loading sub-state of `LibraryMode`.
2. [io-worker] `ProjectRepository::load(id)`: read bytes → `ProjectCodec::decode`: parse (nlohmann exceptions caught, converted to the issue `E_JSON_SYNTAX`) → read schema version; newer than `kCurrentSchemaVersion` → `Error{validation}` with the single issue `E_VERSION_NEWER`, file untouched (REQ-DATA-023) → `Migrator` applies migrations in order on the JSON → structural validation on the JSON (type-independent; including `E_MESSAGE_NOT_SUPPORTED` for message types this build's `model` does not implement) → decode into model values through the `model` factories (registry-independent rules) → `registry::validate` (every per-type rule). All issues up to 100 are collected (`DATA_MODEL.md` §11.1); any error-severity issue → `Error{validation}` carrying the full `ValidationIssue` list, nothing loaded (REQ-DATA-026); warnings travel with the result in `LoadedProject`. Then `RuntimeStateStore::load(id)`.
3. [main] Result posted to main. On error: `UserNotice` listing the issues, stay in the library. On success (warnings shown as a notice): new `ProjectSession` with `DocumentHistory` rooted at the project; `mapping::compile`; `ValueStore` initialised from runtime state, else from control defaults (REQ-CFG-011); `Engine::publish`.
4. [main] `application` builds a `routing::PortMap` from the project's entry in `storage::DeviceSettings` (or the default endpoints for unmapped ports) and calls `Router::applyPortMap`; endpoints opened (flow e, step 2).
5. [main] State machine → `EditMode` or `PerformanceMode` as requested; `changed` emitted. Whether a migrated file is written back, and when, is defined in `DATA_MODEL.md`.

### (e) Device hot-plug and reconnect (REQ-CONN-015 to REQ-CONN-017, REQ-NFR-003)

1. [main] JUCE's `MidiDeviceListConnection` callback (message thread) reaches `JuceMidiBackend`, which calls `EndpointListener::endpointsChanged()`. Disconnection-listener callbacks are marshalled to main by the adapter, because their thread is not documented.
2. [main] `Router::reconcile()`: `EndpointDirectory::list()`. Open handles whose endpoint is gone are closed (`close` guarantees no further callback) and the logical port becomes `Missing`. For every `Missing` port, a listed endpoint matching the stored `EndpointRef` by identifier, else by name, is opened and the port becomes `Connected`. Unmapped ports are `Unmapped`.
3. [main] `Router::statusChanged` → `AppFacade` → `ConnectionsModel` and the disconnected badge (REQ-CONN-017).
4. [main → io-worker] If a port reconnected by name to a new identifier, `application` updates its `storage::DeviceSettings` copy and saves it through `storage::SettingsStore`.
5. Gate G5 checks the 3 s target. Fallback: a manual "reconnect" action that calls `Router::refresh()`.

### (f) Switching Edit Mode ↔ Performance Mode (REQ-EDIT-020, REQ-PERF-001, REQ-PERF-002, REQ-PERF-007, REQ-PERF-008)

1. [main] `AppFacade::enterPerformance()`: the state machine leaves `EditMode` (its `Selection` and learn state are discarded with it), closes the open coalescing group, triggers a pending autosave immediately, calls `KeepAwake::setKeepAwake(true)` and enters `PerformanceMode`, which offers no editing operation (REQ-PERF-002).
2. [main] The engine is unaffected: incoming MIDI updates values in both modes.
3. [main] Presentation switches to `PerformanceSurfaceModel`, which uses the same painters as the editor (REQ-ARCH-015); mode is a static-cache key input, so each control re-renders its static layer once. `ui_juce` removes `EditorOverlay` and chrome; `ControlView`s start receiving pointer events.
4. [main] Leaving requires the exit gesture of `UI_UX_SPEC.md`, recognised in `PerformanceSurfaceModel`. `AppFacade::enterEdit()` cancels active pointers (`Engine::cancelAllPointers`: behaviours emit their cancel output, e.g. a held momentary button sends its off value), sets `KeepAwake` off and enters `EditMode`.

### (g) Sleep and resume (REQ-DATA-014, REQ-NFR-004)

1. [main] `JUCEApplication::suspended()` → `CompositionRoot` → `AppFacade::suspend()`: save the document if dirty and the runtime state (values, current page); `Scheduler::waitForBackgroundIdle(timeout)`; `KeepAwake` off. MIDI handles are not closed.
2. [main] `resumed()` → `AppFacade::resume()`: `NetworkMidiSession::setEnabled(true)` re-asserted; `Router::refresh()` re-enumerates and reopens every mapped port whose handle reports gone or failed; `KeepAwake` restored in Performance Mode; status emitted.
3. If the process was terminated while suspended, the next launch restores values from the state file (REQ-DATA-024).
4. Gate G5 checks the 3 s target; MIDI behaviour while backgrounded is unverified (G5, G6). Fallback: close and reopen all ports on resume.

---

## 9. Threading model

### 9.1 Threads

| Thread | Created by | Runs |
|---|---|---|
| main (message) | JUCE | UI, presentation, application, editing, engine gestures, sends, router open/close, frame pull, snapshot publication |
| midi-input (one or more) | OS / MIDI backend | `RawMidiHandler` → `InputPipeline` → `InboundDispatcher` → `Engine::applyIncoming`, `MidiMonitor` record |
| io-worker (exactly one) | `Scheduler` implementation | `ProjectRepository`, `RuntimeStateStore`, `SettingsStore`, codec encode/decode, export serialisation |
| host render thread (AUv3 plug-in) | the host (AUM) | `PluginProcessor::processBlock`: `HostMidiBackend::pushIncoming` (takes the role of midi-input: `RawMidiHandler` → `InputPipeline` …), `HostClock::process`, `pullOutgoing` of at most 128 packets per block; reads the play head; never takes a lock, allocates or logs |
| plug-in timer (main) | JUCE | 30 Hz `facade.frame()` while no editor stamps display refreshes (or the library is shown); state-blob cache refresh |
| sender (only if G3 fails) | `application` | Drains the outgoing SPSC queue into `Router::send` |

### 9.2 What each thread may touch

| Object | main | midi-input | io-worker |
|---|---|---|---|
| `Project`, `CompiledSurface` snapshots | create, publish, read | read via `SnapshotSlot::acquire` | read (captured `shared_ptr<const>`) |
| `ValueStore` values | read, write | read, write (atomics) | — |
| `ValueStore` touched flags | read, write | read | — |
| `ValueStore` dirty flags | drain | set | — |
| `InputPipeline` state | create, destroy after `close` | its own endpoint only | — |
| SPSC queues (monitor, UI events) | consumer; producer of its own slot | producer of its slot | — |
| `DocumentHistory`, `Selection`, `AppMode`, in-use `DeviceSettings` copy | yes | — | save snapshot copy |
| Ports | all except io-worker-only | none (only `Clock::now`) | repositories, stores |
| `Logger` | yes | **no** (counters instead) | yes |
| JUCE components | yes | — | — |

### 9.3 Rules

- **MIDI input callback:** no allocation, no lock other than the snapshot hand-off, no logging, no UI calls, no `Scheduler` calls, never the last owner of a snapshot (REQ-ARCH-012). Failures (decode errors, queue overflow) increment atomic counters reported by the frame pull.
- **Host render thread (AUv3):** same rules as the MIDI input callback, plus: only `HostMidiBackend` (atomics and two SPSC queues), `HostClock` and the processor's own buffers are touched; the session blob is a cache under a `std::mutex` that main refreshes (the host may call `getStateInformation` on any thread) and the render thread never takes. The outgoing queue is the only path from main to the host bus; a host that has not pulled for 100 ms makes `send` fail instead of queueing stale notes.
- **Snapshot hand-off:** `foundation::SnapshotSlot<T>`: `publish(std::shared_ptr<const T>)` [main] replaces the current snapshot and moves the previous one to a retired list; `acquire()` [any] copies the `shared_ptr` under a spin lock held only for that copy (no allocation); `collect()` [main, every frame] destroys retired snapshots whose `use_count()` is 1. A retired snapshot can no longer be acquired, so a reader holding it keeps the count above 1 and the main thread destroys it after the reader releases.
- **Values:** `ValueStore` holds `std::atomic<double>` per channel (a `static_assert` requires `is_always_lock_free`), atomic touched flags, and dirty bits in `std::atomic<std::uint64_t>` words. The UI pulls dirty values once per display refresh (REQ-ARCH-013).
- **Named race — touch versus inbound (bounded, repaired):** the midi-input thread reads a channel's touched flag and then writes the inbound value; the main thread can set the flag and write the gesture value between those two steps, leaving a stale inbound value on a now-touched channel. Repair: the engine keeps the last gesture value of every touched channel on the main thread; at the start of `Engine::pullFrame`, before dirty values are collected, each touched channel whose stored value differs is rewritten with its gesture value (origin gesture, nothing is sent). The UI reads values only through `pullFrame`, so the stale value is never drawn, and inbound writes never cause a send; the race lasts at most one frame. Rejected alternative: packing value and touched flag into one atomic word, which would change the value representation to fixed point. A stress test reproduces the interleaving and checks the repair.
- **Preset recall (V1):** runs on main and skips every touched channel: its value is neither applied nor sent, so the held control, the screen and the target stay in agreement.
- **Queues:** `foundation::SpscQueue<T, N>`: fixed capacity, lock-free, one producer and one consumer. One producer slot per open input endpoint (assigned by `Router` at open) plus one for main; capacity constants are defined in `MIDI_SPEC.md`. Overflow drops the newest entry and counts it.
- **SysEx:** `MidiEvent` is trivially copyable; its SysEx payload is a view valid only during the delivering call. Consumers that keep SysEx copy a bounded prefix into fixed storage.
- **Main-thread-only APIs** are annotated; debug builds assert the calling thread through an id captured at construction.
- **Verification:** the whole suite runs in a ThreadSanitizer build (REQ-QUAL-010). Stress tests (label `stress`) cover `SnapshotSlot` (readers acquiring while main publishes and collects), `ValueStore` (concurrent gesture and inbound writers), `SpscQueue` and `MidiMonitor`.

---

## 10. State management

| State | Type | Owner | Writers | Readers | Lifetime | Persistence |
|---|---|---|---|---|---|---|
| Document | `std::shared_ptr<const model::Project>` | `application::ProjectSession` | `DocumentHistory` (main) | presentation, engine snapshot, io-worker save | open project | project file through `ProjectRepository`, autosave |
| History | `editing::DocumentHistory` | `ProjectSession` | main | presentation (`canUndo`, `canRedo`) | open project | none |
| Selection, learn target | `editing::Selection`, learn state | `EditMode` alternative of `AppMode` | main | presentation | Edit Mode | none |
| Clipboard | `editing::Clipboard` | `AppFacade` | main | main | app run (crosses projects) | none |
| Compiled surface | `std::shared_ptr<const mapping::CompiledSurface>` | `Engine` (`SnapshotSlot`) | main (publish) | main, midi-input | until collected | derived, never stored |
| Runtime values | `control_engine::ValueStore` | `EngineSnapshot` | main, midi-input | main | open project | `RuntimeState` through `RuntimeStateStore` on autosave and suspend |
| Current page | `PageId` | `ProjectSession` | main | presentation | open project | `RuntimeState` |
| Connection status | `routing::PortStatus` | `Router` | main | presentation | app run | none |
| Device settings | `storage::DeviceSettings` (endpoint references per project and logical port, default endpoints, preferences) | `AppFacade` | main | `application` (builds `routing::PortMap` for `Router`), presentation | app run | `storage::SettingsStore` (`settings.json`, `DATA_MODEL.md` §9.2) |
| Monitor log | `diagnostics::MidiMonitor` | `AppFacade` | main, midi-input | `MonitorModel` | app run, bounded | none |
| Presets (V1) | part of `model::Project` | document | commands | engine on recall | document | project file |

Presets are recalled by writing their values into `ValueStore` with `ValueOrigin::preset`, which sends through bindings like a gesture; touched channels are skipped, neither applied nor sent (rules in `MIDI_SPEC.md` §13).

---

## 11. Error handling

- **Type.** `foundation::Result<T, E = Error>` (C++20 has no `std::expected`), `[[nodiscard]]`, with `ok()`, `value()`, `error()`, `map`, `andThen`, and `Result<void>`.
- **Error.** `struct Error { ErrorCategory category; std::string code; std::string message; std::string path; std::vector<ValidationIssue> issues; };` Categories: `validation` (bad input or document, invalid command), `io` (file system), `midi` (endpoint and transport failures, and MIDI values the `midi` factories reject), `unsupported` (a platform feature that is unavailable, or a message kind the codec does not encode yet). Every load refusal catalogued in `DATA_MODEL.md` §11.2, a newer format version included (the single issue `E_VERSION_NEWER`), is an `Error` of category `validation` whose `issues` carry the `E_*` codes. For failures outside that catalogue `code` is a stable dotted id (e.g. `storage.io.write_failed`); `message` is developer English; `path` is a JSON Pointer or other locator. Validation failures additionally carry `std::vector<ValidationIssue> issues` (severity, code, path, message; up to 100, `DATA_MODEL.md` §11.1); warning-severity issues never block loading and are returned with the successful result.
- **Boundaries.** Every public function of a module that can fail returns `Result`. No exception crosses a module boundary. nlohmann/json exceptions are caught inside `storage`; JUCE and Objective-C exceptions are caught at the adapter boundary and converted.
- **Real-time path.** No `Error` is created on the MIDI input thread or in `MidiSender::send`; status enums and atomic counters are used instead.
- **Validation is implemented once.** Registry-independent rules live in the `model` factories, every per-type rule in `registry::validate`; `storage` (load) and `editing` (commands) both call them, so a document that loads is exactly a document an edit can produce. Only the read and type-independent structural JSON stages are specific to `storage`; it holds no per-type table.
- **Programming errors** (violated preconditions, wrong thread) are not `Error`s: they `assert` in debug builds and are covered by tests. Allocation failure terminates.
- **User-facing errors.** `application` turns failures into `UserNotice{severity, code, parameters}`; `NoticeModel` maps `code` to user text. The stable notice codes and their texts are catalogued in `UI_UX_SPEC.md` §11, and `application` emits exactly those codes. Views only display them.

---

## 12. SOLID in this codebase

### 12.1 Single responsibility (REQ-QUAL-018)
- Each module has the one responsibility stated in §5 and one reason to change; e.g. `midi` changes only when MIDI encoding changes, `storage` only when the file format does.
- Views draw and forward input; logic is in presentation models. `ControlView` contains no control-type code.
- Semantic validation has one home per kind of rule (`model` factories, `registry::validate`), shared by `storage` and `editing`.
- A class with "And" in a truthful description is split (e.g. `Router` routes; decoding state lives in `InputPipeline`; persistence lives in `storage`).

### 12.2 Open/closed (REQ-ARCH-006, REQ-ARCH-007)
- New control types, painters, curves, relative encodings, fit modes, migrations and codecs are added by new classes and one registration line (§14); a control type or curve also needs the format step of §14.1 (REQ-ARCH-006). No `switch` over control type ids exists outside registries.
- Closed sets are deliberate where the domain is closed: `MessageKind` (MIDI 1.0), `DrawCommand` (rendering budget), `ErrorCategory`. Extending them is a reviewed change caught by exhaustive `std::visit`/`switch` with `-Wswitch` as error.

### 12.3 Liskov substitution (REQ-QUAL-005)
- Every implementation of a port, real or double, passes the same contract suite. A double that cannot pass the suite is wrong, not the suite.
- Behaviours honour the `ControlBehavior` contract: stateless, outputs only channels the definition declares (a contract test runs over every registered behaviour).

### 12.4 Interface segregation (REQ-QUAL-019)
- 17 narrow ports instead of one `Platform`: e.g. `MidiSender` and `MidiReceiver` are separate even though `JuceMidiBackend` implements both; BLE central pairing (`BluetoothMidiUi`) and BLE peripheral (`BluetoothPeripheral`) are separate because different adapters implement them.
- `presentation` sees one facade, but screens use only the part they need, and tests drive the real facade with port doubles instead of mocking it.

### 12.5 Dependency inversion (REQ-QUAL-020)
- Inner modules own the abstractions they need (`routing` owns `MidiSender`, `control_engine` owns `MidiEventSink`, `application` owns `Scheduler`). JUCE, CoreMIDI and the file system are details behind them.
- Constructors take dependencies as references to interfaces; only `app` names concrete adapter classes (REQ-ARCH-016).

---

## 13. Design patterns catalogue (REQ-QUAL-021)

| Pattern | Problem solved here | Where used | Must not be used |
|---|---|---|---|
| Ports and Adapters | Portable core, replaceable UI and transports | All ports (§7); adapters `midi_juce`, `platform_apple`, `ui_juce` | For abstractions with no outside dependency (no interface around pure functions) |
| Command + Memento | Named operations over an immutable document; undo without inverse operations | `editing::EditCommand`, `DocumentHistory` (snapshots are the mementos) | For runtime value changes or MIDI events (not undoable, REQ-PERF-002) |
| Observer | UI reacts without the core knowing the UI | `foundation::Signal` on `AppFacade` (`changed`, `modeChanged`, `notice`), `Router::statusChanged` | For values at MIDI rate (pull per frame instead, REQ-ARCH-013); on any thread other than main |
| Strategy | Swap behaviour without branching | `layout::FitStrategy`, `mapping::ValueTransform`, `mapping::RelativeEncoding`, `midi::MidiCodec`, `control_engine::ControlBehavior` | Where only one variant can exist |
| Registry + Factory | Extension by registration | `ControlTypeRegistry`, `BehaviorRegistry`, `PainterRegistry`, `CurveRegistry`, `RelativeEncodingRegistry`, migration list | As a service locator; registries are filled in `app` and then read-only |
| Adapter | Translate a port to JUCE or Apple APIs | `JuceMidiBackend`, `Juce*` port implementations, `AppleNetworkMidiSession` | Inside pure modules |
| Facade | One entry point for presentation | `application::AppFacade` | As a second facade over ports |
| State | Readable transitions instead of flags | `AppMode` variant (library, Edit, Performance); learn (idle → armed → captured); editor gesture state machine; `PointerPhase` | For two-state booleans |
| Composite | Treat a control and a container alike | `model::Control` children (group), `layout` and `presentation` recursion | Pages (pages are not controls) |
| Repository | Separate model from files | `ProjectRepository`, `RuntimeStateStore` | For in-memory state |
| Presentation Model | UI logic testable without GUI | every `*Model` in `presentation` | In adapters |
| Display list | Pure, snapshot-testable control visuals; renderer replaceable | `presentation::DrawList` → `ui_juce::DrawListRenderer` | For chrome widgets that JUCE draws via `MsLookAndFeel` |

---

## 14. Extension recipes

### 14.1 Add a control type (REQ-ARCH-006)
1. `docs`: add the type to `DATA_MODEL.md`, `docs/schema/project.schema.json`, `UI_UX_SPEC.md` and the anatomy in `DESIGN_SYSTEM.md` §11.
2. `controls`: new files `<Type>Definition.cpp` (definition: id, category, value channels, property descriptors, sizes, capabilities) and `<Type>Behavior.{h,cpp}`; one line in `registerBuiltinControls`.
3. `presentation`: new file `<Type>Painter.cpp` with `paintStatic`/`paintDynamic`; one line in `registerBuiltinPainters`.
4. Tests first: definition and gesture tables in `controls`; display-list snapshots for every visual state in `presentation`; golden images in `tests/golden/` (REQ-QUAL-008).
5. Format step (the one exception REQ-ARCH-006 names, `DATA_MODEL.md` §10.3 rule 6): new schema file, `DATA_MODEL.md`, bump `storage::kCurrentSchemaVersion` and append a trivial migration entry in `storage` (§14.5).
No other existing class changes when the type uses existing style keys: nothing in `model` or the codec (stage 1 has no per-type table), nothing in `ui_juce`, `editing` (`registry::validate` reads descriptors), `mapping` or the inspector (driven by descriptors). `SchemaMatchesRegistry` (`tests/integration/`) checks that the schema and the new definition agree. A new style key is in addition a change to `model::Style` and to `ProjectCodec`.

### 14.2 Add a MIDI message kind
Message kinds are a **closed set**, not an extension point. REQ-ARCH-007 asks for extension by registration of a MIDI *wire encoding* (a protocol codec such as Universal MIDI Packet, `MidiCodec`, ADR-09), a value curve, a relative mode or a transport; a new message *kind* is a reviewed change to existing modules, made safe by exhaustive `switch`/`std::visit` with `-Wswitch-enum` as error (§12.2). A new kind touches:
1. `docs`: `MIDI_SPEC.md`, `DATA_MODEL.md`, `docs/schema/project.schema.json` (format change with a schema version bump, §14.5).
2. `midi`: `MessageKind`, `MidiEvent` value semantics, `Midi1Codec` encode and decode, an assembler if the kind spans several messages.
3. `model`: binding message definition and its invariants.
4. `mapping`: compile rules, incoming match keys, `LearnDetector`.
5. `control_engine`: building the outgoing event and applying the incoming one, if the kind has new value semantics.
6. `routing`: `InputPipeline` decode state, if the kind spans several messages.
7. `storage`: codec, validation codes, migration.
8. `presentation`: binding editor fields, monitor formatting.
Each step starts with tests from the `MIDI_SPEC.md` tables. `diagnostics`, `editing`, adapters and `app` do not change.

### 14.3 Add a value curve or relative mode (REQ-ARCH-007)
Curve ids are validated strings in `model` (no closed enumeration). `mapping` owns `CurveRegistry` (curve id → `ValueTransform`). `registerBuiltinCurves(CurveRegistry&, registry::ControlTypeRegistry&)`, called once by `app`, registers each transform and its id in the `ControlTypeRegistry` (`registerCurveId`). A property descriptor whose value is a curve has the constraint `PropertyConstraint::registeredCurve`; `registry::validate` checks it against `curveIds()` (stage 2b). The registry thus learns the ids without depending on `mapping`.
1. `mapping`: new class implementing `ValueTransform` (`forward`, `inverse`) or `RelativeEncoding` (`encode`, `decode`); one line in `registerBuiltinCurves` or `registerBuiltinRelativeEncodings`.
2. Tests: forward/inverse round trip, monotonicity, end points, `MIDI_SPEC.md` tables.
3. Format step: new schema file with the id in the schema enum, `DATA_MODEL.md`, bump `kCurrentSchemaVersion`, trivial migration entry in `storage` (§14.5). No other existing module changes.

### 14.4 Add a transport or platform adapter
- **Transport the OS exposes as endpoints** (IDAM, USB, a session's endpoint): no code; it appears in `EndpointDirectory`.
- **Transport needing native control** (as the network session): if a new user-facing operation is needed, a new narrow port in `application`; implementation in the platform adapter; wiring in `app`; contract suite in `tests/contract/`.
- **MIDI wire encoding** (e.g. Universal MIDI Packet, `FUT`): a new `MidiCodec` implementation in `midi`, selected per endpoint by `Router`; mapping, model and storage are unchanged (ADR-09).
- **New platform** (`FUT`): pure modules already build there (core-only presets). Add a platform adapter module via an ADR (matrix row, layer adapter), reuse `midi_juce`/`ui_juce` where JUCE supports the platform, add a preset and a CI job. No pure module changes (REQ-ARCH-004).

### 14.5 Add a schema migration (REQ-DATA-022)
1. `DATA_MODEL.md`: the change and the migration rule.
2. `storage/src/migrations/MigrationN.cpp` implementing `Migration` (version N → N+1); append to the ordered list; bump `kCurrentSchemaVersion`; update the schema and examples.
3. Tests first: fixture of version N → expected JSON of N+1; a chain test from the oldest fixture to current.

### 14.6 Replace the UI adapter (gate G2 fallback)
- **Rung 1:** optimise inside `ui_juce` (cache strategy, Metal layer macro).
- **Rung 2:** a GPU-backed `DrawListRenderer` inside `ui_juce`; display lists, painters and presentation models unchanged.
- **Rung 3:** native Swift UI: a new adapter that renders the same display lists and drives the same presentation models through Swift–C++ interop, and re-implements the small port implementations `ui_juce` provides (`AppPaths`, `Scheduler`, `KeepAwake`, `FileExchangeUi`, `BluetoothMidiUi`) in the platform adapter. Recorded by an ADR with a matrix change. Every pure module survives.

---

## 15. Build and quality infrastructure

Commands below are the intended interface; exact commands are confirmed by gate G1 and then recorded in `AGENTS.md`.

### 15.0 Repository layout

```
CMakeLists.txt  CMakePresets.json
cmake/                 helper functions (ModuleMatrix.cmake, MsModule.cmake, warnings, sanitizers, coverage)
modules/<name>/        pure C++20 modules: CMakeLists.txt, include/ms/<name>/, src/, tests/ (tests/doubles/)
adapters/<name>/       midi_juce, midi_host, platform_apple, ui_juce (same inner layout)
app/                   composition root (module `app`, library `ms_app`) and the GUI application target `MidiSurface`; `main` and the application class are in app/main/
                       the AUv3 plug-in target `MidiSurfacePlugin` (`juce_add_plugin`, format AUv3, no Standalone) is embedded in the GUI app on iOS through `XCODE_EMBED_APP_EXTENSIONS`; its classes live in app/src/plugin/ (inside `ms_app`), app/plugin/ holds only `PluginMain.cpp`; both targets carry the App Group entitlement (`MS_APP_GROUP_ID`, `group.<MS_BUNDLE_ID>`; at run time `platform_apple::resolveAppGroup` takes the `ALTAppGroups` entry AltStore wrote, else this id)
tests/                 cross-module suites: contract/, integration/, architecture/, golden/, smoke/
tools/                 developer scripts (coverage report) and two tool targets:
  gate_bench/          device-side gate application `gate_bench` (gates G2, G3, G4, G5, G7)
  midi_peer/           command-line MIDI peer on the Mac `midi_peer` (gates G4, G5, G7; REQ-NFR-005)
external/              JUCE (git submodule, pinned tag; added `SYSTEM`, built once as `ms_juce`), Catch2, nlohmann_json (pinned)
docs/                  this documentation
  gates/               one record per gate run (§16.0)
  device-tests/        recorded device-scenario results (REQ-QUAL-011, REQ-DEV-008)
.github/workflows/     CI
```

`gate_bench` and `midi_peer` are executables, not modules: they have no row in the matrix, no `ms_` prefix, and may link any module like `app`. `gate_bench` is the device-side application for every device gate, G2 to G5 and G7: it is composed from the real modules and adapters (same wiring as `CompositionRoot`) with a synthetic surface (64 knobs, 16 meters, 8 XY pads) and an internal MIDI generator, and runs the gate scenarios defined in `TESTING.md` (frame times, touch-to-send latency, transports, reconnect and resume, feedback). `midi_peer` is the peer on the Mac: it sends N messages per second to an endpoint, echoes what it receives, and measures round-trip time, loss and reordering. Both build with the macOS presets (`gate_bench` also for iOS); their procedures are in `TESTING.md`.

### 15.1 Compilers and standard
- C++20 (`CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_EXTENSIONS OFF`); Objective-C++ only in `platform_apple`.
- AppleClang from Xcode 26 (required for App Store uploads), GCC and MSVC for pure modules; minimum GCC and MSVC versions are fixed by the CI images chosen at G1. Only C++20 features available on all three are used.
- CMake 3.25 or later (presets schema 6); Ninja for macOS, Linux and Windows builds; Xcode generator for iOS. On the Mac, CMake and Ninja come from Homebrew.
- Tool sources on the Mac: `clang-tidy` and `clang-format` from Homebrew `llvm@22` (the Xcode command-line tools ship no `clang-tidy`; one source keeps formatting identical on the developer's Mac and in CI); `llvm-cov` and `llvm-profdata` from the Xcode toolchain through `xcrun`, because they must match AppleClang's profile format; `tools/coverage_report.sh` also needs `python3` (shipped with the command-line tools) to read the JSON of `llvm-cov export`.

### 15.2 Warnings (own targets only; third-party headers are `SYSTEM`; JUCE is compiled once as `ms_juce` without these flags, §6.3)
- Clang/AppleClang: `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual -Wnull-dereference -Wdouble-promotion -Wimplicit-fallthrough -Wswitch-enum -Werror`.
- GCC: the same plus `-Wduplicated-cond -Wlogical-op -Wuseless-cast`.
- MSVC: `/W4 /WX /permissive- /utf-8 /Zc:__cplusplus /EHsc` and the definition `_CRT_SECURE_NO_WARNINGS`: ISO library functions such as `std::getenv` are not deprecated by the standard, and C4996 under `/WX` would reject portable code.

### 15.3 Formatter and linter (REQ-QUAL-016)
- `.clang-format` at the root (LLVM base, 4-space indent, 100 columns, include blocks sorted: own module, `ms/`, third-party, standard). CTest test `format_check` runs `clang-format --dry-run --Werror` over sources.
- `.clang-tidy` at the root: `bugprone-*`, `cert-*`, `concurrency-*`, `cppcoreguidelines-*`, `misc-*`, `modernize-*`, `performance-*`, `readability-*` with a short documented exclusion list; `WarningsAsErrors: '*'`; enabled through `CMAKE_CXX_CLANG_TIDY` in `macos-debug` and the CI lint job; `.mm` files excluded. `cppcoreguidelines-avoid-non-const-global-variables` backs REQ-ARCH-016.
- The `tests/lint` tests are registered only when `MS_CORE_ONLY` is `OFF`: they need `llvm@22`, which the GCC and MSVC core jobs lack (§15.7 runs formatting in the macOS Format job).
- `format_check` is `tools/format_check.cmake`; it skips `external/` and every `fixtures/` folder (they hold deliberately wrong files). The `.clang-tidy` exclusion list and its reasons are in the file. Directory-level configs inherit the root file (`InheritParentConfig`) and add exclusions with reasons in their own header: every `tests/` tree (Catch2 idioms: `bugprone-unchecked-optional-access` after `REQUIRE`, cognitive complexity of `TEST_CASE` bodies, static test constants, plain-record doubles, `snprintf` helpers), `adapters/ui_juce` (JUCE-forced multiple inheritance, non-copyable views, JUCE-owned raw `new`, JUCE callbacks) and the one below. The root file also excludes `misc-no-recursion` (the Composite control tree is walked recursively), `cppcoreguidelines-pro-bounds-constant-array-index` and `readability-avoid-nested-conditional-operator`. `cmake/ClangTools.cmake` passes the active SDK (`CMAKE_OSX_SYSROOT`, else `xcrun --show-sdk-path`) to clang-tidy as `-isysroot`, because Homebrew's clang-tidy otherwise assumes the newest SDK, which a host may lack. Another directory-level exclusion: `modules/foundation/tests/doubles/.clang-tidy` inherits the root file and turns off `readability-inconsistent-declaration-parameter-name`, because `CountingAllocator.cpp` replaces the global `operator new` and `operator delete`, whose declarations in the standard library's `<new>` use reserved parameter names and carry the diagnostic.
- Each check has fixtures that must be rejected for their own reason (`tests/lint/`, CTest names `lint.*`: `format_violation`, `global_mutable`, `colour_literal_*`, and `colour_clean`, which must pass).
- CTest test `colour_literal_check` (a script in `tools/`) rejects hexadecimal colour literals, named `juce::Colours::*` colours and `juce::Colour` values built from literals (constructor, brace form or factory such as `fromRGB` or `greyLevel`, also behind a cast) under `adapters/ui_juce/src`; it is a text scan with the known gaps listed in the script header (DESIGN_SYSTEM P5).

### 15.4 Presets (`CMakePresets.json`)

All nine presets are committed in `CMakePresets.json` (schema version 6); there is no `CMakeUserPresets.json` in any procedure. Each configure preset uses `binaryDir` `${sourceDir}/build/${presetName}`. Cache variables (own names prefixed `MS_`):

| Variable | Values | Read by |
|---|---|---|
| `MS_CORE_ONLY` | `ON`/`OFF` (default `OFF`) | root `CMakeLists.txt`: skips `external/JUCE`, `adapters/`, `app/` and `tools/` targets |
| `MS_SANITIZER` | `""` (default), `address` (ASan + UBSan, `-fno-sanitize-recover=all`), `thread` (TSan, `-O1`) | `ms_add_module`: compile and link options on module, doubles and test targets |
| `MS_EXPECT_COMPILER_ID` | `""` (default), `GNU`, `MSVC` | root `CMakeLists.txt`: configure fails when `CMAKE_CXX_COMPILER_ID` differs; `core-linux-gcc` sets `GNU`, `core-windows-msvc` sets `MSVC`, so a core job cannot pass under another compiler; `-DMS_EXPECT_COMPILER_ID=` (empty) on the command line switches the check off for a local core-only configure with another compiler |
| `MS_TEST_SEED` | empty (default) or an integer | root `CMakeLists.txt`: when set, every `catch_discover_tests` call passes `--rng-seed <seed>` (CI: the run number; TESTING.md §12) |
| `CMAKE_OSX_DEPLOYMENT_TARGET` | empty (default) or a version | root `CMakeLists.txt`, before `project()`: empty becomes 12.0, or 16.0 when `CMAKE_SYSTEM_NAME` is `iOS` (ADR-19; the core presets on Linux and Windows also store 12.0 and ignore it) |
| `MS_COVERAGE` | `ON`/`OFF` | `ms_add_module`: `-fprofile-instr-generate -fcoverage-mapping`; `tests/` adds `coverage_gate` when `BUILD_TESTING` is `ON` |
| `MS_CLANG_TIDY` | `ON`/`OFF` | root `CMakeLists.txt` through `cmake/ClangTools.cmake`: finds `clang-tidy` from Homebrew `llvm@22` (§15.3; its keg is searched first, then the `PATH`; configure fails when it is missing) and sets `CMAKE_CXX_CLANG_TIDY` after `external/` is added, so only own C++ sources are checked (`.mm` files are OBJCXX and excluded) |
| `BUILD_TESTING` | `ON`/`OFF` (CTest's variable) | `ms_add_module`: builds `ms_<name>_doubles` and `ms_<name>_tests` and calls `catch_discover_tests` only when `ON`; root adds `tests/` only when `ON` |

| Preset | Platform, generator | `CMAKE_BUILD_TYPE` | Cache variables | Builds |
|---|---|---|---|---|
| `macos-debug` | macOS, Ninja | `Debug` | `MS_CLANG_TIDY=ON`, `BUILD_TESTING=ON` | everything, all tests; default developer preset |
| `macos-release` | macOS, Ninja | `Release` | `BUILD_TESTING=OFF` | app, `gate_bench`, `midi_peer` |
| `macos-asan` | macOS, Ninja | `Debug` | `MS_SANITIZER=address`, `BUILD_TESTING=ON`; test preset sets `ASAN_OPTIONS=halt_on_error=1:detect_stack_use_after_return=1` | everything, all tests |
| `macos-tsan` | macOS, Ninja | `Debug` | `MS_SANITIZER=thread`, `BUILD_TESTING=ON`; test preset sets `TSAN_OPTIONS=halt_on_error=1:second_deadlock_stack=1` | everything, all tests (REQ-QUAL-010) |
| `macos-coverage` | macOS, Ninja | `Debug` | `MS_COVERAGE=ON`, `BUILD_TESTING=ON` | every module that builds on macOS, adapters included, their tests, and `coverage_gate` (§15.5) |
| `ios-sim` | iOS simulator, Xcode | `Debug` | `CMAKE_SYSTEM_NAME=iOS`, `CMAKE_OSX_SYSROOT=iphonesimulator`, `CMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO`, `BUILD_TESTING=OFF` | app, `gate_bench` |
| `ios-device` | iPadOS/iOS device, Xcode | `Release` | `CMAKE_SYSTEM_NAME=iOS`, `CMAKE_OSX_SYSROOT=iphoneos`, `CMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM=$env{MS_DEVELOPMENT_TEAM}`, `BUILD_TESTING=OFF` | app, `gate_bench`; the signing team comes from the environment variable `MS_DEVELOPMENT_TEAM` |
| `core-linux-gcc` | Linux, Ninja, GCC | `Debug` | `MS_CORE_ONLY=ON`, `MS_EXPECT_COMPILER_ID=GNU`, `BUILD_TESTING=ON` | pure modules, their tests, architecture test |
| `core-windows-msvc` | Windows, Ninja, MSVC | `Debug` | `MS_CORE_ONLY=ON`, `MS_EXPECT_COMPILER_ID=MSVC`, `BUILD_TESTING=ON` | same as above |

On the iOS presets the Xcode build of `MidiSurface` also builds and embeds the AUv3 appex `MidiSurfacePlugin_AUv3` (`PlugIns/MidiSurface.appex`; id `${MS_BUNDLE_ID}.<last>AUv3`, manufacturer `Msrf`, code `Mscr`, fixed because AUM sessions store them). macOS presets build the plug-in classes inside `ms_app` for the tests but no appex (macOS AUv3 is not in v1). Appex and app share the App Group `group.${MS_BUNDLE_ID}`.

Tests are off where the binaries cannot run on the build host (`ios-sim`, `ios-device`; `catch_discover_tests` runs the test binary after the build) and in `macos-release`. Build presets: one per configure preset, with the same name. Test presets: one per configure preset with `BUILD_TESTING=ON` (`macos-debug`, `macos-asan`, `macos-tsan`, `macos-coverage`, `core-linux-gcc`, `core-windows-msvc`), same name, `output.outputOnFailure` true; `macos-asan` sets `ASAN_OPTIONS=halt_on_error=1:detect_stack_use_after_return=1` and `macos-tsan` sets `TSAN_OPTIONS=halt_on_error=1:second_deadlock_stack=1` (TESTING.md §3.8; a test binary run directly does not get them); `macos-coverage` sets `LLVM_PROFILE_FILE` to `${sourceDir}/build/macos-coverage/profiles/%p.profraw` (the profiles of the ordinary test run; `coverage_gate` does not read them, §15.5).

Intended commands: `cmake --preset macos-debug`, `cmake --build --preset macos-debug`, `ctest --preset macos-debug` (all unit, contract, stress, integration, architecture, golden and smoke tests with one command, REQ-QUAL-022); iOS: `cmake --preset ios-sim` then `cmake --build --preset ios-sim`.

### 15.5 Coverage (REQ-QUAL-002 to REQ-QUAL-004)
`tools/coverage_report.sh` merges profiles with `xcrun llvm-profdata` and reports with `xcrun llvm-cov`. Thresholds apply **per pure module**: lines ≥ 90 %, branches ≥ 80 %. Test code and doubles are excluded. `coverage_gate` fails the build when a pure module is below threshold or has no coverage data; it runs each module's own test executable with a profile of its own, and passes the module's static library to `llvm-cov` as well, so a source file no test references counts at 0 %. Adapters and `app` are built and measured in the same preset; their coverage is printed as a report without a threshold (they are covered by integration, contract and golden tests).

### 15.6 Test layout
- `modules/<name>/tests/` → `ms_<name>_tests` (labels `unit`, `contract`, `stress`).
- `tests/contract/` → header-only contract suites, instantiated by implementers' test targets.
- `tests/integration/` → `tests_integration`: MIDI loopback through virtual ports on macOS (REQ-QUAL-006, REQ-NFR-005), atomic file writes, composition-root smoke test (it needs a GUI session with a screen: it opens the main window; hosted macOS runners have one, taken from the JUCE sources, to be confirmed by the first CI run).
- `tests/architecture/` → `tests_architecture` (§6.4).
- `tests/smoke/` → `tests_smoke`: toolchain smoke test (C++20 compiles and runs); CTest prefix `smoke.`, label `unit`; built in every preset with tests.
- `tests/golden/` → `tests_golden` (macOS): every control type in every visual state through `DrawListRenderer` with JUCE's software renderer, plus whole screens; matrix and tolerance in `TESTING.md` (REQ-QUAL-008).
- Device scenarios (REQ-QUAL-011) and gate procedures are in `TESTING.md`; results are recorded in `docs/device-tests/` and `docs/gates/`.

### 15.7 CI matrix (GitHub Actions)

| Job | Runner | Preset | Runs |
|---|---|---|---|
| macOS full | macOS | `macos-debug` | build, all tests, clang-tidy |
| macOS ASan/UBSan | macOS | `macos-asan` | all tests |
| macOS TSan | macOS | `macos-tsan` | all tests |
| macOS coverage | macOS | `macos-coverage` | all tests + `coverage_gate` (thresholds on pure modules; adapter and `app` report without threshold) |
| iOS simulator | macOS | `ios-sim` | build |
| Linux GCC | Ubuntu | `core-linux-gcc` | pure build + tests + architecture test |
| Windows MSVC | Windows | `core-windows-msvc` | pure build + tests + architecture test |
| Format | macOS | — | `format_check` with `clang-format` from Homebrew `llvm@22` (the macOS jobs install `llvm@22`, CMake and Ninja from Homebrew) |
| Schema check | Ubuntu | — | validates `docs/examples/*.midisurface` against `docs/schema/project.schema.json` with `npx --yes ajv-cli@5.0.0` (exact version; blocks merge, TESTING.md §12) |
| Tools | macOS | `macos-release` | build `gate_bench` and `midi_peer` (no gate run in CI) |

`ios-device` builds and device scenarios run locally on the owner's Mac (REQ-DEV-004).

The workflows are `.github/workflows/ci.yml`; one job per row, named as in the table. They use only two GitHub-owned actions, each pinned to a commit: `actions/checkout` (v7.0.1, with submodules) and `actions/upload-artifact` (v7.0.2, the coverage report). Both are proposed and await the owner's approval under the dependency rule (AGENTS.md §4, ADR-07). `tools/ci_local.sh` runs the macOS jobs and the schema check in the same order on the Mac and lists every step it had to skip (no full Xcode, no Node.js) instead of passing it silently. `tools/check_workflows.rb`, run by CTest test `ci.workflows` (registered with the `tests/lint` tests, when `ruby` is found), checks that the workflow files parse, that each preset and repository path a step names exists and that every job of the table is present with exactly the expected command lines; `tests/ci/mutate.rb` damages a copy of `ci.yml` in 24 ways (CTest `ci.mutation_*`) and the checker must reject each for its own reason.

Whether CoreMIDI virtual ports work on hosted macOS CI runners is unverified. If they do, the `midi_juce` loopback tests (contract suites against the real backend, `tests_integration` loopback) run in the macOS CI jobs; otherwise they are excluded there by CTest label and run on the developer's Mac only. The outcome is recorded with gate G1 (§16.0).

---

## 16. Architecture decision records

### 16.0 Gate outcome log (REQ-DEV-013)

Each gate run is recorded in `docs/gates/` (one record per run: date, build, devices, measurements, verdict). The table below holds the latest verdict per gate and links its record.

| Gate | Affects | Outcome (record in `docs/gates/`) | Resulting change |
|---|---|---|---|
| G1 Build | §15, ADR-07 | pending | — |
| G2 Rendering | ADR-01, ADR-12, ADR-19 | pending | — |
| G3 Latency | ADR-08 send path | pending | — |
| G4 Transports | `PLATFORM_SUPPORT.md` | pending | — |
| G5 Reconnect, resume | §8e, §8g | pending | — |
| G6 Free account | `PLATFORM_SUPPORT.md` | pending | — |
| G7 Feedback | ADR-14 | pending | — |
| G8 AUv3 in AUM | ADR-21, `PLATFORM_SUPPORT.md` | pass, 2026-12-22 (`G8-2026-12-22.md`): S1 appex signed, installed and loaded in AUM on a free account; S2 MIDI out reaches a synth; S3 inbound MIDI and host transport read; S4 the appex reads the app's file in the App Group (the `flock` part is covered by a macOS test and DT-26) | AUv3 mode built (ADR-21); the App Group is needed, with the fallback of §ADR-21 kept |

### ADR-01 — Framework: JUCE 9 in adapters only
- **Status:** Provisional → G2.
- **Context:** Brief §3 prefers JUCE 8; JUCE 9.0.7 is current. JUCE renders on the CPU through CoreGraphics on iOS; 120 Hz behaviour is unverified. The independent evaluation ranked native Swift first and JUCE second, conditional on its renderer (§3.2).
- **Decision:** JUCE 9.0.x pinned, used only in `midi_juce`, `ui_juce` and `app` (REQ-ARCH-019, REQ-ARCH-020).
- **Alternatives:** native Swift UI over the C++ core (fallback rung 3); Flutter, Qt, Compose Multiplatform, Slint (§3.2).
- **Consequences:** about 90 % shared code; a CPU renderer risk contained in one module. Fallback ladder: optimise caching and the Metal layer → GPU-backed display-list renderer inside JUCE → native Swift UI (§14.6). If the last rung is taken, the small JUCE-backed service implementations in `ui_juce` (`AppPaths`, `Scheduler`, `KeepAwake`, `FileExchangeUi`, `BluetoothMidiUi`) are re-implemented in the platform adapter; storage, including settings, is unaffected.
- **Related:** REQ-ARCH-019, REQ-ARCH-020, REQ-NFR-001, REQ-DEV-011.

### ADR-02 — Ports-and-adapters with a pure C++20 core
- **Status:** Accepted.
- **Context:** Brief §2 requires porting without rewriting the core; the owner requires strict module separation.
- **Decision:** 15 pure modules in three layers, 3 adapters, 1 composition module; ports owned by inner modules; matrix enforced by CMake and the architecture test (§6).
- **Alternatives:** four coarse targets (rejected: boundaries not enforceable); JUCE throughout (rejected: no portable core, G2 failure would mean a rewrite).
- **Consequences:** more targets and interfaces; every dependency is visible and tested; pure modules build on three compilers.
- **Related:** REQ-ARCH-001 to REQ-ARCH-005, REQ-QUAL-009, REQ-QUAL-012, REQ-QUAL-013, REQ-QUAL-020.

### ADR-03 — Typed immutable document instead of `juce::ValueTree`
- **Status:** Accepted.
- **Context:** Brief §3 offers `ValueTree` or an alternative; the core must be JUCE-free and thread-safe.
- **Decision:** `model` is an immutable typed value with invariants checked on construction and structural sharing.
- **Alternatives:** `juce::ValueTree` (JUCE in the core, dynamic typing, no official JSON); a mutable object graph with locks.
- **Consequences:** compile-time checking; snapshots shareable across threads; cheap undo; edits allocate new nodes on the main thread.
- **Related:** REQ-ARCH-011, REQ-ARCH-021, REQ-DATA-027.

### ADR-04 — Undo/redo by commands over document snapshots
- **Status:** Accepted.
- **Context:** Every document change must be undoable, at least 100 steps; a drag produces many changes.
- **Decision:** `EditCommand::apply` returns a new `Project`; `DocumentHistory` stores snapshots with gesture coalescing; runtime values are not in history.
- **Alternatives:** inverse operations per command (more code, more error-prone).
- **Consequences:** pure, testable commands; memory bounded by structural sharing.
- **Related:** REQ-EDIT-014, REQ-PERF-002.

### ADR-05 — JSON with nlohmann/json confined to `storage`
- **Status:** Accepted.
- **Context:** The file format must be documented JSON, validated with precise errors and migrated before load.
- **Decision:** nlohmann/json, private to `storage/src`; parse → migrate on JSON → structural check → build model through its factories → `registry::validate`; exceptions caught inside.
- **Alternatives:** `juce::JSON` (JUCE in the core); a hand-written parser (more code to test).
- **Consequences:** one header-only dependency; no JSON type in any public header.
- **Related:** REQ-ARCH-023, REQ-DATA-020 to REQ-DATA-026.

### ADR-06 — Catch2 and per-module test executables
- **Status:** Accepted.
- **Context:** TDD with fast, local feedback for agents; tests must not link the GUI app.
- **Decision:** Catch2 v3; one `ms_<name>_tests` per module registered with CTest; cross-module suites in `tests/`; contract suites as templates.
- **Alternatives:** `juce::UnitTest` (weaker diagnostics, JUCE in pure tests).
- **Consequences:** a failure names its module; pure tests run on Linux and Windows.
- **Related:** REQ-QUAL-001, REQ-QUAL-005, REQ-QUAL-022.

### ADR-07 — Dependencies pinned in `external/`
- **Status:** Accepted.
- **Context:** Reproducible, offline builds with minimal dependencies.
- **Decision:** JUCE, Catch2 and nlohmann/json as git submodules in `external/`, each pinned to a release tag (versions recorded here at G1). No package manager, no download at configure time. Adding a dependency requires an ADR. Tools that are not linked into the product (documentation and CI checks such as `ajv-cli`) are pinned by exact version in the CI definition and are not vendored in `external/`.
- **Alternatives:** CMake `FetchContent` (network at configure); system packages (not reproducible).
- **Consequences:** builds work offline; updates are explicit commits. Licence texts of Catch2 and nlohmann/json were checked (`docs/LICENSING.md`).
- **Related:** REQ-DEV-004, REQ-DEV-006, REQ-DEV-007, REQ-DEV-011.

### ADR-08 — Threading model and snapshot publication
- **Status:** Accepted; send path Provisional → G3.
- **Context:** Low latency, no glitches from MIDI bursts, safe sharing.
- **Decision:** threads and rules of §9: immutable snapshots via `SnapshotSlot`, atomic `ValueStore`, SPSC queues, per-frame pull, real-time-safe input path. Outgoing MIDI is sent synchronously on the main thread with dedup.
- **Alternatives:** a sender thread from the start (extra hop and queue); locks around shared state (priority inversion on the input thread).
- **Consequences:** shortest send path; main-thread stalls delay sends. G3 fallback: sender thread with an SPSC queue; changes only `application` (`RouterSink`) and `Router` threading.
- **Related:** REQ-ARCH-011 to REQ-ARCH-013, REQ-NFR-002, REQ-QUAL-010.

### ADR-09 — Typed `MidiEvent`, MIDI 1.0 codec in the core, MIDI 2.0 as a later codec
- **Status:** Accepted.
- **Context:** MIDI 1.0 now; MIDI 2.0 must stay possible.
- **Decision:** `MidiEvent` carries kind, channel, index, value and bit width; `Midi1Codec` implements `MidiCodec` in `midi`; adapters pass bytes only.
- **Alternatives:** raw bytes through the app; JUCE `MidiMessage` in the core.
- **Consequences:** mapping and storage are independent of the wire protocol; a UMP codec can be added later (REQ-MIDI-015, `FUT`).
- **Related:** REQ-MIDI-001, REQ-ARCH-009, REQ-ARCH-010.

### ADR-10 — Logical ports mapped per device
- **Status:** Accepted.
- **Context:** Projects must be shareable; endpoints differ per device.
- **Decision:** projects declare logical ports; device settings (`storage::DeviceSettings`, persisted by `storage::SettingsStore`) store endpoint references per logical port, and `application` turns them into a `routing::PortMap`; reconnect matches by identifier, then name. The architecture supports any number of logical ports and open endpoints from the first release; the MVP UI shows and maps only the project's default logical port (`defaults.port`) with one input and one output endpoint; other declared ports are preserved and not shown (REQ-CONN-013, REQ-CONN-014 are `V1`).
- **Alternatives:** device names in the project (breaks sharing).
- **Consequences:** an opened foreign project shows unmapped ports to map (REQ-CONN-017).
- **Related:** REQ-CONN-011 to REQ-CONN-017, REQ-DATA-011, REQ-DATA-019.

### ADR-11 — Layout variants; fixed first, adaptive in V1, responsive containers later
- **Status:** Accepted.
- **Context:** Responsive reflow conflicts with WYSIWYG (PRD §10, conflict 2).
- **Decision:** variants with their own canvas; MVP one variant with `contain`/`stretch`; V1 several variants sharing controls and bindings; responsive containers `FUT`.
- **Alternatives:** automatic reflow from the start.
- **Consequences:** placements live outside controls; `layout` stays pure geometry.
- **Related:** REQ-LAYOUT-004, -005, -013, -014, -015, -016.

### ADR-12 — Display lists and the static/dynamic layer rule
- **Status:** Accepted.
- **Context:** CPU rendering budget (G2); WYSIWYG; renderer replaceability.
- **Decision:** each control type's painter produces a static and a dynamic `DrawList` from a closed primitive set; `ControlView` caches the static layer and repaints the dynamic one (DESIGN_SYSTEM §2).
- **Alternatives:** per-type JUCE components (logic in the adapter, untestable without GUI, lost on G2 fallback).
- **Consequences:** visuals are text-snapshot tested on every compiler; a new type adds no `ui_juce` code; a renderer swap keeps all painters.
- **Related:** REQ-ARCH-006, REQ-ARCH-014, REQ-ARCH-015, REQ-QUAL-007, REQ-QUAL-008, REQ-NFR-001.

### ADR-13 — UI refresh by per-frame pull
- **Status:** Accepted.
- **Context:** Up to 1,000 incoming messages per second must not cause 1,000 repaints.
- **Decision:** MIDI threads set dirty flags; the UI pulls once per VBlank and repaints only changed dynamic bounds.
- **Alternatives:** push notification per message (`callAsync` per event).
- **Consequences:** bounded UI work; at most one frame of visual delay.
- **Related:** REQ-ARCH-013, REQ-PERF-004, REQ-NFR-001.

### ADR-14 — Feedback and loop-prevention rules
- **Status:** Provisional → G7.
- **Context:** Feedback is MVP; loops and touch fights must not occur.
- **Decision:** a value received through a binding is never sent back through that binding (it never runs that binding's outgoing pipeline, and the received raw value becomes the binding's last-sent value for deduplication); incoming values do not change a touched control; no echo filter; an inbound change is never sent through any binding, the channel's other bindings included (`MIDI_SPEC.md` §9.1 rule 6). Exact rules in `MIDI_SPEC.md` §9.
- **Alternatives:** global "ignore input while sending" windows; an echo filter on the input path — rejected because it breaks two controls that share one message (the second can only follow through the target's feedback) and can hide a real change of the target.
- **Consequences:** rules are unit-testable in `control_engine`; `routing` only tags the source. After release, late echoes of the user's own values are applied in order; gate G7 measures this. G7 fallback: a release hold-off defined in `MIDI_SPEC.md` §9; module structure unchanged.
- **Related:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004.

### ADR-15 — `Result`-based error handling
- **Status:** Accepted.
- **Context:** Explicit errors across modules; three compilers; real-time paths.
- **Decision:** §11: `Result<T, Error>`, four categories, no exceptions across module boundaries, status enums on the real-time path.
- **Alternatives:** exceptions (hidden control flow, cost on real-time paths); error codes without payload (no JSON paths).
- **Consequences:** every failure is visible in signatures and testable.
- **Related:** REQ-QUAL-015, REQ-DATA-026.

### ADR-16 — Composition root, constructor injection, no global state
- **Status:** Accepted.
- **Context:** Testability and replaceable adapters.
- **Decision:** `app::CompositionRoot` constructs every object in dependency order and passes references through constructors; registries are filled there and then read-only. No singletons, service locators or global mutable state in our code (JUCE's internal singletons are outside it).
- **Alternatives:** singletons; a service locator.
- **Consequences:** any object can be built in a test with doubles; wiring is in one file.
- **Related:** REQ-ARCH-016.

### ADR-17 — Quality gates: warnings as errors, clang-format, clang-tidy, sanitizers, coverage thresholds, three-compiler CI
- **Status:** Accepted.
- **Context:** Agents need automatic, objective feedback.
- **Decision:** §15: warnings as errors, format and lint checks, ASan/UBSan and TSan builds, per-module coverage thresholds, AppleClang/GCC/MSVC CI.
- **Alternatives:** review-only quality control.
- **Consequences:** slower CI; regressions fail early.
- **Related:** REQ-QUAL-002 to REQ-QUAL-004, REQ-QUAL-010, REQ-QUAL-012, REQ-QUAL-014, REQ-QUAL-016.

### ADR-18 — Licensing path
- **Status:** Accepted; the licence of the own code is Apache-2.0 (owner decision, 2026-12-20; `docs/LICENSING.md`).
- **Context:** Open-source project, App Store distribution later.
- **Decision:** own code under Apache-2.0; JUCE under the free Starter licence (revenue cap USD 20k); AGPLv3 JUCE not used.
- **Alternatives:** AGPLv3 JUCE (doubtful on the App Store); paid JUCE tiers (needed above the cap).
- **Consequences:** whether Starter permits publishing the app's own source is unverified: the vendor confirmation was not requested and the repository was published without it (PRD §10, conflict 9; `docs/LICENSING.md` §2); contributor seats per JUCE clause 1.7.
- **Related:** REQ-DEV-010, REQ-DEV-011.

### ADR-19 — Minimum OS versions
- **Status:** Provisional → G2.
- **Context:** Older iPads may not meet G2; Xcode 26 targets iOS/iPadOS 15 and macOS 11 at the lowest.
- **Decision:** iPadOS 16, iOS 16, macOS 12.
- **Alternatives:** iPadOS 15 (more devices, older hardware); iPadOS 17 or later (fewer devices).
- **Consequences:** G2 measurements may raise the values; final values are recorded in `PLATFORM_SUPPORT.md`.
- **Related:** REQ-PLAT-006.

### ADR-20 — Bundled OFL typefaces (Night Desk)
- **Status:** Accepted (owner approved the Night Desk redesign and its fonts, 2026-12-21).
- **Context:** The Night Desk design sets words as printed panel legends and numbers as a readout; the system typeface cannot give a condensed legend face and a monospaced value face on every target.
- **Decision:** bundle Barlow Semi Condensed (Medium, SemiBold) and JetBrains Mono (Medium, Bold), both SIL Open Font License 1.1, in `app/resources/fonts` with their licence files; `juce_add_binary_data` builds the target `ms_fonts`, linked privately by `app` only; the composition root creates the four `juce::Typeface`s and hands them to `ui_juce::MsLookAndFeel`, which resolves the default sans-serif to Barlow and the name `JetBrains Mono` to the mono face (DESIGN_SYSTEM §6.1). No other module sees font files.
- **Alternatives:** system UI typeface with tabular digits (the earlier §6.1; looks like a generic app, U-research); Inter 4 (one family, no condensed legends).
- **Consequences:** about 0.6 MB in the binary; the OFL notices are shown in Settings → Licences and listed in `docs/LICENSING.md` §3; OFL forbids selling the fonts alone, which the app does not do.
- **Related:** DESIGN_SYSTEM §6.1, PLATFORM_SUPPORT §8.7, `fast3/redesign-proposal.md`.

### ADR-21 — AUv3 MIDI-processor mode: a second composition root over a host-bus MIDI adapter
- **Status:** Accepted and implemented on iPadOS (owner approved the AUv3 design; gate G8 passed, `docs/gates/G8-2026-12-22.md`; packages P1 to P5 in FAST_TRACK). Device scenario DT-26 pending.
- **Context:** the app should run inside a host such as AUM as an AUv3 MIDI processor, with its UI as the plug-in window, feedback in from the host and the host transport driving beat repeat.
- **Decision:** the AUv3 is embedded in the gui app (not built through the Standalone wrapper). A new pure adapter `midi_host` implements the four routing ports over the host MIDI bus, so `Router`, `InputPipeline` and the engine are reused unchanged: the Router's own virtual source maps to host MIDI out, its virtual destination to host MIDI in; the render thread acts as "midi-input" and as the consumer of the outgoing queue. Host transport becomes synthesized MIDI clock (`HostClock`: FA on start, F8 per 1/24 beat) fed through the same inbound path; there is no MIDI thru. The plug-in shares the project library with the app through an App Group folder, synchronised by the app as a three-way merge against a hash ledger (a conflict keeps both, no tombstones, `flock` around writes to the exchange folder, a base check on plug-in writes). Per-instance state lives in the host session.
- **Alternatives:** a `HostPort` concept in `Router` or `Engine` (changes public ports for nothing); relying only on host MIDI clock (every user would have to route it); sample-accurate output and repeat on the render thread (moves the engine off main).
- **Consequences:** output latency grows by at most one render block; while the host is stopped the internal tempo is used; FA aligns tick 0 to the start point, not to a bar line; the matrix gains the row `midi_host`; `app` gains a second root (`PluginRoot`, §5.19) and the `platform_apple` row gains `storage` (for `FileExchangeLock`).
- **As built (where the code differs from the first design, the code wins):**
  - Session blob: `MSAU | u32 version = 1 | u32 page | u32 flags | u64 base | JSON` (DATA_MODEL §9.4). `flags` and `base` were added because `FileProjectRepository::save` stamps `modifiedAt`, so the hash of the in-memory project never equals the file's; the blob carries the base hash the instance holds for the file and restore calls `noteBase(id, base)`. After a guarded save redirected into a copy, the blob carries the copy's id and name.
  - The blob cache is refreshed on main by the 30 Hz timer (dirty flag from `facade.changed`, plus a comparison of `placementOf` with what the cache was built from) and synchronously when the host asks from main; an unreadable or pending blob is kept byte for byte.
  - Frames: the editor stamps each display refresh; the processor's 30 Hz timer runs `facade.frame()` when the last stamp is older than 50 ms, or in the library.
  - `UiDeps::libraryShared` was added beside `hosted` (the "Library not shared with the app" line). `AppFacade`'s built-in ids are `application::kBuiltinProjectIds`, used by both the seeding table and `PluginRoot`.
  - `GuardedProjectRepository` grew `placementOf`; `list()` fills a separate `shown_` map that only `remove` trusts; a conflicted save redirects into one copy per instance and id; the exchange lock retries `LOCK_NB` for about 1 s.
  - A sync pass whose replica looks reset (a folder missing or unreadable, or empty while the ledger lists two or more projects) acts like a lost ledger: copies and merges, no deletions.
  - Ceilings kept on purpose are listed in FAST_TRACK (AUv3 debts).
- **Gate:** G8 passed (§16.0). **Device scenario:** DT-26 (TESTING §14), still to be run.
- **Related:** `fast3/auv3-design.md`, PLATFORM_SUPPORT (AUv3 transport).

---

## 17. Open architectural questions

Details and risk ratings are in `RISKS.md`.

| # | Question | Current position | Settled by |
|---|---|---|---|
| 1 | Is a spin-locked `shared_ptr` copy in `SnapshotSlot` fast enough on the input path, or should `std::atomic<std::shared_ptr>` be used where all three standard libraries provide it lock-free? | Spin lock (portable, bounded) | Stress test + G3 |
| 2 | Does JUCE's `MidiInput::stop`/destruction guarantee no callback after return, as `MidiReceiver::close` requires? | Assumed; verified by integration test | Stage 0 integration test |
| 3 | On which thread do JUCE 9 disconnection-listener callbacks run? | Adapter marshals to main regardless | G5 |
| 4 | Is `MidiOutput::sendMessageNow` cheap enough on the main thread under G2 load (its CoreMIDI path takes a lock)? | Synchronous send | G3 |
| 5 | Does any MIDI work continue while the app is backgrounded or the screen locked? | No teardown on suspend, refresh on resume | G5, G6 |
| 6 | If rung 3 of the G2 ladder is taken, the JUCE-backed implementations of `AppPaths`, `Scheduler`, `KeepAwake`, `FileExchangeUi` and `BluetoothMidiUi` go with `ui_juce` and are re-implemented in the platform adapter (ADR-01); Swift–C++ interop for presentation models is unverified. | Keep presentation APIs to plain structs, `std::string`, `std::vector`, `std::span` | G2 outcome |
| 7 | Starter's permission to publish the own code (the own-code licence is decided: Apache-2.0). | ADR-18 | Owner |
| 8 | Does JUCE's kiosk mode hide the status bar, auto-hide the home indicator and defer system edge gestures on all edges on current iPadOS and iOS? | `ui_juce` stays on kiosk mode only (no Objective-C++); a gap found by the Stage 0 check (RISKS.md U27) is decided by an ADR: a limitation in PLATFORM_SUPPORT.md, or a new port in `application` implemented by `platform_apple` | Stage 0 check, device scenario DT-19 |
| 9 | Do CoreMIDI virtual ports work on hosted macOS CI runners, so the `midi_juce` loopback tests can run in CI? | Run in CI if they do, otherwise on the developer's Mac only | G1 |
