# Bitwig Studio script for the Live Set template

`MidiSurfaceLiveSet.control.js` lets MidiSurface's built-in **Live Set** template (Perform / Tracks / Play) drive Bitwig Studio and show Bitwig's values back on the controls. The template uses MIDI channel 2 (wire status `B1`/`81`/`91`/`E1`); the CC map is the table at the top of the script.

## Install
1. Copy `MidiSurfaceLiveSet.control.js` to `~/Documents/Bitwig Studio/Controller Scripts/MidiSurface/`.
2. Bitwig → Settings → Controllers → Add → vendor **MidiSurface**, **MidiSurface Live Set**. If it is not auto-detected, pick the MidiSurface virtual port (named `MidiSurface`) as input and output.
3. Open the Live Set template in MidiSurface (its MIDI output goes to the same virtual port).

After updating the script, use the restored Live Set (MidiSurface library menu "…" → Restore built-in projects) and delete the old copy: its FX, Filter XY, Returns and Cue controls send CCs that now mean navigation, Undo/Redo and Stop clips. Momentary buttons act on the 0 → >0 edge only.

## Mapping
| Template | Bitwig |
|---|---|
| Play, Stop (CC 14, 15) | transport play, stop (momentary buttons: no light) |
| Rec, Overdub, Loop, Metronome (16-19, toggles) | arranger record, clip-launcher overdub, arranger loop, metronome |
| Tap, Tempo -, Tempo + (20-22) | tap tempo, tempo -1 / +1 BPM |
| Macro 1-8 (23-30) | remote controls of the selected device (cursor track → cursor device, 8 parameters) |
| Track ‹ / › (31, 32) | select previous / next track (cursor track) |
| Device ‹ / › (33, 34) | select previous / next device of the cursor track |
| Page ‹ / › (35, 36) | previous / next remote-controls page (no wrap) |
| Undo, Redo (37, 38) | application undo, redo |
| Stop clips (39) | `stop()` on the project's root track group (as Bitwig's Maschine JAM script does); not verified in Bitwig |
| Scene 1-8 (110-117) | launch scenes 1-8 of the main track bank |
| Selected track Volume, Pan, Send A, Send B (58-61) | cursor track volume (Live dB curve), pan (CC 64 = centre), send 1, send 2, with feedback |
| Crossfader (41) | transport crossfade |
| Tracks page: Volume 42-49, Pan 50-57, Send A 70-77, Send B 78-85, Mute 86-93, Solo 94-101, Arm 102-109 | tracks 1-8: volume, pan, send 1, send 2, mute, solo, record-arm |
| Play page: notes, pitch bend, CC 1 | note input "MidiSurface Play" (channel 2 only); the script's CCs are not passed on |

Every observed change in Bitwig (except the momentary buttons: Play, Stop, Tap, Tempo -/+, navigation, Undo/Redo, Stop clips, scenes) is sent back as the same CC (0-127).

## Limitations
- **No bank scrolling:** the Tracks page is fixed on the first 8 tracks (the template has no bank buttons).
- **Volume curve:** track and selected-track volume follow Live's dB curve (CC 108 = 0 dB), assuming Bitwig's amplitude is 2·v³ (v = normalised value), fitted to one measurement (0 dB showed +1.8 dB with a linear map). Upgrade path: measure more points in Bitwig.
- **Overdub** is the clip-launcher overdub toggle, not arranger overdub.
- Pan: CC 64 snaps to centre; other values map linearly.
- Momentary buttons have no light. CC 40 is unused (Returns, Master, Cue, FX and Filter XY are not in the template any more; use Bitwig's own MIDI learn if wanted).
- The Tracks page follows Bitwig's first 8 main tracks (effect tracks and master are skipped); Mute, Solo and Arm show 0 on strips without a track.
- Not verified inside Bitwig yet; see "Self-check".

## Self-check
`node integrations/bitwig/test/selfcheck.mjs` runs the script against a mock `host` (no Bitwig needed). It is not part of ctest.
