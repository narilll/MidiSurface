# Reason Remote codec for the Reason template

`Remote/` holds a Reason Remote codec and two maps for MidiSurface's built-in **Reason** template (Perform / Mixer / Play). The template uses MIDI channel 2 (wire status `B1` CC, `E1` pitch bend, `91`/`81` notes). The CC tables are in `docs/superpowers/specs/2026-12-28-reason-template-design.md`; the codec files carry the same numbers.

Two surfaces share the one **MidiSurface** port:

| Surface | Follows | Has keyboard | Handles |
|---|---|---|---|
| **MidiSurface Reason** | the sequencer's selected track | yes | transport, navigation, device knobs/buttons, notes, pitch, mod |
| **MidiSurface Reason Mixer** | locked to the **Master Section** | no | 8 mixer channels with bank, master level |

## Install (macOS)
1. Quit Reason.
2. Copy the contents of `Remote/` (the `Codecs` and `Maps` folders) into `~/Library/Application Support/Propellerhead Software/Remote/` (merge with what is there). Two reference projects document this user path (Komplete Kontrol, Micro Midi); the system-wide `/Library/Application Support/Propellerhead Software/Remote/` is the alternative if Reason does not pick the user folder up.
   ```
   cp -R "integrations/reason/Remote/" "$HOME/Library/Application Support/Propellerhead Software/Remote/"
   ```
   This creates `Codecs/Lua Codecs/MidiSurface/` (`MidiSurface.luacodec`, two `.lua`) and `Maps/MidiSurface/` (two `.remotemap`).
3. Start Reason → Settings → MIDI (Preferences → Control Surfaces in older versions) → **Add manually**:
   - Manufacturer **MidiSurface**, model **MidiSurface Reason**, In port **MidiSurface**, Out port **MidiSurface**.
   - Again: model **MidiSurface Reason Mixer**, the same ports.
4. Lock the Mixer surface to the Master Section: right-click the Master Section in the Rack or Sequencer → *Lock Control Surface to Master Section* → MidiSurface Reason Mixer.
5. If the **MidiSurface** port is ticked under *Easy MIDI Inputs*, untick it (otherwise Reason also plays the notes and CCs directly).
6. In MidiSurface open the Reason template; its MIDI output goes to the same virtual port.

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
| Bar ‹ / › (64, 65) | Bar Position Down / Up |
| New Dub, New Alt (66, 67) | New Overdub, New Alternative Take |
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

Buttons marked *toggle*: whatever value arrives, the codec sends Reason a press then a release, so one tap is one Reason press; Reason's real state comes back as 127 / 0. Levels are a plain 0-127 fader (no dB curve).

## Curated devices
Up to 4 pages of 8 knobs + 8 buttons each, switched with Page ‹ / ›: **Combinator** (macros 1-32), **Europa**, **Thor**, **Subtractor**, **Grain**, **Mimic**, **Kong** (drums 1-8: Level, Pan, Pitch, Decay; buttons DM/FX1/FX2 On), **Redrum** (drums 1-8: Level, Pan, Send 1, Pitch; buttons select drum), **ID8** (2 pages), **Main Mixer Channel** (Level/Pan/Width/FX sends; EQ; dynamics; all 8 sends). Buttons are only mapped to items that look like on/off switches; otherwise they are left free. The exact items are in `Remote/Maps/MidiSurface/MidiSurface Reason.remotemap`.

**Other devices, VSTs and Rack Extensions:** Remote has no generic scope, so wrap the device in a **Combinator** and assign its Rotary 1-32 / Button 1-32 to the parameters you want; the Combinator pages then cover it.

## Limitations
- No clip launcher, scenes, crossfader, per-channel arm or text display in Remote.
- Devices outside the list above do nothing until wrapped in a Combinator.
- A momentary button is not lit; Reason state is shown only for toggles (and knobs).
- Page switching does not wrap and resets to page 1 when the device changes (Reason map group default).
- Kong and Redrum cover drums 1-8 only (Kong drums 9-16 and Redrum drums 9-10 are not mapped).

## Not verified in Reason yet
Nothing here has run inside Reason (no Lua or Reason on the build machine). Check these first:
- **Two surfaces on one port:** Reason may refuse a second surface on the same MIDI port. Fallback: a second virtual port for the mixer (not in the app yet).
- **Item names** come from third-party maps (8mu, KeyLab mk3, Livid, Looptimus, Komplete Kontrol), not from the official SDK; a wrong name makes Reason report a map error at load.
- **Press pulse** for toggles (`handle_input` 1 then 0 on the same time stamp, as in the Looptimus codec).
- **Tempo -/+:** a delta item on Tempo BPM with ±1 per press (as KeyLab mk3 maps its tempo encoder); the step size in Reason is unknown.
- Page group switching (copied from the 8mu map) and the default page after a device change.

## Self-check
`python3 -I integrations/reason/test/selfcheck.py` cross-checks the CC tables, items, auto inputs/outputs and map lines, and that each `.lua` has balanced `function/if/for/while … end` blocks. It does not run Lua and is not part of ctest.
