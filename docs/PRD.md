# MidiSurface — Product Requirements Document

**Purpose.** This document defines what MidiSurface must do. MidiSurface is a standalone, universal MIDI controller app: the user designs a virtual control surface in a WYSIWYG editor and then plays it, sending and receiving standard MIDI. The document gives every product, architecture and quality requirement a stable ID (`REQ-<AREA>-NNN`), a release (`MVP`, `V1`, `FUT`), a source in the owner's brief and a verification method. All other documents cite these IDs. It does not describe the design. Module names, JSON keys, class names and thread rules are defined in the documents listed below.

**Status:** Draft 1 — specification phase, no code yet.

**Related documents**
- ARCHITECTURE.md
- DATA_MODEL.md
- MIDI_SPEC.md
- UI_UX_SPEC.md
- DESIGN_SYSTEM.md
- PLATFORM_SUPPORT.md
- ROADMAP.md
- BACKLOG.md
- TESTING.md
- RISKS.md
- ../AGENTS.md
- ../README.md
- BRIEF.md

**Normative language.** "shall" is mandatory, "should" is recommended, "may" is optional.

---

## 2. Vision and positioning

MidiSurface lets a user build their own virtual MIDI control surface and use it to control any software or hardware that speaks standard MIDI (brief §1). The user decides the placement, size, appearance, behaviour and MIDI mapping of every control.

| Reference product | Relation stated in the brief |
|---|---|
| TouchOSC | Source of inspiration. |
| MIDI Designer Pro | Source of inspiration. |
| Knobbler | Source of inspiration. Unlike Knobbler, MidiSurface does not depend on a specific DAW and needs no companion desktop app. |

The intended advantages are a modern design, an intuitive visual editor, flexible configuration and a good responsive interface.

---

## 3. Users and use cases

The brief defines the product by use cases (§13), not by personas. All use cases share one constraint: the app shall not depend on any particular target software, as a product or technically.

| Use case (brief §13) | What it needs from the product |
|---|---|
| Controlling a DAW (Ableton Live, Logic Pro, Bitwig, REAPER, Cubase) | CC, notes and program change; feedback so the surface follows the DAW; a link to the computer over virtual ports (same Mac), network MIDI, IDAM or USB; MIDI Learn. |
| Controlling hardware synthesizers | USB or BLE connections; CC, 14-bit CC, NRPN/RPN and SysEx for deep parameters; per-control port selection when several synths are connected. |
| Controlling effects processors | Program change and CC; buttons with momentary, toggle and trigger behaviour. |
| Controlling mixing consoles | Faders and knobs with high resolution (14-bit CC, NRPN); feedback so the surface reflects the console state. |
| Controlling VJ software (e.g. Resolume) | Notes and CC; drum pads and XY pads; network MIDI to another computer. |
| Controlling lighting equipment | Many buttons and faders per page; several pages; notes and CC. |
| Controlling streaming software with MIDI support | Trigger and toggle buttons sending notes or CC; LED feedback of state. |
| Controlling any other device or program that supports standard MIDI | Standard MIDI 1.0 only, no target-specific code. |

---

## 4. Product principles

| Principle (brief §4) | What it concretely obliges |
|---|---|
| Standalone | Every function works without a bridge, plug-in or companion app on another computer. |
| Universal | No code, configuration or file content is specific to a particular DAW, device or vendor. |
| Offline-first | No function needs internet access, a server, a cloud service or a user account. |
| Cross-platform | Domain, application and presentation code is portable ISO C++20; platform code lives only in adapters. |
| Low latency | Touch-to-MIDI latency and frame time meet the thresholds of gates G2 and G3 (NFR area). |
| Multitouch | Several controls can be operated at the same time by separate touches. |
| WYSIWYG | Edit Mode and Performance Mode draw controls with the same code and give the same result. |
| Responsive | The surface makes good use of every supported screen size, orientation and window size. |
| Bidirectional | Every value-carrying control can both send MIDI and be updated by incoming MIDI. |
| Open format | Projects are documented, versioned UTF-8 JSON files validated by a published schema. |
| Extensible | New control types, MIDI message types, curves and transports are added by registration, without changes to existing modules. |

---

## 5. Glossary

All documents shall use these terms with these meanings.

| Term | Definition |
|---|---|
| Surface | The virtual control panel a user designs and plays. One surface is one project. |
| Project | The persistent document that holds one surface: metadata, pages, controls, bindings, layout variants, visual settings, presets and logical port declarations. Stored as one JSON file. It does not hold runtime state or the mapping of logical ports to endpoints. |
| Page | A named subdivision of a surface, shown one at a time and presented as a tab. Each page stores its own placements for every layout variant. |
| Control | One element on a page. It consists of identity (ID, control type, name, type-specific properties, style) and bindings. Its position is not part of the control; it is a placement. |
| Control type | The kind of a control (e.g. knob, fader, XY pad). A control type is registered in a registry and declares its value channels, applicable properties and behaviours. Vertical and horizontal faders are one type with an orientation; button and toggle switch are one type with a behaviour mode. |
| Value channel | One independent value of a control, held internally as a normalised number from 0 to 1 (a knob has one, an XY pad two). A MIDI keyboard produces note events instead of a channel value. The display range belongs to the control; the MIDI range belongs to the binding. |
| Binding | The link between one value channel and one MIDI message definition: message type, MIDI channel, number, MIDI value range and logical port. One value channel may have several bindings. |
| Logical port | A named port declared in the project (e.g. `main`) and referenced by bindings. A project never names a physical device. |
| Device settings | Settings stored on one device, outside any project, that map each logical port to endpoints on that device. |
| Endpoint | A concrete MIDI source or destination offered by the operating system, identified by a system identifier and a name. |
| Transport | The carrier an endpoint uses: USB, network (RTP-MIDI), Bluetooth Low Energy, virtual port or IDAM. |
| Layout variant | A named canvas with its own size in logical points, declared once per project; every page stores its placements for it. MVP has one variant per project; V1 adds variants for phone, tablet and desktop that share controls and bindings. |
| Placement | The position and size of one control inside one layout variant. |
| Preset | A named snapshot of control values stored inside the project (V1). |
| Runtime state | Everything that changes while playing and is not configuration: current values of value channels, connection status, current page. Current values are persisted in a separate state file, never in the project file. |
| Edit Mode | The mode in which the user creates and configures the surface. |
| Performance Mode | The mode in which the user plays the surface. The layout is locked and the surface fills the screen. |
| Feedback | Incoming MIDI that matches a binding and updates the bound value channel. A value received this way is never sent back through the same binding, and it does not override a control while that control is being touched. |
| Gate (G1–G7) | A measurable pass/fail check run in Stage 0 that confirms an architectural assumption. Each gate has a predefined fallback. G1 build, G2 rendering performance, G3 touch-to-MIDI latency, G4 transports, G5 reconnection and resume, G6 free Apple account limits, G7 feedback without loops. |
| Proof of concept (Stage 0) | The first stage of development. It runs gates G1–G7 before the editor is built. See ROADMAP.md and TESTING.md. |
| MVP | The first usable release on macOS and iPadOS (section 6). |
| V1 | The first production release; adds iPhone and completes the brief's feature set (section 6). |
| Future (FUT) | Items deliberately deferred beyond V1 (section 6). |

---

## 6. Release definitions

Stage 0 (proof of concept) comes before MVP. It is defined by gates G1–G7, not by requirements in this document. Its entry and exit criteria are in ROADMAP.md and its measurement procedures in TESTING.md. A gate that fails triggers its predefined fallback; the fallback is recorded in ARCHITECTURE.md before MVP work starts (REQ-DEV-012, REQ-DEV-013).

| Release | Goal | Platforms | Scope (K11) | Done means |
|---|---|---|---|---|
| MVP | A usable controller for the owner's own setup. | macOS, iPadOS | Controls: knob, fader (vertical and horizontal), button (momentary, toggle, trigger), XY pad, drum pad, label, group, pages. Editor: add, move, resize, grid, multi-select, copy, undo/redo, inspector, binding editor. MIDI: 7-bit CC, notes, program change, pitch bend, channel pressure, feedback, several messages per control, MIDI Learn, simple monitor. Transports: USB, virtual ports, network session, BLE central. Storage: project library, autosave, import and export. | Every requirement tagged `MVP` passes its verification. NFR-001 to NFR-006 are measured on the owner's iPad and Mac. Coverage thresholds (REQ-QUAL-002, REQ-QUAL-003) hold. Device scenarios are recorded with the owner's USB MIDI device and a Mac counterpart. BLE is verified against a Mac because no BLE MIDI hardware is available. |
| V1 | The first production release, ready for App Store submission. | macOS, iPadOS, iOS (iPhone) | Adds: encoder, keyboard, value display, LED, meter, divider, page selector; align and distribute; grouping; 14-bit CC, NRPN/RPN, SysEx, polyphonic aftertouch, real-time messages; relative modes; rate limiting; several logical ports; presets; adaptive layout variants; custom themes; BLE peripheral; App Store preparation. | Every requirement tagged `MVP` or `V1` passes its verification. Device scenarios and NFR measurements are repeated on the owner's iPhone. A signed build is ready for App Store submission (REQ-DEV-009). |
| FUT | Deferred items, scheduled only by the owner. | Windows, Android | Windows, Android, MIDI 2.0, responsive containers, OSC. | No release criteria yet. When the owner schedules an item, ROADMAP.md gets a stage with its own exit criteria. |

---

## 7. Requirements

