# MidiSurface Live Set → Ableton Live (MIDI Remote Script)

Drives Live from MidiSurface's built-in **Live Set** template (pages Perform / Tracks / Play), with value feedback.
**Unverified:** Live is not installed on the dev machine; the script is written against the `_Framework` (Live 11/12, Python 3) and only checked with a stub (`python3 integrations/ableton/test/selfcheck.py`). Expect a first-run fix or two.

## Install
1. Copy the `MidiSurfaceLiveSet` folder into `~/Music/Ableton/User Library/Remote Scripts/`; restart Live.
2. Settings (Live 11: Preferences) → Link, Tempo & MIDI → Control Surface: **MidiSurfaceLiveSet**; Input and Output: the MidiSurface port.
3. On that input port turn **Track** on (Play page notes → armed track) and **Remote** on (needed for Cmd-M mapping below).

## Channel
The template uses MIDI channel 2 (`kChannel = 2`, 1-based; MIDI_SPEC: wire nibble = channel − 1) → status `0xB1`; the script uses 0-based channel 1. Toggles send 127 = on / 0 = off as state.

## Mapping (CC on channel 2)
| Template | CC | Live |
|---|---|---|
| Play, Stop, Tap | 14, 15, 20 | start, stop, tap tempo (no light feedback: MidiSurface's duplicate filter would swallow the next press) |
| Rec, Overdub, Loop, Metronome (toggles) | 16, 17, 18, 19 | `song.record_mode` (arrangement record), `song.overdub`, `song.loop`, `song.metronome` (lit) |
| Tempo −/+ | 21, 22 | tempo ∓1 BPM (20–999) |
| Macro 1–8 | 23–30 | first 8 parameters of the selected device (blue hand) |
| Return A / B | 37, 38 | return tracks 1 / 2 volume |
| Cue / Master | 39, 40 | master cue volume / master volume |
| Crossfader | 41 | master crossfader |
| Volume / Pan / Send A / Send B 1–8 | 42–49 / 50–57 / 70–77 / 78–85 | tracks 1–8 (visible tracks, no scrolling) |
| Mute / Solo / Arm 1–8 (toggles) | 86–93 / 94–101 / 102–109 | track state, echoed back (arm only where armable) |

**Map by hand** (Cmd-M MIDI Map mode, the script does not claim them): FX Reverb/Delay/Repeat/Filter (CC 33–36), Filter XY (CC 31 x, 32 y). Play page notes, pitch bend and CC 1 reach the armed track via the Track input.

## Notes and limitations
- Volume: the template's dB readout uses Live's curve (CC 108 ≈ 0 dB), so linear CC → Live's own mapping matches.
- No track bank scrolling (the template has no bank buttons): always tracks 1–8.
- Toggle state is polled every ~100 ms (`update_display`), so lit state lags slightly; faders/knobs get framework feedback.
- Direct state setting ignores Live's exclusive-solo / exclusive-arm preferences (the framework's own strips honour them).
- Unmapped CC 31–36 (FX, Filter XY) also reach the armed track's instrument when Track input is on.
- API names (`DeviceComponent` kwarg, prehear/crossfader setters, `component_guard` forwarding) were checked against decompiled Live 11/12 `_Framework`, not run.
- Unverified: first load in Live, reading `arm` on group tracks (guarded by `can_be_armed`), feedback timing.
