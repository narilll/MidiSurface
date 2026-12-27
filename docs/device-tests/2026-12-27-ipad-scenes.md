# Device tests 2026-12-27 — iPad, Scenes

| Field | Value |
|---|---|
| Device model, OS version | |
| Peer devices (model, OS) | |
| USB MIDI device (model) | |
| Commit, preset, configuration | `c2f09eb` (scenes v2; the last code commit, the commit after it only edits docs and this field; record the hash installed), `ios-device`, Debug (build: `MS_DEVELOPMENT_TEAM=<team id> MS_BUNDLE_ID=<unique id> DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer cmake --preset ios-device`, then Run from `build/ios-device/MidiSurface.xcodeproj`) |
| Profile expiry | |
| Tested by | |

Scenes (fast3 design, v2). Not DT-numbered: the fast track adds them as SC1 to SC4. Use a project with a "Scene morph" control and a few faders (Live Set, Perform page).

| Step | What to do | Result (PASS / FAIL / BLOCKED / N/A) | Notes, deviations, issue links |
|---|---|---|---|
| SC1 | Perform mode: set the faders low, tap slot A (it fills and gets the ring; nothing is sent). Move a fader: slot A keeps the new value without any extra tap. Tap slot B (new scene stored from the current values, ring moves to B), move a fader. Tap slot B again: the ring goes away and a fader move changes no scene | | |
| SC2 | With A selected, tap slot B (stored) then tap slot A: the faders jump to scene A's values and send MIDI. Long-press slot B: only "Clear" appears; Clear empties the slot (and removes the ring if it was selected) | | |
| SC3 | Tap the left end of the crossfader: a list of the stored scenes by letter; pick one, the end shows its letter and the slot is tagged "L". Do the same on the right end ("R"). Nothing moves or is sent until the crossfader moves. Drag the crossfader slowly: the faders move between the two scenes, one message per fader per step; nothing is sent while it rests | | |
| SC4 | Hold one fader with a finger while the other hand moves the crossfader: the held fader keeps its value and sends nothing from the morph; the other faders follow; releasing it leaves it where it is. With a scene selected, the morph does not change any stored scene | | |
