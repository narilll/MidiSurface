# Device tests 2026-12-27 — iPad, Scenes

| Field | Value |
|---|---|
| Device model, OS version | |
| Peer devices (model, OS) | |
| USB MIDI device (model) | |
| Commit, preset, configuration | `0bba273` (scenes v2 fix round 1, the last code commit; later commits only edit docs; record the hash installed), `ios-device`, Debug (build: `MS_DEVELOPMENT_TEAM=<team id> MS_BUNDLE_ID=<unique id> DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer cmake --preset ios-device`, then Run from `build/ios-device/MidiSurface.xcodeproj`) |
| Profile expiry | |
| Tested by | |

Scenes (fast3 design, v2). Not DT-numbered: the fast track adds them as SC1 to SC5. Use a project with a "Scene morph" control and a few faders (Live Set, Perform page).

| Step | What to do | Result (PASS / FAIL / BLOCKED / N/A) | Notes, deviations, issue links |
|---|---|---|---|
| SC1 | Perform mode: set the faders low, tap slot A (it fills and gets the ring; nothing is sent). Move the faders high. Tap slot B (a new scene stored from the current values, the ring moves to B) and move the faders to a third position. Tap slot A: the faders jump back to the high values (A saved them as you moved them while A was selected, with no extra tap). Tap slot A again: the ring goes away | | |
| SC2 | With nothing selected, move the faders elsewhere: tap A, then B, then A: the faders jump to A's, B's and A's values, MIDI is sent on each jump, and none of the scenes changed by what you moved before. With B selected, move a fader, deselect, move it elsewhere, tap B: it jumps back to where you left it while B was selected | | |
| SC3 | Tap the bordered cell at the left end of the crossfader: a list of the stored scenes by letter with the current one ticked. Pick one: the end shows its letter and the slot is tagged "L". Do the same on the right end ("R"). Nothing moves or is sent until the crossfader moves. Drag the crossfader slowly: the faders move between the two scenes, one message per fader per step; nothing is sent while it rests | | |
| SC4 | Hold one fader with a finger while the other hand moves the crossfader: the held fader keeps its value and sends nothing from the morph; the other faders follow; releasing it leaves it where it is. With a scene selected, moving the crossfader changes no stored scene: deselect and tap that scene, its values are the ones you set by hand | | |
| SC5 | Last: long-press a stored slot: only "Clear" appears; Clear empties the slot (and removes the ring if it was selected). Tap the slot again: it stores the current values | | |