### 7.1 PLAT — Platforms

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-PLAT-001 | The app shall run on iPadOS. | MVP | §2, §15 | device |
| REQ-PLAT-002 | The app shall run on macOS. | MVP | §2, §15 | device |
| REQ-PLAT-003 | The app shall run on iOS (iPhone). | V1 | §2, §15 | device |
| REQ-PLAT-004 | The app shall run on Windows. | FUT | §2 | device |
| REQ-PLAT-005 | The app shall run on Android. | FUT | §2 | device |
| REQ-PLAT-006 | The app shall support iPadOS 16, iOS 16 and macOS 12 as minimum OS versions. Stage 0 measurements may raise these values; the final values are recorded in PLATFORM_SUPPORT.md. | MVP | derived (K12) | inspection + gate G2 |
| REQ-PLAT-007 | The app shall provide all of its functions without any bridge, plug-in or companion app running on another computer. | MVP | §4, §8 | inspection + device |
| REQ-PLAT-008 | The app shall provide all of its functions without an internet connection, server backend, cloud service, user account or registration. | MVP | §4 | inspection + device |
| REQ-PLAT-009 | On iPadOS the app shall also be installable as an AUv3 MIDI-processor plug-in that a host such as AUM loads; the plug-in shows the app's UI (Library, Edit, Performance) as its window, and every instance has its own project, router and engine. | V1 | owner (AUv3 design, ADR-21) | device (DT-26) |
| REQ-PLAT-010 | The AUv3 plug-in shall send the app's MIDI out to the host's MIDI bus and take the host's MIDI in as the app's input, so feedback from the host updates the controls; there is no MIDI thru, and the Input/Output, Connections and Import/Export functions are not offered inside the plug-in. | V1 | owner (AUv3 design) | integration + device (DT-26) |
| REQ-PLAT-011 | While the host transport plays, the AUv3 plug-in shall drive beat repeat from the host tempo and position as synthesised MIDI clock (start, then 24 ticks per beat). | V1 | owner (AUv3 design) | integration + device (DT-26) |
| REQ-PLAT-012 | Each AUv3 instance shall store its project and page in the host session and restore them on reload, and the plug-in's project library shall be kept in step with the app's library without losing a saved version. | V1 | owner (AUv3 design) | integration + device (DT-26) |

### 7.2 EDIT — Edit Mode

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-EDIT-001 | The app shall let the user add a control of any control type available in the current release to the current page. | MVP | §5 | unit + device |
| REQ-EDIT-002 | The app shall let the user add a control by dragging it from the control palette onto the canvas. | MVP | §5 | unit + device |
| REQ-EDIT-003 | The app shall let the user move the selected controls by dragging. | MVP | §5 | unit + device |
| REQ-EDIT-004 | The app shall let the user resize a selected control by dragging its handles. | MVP | §5 | unit + device |
| REQ-EDIT-005 | The app shall provide a grid whose spacing the user can set per project. | MVP | §5 | unit |
| REQ-EDIT-006 | The app shall snap positions and sizes to the grid while moving and resizing, and the user shall be able to switch snapping on and off. | MVP | §5 | unit |
| REQ-EDIT-007 | The app shall let the user select several controls at once, both by adding single controls to the selection and by a rectangular marquee. | MVP | §5 | unit + device |
| REQ-EDIT-008 | The app shall align the selected controls by left, right, top or bottom edge, or by horizontal or vertical centre. | V1 | §5 | unit |
| REQ-EDIT-009 | The app shall distribute three or more selected controls with equal spacing horizontally or vertically. | V1 | §5 | unit |
| REQ-EDIT-010 | The app shall copy the selected controls, including their bindings, and paste them on the same page, another page or another project. | MVP | §5 | unit |
| REQ-EDIT-011 | The app shall duplicate the selected controls in one action. | MVP | §5 | unit |
| REQ-EDIT-012 | The app shall wrap the selected controls into a new group with one command, and ungroup a group back into its members. | V1 | §5 | unit |
| REQ-EDIT-013 | The app shall delete the selected controls. | MVP | §5 | unit |
| REQ-EDIT-014 | The app shall undo and redo every operation that changes the project, keeping at least 100 steps per editing session. | MVP | §5 | unit |
| REQ-EDIT-015 | The app shall show an inspector that displays and edits the properties of the current selection. | MVP | §5 | unit + device |
| REQ-EDIT-016 | The inspector shall edit the visual properties of a control (REQ-CFG-005 to REQ-CFG-008, as available in the release). | MVP | §5 | unit |
| REQ-EDIT-017 | The app shall provide a binding editor that adds, edits and removes the bindings of the selected control. | MVP | §5 | unit + device |
| REQ-EDIT-018 | The app shall let the user create, rename, reorder and delete pages. | MVP | §5 | unit |
| REQ-EDIT-019 | The app shall present the pages of a project as named tabs in both Edit Mode and Performance Mode. | MVP | §5 | golden + device |
| REQ-EDIT-020 | The app shall switch between Edit Mode and Performance Mode in one action and draw the surface identically in both (preview). | MVP | §4, §5 | golden + device |

### 7.3 PERF — Performance Mode

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-PERF-001 | In Performance Mode the app shall show only the surface and page navigation, using the full display area available to the app. | MVP | §5, §10 | golden + device |
| REQ-PERF-002 | In Performance Mode the app shall not allow any change to placements, control configuration or bindings. | MVP | §5 | unit |
| REQ-PERF-003 | The app shall let the user operate at least five controls at the same time, each by its own touch, with each touch affecting only its own control. | MVP | §4, §5, §16 | unit + device + gate G2 |
| REQ-PERF-004 | The app shall show the touched state and the new value of an operated control in the next displayed frame. | MVP | §5 | unit + device |
| REQ-PERF-005 | The app shall switch to another page with a single tap in Performance Mode. | MVP | §5 | unit + device |
| REQ-PERF-006 | The app shall switch to another project from Performance Mode without entering Edit Mode. | V1 | §5 | unit + device |
| REQ-PERF-007 | The app shall require a deliberate exit gesture, defined in UI_UX_SPEC.md, to leave Performance Mode, so that a single accidental touch cannot leave it. | MVP | §5 | unit + device |
| REQ-PERF-008 | In Performance Mode the app shall keep the display awake, so that the system idle timer cannot dim or lock the screen while the surface is shown. | MVP | §5, derived (live use) | unit + device |

### 7.4 CTRL — Control types

The plan implements vertical and horizontal fader as one control type with an orientation, and button and toggle switch as one control type with a behaviour mode. Each brief bullet still has its own requirement.

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-CTRL-001 | The app shall provide a rotary knob control with end stops. | MVP | §6 | unit + golden |
| REQ-CTRL-002 | The app shall provide an endless encoder control without end stops. | V1 | §6 | unit + golden |
| REQ-CTRL-003 | The app shall provide a vertical fader, as the fader type with vertical orientation. | MVP | §6 | unit + golden |
| REQ-CTRL-004 | The app shall provide a horizontal fader, as the fader type with horizontal orientation. | MVP | §6 | unit + golden |
| REQ-CTRL-005 | The app shall provide a button control. | MVP | §6 | unit + golden |
| REQ-CTRL-006 | The app shall provide a toggle switch, as the button type in toggle behaviour. | MVP | §6 | unit + golden |
| REQ-CTRL-007 | The app shall provide an XY pad control with two value channels. | MVP | §6 | unit + golden |
| REQ-CTRL-008 | The app shall provide a drum pad control that sends a note on touch and releases it on lift. | MVP | §6 | unit + golden |
| REQ-CTRL-009 | The app shall provide a playable MIDI keyboard control with a configurable note range, on which several keys can be held at once. | V1 | §6 | unit + golden + device |
| REQ-CTRL-010 | The app shall provide a value display that shows as text the value received through its bindings; it does not respond to touch. | V1 | §6 | unit + golden |
| REQ-CTRL-011 | The app shall provide an LED indicator that shows the value received through its bindings as a light state; it does not respond to touch. | V1 | §6 | unit + golden |
| REQ-CTRL-012 | The app shall provide a meter that shows the value received through its bindings as a level; it does not respond to touch. | V1 | §6 | unit + golden |
| REQ-CTRL-013 | The app shall provide a static text label. | MVP | §6 | unit + golden |
| REQ-CTRL-014 | The app shall provide a divider, a visual separator line without a value. | V1 | §6 | unit + golden |
| REQ-CTRL-015 | The app shall provide a group/container control that holds other controls; moving or deleting the group moves or deletes its members. | MVP | §6 | unit + golden |
| REQ-CTRL-016 | The app shall provide a page/tab selector control that switches pages when operated. | V1 | §6 | unit + golden |
| REQ-CTRL-017 | Each control type shall declare its value channels; each channel holds a normalised value from 0 to 1, except the MIDI keyboard, which produces note events. | MVP | §6, derived (K6) | unit |

### 7.5 CFG — Per-control configuration

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-CFG-001 | The app shall offer for each control type only the properties that apply to it; the applicability matrix is defined in DATA_MODEL.md. | MVP | §6 | unit |
| REQ-CFG-002 | The user shall be able to set a control's name, used to identify it in the editor and the MIDI monitor. | MVP | §6 | unit |
| REQ-CFG-003 | The user shall be able to set a control's label, the caption drawn on the surface. | MVP | §6 | unit + golden |
| REQ-CFG-004 | The user shall be able to set a control's position and size as numbers. | MVP | §6 | unit |
| REQ-CFG-005 | The user shall be able to set a control's colour. | MVP | §6, §10 | unit + golden |
| REQ-CFG-006 | The user shall be able to choose a control's visual style from the styles the theme provides. | V1 | §6 | unit + golden |
| REQ-CFG-007 | The user shall be able to set a control's font from the fonts the design system provides (text size and weight of a label are covered by REQ-CFG-025). | V1 | §6 | unit + golden |
| REQ-CFG-008 | The user shall be able to set a control's icon from the icon set the design system provides. | V1 | §6 | unit + golden |
| REQ-CFG-009 | The user shall be able to show or hide the current value on a control. | MVP | §6 | unit + golden |
| REQ-CFG-010 | The user shall be able to set the minimum and maximum of a control's displayed value. | MVP | §6 | unit |
| REQ-CFG-011 | The user shall be able to set a control's default value, used when no saved runtime state exists. | MVP | §6 | unit |
| REQ-CFG-012 | The user shall be able to set a control's sensitivity, the gesture distance that covers the full value range. | MVP | §6 | unit |
| REQ-CFG-013 | The user shall be able to invert a control's value. | MVP | §6 | unit |
| REQ-CFG-014 | The app shall map control movement to value linearly by default. | MVP | §6 | unit |
| REQ-CFG-015 | The user shall be able to choose a non-linear value curve from the set defined in DATA_MODEL.md. | V1 | §6 | unit |
| REQ-CFG-016 | The user shall be able to quantise a control's value to a set number of steps. | V1 | §6 | unit |
| REQ-CFG-017 | The user shall be able to set a control to absolute touch mode, in which the value jumps to the touched position. | MVP | §6 | unit |
| REQ-CFG-018 | The user shall be able to set a control to relative touch mode, in which a drag changes the value from its current state without a jump. | MVP | §6 | unit |
| REQ-CFG-019 | The user shall be able to set a button to momentary behaviour (on while touched). | MVP | §6 | unit |
| REQ-CFG-020 | The user shall be able to set a button to toggle behaviour (each press flips the state). | MVP | §6 | unit |
| REQ-CFG-021 | The user shall be able to set a button to trigger behaviour (each press sends one on value, the off value follows automatically). | MVP | §6 | unit |
| REQ-CFG-022 | Every value channel shall accept zero or more bindings. | MVP | §6 | unit |
| REQ-CFG-023 | The user shall be able to set the input logical port of each binding. | V1 | §6, §8 | unit |
| REQ-CFG-024 | The user shall be able to set the output logical port of each binding. | V1 | §6, §8 | unit |
| REQ-CFG-025 | The user shall be able to set the text size, weight and alignment of a label. | MVP | §6 | unit + golden |

