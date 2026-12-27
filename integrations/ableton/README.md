# MidiSurface Live Set → Ableton Live (MIDI Remote Script)

Drives Live from MidiSurface's built-in **Live Set** template (pages Perform / Tracks / Play), with value feedback.
**Unverified in a running Live.** The script is written against the `_Framework` (Live 11/12, Python 3), its names are checked against the compiled `_Framework` of Live 12.4.17, and it is exercised only with a stub (`python3 integrations/ableton/test/selfcheck.py`). Expect a first-run fix or two.

After updating the scripts, use the restored Live Set (MidiSurface library menu "…" → Restore built-in projects) and delete the old copy: its FX, Filter XY, Returns and Cue controls send CCs that now mean navigation, Undo/Redo and Stop clips.

## Install
1. Copy the `MidiSurfaceLiveSet` folder into `~/Music/Ableton/User Library/Remote Scripts/`; restart Live.
2. Settings (Live 11: Preferences) → Link, Tempo & MIDI → Control Surface: **MidiSurfaceLiveSet**; Input and Output: the MidiSurface port.
3. On that input port turn **Track** on (Play page notes → armed track) and, if you want to map further controls by hand, **Remote** on.

## Channel
The template uses MIDI channel 2 (`kChannel = 2`, 1-based; MIDI_SPEC: wire nibble = channel − 1) → status `0xB1`; the script uses 0-based channel 1. Toggles send 127 = on / 0 = off as state.

## Mapping (CC on channel 2)
| Template | CC | Live |
|---|---|---|
| Play, Stop, Tap | 14, 15, 20 | start, stop, tap tempo (no light feedback: MidiSurface's duplicate filter would swallow the next press) |
| Rec, Overdub, Loop, Metronome (toggles) | 16, 17, 18, 19 | `song.record_mode` (arrangement record), `song.overdub`, `song.loop`, `song.metronome` (lit) |
| Tempo −/+ | 21, 22 | tempo ∓1 BPM (20–999) |
| Macro 1–8 | 23–30 | first 8 parameters of the selected device (blue hand) |
| Track ‹ / › | 31, 32 | select previous / next track (visible tracks, then returns, then master) |
| Device ‹ / › | 33, 34 | select previous / next device of the selected track (top level) |
| Page ‹ / › | 35, 36 | device bank prev / next (`DeviceComponent.set_bank_nav_buttons`; the light update is disabled: no light on momentary buttons) |
| Undo, Redo | 37, 38 | `song.undo()` / `song.redo()` when possible |
| Stop clips | 39 | `song.stop_all_clips()` |
| Selected track Volume / Pan / Send A / Send B | 58 / 59 / 60 / 61 | `MixerComponent.selected_strip()` (follows the selected track) |
| Scene 1–8 | 110–117 | `song.scenes[i].fire()` |
| Crossfader | 41 | master crossfader |
| Volume / Pan / Send A / Send B 1–8 | 42–49 / 50–57 / 70–77 / 78–85 | tracks 1–8 (visible tracks, no scrolling) |
| Mute / Solo / Arm 1–8 (toggles) | 86–93 / 94–101 / 102–109 | track state, echoed back (arm only where armable) |

CC 40 is unused. Play page notes, pitch bend and CC 1 reach the armed track via the Track input.

## Notes and limitations
- Volume: the template's dB readout uses Live's curve (CC 108 ≈ 0 dB), so linear CC → Live's own mapping matches.
- No track bank scrolling (the template has no bank buttons): always tracks 1–8.
- Toggle state is polled every ~100 ms (`update_display`), so lit state lags slightly; faders/knobs get framework feedback.
- Direct state setting ignores Live's exclusive-solo / exclusive-arm preferences (the framework's own strips honour them).
- API names (`DeviceComponent` kwarg, crossfader setter, `set_bank_nav_buttons`, `selected_strip`, `_update_device_bank_nav_buttons`, `component_guard` forwarding) were checked against decompiled Live 11/12 and the compiled Live 12.4.17 `_Framework`; the song calls (`select_device`, `stop_all_clips`, `can_undo`/`can_redo`, `scenes[i].fire`) against Live's shipped scripts. None was run.
- Momentary buttons act on the 0 → >0 edge only.
- Unverified: first load in Live, Device ‹ / › moving the blue hand so Macros follow, Page ‹ / › stepping on the first press, the selected-track strip and track strip 1 both mapping the same parameter, reading reading `arm` on group tracks (guarded by `can_be_armed`), feedback timing.
