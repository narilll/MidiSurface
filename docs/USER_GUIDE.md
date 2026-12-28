# MidiSurface user guide

How to use MidiSurface. It is task-oriented and short; the exact rules and gestures are in [UI_UX_SPEC.md](UI_UX_SPEC.md), which wins if this guide and the spec ever disagree. Statements marked **(unverified)** could not be confirmed against the code or on a device while writing; screenshots are from the macOS debug build.

## 1. What it is and how to install it

MidiSurface is a standalone MIDI controller for iPadOS and macOS. You play ready-made surfaces (knobs, faders, buttons, keyboard, drum pads) or build your own in a visual editor, and it sends and receives MIDI in both directions. It needs no companion app, account or cloud.

- **iPad / iPhone:** install through AltStore or SideStore, see [README, "Install on iPhone/iPad (AltStore or SideStore)"](../README.md#install-on-iphoneipad-altstore-or-sidestore). In short: iOS/iPadOS 16 or later, turn on Developer Mode, add the source `https://github.com/narilll/MidiSurface/releases/latest/download/source.json` in AltStore and install MidiSurface; with a free Apple ID the app expires after 7 days and AltStore refreshes it while AltServer is on the same Wi-Fi. SideStore needs a computer only for its first install and refreshes on the device.
- **Developers (Xcode):** `cmake --preset ios-device` (or `macos-debug` for the Mac app) and build; see [TESTING.md](TESTING.md) §11 for the commands.

## 2. The project library

![Library](images/guide/library.png)

The library is the start screen: one row per project, newest edit first. Each row has **PLAY** (opens the project in performance mode), **EDIT** (opens it in the editor) and a "…" menu: Edit, Rename…, Duplicate, Export…, Delete… (right-click or long-press on a row opens the same menu). The top bar has the connection status (tap for [Connections](#4-connecting-midi)), a "…" menu (Monitor, Settings, Restore built-in projects), **IMPORT** and **+ NEW PROJECT**.

- **Built-in projects.** The first start installs three projects tagged BUILT-IN: **MIDI Mixer** (a 52-control surface following the MIDImix layout, channel 1), **Live Set** (3 pages for Bitwig / Ableton, channel 2, see [section 3](#3-playing)) and **Reason** (Perform, Mixer and Play pages for Reason, channel 2; it needs the Remote codec in [`integrations/reason`](../integrations/reason/README.md)). A built-in you delete is not installed again by itself.
- **Restore built-in projects:** header "…" menu. It adds a fresh copy of each built-in with the current content; it does not touch your existing projects and asks no confirmation.
- **New project** (⌘N) creates "Untitled" with one empty page and opens the editor. **Duplicate** makes "<name> copy" (a copy of a built-in becomes your own project). **Delete** asks for confirmation and cannot be undone. **Export…** writes a `.midisurface` file; **Import** (⌘O) reads `.midisurface` or `.json` files and offers Keep both / Replace if the project already exists.

## 3. Playing

Open a project with **PLAY**. The top strip shows page tabs (only when the project has two or more pages), the last-touched control (name, binding, value), the MIDI connection, a settings gear and two exit controls.

- **Pages:** tap a tab to switch. **Settings** (gear) is a plain tap.
- **Leave on purpose:** **HOLD TO EDIT** (to the editor) and **HOLD FOR PROJECTS** (back to the library) must be held for about a second (⌘E held does the same for the editor), so a performance cannot be left by accident.
- Several fingers work at once. Touching a control owns it until you lift; double-tap or ⌥-click resets a control that has a default value and double-tap reset switched on (for example the Live Set volume knobs and faders).

### Live Set template

Made for Bitwig Studio and Ableton Live; install the matching script first ([section 8](#8-daw-scripts)). All controls send on MIDI channel 2 and show the DAW's values back.

**Perform** page:

![Live Set, Perform](images/guide/live-set-perform.png)

| Group | Controls |
|---|---|
| Transport | Play, Stop, Rec, Overdub, Loop, Metronome, Tap, Tempo −, Tempo + (Rec, Overdub, Loop, Metronome are toggles) |
| Macros | Macro 1–8 knobs: the first eight parameters of the selected device |
| Launch | Scene 1–8 buttons (two rows of four) and a full-width **Stop clips** row below them |
| Navigate | ‹ Track / Track ›, ‹ Device / Device ›, ‹ Page / Page › (parameter page or device bank), Undo, Redo |
| Selected track | Volume, Pan, Send A, Send B of the track selected in the DAW |
| Scenes | Scene morph: eight lettered slots and a crossfader, see [section 6](#6-scenes-scene-morph) |
| Crossfader | The DAW's crossfader (A–B) |

**Tracks** page: tracks 1–8 as channel strips: Pan, Send A, Send B, Volume fader, Mute, Solo, Arm. The strips follow the DAW's first eight tracks (no bank scrolling in the template).

![Live Set, Tracks](images/guide/live-set-tracks.png)

**Play** page: see [section 7](#7-keyboard-drum-grid-and-arpeggiator). Also a horizontal **Pitch** fader (springs back to centre when released) and **Mod** (CC 1).

## 4. Connecting MIDI

![Connections](images/guide/connections.png)

Open **Connections** from the connection status in the top bar or with ⇧⌘K, in the library or the editor (not while playing: the strip's indicator is display-only). Inside a project it has:

- **This project**: an **Output** and an **Input** row. Tap one to pick an endpoint: "None", **All devices**, or a specific port. "All devices" uses every available port at once; a mapped port that is unplugged stays listed as "(not connected)" and reconnects when it returns. The dot lights when MIDI is sent or received.
- **Network (Wi-Fi or cable)**: the network MIDI session; switch it on and connect to a peer. On a Mac, "Let iPad connect to this Mac" (Allow) enables the Mac's side.
- **Other**: **Bluetooth MIDI devices** (system pairing) and **Ports for other apps**: the app creates virtual ports named "MidiSurface" that other apps on the same device can use (this is what the DAW scripts connect to).
- **USB** devices show up in Output / Input as soon as they are plugged in.

Opened from the library (no project), the sheet shows Network and Other only. Default endpoints for projects you have not mapped yet are in Settings. The **Monitor** (header "…" menu, ⌥⌘M) lists MIDI in and out with filters, for troubleshooting.

## 5. Editing

Tap **EDIT** on a row (or hold "HOLD TO EDIT" while playing).

![Edit mode with a control selected](images/guide/edit-inspector.png)

- **Add a control:** the palette on the left has Continuous (knob, fader, XY pad, scene morph…), Triggers (button, drum pad, drum grid), Notes (keyboard) and Layout (label, group). Tap a tile to add the control in the middle of the canvas, or drag it where you want it.
- **Select, move, resize:** tap a control (handles appear), drag to move, drag a handle to resize; positions snap to the grid (SNAP in the top bar). A small bar above the selection offers Duplicate, Learn and Delete. ⌘A selects all, Delete removes, ⌘C/⌘V/⌘D copy, paste, duplicate.
- **Inspector** (right): name, position and size, type properties (for the keyboard: low and high note and the arpeggiator settings), colour, and the **MIDI** bindings of the control: message type (CC, note, program change, pitch bend, channel pressure), channel, controller or note number, range, and direction (IN, OUT, IN+OUT).
- **MIDI Learn:** with a control selected, tap **LEARN** (or ⌘L), then move the knob or press the key on your hardware or in the DAW; the binding is filled in. Esc cancels.
- **Undo / Redo:** UNDO and REDO in the top bar, ⌘Z and ⇧⌘Z.
- **Pages:** the tabs under the canvas; "+" adds one, double-tap a tab to rename it, long-press or right-click for Delete page.
- **Units and curves:** a knob or fader sends 0–127 (or its note/velocity range) but can *display* any range: set Display range, Decimals and Unit (for example −inf…+6 dB, 0–100 %, or step labels) in the inspector. The Live Set uses dB for volume and sends. A value Curve (non-linear response) is not in this build.
- **Play** (top right, or ⌘E) switches to performance. Changes are saved automatically ("SAVED" under the project name).

Keyboard shortcuts are listed in UI_UX_SPEC.md §12.

## 6. Scenes (scene morph)

The **Scene morph** control stores snapshots of all control values and blends between two of them.

- Slots are lettered A, B, C… A dim slot holds a scene, a plain one is empty. A slot at the ends of the crossfader is marked **L** and **R**.
- **Tap an empty slot:** stores the current values of the whole project there and selects it. **Tap a stored slot:** recalls it (values jump and are sent to the DAW). **Tap the selected slot:** deselects it.
- **Select = edit.** While a slot is selected, every control you finish moving is saved into that scene automatically. Deselect (tap it again) before you play freely.
- **End pickers:** tap the cell at the left or right end of the crossfader and choose which scene is A and which is B. Choosing sends nothing.
- **Crossfader:** drag it to morph every control that is in both scenes. Held controls are left alone; buttons and notes are not part of a scene.
- **Clear:** long-press a stored slot and choose Clear.

Scenes are saved in the project. In the editor the slots are not interactive (the control is selected and moved like any other).

## 7. Keyboard, drum grid and arpeggiator

On the Live Set **Play** page:

![Live Set, Play](images/guide/live-set-play.png)

- **Keyboard:** touch to play, several fingers for chords, slide for a glissando. **− / +** shift an octave (the middle readout shows the lowest key). **HOLD** latches notes until you tap them again or switch HOLD off.
- **ARP** turns the arpeggiator on: held keys are played one at a time. The **…** button opens the arpeggiator panel: mode (Up, Down, Up-Dn, Played, Random), rate (1/32 … 1/4), octaves (1–4) and gate (10–100 %). The settings are saved in the project; ARP and HOLD themselves are not (off at project open).
- **Drum grid 4×4:** 16 pads (base note C1); **− / +** move the grid by 16 notes. **RPT** with a rate (1/32 … 1/4, incl. triplets) repeats held pads as a note repeat; holding a finger on a rate cell repeats temporarily even with RPT off. The repeat follows incoming MIDI clock, else the **Repeat tempo** from Settings.

## 8. DAW scripts

The Live Set template needs a script on the DAW side. Both read the same CC map on channel 2; the full tables are in the script READMEs.

- **Bitwig Studio:** [integrations/bitwig/README.md](../integrations/bitwig/README.md). Copy `MidiSurfaceLiveSet.control.js` to `~/Documents/Bitwig Studio/Controller Scripts/MidiSurface/`, add the controller (vendor MidiSurface) in Settings → Controllers, and point it at the "MidiSurface" virtual port. Not yet verified inside Bitwig (see its README).
- **Ableton Live:** [integrations/ableton/README.md](../integrations/ableton/README.md). Copy the `MidiSurfaceLiveSet` folder to `~/Music/Ableton/User Library/Remote Scripts/`, restart Live and select it under Link, Tempo & MIDI as Control Surface, with the MidiSurface port as Input and Output. On that input port turn **Track** on (so the Play page notes reach the armed track) and **Remote** on. **Unverified** on a real Live.

In Connections pick **"MidiSurface (this app)"** as Output and Input (the DAW sees that virtual port as "MidiSurface"), or use a network session / USB / Bluetooth route to the DAW's Mac.

The scripts' buttons (Play, Stop, Tap, Tempo, navigation, Undo/Redo, Stop clips, scenes) act on press only and have no light. **After "Restore built-in projects":** delete your old Live Set project. Its older faders and knobs (for example Returns, Master, Filter) now hit other actions of the scripts, so use the fresh copy only.

## 9. AUv3 plug-in and the shared library

On iPadOS the app is also an **AUv3 MIDI plug-in** that a host such as AUM loads; it comes with the app (it is the same install, including with AltStore). In the plug-in the host routes MIDI, so there is no Connections sheet and no Import / Export. Each plug-in instance has its own project. The editor window is resizable (default 960×600). Library sharing between the app and the plug-in works through an App Group; whether it works for an AltStore install is **unverified** (device test DT-26, DT-AltStore). If both are installed from different sources, delete one: two copies register the same plug-in twice.

## 10. Settings and licences

![Settings](images/guide/settings.png)

Open Settings from the library header "…" menu or with ⌘,.

- **Default MIDI endpoints:** the Input and Output used by projects that are not mapped yet ("All devices" by default).
- **Performance:** **Repeat tempo** (20–300 BPM) for the drum-grid repeat when no MIDI clock arrives; **Haptic feedback** appears on iPhone only.
- **About:** version and project format, and **Open-source licences**. MidiSurface's own code is Apache-2.0; the binary also contains JUCE under the JUCE 9 End User Licence Agreement ([LICENSING.md](LICENSING.md)).
