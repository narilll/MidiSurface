# MidiSurface — Platform Support

This document records what each target platform actually supports for MidiSurface, a standalone MIDI controller app with a user-designed control surface. For each MIDI transport it states what the operating system provides, what JUCE covers, what native code MidiSurface must add, and what remains unproven. It also covers the toolchain, Apple developer accounts, JUCE licensing, and the future Windows and Android platforms. It organises collected evidence and adds no new facts. Anything the evidence could not confirm is listed as unverified and is assigned to a proof-of-concept gate (G1–G7) or a follow-up.

**Status:** Draft 1 — evidence dated 2026-12-20

**Related documents:** PRD.md, ARCHITECTURE.md, MIDI_SPEC.md, TESTING.md, RISKS.md, ROADMAP.md

**Status legend**

| Value | Meaning |
|---|---|
| `Verified (source)` | Read from JUCE source code (tag 9.0.7 / master) during research. |
| `Verified (docs)` | Stated in vendor documentation, release notes or announcements. |
| `Unverified → Gn` | Not confirmed. Not to be treated as fact. Gate `Gn` (or a named follow-up) settles it. |

**Terms used in this document**

- **Transport**: USB, network RTP-MIDI, BLE, virtual port, or IDAM (USB connection between an Apple mobile device and a Mac).
- **Endpoint**: a MIDI input or output that the operating system exposes.
- **Logical port**: the name a project uses (for example `main`). Local device settings map it to endpoints (decision K4). Pairing on reconnect tries the identifier first, then the name.

Release labels follow decision K11: `MVP` (macOS + iPadOS; USB, virtual ports, network session, BLE central), `V1` (adds iPhone, BLE peripheral, App Store preparation), `FUT` (Windows, Android).

---

## 1. Platform tiers and releases

| Platform | Tier | Release | Minimum OS (K12) | Notes |
|---|---|---|---|---|
| iPadOS | Primary | `MVP` | iPadOS 16 (provisional until G2) | First development target, tested on the owner's iPad. |
| macOS | Primary | `MVP` | macOS 12 (provisional until G2) | Also the counterpart for IDAM, network MIDI and BLE verification. |
| iOS (iPhone) | Primary | `V1` | iOS 16 (provisional until G2) | Support is verified after iPad; tested on the owner's iPhone. |
| Windows | Future | `FUT` | not set | Evidence in section 9. |
| Android | Future | `FUT` | not set | JUCE's CMake API does not support Android (section 3). |

The minimum OS values are the owner's proposal (K12). They stay provisional until gate G2 measures rendering on the owner's devices. Xcode 26.x supports deployment targets from iOS/iPadOS 15 and macOS 11, so the proposed minimums are within what the toolchain allows. JUCE 9.0.5 set its default iOS deployment target to 15.0.

**iPad models excluded by iPadOS 16.** Last supported iPadOS per model (secondary sources):

| Last supported iPadOS | Models |
|---|---|
| 15 (excluded by the minimum) | iPad mini 4, iPad Air 2 |
| 16 (still included) | iPad 5th generation, iPad Pro 1st generation |
| 17 | iPad 6th generation, iPad Pro 2nd generation |
| 18 | iPad 7th generation |

**OS adoption as of 2026-06-07:**

| Metric | Share |
|---|---|
| iPadOS 26 on iPads introduced in the last four years | 79% |
| iPadOS 26 on all iPads | 68% |
| iOS 26 on iPhones introduced in the last four years | 86% |
| iOS 26 on all iPhones | 79% |

`Verified (docs)` for the Xcode and JUCE facts; the model table is from secondary sources.

---

## 2. Toolchain

| Item | Decision | Status |
|---|---|---|
| Framework | JUCE 9.0.x, pinned to a tag as a git submodule at `external/JUCE`. Latest stable at the evidence date: 9.0.7 (2026-12-07). | `Verified (docs)` |
| Use of JUCE | Only in the adapters `ms_midi_juce` and `ms_ui_juce` and the composition root `app`. The pure C++20 core has no JUCE dependency. | Plan decision |
| Language and build | C++20, CMake. | `Verified (docs)` |
| iOS generator | Xcode generator. | `Verified (docs)` |
| Developer machine tools | Full Xcode 26 (not only the command-line tools: the iOS simulator and device builds need `xcodebuild` and the iOS SDK). CMake 3.25 or later and Ninja from Homebrew. clang-tidy and clang-format from Homebrew `llvm@22`, because the Xcode tools ship no clang-tidy and one source keeps formatting identical on the developer's Mac and in CI. `llvm-cov` and `llvm-profdata` from the Xcode toolchain, because they must match AppleClang. | Plan decision; confirmed by gate G1 |
| App Store uploads | Since 2026-04-28 they require Xcode 26 or later with the iOS/iPadOS 26 SDK. | `Verified (docs)` |
| Android | JUCE's CMake API documents "Android targets are not currently supported" (Projucer only). No roadmap was found. | `Verified (docs)` |

**Configure and build facts from the JUCE CMake API** (`Verified (docs)`):

| Target | Facts |
|---|---|
| macOS | Standard CMake build. The deployment target is set with `CMAKE_OSX_DEPLOYMENT_TARGET`. |
| iOS simulator | Xcode generator with `-DCMAKE_SYSTEM_NAME=iOS`; build with `-- -sdk iphonesimulator`; no signing required. |
| iOS device | Same generator and system name. Signing uses `CMAKE_XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY` and `CMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM`, possibly with `-allowProvisioningUpdates`. |

`CMAKE_OSX_DEPLOYMENT_TARGET` also sets the minimum iOS version on iOS builds.

