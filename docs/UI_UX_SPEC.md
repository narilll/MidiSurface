# MidiSurface — Interface and Interaction Specification

| | |
|---|---|
| Purpose | Defines every screen, panel, gesture and interaction of MidiSurface. Coding agents build the UI from it and unit-test its rules in the presentation models and control behaviours. |
| Status | Draft 1 |
| Owns | Gesture constants, rule ids `UX-*`, the Performance Mode exit gesture (REQ-PERF-007), user-facing texts of notices, the preference keys listed in section 9.4 |
| Related documents | `PRD.md` (requirements, glossary), `ARCHITECTURE.md` (modules, presentation models §5.15, ports §7, runtime flows §8), `DATA_MODEL.md` (property keys, bindings, validation codes, settings file), `DESIGN_SYSTEM.md` (tokens, anatomy, chrome components, minimum sizes), `MIDI_SPEC.md` (wire behaviour, button timing, feedback §9, learn §11, lifecycle §13, monitor §14), `PLATFORM_SUPPORT.md`, `TESTING.md`, `RISKS.md`, `BRIEF.md` (§5, §6, §9, §10, §11) |

**Conventions.** Release labels `MVP`, `V1`, `FUT` as in PRD §6; a section without a label is `MVP`. Rule ids are `UX-<AREA>-NN`; every rule is a checkable statement and most are asserted by unit tests of the named presentation model or control behaviour. Distances are in points (pt). "Screen points" are points of the display after fitting and zoom; "canvas points" are points of the layout variant (DATA_MODEL.md §6). Colours, sizes, radii and durations of visual elements come from DESIGN_SYSTEM.md tokens and sections and are not repeated here. "Touch" means a finger or Apple Pencil (`PointerEvent` kind touch); "pointer" means mouse or trackpad on macOS and iPadOS. Keyboard shortcuts are written with macOS symbols; iPad hardware keyboards use the same keys (⌘ = Command). MIDI wire behaviour is owned by MIDI_SPEC.md; this document never defines bytes.

---

## 1. Interaction principles

| # | Principle | Consequence (checkable) |
|---|---|---|
| UX-PRIN-01 | **The finger owns the control.** | A touch belongs to the control it started on until it ends; nothing (feedback, page change of another touch, animation) changes a touched value (section 8). |
| UX-PRIN-02 | **What you edit is what you play.** | The editor canvas draws controls with the same painters and proportions as Performance Mode; the editor only adds an overlay (REQ-EDIT-020, REQ-ARCH-015). Zoom 100 % in the editor equals the Performance Mode scale on the same screen. |
| UX-PRIN-03 | **Playing can never edit or exit.** | Performance Mode has no editing gesture; leaving it needs a 1000 ms hold on one small control (REQ-PERF-002, REQ-PERF-007). |
| UX-PRIN-04 | **Every edit is undoable and saved.** | Every document change is one undo step; there is no Save button; the save state is always visible (REQ-EDIT-014, REQ-DATA-014). Only project deletion asks for confirmation. |
| UX-PRIN-05 | **Touch and pointer for everything; keyboard where it fits.** | Every rule in section 5.5 has touch and pointer triggers; shortcuts are in section 12 (REQ-LAYOUT-007 to REQ-LAYOUT-009). |
| UX-PRIN-06 | **Status informs, never blocks.** | Device loss, save failures and warnings appear as toasts, banners or strip status; no modal dialog appears unless the user started the action that failed. |
| UX-PRIN-07 | **Logic lives in models.** | Every rule has an owning presentation model (ARCHITECTURE.md §5.15) or control behaviour; views only draw and forward input (REQ-ARCH-014). |

### 1.1 Gesture constants

All timing and distance thresholds live in one constants header of `presentation` (and `controls` for control behaviours) and are asserted by tests.

| Constant | Value | Used by |
|---|---|---|
| `kTouchSlop` | 8 screen pt | Press becomes a drag (touch) |
| `kPointerSlop` | 4 screen pt | Press becomes a drag (pointer) |
| `kLongPress` | 500 ms, movement ≤ `kTouchSlop` | Context menu, marquee start, tab reorder (touch) |
| `kDoubleTap` | second tap within 300 ms and 16 screen pt of the first | Reset, drill into group, rename tab |
| `kTwoFingerWindow` | second touch within 150 ms of the first and before slop is exceeded | Canvas pinch and pan |
| `kSnapToleranceTouch` / `kSnapTolerancePointer` | 8 / 6 screen pt | Snapping (section 5.6) |
| `kNudgeCoalesce` | 1000 ms | Consecutive nudges form one undo step |
| `kExitHold` | 1000 ms (`motion.duration.holdConfirm`) | Performance Mode exit |
| `kExitCancelMargin` | 16 screen pt outside the exit control | Exit hold cancel |
| `kFineHold` | 500 ms still (movement ≤ 4 pt) before moving | Fine adjustment by touch |
| `kFineFactor` | 0.1 | Fine adjustment |
| `kKnobDragDistance` | 200 screen pt | Knob and encoder relative drag (DATA_MODEL.md §4.0 `D`) |
| `kWheelStep` | 0.01 of range per wheel line | Mouse wheel |
| `kBusyIndicatorDelay` | 300 ms | Progress indicators |
| `kDeviceToastCoalesce` | 1000 ms | Not used in the fast track: one `deviceConnected` per device (UX-NOTE-03) |

---

## 2. Application map

### 2.1 States and panels

```
                         launch
                           |
                           v
        +-----------------------------------+
        | PROJECT LIBRARY      LibraryModel |
        +-----------------------------------+
           | open card            ^    | "Perform" on card
           v                      |    |
        +--------------------+    |    |
        | EDIT MODE          |----+    |   Library button / ⌘W
        | EditorCanvasModel  |         |
        | InspectorModel     |         |
        | BindingEditorModel |         |
        +--------------------+         |
           | Perform (one tap / ⌘E)    |
           v              ^            v
        +-----------------------------------+
        | PERFORMANCE MODE                  |
        | PerformanceSurfaceModel           |
        +-----------------------------------+
           exit: hold lock 1000 ms -> Edit Mode (MVP)
                 hold lock 1000 ms -> Performance menu (V1)

  Global panels (modal over Library or Edit Mode, never over Performance Mode):
     Connections  ConnectionsModel
     MIDI Monitor      MonitorModel
     Settings          SettingsModel
  Notices (toasts, banners, strip status) in every state: NoticeModel
```

The top-level state is `application::AppMode` (`LibraryMode`, `EditMode`, `PerformanceMode`); views switch on `AppFacade::modeChanged`. No account, onboarding or cloud screen exists (REQ-PLAT-008).

### 2.2 Transitions

| # | From | Trigger | To | Effects |
|---|---|---|---|---|
| UX-APP-01 | launch | app start | Library | The Library shows the top of the project list (UX-LIB-01); no row is highlighted. |
| UX-APP-02 | Library | tap/click a card | Edit Mode | Project loads (ARCHITECTURE.md §8d); opens on the runtime state's current page, else the first page; editor zoom Fit. |
| UX-APP-03 | Library | "Perform" button on a card | Performance Mode | Same load; enters Performance Mode directly. |
| UX-APP-04 | Edit Mode | Perform button, ⌘E | Performance Mode | ARCHITECTURE.md §8f: selection and learn state discarded, pending autosave flushed, keep-awake on. Current page kept. |
| UX-APP-05 | Performance Mode | exit hold (section 6.3) | Edit Mode | Active pointers cancelled, keep-awake off. Current page kept; editor zoom and scroll restored to the values before UX-APP-04. |
| UX-APP-06 | Edit Mode | Library button, ⌘W | Library | Pending autosave and runtime state saved; project closed; history discarded. |
| UX-APP-07 | Library, Edit Mode | toolbar buttons (section 12) | panel | Panel opens modally; closing returns to the same state unchanged. |
| UX-APP-08 | Performance Mode (V1) | Performance menu → project | Performance Mode of the other project | Current project saved and closed, the other opened in Performance Mode (REQ-PERF-006). |
| UX-APP-09 | Performance Mode (V1) | Performance menu → Library | Library | As UX-APP-06. |

The editor viewport (zoom, scroll) is held by `EditorCanvasModel` per open project for the app run and survives mode switches (UX-APP-05). Undo history survives mode switches because `ProjectSession` owns it.

---

## 3. Project Library — `LibraryModel`

### 3.1 Wireframe (tablet, desktop)

```
+-- safe area ---------------------------------------------------------------------+
|        Projects                 (● Connections) (…) (Import…) [+ New project]    |  top bar
|                                                                                  |
|        +----------------------+  +----------------------+  +- - - - - - - - - +  |
|        |  thumbnail           |  |  thumbnail           |  |                   |  |
|        |----------------------|  |----------------------|  |        +          |  |
|        | Mixer Live           |  | Synth Pads           |  |   New project     |  |
|        | Edited 20 Dec, 20:15 |  | Edited 18 Dec, 09:02 |  |                   |  |
|        | [► Play        ] […]  |  | [► Play        ] […]  |  |                   |  |
|        +----------------------+  +----------------------+  +- - - - - - - - - +  |
|        Tap a card to edit it. Play opens it straight in performance mode.        |
+----------------------------------------------------------------------------------+
  […] card menu: Edit · Rename… · Duplicate · Export… · Delete…
  (…) header menu: Monitor · Settings
```

The header follows the safe screen frame (section 10.5): the title "Projects" starts at the top
bar's leading inset; to its right the connection status (§12.9, a tap opens Connections), "…"
(Monitor, Settings), IMPORT (secondary) and "+ NEW PROJECT" (primary, rightmost). Under a printed
rule the projects follow as one list of rows (Night Desk part 2), then the line "N PROJECTS ·
BUILT-INS ARE SEEDED ONCE; A DELETED ONE STAYS DELETED".

Phone (V1): the same rows with the thumbnail above the text.

### 3.2 Elements and rules