### 7.6 MIDI — MIDI message types

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-MIDI-001 | The app shall use MIDI 1.0 as its default protocol. | MVP | §7 | unit + inspection |
| REQ-MIDI-002 | The app shall send and receive 7-bit Control Change on any channel 1–16 and controller 0–127. | MVP | §7 | unit + integration |
| REQ-MIDI-003 | The app shall send and receive 14-bit Control Change as an MSB/LSB controller pair. | V1 | §7 | unit + integration |
| REQ-MIDI-004 | The app shall send and receive Note On and Note Off with velocity. | MVP | §7 | unit + integration |
| REQ-MIDI-005 | The app shall send and receive Program Change. | MVP | §7 | unit + integration |
| REQ-MIDI-006 | The app shall send and receive Pitch Bend at full 14-bit resolution. | MVP | §7 | unit + integration |
| REQ-MIDI-007 | The app shall send and receive Channel Pressure. | MVP | §7 | unit + integration |
| REQ-MIDI-008 | The app shall send and receive Polyphonic Aftertouch. | V1 | §7 | unit + integration |
| REQ-MIDI-009 | The app shall send and receive NRPN with 14-bit parameter numbers. | V1 | §7 | unit + integration |
| REQ-MIDI-010 | The app shall send and receive RPN. | V1 | §7 | unit + integration |
| REQ-MIDI-011 | The app shall send user-defined System Exclusive messages from a control. | V1 | §7 | unit + integration |
| REQ-MIDI-012 | The app shall receive System Exclusive messages and show them in the MIDI monitor. | V1 | §7 | unit + integration |
| REQ-MIDI-013 | The app shall send the System Real-Time messages Start, Continue and Stop from a control. | V1 | §7 | unit + integration |
| REQ-MIDI-014 | The app shall work with any device or software that implements standard MIDI 1.0, without target-specific code or configuration beyond bindings. | MVP | §4, §13 | inspection + device |
| REQ-MIDI-015 | The app shall send and receive MIDI 2.0 (Universal MIDI Packet) messages. | FUT | §7 | unit + integration |

### 7.7 MAP — Mapping and advanced MIDI functions

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-MAP-001 | In Edit Mode the app shall offer MIDI Learn: the next matching incoming message sets the message type, channel and number of the selected binding. | MVP | §7 | unit + device |
| REQ-MAP-002 | An incoming message that matches a binding's message type, channel, number and logical port shall update the bound value channel, in both modes. | MVP | §5, §7 | unit + integration + gate G7 |
| REQ-MAP-003 | A value received through a binding shall never be sent back out through the same binding. | MVP | §7, derived (K9) | unit + gate G7 |
| REQ-MAP-004 | While a control is touched, incoming messages shall not change the values of its value channels. | MVP | §7, derived (K9) | unit + gate G7 |
| REQ-MAP-005 | The app shall send and receive relative values in the encoder encodings listed in MIDI_SPEC.md. | V1 | §6, §7 | unit |
| REQ-MAP-006 | A single change of a value channel shall send one message per binding of that channel, so one control can send several messages. | MVP | §7 | unit |
| REQ-MAP-007 | Each binding shall map the normalised value onto its own MIDI minimum and maximum, independent of the control's display range. | MVP | §7, derived (K6) | unit |
| REQ-MAP-008 | The app shall not send a message on a binding when its quantised MIDI value equals the last value sent on that binding. | MVP | §7, derived (K8) | unit |
| REQ-MAP-009 | The app shall limit the outgoing message rate per binding to a configurable maximum and send the latest value at the end of each interval. | V1 | §7 | unit |
| REQ-MAP-010 | The app shall provide a MIDI monitor listing incoming and outgoing messages with time, direction, logical port, endpoint, decoded type, channel and data. | MVP | §7, §12 | unit + device |

### 7.8 CONN — Connectivity

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-CONN-001 | The app shall list every MIDI input and output endpoint the operating system offers, across all transports. | MVP | §8, §16 | integration + device |
| REQ-CONN-002 | The app shall send and receive over USB MIDI with class-compliant devices. | MVP | §8, §16 | device + gate G4 |
| REQ-CONN-003 | The app shall send and receive over network MIDI (RTP-MIDI) through Wi-Fi or Ethernet, and on iPadOS/iOS shall let the user join and start network sessions from within the app. | MVP | §8, §16 | device + gate G4 |
| REQ-CONN-004 | The app shall discover and connect to Bluetooth LE MIDI peripherals (central role). | MVP | §8, §16 | device + gate G4 |
| REQ-CONN-005 | On iPadOS and iOS the app shall offer itself as a Bluetooth LE MIDI peripheral. | V1 | §8 | device + gate G4 |
| REQ-CONN-006 | The app shall publish a virtual MIDI source and destination that other apps on the same device can use. | MVP | §8, §16 | integration + device + gate G4 |
| REQ-CONN-007 | The app shall send and receive over IDAM between an iPad or iPhone and a Mac where the OS supports it. | MVP | §8 | device + gate G4 |
| REQ-CONN-008 | The app shall use native platform MIDI APIs for every transport function that JUCE does not provide on a platform. | MVP | §3, §8 | inspection + device |
| REQ-CONN-009 | A transport that fails gate G4 on a platform shall be listed as limited in PLATFORM_SUPPORT.md before the release ships. | MVP | §8, derived (G4) | inspection |
| REQ-CONN-010 | The app shall use only operating-system MIDI services; it may require system settings, drivers or an existing network MIDI service, but no bridge of its own. | MVP | §4, §8 | inspection |
| REQ-CONN-011 | The user shall be able to select the input endpoint and the output endpoint for each logical port of the project. | MVP | §8 | unit + device |
| REQ-CONN-012 | The mapping of logical ports to endpoints shall be stored in device settings, not in the project file. | MVP | §8, §11, derived (K4) | unit |
| REQ-CONN-013 | A project shall be able to declare several logical ports, each mapped to its own endpoints. | V1 | §7, §8 | unit + integration |
| REQ-CONN-014 | The app shall send to and receive from several endpoints at the same time. | V1 | §7 | integration + device |
| REQ-CONN-015 | The app shall detect endpoints appearing and disappearing and update the endpoint list without a restart. | MVP | §7, §16 | integration + device |
| REQ-CONN-016 | When an endpoint reappears, the app shall reconnect it to its logical port automatically, matching first by system identifier and then by name. | MVP | §7, derived (K4) | unit + device + gate G5 |
| REQ-CONN-017 | The app shall show every logical port that is unmapped or whose endpoint is missing, and let the user select an endpoint for it. | MVP | §7, §8 | unit + device |

### 7.9 LAYOUT — Layout, input methods and sizes

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-LAYOUT-001 | The app shall provide every function of the release on iPad and Mac. | MVP | §9 | device |
| REQ-LAYOUT-002 | The app shall provide every function of the release on iPhone. | V1 | §9 | device |
| REQ-LAYOUT-003 | The app shall work in portrait and landscape orientation on iPad and iPhone. | MVP | §9 | golden + device |
| REQ-LAYOUT-004 | The app shall fit a layout variant into the available area preserving its proportions (contain mode). | MVP | §9, derived (K5) | unit + golden |
| REQ-LAYOUT-005 | The app shall fit a layout variant into the available area scaling each axis independently (stretch mode). | MVP | §9, derived (K5) | unit + golden |
| REQ-LAYOUT-006 | On desktop the app shall re-fit the surface while the window is being resized. | MVP | §9 | unit + device |
| REQ-LAYOUT-007 | On iPadOS and iOS every control and every editor function shall be operable by touch. | MVP | §9 | device |
| REQ-LAYOUT-008 | On macOS every control and every editor function shall be operable by mouse or trackpad. | MVP | §9 | device |
| REQ-LAYOUT-009 | The app shall offer keyboard shortcuts for undo, redo, copy, paste, duplicate, delete and select all in Edit Mode. | MVP | §9 | unit + device |
| REQ-LAYOUT-010 | The app shall let the user focus and adjust controls with the keyboard in Performance Mode. | V1 | §9 | unit + device |
| REQ-LAYOUT-011 | The app shall draw at the native pixel density of High-DPI and Retina displays. | MVP | §9 | golden |
| REQ-LAYOUT-012 | The editor shall not allow a touch-operable control smaller than the minimum touch target defined in DESIGN_SYSTEM.md. | MVP | §9, §10 | unit |
| REQ-LAYOUT-013 | Each page shall have a layout variant with a canvas in logical points, whose placements are kept exactly apart from scaling (fixed layout). | MVP | §9, derived (K5) | unit + golden |
| REQ-LAYOUT-014 | A page shall be able to have separate layout variants for phone, tablet and desktop that share the same controls and bindings (adaptive layout). | V1 | §9, derived (K5) | unit |
| REQ-LAYOUT-015 | The app shall show the layout variant that matches the current device class. | V1 | §9 | unit + device |
| REQ-LAYOUT-016 | The app shall provide containers that arrange their controls automatically to fit the available area (responsive layout). | FUT | §9, derived (K5) | unit + golden |