**Bundle settings of the `MidiSurface` target** (`app/CMakeLists.txt`, T-008). Bundle identifier `io.github.narilll.midisurface` (owner decision 2026-12-27; final once released, AltStore identifies the app by it), set in exactly one place (`MS_BUNDLE_ID`). Deployment targets (ADR-19, provisional → G2): the root `CMakeLists.txt` sets `CMAKE_OSX_DEPLOYMENT_TARGET` to 12.0 for macOS and 16.0 when `CMAKE_SYSTEM_NAME` is `iOS`, unless the command line gives one. iPad orientations: all four (`IPAD_SCREEN_ORIENTATIONS`); iPhone keeps JUCE's default until the iPhone release. No usage descriptions, background modes or other capabilities yet (E-05). The iOS part is `Unverified → G1` (written without full Xcode).

**JUCE CMake target properties relevant to MidiSurface:** `BLUETOOTH_PERMISSION_ENABLED` / `BLUETOOTH_PERMISSION_TEXT`, `BACKGROUND_AUDIO_ENABLED`, `BACKGROUND_BLE_ENABLED`, `FILE_SHARING_ENABLED`, `DOCUMENT_BROWSER_ENABLED`, `NETWORK_MULTICAST_ENABLED`, `IPHONE_SCREEN_ORIENTATIONS`, `IPAD_SCREEN_ORIENTATIONS`, `TARGETED_DEVICE_FAMILY` (default `1,2`), `REQUIRES_FULL_SCREEN`, `STATUS_BAR_HIDDEN`, `PLIST_TO_MERGE`, `APP_GROUPS_ENABLED`, `ICLOUD_PERMISSIONS_ENABLED`. Keys with no property go through `PLIST_TO_MERGE`.

**Exact commands are confirmed by gate G1** (command-line builds for macOS, iOS simulator and a real device on a free account). The facts above are the starting point, not a tested procedure. Whether the free account permits the device build is `Unverified → G1`/`G6`.

**Test builds.** Forum consensus: build tests as `juce_add_console_app` with Catch2 or `juce::UnitTest`, with shared code in a library instead of linking the GUI app. Pure modules do not need JUCE at all. `Verified (docs)` (forum source).

---

## 3. Transport support matrix

Each cell states what provides the transport and what MidiSurface must add.

| Transport | iPadOS / iOS | macOS | Windows | Android |
|---|---|---|---|---|
| USB | CoreMIDI, class-compliant devices. JUCE API covers it. MidiSurface adds nothing. | CoreMIDI. JUCE API covers it. Nothing to add. | WinMM, WinRT or Windows MIDI Services (WMS) backends in JUCE. Nothing to add. | `android.media.midi` via JUCE. Nothing to add. |
| Network RTP-MIDI | `MIDINetworkSession`. JUCE enables it only in the Simulator. MidiSurface adds native code. | `MIDINetworkSession` (macOS 10.15+), not enabled by JUCE; or the user enables it in Audio MIDI Setup. Native code is optional. | Third-party driver needed; WMS RTP-MIDI is still preview. | Not available. |
| BLE central | `CABTMIDICentralViewController`, wrapped by JUCE's pairing dialogue. MidiSurface adds the plist key. | `CABTLEMIDIWindowController`, wrapped by JUCE's dialogue. MidiSurface adds entitlements for a sandboxed build. | WinRT backend, off by default; no pairing dialogue. | JUCE dialogue (`BluetoothMidiManager`) plus runtime permission. |
| BLE peripheral | `CABTMIDILocalPeripheralViewController`; not in JUCE. MidiSurface adds native code. | API `Unverified → G4`; not in JUCE. | Not available. | Not available (`Unverified` — follow-up research). |
| Virtual ports | JUCE `createNewDevice`. Needs the Audio background capability. | JUCE `createNewDevice`. Nothing to add. | Only through WMS. | API 35+ only, one at a time, manifest entry. |
| IDAM | OS setting; appears as a CoreMIDI endpoint. | Enabled in Audio MIDI Setup; appears as a CoreMIDI endpoint. | Not available. | Not available. |

### 3.1 iPadOS and iOS

Both iPadOS and iOS expose MIDI through CoreMIDI. The JUCE device API (`MidiInput`, `MidiOutput`, and the JUCE 9 UMP `Session`) is a wrapper over it. JUCE 9 `MidiInput`/`MidiOutput` open a UMP `Session` with `PacketProtocol::MIDI_1_0`. All MidiSurface use of the JUCE device API lives in `ms_midi_juce`; Apple-specific native code lives in `ms_platform_apple`.

| Transport | OS facility | JUCE covers | MidiSurface writes (module) | Plist / capability | User steps outside the app | Release | Status |
|---|---|---|---|---|---|---|---|
| USB | CoreMIDI, class-compliant devices | Device listing, open, send, receive, hot-plug (`MidiDeviceListConnection`) | None | None known | Connect the device | `MVP` (iPad), `V1` (iPhone) | `Verified (source)`; real-device behaviour `Unverified → G4` |
| Network RTP-MIDI | `MIDINetworkSession` (`addContact`, `addConnection`, `connections`, `networkName`, `networkPort`). Control port advertised via Bonjour as `_apple-midi._udp`. | Enables the session and sets `MIDINetworkConnectionPolicy_Anyone` only under `TARGET_OS_SIMULATOR` | Session enabling and connection management in `ms_platform_apple` (Objective-C++) | Probably `NSLocalNetworkUsageDescription` and `NSBonjourServices`; whether `MIDINetworkSession` needs them, whether a prompt appears, and whether the multicast entitlement is involved are `Unverified → G4`/`G6` | The peer (for example a Mac) must run a compatible network MIDI session | `MVP` | Facility `Verified (docs)`; plist and entitlement needs `Unverified → G4`/`G6` |
| BLE central | CoreMIDI over Bluetooth, `CABTMIDICentralViewController` | `BluetoothMidiDevicePairingDialogue` (`open`, `isAvailable`) | None beyond configuring the target property | `NSBluetoothAlwaysUsageDescription` (required on iOS 13+), set through `BLUETOOTH_PERMISSION_ENABLED` / `_TEXT` | Put the BLE device in pairing mode | `MVP` | `Verified (source)`; no owned BLE MIDI device, so verified against a Mac peer in `G4` |
| BLE peripheral | `CABTMIDILocalPeripheralViewController` | Not exposed | Native wrapper in `ms_platform_apple` | `NSBluetoothAlwaysUsageDescription`; further needs `Unverified → G4` | The remote host (for example a Mac) connects to MidiSurface | `V1` | Facility `Verified (docs)`; behaviour `Unverified → G4` |
| Virtual ports | CoreMIDI virtual source and destination | `MidiOutput::createNewDevice` / `MidiInput::createNewDevice`. The header notes the "Audio Background Capability" must be enabled. App-created virtual port IDs are hashed from bundle ID, name and direction, so they are stable. | None | `UIBackgroundModes` value `audio` (`BACKGROUND_AUDIO_ENABLED`). Developer reports say `MIDIDestinationCreate` fails with `kMIDINotPermitted` without it. | Other apps on the same device select the port | `MVP` | `Verified (source)` for the call; free-account availability and App Review acceptance for a MIDI-only app `Unverified → G6`; behaviour while backgrounded `Unverified → G5` |
| IDAM | OS-level connection to a Mac; appears as a CoreMIDI endpoint | Treated as any endpoint once present | None known | None known | On the Mac, enable the device in Audio MIDI Setup | `MVP` (no app code; reached through the USB/CoreMIDI path) | Forum reports of it working and of USB-C iPad breakage on macOS 26.4.1; Apple documentation silent. `Unverified → G4` |

