# Device tests 2026-12-27 — iPad, Scenes

| Field | Value |
|---|---|
| Device model, OS version | |
| Peer devices (model, OS) | |
| USB MIDI device (model) | |
| Commit, preset, configuration | `eb93dbe` on `fast/scenesplay` (the commit after it only edits this field; record the hash installed), `ios-device`, Debug (build: `MS_DEVELOPMENT_TEAM=<team id> MS_BUNDLE_ID=<unique id> DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer cmake --preset ios-device`, then Run from `build/ios-device/MidiSurface.xcodeproj`) |
| Profile expiry | |
| Tested by | |

Scenes (fast3 design). Not DT-numbered: the fast track adds them as SC1 to SC3. Use a project with a "Scene morph" control and a few faders.

| Step | What to do | Result (PASS / FAIL / BLOCKED / N/A) | Notes, deviations, issue links |
|---|---|---|---|
| SC1 | Perform mode: set the faders low, tap slot 1 (it fills); set them high, tap slot 2. Tap slot 1 with the crossfader at the left (it becomes B), then tap slot 2 with the crossfader at the right (it becomes A) as the "A"/"B" tags show. Long-press slot 2: Overwrite and Delete appear; Delete empties the slot | | |
| SC2 | Slots 1 (A) and 2 (B) filled and different: drag the crossfader slowly; the faders move between their two scene values and the Live view or MIDI monitor shows one message per fader per step; nothing is sent while the crossfader rests | | |
| SC3 | Hold one fader with a finger while the other hand moves the crossfader: the held fader keeps its value and sends nothing from the morph; the other faders follow; releasing it leaves it where it is | | |