### 7.10 UX — Design and UX qualities

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-UX-001 | The visual style shall follow DESIGN_SYSTEM.md, which models professional music hardware and software rather than form-based apps. | MVP | §10 | inspection |
| REQ-UX-002 | Each screen shall show only the elements its current task needs; secondary settings shall be reachable through the inspector or a settings screen. | MVP | §10 | inspection |
| REQ-UX-003 | The app shall use a dark theme as its default on every screen. | MVP | §10 | golden |
| REQ-UX-004 | Text shall have a contrast ratio of at least 4.5:1, and value indications at least 3:1, against their background in the default theme. | MVP | §10 | unit |
| REQ-UX-005 | All colours, typography, spacing and motion used by the UI shall come from design tokens defined in DESIGN_SYSTEM.md. | MVP | §10, §12 | inspection + unit |
| REQ-UX-006 | Animations shall use the motion tokens of DESIGN_SYSTEM.md and shall never delay sending MIDI. | MVP | §10 | unit + inspection |
| REQ-UX-007 | Every value-carrying control shall show its current value graphically in every visual state. | MVP | §10 | golden |
| REQ-UX-008 | The user shall be able to create a visual theme that overrides design tokens and apply it to a project. | V1 | §10 | unit + golden |

### 7.11 DATA — Projects and storage

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-DATA-001 | Each surface shall be stored as its own project, one project per file. | MVP | §11 | unit |
| REQ-DATA-002 | A project shall contain metadata, including its name and schema version. | MVP | §11 | unit |
| REQ-DATA-003 | A project shall contain its pages. | MVP | §11 | unit |
| REQ-DATA-004 | A project shall contain its groups. | MVP | §11 | unit |
| REQ-DATA-005 | A project shall contain its controls. | MVP | §11 | unit |
| REQ-DATA-006 | A project shall contain its layout variants and placements. | MVP | §11 | unit |
| REQ-DATA-007 | A project shall contain its bindings. | MVP | §11 | unit |
| REQ-DATA-008 | A project shall contain its visual settings. | MVP | §11 | unit |
| REQ-DATA-009 | The user shall be able to store the current control values as a named preset in the project, and rename and delete presets. (Fast track: selecting an empty slot of a sceneMorph control stores, the selected scene is auto-saved, Clear deletes; rename is not offered.) | V1 | §11 | unit |
| REQ-DATA-010 | The user shall be able to recall a preset, setting the stored values on all controls it covers. (Fast track: selecting a slot recalls it; the sceneMorph crossfader recalls the mix of the scenes at its two ends.) | V1 | §11 | unit + integration |
| REQ-DATA-011 | A project shall contain its MIDI routing configuration as logical port declarations. | MVP | §11, derived (K4) | unit |
| REQ-DATA-012 | The app shall provide a project library that lists, creates, opens, renames and deletes projects. | MVP | §11, derived (K11) | unit + device |
| REQ-DATA-013 | The app shall store projects in local device storage. | MVP | §11 | integration |
| REQ-DATA-014 | The app shall save changes automatically: a save starts no later than 2 seconds after an edit, and a pending save completes before the app is suspended or closed. | MVP | §11 | unit + device |
| REQ-DATA-015 | The app shall write project and state files atomically, so an interrupted write never leaves a partially written file. | MVP | §11 | integration |
| REQ-DATA-016 | The app shall import a project file chosen by the user. | MVP | §11 | integration + device |
| REQ-DATA-017 | The app shall export a project as a file to a location the user chooses. | MVP | §11 | integration + device |
| REQ-DATA-018 | The app shall duplicate a project in the library. | MVP | §11 | unit |
| REQ-DATA-019 | A project file shall contain no device-specific data, so that an exported file opens on another device with the same surface. | MVP | §11, derived (K4) | unit + device |
| REQ-DATA-020 | Project files shall be UTF-8 JSON in the format documented in DATA_MODEL.md and described by a published JSON Schema. | MVP | §3, §4, §11 | unit + inspection |
| REQ-DATA-021 | Every project file shall carry a schema version. | MVP | §11 | unit |
| REQ-DATA-022 | The app shall migrate project files of every older schema version to the current one on load. | MVP | §11, derived (K3) | unit |
| REQ-DATA-023 | The app shall refuse to open a project file with a newer schema version than it supports, tell the user why, and leave the file unchanged. | MVP | §11, derived (K3) | unit |
| REQ-DATA-024 | The app shall store current control values in a state file separate from the project file. | MVP | §11, derived (K3) | unit |
| REQ-DATA-025 | The app shall open any file that validates against the published schema, whatever tool or AI produced it. | MVP | §11 | unit |
| REQ-DATA-026 | The app shall reject a file that fails validation with an error naming the failing location, without crashing or loading part of it. | MVP | §11 | unit |
| REQ-DATA-027 | The data model shall keep a control's functional identity, MIDI configuration, current value and placement separate from each other. | MVP | §9 | unit + inspection |

### 7.12 ARCH — Architecture constraints

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-ARCH-001 | The codebase shall keep domain, application and presentation modules free of JUCE and operating-system headers; they shall use only ISO C++20 and its standard library. | MVP | §2, §4, §12 | unit (architecture test) |
| REQ-ARCH-002 | The codebase shall allow module dependencies only toward inner layers, as defined in ARCHITECTURE.md; a forbidden dependency shall fail the build. | MVP | §12, derived (K2) | unit (architecture test) |
| REQ-ARCH-003 | The codebase shall place all platform-specific code in adapter modules. | MVP | §2, §4, §12 | inspection + unit (architecture test) |
| REQ-ARCH-004 | The codebase shall allow porting to a new platform by adding or changing adapter modules and the composition root only, without changing domain, application or presentation modules. | MVP | §2 | inspection |
| REQ-ARCH-005 | The codebase shall assign every responsibility named in brief §12 to at least one module; the mapping is recorded in ARCHITECTURE.md. | MVP | §12 | inspection |
| REQ-ARCH-006 | The codebase shall allow adding a control type by adding new code and registering it, without changing existing modules other than the registration point. The one exception is the file-format step of DATA_MODEL.md section 10.3 (schema file, format version, migration entry). | MVP | §4, §6, §12 | inspection + unit |
| REQ-ARCH-007 | The codebase shall allow adding a MIDI wire encoding (a protocol codec, for example Universal MIDI Packet), a value curve, a relative mode or a transport the same way as a control type (REQ-ARCH-006): by adding new code and registering it. | MVP | §4, §7 | inspection + unit |
| REQ-ARCH-008 | The codebase shall keep MIDI processing independent of UI modules; MIDI modules shall not depend on any UI module. | MVP | §7, §12 | unit (architecture test) |
| REQ-ARCH-009 | The codebase shall encode and decode MIDI in platform-independent code; adapters shall only pass raw bytes. | MVP | §7, derived (K7) | unit + inspection |
| REQ-ARCH-010 | The codebase shall represent MIDI messages as typed values carrying their bit depth, so that MIDI 2.0 can be added as another encoder without changing code that uses the message model. | MVP | §7, derived (K7) | inspection |
| REQ-ARCH-011 | The codebase shall represent the project document as an immutable value that can be shared between threads. | MVP | §12, derived (K3, K8) | unit + inspection |
| REQ-ARCH-012 | The codebase shall not allocate memory, take blocking locks or call UI code on the MIDI input path. | MVP | §4, §12, derived (K8) | inspection + unit (sanitizer) |
| REQ-ARCH-013 | The codebase shall deliver value changes to the UI at most once per displayed frame, never once per MIDI message. | MVP | §7, §12, derived (K8) | unit |
| REQ-ARCH-014 | The codebase shall compute geometry, state and gesture handling of every screen and control in platform-independent presentation code; views shall only draw and forward input. | MVP | §12, derived (K10) | inspection + unit |
| REQ-ARCH-015 | The codebase shall draw controls with the same view code in Edit Mode and Performance Mode. | MVP | §4, derived (K10) | inspection + golden |
| REQ-ARCH-016 | The codebase shall assemble all objects in one composition root and shall contain no singletons or global mutable state. | MVP | §12, derived (Engineering principles) | inspection |
| REQ-ARCH-017 | The codebase shall contain no code specific to any particular target software, device or vendor. | MVP | §4, §13 | inspection |
| REQ-ARCH-018 | The codebase shall not depend on any distribution channel. | MVP | §15 | inspection |
| REQ-ARCH-019 | The codebase shall use JUCE 9.0.x, pinned to a release tag, and only in the adapter modules `midi_juce` and `ui_juce` and the composition root `app` (replaces "JUCE 8" of brief §3). | MVP | §3 | inspection |
| REQ-ARCH-020 | The codebase shall use JUCE GUI classes (components with custom drawing and LookAndFeel) only in the UI adapter and, for the application entry point, the composition root `app`, so that the gate G2 fallback replaces the UI adapter alone. | MVP | §3, derived (G2) | unit (architecture test) |
| REQ-ARCH-021 | The codebase shall implement the project model as its own typed C++20 model, not as `juce::ValueTree` (replaces the ValueTree preference of brief §3). | MVP | §3 | inspection |
| REQ-ARCH-022 | The codebase shall confine CoreMIDI and Objective-C++ to the Apple platform adapter. | MVP | §3 | unit (architecture test) |
| REQ-ARCH-023 | The codebase shall confine the third-party JSON library to project storage. | MVP | §3 | unit (architecture test) |
| REQ-ARCH-024 | The codebase shall be written in ISO C++20, with Objective-C++ allowed only where REQ-ARCH-022 permits. | MVP | §3 | inspection |

