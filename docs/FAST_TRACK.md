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
- `open` publishes an empty surface first; demo project: toggle CC 64 inout, trigger program change
  out (raw byte 1), pitch-bend fader default 0.5; demo falls back to its own variant and page.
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
- Strip metrics are constants, not tokens; no pointer cancel on mouse exit; semibold drawn as bold.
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
- Export from the library only (no ⇧⌘E in Edit Mode).
- Status bar hidden in every mode; no deferred edge gestures (use Guided Access).
- Notices wait during Performance (no strip text); banners `portMissing`, `portUnmapped`,
  `saveFailed` only.


## Debts

Review findings (review.md): 1-7 fixed in round 1; 9, 10, 11, 12, 13 and the notices part of 1
fixed in round 2; 14 fixed except four local constants marked `ponytail: token missing`
(toast icon 18 pt, performance tab width 96 pt, monitor window 900×520, settings window height).
- 8 (minor): `save` does not fsync the temp file or directory before the rename.
- 4 (fixed, but no unit test): the right-panel rebuild fix needs a manual check on the device.
- 5 (partly): `SpscQueue` still drops the newest event when full.
- 6 (partly): a tiny race remains between the existence check and the rename in `list()`.

Left by the round-2 integration pass (fast2/integration-report.md)
- No stubs and no `[.pending]` tests remain.
- WP-03: no `E_RANGE_RESOLUTION`, no preset checks, no 1000-control limit. WP-06: derived colour
  is a table. Inspector values shown 0-1.
- Review 12 and the network session have no automated test that runs here (JUCE hides own
  endpoints; `MIDINetworkSession.defaultSession` is nil outside a GUI session).
- No view tests for the ui_juce screens; smoke steps (fast2-plan §5) need a person with
  `sendmidi` and `receivemidi`, and an iPad.
- `EditorCanvasModel` still prunes the selection lazily; the facade no longer emits `changed`
  with a closed project in edit mode, so it could prune in the slot.

Not run today
- clang-tidy (`MS_CLANG_TIDY=OFF` throughout).
- Coverage gate.
- BACKLOG.md status register not updated; the folded tasks are still `todo`.

