# Bitwig Studio script for the Live Set template

`MidiSurfaceLiveSet.control.js` lets MidiSurface's built-in **Live Set** template (Perform / Tracks / Play) drive Bitwig Studio and show Bitwig's values back on the controls. The template uses MIDI channel 2 (wire status `B1`/`81`/`91`/`E1`); the CC map is the table at the top of the script.

## Install
1. Copy `MidiSurfaceLiveSet.control.js` to `~/Documents/Bitwig Studio/Controller Scripts/MidiSurface/`.
2. Bitwig → Settings → Controllers → Add → vendor **MidiSurface**, **MidiSurface Live Set**. If it is not auto-detected, pick the MidiSurface virtual port (named `MidiSurface`) as input and output.
3. Open the Live Set template in MidiSurface (its MIDI output goes to the same virtual port).

## Mapping
| Template | Bitwig |
|---|---|
| Play, Stop (CC 14, 15) | transport play, stop (momentary buttons: no light) |
| Rec, Overdub, Loop, Metronome (16-19, toggles) | arranger record, clip-launcher overdub, arranger loop, metronome | clip-launcher overdub, arranger loop, metronome |
| Tap, Tempo -, Tempo + (20-22) | tap tempo, tempo -1 / +1 BPM |
| Macro 1-8 (23-30) | remote controls of the selected device (cursor track → cursor device, 8 parameters) |
| FX Reverb / Delay / Repeat / Filter (33-36), Filter X/Y (31, 32), Cue (39) | user controls 1-7 of this controller (see below) |
| Return A, Return B (37, 38) | volume of effect tracks 1, 2 |
| Master (40) | master volume |
| Crossfader (41) | transport crossfade |
| Tracks page: Volume 42-49, Pan 50-57, Send A 70-77, Send B 78-85, Mute 86-93, Solo 94-101, Arm 102-109 | tracks 1-8: volume, pan, send 1, send 2, mute, solo, record-arm |
| Play page: notes, pitch bend, CC 1 | note input "MidiSurface Play" (channel 2 only); the script's CCs are not passed on |

Every observed change in Bitwig (except Play, Stop, Tap, Tempo -/+) is sent back as the same CC (0-127).

## User controls (FX, Filter XY, Cue)
Bitwig has no natural target for these. They appear as user controls labelled "FX Reverb", …, "Cue". In Bitwig, right-click the parameter, choose Bitwig's learn / controller-assignment entry, then move the MidiSurface control (exact menu wording not yet checked in Bitwig).

## Limitations
- **No bank scrolling:** the Tracks page is fixed on the first 8 tracks (the template has no bank buttons).
- **Volume curve:** track volume, Return A/B and Master follow Live's dB curve (CC 108 = 0 dB), assuming Bitwig's amplitude is 2·v³ (v = normalised value), fitted to one measurement (0 dB showed +1.8 dB with a linear map). Upgrade path: measure more points in Bitwig.
- **Overdub** is the clip-launcher overdub toggle, not arranger overdub.
- Pan: CC 64 snaps to centre; other values map linearly.
- Play, Stop, Tap and Tempo -/+ have no light (momentary buttons).
- The Tracks page follows Bitwig's first 8 main tracks (effect tracks and master are skipped); Mute, Solo and Arm show 0 on strips without a track.
- Not verified inside Bitwig yet; see "Self-check".

## Self-check
`node integrations/bitwig/test/selfcheck.mjs` runs the script against a mock `host` (no Bitwig needed). It is not part of ctest.