### 7.13 QUAL — Engineering quality

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-QUAL-001 | The codebase shall be developed test-first: tests for a behaviour are written before its code, and no task is done without tests. | MVP | §2, §3, derived (Engineering principles) | inspection |
| REQ-QUAL-002 | The codebase shall keep line coverage of domain, application and presentation modules at 90 % or more, measured with `llvm-cov`. | MVP | §2, §3, derived (Engineering principles) | unit (coverage) |
| REQ-QUAL-003 | The codebase shall keep branch coverage of domain, application and presentation modules at 80 % or more, measured with `llvm-cov`. | MVP | §2, §3, derived (Engineering principles) | unit (coverage) |
| REQ-QUAL-004 | The build shall fail when coverage falls below REQ-QUAL-002 or REQ-QUAL-003. | MVP | §2, §3, derived (Engineering principles) | inspection |
| REQ-QUAL-005 | The codebase shall have one contract test suite per port, and every implementation of the port, real or test double, shall pass it. | MVP | §3, derived (Engineering principles) | unit |
| REQ-QUAL-006 | The codebase shall have integration tests for each adapter, including a MIDI loopback through virtual ports on macOS. | MVP | §3, derived (Engineering principles) | integration |
| REQ-QUAL-007 | The codebase shall test the presentation model of every screen and control type without a GUI. | MVP | §3, derived (Engineering principles) | unit |
| REQ-QUAL-008 | The codebase shall have golden image tests of every control type in every visual state. | MVP | §3, §10, derived (Engineering principles) | golden |
| REQ-QUAL-009 | The codebase shall have automated architecture tests that enforce REQ-ARCH-001, REQ-ARCH-002, REQ-ARCH-008, REQ-ARCH-020, REQ-ARCH-022 and REQ-ARCH-023. | MVP | §12, derived (Engineering principles) | unit |
| REQ-QUAL-010 | The full test suite shall pass under AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer. | MVP | §2, §12, derived (Engineering principles) | unit + integration |
| REQ-QUAL-011 | Every acceptance criterion that cannot be automated shall have a written device scenario whose result is recorded. | MVP | §15, derived (Engineering principles) | inspection |
| REQ-QUAL-012 | Domain, application and presentation modules shall build and pass their tests with AppleClang, GCC and MSVC, from Stage 0 on. | MVP | §2, derived (Engineering principles) | unit (CI) |
| REQ-QUAL-013 | Domain, application and presentation modules shall contain no platform-conditional compilation. | MVP | §2, §4, derived (Engineering principles) | inspection |
| REQ-QUAL-014 | The codebase shall follow the C++ Core Guidelines: RAII, value semantics, `const` wherever possible, no owning raw pointers. | MVP | §2, derived (Engineering principles) | inspection (clang-tidy) |
| REQ-QUAL-015 | The codebase shall report errors across module boundaries through an explicit result type. | MVP | §2, derived (Engineering principles) | inspection |
| REQ-QUAL-016 | The build shall run `clang-format` and `clang-tidy` and treat compiler warnings as errors. | MVP | §2, derived (Engineering principles) | inspection |
| REQ-QUAL-017 | The codebase shall contain no dead or commented-out code. | MVP | §2, derived (Engineering principles) | inspection |
| REQ-QUAL-018 | Each module shall have one documented responsibility (single responsibility). | MVP | §12, derived (Engineering principles) | inspection |
| REQ-QUAL-019 | Interfaces between layers shall be narrow and shaped by their clients; there shall be no single all-purpose platform interface (interface segregation). | MVP | §12, derived (Engineering principles) | inspection |
| REQ-QUAL-020 | Inner layers shall define the interfaces they depend on, and outer layers shall implement them (dependency inversion). | MVP | §12, derived (Engineering principles) | inspection + unit (architecture test) |
| REQ-QUAL-021 | The codebase shall use a design pattern only where it solves a named problem, and each use shall be listed in the pattern catalogue of ARCHITECTURE.md. | MVP | §12, derived (Engineering principles) | inspection |
| REQ-QUAL-022 | All unit and integration tests shall run automatically with one command. | MVP | §3, §12, derived (Engineering principles) | inspection |

### 7.14 DEV — Development process and distribution

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-DEV-001 | The codebase shall be versioned with Git. | MVP | §3 | inspection |
| REQ-DEV-002 | The codebase shall build with CMake, using the Xcode generator for iOS and iPadOS. | MVP | §3 | inspection + gate G1 |
| REQ-DEV-003 | The codebase shall build from the command line for macOS, the iOS simulator and a physical iPad or iPhone. | MVP | §15, §16 | gate G1 |
| REQ-DEV-004 | The codebase shall build and run its tests locally on a Mac without any cloud service. | MVP | §15 | inspection |
| REQ-DEV-005 | Stage 0 and MVP device testing shall be possible with a free Apple account; features that need a paid account shall be identified by gate G6 and listed in PLATFORM_SUPPORT.md. | MVP | §15 | gate G6 |
| REQ-DEV-006 | The codebase shall pin every external dependency to a fixed version inside the repository, so that builds are reproducible. | MVP | §15 | inspection |
| REQ-DEV-007 | The codebase shall use no external dependencies other than JUCE, Catch2 and nlohmann/json; adding one requires an ADR in ARCHITECTURE.md. | MVP | §15 | inspection |
| REQ-DEV-008 | Each stage shall end with recorded device scenarios on the owner's iPad and Mac with a USB MIDI device, and from V1 also on the owner's iPhone. | MVP | §15 | device |
| REQ-DEV-009 | The project shall be prepared for App Store submission: signing, required usage descriptions and the Xcode version Apple requires. | V1 | §15 | inspection + device |
| REQ-DEV-010 | The project shall document the licence terms of JUCE and the Apple Developer Program that apply to it, and re-check them before each release. | MVP | §3, §15 | inspection |
| REQ-DEV-011 | The codebase shall use only dependencies whose licences allow publishing its source code and distributing the app through the App Store. | MVP | §15, derived (Licence verdict) | inspection |
| REQ-DEV-012 | Stage 0 shall be completed before MVP editor work starts: each gate G1–G7 shall pass or have its fallback adopted. | MVP | §16 | inspection |
| REQ-DEV-013 | ARCHITECTURE.md shall record the outcome of each gate and any resulting change before MVP work starts. | MVP | §16 | inspection |

### 7.15 NFR — Measurable non-functional requirements

The reference devices are the owner's iPad, iPhone and Mac; models are recorded in TESTING.md, which also defines measurement procedures and the soak duration.

| ID | Requirement | Release | Brief § | Verification |
|---|---|---|---|---|
| REQ-NFR-001 | On the reference iPad, the app shall present 99 % of frames within one refresh interval (16.7 ms at 60 Hz, 8.3 ms at 120 Hz) while showing 64 knobs, 16 meters and 8 XY pads, receiving 1,000 MIDI messages per second and tracking five simultaneous touches. | MVP | §4, §5, §10, §12 | gate G2 + device |
| REQ-NFR-002 | Under the load of REQ-NFR-001, 99 % of outgoing MIDI messages shall reach the operating-system MIDI API less than 4 ms after the touch event that caused them is delivered to the app. | MVP | §4, §5, §16 | gate G3 + device |
| REQ-NFR-003 | After a MIDI device is disconnected and reconnected, the app shall resume sending and receiving on its logical port within 3 s of the endpoint reappearing, without a restart. | MVP | §7, §16 | gate G5 + device |
| REQ-NFR-004 | After the device sleeps or the app returns to the foreground, the app shall resume MIDI communication on all mapped logical ports within 3 s, without a restart. | MVP | §16 | gate G5 + device |
| REQ-NFR-005 | In a loopback through virtual ports at 1,000 messages per second for the soak duration, the app shall lose and reorder no messages. | MVP | §16 | integration + gate G4 |
| REQ-NFR-006 | Under the load of REQ-NFR-001 for the soak duration, the app shall not crash or hang, and its memory use shall stay within the bound defined in TESTING.md. | MVP | §2, §16 | device |

---

## 8. Out of scope

These are explicit non-goals (brief §14). No requirement, task or design may introduce them.

- A custom desktop bridge or companion app.
- Integrations specific to a DAW.
- Max for Live devices.
- Plug-in formats other than an AUv3 MIDI processor on iPadOS (VST, VST3, CLAP, AU on macOS, AUv3 on macOS or iPhone, AUv3 audio or instrument units).
- Audio processing.
- Audio streaming.
- A cloud backend.
- Mandatory registration (and user accounts in general, REQ-PLAT-008).
- A marketplace.
- Subscriptions.
- Automatic retrieval of parameter names from a specific DAW.
- **OSC and other non-MIDI protocols.** Not required for MVP or V1. K11 lists OSC as a Future item; until the owner schedules it, no part of the design shall assume it.

---

## 9. Release assignment notes

Assignments made by this document where K11 does not name the item, following K11's logic (MVP = core loop on iPad and Mac; V1 = remaining brief scope plus iPhone and store readiness).

