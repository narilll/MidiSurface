# MidiSurface

MidiSurface is an open-source, standalone universal MIDI controller. The user builds their own control surface in a visual editor and plays it in a performance mode. It sends and receives MIDI in both directions over standard system transports, with no companion bridge, no account and no cloud. The first platforms are iPadOS and macOS, then iPhone; Windows and Android come later.

## Status

The specification is complete as Draft 1 and the app is built on top of it: a macOS and iPadOS app with the library, editor, performance mode, built-in MIDI Mixer, Live Set and Reason projects and an AUv3 plug-in. Progress is tracked in [`docs/BACKLOG.md`](docs/BACKLOG.md) and [`docs/FAST_TRACK.md`](docs/FAST_TRACK.md); the roadmap is in [`docs/ROADMAP.md`](docs/ROADMAP.md). To use the app, start with the [user guide](docs/USER_GUIDE.md). "MidiSurface" is a working name.

## What it does (specified scope)

- Edit Mode: add, move, resize and group controls on a grid, multi-select, copy, undo/redo, an inspector and a binding editor (`MVP`); align and distribute (`V1`).
- Performance Mode: the surface only, multitouch, one-tap page switching and a deliberate exit gesture (`MVP`).
- Controls: knob, fader, button, XY pad, drum pad, label, group and pages (`MVP`); encoder, keyboard, value display, LED, meter, divider and page selector (`V1`).
- MIDI: 7-bit CC, notes, program change, pitch bend, channel pressure, feedback from incoming MIDI, MIDI Learn and a simple monitor (`MVP`); 14-bit CC, NRPN/RPN, SysEx, polyphonic aftertouch and real-time messages (`V1`).
- Transports: USB, virtual ports, network session and BLE central (`MVP`); BLE peripheral (`V1`).
- Projects are documented JSON files with a published schema, with a project library, autosave, import and export (`MVP`).

## What it will not do

- No custom desktop bridge or companion app, no Max for Live devices, no VST plug-ins. DAW support is limited to the controller scripts in `integrations/`; the AUv3 MIDI plug-in on iPadOS is the only plug-in format.
- No audio processing or streaming.
- No cloud backend, mandatory registration or user accounts, marketplace or subscriptions.
- No automatic retrieval of parameter names from a DAW.
- No OSC or other non-MIDI protocols.

## Technology

| Area | Choice |
|---|---|
| Language, build | C++20, CMake |
| Framework | JUCE 9, pinned, confined to adapter modules |
| Core | Pure ISO C++20 in separate modules |
| Project storage | nlohmann/json |
| Tests | Catch2 v3 and CTest |

The architecture is ports and adapters: dependencies point inward, and the build enforces it.

## Documentation

| Document | Contents |
|---|---|
| [`docs/USER_GUIDE.md`](docs/USER_GUIDE.md) | How to use the app, with screenshots |
| [`docs/PRD.md`](docs/PRD.md) | Product requirements, release definitions, out of scope |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Technology verdict, modules, dependency rules, ports |
| [`docs/DATA_MODEL.md`](docs/DATA_MODEL.md) | Project file format, validation, versioning, in-memory types |
| [`docs/MIDI_SPEC.md`](docs/MIDI_SPEC.md) | MIDI behaviour, wire encoding, value pipeline, feedback |
| [`docs/UI_UX_SPEC.md`](docs/UI_UX_SPEC.md) | Screens, gestures and interaction rules |
| [`docs/DESIGN_SYSTEM.md`](docs/DESIGN_SYSTEM.md) | Design tokens, theme, control anatomy and states |
| [`docs/PLATFORM_SUPPORT.md`](docs/PLATFORM_SUPPORT.md) | What each platform and MIDI transport supports |
| [`docs/ROADMAP.md`](docs/ROADMAP.md) | Stages, gates G1–G7 and decision points |
| [`docs/BACKLOG.md`](docs/BACKLOG.md) | Epics and tasks, each a work order for one agent session |
| [`docs/TESTING.md`](docs/TESTING.md) | Test strategy, definition of done, gate procedures, device scenarios |
| [`docs/RISKS.md`](docs/RISKS.md) | Risk register and open questions for the owner |
| [`docs/BRIEF.md`](docs/BRIEF.md) | The original project brief (in Czech) |
| [`docs/schema/project.schema.json`](docs/schema/project.schema.json) | JSON Schema of the project file |
| [`docs/examples/`](docs/examples/) | Example project files |
| [`AGENTS.md`](AGENTS.md) | Entry point and working rules for AI coding agents |