**Prior art.** TouchOSC offers ten MIDI connections with selectable ports and Bluetooth MIDI, with an optional desktop helper (TouchOSC Bridge). MIDI Designer Pro X offers network, Bluetooth and USB and a free Mac companion server for direct USB. Knobbler 4 needs a Max for Live device. MidiSurface needs no desktop bridge (brief section 8).

### 3.2 macOS

| Transport | OS facility | JUCE covers | MidiSurface writes (module) | Entitlement / plist | User steps outside the app | Release | Status |
|---|---|---|---|---|---|---|---|
| USB | CoreMIDI | Full device API | None | `com.apple.security.device.usb` not shown to be needed | None | `MVP` | `Verified (source)`; `Unverified → G4` on hardware |
| Network RTP-MIDI | `MIDINetworkSession` (macOS 10.15+) | Does not enable it | Optional native enabling in `ms_platform_apple`; alternatively rely on the OS setting | Sandboxed builds: likely `com.apple.security.network.client` and `.server`; need for CoreMIDI-mediated transport `Unverified → G4` | Configure the network session in Audio MIDI Setup if the app does not | `MVP` | `Verified (docs)` for the API; the need for native code `Unverified → G4` |
| BLE central | `CABTLEMIDIWindowController` | Pairing dialogue wraps it | None | Sandboxed builds: likely `com.apple.security.device.bluetooth` | Pair via the dialogue | `MVP` | `Verified (source)`; entitlement need `Unverified → G4` |
| BLE peripheral | API not identified in the evidence | Not exposed | Unknown | Unknown | Unknown | `V1` | `Unverified → G4` (follow-up research needed) |
| Virtual ports | CoreMIDI | `createNewDevice` | None | None | Other apps select the port | `MVP` | `Verified (source)`; loopback test planned in `TESTING.md` |
| IDAM | Audio MIDI Setup | Endpoint appears as usual | None | None | Enable the device in Audio MIDI Setup | `MVP` (no app code) | Not documented by Apple; `Unverified → G4` |

The sandbox entitlements apply only to a Mac App Store build. The evidence does not say which are required; the list is "likely". Settling it is a `V1` App Store preparation task and is partly covered by G4.