| Item | Requirement | Release | Reason |
|---|---|---|---|
| Toggle switch | REQ-CTRL-006 | MVP | It is the button type in toggle mode, which K11 places in MVP. |
| Drag from palette | REQ-EDIT-002 | MVP | Part of "add" and "move" in the MVP editor. |
| Configurable grid spacing, snapping | REQ-EDIT-005, REQ-EDIT-006 | MVP | K11 MVP includes "grid"; a grid is useless without snapping. |
| Duplicate controls | REQ-EDIT-011 | MVP | Same operation as copy, which is MVP. |
| Delete controls | REQ-EDIT-013 | MVP | Needed by any editor. |
| Undo depth | REQ-EDIT-014 | MVP | Fixed at 100 steps so the requirement is testable. |
| Tabs and preview | REQ-EDIT-019, REQ-EDIT-020 | MVP | Pages are MVP; WYSIWYG preview is a core principle. |
| Fast page switching | REQ-PERF-005 | MVP | Pages are MVP and unusable live without it. |
| Fast project switching in Performance Mode | REQ-PERF-006 | V1 | MVP reaches other projects through the library; direct switching is a live-use refinement. |
| Exit protection | REQ-PERF-007 | MVP | Live use is the purpose of Performance Mode; the cost is one gesture. |
| Keep display awake | REQ-PERF-008 | MVP | An auto-locked screen leaves Performance Mode unintentionally, which brief §5 asks to prevent; the cost is one system call. |
| Name, label, position, size, colour, show value, min/max, default, sensitivity, inversion, linear curve | REQ-CFG-002 to -005, -009 to -014 | MVP | Needed to make MVP control types usable; inspector is MVP. |
| Visual style, font, icon | REQ-CFG-006 to -008 | V1 | Depend on themes and design-system assets, which K11 places in V1. |
| Label text size, weight and alignment | REQ-CFG-025 | MVP | The label is an MVP control type (K11) and cannot serve as a heading or a caption with a single fixed text style. |
| Non-linear curves, stepping | REQ-CFG-015, REQ-CFG-016 | V1 | Refinements not required by any MVP control type. |
| Absolute and relative touch modes | REQ-CFG-017, REQ-CFG-018 | MVP | Basic fader and knob interaction; distinct from MIDI relative modes (V1). |
| Per-binding input and output port | REQ-CFG-023, REQ-CFG-024 | V1 | Requires several logical ports, which K11 places in V1. |
| Value range mapping | REQ-MAP-007 | MVP | Every binding needs a MIDI range (K6). |
| Send deduplication | REQ-MAP-008 | MVP | K8 makes it part of the send path from the start. |
| Loop prevention, touch priority | REQ-MAP-003, REQ-MAP-004 | MVP | Feedback is MVP; K9 is its safety rule. |
| Real-time messages | REQ-MIDI-013 | V1 | Interprets "transport and real-time messages as needed" as Start, Continue, Stop. MIDI clock generation is not included. |
| SysEx receive | REQ-MIDI-012 | V1 | Shown in the monitor only; same release as SysEx send. |
| IDAM | REQ-CONN-007 | MVP | Appears as an ordinary endpoint, so no app work beyond REQ-CONN-001; gate G4 decides whether it is listed as limited. |
| Native API supplement | REQ-CONN-008 | MVP | Network session on a real iPad needs native code (plan, technology verdict). |
| Endpoint detection, automatic reconnection, manual re-selection | REQ-CONN-015 to -017 | MVP | Required by gate G5 and by the shared-file model (K4). |
| Simultaneous devices | REQ-CONN-014 | V1 | MVP has one logical port mapped to one input and one output endpoint. |
| Orientation, window resize, touch, mouse, High-DPI, minimum control size | REQ-LAYOUT-003, -006 to -008, -011, -012 | MVP | Basic usability on MVP platforms. |
| Editor keyboard shortcuts | REQ-LAYOUT-009 | MVP | Basic desktop usability. |
| Keyboard operation of controls | REQ-LAYOUT-010 | V1 | Not needed for the MVP touch and mouse loop. |
| Design and UX qualities except themes | REQ-UX-001 to -007 | MVP | Apply from the first visible UI. |
| Project duplication, sharing via files | REQ-DATA-018, REQ-DATA-019 | MVP | Library and import/export are MVP; both follow from them. |
| Schema versioning, migration, newer-version refusal | REQ-DATA-021 to -023 | MVP | Must exist from the first saved file. |
| External generation, validation errors | REQ-DATA-025, REQ-DATA-026 | MVP | Follow from the published schema (MVP). |
| Autosave interval | REQ-DATA-014 | MVP | Fixed at 2 s so the requirement is testable. |
| ARCH, QUAL, most DEV requirements | — | MVP | Constraints apply from Stage 0. |

---

## 10. Conflicts and ambiguities in the brief

Details and remaining risk are in RISKS.md.

| # | Conflict or ambiguity | Resolution |
|---|---|---|
| 1 | §16 asks to design the final architecture after a proof of concept; §17 asks for the full architecture now, without code. | Plan: architecture is binding now, except named assumptions. Each has a gate (G1–G7) in Stage 0 with a predefined fallback (REQ-DEV-012, REQ-DEV-013). |
| 2 | §9 responsive layout (automatic re-arrangement) conflicts with §4 WYSIWYG. | K5: fixed layout in MVP, adaptive variants in V1, responsive containers in Future. |
| 3 | §6 and §8 ask for ports per control, but §11 asks for projects shareable as files; device names in files would break sharing. | K4: projects reference logical ports; device settings map them to endpoints (REQ-CONN-012, REQ-DATA-019). |
| 4 | §3 prefers `juce::ValueTree`, but §2 and §12 require a portable core with few platform dependencies. | Plan: own typed immutable C++20 model, which the brief allows as an alternative (REQ-ARCH-021). |
| 5 | §3 names JUCE 8; JUCE 9 is current. | Plan: JUCE 9.0.x pinned to a tag, adapters only (REQ-ARCH-019). |
| 6 | §6 "group/container" and §5 "grouping" read as one feature, but K11 places group in MVP and grouping in V1. | K11: the group/container control is MVP (REQ-CTRL-015); the command that wraps a selection into a group is V1 (REQ-EDIT-012). |
| 7 | §6 "absolute or relative control" may mean touch behaviour or MIDI output. | **Proposal:** both. Touch behaviour is REQ-CFG-017/018 (MVP); MIDI relative encodings are REQ-MAP-005 (V1, K11). |
| 8 | §7 "transport and real-time messages as needed" does not say which messages. | **Proposal:** Start, Continue, Stop only (REQ-MIDI-013); no MIDI clock generation. Owner may extend. |
| 9 | The owner chose open source; the plan uses the free JUCE Starter licence, and whether Starter permits publishing the app's own source code is not yet verified. The AGPLv3 alternative is disputed for the App Store. | Not resolved by the plan (listed under "still to verify", step 0). **Status 2026-12-20:** the own-code licence is Apache-2.0; the vendor confirmation was not requested and the repository was published without it (`docs/LICENSING.md` §2). If Starter does not permit it, the owner decides between a paid JUCE licence, AGPLv3 without App Store distribution, or the native Swift UI fallback. Record in RISKS.md. |
| 10 | §4 low latency and smooth UI may not hold with JUCE's CPU renderer on iPad. | Plan: gate G2 measured first; fallbacks are caching and Metal layer, then a GPU-drawn surface inside JUCE, then native Swift UI over the same core. |
| 11 | §15 free Apple account vs features that may need a paid account (background audio for iOS virtual ports, BLE, local network). | Plan: gate G6; paid account for the affected features if it fails (REQ-DEV-005). |
| 12 | §2 and §16 mention iOS from the start, while §15 says iPhone support is verified after macOS and iPadOS. | K11: iPhone in V1; G1 still builds for iOS in Stage 0. |
| 13 | §5 asks for protection against leaving Performance Mode unintentionally and §16 tests sleep behaviour, but the brief does not say whether the screen should stay awake in Performance Mode. | **Proposal:** yes. An idle-timer lock ends a performance as surely as an accidental exit, so the display stays awake in Performance Mode only (REQ-PERF-008). The owner may withdraw it; recorded as an open question in RISKS.md. |

---

## Appendix A — Traceability

Every bullet-list item of brief sections 2–16, in order, with obligation-carrying paragraph sentences, copied verbatim from BRIEF.md.