| Rule | Statement |
|---|---|
| UX-LIB-01 | Rows are sorted by `meta.modifiedAt`, newest first; a project without it sorts last by name. One row per project, `component.library.rowHeight` (164 pt) tall, separated by printed rules. |
| UX-LIB-02 | A row shows, left to right: the layout thumbnail (page 1 drawn as flat marks in each control's colour: knobs as dots, faders as bars, buttons and pads as unlit blocks, a drum grid as its 16 pads, the keyboard as an ivory block; labels and groups are not drawn), `meta.name` (one line, truncated) with a "BUILT-IN" tag when `meta.author` is `MidiSurface` (the seeded built-ins, UX-LIB-18), the meta line "N PAGES · N CONTROLS · CH n" (controls without labels and groups; "CH 1–3" when the bindings use several channels, a binding without a channel counts as `defaults.channel`) and "EDITED <date>" from `modifiedAt` ("today, HH:MM", "yesterday, HH:MM", else "D Mon, HH:MM", with the year when not the current one), then PLAY with a drawn play triangle (primary; not the ▶ glyph, which renders as an emoji on iOS), EDIT and "…". The play date is not tracked, so the row always shows the edit date. A row whose file can't be read shows the name and date only (`LibraryModel::Item`). |
| UX-LIB-03 | Tap or click on the row body or EDIT opens the project in Edit Mode (UX-APP-02); PLAY opens it in Performance Mode (UX-APP-03); "…" opens the row menu (Edit, Rename…, Duplicate, Export…, Delete…); right-click (pointer) or long press (touch) on a row opens the same menu. A drag on a row scrolls the list and never opens it. A new, duplicated or imported project's row is highlighted and scrolled into view. A duplicate of a built-in is the user's own: its `meta.author` is cleared. |
| UX-LIB-04 | While a project loads, the card shows "Opening…" after `kBusyIndicatorDelay`; all cards ignore input until the load finishes. |
| UX-LIB-05 | **New project** (⌘N): creates and opens in Edit Mode a project named "Untitled", or "Untitled n" with the smallest n ≥ 2 that makes the name unique in the library. The project id and all ids follow DATA_MODEL.md's id generation rule. Content: port `main` named "Main"; `defaults` port `main`, channel 1; one layout variant "Default" whose canvas is the current Performance area (section 10.3) in landscape orientation rounded down to multiples of 8 pt (macOS: 1280 × 800); `fit` `contain`; grid 8 pt with snap on; one empty page "Page 1". |
| UX-LIB-18 | **Seeded projects**: the app has an ordered list of built-in projects, "MIDI Mixer" (id `midi-mixer`), "Live Set" (id `live-set`), then "Reason" (id `reason`). At the first listing of a run each one not yet recorded in `preferences.seededProjects` (DATA_MODEL §9) is saved into the library and recorded; a recorded one is never seeded again, so a deleted built-in stays deleted. A settings file without the key counts as having `midi-mixer` when the library already holds projects (the owner has it or deleted it on purpose), so such an install gets "Live Set" and "Reason"; a fresh install gets all three; an install that already recorded the first two gets "Reason" at its next launch. A failed save is a notice and is retried at the next launch. Every built-in carries `meta.author` "MidiSurface" (the library's BUILT-IN tag, UX-LIB-02). **MIDI Mixer** has the content of a new project (UX-LIB-05) except for one page "Mixer" holding a MIDImix layout of 52 controls, all on channel 1 (`modules/application/src/MixerTemplate.cpp`). Eight channel strips, each three knobs "nA/nB/nC" (CC 16–18 / 20–22 / 24–26 / 28–30 / 46–48 / 50–52 / 54–56 / 58–60), momentary buttons "Mute n" (notes 1, 4, … 22) and "Rec n" (notes 3, 6, … 24) and a vertical fader "Ch n" (CC 19, 23, 27, 31, 49, 53, 57, 61); a master column with momentary buttons "Bank Left" / "Bank Right" / "Solo" (notes 25 / 26 / 27; legends "Bank <" / "Bank >" / "Solo") and a vertical fader "Master" (CC 62). All bindings are `inout`. Function colours (Night Desk, U1): knobs amber, Mute yellow, Rec red, Solo blue, faders and bank buttons white. The map follows the MIDImix factory defaults as recalled and is to be verified against the hardware editor. **Live Set** (`LiveSetTemplate.cpp`) is for Bitwig / Ableton in live performance (scene launch, no clip grid), defined by what the scripts in `integrations/` map: every binding on channel 2, `inout`, buttons momentary except Mute, Solo, Arm, Rec, Loop, Metronome and Overdub (toggle); the Pitch fader returns on release (`springReturn`). Page "Perform": transport buttons Play, Stop, Rec, Overdub, Loop, Metronome, Tap, Tempo −, Tempo + (CC 14–22); knobs Macro 1–8 (CC 23–30); only what the Bitwig and Live scripts map directly: momentary buttons (Launch and Navigate share one grid of 4 columns × 110 pt, 8 pt gaps, rows of 44 pt; Stop clips is a full-width row) "Track prev" / "Track next" (CC 31 / 32, white, legends "‹ Track" / "Track ›"), "Device prev" / "Device next" (33 / 34) and "Page prev" / "Page next" (35 / 36, remote-controls page or device bank; amber), Undo, Redo (37 / 38, white), "Stop clips" (39, white), "Scene 1"–"Scene 8" (CC 110–117, green); knobs "Sel Volume" (CC 58, `liveVolume`, 0 dB default, white), "Sel Pan" (59, bipolar, `pan`), "Sel Send A", "Sel Send B" (60 / 61, `liveSend`, violet) for the selected track; a horizontal bipolar fader Crossfader (CC 41, `doubleTapReset` on); a "Scenes" scene morph (§7.8b; 8 slots, amber, no MIDI binding). CC 40 is free. The bundled Barlow has no triangle glyphs, so the navigation legends use single angle quotes. Page "Tracks": strips 1–8 with Pan (bipolar knob, CC 50+i), Send A (CC 70+i), Send B (CC 78+i), Volume fader (CC 42+i), Mute (CC 86+i), Solo (CC 94+i), Arm (CC 102+i). Page "Play": keyboard (one octave) and drum grid 4×4 (base note 36) on channel 2, a horizontal bipolar fader "Pitch" (pitch bend, centre 8192, `doubleTapReset` on) and a horizontal fader "Mod" (CC 1). No CC in 0–13, 64–69 or 120–127 other than CC 1 (64–69 are pedal controllers that reach instruments under plain MIDI learn). Night Desk (U1, U6): controls are coloured by function (transport green Play, red Rec and Overdub, white others; macros amber; faders white; navigation and Undo/Redo white or amber, scenes green; Mute yellow, Solo blue, Arm red; keys and drums orange). Sections carry printed legends (childless `ruled` groups: Transport, Macros, Selected track, Launch, Navigate, Scenes, Crossfader, Pitch, Mod) and the crossfader has "A" and "B" labels at its ends. On "Tracks" the strip numbers 1–8 are labels on top and the row legends (TRACK, PAN, SEND A, SEND B, VOLUME, MUTE, SOLO, ARM) are printed once in a left gutter; under each strip number a 4 pt childless `ruled` group "Track n rule" prints its underline, and the Volume faders start 20 pt below the Send B value; Pan and Volume have no per-control label, the buttons keep theirs. Control names are unchanged. **Reason** (`ReasonTemplate.cpp`, built with the Live Set's helpers in `TemplateBuilder.h`) is for Reason through the Remote codec in `integrations/reason/`; the CC map and its reasons are in `docs/superpowers/specs/2026-12-28-reason-template-design.md`. Every binding on channel 2, `inout`. Page "Perform": transport Play, Stop (momentary), Rec, Precount, Loop, Click (toggle), Tap, Tempo −, Tempo + (CC 14–22); device knobs 1–8 (CC 23–30, amber) and device buttons 1–8 (toggle, CC 110–117) for the selected device's current map page; an XY pad on CC 23 (x) and 24 (y); momentary navigation ‹ Track / Track › (31 / 32), ‹ Patch / Patch › (33 / 34), ‹ Page / Page › (35 / 36, the device map page), Undo, Redo (37 / 38), ‹ Bar / Bar › (39 / 40), New Dub, New Alt (58 / 59); Pitch (pitch bend) and Mod (CC 1) faders. Page "Mixer" (the "MidiSurface Reason Mixer" surface locked to the Master Section): strips 1–8 with Level fader (CC 42+i, plain 0–127), Pan (bipolar, CC 50+i), FX1 (70+i), FX2 (78+i), Mute (86+i) and Solo (94+i, toggles); ‹ Bank / Bank › (102 / 103), All Mutes Off (105), All Solo Off (106) and a horizontal Master fader (104). Page "Play": as the Live Set's. The library header "…" menu also has "Restore built-in projects" (after Monitor and Settings): it saves a fresh copy of every built-in (same names, current template content, new ids, `meta.author` "MidiSurface") without touching existing projects or `seededProjects`, posts an info notice "Restored …" and asks no confirmation (`AppFacade::restoreBuiltinProjects`). |
| UX-LIB-06 | **Rename**: dialog with one text field prefilled and selected; Save commits when the trimmed name has 1–100 characters, otherwise Save is disabled (chrome disabled state) and the field shows "Name must have 1–100 characters". Return = Save, Esc = Cancel. |
| UX-LIB-07 | **Duplicate**: creates "<name> copy" (then "<name> copy 2", …) with a new project id (DATA_MODEL.md id generation rule) at the top of the list; the device port mapping is copied, runtime values are not (DATA_MODEL.md §9). Notice `projectDuplicated`. |
| UX-LIB-08 | **Delete**: confirmation dialog, title "Delete "<name>"?", body "The project and its saved values are removed from this device. Exported files are not affected.", buttons Cancel (secondary, default for Esc) and Delete (destructive). Not undoable. |
| UX-LIB-09 | **Import** (⌘O): `FileExchangeUi::chooseImportFile` (`.midisurface`, `.json`). Cancellation is silent. The file is validated by the load pipeline (DATA_MODEL.md §10.1). On success the project is added and its card highlighted; nothing opens automatically. |
| UX-LIB-10 | Import of a file whose `id` already exists in the library shows a dialog "A project with the same identity exists: "<existing name>"" with Keep both (primary: imported with a new id, name suffixed " (imported)"), Replace (destructive: existing project replaced, its port mapping kept, runtime state discarded) and Cancel. |
| UX-LIB-11 | Import with error-severity issues changes nothing and shows the issue dialog (UX-LIB-13) (`importInvalid`). `E_VERSION_NEWER` raises `projectVersionNewer` instead. |
| UX-LIB-12 | Import with only warnings succeeds and shows the issue dialog (`importWarnings`) with one OK button. |
| UX-LIB-13 | **Issue dialog**: header "N problems found" (or "More than 100 problems found; the first 100 are listed" when the list is capped); a scrolling list of rows, each with the severity icon (`error`/`warning`), the JSON Pointer path in `type.size.sm` `color.text.secondary` (shown as "(file)" when the path is empty) and the message in `type.size.md`. Rows are in the order of the issue list. One OK button. |
| UX-LIB-14 | **Export**: card menu "Export…" or ⇧⌘E in Edit Mode; `FileExchangeUi::exportFile` with suggested name "<name>.midisurface" and the canonical encoding of the current document. Success: `projectExported`. Cancel: silent. Failure: `exportFailed`. |
| UX-LIB-15 | Opening a stored project that fails validation shows the issue dialog (`openInvalid`); the library stays as it is. |
| UX-LIB-16 | **Empty state**: "No projects yet" (`type.size.lg`), "Create a surface or import a .midisurface file.", buttons New project (primary) and Import… (secondary). |
| UX-LIB-17 | **List failure**: notice `libraryUnreadable`. |

---

## 4. Edit Mode — overview

Edit Mode is owned by `EditorCanvasModel` (toolbar, palette, canvas, overlay, selection, gestures, page tabs, autosave indicator), `InspectorModel` (inspector) and `BindingEditorModel` (binding editor and MIDI Learn). Every document change goes through `AppFacade::execute` with an `editing` command (ARCHITECTURE.md §8c).

### 4.1 Wireframe — tablet and desktop (regular and wide classes, section 10)

```
+-- safe area ---------------------------------------------------------------------------+
|        [‹ PROJECTS] Live Set   UNDO REDO | SELECT CONTROLS INSPECTOR SNAP                |
|                     SAVED · PAGE 1 PERFORM          ● Session 1 ▲▼  [···] [▶ PLAY]     |  top strip
|-------------+---------------------------------------------------------+---------------|
| CONTINUOUS -|   :  :  :  :  :  :  :  :  :  :  :  :  :  :  :  :  :  :   | Macro 3       |
| |KNOB|KNOB±||   :  :  (DUPLICATE  LEARN  DELETE)  :  :  :  :  :  :  :   | KNOB · ID ... |
| |FADR|FDR± ||   :  : +--------+ :  :  :  :  :  :  :  :  :  :  :  :  :   | CONTROL ----- |
| TRIGGERS ---|   :  : | (64)   | :  :  :  :  :  :  :  :  :  :  :  :  :   | POSITION ---- |
| |BUTN|PAD  ||   :  : |Cutoff  | :  :  :  :  :  :  :  :  :  :  :  :  :   |  X [ ] Y [ ]  |
| NOTES ------|   :  : +--------+ :  :  :  :  :  :  :  :  :  :  :  :  :   | STYLE ■■■■■■■ |
| LAYOUT -----|            1 PERFORM   2 TRACKS   3 PLAY   +              | MIDI -------- |
+-------------+---------------------------------------------------------+---------------+
  palette and inspector: full-height side panels under the strip (DESIGN_SYSTEM.md §12.2, §12.3)
  (Duplicate Learn Delete): selection bar above the selection (UX-SEL-10)
```

### 4.2 Wireframe — phone and compact width (V1)

```
+----------------------------------+        +----------------------------------+
|[<] Mixer ✓  [Undo][Redo][…][▶]   |        |[<] Mixer ✓  [Undo][Redo][…][▶]   |
+----------------------------------+        +----------------------------------+
|  :  :  :  :  :  :  :  :  :  :  : |        |  :  +--------+  :  :  :  :  :  : |
|  :  +--------+  :  :  :  :  :  : |        |  :  | (64)   |  :  :  :  :  :  : |
|  :  | (64)   |  :  :  :  :  :  : |        +====== handle ====================+
|  :  +--------+  :  :  :  :  :  : |        | KNOB · Cutoff               [x]  |
|  :  :  :  :  :  :  :  :  :  :  : |        | IDENTITY / LAYOUT / ...          |
|  :  :  :  :  :  :  :  :  :  :  : |        |  (inspector sheet, 50 % / 90 %)  |
+----------------------------------+        |                                  |
| [Page 1][Mixer][+]   [+ Add][i]  |        |                                  |
+----------------------------------+        +----------------------------------+
         canvas full width                     inspector as bottom sheet
```

| Rule | Statement |
|---|---|
| UX-EDIT-01 | Compact layout (V1): canvas full width; the palette opens as a bottom sheet (DESIGN_SYSTEM.md §12.2) from "+ Add"; the inspector opens as a bottom sheet from "i" or by double-tapping a control. The inspector sheet has detents at 50 % and 90 % of the window height; dragging its handle below 25 % closes it. When a sheet opens and covers the selection, the canvas scrolls so the selection's bounding box is fully visible above the sheet. |
| UX-EDIT-02 | MVP on an iPad window narrower than 600 pt: the regular layout is kept and palette and inspector open as overlays above the canvas instead of docked panels, one at a time. |

### 4.3 Toolbar

Owner: `EditorCanvasModel`. The toolbar is the fixed top strip (DESIGN_SYSTEM.md §12.1, the same strip as Performance Mode's), its items in the strip's content row (section 10.5). Left: PROJECTS, project title with the autosave state and the current page under it ("SAVED · PAGE 1 PERFORM"). Centre: one flat group (UNDO, REDO | SELECT, CONTROLS, INSPECTOR, SNAP). Right: the connection status (a tap opens Connections), "…" menu, primary "▶ PLAY". Button texts are printed caps. Priorities: 1 never moves into "…"; when the bar is too narrow the highest number moves first, ties from the right (`presentation::toolbarFit`). Hidden items stay reachable as items of the "…" menu (toggles ticked), above its fixed items.

| Item | Text | Action | Priority | Rel. |
|---|---|---|---|---|
| Projects | "‹ Projects" | UX-APP-06 | 1 | MVP |
| Project title | `type.size.lg` bold, autosave state under it | Section 11.5 | 1 | MVP |
| Undo, Redo | "Undo", "Redo" | UX-EDIT-24, -25; disabled when the history is empty | 2 | MVP |
| Select | "Select" (toggle) | Touch selection mode (UX-SEL-05) | 3 | MVP |
| Controls | "Controls" (toggle) | Show/hide the palette | 2 | MVP |
| Inspector | "Inspector" (toggle) | Show/hide the inspector | 2 | MVP |
| Snap | "Snap" (toggle) | `grid.snap` of the edited variant; one undo step | 4 | MVP |
| Connections | status dot, short port text and ▲▼ activity (DESIGN_SYSTEM.md §12.9) | Opens Connections (section 9.1) | 3 | MVP |
| "…" menu | "…" | Overflowed items, then Monitor, Settings, Export… | 1 | MVP |
| Play | "► Play", primary | UX-APP-04 | 1 | MVP |
| Zoom | text "100 %" menu | Zoom in, Zoom out, Fit, 100 % — not built yet: no zoom exists in `EditorCanvasModel` | 4 | MVP |
| Arrange | selection bar "Arrange" menu | Bring forward, Send backward, Bring to front, Send to back — not built yet: no z-order command exists | — | MVP |
| Align | selection bar menu | Six alignments, two distributions | — | V1 |
| Group / Ungroup | selection bar | UX-EDIT-20, -21 | — | V1 |
| Variant | text menu | Layout variant switcher (section 10.4) | 5 | V1 |

Duplicate and Delete moved from the toolbar to the selection bar (UX-SEL-10) and the context menu.

Toolbar buttons show a tooltip after 500 ms of pointer hover: action name plus shortcut (e.g. "Undo ⌘Z").

### 4.4 Control palette

| Rule | Statement |
|---|---|
| UX-PAL-01 | Owner: `EditorCanvasModel`. Tiles come from `ControlTypeRegistry::all()` filtered by the build's release (a tile whose type is not registered is skipped), in four sections (`PaletteItem::section`): **CONTINUOUS** — Knob, Knob ±, Fader, Fader ± (bipolar), Fader H, Fader ± H, XY pad, Scene morph; **TRIGGERS** — Button, Drum pad, Drum grid 4×4; **NOTES** — Keyboard; **LAYOUT** — Label, Group. V1 adds Encoder (continuous), Switch (triggers), Value display, LED, Meter, Divider, Page selector (layout). |
| UX-PAL-02 | Tiles that are presets of one type set props and style on insertion: Knob ± sets `style.fillOrigin: "center"` with the same defaults as Fader ± (the arc grows both ways from 12 o'clock); Fader H sets `orientation: "horizontal"`; Fader ± sets `style.fillOrigin: "center"`, `defaultValue: 64/127`, `displayMin: -64`, `displayMax: 63`, `doubleTapReset: true` (the centre reads 0 and sends CC 64; reset lands on it); Fader ± H both; Switch (V1) is `button` with `behavior: "toggle"` and `style.variant: "switch"`. Icons are the `ctl.*` icons of DESIGN_SYSTEM.md §10.2. |
| UX-PAL-03 | A new control gets: the type's default size (fader per orientation), all props and style absent (descriptor defaults apply), no bindings, name "<tile caption> n" with the smallest n ≥ 1 unused by controls of the project with that caption, and an id per the id generation rule of DATA_MODEL.md. |
| UX-PAL-04 | A palette tile is never selected or focused by canvas shortcuts; Return on a keyboard-focused tile (Tab into the palette) inserts as UX-EDIT-02. |

---

## 5. Edit Mode — canvas, selection and operations

### 5.1 Canvas and overlay

| Rule | Statement |
|---|---|
| UX-CANVAS-01 | The canvas draws the current page of the edited layout variant with the Performance Mode painters (REQ-ARCH-015). Its scale is `zoom × performance scale`, where performance scale is the scale (or the two axis scales for `fit: "stretch"`) at which the variant is fitted into this screen's Performance area (section 10.3). At 100 % every control appears exactly as in Performance Mode. |
| UX-CANVAS-02 | Zoom levels for zoom in/out: 25, 33, 50, 67, 75, 100, 125, 150, 200, 300, 400 %. Pinch and ⌘-scroll zoom continuously within 25–400 %. Fit = largest zoom ≤ 400 % at which the whole canvas plus a `space.6` margin is visible. A project opens at Fit. |
| UX-CANVAS-03 | Outside the canvas bounds is `color.surface.sunken`; the canvas bounds line and the grid follow DESIGN_SYSTEM.md §8 and §12.6. Grid lines show the edited variant's `grid.size` in Edit Mode only; minor lines hide per `editor.grid.hideBelow`. |
| UX-CANVAS-04 | Overlay layers, bottom to top: grid, controls (with values), disconnected badges (DESIGN_SYSTEM.md §11.0), below-minimum badges (UX-CANVAS-06), hover outline, selection outlines and handles, drop-target outline, guides and readouts, marquee, learn outlines. The overlay never invalidates control caches (DESIGN_SYSTEM.md R12). |
| UX-CANVAS-05 | Incoming MIDI updates control values in Edit Mode as in Performance Mode (ARCHITECTURE.md §8f step 2), with the feedback tick. Controls do not respond to playing gestures in Edit Mode; to play, use Perform. |
| UX-CANVAS-06 | A placement below its type's minimum size (`W_PLACEMENT_BELOW_MINIMUM`, from an imported file) shows a 16 pt badge with the `warning` icon in `color.state.warning`, centred on the frame's top-left corner; the inspector Layout section shows "Smaller than the minimum size W × H pt". The first resize of the control clamps it to the minimum. |
| UX-CANVAS-07 | Pan: touch two-finger drag; pointer scroll wheel and trackpad two-finger scroll, or Space + drag; touch one-finger drag on an empty part of the canvas (outside Select mode). Panning is limited so that at least 64 screen pt of the canvas stays visible. |

### 5.2 Hit testing and handles

| Rule | Statement |
|---|---|
| UX-HIT-01 | Hit order on press: (1) handles of the current selection, (2) controls in reverse draw order within the selection scope (UX-SEL-02), (3) empty canvas. |
| UX-HIT-02 | A single selection has 8 handles; a multi-selection has the same 8 handles on its bounding box (DESIGN_SYSTEM.md §11.0). A handle's hit area is a 44 × 44 screen pt (touch) or 16 × 16 screen pt (pointer) square centred on the handle, minus any part more than 8 screen pt inside the frame, so the body of a small control stays movable. |
| UX-HIT-03 | Pointer cursors (macOS, iPadOS pointer): resize cursors matching the handle direction over handles; the default arrow elsewhere. |

### 5.3 Selection model — `EditorCanvasModel` with `editing::Selection`

| Rule | Statement |
|---|---|
| UX-SEL-01 | A selection holds controls that share one parent (the page or one group). Selecting a control with another parent replaces the selection with that control. |
| UX-SEL-02 | **Scope.** The selection scope is the page or a group. A tap/click hits controls in the scope only; a group in the scope is selected as a whole. Double-tap/double-click on a group, or a tap on an already selected group, enters it: the scope becomes the group and the child under the point is selected. A tap outside the scope group's frame returns the scope to the page (and selects what was hit there). Esc selects the scope group and moves the scope to its parent. |
| UX-SEL-03 | Tap/click on a control: selection = that control. Tap/click on empty canvas: selection cleared (scope unchanged). |
| UX-SEL-04 | Pointer: Shift-click or ⌘-click toggles a control in the selection. |
| UX-SEL-05 | Touch: the toolbar "Select" toggle turns on selection mode; in it a tap toggles a control in the selection and a one-finger drag on empty canvas draws a marquee. Turning the mode off keeps the selection. |
| UX-SEL-06 | **Marquee.** Pointer: drag on empty canvas. Touch: long press (`kLongPress`) on empty canvas, then drag; or drag in selection mode. The marquee selects every control in the scope whose frame intersects it; with Shift (pointer) or in selection mode (touch) it adds to the existing selection. The selection updates live while dragging. |
| UX-SEL-07 | ⌘A selects all controls of the scope. Tab / ⇧Tab replaces the selection with the next / previous control of the scope in draw order (wrapping). |
| UX-SEL-08 | The selection is cleared on page switch, on entering Performance Mode and when its controls are deleted. After undo or redo the selection becomes the controls the command changed that exist in the resulting document. |
| UX-SEL-09 | The inspector always shows the selection (section 5.9); an empty selection shows the Project view. |
| UX-SEL-11 | The Project view ends with a PAGE section for the current page: Colour (a well opening a colour selector, committed when it closes, with DEFAULT to clear), Image (CHOOSE… opens the Files picker for jpg, jpeg, png, heic; REMOVE), and, with an image, Image fit (cover, contain, stretch) and Dim 0–100 % (committed when the drag ends). Every change is one undoable edit. |
| UX-PERF-30 | A page's backdrop is drawn in Performance and Edit Mode alike: the page colour (else the base surface) over the whole surface, then the image fitted to the layout canvas rectangle, then the dim overlay over the image, then the controls. The image is decoded once and kept pre-fitted at canvas size. |
| UX-SEL-10 | **Selection bar.** While a selection exists and no marquee is drawn, a floating bar sits `space.2` above the selection's bounding box, centred on it (below it when there is no room above), kept inside the canvas: Duplicate, Learn (single selection only), Delete. It follows the selection every frame. |

### 5.4 Gesture state machine

`EditorCanvasModel` recognises gestures with this state machine (ARCHITECTURE.md §8c): `idle → pressing → {dragging-move | resizing | marquee | panning | pinching | longPressed} → idle`.

| Rule | Statement |
|---|---|
| UX-GEST-01 | `pressing` becomes a drag when movement exceeds `kTouchSlop` (touch) or `kPointerSlop` (pointer). Before that, a release is a tap. |
| UX-GEST-02 | A second touch within `kTwoFingerWindow` turns the gesture into `pinching` (canvas zoom about the touch centroid plus pan); any pending press is dropped without effect. A touch arriving later than that, or after a drag has started, is ignored until it ends. |
| UX-GEST-03 | A press held for `kLongPress` without slop enters `longPressed`: on a control, releasing opens its context menu and dragging moves it; on empty canvas, releasing opens the canvas menu (Paste, Select all) and dragging starts a marquee. |
| UX-GEST-04 | Esc or a system cancel during a drag, resize or marquee restores the state before the gesture and records no undo step. |
| UX-GEST-05 | One editing gesture runs at a time. Pointer and touch input do not combine into one gesture. |

### 5.5 Editing operations

Every row: trigger → result → undo step. "Selection" means the current selection; commands are those of `editing` (ARCHITECTURE.md §5.11).

| Rule | Operation | Touch | Pointer | Keyboard | Result | Undo |
|---|---|---|---|---|---|---|
| UX-EDIT-03 | Add by drag (REQ-EDIT-002) | drag a palette tile | drag a tile | — | A preview of the control at default size follows the point, centred on it, snapped (5.6). Release inside the canvas adds the control at the preview rect (inside a group when over one, UX-GRP-01); release elsewhere cancels. The new control is selected. | one step |
| UX-EDIT-04 | Add by tap (REQ-EDIT-001) | tap a tile | click a tile | Return on a focused tile | The control is centred in the visible canvas region, snapped, then shifted by (+16, +16) pt while another control of the scope has the same top-left corner, clamped into the canvas. If the canvas is smaller than the default size, notice `noSpaceOnPage`. Selected after adding. | one step |
| UX-EDIT-05 | Move (REQ-EDIT-003) | drag a control | drag a control | — | Dragging an unselected control selects it first. All selected controls move by the drag delta, snapped (5.6), clamped so every frame stays inside its container (canvas or group). A readout "x X  y Y" (bounding box, canvas pt) shows beside the selection. | one step per drag |
| UX-EDIT-06 | Resize (REQ-EDIT-004) | drag a handle | drag a handle | — | Dragged edges follow the point, snapped; opposite edges stay. Pointer: Shift keeps the aspect ratio, ⌥ resizes about the centre. Multi-selection scales every member's rect proportionally to the bounding box. Each frame is clamped to its type's minimum size (REQ-LAYOUT-012; fader per orientation) and to its container; the box stops shrinking on an axis when any member reaches its minimum. Readout "W × H" (with "min" in `color.state.warning` when clamped). | one step per drag |
| UX-EDIT-07 | Nudge | — | — | ←↑→↓: 1 pt; ⇧+arrow: `grid.size` | Selection moves, clamped to the container, no snapping. | nudges within `kNudgeCoalesce` coalesce into one step |
| UX-EDIT-08 | Numeric position and size (REQ-CFG-004) | inspector Layout | inspector Layout | type + Return | As UX-INSP-04. | one step per commit |
| UX-EDIT-09 | Select all | canvas menu | canvas menu | ⌘A | UX-SEL-07 | none |
| UX-EDIT-10 | Copy (REQ-EDIT-010) | context menu | context menu | ⌘C | Selection with bindings goes to `editing::Clipboard` (app-wide, survives project switches). | none |
| UX-EDIT-11 | Cut | context menu | context menu | ⌘X | Copy, then delete. | one step |
| UX-EDIT-12 | Paste (REQ-EDIT-010) | canvas menu | context menu, Edit menu | ⌘V | Controls get (new ids per the id generation rule of DATA_MODEL.md), bindings kept, and are added at the top level of the current page, at the source position + n × (16, 16) pt, where n counts pastes of this clipboard content on this page (n = 1 for the first paste on the source page, n = 0 on any other page or project); from the long-press canvas menu, centred on the press point. Clamped into the canvas. Bindings that name a logical port (`outputPort`, `inputPort`, V1) absent from the target project lose that key and use `defaults.port`; notice `bindingsPortReset`. Pasted controls are selected. | one step |
| UX-EDIT-13 | Paste unavailable | — | — | — | Paste is disabled while the clipboard is empty or the pasted controls cannot fit inside the canvas. | — |
| UX-EDIT-14 | Duplicate (REQ-EDIT-011) | toolbar, context menu | same | ⌘D | Same as copy + paste with n = 1, without changing the clipboard. | one step |
| UX-EDIT-15 | Delete (REQ-EDIT-013) | toolbar, context menu | same | ⌫ or ⌦ | Selection deleted; a group deletes its children (REQ-CTRL-015). No confirmation. | one step |
| UX-EDIT-16 | Bring forward / Send backward | context menu "Arrange" | same | ⌘] / ⌘[ | Each selected control swaps with its next / previous sibling in draw order; a control at the end stays. | one step |
| UX-EDIT-17 | Bring to front / Send to back | context menu "Arrange" | same | ⌥⌘] / ⌥⌘[ | Selection moves to the end / start of its parent's draw order, keeping relative order. | one step |
| UX-EDIT-18 | Into a group (MVP way to group) | move onto a group | same | — | UX-GRP-01 | part of the move step |
| UX-EDIT-19 | Out of a group | move outside the group | same | — | UX-GRP-02 | part of the move step |
| UX-EDIT-20 | Group (V1, REQ-EDIT-012) | context menu, toolbar | same | ⌘G | UX-GRP-03 | one step |
| UX-EDIT-21 | Ungroup (V1, REQ-EDIT-012) | context menu, toolbar | same | ⇧⌘G | UX-GRP-04 | one step |
| UX-EDIT-22 | Align (V1, REQ-EDIT-008) | toolbar Align menu | same | ⌥A left, ⌥D right, ⌥W top, ⌥S bottom, ⌥H horizontal centre, ⌥V vertical centre | Two or more controls align to the selection's bounding box; a single control aligns to its container. | one step |
| UX-EDIT-23 | Distribute (V1, REQ-EDIT-009) | toolbar Align menu | same | ⌃⌥H horizontal, ⌃⌥V vertical | Three or more controls: the outermost stay; the others move so the gaps between neighbouring frames are equal, remainders of whole-point rounding added to the first gaps. Disabled below three. | one step |
| UX-EDIT-24 | Undo (REQ-EDIT-014) | toolbar | toolbar, Edit menu | ⌘Z | Previous document; if the command changed another page, the editor switches to that page; selection per UX-SEL-08. Tooltip and menu text "Undo <command name>". At least 100 steps. | — |
| UX-EDIT-25 | Redo | toolbar | toolbar, Edit menu | ⇧⌘Z | Inverse of UX-EDIT-24. A new edit after undo discards the redo branch. | — |
| UX-EDIT-26 | Zoom | pinch | trackpad pinch, ⌘-scroll, zoom menu | ⌘+ / ⌘− / ⌘0 Fit / ⌘1 100 % | UX-CANVAS-02; continuous zoom keeps the point under the fingers or pointer fixed; stepped zoom keeps the viewport centre fixed. | none |
| UX-EDIT-27 | Pan | UX-CANVAS-07 | UX-CANVAS-07 | — | Viewport moves. | none |
| UX-EDIT-28 | Snap on/off (REQ-EDIT-006) | toolbar Snap | same | ⌘' | Toggles `grid.snap` of the edited variant. | one step |
| UX-EDIT-29 | Temporary snap off | — | hold ⌘ while dragging | — | Grid and guide snapping suspended for the current drag. | — |
| UX-EDIT-30 | Context menu | long press a control | right-click or ⌃-click | — | Menu for the selection: Cut, Copy, Paste, Duplicate, Delete, Arrange ▸, Group / Ungroup (V1), MIDI Learn (single control with value channels), Remove from this variant (V1). | — |

### 5.6 Snapping

Owner: `EditorCanvasModel` using `layout::snapToGrid`. All values are computed in canvas points; tolerances are converted from screen points by the current scale.

| Rule | Statement |
|---|---|
| UX-SNAP-01 | Each axis snaps independently. Candidates on an axis: the moving rect's start edge, centre and end edge (move) or the dragged edge (resize), against targets: canvas or container edges and centre, and the start edges, centres and end edges of every other control in the same scope that is not selected. |
| UX-SNAP-02 | A guide snap applies when the nearest candidate–target distance is ≤ `kSnapToleranceTouch` (touch) or `kSnapTolerancePointer` (pointer), converted to canvas points; the nearest pair wins, ties go to edges before centres and then to the target closest to the pointer. |
| UX-SNAP-03 | With `grid.snap` on and no guide snap on that axis, the start edge (move) or dragged edge (resize) snaps to the nearest multiple of `grid.size` measured from the container's origin. |
| UX-SNAP-04 | Each active guide snap draws a 1 pt `color.editor.guide` line across the canvas through the matched coordinate (DESIGN_SYSTEM.md §12.6). Guides appear and disappear on the frame the snap starts and ends. |
| UX-SNAP-05 | Results are whole canvas points; minimum sizes and container bounds are applied after snapping (a clamp wins over a snap). |
| UX-SNAP-06 | Nudges (UX-EDIT-07) and numeric inspector entry never snap. |

### 5.7 Pages

Owner: `EditorCanvasModel`. Page tabs follow DESIGN_SYSTEM.md §12.5: numbered tabs ("1 PERFORM") centred under the canvas in the bottom row of the safe screen frame (section 10.5), `pageAdd` "+" at their end (REQ-EDIT-018, REQ-EDIT-019).

| Rule | Statement |
|---|---|
| UX-PAGE-01 | Tap/click a tab: switches the edited page (not undoable, saved as the runtime current page). ⌃Tab / ⌃⇧Tab: next / previous page, wrapping. |
| UX-PAGE-02 | `pageAdd` (or ⇧⌘N) appends "Page n" (smallest n ≥ 1 unused; page id per DATA_MODEL.md's id generation rule) after the last page and switches to it. One undo step. Disabled at 100 pages. |
| UX-PAGE-03 | Rename: double-tap/double-click the tab, or the tab context menu "Rename", opens an inline text field; Return or focus loss commits a trimmed name of 1–64 characters; an empty name or Esc restores the old name. One undo step. |
| UX-PAGE-04 | Reorder: pointer drag of a tab beyond `kPointerSlop`; touch long press then drag. Other tabs shift live; release commits. One undo step. |
| UX-PAGE-05 | Delete: tab context menu "Delete page" (touch long press, pointer right-click). No confirmation; one undo step that also restores the page's controls. Disabled when only one page exists. |
| UX-PAGE-06 | Tabs that do not fit scroll horizontally; the current tab is scrolled into view on every switch. |

### 5.8 Groups

| Rule | Statement |
|---|---|
| UX-GRP-01 | **Drag into a group (MVP).** During a move, the deepest group under the drag point that is not selected, not a descendant of a selected control, whose inner size can hold the selection's bounding box and whose nesting depth stays ≤ 8 is the drop target; it shows a 2 pt `color.state.selected` outline. On release the selection becomes children of the target (appended at the end of its draw order) with placements converted to group-relative coordinates and clamped inside it. |
| UX-GRP-02 | **Drag out.** When the drag point is outside the selection's current parent group and no other drop target applies, release moves the selection to the page's top level (or the nearest enclosing group under the point), placements converted. |
| UX-GRP-03 | **Group (V1).** A new `group` (id per DATA_MODEL.md's id generation rule) is inserted at the draw position of the topmost selected control; its placement is the selection's bounding box expanded by 8 pt on each side, clamped into the container and to the group minimum size; members become its children in their previous relative order. The group is selected. |
| UX-GRP-04 | **Ungroup (V1).** Children move to the group's parent at the group's draw position, placements converted to parent coordinates; the group is deleted; the former children are selected. |
| UX-GRP-05 | In V1 with several layout variants, re-parenting converts the placements of every variant in which both the control and the new parent are placed; in a variant where the new parent is not placed, the control's placement is removed. |

### 5.9 Inspector — `InspectorModel`

The inspector is generated from the control type's `PropertyDescriptor`s and `StyleKeySpec`s (DATA_MODEL.md §4, §12.4), showing only applicable keys (REQ-CFG-001); enum properties show their option labels ("Up-Down") and store the ids ("upDown") whose release is in the build. Sections are always in this order and each can be collapsed (state kept for the app run).

| Section | Field (label) | Key | Types | Widget | Rel. |
|---|---|---|---|---|---|
| Identity | Type | `type` (read-only, `ctl.*` icon) | all | text | MVP |
| Identity | Name | `name` | all | text field, 1–100 chars | MVP |
| Identity | Label / Title | `props.label` | all with `label` | text field, 0–64 chars | MVP |
| Identity | Text | `props.text` | label | multi-line text field | MVP |
| Layout | X, Y, W, H | placement | all | numeric fields (canvas pt) | MVP |
| Layout | Orientation | `props.orientation` | fader | segmented | MVP |
| Appearance | Colour | `style.color` | all except divider, group | colour picker (DESIGN_SYSTEM.md §12.4) | MVP (custom V1) |
| Appearance | Show value | `style.showValue` | per DATA_MODEL.md §7.2 | switch | MVP |
| Appearance | Decimals, Unit | `props.decimals`, `props.unit` | per §4.1 | numeric, text | MVP |
| Appearance | Scale, Step labels | `props.scale`, `props.stepLabels` | knob, fader (fast track) | combo of labels, text (comma-separated) | fast track |
| Appearance | Font | `style.font` (size, weight; family V1) | label MVP (REQ-CFG-025); others V1 | menus | MVP / V1 |
| Appearance | Align | `style.align` | label (MVP, REQ-CFG-025), valueDisplay (V1) | segmented | MVP / V1 |
| Appearance | Style | `style.variant` | group `filled` MVP; fader, button, led, meter, divider, other group values V1 | segmented or menu | MVP / V1 |
| Appearance | Fill origin, Colour mode, Dimmable | `style.fillOrigin`, `style.colorMode`, `style.dimmable` | fader, knob, meter, led | segmented, switch | V1 |
| Appearance | Icon | `style.icon` | button, drumPad | icon menu | V1 |
| Behaviour | Behaviour | `props.behavior` | button | segmented Momentary · Toggle · Trigger | MVP |
| Behaviour | Touch mode | `props.touchMode` | knob, fader, xyPad | segmented Absolute · Relative | MVP |
| Behaviour | Sensitivity | `props.sensitivity` | knob, encoder, fader, xyPad | numeric 0.1–10, step 0.1 | MVP |
| Behaviour | Display range | `displayMin`, `displayMax` (X and Y rows for xyPad) | per §4.1 | two numeric fields | MVP |
| Behaviour | Default value | `defaultValue` (`defaultX`, `defaultY`) | per §4.1; button only when `behavior` is toggle (Off/On) | numeric in display units | MVP |
| Behaviour | Invert | `invert` (`invertX`, `invertY`) | per §4.1 | switch | MVP |
| Behaviour | Curve, Steps | `props.curve`, `props.steps` | per §4.1 | menu, numeric | V1 |
| Behaviour | Note range | `lowNote`, `highNote` | keyboard | numeric with note names | V1 |
| MIDI | Bindings | `bindings` | types that accept bindings | list (5.10) | MVP |

| Rule | Statement |
|---|---|
| UX-INSP-01 | Each committed field change is one command (`SetPropertyCommand`, or a move/resize command for Layout) and one undo step. Text and numeric fields commit on Return or focus loss; switches, segmented controls, menus and swatches commit on selection; stepper buttons (−/+, 44 pt) commit per press, presses within `kNudgeCoalesce` coalescing. |
| UX-INSP-02 | A value outside its descriptor constraint is not committed: the field shows the error state (DESIGN_SYSTEM.md §12.3) with a message from the constraint, e.g. "Must be 0.1–10", "Must be a whole number", "Minimum and maximum must differ", "Must be a white key". Return keeps focus in the invalid field; focus loss or Esc restores the last valid value. |
| UX-INSP-03 | Normalised fields (`defaultValue`, `defaultX`, `defaultY`) are shown and entered in display units (`displayMin + v × (displayMax − displayMin)`, with `decimals` and `unit`) and converted back, clamped to 0–1. |
| UX-INSP-04 | Layout fields are canvas points of the edited variant. Entered values are clamped to the type minimum size and to the container (the field then shows the clamped value). Changing `orientation` of a fader swaps the placement's width and height in the same undo step, clamped to bounds. |
| UX-INSP-05 | **Several controls selected** (REQ-EDIT-015): the header reads "N controls"; only fields applicable to every selected type are shown; a field whose values differ shows "Mixed" in `color.text.tertiary`; committing sets it on all, as one undo step. Name is hidden. X and Y edit the bounding box origin (moving all); W and H set each control's size, each clamped to its own minimum. The MIDI section shows "Select one control to edit its MIDI bindings." |
| UX-INSP-06 | **Nothing selected**: the Project view with sections Project (Name, Description, Author), Page (Name of the current page), Canvas (W, H, Fit `contain` · `stretch` of the edited variant), Grid (Size `editor.grid.stepOptions`, Snap), MIDI defaults (Default channel 1–16; port name of `main` in MVP). Each commit is one undo step. Canvas W and H cannot go below the extent of the top-level placements of all pages in that variant ("Controls extend to W × H pt"). |
| UX-INSP-07 | Below-minimum placements show the message of UX-CANVAS-06 in the Layout section. |

### 5.10 Binding list and binding editor — `BindingEditorModel`

```
 MIDI                                   [+ Add] [Learn]
 +--------------------------------------------------+
 | ⇄  CC 74 · Ch 1                 value        [L] |   row: direction, summary, source, learn
 | →  Note 36 · Ch 10 · vel 0–100  value        [L] |
 +--------------------------------------------------+

 ‹ Bindings                       (push view in inspector panel)
 Source        [ X | Y ]                     (xyPad only)
 Direction     [ Out | In | In+Out ]
 Message       [ Control change      v ]
 Channel       [ Default (1)         v ]
 Controller    [ 74 ]   [-][+]
 Range         min [ 0 ]   max [ 127 ]
 Port (V1)     out [ Default (Main) v ]  in [ Default (Main) v ]
 Curve (V1)    [ Linear v ]    Relative (V1) [ Off v ]   Max rate (V1) [  ] /s
                                          [ Learn ]  [ Delete binding ]
```

| Rule | Statement |
|---|---|
| UX-BIND-01 | Row summary: direction symbol (→ out, ← in, ⇄ inout), message ("CC 74", "Note 36 C1", "Program 5", "Program (value)", "Pitch bend", "Ch. pressure"; V1 "CC14 7", "Poly AT 60", "NRPN 1029", "RPN 0", "SysEx 7 bytes", "Start"), effective channel "Ch N", range when not the default ("vel 0–100" for notes, else "0–100"), and the source for controls with several channels. Note names use 60 = C3 (DATA_MODEL.md §4.8). |
| UX-BIND-02 | Tapping a row pushes the binding editor into the inspector panel; "‹ Bindings" returns. Each committed field is one `SetBindingCommand` (one undo step). |
| UX-BIND-03 | **Add** creates a binding (id per DATA_MODEL.md's id generation rule) with: source = the first value channel; direction `in` for display-only types, else `inout`; message `cc` with the lowest controller in 1–119 not used by any `cc` binding with the same effective channel and port in the project (1 if all are used); for `drumPad` and `keyboard` message `note` instead (drumPad: lowest unused note from 36; keyboard: the keyboard form); range absent. The new binding's editor opens. |
| UX-BIND-04 | Message types offered: MVP `note`, `cc`, `programChange`, `pitchBend`, `channelPressure`; V1 adds `cc14`, `polyPressure`, `nrpn`, `rpn`, `sysex`, `realtime`. Only types compatible with the source kind are offered (`E_MESSAGE_INCOMPATIBLE`). Changing the type keeps `channel` and resets the type's other fields to: note 60, controller per UX-BIND-03, program absent ("Value from control"), parameter 0, resolution 14, range absent. |
| UX-BIND-05 | Direction is fixed to "In" for display-only types and to "Out" for event messages (`programChange` with a program, `realtime`, `sysex`); the segmented control then shows only the allowed value. Received SysEx appears in the monitor only (REQ-MIDI-012). |
| UX-BIND-06 | Channel menu: "Default (N)" (omits `message.channel`) and 1–16. Number fields accept 0–127 (note, controller, program, poly note), 0–31 (`cc14`), 0–16383 (NRPN/RPN parameter). Range fields accept the message resolution (`E_RANGE_RESOLUTION`) and are hidden for event messages and relative bindings. |
| UX-BIND-07 | V1 fields: output and input port menus ("Default (<port name>)" plus declared ports; hidden for the direction that does not apply), relative mode (Off, Two's complement, Sign magnitude, Binary offset) with steps per range 1–16384, max rate 1–1000 messages/s (empty = unlimited), SysEx data as space-separated tokens: decimal 0–127, hex `0x00`–`0x7F`, or `value`, `valueMsb`, `valueLsb`; errors per `E_SYSEX_TEMPLATE`. |
| UX-BIND-08 | "Delete binding" removes the binding without confirmation (one undo step) and returns to the list. |

### 5.11 MIDI Learn — `BindingEditorModel` (REQ-MAP-001)

States: `idle → armed → captured → idle` (or `armed → idle` on cancel or timeout). One target at a time. Edit Mode only.

| Rule | Statement |
|---|---|
| UX-LEARN-01 | Arming: the `learn` button on a binding row or in the binding editor arms that binding; "Learn" in the MIDI section header, the context menu item "MIDI Learn" or ⌘L (single control selected) arms a new binding of the control's first value channel (the binding is created only on capture). |
| UX-LEARN-02 | While armed: the control shows the learn-armed overlay (DESIGN_SYSTEM.md §11.0); the row or header shows "Waiting for MIDI…" and a Cancel button; when no input endpoint of any logical port is connected, it shows instead "No MIDI input connected" with a "Connections…" link. |
| UX-LEARN-03 | Capture: the result of `LearnDetector` (MIDI_SPEC.md §11) is applied in one undo step; a new binding first takes the UX-BIND-03 defaults. The overlay shows the captured state for `motion.duration.learnCaptured`, the row shows the new summary, and learn returns to idle. |
| UX-LEARN-04 | A result incompatible with the target's source kind is ignored; the row shows "Ignored <summary>: not usable on this control" and learn stays armed. |
| UX-LEARN-05 | Cancel: the Cancel button, Esc, arming learn again, a selection change, a page switch, leaving Edit Mode, or `kLearnTimeout` (MIDI_SPEC.md §15.3) without a result (then notice `learnTimedOut`). Cancel changes nothing. |

---

## 6. Performance Mode — `PerformanceSurfaceModel`

### 6.1 Wireframe

```
+-- safe area -------------------------------------------------------------------+
|        1 PAGE  2 MIXER  3 FX  [MACRO 3  CH2 CC25   64]  ● IAC Bus 1 ▲▼  [🔒 HOLD TO EDIT] [▦ HOLD FOR PROJECTS] |  strip
|                                                                                |
|   ( 64 )   ( 12 )   ( 99 )        |####|  |####|  |    |                       |
|   Cutoff   Reso     Drive         |####|  |####|  |####|     +-------------+   |
|                                   |####|  |####|  |####|     |      :      |   |
|   [ MUTE ] [ SOLO ] [ REC ]       Vol 1   Vol 2   Vol 3      |......O......|   |
|                                                              |      :      |   |
|   [pad] [pad] [pad] [pad]                                    +-------------+   |
|                                                                                |
+--------------------------------------------------------------------------------+
```

The lock glyph stands for the `lock` icon. The strip (Night Desk part 2) is fixed along the top of
the window, its content row starting at the top bar's leading inset (section 10.5); the hold
controls sit at its right end, clear of the top-right corner by `barTrailing`.

### 6.2 Surface and chrome

| Rule | Statement |
|---|---|
| UX-PERF-01 | The surface occupies the safe area below the strip (the Performance area, section 10.3), fitted by the variant's `fit` (REQ-PERF-001, REQ-LAYOUT-004, REQ-LAYOUT-005); unused area is `color.surface.base`. On iPadOS and iOS the status bar is hidden, the home indicator auto-hides and system edge gestures are deferred on all four edges where the platform allows. These three are the responsibility of the `ui_juce` adapter while `PerformanceView` is shown (no port; device scenario DT-19). On macOS the surface fills the window content area; the window keeps its size and title bar. |
| UX-PERF-02 | The Performance strip (DESIGN_SYSTEM.md §12.10) is always present, `component.chrome.stripHeight` (56 pt) high from the top safe inset; the surface starts below it, so it never re-fits because of chrome. Contents left to right: numbered page tabs ("1 PERFORM", only when the project has two or more pages and no page contains a `pageSelector` control), the scribble strip (UX-PERF-18), the connection status (symbol, short port text: the output's name, else the input's, else "No MIDI port", and ▲▼ activity), the Settings control (icon-only gear, a plain tap that opens the Settings panel over the performance, UX-PERF-07), the two exit controls: "HOLD TO EDIT" with the `lock` icon, then "HOLD FOR PROJECTS" with the `library` icon. |
| UX-PERF-03 | When the strip is too narrow, in this order: the exit controls show their icon only (the Settings gear is always icon-only), the status drops its port text, the scribble strip shrinks and is hidden below `stripTabMinWidth`. A status message (UX-PERF-05) replaces the short port text for its duration; a missing endpoint draws the port text in `color.state.warning`. Page tabs work at all times. |
| UX-PERF-04 | No editing gesture exists: no selection, handles, context menu, drag of controls, keyboard editing shortcut or undo (REQ-PERF-002). The only shortcut is the exit hold (UX-PERF-08). Touches and clicks on the strip never reach controls; touches on the surface never reach the strip. |
| UX-PERF-05 | Toasts never appear in Performance Mode (DESIGN_SYSTEM.md §12.8); notices of any severity are shown as status messages in the strip's status area for `motion.duration.toast` of their severity (errors 5000 ms here, because nothing may need dismissing during play) and leave the connection symbol in its current state. |
| UX-PERF-06 | Keep-awake: `KeepAwake::setKeepAwake(true)` on entering, `false` on leaving, on suspend and on project close; restored on resume while in Performance Mode (REQ-PERF-008). |

### 6.3 Exit protection (REQ-PERF-007)

| Rule | Statement |
|---|---|
| UX-PERF-07 | The exit controls are the "HOLD TO EDIT" and "HOLD FOR PROJECTS" items at the right end of the strip, away from the window corners; each hit area is the item's width by the strip's full height (56 pt). Settings, left of them, is a plain tap (on release inside its area, 44 pt wide, full strip height; `surface.pressed` while the finger is down), not a hold: opening the panel does not leave the performance, and surface pointers already active are unaffected. |
| UX-PERF-18 | Scribble strip: a sunken well between the tabs and the status showing the last-touched control of the current page: its legend (name), binding ("CH2 CC25", "CH1 N36", "CH1 NOTES" for a keyboard, PC, PB, AT; no binding: empty) and its value as the control shows it (a button "ON"/"OFF"). A touch or wheel on a control makes it the last touched; the newest touch wins. It stays while any finger holds it and for `motion.duration.scribbleHold` (1500 ms) after the last release, then the well is empty. A page switch empties it (`PerformanceSurfaceModel::scribble`). |
| UX-PERF-08 | Touch-down (or mouse-down) on the exit control starts the hold: the progress ring fills linearly over `kExitHold` (`motion.easing.linear`). The hold completes ("Hold to edit": Edit Mode; "Hold for projects": the project is saved and the Library opens, as the editor's "‹ Projects") when the same touch stays down for `kExitHold` and never moves farther than `kExitCancelMargin` outside the hit area. Keyboard: ⌘E held for `kExitHold` (auto-repeat ignored; key-up cancels). |
| UX-PERF-09 | Release, cancel or leaving the margin before completion removes the ring on the next frame and does nothing else. A release within `kExitHold` additionally draws that control's label in `color.state.warning` for 2000 ms. A second touch on either exit control while one is holding is ignored. Touches on controls during the hold are unaffected. |
| UX-PERF-10 | On completion, MVP: the app enters Edit Mode immediately (UX-APP-05); the holding touch is consumed until it lifts. V1: the Performance menu opens instead (UX-PERF-14). |
| UX-PERF-11 | The exit control cannot be triggered by playing: it is not part of the surface, a swipe that enters it from a control does not start a hold (the touch belongs to the control, UX-TOUCH-01), and holding requires the touch to begin on it. |

### 6.4 Page and project switching

| Rule | Statement |
|---|---|
| UX-PERF-12 | Page switching is by a strip tab or a `pageSelector` control (V1), on touch-down or mouse-down, one tap (REQ-PERF-005). There is no swipe, edge or keyboard page gesture in MVP; ⌃Tab / ⌃⇧Tab switch pages in V1 (REQ-LAYOUT-010). The switch is drawn on the next frame without animation. |
| UX-PERF-13 | On a page switch, pointers active on controls of the old page are cancelled (UX-CTL-11; MIDI_SPEC.md §13). The current page is written to the runtime state. |
| UX-PERF-14 | Performance menu (V1, REQ-PERF-006): a popover anchored to the exit control with "Edit surface", "Library", a separator and up to 8 other projects by most recent use, then Cancel. Choosing a project performs UX-APP-08. The surface keeps working while the menu is open; the menu closes after 5000 ms without interaction, on Cancel, or on a tap outside it (that tap is consumed). |

### 6.5 Lost and unmapped ports

| Rule | Statement |
|---|---|
| UX-PERF-15 | When a mapped endpoint disappears, play continues: controls keep responding and keep their values; sending to the missing endpoint is skipped by `routing`. The strip shows the connection symbol in its disconnected or partial state (DESIGN_SYSTEM.md §12.9) and the text of `deviceDisconnected`. |
| UX-PERF-16 | When the endpoint reappears and reconnects (REQ-CONN-016), the symbol returns to connected and the strip shows the text of `deviceConnected`. |
| UX-PERF-17 | The connection indicator in the strip is display-only in Performance Mode; Connections is reachable from Edit Mode and the Library only (U1 structure). |

---

## 7. Control interaction reference

Gesture-to-value logic lives in each control's `ControlBehavior` (`controls`), driven through `PerformanceSurfaceModel` → `AppFacade::pointer` → `Engine` (ARCHITECTURE.md §8a). Positions are on-screen points of the resolved layout. All rules apply in Performance Mode; in Edit Mode controls are not played (UX-CANVAS-05).

### 7.1 Common rules

| Rule | Statement |
|---|---|
| UX-CTL-01 | **Position and value.** A gesture produces the position `p`; the stored value is `v = Q(C(I(p)))` and the control is drawn from `p = I⁻¹(C⁻¹(v))` (DATA_MODEL.md §2.1). |
| UX-CTL-02 | **Absolute touch mode** (`touchMode: "absolute"`, REQ-CFG-017): `p` jumps to the touched position on touch-down and follows the touch. |
| UX-CTL-03 | **Relative touch mode** (REQ-CFG-018): touch-down does not change `v`; movement changes `p` by `Δ × sensitivity ÷ D`, with `D` per control type; `p` is clamped to 0–1. |
| UX-CTL-04 | **Fine adjustment.** Touch: in relative mode, a touch that stays within 4 pt for `kFineHold` before moving uses `kFineFactor`; the value text, when shown, is drawn for the duration (even if `showValue` is false). Pointer: holding Shift during a drag or wheel uses `kFineFactor` and turns an absolute drag into a relative one from the current value. |
| UX-CTL-05 | **Steps** (V1, REQ-CFG-016): relative gestures accumulate an unquantised `p` in `PointerState`, so slow drags still pass step boundaries; only `v` is quantised and the control is drawn at the quantised position. |
| UX-CTL-06 | **Invert** (REQ-CFG-013): the drawn position follows the finger; the value runs the other way. **Curve** (V1): the drawn position follows the finger linearly; the value follows the curve. |
| UX-CTL-07 | **Wheel** (pointer, continuous controls): a wheel line changes `p` by `kWheelStep × sensitivity`, or by one step when `steps` ≥ 2; continuous trackpad scrolling changes `p` by `Δpt × sensitivity ÷ kKnobDragDistance`. Vertical scroll up increases; horizontal scroll right increases (`xyPad`: horizontal scroll drives X). |
| UX-CTL-08a | **Return on release**: the checkbox "Return on release" (`springReturn`, default off) on knob, fader and xyPad. When the gesture ends (lift, or cancel) every channel jumps at once to its default (a bipolar fader to its centre) and the value is sent like any change. A reset gesture and wheel changes do not spring. |
| UX-CTL-08 | **Reset to default**: double-tap (`kDoubleTap`; the engine in `control_engine` keeps each control's last tap and tells the behaviour when a tap is the second of a double-tap) or ⌥-click sets `v` to `defaultValue` (`defaultX`, `defaultY`) and sends it like a gesture. Double-tap reset is the checkbox "Double-tap to reset" (`doubleTapReset`) on knob, fader and xyPad: on by default for knob and xyPad, off for a fader (a double-tap on a plain fader in a live set must not silence a channel), and on for the bipolar fader presets and the Live Set's Crossfader and Pitch; ⌥-click always resets. In absolute mode the first tap's jump has already been sent; the reset follows it. |
| UX-CTL-09 | **Feedback display** (REQ-MAP-002, REQ-MAP-004; which values apply: MIDI_SPEC.md §9): an applied incoming value is drawn on the next frame with the feedback tick (DESIGN_SYSTEM.md §9.3); a touched control shows no tick and keeps following its touch. |
| UX-CTL-10 | **Touched visual** appears on the first frame after touch-down and is removed on the first frame after release (DESIGN_SYSTEM.md §11.0); MIDI is sent before the frame is drawn (UX-TOUCH-06). |
| UX-CTL-11 | **Cancel** (system gesture, call, app suspension, page switch, mode exit): the control's `onCancel` runs (outputs per MIDI_SPEC.md §8 and §13); the touched visual is removed on the next frame. |
| UX-CTL-12 | **Keyboard operation** (V1, REQ-LAYOUT-010): Tab / ⇧Tab move a focus ring (2 pt `color.accent.default`, offset 2 pt) among touch-operable controls of the page in draw order; the ring appears only after the first Tab. Continuous: ↑ or → increases and ↓ or ← decreases by 1 % of range (one step when `steps` ≥ 2), ⇧ multiplies by 10, ⌫ resets. Button and drum pad: Space or Return acts as touch-down on key-down and touch-up on key-up. xyPad: ←/→ drive X, ↑/↓ drive Y. Keyboard control: not playable by computer keys. Page selector: ←/→ select the previous/next page. |

### 7.2 `knob` — MVP (REQ-CTRL-001)

| Input | Behaviour |
|---|---|
| Touch, absolute | `p` from the touch angle around the dial centre (the dial sits between the legend row and the 16 pt value row, DESIGN_SYSTEM §11.1): 0° at 12 o'clock clockwise, `p = (θ + 135°) ÷ 270°` (`component.knob.sweepDegrees`). In the bottom gap `p` snaps to the nearer end. During a drag `p` cannot pass through the gap: from `p > 0.5` it stays 1, from `p ≤ 0.5` it stays 0. Within 8 pt of the centre the angle is undefined and `p` is unchanged. |
| Touch, relative (default) | `Δp = (Δx − Δy) × sensitivity ÷ kKnobDragDistance`: up and right increase. |
| Pointer | Always relative (as touch relative), whatever `touchMode`; Shift fine; wheel UX-CTL-07; double-click or ⌥-click resets. |
| Reset | Double-tap, ⌥-click. |
| Feedback | Arc and value text redrawn; tick. |
| Edge cases | A touch starting outside the dial but inside the frame (label row) operates the knob. Two touches: the second is ignored (UX-TOUCH-05). |

### 7.3 `encoder` — V1 (REQ-CTRL-002)

| Input | Behaviour |
|---|---|
| Touch, pointer | Always relative as knob relative; no `touchMode`. The marker angle is the accumulated unclamped `p × 360°`, so it turns freely while `v` stays clamped to 0–1. |
| Wheel, reset, keyboard | As UX-CTL-07, UX-CTL-08, UX-CTL-12. |
| Relative binding (V1) | With `relative` on a binding, the binding sends increments of the gesture (MIDI_SPEC.md); the display is unchanged. Incoming relative values move `v` and the marker. |
| Feedback | Marker and centre value; the centre is empty until a value is known (DESIGN_SYSTEM.md §11.2). |

### 7.4 `fader` — MVP (REQ-CTRL-003, REQ-CTRL-004)

| Input | Behaviour |
|---|---|
| Touch, absolute (default) | `p` = position of the touch along the bar (bottom or left = 0), clamped; the whole frame is active, so a touch beside the bar maps by its coordinate along the bar. |
| Touch, relative | `Δp = Δalong × sensitivity ÷ bar length` (screen pt). |
| Pointer | Click follows `touchMode`; Shift-drag is fine and relative; wheel UX-CTL-07; ⌥-click resets. |
| Reset | ⌥-click; double-tap too when "Double-tap to reset" is ticked (UX-CTL-08). |
| Orientation | `orientation` selects the axis; changing it in the inspector swaps width and height (UX-INSP-04). |
| Edge cases | A touch that leaves the frame keeps controlling the fader, clamped at the end. |

### 7.5 `button` — MVP (REQ-CTRL-005, REQ-CTRL-006)

| Behaviour | Touch-down | Touch-up | Feedback |
|---|---|---|---|
| `momentary` (default) | `v = 1` | `v = 0`, wherever the touch is | Incoming 1/0 lights/unlights (threshold in MIDI_SPEC.md) |
| `toggle` | `v` flips | nothing | Incoming value sets on/off |
| `trigger` | `v = 1`, the automatic 0 follows (timing in MIDI_SPEC.md); visual on for at least `motion.duration.triggerMin` | nothing | Incoming values flash the button |

Pointer: mouse-down and mouse-up as touch. No drag behaviour, no wheel, no reset gesture (toggle `defaultValue` applies only at load). Several touches: `momentary` stays on until the last lifts; `toggle` and `trigger` act on every touch-down (MIDI_SPEC.md §8.2). Variant `switch` (V1) is toggle only and behaves as `toggle`.

### 7.6 `xyPad` — MVP (REQ-CTRL-007)

| Input | Behaviour |
|---|---|
| Touch, absolute (default) | `x = (px − field left) ÷ field width`, `y = (field bottom − py) ÷ field height`, both clamped; the field is the frame minus the label row. |
| Touch, relative | `Δx = Δpx × sensitivity ÷ field width`, `Δy = −Δpy × sensitivity ÷ field height`. |
| One touch | The pad follows the first touch only; further touches on it are ignored until that touch ends (UX-TOUCH-05). Both channels are touched while it is down. |
| Release | The puck stays where it is. |
| Pointer | As touch per `touchMode`; Shift fine; vertical wheel drives Y, horizontal wheel drives X; double-click or ⌥-click resets both axes. |
| Config | `invertX`, `invertY`, display range per axis; `decimals` and `unit` apply to both readout values. |
| Feedback | Each axis updates independently; a touched pad ignores both. |

### 7.7 `drumPad` — MVP (REQ-CTRL-008)

| Input | Behaviour |
|---|---|
| Touch-down | Gate `v = 1` (note on with velocity `range.max` of a note binding, DATA_MODEL.md §4.7); hit visual at full intensity. |
| Touch-up | `v = 0` (note off); decay visual. |
| Pointer | Mouse-down / mouse-up as touch. No wheel, no reset. |
| Feedback | Incoming note shows a hit with the received velocity and decays immediately (DESIGN_SYSTEM.md §11.6). |
| Edge cases | Several touches: note on at the first down, note off at the last up, no retrigger (MIDI_SPEC.md §8.1). Velocity does not depend on touch position (DATA_MODEL.md Q2). |

### 7.8 `keyboard` — V1 (REQ-CTRL-009)

| Input | Behaviour |
|---|---|
| Touch | Every touch presses the key under it (note on, velocity `range.max`); several keys can be held. Black keys are hit before white keys where they overlap. |
| Slide | A touch moving onto another key of the same keyboard releases its key and presses the new one (glissando); outside the frame it keeps its last key until it lifts. |
| Two touches on one key | The key sounds once; it is released when the last touch on it lifts. |
| Pointer | One key at a time with the mouse, sliding as touch. |
| Feedback | Incoming notes in the key range light their keys (DESIGN_SYSTEM.md §11.7); a key held by a touch ignores incoming note off for that key. |
| Octave (fast track) | A row of 32 pt on top of the frame: − (44 pt wide) at the left, the readout of the lowest key ("C3") in the middle, + at the right. A tap shifts by an octave (MIDI_SPEC.md §8.3); held notes get note off first. A touch that starts on a button or the readout plays no key. |
| ARP (fast track) | A 56 pt cell left of the ⋯ cell (`− readout + ARP ⋯ HOLD`; the keyboard minimum width is 332 pt, readout 88 pt). A tap toggles it; lit like HOLD while on. With ARP on the keys do not sound: the notes that would sound (held or HOLD-latched) are played one at a time as an arpeggio (MIDI_SPEC.md §8.3). Mode, rate, octaves and gate are props (`arpMode`, `arpRate`, `arpOctaves`, `arpGate`), set in the inspector or from the ⋯ panel in Play mode. ARP is session state: not saved, off when the project opens. |
| ⋯ arpeggiator panel (fast track) | A 44 pt cell between ARP and HOLD, keyboards only. A tap opens a panel anchored to the cell (right edges aligned, kept inside the window) over the performance, never covering the cell or the octave row: below it, else (when less than the full height fits) with 44 pt rows and 4 pt gaps, else above it, never above the top strip; the cell is drawn lit while the panel is open; a resize closes the panel; a tap outside it, or on ⋯ again, closes it (that touch plays nothing). Opening it touches no pointer already on the surface (as the Settings gear, UX-PERF-07). Rows of buttons, the current value lit: MODE (Up, Down, Up-Dn, Played, Random), RATE (1/32 … 1/4, the descriptor's labels), OCT (1–4) and GATE (− / + in 10 % steps within 10–100, shown "50 %"). Every tap writes the keyboard's prop into the project with the inspector's command, so it autosaves, shows in the inspector, undo in the editor covers it, and the engine applies it from the next step. |
| HOLD (fast track) | A 56 pt cell at the right end of the octave row (`− readout + ARP ⋯ HOLD`). A tap toggles it; lit (`slot.base`, `text.onColor`) while on. With HOLD on, a released key keeps sounding and stays lit; a tap on a lit latched key silences it (that touch plays nothing more); a glissando latches every key it passed. Switching HOLD off silences the latched notes no finger holds. HOLD is session state: not saved, off when the project opens. |

### 7.8a `padGrid` — fast track

| Input | Behaviour |
|---|---|
| Touch | Every touch presses the pad under it (note on, velocity `range.max`); several pads can be held. |
| Slide | None: a touch stays on its pad until it lifts. |
| Two touches on one pad | The pad sounds once; it is released when the last touch on it lifts. |
| Feedback | Incoming notes light their pads. |
| Bank − / + | A row on top as the keyboard's octave row: − at the left, the note range of the visible bank in the middle (`C1–D#2`), + at the right. One step shifts the grid by 16 notes; a touch on the row plays nothing; held notes get note off first; a button is dimmed at its limit. The shift is runtime state, not saved in the project. |
| REPEAT strip | The top row is `− readout +` (bank shift only). A 56 pt strip at the right of the 4 × 4 pads, the full pad-area height, splits into 7 equal cells: RPT on top (a latching toggle, lit `slot.base` with `text.onColor` while on), then every rate always visible, top to bottom `1/32 1/16T 1/16 1/8T 1/8 1/4` (up = faster). The current rate is lit (`slot.dim`; `slot.base` while repeat runs). A touch that goes down on a rate cell selects it and keeps tracking: sliding up or down along the strip selects the cell under the finger, clamped at the ends; leaving the strip sideways keeps the last rate. **Momentary repeat** (owner's call): while at least one finger rests on the rate cells repeat is active even with RPT off, and lifting returns to the RPT state; with RPT on the strip only changes the rate. The strip finger is its own pointer, so one hand can hold pads while the other slides. A rate change gives no instant hit. A small dot on the RPT cell marks that the grid follows an incoming MIDI clock. Neither the strip nor RPT plays a pad. Rate cells are 34 pt high at the 272 pt default (7 cells share the strip). Session state, not saved; opens off at 1/16 (MIDI_SPEC §8.3). |


### 7.8b `sceneMorph` — fast track

| Input | Behaviour |
|---|---|
| Drag on the track | The crossfader moves like an absolute horizontal fader (Shift: relative and fine; ⌥-click resets to the default 0). The thumb follows the finger along the track between the two scene pickers. |
| Wheel or scroll | Moves the crossfader like a fader's (sensitivity 1). |
| Touch on an end | Does not move the crossfader; a drag that began there stays ignored when it enters the track. A tap lifts a popup, see "Tap an end". |
| Slot letters | Slot k shows the letter `A` + k - 1 (A to P) and is the scene `preset-k`. Stored slots have a dim body, empty ones are plain; the **selected** slot (prop `selected`, none or one) carries a ring; the slots at the left and right end of the crossfader are tagged "L" and "R". |
| Tap an unselected slot (Play mode) | Selects it. A stored scene is recalled (values jump, MIDI is sent like a gesture, held controls are skipped); an empty slot stores the current values of the whole project as scene k (named "Scene A"...) and sends nothing. |
| Tap the selected slot | Deselects (none selected; nothing is sent). |
| Auto-save | While a scene is selected, each on-screen gesture that ends (touch lift, one wheel step) writes that control's values into it. Values changed by the morph, a recall, inbound MIDI or a restore are not saved; buttons, notes and the crossfader are not part of a scene. A run of saves into one scene is one undo step. With none selected nothing is written. A control held while a scene is selected keeps its value (recall skips it) and, on release, that value is saved into the newly selected scene. |
| Tap an end | The end is drawn as a bordered cell (a button). Popup listing the stored scenes of slots 1 to `slots` by letter, the current pick ticked ("No scenes", disabled, when none is stored); the pick becomes `sceneA` (left end) or `sceneB` (right end). The end shows that letter, "–" if the scene is missing. Picking sends nothing; the next crossfader move mixes. Defaults: `sceneA` = `preset-1`, `sceneB` = `preset-2`. |
| Long-press a stored slot (`motion.duration.longPress`) | Popup menu "Clear" (removes the scene; deselects it when it was selected; an end pointing at it counts as empty). A long-press on an empty slot does nothing. |
| Crossfader moved (touch, wheel or learned MIDI) | When A and B both hold scenes, every channel present in both is set to the mix `A + (B - A) t`, once per display frame and only when the crossfader moved. Channels in one scene only and held controls are left alone. |
| Touch in the slot row or on an end | Never reaches the engine: the control is not touched, the crossfader does not move, and a drag that began there stays in the slot row. The same holds for the end pickers. The view hit-tests with `controls::sceneSlotAt` / `sceneEndAt` and calls `AppFacade::sceneTap` / `sceneAssign` / `sceneDelete`. |
| Edit Mode | The slots are not interactive; the control is selected and moved like any other. |

Geometry: `controls::sceneMorphLayout`, `sceneSlotRect`, `sceneSlotAt`, `sceneEndAt` (`SceneGeometry.h`). Look: DESIGN_SYSTEM.md §11.7c.

### 7.9 Display and organisation types

| Type | Input | Feedback display | Notes |
|---|---|---|---|
| `valueDisplay` (V1) | None; touches pass through (UX-TOUCH-03) | Value text with `decimals` and `unit` | Display range applies. |
| `led` (V1) | None | Lit when `v ≥ 0.5`; `dimmable` follows `v` | |
| `meter` (V1) | None | Fill to `v`; orientation by aspect | `invert`, `curve` apply. |
| `label` (MVP) | None | Static | — |
| `divider` (V1) | None | Static | — |
| `group` (MVP) | None; children receive touches | Static | Moving a group moves its children (Edit Mode). |
| `pageSelector` (V1) | Touch-down or mouse-down on a tab switches page (UX-PERF-12); the touch is consumed until it lifts | Active tab highlighted on page change | In Edit Mode it shows the current page and is not operated. |

---

## 8. Multitouch and pointer rules

Owner: `PerformanceSurfaceModel` and `Engine` (`PointerState` per pointer id).

| Rule | Statement |
|---|---|
| UX-TOUCH-01 | A touch belongs to the topmost touch-operable control under its touch-down point and stays with it until it ends (up or cancel), wherever it moves. |
| UX-TOUCH-02 | Touches never transfer between controls. A touch that started on one control never operates another, even when it passes over it. |
| UX-TOUCH-03 | Non-interactive controls (`valueDisplay`, `led`, `meter`, `label`, `divider`, `group`) are transparent to hit testing; a touch on them reaches the touch-operable control below, if any. A touch-down on no touch-operable control is ignored for its whole lifetime. |
| UX-TOUCH-04 | Any number of controls can be operated at once, each by its own touch; at least five simultaneous touches are supported (REQ-PERF-003), up to the platform's limit. |
| UX-TOUCH-05 | Continuous controls (`knob`, `encoder`, `fader`, `xyPad`) follow one touch: touches that begin on a control already held are ignored until they end; an `xyPad` drives both channels from its one touch. `button` and `drumPad` accept several touches (on at the first down, off at the last up; MIDI_SPEC.md §8); on `keyboard` each touch owns a key (section 7.8). |
| UX-TOUCH-06 | On every pointer event the value change and its MIDI messages are produced synchronously before the next frame (ARCHITECTURE.md §8a); the touched state and new value are drawn on the next frame (REQ-PERF-004). Nothing waits for animation, a frame or MIDI. |
| UX-TOUCH-07 | The touched flag of a control's channels is set on touch-down and cleared on up or cancel; while set, incoming MIDI does not change those channels (K9, REQ-MAP-004). |
| UX-TOUCH-08 | The mouse is one pointer with its own pointer id, independent of touches (an iPad with a trackpad can use both at once). Apple Pencil is a touch. |
| UX-TOUCH-09 | Pointer hover has no effect on controls in Performance Mode; the cursor stays the default arrow. |
| UX-TOUCH-10 | Strip touches and surface touches are separate (UX-PERF-04). A page switch cancels touches on controls of the old page (UX-PERF-13). |

---

## 9. Connections, MIDI Monitor, Settings

Global panels open modally over the Library or Edit Mode. Connections is a sheet (DESIGN_SYSTEM.md §12.7): a rounded panel centred in the body of the safe screen frame over a scrim, title and a primary "Done" at its top; a tap on the scrim or Esc also closes it. Settings uses the dialog container; both are full screen on phones (V1). The Monitor panel is the window content minus a 16 pt margin on each side, at most 1200 × 900 pt, centred, because it needs width for its columns. Esc or the `close` button closes a panel.

### 9.1 Connections — `ConnectionsModel` (REQ-CONN-001, REQ-CONN-011 to REQ-CONN-017)

```
+--------------------------------------------------------------+
| Connections                                         [ Done ] |
|                                                              |
| THIS PROJECT · MIXER LIVE                                    |
| +----------------------------------------------------------+ |
| | Output   IAC Driver Bus 1                ● Connected   › | |
| |----------------------------------------------------------| |
| | Input    USB MIDI Interface (not conn.)  ○ Not connected › | |
| +----------------------------------------------------------+ |
| NETWORK (WI-FI OR CABLE)                                     |
| +----------------------------------------------------------+ |
| | Network session "iPad of Studio"                  [on ]  | |
| | ● Studio Mac                               [Disconnect]  | |
| | ○ Laptop                                      [Connect]  | |
| +----------------------------------------------------------+ |
| OTHER                                                        |
| +----------------------------------------------------------+ |
| | Bluetooth MIDI devices                                 › | |
| | Ports for other apps                         Available   | |
| +----------------------------------------------------------+ |
| USB devices appear in Output and Input as soon as they are   |
| plugged in.                                                  |
+--------------------------------------------------------------+
```

| Rule | Statement |
|---|---|
| UX-CONN-01 | **This project** (shown only when a project is open, titled with the project name): an Output row and an Input row for the project's default port (other declared ports stay in the file and are shown from V1, REQ-CONN-013). Each row shows the chosen endpoint (or "Not set"), its status and a chevron; a tap opens the endpoint picker of UX-CONN-02. |
| UX-CONN-02 | Endpoint menu items: "None", "All devices" (MIDI_SPEC.md §12.6), then every endpoint of that direction from `EndpointDirectory::list()` sorted by name; the app's own virtual destination (Input menu) and source (Output menu) appear as "MidiSurface (this app)" (MIDI_SPEC.md §12.2). A mapped endpoint that is missing stays listed first as "<name> (not connected)" and selected. Choosing an item writes the device settings immediately and applies the port map; one input and one output endpoint per port (REQ-CONN-014 is V1). |
| UX-CONN-03 | Status text at the end of each row (only when an endpoint is chosen): "Connected", "Not connected" (mapped, endpoint missing) or "Not set". The list and statuses update live on hot-plug (REQ-CONN-015) without closing menus that are not open. An activity dot between the status and the chevron lights in `color.state.success` for `motion.duration.activity` (held at least one display frame) after a message is sent on the Output row or received on the Input row, and is otherwise `color.text.tertiary`. |
| UX-CONN-04 | **Bluetooth MIDI**: shown when `BluetoothMidiUi::centralPairingAvailable()`; the row "Bluetooth MIDI devices" opens the system pairing dialogue (`openCentralPairing`); a paired device then appears as endpoints through hot-plug. |
| UX-CONN-05 | **Network session**: shown when `NetworkMidiSession::available()`; the switch calls `setEnabled` and writes `preferences.networkSessionEnabled`; while on, the session name, connected peers and discovered peers from `NetworkSessionState` are listed with Connect / Disconnect per peer (REQ-CONN-003). A failed connect raises `networkConnectFailed`. |
| UX-CONN-06 | **Virtual ports** (REQ-CONN-006): the app creates its virtual source and destination "MidiSurface" at start-up (MIDI_SPEC.md §12.2). The row "Ports for other apps" shows "Available" or "Unavailable" (the reason is raised once as `virtualPortsUnavailable`); when unavailable, "Create virtual ports" retries the creation. |
| UX-CONN-07 | **Bluetooth peripheral** (V1, iPadOS and iOS): shown when `BluetoothPeripheral::available()`; the button opens advertising (REQ-CONN-005). |
| UX-CONN-08 | Opened from the Library, the sheet shows Network and Other only, under the note "Open a project to assign its ports." |
| UX-CONN-10 | **Auto-connect and dead paths** (iPadOS, iOS; MIDI_SPEC.md §12.7): the remembered peer is reconnected without a tap; a peer whose connection is listed but whose path is dead is shown not connected, with Connect. |
| UX-CONN-11 | **Allow iPad to connect** (macOS only, shown when the platform offers the setting): a row "Let iPad connect to this Mac" in Network with the state "Allowed" (session on, anyone may connect) or the button "Allow"; the button enables the Mac's network session and sets "Who may connect" to anyone. Shown even when `NetworkMidiSession::available()` is false, because the Mac's setting is reachable through the network driver. |
| UX-CONN-09 | Only if gate G5 adopts its fallback (ARCHITECTURE.md §8e): a "Reconnect now" row under Other calls `Router::refresh()`. |

### 9.2 MIDI Monitor — `MonitorModel` (REQ-MAP-010)

```
+------------------------------------------------------------------------------+
| MIDI Monitor   [In|Out|Both] [Port v] [Type v] [Ch v] [Control v]            |
|                [Show real-time]               [Pause]  [Clear]           [x] |
|------------------------------------------------------------------------------|
| 12.345  OUT  Main  IAC Driver Bus 1     1  CC        7 = 100     B0 07 64    |
| 12.351  IN   Main  USB MIDI Interface   2  CC        7 = 90      B1 07 5A    |
| 12.402  OUT  Main  IAC Driver Bus 1    10  Note On   C1 (36) vel 127  99 24 7F |
|                                         [ Paused: 214 new · Jump to latest ] |
| 3 messages dropped                                                           |
+------------------------------------------------------------------------------+
```

| Rule | Statement |
|---|---|
| UX-MON-01 | Row content, row format, history length and the available filters are those of MIDI_SPEC.md §14; the panel adds the control name (from the entry's binding, else "—") after the endpoint column, because the monitor identifies controls by `name` (REQ-CFG-002). Rows flagged "not sent" or dropped show the flag text in `color.text.tertiary`. |
| UX-MON-02 | Filters are menus in the panel header (direction as a segmented control, default Both; the others default to All) plus the "Show real-time" toggle; changing a filter re-filters the kept history. |
| UX-MON-03 | When scrolled to the bottom, the list follows new entries, appended once per frame. Scrolling up stops following and shows "Paused: N new · Jump to latest"; jumping resumes following. |
| UX-MON-04 | Pause freezes the visible list while recording continues; Resume shows what arrived meanwhile. Clear empties the history. |
| UX-MON-05 | A non-zero drop counter shows "N messages dropped" below the list. |

### 9.3 Settings — `SettingsModel`

```
+------------------------------------------------------------+
| Settings                                               [x] |
|------------------------------------------------------------|
| DEFAULT MIDI ENDPOINTS (for projects not yet mapped here)  |
|   Input   [ IAC Driver Bus 1                        v ]    |
|   Output  [ IAC Driver Bus 1                        v ]    |
|------------------------------------------------------------|
| PERFORMANCE                                                |
|   [x] Haptic feedback              (iPhone only)           |
|   Repeat tempo   [ − ]  120 BPM  [ + ]                     |
|------------------------------------------------------------|
| ABOUT                                                      |
|   MidiSurface 1.0 (build 42) · project format 1            |
|   Open-source licences                              [ > ]  |
+------------------------------------------------------------+
```

| Rule | Statement |
|---|---|
| UX-SET-01 | Default endpoints edit `defaultEndpoints.input` and `.output` (DATA_MODEL.md §9.2) with the menus of UX-CONN-02 without "None": a `null` default is shown and stored as "All devices" (MIDI_SPEC.md §12.6); written immediately. |
| UX-SET-02 | About shows the app version, build and the project format version (`kCurrentSchemaVersion`); "Open-source licences" pushes a scrolling text page with the licence notices of bundled components. |
| UX-SET-03 | PERFORMANCE: "Haptic feedback" (`preferences.haptics`, default on) is shown only where `AppFacade::hapticsAvailable()` (iPhone; not on iPad or Mac). While on, a pointer event in Performance Mode plays the `Feel` the Engine returns: **press** (light) on a button, drum pad, key or pad note-on and on a glissando onto a new key; **toggle** (medium) on a toggle button, both directions; **step** (selection tick) on − / +, HOLD, RPT, a rate cell going down or sliding onto another rate (not at an octave limit), on a tap that unlatches a key, and on a continuous control that crosses or lands on its default inside (0, 1) or reaches 0 or 1 from inside (not while it stays at a stop). The wheel, repeat retriggers and inbound MIDI never play. "Repeat tempo" (`preferences.repeatTempo`, 20–300 BPM, default 120, holding − or + repeats) is the beat-repeat grid tempo when no MIDI clock arrives. Both are written immediately. |

### 9.4 Preference keys for DATA_MODEL.md §9.2

| Key | Type | Default | Meaning | Written | Rel. |
|---|---|---|---|---|---|
| `networkSessionEnabled` | boolean | `false` | The network session is enabled at launch and re-asserted on resume (ARCHITECTURE.md §8g). Ignored where `NetworkMidiSession::available()` is false. | UX-CONN-05 | MVP |

**Hosted (AUv3 plug-in, `UiDeps::hosted`).** No Input/Output defaults, no Connections sheet or capsule (the host routes MIDI; learn says "Waiting for MIDI…"), no Import, Export or Share, no page background image picker (document pickers in an appex are untested), zero platform insets, the monitor endpoint reads "Host". Settings adds "Library not shared with the app" when the plug-in has its own library. **Window:** the plug-in editor is resizable, default 960×600, minimum 480×320 (the views lay out at any size); the sizes AUM offers are recorded by DT-26. It opens in Performance with the session's project and in Library when the session has none. The repeat tempo stays in Settings (it is used while the host transport is stopped). Popups, menus and alerts take the editor's own look, never the process default. Keep-awake and haptics are off. The window has no safe area (zero insets); an editor that AUM hides does not draw, so frames and feedback run from the processor's 30 Hz timer.

---

## 10. Responsive and adaptive behaviour

### 10.1 Size classes

Classes are chosen from the current window width, re-evaluated on every resize and rotation. Owner: `EditorCanvasModel` (Edit Mode chrome), `PerformanceSurfaceModel` (surface fitting), `LibraryModel` (card grid).

| Class | Window width | Typical | Edit Mode chrome | Library | Performance |
|---|---|---|---|---|---|
| compact | < 600 pt | iPhone (V1), iPad Slide Over | V1: compact layout (UX-EDIT-01); MVP iPad: overlays (UX-EDIT-02) | one column | strip + surface |
| regular | 600–1079 pt | iPad portrait, small Mac windows | Docked side panels; opening the second side panel closes the first | grid | strip + surface |
| wide | ≥ 1080 pt | iPad landscape, Mac | Palette and inspector may both be docked | grid | strip + surface |

| Rule | Statement |
|---|---|
| UX-RESP-01 | Opening or closing a side panel, rotating or resizing keeps the editor zoom and the canvas point at the viewport centre; only the visible region changes. Fit is recomputed only when the user chooses Fit. |
| UX-RESP-02 | Both orientations are supported on iPad and iPhone in every state (REQ-LAYOUT-003); orientation is not locked. Touches active during a rotation are cancelled by the system and handled per UX-CTL-11. |
| UX-RESP-03 | macOS minimum window content size: 720 × 480 pt; windows are freely resizable above it. While the window is being resized the surface (Performance) and the canvas viewport (Edit) re-fit on every displayed frame (REQ-LAYOUT-006). |
| UX-RESP-04 | All chrome sits inside the safe screen frame (section 10.5); the canvas and surface never draw under the system's rounded corners, sensor housing or home indicator. |
| UX-RESP-05 | Chrome element sizes per platform come from DESIGN_SYSTEM.md §7.5 and §12 (touch 44 pt, macOS pointer chrome 28 pt). |

### 10.2 Fitting

| Rule | Statement |
|---|---|
| UX-RESP-06 | `contain`: uniform scale `min(sx, sy)`, centred (REQ-LAYOUT-004). `stretch`: `sx` and `sy` applied independently (REQ-LAYOUT-005); painters receive the resolved rects, so circles stay circles inside non-square frames. |
| UX-RESP-07 | Resolved control rects are rounded to the device pixel grid edge by edge, so static caches blit without scaling (DESIGN_SYSTEM.md R2). |
| UX-RESP-08 | When a project opens in Edit Mode and its performance scale on this screen is below 0.8 (contain scale, or the smaller axis scale for stretch), notice `smallPerformanceScale` is shown once per project open. |

### 10.3 Performance area

The Performance area is the safe area of the window below the Performance strip (`presentation::ScreenFrame::strip`, `::surface`). It is the viewport for Performance Mode fitting (UX-PERF-01), the reference for the editor's 100 % zoom (UX-CANVAS-01) and the default canvas size of a new project (UX-LIB-05).

### 10.4 Layout variant selection (K5)

| Rule | Statement |
|---|---|
| UX-RESP-09 | MVP: a project has one variant; it is always used. |
| UX-RESP-10 | V1 (REQ-LAYOUT-014, REQ-LAYOUT-015): Performance Mode shows the variant chosen by `layout::selectVariant` (DATA_MODEL.md §6.1) for the device class (iPhone phone, iPad tablet, Mac desktop) and the current orientation (landscape when width ≥ height), re-evaluated on rotation and window resize. A change of variant cancels active touches (UX-CTL-11). |
| UX-RESP-11 | V1 Edit Mode: the toolbar Variant menu lists all variants (the one matching this device marked "This device"), "New variant…" and "Delete variant" (disabled for the last one). The editor opens on the matching variant; switching variants is not an edit. |
| UX-RESP-12 | V1 New variant: dialog with Name, device classes and orientations to match; canvas defaults to this device's Performance area; placements of all pages are copied from the current variant scaled by the canvas ratio per axis, rounded, clamped to minimum sizes and bounds. One undo step. |
| UX-RESP-13 | V1: a control added in one variant gets a placement in every variant at the same relative position, scaled and clamped. "Remove from this variant" deletes only its placement in the edited variant; the control stays in the others. |

### 10.5 Safe screen frame

One pure function, `presentation::screenFrame(window size, platform insets, theme)`, places every screen's chrome; views read the platform safe-area insets (JUCE `Displays`) and call it again on every resize, rotation and window resize. Numbers are `component.chrome.*` tokens (DESIGN_SYSTEM.md §12.0).

| Rule | Statement |
|---|---|
| UX-RESP-14 | **Top bar.** Starts `space.2` below the larger of the top inset and `safeTopMin`; height `toolbarHeight`. It begins at least `barLeading` (96 pt) from the left edge, clear of the iPadOS window controls, and ends at least `barTrailing` from the right edge; with larger insets, `panelInset` inside them. |
| UX-RESP-15 | **Corners.** No interactive element lies in the `cornerZone` (72 pt) square of the top-left, bottom-left or bottom-right window corner (window controls, resize grip, rounded corners). The top-right corner may hold the end of the top bar, as the mockups do. |
| UX-RESP-16 | **Bottom row.** The editor's page tabs sit `space.3` above the larger of the bottom inset and `safeBottomMin`, between the bottom corner zones, never over the home indicator. Toasts stack above that row; banners sit centred under the top bar. |
| UX-RESP-17 | **Panels.** Floating panels (palette, inspector, sheets) keep `panelInset` from the safe edges and lie between the top bar and the bottom row. |

---

## 11. Feedback, status and errors — `NoticeModel`

`application` emits `UserNotice{severity, code, parameters}`; `NoticeModel` maps codes to the texts below and decides the presentation (ARCHITECTURE.md §11).

### 11.1 Toasts

| Rule | Statement |
|---|---|
| UX-NOTE-01 | Toasts follow DESIGN_SYSTEM.md §12.8 and appear in the Library and Edit Mode only. Visibility: `motion.duration.toast` (info 3000 ms, warning 5000 ms); error toasts stay until tapped or closed. |
| UX-NOTE-02 | At most three toasts are visible, newest at the bottom; a fourth removes the oldest non-error toast. A notice with the same code and parameters as a visible toast restarts that toast's timer instead of adding one. |
| UX-NOTE-03 | Device notices (fast track): when a device's endpoints appear, `deviceConnected`; when they disappear, `deviceDisconnected`. A device is identified by endpoint name, so its input and output give one notice; the app's own virtual ports give none, and nothing is raised for the list seen at start-up. In Performance Mode no toast is queued; the strip shows the same text for `motion.duration.toastInfo` instead of the short port text (UX-PERF-05). |

### 11.2 Banners

Banners sit centred under the top bar (UX-RESP-16), at most `toastMaxWidth` wide, `color.surface.overlay` with a state icon, text and at most two buttons; they stay until their condition ends or they are dismissed (dismissal lasts until the project is closed). Which notices are banners is in the catalogue (11.6).

| Rule | Statement |
|---|---|
| UX-NOTE-04 | `portUnmapped` and `portMissing` (REQ-CONN-017, RISK-14) are re-evaluated on every port status change and disappear when the port connects. |
| UX-NOTE-05 | `saveFailed` disappears after the next successful save. |
| UX-NOTE-06 | `projectWarnings` is raised when a project opens with warning issues (e.g. `W_PLACEMENT_BELOW_MINIMUM`); `settingsReset` at start-up when the settings file was replaced (DATA_MODEL.md §9.2). |

### 11.3 Validation errors

Import and open errors use the issue dialog (UX-LIB-13). Inspector field errors use UX-INSP-02. A command that `editing` rejects (its `Error`) changes nothing and raises `commandFailed`; the field or gesture returns to its previous state.

### 11.4 Disconnected state

Edit Mode: controls whose bindings use a logical port without a connected endpoint show the disconnected badge (DESIGN_SYSTEM.md §11.0); the toolbar connection indicator shows the aggregated state. Performance Mode: strip indicator only (UX-PERF-15).

### 11.5 Autosave indicator

Owner: `EditorCanvasModel`, from `AppFacade` save state (ARCHITECTURE.md §8c).

| Rule | Statement |
|---|---|
| UX-NOTE-09 | States: **Saved** (`check` icon in `color.state.success` + "Saved") when the document equals the last saved version; **Saving…** (text only, `color.text.tertiary`) from the first unsaved edit until the save completes; **Not saved** (`error` icon in `color.state.error` + "Not saved") after a failed save. |
| UX-NOTE-10 | Tapping "Not saved" (or Retry on `saveFailed`) retries the save immediately; the next edit also schedules a retry. A failed save keeps the document in memory; it is never discarded. |


### 11.6 Notice catalogue

`application` raises `UserNotice{severity, code, parameters}` with exactly these codes; `NoticeModel` maps each to its text and presentation. Toasts become strip text in Performance Mode (UX-PERF-05); dialogs and banners are never shown there.

| Code | Severity | Parameters | Text | Shown as |
|---|---|---|---|---|
| `projectDuplicated` | info | — | "Duplicated" | toast |
| `projectExported` | info | — | "Exported" | toast |
| `exportFailed` | error | reason | "Export failed: <reason>" | toast |
| `libraryUnreadable` | error | reason | "Your projects can't be read: <reason>" | Library banner, Retry |
| `importInvalid` | error | issues | "This file can't be imported" | issue dialog (UX-LIB-13) |
| `importWarnings` | warning | issues | "Imported with N warnings" | issue dialog |
| `openInvalid` | error | issues | "This project can't be opened" | issue dialog |
| `projectVersionNewer` | error | fileVersion, supportedVersion | "This project was made with a newer version of MidiSurface (format version N; this app reads up to version M). Update the app to open it." | dialog |
| `projectWarnings` | warning | issues | "Opened with N warnings." | Edit banner, Details (issue dialog), Dismiss |
| `noSpaceOnPage` | error | — | "Not enough space on this page" | toast |
| `bindingsPortReset` | info | count | "N bindings now use the default port" | toast |
| `commandFailed` | error | reason | "<reason>" (user text of the command's `Error`) | toast |
| `learnTimedOut` | info | — | "No MIDI received" | toast |
| `saveFailed` | error | reason | "Changes can't be saved: <reason>. They are kept while the app is open." | Edit banner, Retry |
| `settingsReset` | warning | — | "Device settings were reset because the file was damaged." | banner, Dismiss |
| `smallPerformanceScale` | warning | percent | "This surface is shown at N % on this screen; controls may be small to touch." | Edit banner, Dismiss |
| `portUnmapped` | warning | port, direction | "<port> has no MIDI <input/output> on this device." | Edit banner, Connections…, Dismiss |
| `portMissing` | warning | port, endpoint | "<port>: <endpoint> is not connected." | Edit banner, Connections…, Dismiss |
| `deviceConnected` | info | endpoint | "<endpoint> connected" | toast; strip text |
| `deviceDisconnected` | info | endpoint | "<endpoint> disconnected" | toast; strip text |
| `networkConnectFailed` | error | peer, reason | "Couldn't connect to <peer>: <reason>" | toast |
| `virtualPortsUnavailable` | warning | reason | "Virtual ports unavailable: <reason>" | toast |

---

## 12. Keyboard shortcuts and pointer behaviour

### 12.1 Shortcuts (macOS; iPad hardware keyboards use the same keys)

| Shortcut | Action | Where | Rel. | Rule |
|---|---|---|---|---|
| ⌘Z / ⇧⌘Z | Undo / Redo | Edit | MVP | UX-EDIT-24, -25 |
| ⌘C / ⌘X / ⌘V | Copy / Cut / Paste | Edit | MVP | UX-EDIT-10 to -12 |
| ⌘D | Duplicate | Edit | MVP | UX-EDIT-14 |
| ⌫, ⌦ | Delete selection | Edit | MVP | UX-EDIT-15 |
| ⌘A | Select all in scope | Edit | MVP | UX-SEL-07 |
| Tab / ⇧Tab | Next / previous control | Edit (selection), Performance (focus, V1) | MVP / V1 | UX-SEL-07, UX-CTL-12 |
| Esc | Cancel gesture or learn; select parent group; clear selection at page scope; close panel or dialog | Edit, panels | MVP | UX-SEL-02, UX-GEST-04 |
| Arrows / ⇧Arrows | Nudge 1 pt / grid step | Edit | MVP | UX-EDIT-07 |
| ⌘] / ⌘[ | Bring forward / Send backward | Edit | MVP | UX-EDIT-16 |
| ⌥⌘] / ⌥⌘[ | Bring to front / Send to back | Edit | MVP | UX-EDIT-17 |
| ⌘G / ⇧⌘G | Group / Ungroup | Edit | V1 | UX-EDIT-20, -21 |
| ⌥A ⌥D ⌥W ⌥S ⌥H ⌥V | Align left, right, top, bottom, horizontal centre, vertical centre | Edit | V1 | UX-EDIT-22 |
| ⌃⌥H / ⌃⌥V | Distribute horizontally / vertically | Edit | V1 | UX-EDIT-23 |
| ⌘+ / ⌘− / ⌘0 / ⌘1 | Zoom in / out / Fit / 100 % | Edit | MVP | UX-EDIT-26 |
| Space + drag | Pan | Edit | MVP | UX-CANVAS-07 |
| ⌘' | Snap on/off | Edit | MVP | UX-EDIT-28 |
| ⌘ (held while dragging) | Suspend snapping | Edit | MVP | UX-EDIT-29 |
| ⌘L | MIDI Learn for the selected control | Edit | MVP | UX-LEARN-01 |
| ⇧⌘N | New page | Edit | MVP | UX-PAGE-02 |
| ⌃Tab / ⌃⇧Tab | Next / previous page | Edit (MVP), Performance (V1) | MVP / V1 | UX-PAGE-01, UX-PERF-12 |
| ⌥⌘I / ⌥⌘P | Show/hide inspector / palette | Edit | MVP | 4.3 |
| ⌘E | Perform (Edit); hold 1000 ms to exit (Performance) | Edit, Performance | MVP | UX-APP-04, UX-PERF-08 |
| ⌘W | Close project, back to Library | Edit | MVP | UX-APP-06 |
| ⌘N / ⌘O | New project / Import | Library | MVP | UX-LIB-05, -09 |
| ⇧⌘E | Export project | Library (selected card), Edit | MVP | UX-LIB-14 |
| ⇧⌘K / ⌥⌘M / ⌘, | Connections / Monitor / Settings | Library, Edit | MVP | section 9 |
| Return | Commit field; insert focused palette tile | Edit | MVP | UX-INSP-01, UX-EDIT-04 |

Shortcuts that act on the canvas are inactive while a text field has focus (except Esc, ⌘Z and ⇧⌘Z, which then act on the field's text).

Pointer behaviour (macOS, iPadOS with a pointer): the hover outline (`color.editor.hover`) on an unselected control in scope in Edit Mode, right-click or ⌃-click opens the context menu of the item under the pointer (control, empty canvas, tab, card), cursors per UX-HIT-03, tooltips per section 4.3, no hover effects in Performance Mode (UX-TOUCH-09).

---

## 13. Accessibility

| Item | Rule | Rel. |
|---|---|---|
| Contrast | Text and value indications meet REQ-UX-004 through the tokens of DESIGN_SYSTEM.md §5.4 and §14.1; this document introduces no colour of its own. | MVP |
| Non-colour cues | Every state this document adds is distinguishable without hue: drop target (outline), below-minimum (icon badge), autosave (icon + text), connection (symbol shape), learn (dashed outline + text), errors (icon + message) (DESIGN_SYSTEM.md §14.2). | MVP |
| Screen reader, text scaling | Not specified here; `FUT` pending the owner's decision (DESIGN_SYSTEM.md §14.3, §14.4). | FUT |
| Disabled control state | Reserved and unused for surface controls (DESIGN_SYSTEM.md §11.0); disabled chrome (e.g. Undo with an empty history) uses the chrome disabled tokens. | — |

---

## 14. Release table

| Part | Release | Requirements |
|---|---|---|
| Library with import, export and issue dialog; autosave indicator | MVP | REQ-DATA-012, -014, -016 to -018, -023, -026 |
| Edit Mode on iPad and Mac: add, select, marquee, move, resize, snap, nudge, clipboard, delete, arrange, undo/redo, pages, drag into/out of groups | MVP | REQ-EDIT-001 to -007, -010, -011, -013, -014, -018, -019, REQ-CTRL-015, REQ-LAYOUT-007 to -009, -012 |
| Group/ungroup commands; align and distribute | V1 | REQ-EDIT-008, -009, -012 |
| Edit Mode compact layout (iPhone) | V1 | REQ-LAYOUT-002 |
| Inspector (MVP keys), binding editor, MIDI Learn, preview by mode switch | MVP | REQ-EDIT-015 to -017, -020, REQ-CFG-001 to -005, -009 to -014, -017 to -022, -025, REQ-MAP-001 |
| Inspector and binding V1 keys (style, font, icon, curve, steps, ports, relative, max rate, SysEx) | V1 | REQ-CFG-006 to -008, -015, -016, -023, -024, REQ-MAP-005, REQ-MAP-009 |
| Performance Mode: strip, scribble strip, exit hold, keep-awake, page tabs, multitouch | MVP | REQ-PERF-001 to -005, -007, -008, REQ-MAP-004 |
| Performance menu and project switching | V1 | REQ-PERF-006 |
| Controls knob, fader, button, xyPad, drumPad, label, group | MVP | REQ-CTRL-001, -003 to -008, -013, -015 |
| Controls encoder, keyboard, valueDisplay, led, meter, divider, pageSelector; keyboard operation of controls | V1 | REQ-CTRL-002, -009 to -012, -014, -016, REQ-LAYOUT-010 |
| Connections (one logical port, BLE central, network session, virtual ports), Monitor, Settings | MVP | REQ-CONN-001, -003, -004, -006, -011, -012, -015 to -017, REQ-MAP-010 |
| Several logical ports and endpoints; BLE peripheral | V1 | REQ-CONN-005, -013, -014 |
| Contain and stretch fitting, orientation, window resize | MVP | REQ-LAYOUT-003 to -006, -011, -013 |
| Several layout variants | V1 | REQ-LAYOUT-014, -015 |
| Responsive containers | FUT | REQ-LAYOUT-016 |
| Contrast and non-colour cues | MVP | REQ-UX-004 |
| Screen reader, text scaling | FUT | — (owner decision) |

## 15. Open questions for the owner

| # | Question | Proposal in this draft |
|---|---|---|
| UQ1 | The brief asks Performance Mode to make maximum use of the display area (REQ-PERF-001). Fully hiding the strip would either re-fit the surface under the fingers or cover controls, and would make page switching take two taps (REQ-PERF-005). Does a strip that stays in place and collapses to tabs, a status dot and the lock icon satisfy REQ-PERF-001? | Superseded by the owner-approved redesigns (2026-12-21): first a floating capsule, then (Night Desk part 2) a fixed top strip that stays in place and sheds text when narrow (UX-PERF-02, UX-PERF-03). |
| UQ2 | Is a 1000 ms hold on the "Hold to edit" control enough protection, or should it be longer (for example 2000 ms) or user-configurable? | 1000 ms, fixed (`motion.duration.holdConfirm`). |
| UQ3 | Should double-tap reset faders as it does knobs and XY pads? A stray double-tap on a fader would jump a volume to its default. | Per control, the checkbox `doubleTapReset`: off for a new fader (⌥-click only), on for knob and xyPad; the bipolar fader presets and the Live Set's Crossfader and Pitch carry it on, since their reset is the centre and cannot silence a channel (UX-CTL-08). |
| UQ4 | Should Performance Mode lock the screen orientation on iPad and iPhone to the orientation in which it was entered, so that a turned device does not re-fit the surface during a set? | No lock; both orientations work (REQ-LAYOUT-003). |