**Network session field notes (owner's iPad Air 5, iPadOS 27, and MacBook, macOS 27; 2026-12-21).** Observed, not gate results:
- iPad → Mac over the RTP session works once connected, over the cable or Wi-Fi. The Mac's session ("Relace RTP 1" in the Czech UI) appears on the iPad as "Síť Session 1". The endpoints are multi-group MIDI 2.0 endpoints, which JUCE drops; `platform_apple::CoreMidiBackend` lists them.
- On macOS 27 `MIDINetworkSession.defaultSession` returned nil in every process started from the agent's shell, also as an app bundle opened through LaunchServices. The session is still reachable through the network driver's device: entity property `apple.midirtp.session` (dictionary: `flags` bit 0 = enabled, `join-policy` 0 = no one / 2 = anyone, `peers` with `name`, `address`, `state` such as `running`). MidiSurface reads and writes `join-policy` and `flags` there for "Allow iPad to connect" (UI_UX_SPEC.md UX-CONN-11).
- The Mac's "Who may connect" was `join-policy` 0 (no one): a connection the iPad starts was refused, so the owner always connected from the Mac. After "Allow iPad to connect" (`join-policy` 2) the iPad's own connection is accepted (Mac peer `iPad`, `state = running`).
- The iPad's connection ends when the MidiSurface process ends (install, termination): the Mac's peer list empties. That is why it had to be made again after every relaunch; auto-connect (MIDI_SPEC.md §12.7) now makes it at launch. Measured with the final build: after the install killed the app, the relaunched app was connected again within 8 s without input.
- The Mac advertises its session (`_apple-midi._udp`) and accepts connections only while some CoreMIDI client runs on the Mac (a DAW, Audio MIDI Setup, the MIDI monitor). With no client running, the iPad's browse does not find the Mac.
- On iPadOS `MIDINetworkConnection.host.address` is empty for a connection made through Bonjour, so the remembered address is usually absent and the fallback connects by service name. The iPad's network driver also publishes `apple.midirtp.session` with `peers[].state`.
- A connection made while the USB cable is plugged in runs over the USB link; after unplugging both sides still list it while nothing flows (MIDI_SPEC.md §12.7 dead path).
- With the cable plugged in, the Mac also lists the iPad as the USB MIDI device "iPad" (IDAM path), so "All devices" can reach the Mac twice (MIDI_SPEC.md §12.6).

### 3.3 Windows (`FUT`)

| Transport | What the evidence says | Status |
|---|---|---|
| USB | JUCE backend order: WMS, then WinRT, then WinMM. | `Verified (source)` |
| Network RTP-MIDI | Needs a third-party driver. WMS RTP-MIDI is still preview. | `Verified (docs)` |
| BLE central | Only through the WinRT backend (build 17763+), which is off by default (`JUCE_USE_WINRT_MIDI` = 0). JUCE's pairing dialogue is not implemented. | `Verified (source)` |
| BLE peripheral | Not available. | `Verified (docs)` |
| Virtual ports | Only through Windows MIDI Services (`JUCE_USE_WINDOWS_MIDI_SERVICES`, default 0; needs the WMS NuGet package, C++/WinRT, SDK 10.0.20348.0+). | `Verified (source)` |
| IDAM | Not available. | `Verified (docs)` |

### 3.4 Android (`FUT`)

| Transport | What the evidence says | Status |
|---|---|---|
| USB | JUCE uses `android.media.midi` through a JNI helper (`JuceMidiSupport`), with device add/remove and a UMP path. | `Verified (source)` |
| Network RTP-MIDI | Not offered by the OS. | `Verified (docs)` |
| BLE central | JUCE dialogue via `BluetoothMidiManager`, with `RuntimePermissions::bluetoothMidi`. | `Verified (source)` |
| BLE peripheral | Not available. | `Unverified` (follow-up research) |
| Virtual ports | UMP virtual endpoints only on API 35+, one at a time, declared in the manifest. Legacy virtual ports exist. | `Verified (source)` |
| IDAM | Not available. | `Verified (docs)` |

OS transports on Android are USB, software routing and BLE.

---

### 3.5 AUv3 MIDI processor (iPadOS, fast track, ADR-21)

On iPadOS the app is also an AUv3 MIDI-processor extension (`kAudioUnitType_MIDIProcessor`, manufacturer `Msrf`, code `Mscr`; both fixed because host sessions store them) that a host such as AUM loads. This is not a CoreMIDI transport: the host's MIDI bus is the plug-in's only endpoint.

| Item | Fact | Status |
|---|---|---|
| Packaging | `juce_add_plugin(... FORMATS AUv3)` without the Standalone wrapper, embedded into the gui app with `XCODE_EMBED_APP_EXTENSIONS` (`PlugIns/MidiSurface.appex`, id `${MS_BUNDLE_ID}.<last>AUv3`). iOS presets only; macOS AUv3 is not built | `Verified` (G8 S1) |
| MIDI in and out | Host MIDI in is delivered on the host's render thread; MIDI out is added to the block's `MidiBuffer` (JUCE reserves 2048 bytes per buffer). No MIDI thru | `Verified` (G8 S2, S3) |
| Host transport | Play head: `bpm`, `ppqPosition`, `isPlaying` per block (JUCE AUv3 wrapper) | `Verified` (G8 S3 read the BPM and playing state) |
| Shared storage | `getContainerForSecurityApplicationGroupIdentifier(resolveAppGroup(MS_APP_GROUP_ID))` (`MS_APP_GROUP_ID`, or the `<id>.<TEAM>` entry of `ALTAppGroups` after an AltStore install; the AltStore case is `Unverified` until DT-AltStore); the app and the appex read each other's files there | `Verified` (G8 S4: the appex read the app's file) |
| File lock across app and appex | `flock` on `<group>/Exchange/.lock`, held only inside one main-thread call (a suspended process holding a lock in a shared container is killed, 0xdead10cc) | `Unverified → DT-26` (two descriptors tested on macOS only) |
| Free account | Signed and installed on a Personal Team; app and appex profiles expire after 7 days (G8: 2026-12-29) | `Verified` (G8); the App ID limit for repeated rebuilds `Unverified` |
| Editor sizes | AUM's offered window sizes were not recorded; the editor is resizable, default 960×600, minimum 480×320 | `Unverified → DT-26` |
| Pop-ups | `PopupMenu` and `AlertWindow` take the editor's look, not the process default | `Unverified → DT-26` (by source reading only) |
| Not used in the appex | keep-awake (`NoKeepAwake`), haptics (`NoHaptics`), the network session (`UnavailableNetworkMidiSession`), document pickers (Import and Export are hidden), the display safe area (insets are zero) | by design |

## 4. Info.plist keys, capabilities and entitlements

"Free account" means an Apple Developer account without paid membership (Xcode Personal Team). Capabilities are listed in Apple's comparison table; Info.plist keys are not capabilities.