Suggested reading order: PRD, then ARCHITECTURE, then ROADMAP, then the rest as needed.

## For AI coding agents

Start with [`AGENTS.md`](AGENTS.md). Take tasks from [`docs/BACKLOG.md`](docs/BACKLOG.md) in order.

## Project file format

Projects are single JSON files. The schema is [`docs/schema/project.schema.json`](docs/schema/project.schema.json) and examples are in [`docs/examples/`](docs/examples/). The format is specified in [`docs/DATA_MODEL.md`](docs/DATA_MODEL.md) so that external tools can generate projects.

## Open decisions

The open questions are in [`docs/RISKS.md`](docs/RISKS.md); the licensing ones are questions 2 to 4: written confirmation of the JUCE terms for a public repository (not obtained), the JUCE tier, and outside contributions ([`docs/LICENSING.md`](docs/LICENSING.md)).

## Install on iPhone/iPad (AltStore or SideStore)

Free, no developer account of yours needed beyond a normal Apple ID. Needs iOS/iPadOS 16 or later.

1. Install AltStore Classic on the device: [official guide for macOS](https://faq.altstore.io/altstore-classic/how-to-install-altstore-macos) (AltServer on a Mac or Windows PC, plug in the device, Wi-Fi sync, trust the profile).
2. On iOS/iPadOS 16 and later, turn on Developer Mode: Settings → Privacy & Security → Developer Mode (the device restarts).
3. In AltStore open Sources → `+` and add `https://github.com/narilll/MidiSurface/releases/latest/download/source.json`. Install MidiSurface from there.
4. Apps signed with a free Apple ID expire after 7 days. AltStore refreshes them in the background while AltServer runs on the same Wi-Fi; refresh by hand in AltStore if the app stops opening. A free Apple ID allows 3 active sideloaded apps and 10 App IDs per 7 days; MidiSurface takes one active app and 2 App IDs (the app and its plug-in). AltStore itself also takes an active-app slot.
5. The AUv3 MIDI plug-in comes with the app. If you installed MidiSurface with Xcode before, delete that copy first: two copies register the same plug-in twice.

**Without a computer running all the time: SideStore.** SideStore is a fork of AltStore that signs and refreshes apps on the device itself. You need a computer once, for the initial install and its pairing file ([official guide](https://docs.sidestore.io/docs/installation/prerequisites)); after an iOS update or reset the pairing file may need replacing, again with a computer. Refreshing needs SideStore's on-device VPN (WireGuard, LocalDevVPN or StosVPN) switched on. Then add the same source as in step 3 and install MidiSurface. The 7-day expiry and the free Apple ID limits of step 4 still apply. SideStore depends on that VPN and on a public anisette server for the Apple ID sign-in; when either is down, sign-in or install fails (for example `ADI native error -45063` or a 503 from Apple). The MidiSurface source loads in SideStore; a full install through it is not yet verified, so prefer AltStore Classic if you have a Mac.

The binary includes JUCE, used under the JUCE 9 End User Licence Agreement. Apache-2.0 covers MidiSurface's own source only and grants no rights to JUCE. The notices are in Settings → Open-source licences.

## Releasing (owner)

Run `DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer tools/release_altstore.sh`. It builds the iOS Release app with signing off, ad-hoc signs the appex and the app with their entitlements, and writes `dist/MidiSurface-<version>.ipa`, `dist/source.json` and `dist/AppIcon.png` (`dist/` is git-ignored). It publishes nothing: it prints the `gh release create` command, which you run yourself. Merge to `main` first and run it from a clean tree: it refuses uncommitted changes and prints `gh release create v<version> --target <commit>`, so the tag points at the exact commit the binary was built from. Before it, bump `MS_APP_VERSION` in `app/CMakeLists.txt` and fill the release record in `docs/LICENSING.md` §5. The bundle ID `io.github.narilll.midisurface` must never change after the first release.

## DAW scripts

Scripts for the built-in Live Set template: [`integrations/bitwig`](integrations/bitwig/README.md) (Bitwig Studio controller script) and [`integrations/ableton`](integrations/ableton/README.md) (Ableton Live MIDI Remote Script, unverified). For the built-in Reason template: [`integrations/reason`](integrations/reason/README.md) (Reason Remote codec and maps, unverified).

## Licence

The project's own code is licensed under Apache-2.0; see [`LICENSE`](LICENSE) and [`docs/LICENSING.md`](docs/LICENSING.md), which also lists the dependency licences. Building the app needs your own JUCE licence; this is not legal advice.
