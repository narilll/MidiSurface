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

Process (owner's instruction): no per-task review, fix round, sanitizers, coverage gate, GCC/MSVC,
clang-tidy or doc updates during the day; several backlog tasks folded into each package, commits
`WP-NN:`; one integration and review pass at the end.

Architecture and scope
- Inbound MIDI is applied on the main thread once per frame, not on the MIDI thread; no
  `Scheduler`/io-worker, saves are synchronous.
- `model` is plain aggregates with `std::vector` and one `validateProject`; `Style.color` is a token
  string; `BindingTarget` has the five MVP kinds.
- `design` tokens are looked up by name; no `TokenId`, `resolveTheme` or theme overrides.
- `DrawList` has no `Path` and `Icon`; no `SurfaceAnimator`, fades, fine adjustment or layer caching.
- `layout` fit is an enum; no `CurveRegistry` (linear only); `Router` has one selected input and
  output instead of a `PortMap`.
- `AppMode` is an enum, not a variant of state objects.
- Contract suites for the new ports, golden images and gate tools are deferred; `ports.txt` unchanged.
- Palette adds a control by tap, not by drag (REQ-EDIT-002 deferred).

WP-00 (skeleton and headers)
- Classes implemented by another package hold `struct Impl; std::unique_ptr<Impl> impl_;`; they and
  all ports are non-copyable and non-movable (DocumentHistory is move-only).
- `modules/design/CMakeLists.txt` created; root CMake adds `external/nlohmann_json` outside the
  `MS_CORE_ONLY` guard.
- `ResolvedTheme` gains `hasColour`/`hasNumber`; only `builtinDark()` is a stub (nine tokens).
- `BehaviorRegistry` is header-only; `ControlBehavior` is an interface filled in by WP-05.
- No `operator==` on `OutgoingMidi`, `InboundEvent`, `LoadedProject`; model id tags are named structs.
- `valueKind` never returns noteStream in the MVP; `effective*` helpers return neutral defaults for
  missing keys; `snapToGrid` with grid <= 0 returns the value.
- `Router::drainInbound` takes the selected input before the virtual destination; SysEx and
  real-time are dropped.
- `midi_juce::JuceMidiBackend` declared by WP-00 (not in plan §3); other headers (editing,
  storage, application, presentation, ui_juce) laid out per the WP-00 decision file.

WP-01a/01b (midi, routing)
- The decoder emits sysEx events; the pipeline drops them (counters exposed).

WP-03 (model, editing)
- Control ids unique project-wide; binding ids per control; page/port/variant ids per list.
- `E_NESTING_TOO_DEEP` above 8 ancestors; child bounds checked against the container's placement.
- `registry::validate` accepts integral doubles for integer props; `style.color` must start `palette.`.
- `DocumentHistory::apply` failure returns the first issue's code with all issues; 200 undo steps;
  same-key coalescing replaces the current state.
- `newControl` sets `label` only when declared; binding ids `b1`, `b2`, ...; unused CC/note numbers.
- `MoveControlsCommand` fails without a placement; `ResizeControlCommand` adds one.

WP-04 (mapping, layout)
- Per-axis keys for xyPad (`invertX`/`defaultX`...); compile errors `E_TYPE_NOT_SUPPORTED` and
  `E_SOURCE_UNKNOWN`; a control without placement is omitted with its children; `snapToGrid` rounds half up.

WP-05 (control_engine)
- Knob dial and xyPad field subtract an 18 pt label row only when the label is non-empty; fader
  track is the whole frame.
- `publish` keeps `lastRaw` and note state only for an unchanged project id (later refined by the
  review fix: carried by binding id with an unchanged target).
- Trigger pulse is 100 ms from `Clock::now()` at the press; `cancelAllPointers` ends pulses.
- The outgoing pipeline runs on every gesture output; dedup and note state decide what is sent.
- MIDI_SPEC §9.1 touch race repair not implemented (inbound is applied on main).
- `ControlBehavior` virtuals have do-nothing defaults plus `multiTouch()`.

WP-06 (design, painters, scene)
- No `radius.full` token; toast durations are `toastInfo` 3000 and `toastWarning` 5000.
- Painters truncate with 0.55 x font size per glyph; label row shown when non-empty and the frame is
  at least 32 pt taller; row height 20 pt for fonts of 13 pt or more.
- Knob dial is min(width, height minus label row); xyPad readout uses `labelFont`, `text.secondary`.
- One button look for momentary, toggle and trigger; feedback tick drawn whenever state is `feedback`.
- `buildScene` skips controls without definition or painter; missing descriptors read as absent.

WP-07 (storage)
- Theme V1 keys and `match` are refused with `E_FEATURE_NOT_SUPPORTED`.
- `save` stamps `modifiedAt` (and `createdAt`); ids must match `^[A-Za-z0-9_-]{1,64}$`
  (`storage.invalid_id`); `decodeStructural` added as a test seam.

WP-08 (application)
- `open` publishes an empty surface first; the seeded projects are "MIDI Mixer" (the MIDImix layout) and "Live Set",
  each once ever (UX-LIB-18).
- `pointer()` reaches the engine only in performance mode; library mode drains and drops inbound.
- A failed autosave resets the 2 s timer with one notice per attempt; a validated edit that fails to
  compile is undone; deleting the open project closes it without saving.
- `selectInput`/`selectOutput` always emit `changed`; `enterEdit`/`enterPerformance` are no-ops
  except from the other session mode; `setCurrentPage` ignores out-of-range or same page.
- Tests used a local loopback fake instead of the WP-01b doubles.

WP-09 (presentation performance, library)
- A release at or after 1000 ms still completes the exit; a second `exitDown` is ignored.
- Hit-test uses `scene().layout`; the scene is rebuilt every frame; the library shows modified time
  as `YYYY-MM-DD HH:MM`.

WP-10 (presentation editor)
- Pure rules in `presentation/editor/EditorRules.h`; add uses the first free grid position (fast
  plan wins over UX-EDIT-04).
- No group scope (UX-SEL-02): a press selects the topmost hit, single selection only.
- Snap toggle is session-only (`setGridSnap`); `SetGridCommand` not built (UX-EDIT-28).
- Channel 0 means project default, -1 and 17 are `E_RANGE`; binding channel/number/range checked in
  `BindingEditorModel`, not in the validators.
- A fixed-program programChange forces direction out and drops the range; new bindings take the
  lowest unused CC 1-119 or drum note from 36.
- Inspector shows raw 0-1 values and has no orientation swap (UX-INSP-03/04); `style.color` choices
  from the theme palette slots.
- A cancelled gesture that already applied a step calls `undo()`; coalesce keys seeded from the clock;
  overlay geometry from `layout::resolvePage`.

WP-11/12 (ui_juce)
- ~~Strip metrics are constants~~ (the Performance capsule of the UX redesign uses tokens); no pointer
  cancel on mouse exit; semibold drawn as bold.
- macOS data directory is `~/Library/Application Support/MidiSurface` (integration fix).
- `FileProjectRepository::list` renames a hand-copied file to `<id>.midisurface`.

Round 2 (packages `R2-NN`, plan `fast2-plan.md` §6)
- `[.pending]` tests instead of merge waits; one integration pass at the end.
- Learn detector and monitor history live in `application` (not `mapping` or a `diagnostics`
  module): inbound is drained on main in the facade. Monitor: no producer rings, no drop counter,
  direction filter only; the inbound endpoint is the selected input's name.
- Own virtual ports are not offered in the endpoint menus; no `BluetoothMidiUi` port: `ui_juce`
  calls `juce::BluetoothMidiDevicePairingDialogue` directly.
- Selection at page scope only; no multi-selection resize, arrange, zoom/pan, guides, Tab cycling,
  hover; several selected controls show no inspector fields.
- ~~Export from the library only~~ Edit Mode exports too (⇧⌘E, "…" menu; UX redesign).
- Status bar hidden in every mode; no deferred edge gestures (use Guided Access).
- Notices wait during Performance (no capsule status text); banners `portMissing`, `portUnmapped`,
  `saveFailed` only.

R2-00 (contract)
- `RouterSink` is nested in `AppFacade::Impl`; `Impl::notice` takes an optional `code`.
- `InspectorModel` keeps `setSelection(optional)` beside the vector overload.
- Storage doubles live in `ms::storage`; `InMemorySettingsStore::load` returns `resetOnLoad` every call.
- `FakeNetworkMidiSession` starts disabled; `UnavailableNetworkMidiSession` returns `network.unavailable`.

R2-01 (storage)
- Settings file: only `format` and `schemaVersion` required (DATA_MODEL §9.2 says otherwise); an
  invalid file is renamed `settings.invalid-<UTC timestamp>.json`.
- Runtime state file is closed; values clamped to 0..1, binary rounding left to the facade;
  `values` is control id, channel name, number.
- `E_DUPLICATE_KEY` found by a second parse in `decodeStructural`.

R2-02 (control_engine, routing)
- `WheelEvent` deltas are points when `precise`, lines otherwise; knob and fader use `deltaX - deltaY`.
- After a reset (⌥-down, double-tap) the rest of the gesture is ignored; a double-tap compares the
  two `down`s and consumes both taps (later: only presses that stayed a tap count, review fix 6).
- Touch fine hold decided at the first move past 4 pt; mouse uses only Shift; Shift is relative.
- `resetSentState` forgets `lastRaw` and note states without sending note offs.
- `connectionEpoch` counts output opens only (review fix 2); matching by identifier, else exactly
  one name; own endpoints by identifier only, no unit test for review 12.

R2-03 (editing)
- Codes `E_LENGTH`, `E_LAST_PAGE`, `E_RANGE` (grid size 4, 8, 16, 24), others `edit.*`.
- Names trimmed, counted in code points; `MovePageCommand` clamps `toIndex`; `AddPageCommand`
  refuses an existing id (`edit.duplicate_page`).
- Paste shifts the whole set by the offset, then pulls the bounding box into the canvas.

R2-04 (application)
- Runtime state written 2 s after the first unwritten change (throttle, not debounce).
- Opening an unmapped project selects the defaults and stores no mapping; the first choice of one
  direction seeds the other from the current default; by-name re-match skips facade selections.
- Only `networkSessionEnabled == true` is applied at start and resume.
- Persistent channels: continuous and toggle binary, never gates.
- Settings save failure is a warning with no catalogue code.
- A failed publish after undo/redo steps back and raises `commandFailed`.

R2-05 (application: learn, library, monitor)
- Duplicate and import read and write `deps.settings` directly (later: copy kept in memory too).
- Qualifying inbound events are queued and applied once at the end of `frame()`; inbound F8 and FE
  are not in the monitor history.
- A learned binding is `inout`, source first channel, id lowest free `b<n>`; "Ignored ..." for an
  unusable capture is unreachable with MVP controls (no test).
- Replacing the open project on import is refused (`app.import.open`).

R2-06 (presentation editor)
- A hit on a child selects its top-level control; a tap on a multi-selection member reduces it, a
  drag moves all; multi-move snaps and clamps the bounding box.
- Touch marquee only in selection mode (no long-press marquee); nudges coalesce within 1000 ms.
- Selection pruned lazily on `changed` and each call; paste counts live in `EditorCanvasModel`.
- Deleting the edited page switches to its successor; an out-of-range page clamps to the last.
- `kNudgeCoalesce`, `kPasteOffset` (16), `kMaxPages` (100) are constants, not tokens.
- `closeProject` emits `changed` after `history.reset()`, with mode set to library first.

R2-07 (presentation library, notices, monitor)
- Library "modified" text built in UTC; no time-zone port. Rename error `presentation.library.name_invalid`.
- Toasts and banners empty in Performance; fourth error toast drops the oldest; banners also hide in
  the Library; banner texts written by the agent.
- Monitor takes the facade history at creation; pause freezes the rows; hex of polyPressure, CC14,
  NRPN/RPN built in `MonitorModel.cpp` (the encoder rejects them); sysEx rows show "N bytes".

R2-08 (editor view)
- Toolbar labels shortened, buttons 40-92 pt; side panels start hidden below ~920 pt.
- Touch long press on the canvas opens the context menu; no empty-canvas long-press marquee.
- Dragged tab follows the pointer, neighbours slide; Return on a palette tile not built.

R2-09 (library, connections, notices views)
- Export result and import read failures show in the library error label, not a toast.
- Issue dialog is a `MessageBox` text list (first 100 rows); toast icon a filled circle.
- Wheel scale: JUCE delta x 100 points, Y negated; a rejected rename reopens the dialog.

R2-10 (platform_apple, monitor/settings panels)
- `available()` is `defaultSession != nil`; session tests skip when nil (agent shell).
- Bonjour browser runs only while the session is enabled; own session not listed as a peer;
  notifications on the main queue.
- `NSLocalNetworkUsageDescription` from JUCE, `PLIST_TO_MERGE` carries `NSBonjourServices` only.
- Monitor and Settings via one `showPanel` helper (macOS window, iOS overlay); licences page lists
  MidiSurface, JUCE and nlohmann/json (not Catch2); About has no build number.
- Monitor follows by scroll position, "Paused: N new" shows when scrolled up.
- Integration test uses endpoints this machine lacks (kept as missing).

iPad fixes (fast/ipad-fixes, device findings of 2026-12-21)
- Apple builds route MIDI through `platform_apple::CoreMidiBackend` (CoreMIDI, MIDIPacketList
  calls); `JuceMidiBackend` stays for other hosts. New matrix edge `platform_apple` -> `routing`.
- Own virtual ports are listed and selectable as "MidiSurface (this app)" (UX-CONN-02); selecting
  one opens nothing and reports Connected.
- The Bonjour browse retries every 3 s after `didNotSearch` while the session is enabled.

Plug-and-play round (fast/plug-and-play, owner-approved 2026-12-21)
- "All devices" is the endpoint ref `{"identifier":"*","name":"All devices"}`; a null default
  endpoint reads as All devices (no settings schema change). Router keeps the fan-out handle lists
  on main (send runs on main), rebuilt by `reconcile`, not swapped through a `SnapshotSlot`.
- Device notices use the new codes `deviceConnected` / `deviceDisconnected` (one per endpoint
  name); in Performance only the capsule text, no queued toast. Other notices still wait there.
- Activity dots: `Router::sentCount` / `receivedCount`, polled by the Connections sheet at 60 Hz.
- Auto-connect and dead-path recovery live in `AppleNetworkMidiSession` (user defaults key
  `ms.network.lastPeer`, `NWPathMonitor`); the step choice `autoConnectStep` is pure and tested,
  the Objective-C part only on the device. Disconnect forgets the peer.
- `NetworkMidiSession` gained `acceptsEveryone` / `acceptEveryone` with defaults (macOS only, via
  the network driver's `apple.midirtp.session` property because `defaultSession` was nil here).

Notes round (fast/notes, owner-approved 2026-12-21: keyboard and 4×4 drum grid)
- `keyboard` (V1) is built; `highNote` defaults to 72 (one octave); − / + octave buttons in the frame,
  the shift is runtime state (`octaves` in the state file), not the project. New type `padGrid`.
- `noteStream` is implemented: `NoteSpec::note` is optional (absent = keyboard form),
  `ChannelKind::noteEvents`, `TargetKind::noteStream`; registry `E_MESSAGE_INCOMPATIBLE` and the
  keyboard's white-key rule (`ControlTypeDefinition::constraints`).
- New controls and "Add" give a noteEvents control `{source: notes, direction: inout, note on the
  default channel}`; the binding editor shows channel and velocity only for that form.
- Not built: `W_PLACEMENT_BELOW_MINIMUM` for narrow keys; key repaint per key (the whole control is
  redrawn); the matrix of DATA_MODEL §4.1 has no padGrid column.

## Debts

Round-1 review findings (all closed except those below)
- ~~1-7, 9, 10, 11, 12, 13, notices part of 1, 14~~ fixed in rounds 1 and 2; 14 keeps four local
  constants marked `ponytail: token missing` (toast icon 18 pt, performance tab width 96 pt,
  monitor window 900x520, settings window height).
- 8 (minor): `save` does not fsync the temp file or directory before the rename.
- 4 (fixed, but no unit test): the right-panel rebuild fix needs a manual check on the device.
- 5 (partly): `SpscQueue` still drops the newest event when full.
- 6 (partly): a tiny race remains between the existence check and the rename in `list()`.

Round-2 review findings (fast2/review.md, fast2/fix-report.md)
- ~~1, 2, 3, 4, 5, 6, 7, 8, 9~~ fixed in commits 442810c, c39bb0b, fc47da2. The fix report covers
  1-8 only; 9 is closed by the fix for 1. Item 4 has no UI test (no JUCE harness).
- ~~10, 11, 12, 13~~ fixed in C-02 (fast3/C-02-report.md), merge d5d870f: 10 page clamped in
  `publish` (c2cbafe); 11 network session keeps the system connection policy (56840bf); 12 Files
  exposure keys removed (44161d0); 13 view literals are tokens (629b741; `kWheelScale` stays a
  calibrated constant). C-02 open question closed by the owner (2026-12-21): the Files app
  shows the app's folder (`FILE_SHARING_ENABLED` + `LSSupportsOpeningDocumentsInPlace`, reversing
  fix 12), and on iOS the recovery copy is written to `Documents/MidiSurface/Recovery`.

Left by the round-2 integration pass (fast2/integration-report.md)
- No stubs and no `[.pending]` tests remain.
- WP-03: no `E_RANGE_RESOLUTION`, no preset checks, no 1000-control limit. WP-06: derived colour
  is a table. Inspector values shown 0-1.
- `kWheelScale` (100 on JUCE deltas) is not calibrated on hardware; tune it in smoke step 11.
- Two `platform_apple` network-session tests skip in the agent shell (`defaultSession` is nil).
- The network session has no automated test that runs here (`MIDINetworkSession.defaultSession`
  is nil outside a GUI session); own-port flagging is tested on `CoreMidiBackend` only:
  `JuceMidiBackend` (non-Apple hosts) still misses its own ports in the list on hosts where JUCE
  prefixes virtual identifiers with "VIRTUAL" (Linux).
- No view tests for the ui_juce screens; smoke steps (fast2-plan §5) need a person with
  `sendmidi` and `receivemidi`, and an iPad.
- `EditorCanvasModel` still prunes the selection lazily; the facade no longer emits `changed`
  with a closed project in edit mode, so it could prune in the slot.

Closed by the cleanup of 2026-12-21 (fast3)
- ~~Coverage gate~~ passes: `ctest --preset macos-coverage` exit 0, every pure module at or above 90 %
  lines and 80 %; tests only, merge 79e280e (fast3/C-03-report.md). Branch margin is about 2 points
  in storage, application and presentation, so a new untested branch there trips the gate.
- ~~BACKLOG.md status register not updated~~ done in the commit that adds the rows for every
  folded task; none is `done` (see below), and the hand-off files are `docs/gates/G1-2026-12-21.md`
  and `docs/device-tests/2026-12-21-ipad.md`.

Still open after the cleanup
- Coverage gate fails again (2026-12-27, fast3/cigreen-report.md): `control_engine` 59.9 % lines,
  55.3 % branches, about 340 lines short of 90 %. The arpeggiator, repeat and scene-morph code of
  `Engine.cpp` (+800 lines since 2026-12-21) is tested through `ms_controls_tests` (`Rig.h`), and the
  gate counts only the module's own executable. Needs tests in `modules/control_engine/tests` or an
  owner decision.
- GCC and MSVC portability: fixes made in C-01 (merge d90f33a: `PointerState` members initialised,
  float literals in the built-in theme) but neither compiler is available locally; the CI jobs
  Linux GCC and Windows MSVC must confirm them. Not struck until they do.
- clang-tidy is not clean (fast3/tidy-report.md): 14 `FAST: fix clang-tidy findings` commits
  (90915ed to 584bed0) applied the automatic fixes, 309 diagnostic
  lines remain (unchecked optional access in tests, recursion over the control tree, `snprintf`
  family, cognitive complexity of test cases, others). Owner decision needed: per-check exclusions
  in `.clang-tidy`, a larger NOLINT budget, or rewrites. Also, on a host whose Homebrew llvm@22
  expects a missing SDK (`MacOSX27.sdk`) the committed `macos-debug` preset (`MS_CLANG_TIDY=ON`) does
  not build: every translation unit fails in clang-tidy; `-DMS_CLANG_TIDY=OFF` or
  `-DCMAKE_OSX_SYSROOT=` works around it (`cmake/ClangTools.cmake` comment is wrong for this host).
- Sanitizers (asan, tsan) were not run on the fast-track code.
- No task is `done`: Definition of done 4, 5 and 7 are open for all of them.
- One run of the integration test "survive a second CompositionRoot" failed once and passed on
  rerun (C-02 report): possibly flaky.

UX redesign (fast3, branch `fast/ux-redesign`, owner-approved mockups `fast3/ux-design/`)
- Safe screen frame (UI_UX_SPEC §10.5) in `presentation/chrome/Chrome.h`, chrome look
  `MsLookAndFeel` in `ui_juce`; Library cards, Edit Mode top bar with overflow, floating palette and
  inspector, page capsule, selection bar, Performance capsule, Connections sheet.
- Not built: Zoom menu and Arrange (no zoom or z-order exists in `EditorCanvasModel`/`editing`);
  card thumbnails are a neutral placeholder (no cheap project preview); "· N pages" on cards;
  hollow and slashed status symbols (filled dots only); capsule status messages.
- `AppFacade::hasUnsavedChanges()` added for the autosave state under the title.
- Debug builds read `MS_DEBUG_SIZE`, `MS_DEBUG_START`, `MS_DEBUG_SELECT`, `MS_DEBUG_PANEL`,
  `MS_DEBUG_PAGE` (page n with `MS_DEBUG_START`), `MS_DEBUG_DATA` (data folder, notes round) and `MS_DEBUG_SNAPSHOT` (`app/src/MainWindow.cpp`) to take screenshots without touch input.
  `MS_DEBUG_HOSTED=1` (or `unshared`, the plug-in's own-library fallback) builds `UiDeps` with `hosted=true` in the macOS app (`app/src/CompositionRoot.cpp`) to screenshot the plug-in's UI.
- Token `component.chrome.stripHeight` and `PerformanceSurfaceModel::connectionSummary()` are no
  longer used by a view.
- No view tests: checked by simulator and macOS screenshots only (`fast3/ux-report.md`).

Live Set (fast3, branch `fast/liveset`)
- Departure: built-in projects are seeded once each and remembered in `preferences.seededProjects`
  (new optional key, settings `schemaVersion` stays 1 although DATA_MODEL says new keys bump it); the
  old rule "seed only into an empty library" is gone. An older build rejects the file's unknown key
  and resets its settings.
- Knob `fillOrigin` (bipolar knob) is built, a V1 item of DATA_MODEL.

Night Desk part 1 (fast3, branch `fast/nightdesk`)
- Owner-approved new dependency: two SIL OFL 1.1 font families (Barlow Semi Condensed, JetBrains
  Mono), ADR-20; the `app` row of the module matrix gains the private BinaryData target `ms_fonts`.
- Token diff of `fast3/redesign-proposal.md` §d applied to `builtin.dark` (DESIGN_SYSTEM §3.5–§7);
  three tokens it does not list were added for the anatomy: `component.fader.capLineInset`,
  `component.fader.tickGap`, `component.group.ruleGap`. Chrome tokens the proposal replaces in part 2
  (`component.chrome.capsuleHeight`, `cardMinWidth`, `cardThumbHeight`, `tabMinWidth`) are kept
  because the current chrome still uses them; library, scribble and tab-bar tokens are not added.
- The fader `bar` look is removed; every fader draws `cap` whatever `style.variant` says.
- Group default variant is the new `ruled` (legend and rule, no box); `filled` keeps the old box
  and is the only variant that gives children the chrome backdrop. `outlined` and `plain` (V1) draw
  as `ruled`.
- Control text sizes per size class are literals in `presentation/Scene.cpp` (button legends 14 pt,
  off the type scale).
- Live Set section legends are childless groups; the Tracks gutter and strip numbers are `label`
  controls. Printed legends use `palette.gray` (no secondary-ink palette slot exists).
- Not built: XY axis legends ("X · CC31", the painter has no binding info), the strip-number
  underline, the held ring outside the frame (render clips to the frame, so the body shrinks).

Night Desk part 2 (fast3, branch `fast/nightdesk2`)
- Chrome per the approved mockups: fixed top strip (Performance and Edit), scribble strip
  (UX-PERF-18), library rows with layout thumbnails, editor side panels, numbered page tabs,
  Connections sheet. New tokens in DESIGN_SYSTEM §12.0; `cardMinWidth`, `cardThumbHeight` and
  `presentation::cardGrid` are now unused but kept (removal needs the owner).
- BUILT-IN tag: the templates set the existing `meta.author` to `MidiSurface` (no schema change);
  projects seeded by an older build have no author and show no tag. A duplicate clears it.
- `AppFacade::peekProject` reads a project without opening it; `LibraryModel::refresh` reads every
  project file for the row meta and thumbnail (no cache yet).
- Library rows show only the edit date: the play date is not tracked.
- The palette hint "Tap to add in the middle, or drag onto the surface." is gone with the floating
  panel; tap and drag still work.
- Debug hooks: `MS_DEBUG_TAP=x,y` and `MS_DEBUG_PANEL=settings` (screenshots).
- Not built: fader touch limited to the slot and cap (optional in the brief); the settings
  window on macOS is a separate document window, not restyled beyond the shared look and feel.
- The part 1 "not built" items (XY axis legends, strip-number underline, held ring outside the
  frame) are built. Button legends are on the type scale (12/13/15 pt).
- No view tests: checked by macOS screenshots only (`fast3/ux-shots/nd2-*.png`).

## Spring package (fast3)

- `springReturn` ("Return on release") on knob, fader, xyPad; padGrid bank − / + row (16 notes a step, shift in runtime-state `octaves`, `ControlBehavior::shiftStep`); Live Set: Mute/Solo/Arm/Rec/Loop/Metronome/Overdub toggle, Pitch springs; Library PLAY icon drawn (`ms.playIcon`, token `component.chrome.playIconRadius`). Existing installs keep their seeded Live Set.

- Live Set Perform page carries a `sceneMorph` "Scenes" ({536,472,464,92}, amber, 8 slots, no binding) under the Launch and Navigate blocks (end at y 436). Perform v2 (fast3, `fast/perform2`): the Filter pad, FX buttons, Returns, Cue and Master are gone; the page holds only what both DAW scripts map directly: Launch scene 1–8 (CC 110–117) + Stop clips (39), Navigate Track/Device/Page prev/next (31–36) + Undo/Redo (37/38), and a Selected track strip Volume/Pan/Send A/Send B (58–61). The Bitwig and Live scripts were changed to match; Bitwig Stop clips and the Live device-prev/next step are unverified in the DAWs. Existing projects keep the old Perform page until "Restore built-in projects"; use the restored copy and delete the old one, whose Returns/Cue/XY/FX CCs (31–39) now mean other actions (momentary actions in both scripts fire on the 0 → >0 edge only, so a fader sweep does not spam Undo). Bitwig Stop clips is the root track group's `stop()`. Existing installs keep their seeded Live Set; "Restore built-in projects" saves a *new copy* (new ids, same name; the old project is not overwritten) with the current template, so the owner gets the scenes there.
- Library "…" menu: "Restore built-in projects" (`AppFacade::restoreBuiltinProjects`) saves fresh copies of the built-ins with new ids; `seededProjects` untouched.

## Page background package (fast3)

- `pages[].background` (colour, embedded base64 image, fit, dim) per page: `model::PageBackground`, `SetPageBackgroundCommand` (undoable), codec stage 1 validation, schema and DATA_MODEL §3.5; the image is downscaled to 2048 px / JPEG 0.85 on import (Files picker only, no PHPicker) and drawn by `ui_juce::BackdropCache` (decoded once, pre-fitted and pre-dimmed at canvas size).

## Perform round 2 (fast3)

- P1 clock passthrough: `InputPipeline` queues F8/FA/FB/FC (drops FE, FF, SysEx); `Router::drainInbound` returns them but `receivedCount` skips realtime.
- P2 keyboard HOLD: `ControlEntry::hold`/`latched` in the engine (session state, not persisted), `BehaviorOutput::toggleHold`, `ControlLive::hold`, `KeyboardLayout::hold` (56 pt, `kHoldButtonWidth`; padGrid's is empty); octave row is now − readout + HOLD, so the + button moved 56 pt left. No new tokens.
- Keyboard ARP (arpeggiator): `ControlEntry::arp*` in the engine (session state), `BehaviorOutput::toggleArp`, `ControlLive::arp`, `KeyboardLayout::arp` (56 pt, left of HOLD; keyboard minimum width now 288 pt, so + moved another 56 pt left); props `arpMode`, `arpRate`, `arpOctaves`, `arpGate`. Enum props show their labels in the inspector (value scales package). Gate is counted in 24 ppqn ticks, so 1/32 steps have 1 to 3 gate resolutions.
- Arp panel in Play mode: `KeyboardLayout::more` (44 pt, `kMoreButtonWidth`, between ARP and HOLD; keyboard minimum width 332 pt), `PerformanceSurfaceModel::takeArpPanelRequest`, pure `ArpPanelModel` (presentation) writing props via `inspectorCommand` + `AppFacade::execute`, `ui_juce` `ArpPanel` as a non-modal child of the PerformanceView.
- P3 padGrid BEAT REPEAT: `control_engine/Repeat.h` (rates), internal `TickSource` (F8/FA counting, 500 ms timeout, internal tempo, `Engine::setTempo` default 120, tempo set by P5), hits in `Engine::pullFrame` on the frame after the grid tick (jitter ≤ 1 frame), 100 % gate, session-only state; `padGridLayout` returns `PadGridLayout` with `repeat`/`rate` (44/52 pt constants, no tokens), padGrid default 272 × 272, minimum 232 × 224 (existing projects below it are not migrated).
- P4 Feel: `control_engine::Feel {none, step, press, toggle}` and `BehaviorOutput::feel`; behaviours set press/toggle/step, the Engine adds `step` for a pointer-moved continuous channel at its default (inside (0, 1)) and at its end stops; `Engine::pointer` returns the strongest `Feel` (wheel, repeat and inbound MIDI: none).
- P5 `application::Haptics` port (`NoHaptics`, test double `RecordingHaptics`; `ports.txt` unchanged) as `AppFacade::Deps::haptics`; `AppFacade::pointer` plays the returned feel when `preferences.haptics` (default on); `hapticsAvailable/hapticsEnabled/setHapticsEnabled`, `repeatTempo/setRepeatTempo` (20–300, default 120; pushed to `Engine::setTempo` at start and on change). Settings keys `preferences.haptics` and `preferences.repeatTempo`, `schemaVersion` stays 1 (an older build resets settings that hold them).
- P6 `platform_apple::AppleHaptics` (UIKit generators, prepared; iPhone only, no-op on iPad and macOS), Settings "PERFORMANCE" (Haptic feedback switch where available, Repeat tempo stepper); hand-off `docs/device-tests/2026-12-22-iphone.md` (H1–H4). `MS_DEBUG_SNAPSHOT` with `MS_DEBUG_PANEL` snapshots the panel window.
- Repeat strip (owner request): padGrid top row is `− readout +` again; a vertical strip (`kRateStripWidth` 56 pt, no token yet) right of the pads, full pad-area height, holds RPT on top and one cell per rate (`1/32` … `1/4`, up = faster); a touch on a rate cell selects it and slides (`BehaviorOutput::rate`, `PointerState::strip`, `stripDown`); a finger on the strip repeats while RPT is off (momentary, `ControlLive::repeating`). `PadGridLayout{repeat, rates}`, `rateRect/rateAt`; `nextRate` and `kRateWidth/kRepeatButtonWidth` are gone; default 272 × 272, minimum 232 × 224 unchanged. `StaticPaintInput::backdrop` removed in a separate commit.
- Settings in Play (owner request): `PerformanceView` strip gets an icon-only gear between the link status and HOLD TO EDIT; a plain tap (mouseUp inside, 44 pt wide, full strip height) calls `showSettings(deps, *this)`; no token, no test (UI-only; screenshots `ux-shots/perf-settings*.png`). UX-PERF-02/-07, DESIGN_SYSTEM §12.10 updated. `Entry::inGroup` in `Scene.cpp` removed in a separate commit.

## Value scales (fast3)

- `scale` and `stepLabels` on knob and fader (DATA_MODEL.md §4.1a); formatter `presentation/paint/ValueScale`, table `LiveVolumeCurve.h` (MIT data, LICENSING.md). Enum options carry labels (`PropertyDescriptor::allowedLabels`, `Field::choiceLabels`); `PointerState::raw` keeps the unquantized position of a relative drag on a stepped control. Wheel on a stepped control moves one step per event (a trackpad fling runs through the steps).
- Built-in templates: Live Set volume faders (tracks, returns, cue, master), sends and pans carry the Live scales; MIDI Mixer faders and master `liveVolume`. The MIDI Mixer's knobs A/B/C are generic and keep `custom`.
- Debt, unverified on device (owner checks): CC to Live parameter value is assumed `v = CC/127`. On a Live volume fader CC 108 shows 0.0 dB. `liveSend` is assumed to be the volume curve at `x = v/127 × 0.85`: check CC 127 shows 0.0 dB and CC 64 (expected -16.9 dB). `pan` is assumed `p = 2v/127 − 1`, centre "C" for CC 63 and 64: check CC 63, 64, 0 and 127 on a Live pan (expected C, C, 50L, 50R). A stepped fader prints one tick per step (`StaticPaintInput::stepTicks`).

## AUv3 mode (fast3)

Design `fast3/auv3-design.md`, ADR-21, gate G8 (`docs/gates/G8-2026-12-22.md`). iPadOS only. Departure from
the ground rules: besides `macos-debug`, each package ran `cmake --preset ios-device` and an Xcode Release
build for `generic/platform=iOS` (BUILD SUCCEEDED, never installed except the P0 spike); the docs were written
in P5, not per package. Each package had a review and fix rounds (`fast3/auv3-pN-review.md`).

- P0 spike (`f78915c`, result `a58eba0`): `juce_add_plugin(MidiSurfacePlugin FORMATS AUv3)` embedded in the gui app
  with `XCODE_EMBED_APP_EXTENSIONS`, App Group on both targets (`MS_APP_GROUP_ID`); a throwaway processor. G8 S1 to S4 passed on the owner's iPad.
- P1 `midi_host` (`adapters/midi_host`): `HostMidiBackend` (the four routing ports over two SPSC queues, 128 packets pulled per block,
  16 bytes per packet, stale-pull guard), `HostClock` (FA/F8 from the host transport). Matrix row, ADR-21. 21 unit cases, TSan stress.
- P2 library sync (`modules/storage`, `platform_apple`, `app/src/LibrarySync`): `ExchangeLock` port, `syncExchange` with the FNV-1a-64
  ledger, `GuardedProjectRepository`, `FileExchangeLock` (`flock`), the app's sync at launch, resume, suspend and every 5 s,
  `LibraryView::reload()`. A property test (6 seeds × 300 steps) checks that no saved version is lost.
- P3 plug-in root (`app/src/plugin`, `app/src/ModeRoot`): `PluginRoot`, `PluginProcessor` (processBlock, 30 Hz frames, session blob),
  `PluginEditor`, `ModeRoot` extracted from `MainWindow` (screenshot byte-identical), `NoKeepAwake`, `JuceAppPaths(root)`,
  `GuardedProjectRepository::placementOf`. Blob header carries `flags` and `base` (DATA_MODEL §9.4). 13 processor cases.
- P4 hosted UI (`ui_juce`): `UiDeps::hosted` and `libraryShared` (see UI_UX_SPEC §9, Hosted), popups and alerts in the editor's look,
  zero insets, monitor "Host". Debug hook `MS_DEBUG_HOSTED`. Checked by macOS screenshots only (no view harness).
- P5 docs sweep: PRD §8 and REQ-PLAT-009 to 012, ARCHITECTURE §5.12, §5.17 to §5.20, §6.1, §7.2/§7.3, §9, §15, §16, ADR-21, PLATFORM_SUPPORT §3.5, MIDI_SPEC, DATA_MODEL §9.3/§9.4,
  TESTING §8.19/§8.20, §13.8 (G8), DT-26, BACKLOG, RISKS (RISK-27). The built-in project ids are exposed once as
  `application::kBuiltinProjectIds` (AppFacade.h) and used by `AppFacade` and `PluginRoot` (review P3 m6).
  Hand-off `docs/device-tests/2026-12-22-ipad-auv3.md` (DT-26 plus the P2 side-by-side, P3 session-reload and P4 look checks).

### AUv3 debts (ceilings kept on purpose; each has its upgrade path)

Scope and design (auv3-design.md "Ceilings")
- macOS AUv3 is not built (needs the Xcode generator and the `_AUv3_Framework` embedding). Add when asked.
- Clock: `FA` aligns tick 0 to the start point, not a bar line; the host BPM is not used while stopped (the Settings repeat tempo is).
- Values: instances of one project share the values last saved (`Plugin/State` per project id). Upgrade: a per-instance store in the blob.
- Sync latency: app → AUM within 5 s while the app is active; AUM → app at the app's next launch, foreground or timer tick; the project open in the app merges only after it is closed.
- A lost ledger (reinstall): deletions do not propagate in that pass and differences become copies.
- A plug-in instance does not reload its open project when the app changes it; its next save makes a "(AUM)" copy.

P1 `midi_host`
- m-2: stale note-ons beyond the first pull's `max` (128) still play when more than 128 other packets sit ahead of them after a host stop. Upgrade: a render-only `staleBacklog_` flag, set on a stale pull and cleared when the queue is empty.
- M-2 (ruled): `HostClock` counts statelessly from the host's `ppqStart`; a tempo ramp or host jitter can drop or double one F8 (negligible with AUM's Float64 beat position; a ramp biases it one way). Upgrade: a stateful `lastTick_` (emit `endTick − lastTick_`, reset on FA).

P2 library sync
- M4: every pass reads and hashes both folders on the main thread every 5 s (about 420 ms in debug for 150 × 100 KB per side; a few ms for real projects). Upgrade: skip the pass when neither folder's listing (names and sizes) changed; time it on the device with a large library.
- M7: a delete confirmed on a stale library view can delete a plug-in edit merged a moment before (the deletion propagates). Upgrade: re-check the file hash when the dialog is confirmed.
- M8: repeated conflicts stack names ("X (AUM) (AUM)"); conflict copies lose the per-project port mapping and runtime values (keyed by the old id). Upgrade: strip the suffix; copy the values with the project.
- R1: `GuardedProjectRepository::list()` hashes each file in a second read after the listing decoded it, so a replace in between records a newer hash than the card shows. Upgrade: hash the bytes the listing decoded.
- R2: the no-loss property test runs 6 seeds × 300 steps to keep `ctest -j8` short. Upgrade: a hidden `[.][long]` variant with more seeds × 1000 steps for manual runs.
- R3: `remove` leaves `shown_[id]` behind in the "already gone" branch (harmless; the next `list()` replaces the map). Upgrade: none planned, erase the entry.
- With exactly one ledger entry a reset replica still deletes that one project on the other side (the guard needs two or more). Upgrade: none planned (deleting the last project must stay possible).
- A partially wiped replica is not detected (only a missing, unreadable or empty folder with two or more ledger entries is). Upgrade: compare the file count with the ledger's count and treat a large drop as a reset.
- Deleting two or more (all) projects within one 5 s pass interval is undone by the lost-replica guard. Upgrade: record deletions the app itself made.
- An undecodable E file in a conflict is skipped and retried every pass; the owner sees it only in the log. Upgrade: one notice.
- A conflict crash between the writes can leave two copies of E's version (no loss, a duplicate).

P3 plug-in root
- m1: a packet that holds several messages (NRPN, 14-bit CC) would be truncated by `MidiBuffer::addEvent`; `processBlock` sends one message per packet today (`ponytail:` note at `addEvent`). Split when NRPN/E-31 lands, within the 128 × 9 B budget.
- m4: restoring a blob into an instance with unsaved edits drops them (host-initiated load; only runtime values are saved first).
- n1: setting a "library" (empty-JSON) blob on an instance that has a project open does not close the project; hosts restore into fresh instances.
- n3: a blob rejected while a project is open stays as the cache until the next facade change, placement change, or `getStateInformation` on main; an off-main host save in that window keeps the unreadable blob.
- Blob refresh off main can be about a frame behind a save; the render path allocates nothing in our code but was not measured on a device.

P4 hosted UI
- M3: `MS_DEBUG_PANEL=connections` still opens the Connections sheet under `MS_DEBUG_HOSTED` (debug only).
- M4: the hidden-item behaviour is screenshot-verified only; `ui_juce` has no UI harness. Upgrade: a view test when a harness exists.
- A macOS build of the plug-in would still hit a debug-only "deleting a LookAndFeel still in use" assert on quit with a panel window open (the iOS target and the app are unaffected; `dismissAllActiveMenus` does not cover panel windows).
- `PanelWindow` ignores `hosted` (the macOS own-window path); the Edit strip reserves one gap for the hidden capsule.
- Unverified on a device: the look of popups and alerts inside the host, AUM's window sizes, the `flock` exclusion between app and appex (DT-26).

## Scenes core (fast3)

- Departure: preset values are the stored channel positions (before `invert`), as the `ValueStore` holds them, not the post-invert `v` of DATA_MODEL §8. Snapshot and recall agree; turning `invert` on later mirrors a recalled scene.
- Debt: toggle-button `value` is a persistent channel (DATA_MODEL §8) but `Engine::snapshot` leaves it out (owner decision for now). Upgrade: snapshot `binary` channels too; recall already coerces them to 0 or 1.
- Debt: `Engine::recall` resolves each channel with a linear scan, O(entries × channels) per call; the morph calls it per frame. Upgrade: resolve indices once per scene pair, or index at publish.
- sceneMorph (scenes S3): control type with channel `crossfader` (`ValueChannelDecl::inScene` false: `Engine::snapshot` skips it), props `slots`/`sceneA`/`sceneB`/`selected` (`PropertyDescriptor::hidden`: not in the inspector), `SceneGeometry.h`, painter and tokens `component.sceneMorph.*`. Slot taps, morph and popup come with S4/S5.
- Debt: `W_PLACEMENT_BELOW_MINIMUM` for a sceneMorph slot narrower than 44 pt (placement width ÷ `slots`) is documented (DATA_MODEL §4.8b) but not built, as for narrow keyboard keys; 16 slots need at least 704 pt. Upgrade: the editor warning rule once the keyboard's is built.
- Scenes in Play (S4/S5): `AppFacade::sceneTap/sceneAssign/sceneDelete` (Scenes.h helpers), the morph in `AppFacade::frame()` (recall of `lerp(A, B, t)` for channels in both scenes, only when the crossfader moved), slot-row pointers handled in `PerformanceSurfaceModel` (never reach the engine; M3 resolved), Clear menu and end-picker popup in `PerformanceView`. Scenes v2 (owner redesign): lettered slots, one `selected` scene, auto-save on gesture end (`AppFacade::pointer` up/cancel and `wheel` call `sceneAutoSave`, `StorePresetCommand` with one coalesce key per scene), end pickers set `sceneA`/`sceneB` (defaults `preset-1`/`preset-2`); the "tap filled = far side" rule is gone. Device hand-off: `docs/device-tests/2026-12-27-ipad-scenes.md`.
- Debt: auto-save only from on-screen gestures: a hardware-mapped control changed by inbound MIDI is not saved into the selected scene. Upgrade: save on inbound value changes of the selected scene's controls, with a settle delay.
- Debt: auto-save writes into the first sceneMorph that has a `selected`; a second sceneMorph with its own selection is ignored (one control per project today). Upgrade: key the selection by control. Wheel auto-save runs a full `execute` per step (about 1.6 ms on the Live Set in Debug); save once per frame or on wheel idle if needed.
- Debt: no rename of scenes (always "Scene <letter>"); no timed transition (the crossfader is the only morph); toggle buttons are not part of scenes; at most 16 slots (the slot ids `preset-1` to `preset-16`); the morph looks channels up per moved frame (`ponytail:` in `morphEntries` and `Engine::recall`).

## AltStore release (fast3)

- Public channel: AltStore Classic, IPA and `source.json` as GitHub Release assets (`tools/release_altstore.sh`, README "Releasing"); owner decision 2026-12-27. Public bundle ID `io.github.narilll.midisurface` (the owner's Xcode builds still override it with `MS_BUNDLE_ID`), version 0.1.0. AltStore renames the App Group; `platform_apple::resolveAppGroup` reads it from `ALTAppGroups` (checked on a device only: `docs/device-tests/2026-12-27-ipad-altstore.md`, after the first AltStore install).
- Unverified: AltStore accepting the release-asset URL as a source (a redirect to `objects.githubusercontent.com`), and the appex's bundle ID `io.github.narilll.midisurface.midisurfaceAUv3` (JUCE derives it) after AltStore's re-sign.
- Debt: `source.json` holds only the latest version; no CI release workflow.