| Key or capability | Platform | Purpose | Needed for | Free account |
|---|---|---|---|---|
| `NSBluetoothAlwaysUsageDescription` | iOS/iPadOS | Bluetooth usage string, required on iOS 13+ (JUCE: `BLUETOOTH_PERMISSION_TEXT`) | BLE central, BLE peripheral | Unverified → G6 (a key, expected to work) |
| `UIBackgroundModes` = `audio` (Background Modes capability) | iOS/iPadOS | Allows `MIDIDestinationCreate` for virtual ports; JUCE: `BACKGROUND_AUDIO_ENABLED` | Virtual ports | Capability listed as available (Background Modes); actual effect on MIDI-only virtual ports Unverified → G6 |
| `UIBackgroundModes` = `bluetooth-*` (JUCE: `BACKGROUND_BLE_ENABLED`) | iOS/iPadOS | Background BLE | BLE, if background operation is wanted | Unverified → G5/G6 |
| `NSLocalNetworkUsageDescription` | iOS/iPadOS | Local-network permission string (TN3179, iOS 14+) | Network RTP-MIDI | Unverified → G4/G6 (and whether `MIDINetworkSession` needs it) |
| `NSBonjourServices` | iOS/iPadOS | Declares browsed or registered Bonjour types (`_apple-midi._udp` is the control-port type) | Network RTP-MIDI | Unverified → G4/G6 (exact required value not confirmed) |
| Multicast Networking entitlement | iOS/iPadOS | Restricted entitlement granted on request (JUCE: `NETWORK_MULTICAST_ENABLED`) | Possibly network RTP-MIDI | Unverified → G6 (not in Apple's table; involvement not confirmed) |
| File sharing keys | iOS/iPadOS | `FILE_SHARING_ENABLED TRUE` (`UIFileSharingEnabled`) and `LSSupportsOpeningDocumentsInPlace` (via `PLIST_TO_MERGE`) make the Files app list "On My iPad > MidiSurface", i.e. the whole `Documents/MidiSurface` tree (Projects, State, Settings, Logs, and Recovery, where the copy from a failed save goes). Owner decision 2026-12-21. `DOCUMENT_BROWSER_ENABLED` stays unset. | Project storage | Info.plist keys only |
| iCloud Drive storage | iOS/iPadOS | Requested by the owner but needs the iCloud capability, which a free Personal Team cannot sign: deferred until a paid Apple Developer Program membership. Meanwhile files sit in On My iPad and are covered by the device's iCloud Backup. | Project storage | No (paid) |
| `com.apple.security.device.bluetooth` | macOS (sandbox) | Bluetooth access | BLE | Unverified → G4 |
| `com.apple.security.network.client` / `.server` | macOS (sandbox) | Network access | Network RTP-MIDI (need unconfirmed) | Unverified → G4 |
| `com.apple.security.device.usb` | macOS (sandbox) | USB access | USB (not shown to be needed) | Unverified → G4 |
| App Groups | iOS/iPadOS | **Needed** by AUv3 mode: the app and its appex share `group.<MS_BUNDLE_ID>` (`group.<MS_BUNDLE_ID>.<TEAM>` when installed through AltStore; exchange library, plug-in settings). Both targets carry `com.apple.security.application-groups`. G8 S4 passed on a free Personal Team. Without the group the plug-in falls back to its own library (DATA_MODEL §9.3). | AUv3 (ADR-21) | Yes (listed as available; G8) |
| Inter-App Audio, Keychain sharing, Wireless Accessory Configuration | iOS/iPadOS | Not needed by any planned transport | — | Yes (listed as available) |
| iCloud, Push notifications, Associated domains, Network extensions | iOS/iPadOS | Not needed | — | No (listed as unavailable) |
| Android runtime permission `bluetoothMidi` | Android | BLE MIDI | BLE central (`FUT`) | Not applicable |
| Android manifest entry for UMP virtual endpoints | Android | Virtual port (API 35+) | Virtual ports (`FUT`) | Not applicable |

---

## 5. Application lifecycle and system behaviour

| Topic | Known | Unknown | Settled by |
|---|---|---|---|
| MIDI while backgrounded | Virtual ports on iOS need the `audio` background mode to be created. | Behaviour of all transports while the app is backgrounded or the screen is locked. Whether App Review accepts the audio mode for a MIDI-only app (Apple guidance is that it is for apps producing audio; no confirmed answer). | G5, G6 |
| Hot-plug notification | `MidiDeviceListConnection::make(lambda)` reports list changes; callbacks run on the message thread. JUCE 9.0.4 added `addDisconnectionListener` on `MidiInput`/`MidiOutput`. | Reliability on real iPad hardware for USB, network and BLE. | G5 |
| Reconnect | Plan rule K4 pairs endpoints by identifier first, then name. Target: recovery within 3 s with no restart. | Whether 3 s is met after drop, sleep and resume. | G5 |
| Endpoint identifier stability | CoreMIDI identifier comes from `kMIDIPropertyUniqueID` (endpoint: `deviceId + " " + entityId`). App-created virtual port IDs are stable. | Stability of hardware endpoint IDs across reconnects and restarts. | G5 |
| Threading | Input callbacks run on a high-priority system thread. `MidiDeviceListConnection` callbacks run on the message thread. | `sendMessageNow` thread-safety is not documented as a guarantee; the CoreMIDI send path takes a `CriticalSection`. | G3 |
| SysEx | CoreMIDI backend splits outgoing SysEx into 256-byte packets. | Other backends not checked. | Follow-up (`FUT` backends) |
| UIScene lifecycle | JUCE 8.0.9 added UIScene lifecycle and iOS 26 support. | Behaviour of MidiSurface under it. | G5 |

All items are `Unverified` unless stated otherwise. The rule for the 3 s threshold and its measurement is in `TESTING.md`.

---

## 6. Rendering and input facts

| Topic | Evidence | Status |
|---|---|---|
| Drawing on iOS | `JuceUIView drawRect:` wraps `UIGraphicsGetCurrentContext()` in a CoreGraphics context and calls `handlePaint`. Drawing is CPU-side CoreGraphics. | `Verified (source)` |
| Metal layer | A `CAMetalLayer` backing is used only when `JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS` is defined (iOS 13+, disabled on the simulator). It presents the CPU-drawn image and is not a GPU vector renderer. Default value of the macro: `Unverified → G2`. | `Verified (source)` |
| GPU vector renderer | None. JUCE staff said in July 2025 that there is no Metal drawing backend. No official roadmap found. | `Verified (docs)` |
| OpenGL | `juce_opengl` exists (OpenGL ES on iOS, deprecated by Apple). Working state on current iOS: `Unverified → G2`. | `Unverified → G2` |
| Frame timing | `CADisplayLink` drives VBlank listeners and deferred repaints. Behaviour on 120 Hz ProMotion iPads: `Unverified → G2`. | `Unverified → G2` |
| Reported performance | A maintainer said CoreGraphics performance cannot be improved by JUCE. One iPad user reported 36% CPU with about 30 buttons in a nested tree. macOS threads blame fragmented repaints and large clip regions. | Forum reports |
| Multitouch | `multipleTouchEnabled = YES`; each `UITouch` maps to its own `MouseInputSource` of type touch, so simultaneous drags on different components follow. Not device-tested. | `Verified (source)`; device behaviour `Unverified → G2` |
| Safe areas | `Displays::Display::safeAreaInsets` and `keyboardInsets` are populated. | `Verified (source)` |
| File picker | `FileChooser` uses `UIDocumentPickerViewController` (open, save/export, folder; extension wildcards only; security-scoped bookmarks). | `Verified (source)` |
| Share sheet | `ContentSharer` uses `UIActivityViewController` (files and text). iPad popover anchoring: `Unverified → G2`. | Partly `Unverified` |
| Text input | `JuceTextView` exists. Older forum posts report limited iOS keyboard handling; current quality: `Unverified → G2`. | `Unverified → G2` |
| Accessibility | `JuceUIView` builds `accessibilityElements` from component handlers. VoiceOver quality: `Unverified`. | `Unverified` (follow-up on a device) |
| Touch input changes | JUCE 8.0.13 improved touch, mouse and pencil input. | `Verified (docs)` |

**Gate G2 decides.** The test is 64 knobs, 16 meters and 8 XY pads driven by 1,000 incoming MIDI messages per second and five simultaneous touches, on the owner's iPad. It passes when 99% of frames complete within 16.7 ms (8.3 ms on a 120 Hz display). Measurement is the first task after G1. **Fallback ladder on failure**, in this order:

1. Optimise caching and the Metal layer.
2. A GPU-rendered surface inside JUCE.
3. Native Swift UI over the same core.

Only `ms_ui_juce` changes at any rung, because the core does not depend on JUCE.

---

## 7. Apple developer accounts

| Aspect | Free account | Paid Apple Developer Program |
|---|---|---|
| Cost | Free | USD 99 per year, individual or organization (organization needs a D-U-N-S number) |
| Provisioning profile lifetime | 7 days | Longer (not stated in the evidence) |
| App IDs | 10 | Not stated |
| Registered devices | 3 | Not stated |
| Distribution | Not possible | App Store Connect, TestFlight, App Store |
| macOS signing | No Developer ID certificate or notarization | Developer ID certificates and notarization |
| Capabilities | Background Modes, App Groups, Inter-App Audio, Keychain sharing, Wireless Accessory Configuration | Not enumerated in the evidence |
| Not available | iCloud, Push notifications, Associated domains, Network extensions | Not applicable |
| Restricted | Multicast Networking: granted on request, not in the table | Not stated |
| Small Business Program | Not applicable | 15% commission up to USD 1M proceeds |

**Prototyping on a free account** allows building and running on up to 3 registered devices, with profiles that must be renewed every 7 days. The Background Modes capability is listed as available, which is what virtual ports need. Whether each MidiSurface feature works under a free account is settled by G6.

**The paid programme becomes necessary** when any of these happens:

- the app is distributed through TestFlight or the App Store (App Store preparation is `V1`);
- a macOS build is distributed with Developer ID and notarization;
- gate G6 shows that background audio for virtual ports, BLE or local network does not work on a free account;
- more than 3 devices or 10 App IDs are needed.

**macOS without membership.** No notarization is possible. Gatekeeper warns on other Macs, and the user must allow the app in System Settings (Apple support article 102445).

**App Review guidelines of note** (`Verified (docs)`): 2.1 completeness, 4.2 minimum functionality, 2.5.1 public APIs only, 2.5.15 file-picking apps should include Files items, 5.1.1 clear purpose strings.

---

## 8. Licensing

### 8.1 JUCE tiers

| Tier | Revenue or funding cap | Price |
|---|---|---|
| Starter | USD 20k | Free, perpetual |
| Indie | USD 300k | USD 40 per user per month (1-month minimum) or USD 800 perpetual |
| Pro | Unlimited | USD 175 per user per month (12-month minimum) or USD 3,500 perpetual |
| Educational | None | Free |
| AGPLv3 | None | A separate alternative to the JUCE EULA; if used, the EULA does not apply to that use |

JUCE 9 pricing and EULA terms are the same as JUCE 8. A perpetual licence covers one major version and its minor updates (clauses 1.2.3, 1.15), not later majors.

### 8.2 The chosen open-source path

The plan chose: MidiSurface's own code under a permissive licence, and JUCE under the Starter tier for distributed binaries. AGPLv3 for JUCE was rejected because of App Store doubts (8.6). The permissive licence is Apache-2.0, decided by the owner on 2026-12-20 (`docs/LICENSING.md`).

| Question | Finding | Status |
|---|---|---|
| Clause 2.3 and copyleft | The licensee agrees "not to do anything that could cause or result in the Framework being subject to any open source licence (or similar licence)". Clauses 2.3.1–2.3.3 (paraphrased): the Framework or the combined software must not become subject to a duty to disclose source, allow derivative works, or be freely redistributable. Reading: the app's own files may be public under a permissive licence; a copyleft licence on the combined work is incompatible with the commercial tiers. | Inference; no explicit JUCE statement found |
| Public source under Starter | No clause was found that forbids publishing the app's own source. | `Unverified` (not confirmed by JUCE; follow-up) |
| Submodule | Clause 1.17: "You may not sell, sub-license, or otherwise Distribute the Framework, or any subset of the Framework, on its own." A submodule pointing at the official JUCE repository copies nothing. Whether it counts as distribution is open. | `Unverified` (follow-up) |
| Starter extras | No splash screen, "Made with JUCE" mark or online activation clause was found. Clause 10.2 lets the vendor use the licensee's name and logo (opt-out by email). Clause 2.9 forbids removing JUCE copyright notices. | `Verified (docs)` |
| Per-module licences | Headers of `juce_data_structures`, `juce_gui_basics` and `juce_events` declare "AGPLv3/Commercial". `juce_core.h` declares `AGPLv3/Commercial` too (read 2026-12-20, JUCE 9.0.7). | `Verified (source)` |

### 8.3 Seats for contributors

- Every "Framework User contributing to or modifying source code, object code, content" needs a licence (clause 1.7).
- The Product Owner must provide it (clause 1.6).
- Licences cannot be shared, and a record of licensed users must be kept (clause 1.8).
- Build and test machines need no seat.
- Whether an outside pull-request author who never builds JUCE needs a seat: `Unverified` (follow-up).
- Whether the revenue cap aggregates across unaffiliated contributors: `Unverified` (follow-up).

### 8.4 Revenue cap

The cap is checked against the trailing 12 months of revenue. For companies it includes all Affiliates (clause 1.2.1). Exceeding it requires upgrading or stopping (clause 1.14). JUCE staff said on the forum that donations and indirect income are meant to count, as "Total revenue generated by your use of JUCE". Donations are therefore treated as counting towards the USD 20k Starter cap.

### 8.5 Third parties building under AGPLv3

A third party can use JUCE under AGPLv3 for their own build. How that interacts with MidiSurface's permissive licence has not been researched (`Unverified` — follow-up).

### 8.6 Copyleft and the App Store

There is no official JUCE statement on AGPLv3 through the Apple App Store. Forum opinion says the GPL route is not usable for iOS. Background: the FSF position (2010) that App Store terms conflict with the GPL, and the removal of VLC in January 2011 after a copyright holder complained. Current Apple terms on copyleft: `Unverified` (follow-up).

### 8.7 Third-party dependency policy

Only permissively licensed dependencies are allowed. Three code dependencies are pinned in `external/`; the fonts are vendored as files (ADR-20):

| Dependency | Used for | Used in |
|---|---|---|
| JUCE | UI and MIDI device access | The adapters `ms_midi_juce` and `ms_ui_juce` and the composition root `app` |
| Catch2 (v3) | Tests | Test targets |
| nlohmann/json | JSON storage | `ms_storage` only |
| Barlow Semi Condensed, JetBrains Mono (fonts, ADR-20) | Legend and value typefaces (Night Desk) | `app/resources/fonts`, embedded by `app` |

The two font families are SIL Open Font License 1.1 (permissive for embedding; the font files may not be sold on their own), owner-approved with the Night Desk redesign; their licence files sit next to the fonts and their notices are in Settings → Licences. The licence texts of Catch2 (Boost Software License 1.0) and nlohmann/json (MIT) were read in `external/` and are recorded in `docs/LICENSING.md`. JUCE is not permissively licensed in the sense of this policy; it is the one exception, confined to adapters.

### 8.8 Decisions that remain with the owner

- Decided 2026-12-20: the licence of MidiSurface's own code is Apache-2.0 (`docs/LICENSING.md`).
- The final minimum OS, after the G2 measurement (K12).
- Whether to release the app free or paid. Above USD 20k annual revenue a JUCE Indie licence is needed (USD 800 perpetual per developer).
- Repository hosting: decided 2026-12-20, GitHub with Actions (`docs/RISKS.md` §6 question 5).

---

## 9. Future platforms

### 9.1 Windows (`FUT`)

| Area | Evidence |
|---|---|
| Works | USB MIDI through JUCE; virtual ports and in-box multi-client MIDI through Windows MIDI Services (general availability announced 2026-02-17, phased rollout; includes loopback and MIDI 1.0/2.0 translation). JUCE 9.0.3 updated WMS support to the in-box preview API. |
| Missing | BLE MIDI (WinRT backend, off by default, no pairing dialogue; WMS BLE still preview); RTP-MIDI (third-party driver; WMS RTP-MIDI and Network MIDI 2.0 still preview); BLE peripheral; IDAM. |
| Build flags | `JUCE_USE_WINRT_MIDI` and `JUCE_USE_WINDOWS_MIDI_SERVICES`, both defaulting to 0. |

### 9.2 Android (`FUT`)

| Area | Evidence |
|---|---|
| Works | USB, BLE central with runtime permission, virtual ports on API 35+. JUCE Android changes since 8.0.0 are maintenance-level (9.0.6: font and IME fixes). |
| Missing | CMake support (Projucer only; a risk for this project's build approach); RTP-MIDI; BLE peripheral (`Unverified`). |

### 9.3 How the architecture prepares

- Pure C++20 modules are compiled with AppleClang, GCC and MSVC in CI from the first stage. The core therefore does not drift toward one platform.
- Platform code is confined to adapter modules. No `#ifdef` for platforms appears in pure modules.
- A new platform adds a new platform adapter module (alongside `ms_platform_apple`) and, where JUCE covers it, reuses `ms_midi_juce` and `ms_ui_juce`.
- If gate G2 sends the UI to native Swift, only `ms_ui_juce` is replaced. Windows and Android UI work would then need separate effort.

---

## 10. Unverified items register

| # | Item | Why it matters | Settled by |
|---|---|---|---|
| 1 | Exact build commands for macOS, iOS simulator, device on a free account | Reproducible builds (brief section 15) | G1 |
| 2 | Rendering speed of CoreGraphics on the owner's iPad; 120 Hz behaviour | Largest project risk; decides UI technology | G2 |
| 3 | Default value of `JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS` and effect of the Metal layer | First rung of the fallback ladder | G2 |
| 4 | Working state of `juce_opengl` on current iOS | Second rung of the fallback ladder | G2 |
| 5 | Multitouch under load on a device | Core use case | G2 |
| 6 | iOS text input quality, share-sheet popover anchoring, VoiceOver quality | UI/UX features | G2 and a follow-up on device |
| 7 | Touch-to-MIDI latency; `sendMessageNow` thread-safety | Low-latency requirement | G3 |
| 8 | Each transport working in both directions (USB, IDAM, network, BLE, virtual ports) | MVP transports | G4 |
| 9 | Whether `MIDINetworkSession` needs `NSLocalNetworkUsageDescription`/`NSBonjourServices`, shows a prompt, or involves the multicast entitlement | Info.plist content, free-account fit | G4, G6 |
| 10 | IDAM on current iPadOS with USB-C (reports of breakage on macOS 26.4.1) | Brief section 8 transport | G4 |
| 11 | BLE peripheral API on macOS; BLE peripheral behaviour on iOS | `V1` feature | G4 |
| 12 | macOS sandbox entitlements actually required | Mac App Store build | G4 and `V1` App Store preparation |
| 13 | Reconnect within 3 s; hardware endpoint ID stability | Auto-reconnect requirement | G5 |
| 14 | MIDI while backgrounded or locked | Usability during performance | G5 |
| 15 | Free-account behaviour: background audio for virtual ports, BLE, local network; plist keys on free accounts | When the paid programme is needed | G6 |
| 16 | App Review acceptance of the `audio` background mode for a MIDI-only app | App Store risk for virtual ports | Follow-up at `V1` App Store preparation |
| 17 | Feedback from a Mac without loops or jitter during touch | Feedback rules (K9) | G7 |
| 18 | Whether Starter permits publishing the app's own source | Open-source plan | Open owner decision (RISKS.md §6 question 2) |
| 19 | Whether a git submodule counts as distribution (clause 1.17) | Repository layout | Open owner decision (RISKS.md §6 question 2) |
| 20 | Whether outside pull-request authors need seats; cap aggregation across unaffiliated contributors | Contributor policy | Open owner decision (RISKS.md §6 questions 2 and 4) |
| 21 | Whether `juce_core` carries the same dual licence as other modules | Licence analysis | Read 2026-12-20: `juce_core.h` says `AGPLv3/Commercial` |
| 22 | Current Apple terms on copyleft apps | Distribution of any copyleft build | Follow-up |
| 23 | Licences of Catch2 and nlohmann/json | Dependency policy | Read 2026-12-20, see `docs/LICENSING.md` |
| 24 | Android BLE peripheral support | `FUT` platform | Follow-up at `FUT` planning |
| 25 | Interaction of third-party AGPLv3 JUCE builds with the permissive licence | Licensing clarity | Follow-up |
| 26 | USB connection hardware needed on iPad/iPhone | User documentation | G4 |
| 27 | Haptics (fast track): UIKit feedback generators play on an iPhone and do nothing on an iPad; the iOS "System Haptics" switch silences them | Perform round 2 haptics; `AppleHaptics` is a no-op where `userInterfaceIdiom` is not phone | Device scenarios H1 to H4 (`docs/device-tests/2026-12-22-iphone.md`) |
| 28 | AUv3 plug-in: `flock` exclusion between the app and the appex in the App Group container; no 0xdead10cc kill | AUv3 library exchange (ADR-21) | DT-26 |
| 29 | AUv3 plug-in: the window sizes AUM offers; pop-up and alert look inside the host; two instances and the closed-editor feedback path | Hosted UI (ADR-21) | DT-26 |
| 30 | App ID limit of a free account when the app, the appex and the group are rebuilt repeatedly | Free-account development of AUv3 mode | Follow-up (G8 installed once) |

---

## 11. Sources

**JUCE releases, changes and licence**

- https://github.com/juce-framework/JUCE/releases
- https://forum.juce.com/t/juce-9-is-available-now/69175
- https://raw.githubusercontent.com/juce-framework/JUCE/master/CHANGE_LIST.md (and BREAKING_CHANGES.md)
- https://juce.com/get-juce/
- https://juce.com/legal/juce-9-licence/
- https://forum.juce.com/t/juce-9-no-pricing-or-eula-changes/69000
- https://forum.juce.com/t/juce8-license-and-open-source-projects/60987

**JUCE technical (rendering, MIDI, testing)**

- https://forum.juce.com/t/hardware-accelerated-drawing-on-apple-silicon/66477
- https://forum.juce.com/t/how-to-speed-up-animations-on-ios/12645
- https://forum.juce.com/t/linking-catch2-tests-against-juce-gui-application-cmake/55828
- https://forum.juce.com/t/midi-2-0-preview-branch/66453
- JUCE source on master and tag 9.0.7: `docs/CMake API.md`, `juce_UIViewComponentPeer_ios.mm`, `juce_NSViewComponentPeer_mac.mm`, `juce_Windowing_ios.mm`, `modules/juce_audio_devices/midi_io/`, `native/juce_CoreMidi_mac.mm`, `native/juce_Midi_windows.cpp`, `native/juce_Midi_android.cpp`

**Apple MIDI, networking and Windows MIDI**

- https://developer.apple.com/library/content/documentation/Audio/Conceptual/MIDINetworkDriverProtocol/MIDI/MIDI.html
- https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy
- https://developer.apple.com/documentation/coremidi/midi-networking
- https://developer.apple.com/documentation/coremidi/midiumpendpointmanager
- https://blogs.windows.com/windowsexperience/2026/02/17/making-music-with-midi-just-got-a-real-boost-in-windows-11/
- https://github.com/microsoft/midi

**Apple accounts and tooling**

- https://developer.apple.com/support/compare-memberships/
- https://developer.apple.com/help/account/reference/supported-capabilities-ios
- https://developer.apple.com/programs/enroll/
- https://developer.apple.com/news/upcoming-requirements/
- https://developer.apple.com/support/xcode/
- https://developer.apple.com/support/app-store/
- https://support.apple.com/en-us/102445

**Copyleft and the App Store**

- https://lwn.net/Articles/391423
- https://thenextweb.com/news/apple-officially-pulls-vlc-from-the-app-store

**Prior art**

- https://hexler.net/touchosc/manual/connections-midi

**Framework alternatives (evaluated in ARCHITECTURE.md)**

- https://swift.org/blog/swift-6.3-released/
- https://github.com/flutter/flutter/issues/110431
- https://pub.dev/packages/flutter_midi_command
- https://doc.qt.io/qt-6/whatsnew611.html
- https://www.qt.io/pricing/qt-for-small-business
- https://github.com/celtera/libremidi
- https://github.com/Boddlnagg/midir
- https://blog.jetbrains.com/kotlin/2025/05/compose-multiplatform-1-8-0-released-compose-multiplatform-for-ios-is-stable-and-production-ready/
- https://slint.dev/blog/slint-1.12-released
