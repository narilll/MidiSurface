# Reason Remote codec for the Reason template

`Remote/` holds a Reason Remote codec and two maps for MidiSurface's built-in **Reason** template (Perform / Mixer / Play). The template uses MIDI channel 2 (wire status `B1` CC, `E1` pitch bend, `91`/`81` notes). The CC tables are in `docs/superpowers/specs/2026-12-28-reason-template-design.md`; the codec files carry the same numbers.

Two surfaces, each on its own MIDI port. Reason flags two surfaces on the same port as a conflict (yellow triangle) and uses only one of them, so the mixer needs a second port carrying the same stream:

| Surface | Follows | Has keyboard | Handles |
|---|---|---|---|
| **MidiSurface Reason** | the sequencer's selected track | yes | transport, navigation, device knobs/buttons, notes, pitch, mod |
| **MidiSurface Reason Mixer** | locked to the **Master Section** | no | 8 mixer channels with bank, master level |

## Install (macOS)
1. Quit Reason.
2. Copy the contents of `Remote/` (the `Codecs` and `Maps` folders) into `~/Library/Application Support/Propellerhead Software/Remote/` (merge with what is there). Two reference projects document this user path (Komplete Kontrol, Micro Midi); the system-wide `/Library/Application Support/Propellerhead Software/Remote/` is the alternative if Reason does not pick the user folder up. Newer Reason versions may use `~/Library/Application Support/Reason Studios/Remote` instead (not checked here); if the codec does not show up, try that folder.
   ```
   cp -R "integrations/reason/Remote/" "$HOME/Library/Application Support/Propellerhead Software/Remote/"
   ```
   This creates `Codecs/Lua Codecs/MidiSurface/` (`MidiSurface.luacodec`, two `.lua`) and `Maps/MidiSurface/` (two `.remotemap`).
3. Start Reason → Settings → MIDI (Preferences → Control Surfaces in older versions) → **Add manually**:
   - Manufacturer **MidiSurface**, model **MidiSurface Reason**, In port **MidiSurface**, Out port **MidiSurface**.
   - MidiSurface on an iPad reaches the Mac over network MIDI: pick the Mac's network session port (Audio MIDI Setup → Network, e.g. "Network Session 1") instead of **MidiSurface**. The **MidiSurface** port exists only when the app runs on the same Mac.
   - Mixer, iPad only: in Audio MIDI Setup → Network add a second session (+ under My Sessions), enable it, select the iPad in Directory and press Connect. The iPad's one network session then feeds both Mac sessions with the same messages; each codec takes only its own CCs. Restart Reason so it sees the new port, then add model **MidiSurface Reason Mixer** with In and Out on the second session's port (e.g. "Network Session 2"). Not tested in Reason yet.
   - With the app on the same Mac there is one virtual port only, so the Mixer surface has no port of its own; leave it out.
4. Set **MidiSurface Reason** as the Master Keyboard (Settings → MIDI → Control Surfaces: tick *Use with Master Keyboard*, i.e. make it the Master Keyboard Input). Without it the Play page's notes, Pitch and Mod do not reach the selected track.
5. Lock the Mixer surface to the Master Section: right-click the Master Section in the Rack or Sequencer → *Lock Control Surface to Master Section* → MidiSurface Reason Mixer.
6. If a port used by these surfaces is ticked under *Easy MIDI Inputs*, untick it (otherwise Reason also plays the notes and CCs directly).
7. In MidiSurface open the Reason template and set its Output to the port chosen in step 3 (the virtual port on the Mac, the network session from an iPad).

## Mapping
**MidiSurface Reason** (Reason Document, Master Keyboard, device scopes)

| Template | Reason item |
|---|---|
| Play, Stop (14, 15; momentary) | Play, Stop |
| Rec, Precount, Loop, Click (16-19; toggles) | Record, Precount On/Off, Loop On/Off, Click On/Off |
| Tap (20) | Tap Tempo |
| Tempo -, Tempo + (21, 22) | Tempo BPM, delta -1 / +1 per press |
| Device knob 1-8 (23-30; XY pad = knobs 1, 2) | rotaries of the current device page |
| Device button 1-8 (110-117; toggles) | buttons of the current device page |
| Track ‹ / › (31, 32) | Target Previous / Next Track |
| Patch ‹ / › (33, 34) | Select Prev / Next Patch for Target Device |
| Page ‹ / › (35, 36) | previous / next page of the current device (no wrap) |
| Undo, Redo (37, 38) | Undo, Redo |
| Bar ‹ / › (39, 40) | Bar Position Down / Up |
| New Dub, New Alt (58, 59) | New Overdub, New Alternative Take |
| Play page: notes, pitch bend, CC 1 | Master Keyboard: Keyboard, Pitch Bend, Mod Wheel |