| Brief § | Brief bullet (verbatim Czech text) | Requirement IDs |
|---|---|---|
| §2 | iPadOS | REQ-PLAT-001 |
| §2 | iOS | REQ-PLAT-003 |
| §2 | macOS | REQ-PLAT-002 |
| §2 | Windows | REQ-PLAT-004, REQ-ARCH-004 |
| §2 | Android | REQ-PLAT-005, REQ-ARCH-004 |
| §2 | Aplikace musí být od začátku architektonicky připravena na multiplatformní provoz. | REQ-ARCH-001, REQ-ARCH-003, REQ-QUAL-012, REQ-QUAL-013 |
| §2 | Portování na další platformy nesmí vyžadovat zásadní přepis společného jádra. | REQ-ARCH-004 |
| §2 | Prioritou je kvalita, výkon, stabilita a dlouhodobá udržitelnost. | REQ-QUAL-001, REQ-QUAL-010, REQ-QUAL-014, REQ-QUAL-015, REQ-QUAL-016, REQ-QUAL-017, REQ-QUAL-021, REQ-NFR-001, REQ-NFR-006 |
| §3 | **Framework:** JUCE 8 | REQ-ARCH-019 (replaced by JUCE 9) |
| §3 | **Programovací jazyk:** C++20 | REQ-ARCH-024 |
| §3 | **Build system:** CMake | REQ-DEV-002 |
| §3 | **GUI:** JUCE Components, vlastní LookAndFeel a grafické komponenty | REQ-ARCH-020 |
| §3 | **Datový model:** JUCE ValueTree nebo vhodná alternativa | REQ-ARCH-021, REQ-ARCH-011 (replaced by own C++20 model) |
| §3 | **Serializace:** dokumentovaný JSON formát | REQ-DATA-020, REQ-ARCH-023 |
| §3 | **MIDI komunikace:** JUCE MIDI API, případně nativní platformní adaptéry | REQ-CONN-008, REQ-ARCH-019 |
| §3 | **Apple platformní integrace:** CoreMIDI, Objective-C++ podle potřeby | REQ-ARCH-022 |
| §3 | **Verzování:** Git | REQ-DEV-001 |
| §3 | **Testování:** automatizované unit a integration testy | REQ-QUAL-022, REQ-QUAL-002, REQ-QUAL-003, REQ-QUAL-004, REQ-QUAL-005, REQ-QUAL-006, REQ-QUAL-007, REQ-QUAL-008 |
| §3 | Agent má ověřit jeho vhodnost, aktuální stav knihoven, licenční podmínky a případná technická omezení. | REQ-DEV-010, REQ-DEV-011 |
| §4 | **Standalone:** aplikace funguje bez vlastního desktopového bridge. | REQ-PLAT-007, REQ-CONN-010 |
| §4 | **Universal:** žádná závislost na konkrétním DAW nebo jiném softwaru. | REQ-ARCH-017, REQ-MIDI-014 |
| §4 | **Offline-first:** žádný povinný backend, cloud ani uživatelský účet. | REQ-PLAT-008 |
| §4 | **Cross-platform:** maximální sdílení zdrojového kódu mezi platformami. | REQ-ARCH-001, REQ-ARCH-003, REQ-QUAL-013 |
| §4 | **Low latency:** rychlá a předvídatelná odezva. | REQ-NFR-002, REQ-ARCH-012 |
| §4 | **Multitouch:** současné ovládání více prvků. | REQ-PERF-003 |
| §4 | **WYSIWYG:** vizuální editor odpovídá výslednému kontroleru. | REQ-EDIT-020, REQ-ARCH-015 |
| §4 | **Responsive:** efektivní využití různých velikostí obrazovek. | REQ-LAYOUT-004, REQ-LAYOUT-005, REQ-LAYOUT-014, REQ-LAYOUT-016 |
| §4 | **Bidirectional:** odesílání i příjem MIDI zpráv. | REQ-MAP-002, REQ-MIDI-002 |
| §4 | **Open format:** přenositelný a dokumentovaný formát projektů. | REQ-DATA-019, REQ-DATA-020 |
| §4 | **Extensible:** modulární architektura umožňující přidávat nové komponenty a MIDI funkce. | REQ-ARCH-006, REQ-ARCH-007 |
| §5 | Vizuální editor umožňující vytváření a konfiguraci vlastních MIDI surfaces. | REQ-EDIT-001, REQ-EDIT-013, REQ-EDIT-015 |
| §5 | Přidávání ovládacích prvků. | REQ-EDIT-001, REQ-EDIT-002 |
| §5 | Drag & drop. | REQ-EDIT-002, REQ-EDIT-003 |
| §5 | Změna velikosti a pozice. | REQ-EDIT-003, REQ-EDIT-004, REQ-CFG-004 |
| §5 | Nastavitelná mřížka a snapping. | REQ-EDIT-005, REQ-EDIT-006 |
| §5 | Výběr více prvků současně. | REQ-EDIT-007 |
| §5 | Zarovnávání a distribuce prvků. | REQ-EDIT-008, REQ-EDIT-009 |
| §5 | Kopírování a duplikování. | REQ-EDIT-010, REQ-EDIT-011 |
| §5 | Seskupování prvků. | REQ-EDIT-012 |
| §5 | Undo/redo. | REQ-EDIT-014 |
| §5 | Konfigurace vzhledu. | REQ-EDIT-015, REQ-EDIT-016 |
| §5 | Konfigurace MIDI mapování. | REQ-EDIT-017, REQ-MAP-001 |
| §5 | Vytváření více stránek a záložek. | REQ-EDIT-018, REQ-EDIT-019 |
| §5 | Náhled výsledného rozhraní. | REQ-EDIT-020 |
| §5 | Režim určený pro samotné ovládání. | REQ-PERF-001, REQ-PERF-002 |
| §5 | Maximální využití plochy displeje. | REQ-PERF-001 |
| §5 | Zamknutí layoutu proti nechtěným úpravám. | REQ-PERF-002 |
| §5 | Multitouch. | REQ-PERF-003 |
| §5 | Nízká latence. | REQ-NFR-002 |
| §5 | Plynulé ovládání a animace. | REQ-NFR-001, REQ-UX-006 |
| §5 | Vizuální zpětná vazba. | REQ-PERF-004 |
| §5 | Aktualizace hodnot na základě příchozího MIDI. | REQ-MAP-002 |
| §5 | Rychlé přepínání stránek a projektů. | REQ-PERF-005, REQ-PERF-006 |
| §5 | Ochrana před nechtěným opuštěním režimu během živého vystoupení. | REQ-PERF-007, REQ-PERF-008 |
| §6 | Architektura musí umožňovat snadné přidávání dalších typů komponent. | REQ-ARCH-006 |
| §6 | Rotary knob. | REQ-CTRL-001, REQ-CTRL-017 |
| §6 | Endless encoder. | REQ-CTRL-002 |
| §6 | Vertical fader. | REQ-CTRL-003 |
| §6 | Horizontal fader. | REQ-CTRL-004 |
| §6 | Button. | REQ-CTRL-005 |
| §6 | Toggle switch. | REQ-CTRL-006 |
| §6 | XY pad. | REQ-CTRL-007 |
| §6 | Drum pad. | REQ-CTRL-008 |
| §6 | MIDI keyboard. | REQ-CTRL-009 |
| §6 | Value display. | REQ-CTRL-010 |
| §6 | LED indicator. | REQ-CTRL-011 |
| §6 | Meter. | REQ-CTRL-012 |
| §6 | Text label. | REQ-CTRL-013 |
| §6 | Divider. | REQ-CTRL-014 |
| §6 | Group/container. | REQ-CTRL-015 |
| §6 | Page/tab selector. | REQ-CTRL-016 |
| §6 | Podle typu komponenty musí být možné nastavovat: | REQ-CFG-001 |
| §6 | Název a popisek. | REQ-CFG-002, REQ-CFG-003 |
| §6 | Pozici a velikost. | REQ-CFG-004 |
| §6 | Barvu a vizuální styl. | REQ-CFG-005, REQ-CFG-006 |
| §6 | Font a ikonu. | REQ-CFG-007, REQ-CFG-008, REQ-CFG-025 |
| §6 | Zobrazení aktuální hodnoty. | REQ-CFG-009 |
| §6 | Minimální a maximální hodnotu. | REQ-CFG-010 |
| §6 | Výchozí hodnotu. | REQ-CFG-011 |
| §6 | Citlivost ovládání. | REQ-CFG-012 |
| §6 | Inverzi hodnot. | REQ-CFG-013 |
| §6 | Lineární nebo nelineární křivku. | REQ-CFG-014, REQ-CFG-015 |
| §6 | Krokování hodnot. | REQ-CFG-016 |
| §6 | Absolutní nebo relativní ovládání. | REQ-CFG-017, REQ-CFG-018, REQ-MAP-005 |
| §6 | Momentary, toggle nebo trigger chování. | REQ-CFG-019, REQ-CFG-020, REQ-CFG-021 |
| §6 | MIDI mapování. | REQ-CFG-022 |
| §6 | Vstupní a výstupní MIDI port. | REQ-CFG-023, REQ-CFG-024 |
| §7 | MIDI engine musí být oddělený od grafického rozhraní a nezávislý na konkrétní platformě v maximální možné míře. | REQ-ARCH-008, REQ-ARCH-009 |
| §7 | Control Change (7bit). | REQ-MIDI-002 |
| §7 | High-resolution Control Change (14bit). | REQ-MIDI-003 |
| §7 | Note On / Note Off. | REQ-MIDI-004 |
| §7 | Program Change. | REQ-MIDI-005 |
| §7 | Pitch Bend. | REQ-MIDI-006 |
| §7 | Channel Pressure. | REQ-MIDI-007 |
| §7 | Polyphonic Aftertouch. | REQ-MIDI-008 |
| §7 | NRPN. | REQ-MIDI-009 |
| §7 | RPN. | REQ-MIDI-010 |
| §7 | SysEx. | REQ-MIDI-011, REQ-MIDI-012 |
| §7 | MIDI transport a realtime zprávy podle potřeby. | REQ-MIDI-013 |
| §7 | MIDI Learn. | REQ-MAP-001 |
| §7 | Obousměrný MIDI feedback. | REQ-MAP-002 |
| §7 | Relativní režimy encoderů. | REQ-MAP-005 |
| §7 | Více MIDI zpráv z jednoho ovládacího prvku. | REQ-MAP-006 |
| §7 | Mapování rozsahů hodnot. | REQ-MAP-007 |
| §7 | Směrování na různé MIDI porty. | REQ-CONN-013, REQ-CFG-023, REQ-CFG-024 |
| §7 | Současné připojení více MIDI zařízení. | REQ-CONN-014 |
| §7 | Detekce připojení a odpojení zařízení. | REQ-CONN-015 |
| §7 | Automatické obnovení spojení, kde je možné. | REQ-CONN-016, REQ-CONN-017, REQ-NFR-003 |
| §7 | Prevence MIDI feedback loops. | REQ-MAP-003, REQ-MAP-004 |
| §7 | Efektivní zpracování rychlých změn hodnot. | REQ-MAP-008, REQ-MAP-009, REQ-ARCH-013 |
| §7 | MIDI monitor pro diagnostiku. | REQ-MAP-010 |
| §7 | MIDI 1.0 bude výchozím standardem. | REQ-MIDI-001 |
| §7 | Architektura by neměla znemožňovat budoucí podporu MIDI 2.0. | REQ-ARCH-010, REQ-MIDI-015 |
| §8 | Aplikace má fungovat bez vlastního desktopového bridge a využívat standardní MIDI transporty a systémové možnosti jednotlivých platforem. | REQ-PLAT-007, REQ-CONN-010 |
| §8 | USB MIDI. | REQ-CONN-002 |
| §8 | Network MIDI / RTP-MIDI přes Wi-Fi nebo Ethernet. | REQ-CONN-003 |
| §8 | Bluetooth Low Energy MIDI. | REQ-CONN-004, REQ-CONN-005 |
| §8 | Virtual MIDI ports. | REQ-CONN-006 |
| §8 | USB IDAM mezi Apple mobilními zařízeními a Macem, pokud je podporováno. | REQ-CONN-007 |
| §8 | Uživatel musí mít možnost vybírat dostupné MIDI vstupy a výstupy a přiřazovat je jednotlivým komponentám nebo celým projektům. | REQ-CONN-001, REQ-CONN-011, REQ-CONN-012, REQ-CONN-013, REQ-CFG-023, REQ-CFG-024 |
| §8 | Agent musí ověřit skutečnou podporu jednotlivých transportů na každé platformě. | REQ-CONN-009 |
| §8 | Nelze automaticky předpokládat, že JUCE poskytuje všechny potřebné funkce bez doplnění nativních API. | REQ-CONN-008 |
| §8 | Případná potřeba systémového nastavení, ovladače nebo existující síťové MIDI služby je akceptovatelná. | REQ-CONN-010 |
| §8 | Vývoj vlastního bridge není součástí projektu. | out of scope (section 8), REQ-PLAT-007 |
| §9 | Aplikace musí být dobře použitelná na telefonu, tabletu i desktopu. | REQ-LAYOUT-001, REQ-LAYOUT-002 |
| §9 | Portrait a landscape orientaci. | REQ-LAYOUT-003 |
| §9 | Různé velikosti a poměry stran displeje. | REQ-LAYOUT-004, REQ-LAYOUT-005 |
| §9 | Změnu velikosti desktopového okna. | REQ-LAYOUT-006 |
| §9 | Dotykové ovládání. | REQ-LAYOUT-007 |
| §9 | Ovládání myší a klávesnicí. | REQ-LAYOUT-008, REQ-LAYOUT-009, REQ-LAYOUT-010 |
| §9 | High-DPI a Retina displeje. | REQ-LAYOUT-011 |
| §9 | Minimální ergonomickou velikost ovládacích prvků. | REQ-LAYOUT-012 |
| §9 | Prověřit následující layout režimy: | REQ-LAYOUT-013, REQ-LAYOUT-014, REQ-LAYOUT-016 |
| §9 | **Fixed layout:** zachování přesného rozmístění a proporcí prvků. | REQ-LAYOUT-013, REQ-LAYOUT-004 |
| §9 | **Responsive layout:** automatické přizpůsobení rozmístění dostupnému prostoru. | REQ-LAYOUT-016 |
| §9 | **Adaptive layout:** možnost definovat odlišné rozmístění pro telefon, tablet a desktop při zachování společného MIDI mapování. | REQ-LAYOUT-014, REQ-LAYOUT-015 |
| §9 | Datový model komponent musí oddělovat jejich funkční identitu, MIDI konfiguraci, aktuální hodnotu a vizuální umístění. | REQ-DATA-027 |
| §10 | Vizuální styl by měl připomínat moderní profesionální hudební hardware a software, nikoliv běžnou formulářovou aplikaci. | REQ-UX-001 |
| §10 | Čisté a minimalistické rozhraní. | REQ-UX-002 |
| §10 | Moderní dark mode. | REQ-UX-003 |
| §10 | Vysoká čitelnost. | REQ-UX-004 |
| §10 | Konzistentní design system. | REQ-UX-005 |
| §10 | Plynulé animace. | REQ-UX-006, REQ-NFR-001 |
| §10 | Přehledná vizualizace hodnot. | REQ-UX-007 |
| §10 | Dobrá ergonomie při živém ovládání. | REQ-LAYOUT-012, REQ-PERF-003, REQ-PERF-007 |
| §10 | Uživatelsky konfigurovatelné barvy. | REQ-CFG-005 |
| §10 | Vlastní vizuální témata. | REQ-UX-008 |
| §10 | Maximální využití dostupného prostoru. | REQ-PERF-001, REQ-LAYOUT-004 |
| §11 | Každý MIDI surface bude samostatným projektem. | REQ-DATA-001 |
| §11 | Metadata. | REQ-DATA-002 |
| §11 | Stránky. | REQ-DATA-003 |
| §11 | Skupiny. | REQ-DATA-004 |
| §11 | Ovládací prvky. | REQ-DATA-005 |
| §11 | Layout konfigurace. | REQ-DATA-006 |
| §11 | MIDI mapování. | REQ-DATA-007 |
| §11 | Vizuální nastavení. | REQ-DATA-008 |
| §11 | Presety. | REQ-DATA-009, REQ-DATA-010 |
| §11 | Konfiguraci MIDI routingu. | REQ-DATA-011 |
| §11 | Lokální ukládání. | REQ-DATA-012, REQ-DATA-013 |
| §11 | Automatické ukládání změn. | REQ-DATA-014, REQ-DATA-015 |
| §11 | Import a export projektů. | REQ-DATA-016, REQ-DATA-017 |
| §11 | Duplikování projektů. | REQ-DATA-018 |
| §11 | Sdílení prostřednictvím souborů. | REQ-DATA-019, REQ-CONN-012 |
| §11 | Dokumentovaný JSON formát. | REQ-DATA-020 |
| §11 | Verzování datového schématu. | REQ-DATA-021 |
| §11 | Migrace starších projektů. | REQ-DATA-022, REQ-DATA-023 |
| §11 | Oddělení trvalé konfigurace od runtime stavu. | REQ-DATA-024 |
| §11 | Možnost generovat projekty externími nástroji nebo AI. | REQ-DATA-025, REQ-DATA-026 |
| §12 | Navrhnout modulární architekturu s jasně definovanými odpovědnostmi. | REQ-ARCH-002, REQ-ARCH-005, REQ-QUAL-018 |
| §12 | Application Core. | REQ-ARCH-005, REQ-ARCH-016 |
| §12 | Project Model. | REQ-ARCH-005, REQ-ARCH-021 |
| §12 | Project Storage. | REQ-ARCH-005, REQ-ARCH-023 |
| §12 | Surface Editor. | REQ-ARCH-005, REQ-ARCH-014 |
| §12 | Surface Renderer. | REQ-ARCH-005, REQ-ARCH-015 |
| §12 | Layout Engine. | REQ-ARCH-005 |
| §12 | Control Engine. | REQ-ARCH-005 |
| §12 | Component Registry. | REQ-ARCH-005, REQ-ARCH-006 |
| §12 | MIDI Engine. | REQ-ARCH-005, REQ-ARCH-009 |
| §12 | MIDI Mapping Engine. | REQ-ARCH-005 |
| §12 | MIDI Routing. | REQ-ARCH-005 |
| §12 | Transport Adapters. | REQ-ARCH-005, REQ-ARCH-007 |
| §12 | Platform Abstraction. | REQ-ARCH-005, REQ-QUAL-019, REQ-QUAL-020 |
| §12 | Theme and Design System. | REQ-ARCH-005, REQ-UX-005 |
| §12 | Diagnostics. | REQ-ARCH-005, REQ-MAP-010 |
| §12 | Automated Tests. | REQ-QUAL-009, REQ-QUAL-022 |
| §12 | Společné aplikační jádro nesmí být zbytečně závislé na platformně specifických funkcích. | REQ-ARCH-001, REQ-ARCH-003 |
| §12 | Nové ovládací prvky by mělo být možné přidávat bez zásadních změn existujících modulů. | REQ-ARCH-006 |
| §12 | Zvláštní pozornost věnovat thread safety, oddělení MIDI komunikace od UI, správě stavu, výkonu a multitouch gestům. | REQ-ARCH-008, REQ-ARCH-011, REQ-ARCH-012, REQ-ARCH-013, REQ-ARCH-014, REQ-QUAL-010, REQ-NFR-001 |
| §13 | Ovládání Ableton Live, Logic Pro, Bitwig, REAPER nebo Cubase. | REQ-MIDI-014, REQ-ARCH-017, REQ-CONN-006 |
| §13 | Ovládání hardwarových syntezátorů. | REQ-MIDI-014, REQ-CONN-002, REQ-CONN-004 |
| §13 | Ovládání efektových procesorů. | REQ-MIDI-014, REQ-MIDI-005 |
| §13 | Ovládání mixážních pultů. | REQ-MIDI-014, REQ-MAP-002 |
| §13 | Ovládání VJ softwaru, například Resolume. | REQ-MIDI-014, REQ-CONN-003 |
| §13 | Ovládání světelné techniky. | REQ-MIDI-014 |
| §13 | Ovládání streamovacího softwaru s MIDI podporou. | REQ-MIDI-014 |
| §13 | Ovládání libovolného dalšího zařízení nebo programu podporujícího standardní MIDI. | REQ-MIDI-014, REQ-ARCH-017 |
| §13 | Aplikace nesmí být produktově ani technicky závislá na konkrétním cílovém softwaru. | REQ-ARCH-017 |
| §14 | Vlastní desktopový bridge. | out of scope (section 8) |
| §14 | Specifické integrace do DAW. | out of scope (section 8) |
| §14 | Max for Live zařízení. | out of scope (section 8) |
| §14 | VST/AU pluginy. | out of scope (section 8), except the AUv3 MIDI processor on iPadOS (REQ-PLAT-009 to REQ-PLAT-012) |
| §14 | Audio processing. | out of scope (section 8) |
| §14 | Audio streaming. | out of scope (section 8) |
| §14 | Cloudový backend. | out of scope (section 8) |
| §14 | Povinná registrace. | out of scope (section 8) |
| §14 | Marketplace. | out of scope (section 8) |
| §14 | Předplatné. | out of scope (section 8) |
| §14 | Automatické získávání názvů parametrů z konkrétního DAW. | out of scope (section 8) |
| §14 | OSC a další nemidi protokoly nejsou požadavkem první verze. | out of scope (section 8) |
| §15 | První fáze vývoje bude probíhat na macOS a iPadOS, následně bude ověřena podpora iPhonu. | REQ-PLAT-001, REQ-PLAT-002, REQ-PLAT-003 |
| §15 | Lokální vývoj a testování. | REQ-DEV-004 |
| §15 | Bezplatný Apple účet během prototypování. | REQ-DEV-005 |
| §15 | Automatizovatelné build procesy. | REQ-DEV-003 |
| §15 | Reprodukovatelné sestavení. | REQ-DEV-006 |
| §15 | Minimum externích závislostí. | REQ-DEV-007 |
| §15 | Průběžné testování na reálných zařízeních. | REQ-DEV-008, REQ-QUAL-011 |
| §15 | Publikace na App Store bude řešena později. | REQ-DEV-009 |
| §15 | Architektura nesmí být závislá na konkrétním distribučním kanálu. | REQ-ARCH-018 |
| §15 | Ověřit aktuální licenční podmínky JUCE a Apple Developer Programu. | REQ-DEV-010, REQ-DEV-011 |
| §16 | Před implementací komplexního editoru vytvořit technický proof of concept ověřující: | REQ-DEV-012 |
| §16 | Sestavení aplikace pro macOS, iPadOS a iOS. | REQ-DEV-003, REQ-PLAT-006 |
| §16 | Detekci MIDI zařízení. | REQ-CONN-001, REQ-CONN-015 |
| §16 | USB MIDI komunikaci. | REQ-CONN-002 |
| §16 | Network MIDI komunikaci. | REQ-CONN-003 |
| §16 | Virtual MIDI. | REQ-CONN-006 |
| §16 | Bluetooth MIDI. | REQ-CONN-004 |
| §16 | Příjem a odesílání MIDI zpráv. | REQ-MIDI-002, REQ-MAP-002, REQ-NFR-005 |
| §16 | Multitouch ovládání několika komponent současně. | REQ-PERF-003 |
| §16 | MIDI feedback. | REQ-MAP-002, REQ-MAP-003, REQ-MAP-004 |
| §16 | Latenci a stabilitu komunikace. | REQ-NFR-002, REQ-NFR-005, REQ-NFR-006 |
| §16 | Chování při odpojení a opětovném připojení zařízení. | REQ-NFR-003, REQ-CONN-016 |
| §16 | Chování aplikace při uspání a návratu do popředí. | REQ-NFR-004 |
| §16 | Na základě výsledků navrhnout finální technickou architekturu a postup implementace. | REQ-DEV-013 |
