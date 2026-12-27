# Device tests 2026-12-27 — iPad, AltStore install

| Field | Value |
|---|---|
| Device model, OS version | |
| Peer devices (model, OS) | |
| USB MIDI device (model) | |
| Commit, preset, configuration | commit the IPA was built from (`tools/release_altstore.sh` prints it; record it), `ios-altstore` (the script's own build directory), Release, ad-hoc signed IPA, installed through AltStore Classic. Delete any Xcode-installed copy of MidiSurface first |
| Profile expiry | |
| Tested by | |

AltStore release (fast3). Not DT-numbered: the fast track adds them as AS1 to AS6. Needs AltServer on the Mac, Developer Mode on the iPad, and AUM (or another AUv3 MIDI host).

| Step | What to do | Result (PASS / FAIL / BLOCKED / N/A) | Notes, deviations, issue links |
|---|---|---|---|
| AS1 | In AltStore: Sources → `+` → `https://github.com/narilll/MidiSurface/releases/latest/download/source.json`. MidiSurface is listed with its permissions and no "Undeclared Permissions" alert. Install it | | |
| AS2 | Launch MidiSurface from the home screen: it opens into the Project Library without a sign-in or network prompt | | |
| AS3 | Save a page or project in the app. In AUM add the MidiSurface AUv3 MIDI plug-in: AUM lists it, and Settings inside the plug-in does **not** show "Library not shared with the app" (this checks the `ALTAppGroups` lookup) | | |
| AS4 | The page saved in the app (AS3) appears in the plug-in; a page saved in the plug-in appears in the app after reopening | | |
| AS5 | BLE pairing, the network MIDI session and the virtual ports behave as under the Personal Team (DT-05, DT-06, DT-09 in short) | | |
| AS6 | Note the expiry shown by AltStore (7 days). Refresh in AltStore before it ends and confirm the app and the library survive | | |