**MidiSurface Reason Mixer** (Reason Master Section)

| Template | Reason item |
|---|---|
| Level 1-8 (42-49), Pan 1-8 (50-57) | Channel N Level, Channel N Pan |
| FX1 1-8 (70-77), FX2 1-8 (78-85) | Channel N FX1 / FX2 Send Level |
| Mute 1-8 (86-93), Solo 1-8 (94-101; toggles) | Channel N Mute, Solo |
| Bank ‹ / › (102, 103) | Previous / Next 8 Remote Base Channel |
| Master (104) | Master Level |
| All Mutes Off, All Solo Off (105, 106) | All Mutes Off, All Solo Off |

Buttons marked *toggle*: whatever value arrives, the codec sends Reason a press (1) then a release (0), so one tap is one Reason press; Reason's real state comes back as 127 / 0. Levels are a plain 0-127 fader (no dB curve).

## Curated devices
Up to 4 pages of 8 knobs + 8 buttons each, switched with Page ‹ / ›: **Combinator** (macros 1-32), **Europa**, **Thor**, **Subtractor**, **Grain**, **Mimic**, **Kong** (drums 1-8: Level, Pan, Pitch, Decay; buttons DM/FX1/FX2 On), **Redrum** (drums 1-8: Level, Pan, Send 1, Pitch; buttons select drum), **ID8** (2 pages), **Main Mixer Channel** (Level/Pan/Width/FX sends; EQ; dynamics; all 8 sends). Buttons are only mapped to items that look like on/off switches; otherwise they are left free. The exact items are in `Remote/Maps/MidiSurface/MidiSurface Reason.remotemap`.

**Other devices, VSTs and Rack Extensions:** Remote has no generic scope, so wrap the device in a **Combinator** and assign its Rotary 1-32 / Button 1-32 to the parameters you want; the Combinator pages then cover it.

## Limitations
- No clip launcher, scenes, crossfader, per-channel arm or text display in Remote.
- Devices outside the list above do nothing until wrapped in a Combinator.
- Every button has an auto output of Reason's value (127 / 0), so Play, Stop and the like follow Reason's state where the mapped item has one (Play and Stop show Reason's transport); items without a state (Undo, navigation, page) stay at 0.
- Page switching does not wrap.
- Kong and Redrum cover drums 1-8 only (Kong drums 9-16 and Redrum drums 9-10 are not mapped).

## Not verified in Reason yet
Nothing here has run inside Reason (no Lua or Reason on the build machine). Check these first:
- **Mixer on a second network session:** Reason 14 marks two surfaces on one port as a conflict (its own message: "Some of the control surfaces use the same MIDI ports"), so the mixer takes a second Mac network session connected to the same iPad. That one iPad session feeds two Mac sessions is not tested.
- **Item names** come from third-party maps (8mu, KeyLab mk3, Livid, Looptimus, Komplete Kontrol), not from the official SDK; a wrong name makes Reason report a map error at load.
- **Press pulse** for toggles: `handle_input` value 1 then 0 from one callback. No reference does that (the Looptimus codec sends its two values as separate events). Fallback to try if the toggles do not register: send value 1 only, as `AkaiFireReasonRemoteCodec/Fire.lua:160-175` does.
- **Master Keyboard setup:** that MidiSurface Reason as Master Keyboard Input delivers the notes, pitch and mod to the selected track.
- **Tempo -/+:** a delta item on Tempo BPM with ±1 per press (as KeyLab mk3 maps its tempo encoder); the step size in Reason is unknown.
- Page group switching (copied from the 8mu map) and the default page after a device change.

## Self-check
`python3 -I integrations/reason/test/selfcheck.py` cross-checks the CC tables, items, auto inputs/outputs and map lines, and that each `.lua` has balanced `function/if/for/while … end` blocks. It does not run Lua and is not part of ctest.
