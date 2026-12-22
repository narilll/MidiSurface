# MidiSurface — Risk Register

**Purpose.** This document lists what could go wrong with MidiSurface, which assumptions are still unproven, how each risk is detected and what to do when it materialises. It also restates the conflicts in the owner's brief and how they were resolved, collects every unverified assumption in one table, and lists the questions that only the project owner can decide. The readers are the project owner, who decides the open questions, and AI coding agents, who must know which assumptions are unproven and what to do when one fails. It adds no requirements. Requirement IDs come from PRD.md, ADR numbers from ARCHITECTURE.md, gates G1–G7 from the plan and TESTING.md.

**Status:** Draft 1 — specification phase, no code yet. Evidence dated 2026-12-20.

**Related documents:** PRD.md, ARCHITECTURE.md, PLATFORM_SUPPORT.md, DESIGN_SYSTEM.md, MIDI_SPEC.md, TESTING.md, ROADMAP.md, BACKLOG.md

**How to read the register.** Section 1 defines the scales. Section 2 is the summary table. Section 3 holds one entry per risk. Sections 4 to 6 cover brief conflicts, unverified assumptions and owner decisions. Section 7 says how the register is kept current. The label `owner` means the project owner, `agent` means coding agents, `both` means either may act.

**Rule.** A risk with a gate is settled only by the recorded result of that gate. Reasoning, forum reports or a plausible reading of documentation do not close it. The result is recorded in ARCHITECTURE.md (REQ-DEV-013) and the status here changes in the same step.

---

## 1. Scales

| Likelihood | Meaning |
|---|---|
| Low | Not expected; the evidence does not point to it. |
| Medium | Plausible; some evidence or an unverified assumption points to it. |
| High | Expected unless the design or a decision changes. |

| Impact | Meaning |
|---|---|
| Low | Inconvenience; a workaround exists and no requirement is lost. |
| Medium | A feature is limited or delayed; the release still ships. |
| High | A requirement or release goal is missed, or a module must be replaced. |
| Critical | A project-level assumption fails: the technology choice, the licence path or the release path. |

Exposure is the pair, written as likelihood / impact (for example Medium / High). Risks are ordered by ID, not by exposure.

| Status | Meaning |
|---|---|
| `Open` | Identified, no gate or decision yet applied; monitored. |
| `Gate pending` | A Stage 0 gate or a named device scenario will settle it; no result is recorded. |
| `Accepted` | The owner accepted the residual risk; it is documented. |
| `Mitigated` | The mitigation is in place and checked; residual risk is low. |
| `Closed` | The risk can no longer occur, or its gate passed and the result is recorded. |

All risks are `Open` or `Gate pending` in Draft 1. Nothing has been implemented or measured.

---

## 2. Summary table

| ID | Title | Category | Likelihood | Impact | Gate or trigger | Owner | Status |
|---|---|---|---|---|---|---|---|
| RISK-01 | CPU rendering cannot hold the frame rate on iPad | Performance | Medium | Critical | G2 | both | Gate pending |
| RISK-02 | Touch-to-MIDI latency or main-thread stalls under load | Performance | Medium | High | G3 | agent | Gate pending |
| RISK-03 | JUCE Starter licence and a public source repository | Legal | Medium | Critical | Owner action (vendor confirmation) | owner | Open |
| RISK-04 | JUCE revenue cap and per-contributor seats | Legal | Medium | High | Owner decisions 3 and 4 | owner | Open |
| RISK-05 | Copyleft licensing is incompatible with App Store distribution | Legal | Low | High | Owner decision 1 | owner | Open |
| RISK-06 | Free Apple developer account limits | Process | High | Medium | G6 (and G1) | both | Gate pending |
| RISK-07 | Network MIDI on iPadOS/iOS needs native code and local-network permission | Platform | High | Medium | G4, G6 | agent | Gate pending |
| RISK-08 | Virtual ports on iPadOS/iOS depend on a background mode | Platform | Medium | Medium | G4, G6 | both | Gate pending |
| RISK-09 | Bluetooth MIDI cannot be tested against real BLE hardware | Platform | High | Medium | G4 (Mac peer); user reports | both | Gate pending |
| RISK-10 | Endpoint identifiers are not stable across reconnections | Platform | Medium | Medium | G5 | agent | Gate pending |
| RISK-11 | MIDI behaviour in the background, on lock and after sleep | Platform | Medium | High | G5 | agent | Gate pending |
| RISK-12 | IDAM on current iPadOS and macOS with USB-C | Platform | Medium | Low | G4 | agent | Gate pending |
| RISK-13 | Responsive layout conflicts with WYSIWYG | Product | Medium | Low | Release scope (V1); user feedback | owner | Accepted |
| RISK-14 | Per-control ports conflict with shareable project files | Product | Medium | Medium | Device scenario on a second device | both | Open |
| RISK-15 | Feedback loops and value jitter with bidirectional MIDI | Functional | Medium | Medium | G7 | agent | Gate pending |
| RISK-16 | Low latency versus message flooding on slow transports | Functional | Medium | Medium | Device scenario over BLE (Mac peer) | agent | Open |
| RISK-17 | Performance Mode exit protection is limited by the operating system | Product | High | Low | Monitoring | owner | Accepted |
| RISK-18 | Future platforms are not covered by the chosen toolchain | Platform | High | Medium | FUT planning; CI builds from Stage 0 | both | Open |
| RISK-19 | The portability layers cost performance or complexity | Technical | Medium | Medium | G2, G3 | agent | Gate pending |
| RISK-20 | Assumed thread-safety of JUCE MIDI output | Technical | Low | High | G3 (ThreadSanitizer) | agent | Gate pending |
| RISK-21 | JUCE on iOS: text input, file dialogs, sharing and accessibility quality | Technical | Medium | Medium | Stage 0 device check with G1 | agent | Open |
| RISK-22 | Minimum OS versions | Platform | Medium | Low | End of Stage 0 (G2 data) | owner | Open |
| RISK-23 | Framework version churn and vendor dependence | Technical | Medium | Medium | Monitoring; per-release upgrade task | both | Open |
| RISK-24 | Scope is large for a first release | Process | High | High | Monitoring at each stage end | both | Open |
| RISK-25 | Development by AI agents erodes the architecture or tests | Process | Medium | High | Monitoring; architecture tests | both | Open |
| RISK-26 | Three-compiler builds depend on hosted CI | Process | Medium | Medium | Owner decision 5 | owner | Open |
| RISK-27 | AUv3 mode: library exchange and host behaviour not yet proven on a device | Technical | Medium | Medium | DT-26 | both | Open |

---

## 3. Risk entries

### RISK-01 — CPU rendering cannot hold the frame rate on iPad

- **Category:** Performance
- **Description:** On iOS, JUCE draws through `JuceUIView drawRect:` into a CoreGraphics context and calls `handlePaint`; drawing is CPU-side. A `CAMetalLayer` backing is used only when `JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS` is defined, and it presents the CPU-drawn image; it is not a GPU vector renderer. JUCE staff said in July 2025 that there is no Metal drawing backend, and no official roadmap for one was found. Forum reports: a maintainer said CoreGraphics performance cannot be improved by JUCE; one iPad user reported 36% CPU with about 30 buttons in a nested tree. A surface of many knobs, meters and XY pads with 1,000 incoming MIDI messages per second and five touches is the stress case. This is the largest risk of the project. Source: research.md section 3, PLATFORM_SUPPORT.md section 6. Unverified: the default of the macro, behaviour on 120 Hz ProMotion iPads, and the working state of `juce_opengl` on current iOS.
- **Likelihood:** Medium. The evidence is forum reports and source reading; nothing has been measured on the owner's iPad.
- **Impact:** Critical. Failure changes the UI technology (see Fallback). An independent evaluation ranked native Swift UI over the shared core first and JUCE second, conditional on this measurement.
- **Early warning:** The first G2 run misses the frame budget; frame time grows with the number of redrawn controls; CPU load stays high while the surface is idle but receives feedback.
- **Mitigation:** Gate G2 is measured first, right after G1. Controls have a static layer (cached) and a dynamic layer (redrawn); the UI pulls values once per frame, not once per MIDI message; controls are described as display lists, so only the UI adapter depends on JUCE drawing. The core does not depend on JUCE, so the result of G2 can change only `ms_ui_juce`.
- **Fallback:** Ladder from the plan, in order: (1) optimise caching and the Metal layer; (2) a GPU-drawn surface inside JUCE; (3) native Swift UI over the same core. Rung 3 means Windows and Android UI would need separate effort later.
- **Settled by:** Gate G2. Pass threshold: 64 knobs, 16 meters and 8 XY pads, 1,000 incoming MIDI messages per second, five simultaneous touches; 99% of frames within 16.7 ms (8.3 ms on a 120 Hz display). Procedure in TESTING.md.
- **Related:** REQ-NFR-001, REQ-PERF-003, REQ-UX-006, REQ-ARCH-014, REQ-ARCH-015, REQ-ARCH-020; ADR-01, ADR-12, ADR-13; PLATFORM_SUPPORT.md section 6; DESIGN_SYSTEM.md rendering budget rules.

### RISK-02 — Touch-to-MIDI latency or main-thread stalls under load

- **Category:** Performance
- **Description:** MIDI is sent directly on the main thread (K8, ADR-08), with deduplication by quantised value. If heavy repainting occupies the main thread, touch handling and therefore sending can be delayed. The CoreMIDI send path in JUCE takes a `CriticalSection`. Nothing is measured yet. Source: plan (K8, G3), research.md sections 3 and 6.
- **Likelihood:** Medium. It depends largely on RISK-01: if painting is cheap, the main thread is free.
- **Impact:** High. Low latency is a product principle (brief section 4); a late or jittery send is audible.
- **Early warning:** The timestamp difference between touch delivery and the operating-system send call exceeds 4 ms at the 99th percentile, or the main thread stalls for more than 8 ms during the G2 load.
- **Mitigation:** The MIDI input callback allocates nothing, takes no blocking locks and touches no UI (REQ-ARCH-012). The sender deduplicates on the quantised MIDI value (REQ-MAP-008). Animations never delay sending (REQ-UX-006).
- **Fallback:** A sender thread fed by a queue, and frame-coalesced feedback.
- **Settled by:** Gate G3. Pass threshold: touch timestamp to MIDI send under 4 ms for 99% of messages with the G2 load, and no main-thread stall over 8 ms (the evaluator's proposal, adopted as the threshold in research.md section 6). Procedure in TESTING.md.
- **Related:** REQ-NFR-002, REQ-ARCH-012, REQ-ARCH-013, REQ-MAP-008, REQ-UX-006; ADR-08; RISK-01, RISK-20.

### RISK-03 — JUCE Starter licence and a public source repository

- **Category:** Legal
- **Description:** The owner wants an open-source project. The plan uses the free JUCE Starter tier, with the app's own code under a permissive licence. That works only if the JUCE EULA allows a public repository of the app's own source. Clause 2.3 says the licensee agrees "not to do anything that could cause or result in the Framework being subject to any open source licence (or similar licence)". The reading that the app's own files may be public under a permissive licence, while a copyleft licence on the combined work is incompatible, is an inference; no explicit statement from the vendor was found. Clause 1.17 forbids distributing the Framework "on its own"; a git submodule pointing at the official JUCE repository copies nothing, but whether it counts as distribution is unverified. `juce_core` carries the same "AGPLv3/Commercial" dual licence (`juce_core.h`, read 2026-12-20). Source: research.md section 2, PLATFORM_SUPPORT.md section 8.2, PRD.md section 10 row 9.
- **Likelihood:** Medium. No clause forbidding publication was found, but the reading is unconfirmed.
- **Impact:** Critical. It decides whether the repository can be public and whether JUCE can be used at all under the owner's goals.
- **Early warning:** The vendor's written answer is negative, ambiguous or late; a clause is found to restrict publication of code that links JUCE.
- **Mitigation:** The question was planned as a pre-condition for publication (open question 2). The owner made the repository public on 2026-12-20 knowing the confirmation had not been requested. `external/JUCE/LICENSE.md` says the JUCE team gives no compliance confirmations, so a written confirmation may not be obtainable; the risk stays open (`docs/LICENSING.md` §2). The core does not depend on JUCE, so a licence outcome does not change its code.
- **Fallback:** The owner chooses between (a) a paid JUCE tier, (b) AGPLv3 for JUCE without App Store distribution, or (c) the native Swift UI fallback without JUCE.
- **Settled by:** Owner decision: open question 2. The repository was published on 2026-12-20 without the vendor confirmation, which may not be obtainable; which route replaces it (the project's own reading of the EULA, legal advice, a paid tier, or another licence path) is an open owner decision.
- **Related:** REQ-DEV-010, REQ-DEV-011; ADR-18; PLATFORM_SUPPORT.md section 8.2; PRD.md section 10 row 9; RISK-04, RISK-05.

### RISK-04 — JUCE revenue cap and per-contributor seats

- **Category:** Legal
- **Description:** Starter is free below USD 20k of revenue or funding in the trailing 12 months; for companies the figure includes all Affiliates (clause 1.2.1). JUCE staff said on the forum that donations and indirect income are meant to count, as "Total revenue generated by your use of JUCE". Exceeding the cap requires upgrading or stopping (clause 1.14). Every "Framework User contributing to or modifying source code, object code, content" needs a licence (clause 1.7); the Product Owner provides it (clause 1.6); licences cannot be shared and a record must be kept (clause 1.8). Build and test machines need no seat. Unverified: whether an outside pull-request author who never builds JUCE needs a seat, and whether the cap aggregates across unaffiliated contributors. A perpetual licence covers one major version (clauses 1.2.3, 1.15). Source: research.md section 2, PLATFORM_SUPPORT.md sections 8.3 and 8.4.
- **Likelihood:** Medium. Donations or a paid app can pass the cap; the seat question affects any open project that accepts contributions.
- **Impact:** High. It decides whether outside contributions can be accepted and whether a paid tier is needed (Indie: USD 800 perpetual per developer).
- **Early warning:** Donations or sales approach USD 20k in 12 months; a contributor offers a pull request.
- **Mitigation:** Donations are treated as counting towards the cap. The seat count is kept to the people who modify code. The project takes no outside contributions until the question is decided (open question 4).
- **Fallback:** Upgrade to Indie when the cap is reached; accept contributions only to the pure C++20 modules that need no JUCE, if the vendor confirms that no seat is needed for them; otherwise close the repository to outside contributions.
- **Settled by:** Owner decisions 3 (free or paid, donations) and 4 (outside contributions), plus the vendor's answer to open question 2.
- **Related:** REQ-DEV-010; ADR-18; PLATFORM_SUPPORT.md sections 8.1, 8.3, 8.4.

### RISK-05 — Copyleft licensing is incompatible with App Store distribution

- **Category:** Legal
- **Description:** JUCE offers AGPLv3 as an alternative to its EULA. There is no official JUCE statement on AGPLv3 through the Apple App Store, and forum opinion says the route is not usable for iOS. Background: the FSF position (2010) that App Store terms conflict with the GPL, and the removal of VLC from the App Store in January 2011 after a copyright holder complained. Current Apple terms on copyleft are unverified. Consequence for the project: the app's own code must be under a permissive licence (Apache-2.0, decided 2026-12-20), and no dependency may be copyleft. Sources: https://lwn.net/Articles/391423, https://thenextweb.com/news/apple-officially-pulls-vlc-from-the-app-store; PLATFORM_SUPPORT.md section 8.6.
- **Likelihood:** Low. The plan avoids the copyleft route. The risk materialises only if the owner chooses a copyleft licence or the vendor forces AGPLv3 (RISK-03).
- **Impact:** High. A copyleft build could not go to the App Store, the main route to iPad and iPhone users.
- **Early warning:** A dependency with a copyleft licence is proposed; a contributor supplies code under an incompatible licence.
- **Mitigation:** The own-code licence is Apache-2.0 (owner decision 1, 2026-12-20; `docs/LICENSING.md`). REQ-DEV-011 requires dependencies whose licences allow publishing the source and App Store distribution. Only three dependencies are allowed (REQ-DEV-007). The licences of Catch2 (Boost Software License 1.0) and nlohmann/json (MIT) are recorded in `docs/LICENSING.md`.
- **Fallback:** If the vendor route ends at AGPLv3 (RISK-03), distribute outside the App Store or choose a paid JUCE tier or the native Swift UI fallback.
- **Settled by:** Owner decision 1 (Apache-2.0, decided 2026-12-20); current Apple terms remain unverified and are re-checked before each release (REQ-DEV-010).
- **Related:** REQ-DEV-007, REQ-DEV-010, REQ-DEV-011; ADR-18; PLATFORM_SUPPORT.md sections 8.6, 8.7; RISK-03.

### RISK-06 — Free Apple developer account limits

- **Category:** Process
- **Description:** A free account (Xcode Personal Team) has provisioning profiles that expire after 7 days, 3 devices, 10 App IDs, and no distribution. iCloud, Push notifications, Associated domains and Network extensions are unavailable. Background modes, App groups, Inter-App Audio, Keychain sharing and Wireless Accessory Configuration are available. The capabilities MidiSurface needs appear to be available, but whether Info.plist keys (Bluetooth usage, local network usage, Bonjour services, file sharing, document types) work on a free account is expected but unverified. The Multicast Networking entitlement is restricted and granted on request. Source: research.md section 5, PLATFORM_SUPPORT.md sections 4 and 7.
- **Likelihood:** High. The limits are certain; whether they block a needed feature is unknown.
- **Impact:** Medium. The programme costs USD 99 per year and is needed anyway for TestFlight and the App Store.
- **Early warning:** The device build fails to sign or install; a profile expires during a test cycle; a needed capability is missing in the Xcode capability list.
- **Mitigation:** Stage 0 is planned around what a free account permits (REQ-DEV-005). G1 builds for a real device with the free account; G6 records exactly which features work.
- **Fallback:** Join the paid Apple Developer Program earlier than planned (USD 99 per year). Features that need it are listed in PLATFORM_SUPPORT.md.
- **Settled by:** Gate G6 (and G1 for the build). Open question 6 sets the latest date for joining.
- **Related:** REQ-DEV-003, REQ-DEV-005, REQ-DEV-009; PLATFORM_SUPPORT.md sections 4 and 7; PRD.md section 10 row 11; RISK-07, RISK-08.

### RISK-07 — Network MIDI on iPadOS/iOS needs native code and local-network permission

- **Category:** Platform
- **Description:** JUCE sets `MIDINetworkSession` `enabled = YES` and `MIDINetworkConnectionPolicy_Anyone` only under `TARGET_OS_SIMULATOR`. On a device, MidiSurface needs a native wrapper (`addContact`, `addConnection`, `connections`, `networkName`, `networkPort`), which can also initiate connections. The control port is advertised through Bonjour as `_apple-midi._udp`. General iOS 14+ rules for local network use (TN3179) require `NSLocalNetworkUsageDescription` and `NSBonjourServices` for browsed or registered Bonjour types. Unverified: whether `MIDINetworkSession` itself needs those keys, whether the user sees the local-network prompt, and whether the restricted multicast entitlement is involved (the networking may run in the system MIDI daemon). Source: research.md section 4, PLATFORM_SUPPORT.md sections 3.1 and 4.
- **Likelihood:** High that native code is needed (read from source); the permission requirements are unknown.
- **Impact:** Medium. Network MIDI is an MVP transport (REQ-CONN-003); a limited transport reduces the product but does not stop it.
- **Early warning:** The network session does not appear on a device while it works in the Simulator; the connection works only after a permission prompt; a build needs the multicast entitlement, which a free account cannot hold.
- **Mitigation:** The wrapper lives in the Apple platform adapter, outside the pure core. The prompt and plist content are tested on a real iPad against a Mac in G4.
- **Fallback:** The transport is listed as limited in PLATFORM_SUPPORT.md (REQ-CONN-009). On the Mac, the user can enable the session in Audio MIDI Setup.
- **Settled by:** Gate G4 (both directions on the transport) and G6 (free-account fit).
- **Related:** REQ-CONN-003, REQ-CONN-008, REQ-CONN-009, REQ-ARCH-022; ADR-01, ADR-10; PLATFORM_SUPPORT.md section 3.1.

### RISK-08 — Virtual ports on iPadOS/iOS depend on a background mode

- **Category:** Platform
- **Description:** JUCE `createNewDevice` creates virtual ports on iOS, but the header notes the "Audio Background Capability" must be enabled. Developer reports say `MIDIDestinationCreate` fails with `kMIDINotPermitted` without the `audio` value in `UIBackgroundModes`. Apple's guidance is that the audio mode is for apps that produce audio; no confirmed Apple answer exists for MIDI-only apps, so App Review could reject the app. Behaviour of the ports while the app is in the background is unverified. Source: research.md section 4, PLATFORM_SUPPORT.md sections 3.1, 4 and 5.
- **Likelihood:** Medium. The dependency is reported by developers, not documented by Apple.
- **Impact:** Medium. Virtual ports are an MVP transport (REQ-CONN-006), but network, USB and BLE remain.
- **Early warning:** Port creation fails on a device; the capability is unavailable on the free account; App Review feedback at V1 submission.
- **Mitigation:** The capability is enabled through the JUCE property `BACKGROUND_AUDIO_ENABLED`. The need and the effect are tested on a real device in G4; free-account availability is tested in G6. Background behaviour is tested in G5.
- **Fallback:** Virtual ports are limited to foreground use or to macOS, and listed as limited in PLATFORM_SUPPORT.md.
- **Settled by:** Gates G4 and G6; App Review acceptance is a follow-up at V1 App Store preparation.
- **Related:** REQ-CONN-006, REQ-CONN-009, REQ-DEV-005, REQ-DEV-009; PLATFORM_SUPPORT.md sections 3.1, 5; RISK-06, RISK-11.

### RISK-09 — Bluetooth MIDI cannot be tested against real BLE hardware

- **Category:** Platform
- **Description:** The owner has no BLE MIDI device. BLE is tested between the Mac and the iPad or iPhone only. The peripheral role (V1) needs native code (`CABTMIDILocalPeripheralViewController`) because JUCE does not expose it; the equivalent macOS API is not identified in the evidence. Residual risk: behaviour with third-party BLE controllers is unknown until users report it. Source: PRD.md section 6, research.md section 4, PLATFORM_SUPPORT.md section 3.
- **Likelihood:** High. The test gap is certain.
- **Impact:** Medium. BLE is one of five transports; its defects would reach users with specific controllers.
- **Early warning:** A BLE controller from a user connects but drops, or stalls under dense controller streams (see RISK-16).
- **Mitigation:** BLE central pairing uses the JUCE pairing dialogue, which wraps the system view controller. G4 tests the Mac peer in both directions. The release criteria for MVP state that BLE is verified against a Mac.
- **Fallback:** If G4 fails for a platform, BLE is listed as limited (REQ-CONN-009). After release, user reports are recorded as device observations.
- **Settled by:** Gate G4 for the Mac peer; third-party hardware compatibility cannot be settled and stays under monitoring.
- **Related:** REQ-CONN-004, REQ-CONN-005, REQ-CONN-009, REQ-DEV-008, REQ-QUAL-011; PLATFORM_SUPPORT.md section 3.1; RISK-16.

### RISK-10 — Endpoint identifiers are not stable across reconnections

- **Category:** Platform
- **Description:** Automatic reconnection (K4) matches an endpoint to a logical port first by system identifier, then by name. The CoreMIDI identifier comes from `kMIDIPropertyUniqueID` (for an endpoint, `deviceId + " " + entityId`). Identifiers of virtual ports created by the app are stable (hashed from bundle ID, name and direction). Stability of hardware endpoint identifiers across replug and restart is unverified. Source: research.md section 3, PLATFORM_SUPPORT.md section 5.
- **Likelihood:** Medium.
- **Impact:** Medium. A changed identifier breaks automatic reconnection and forces manual selection.
- **Early warning:** After unplug and replug or a restart, the same device returns with a different identifier and the logical port shows as unmapped.
- **Mitigation:** Matching falls back to the name. The UI shows every unmapped logical port and lets the user select an endpoint (REQ-CONN-017).
- **Fallback:** Name matching and manual re-selection in the UI.
- **Settled by:** Gate G5 (reconnect within 3 s without a restart).
- **Related:** REQ-CONN-016, REQ-CONN-017, REQ-NFR-003; ADR-10; PLATFORM_SUPPORT.md section 5; RISK-14.

### RISK-11 — MIDI behaviour in the background, on lock and after sleep

- **Category:** Platform
- **Description:** It is unverified what happens to open ports and virtual endpoints when the app is suspended, the screen is locked or the device sleeps. JUCE 8.0.9 added the UIScene lifecycle; MidiSurface's behaviour under it is unverified. JUCE 9.0.4 added a disconnection listener; its reliability on real iPad hardware is unverified. Source: PLATFORM_SUPPORT.md section 5, research.md sections 1, 3 and 4.
- **Likelihood:** Medium.
- **Impact:** High. The product is used live; a controller that silently stops sending is a failure during a performance.
- **Early warning:** After returning to the foreground, the monitor shows no traffic although devices are connected; endpoints are missing from the list.
- **Mitigation:** The app saves state before suspension (REQ-DATA-014). Held notes are to be released before suspension (the behaviour is specified in MIDI_SPEC.md; it is a design intention, not yet tested). The target is recovery within 3 s with no restart.
- **Fallback:** A manual reconnect action in the UI. Where the plan's fallback applies, the loss is limited to the recovery step.
- **Settled by:** Gate G5. Pass threshold: connection restored within 3 s without a restart after disconnect and reconnect, and after sleep and return to the foreground.
- **Related:** REQ-NFR-003, REQ-NFR-004, REQ-CONN-015, REQ-CONN-016, REQ-DATA-014; PLATFORM_SUPPORT.md section 5; RISK-08, RISK-10.

### RISK-12 — IDAM on current iPadOS and macOS with USB-C

- **Category:** Platform
- **Description:** IDAM (the USB connection of an Apple mobile device to a Mac, enabled in Audio MIDI Setup) appears as a CoreMIDI endpoint, so MidiSurface needs no app code for it. Apple documentation does not cover it. Forum reports exist both of it working and of USB-C iPad MIDI breakage on macOS 26.4.1. Source: research.md section 4, PLATFORM_SUPPORT.md section 3.1.
- **Likelihood:** Medium.
- **Impact:** Low. USB host mode and network MIDI cover the same use case (iPad with a Mac).
- **Early warning:** The iPad endpoint does not appear on the Mac, or appears and drops under load.
- **Mitigation:** IDAM is treated as an ordinary endpoint (no special code). It is tested on the owner's iPad and Mac in G4.
- **Fallback:** The transport is listed as limited in PLATFORM_SUPPORT.md; users are pointed to USB host mode or network MIDI.
- **Settled by:** Gate G4.
- **Related:** REQ-CONN-007, REQ-CONN-009; PLATFORM_SUPPORT.md section 3.1; PRD.md section 9.

### RISK-13 — Responsive layout conflicts with WYSIWYG

- **Category:** Product
- **Description:** The brief asks for responsive layout (automatic re-arrangement), which conflicts with WYSIWYG: the editor would no longer show the final result. Decision K5 resolves it by staging: fixed layout with contain and stretch modes in MVP, adaptive variants (separate layouts for phone, tablet and desktop sharing bindings) in V1, responsive containers in FUT. The risk is expectation: users may want automatic re-arrangement on iPhone before V1. Source: plan K5, PRD.md section 10 row 2.
- **Likelihood:** Medium.
- **Impact:** Low. The behaviour is a documented scope decision; the effect is on perception and reviews.
- **Early warning:** User or owner feedback asking for reflow on iPhone before V1; MVP testers resizing windows and expecting reflow.
- **Mitigation:** Contain and stretch modes preserve proportions; desktop windows re-fit the surface while being resized (REQ-LAYOUT-006). The layout model keeps placements apart from controls, so variants are added without changing controls.
- **Fallback:** None needed beyond the release plan. If the owner wants it earlier, V1 scope is revised in ROADMAP.md.
- **Settled by:** Accepted as a scope decision; revisited at the end of the MVP stage.
- **Related:** REQ-LAYOUT-004, REQ-LAYOUT-005, REQ-LAYOUT-013, REQ-LAYOUT-014, REQ-LAYOUT-016; ADR-11; PRD.md section 10 row 2.

### RISK-14 — Per-control ports conflict with shareable project files

- **Category:** Product
- **Description:** The brief asks for ports per control and for projects shareable as files; device names in a file would break sharing. Decision K4: the project holds logical ports (for example `main`), and device settings on each device map them to endpoints. The cost is that a project received from someone else needs one mapping step on every new device. Source: plan K4, PRD.md section 10 row 3.
- **Likelihood:** Medium.
- **Impact:** Medium. Without a visible prompt, a shared project opens and appears to do nothing.
- **Early warning:** In a device scenario with an imported project, the tester cannot tell why no MIDI flows.
- **Mitigation:** The app shows every unmapped logical port and lets the user select an endpoint (REQ-CONN-017). The project file contains no device-specific data (REQ-DATA-019).
- **Fallback:** If the prompt proves too easy to miss, add an import-time mapping step in the UI (UI_UX_SPEC.md); the data model does not change.
- **Settled by:** A device scenario in TESTING.md: import a project on a second device and play it.
- **Related:** REQ-CONN-011, REQ-CONN-012, REQ-CONN-017, REQ-DATA-019; ADR-10; PRD.md section 10 row 3; RISK-10.

### RISK-15 — Feedback loops and value jitter with bidirectional MIDI

- **Category:** Functional
- **Description:** Rules K9: a value received from MIDI is never sent back through the binding it came from; while a control is touched, incoming values do not overwrite it. A host that echoes with a delay, or quantises values, can still make a control jump or oscillate, for example just after the finger lifts. Source: plan K9, G7.
- **Likelihood:** Medium.
- **Impact:** Medium. Visible jumps during live use harm trust in the surface.
- **Early warning:** With a Mac DAW echoing values, a control twitches while touched, or a value ping-pongs between two devices.
- **Mitigation:** The rules of ADR-14 and the unit-tested behaviour of REQ-MAP-003 and REQ-MAP-004.
- **Fallback:** Adjust the rules, for example a short ignore window after release.
- **Settled by:** Gate G7: feedback from a Mac without loops and without jitter during touch.
- **Related:** REQ-MAP-002, REQ-MAP-003, REQ-MAP-004; ADR-14; RISK-16.

### RISK-16 — Low latency versus message flooding on slow transports

- **Category:** Functional
- **Description:** Bluetooth and some devices cannot accept dense controller streams. In MVP only deduplication exists (no message when the quantised value is unchanged, REQ-MAP-008); a per-binding rate limit that sends the latest value at the end of each interval is V1 (REQ-MAP-009). In MVP, messages may therefore be dropped or delayed over Bluetooth. Source: PRD.md sections 7.7 and 9, plan K8, K11.
- **Likelihood:** Medium.
- **Impact:** Medium. A fast fader sweep over BLE lags or loses intermediate values.
- **Early warning:** In the BLE scenario with a Mac peer, the receiver shows a delay that grows during a fast sweep, or the monitor shows far more sent than received messages.
- **Mitigation:** Deduplication is part of the send path from the start. The monitor (REQ-MAP-010) makes the effect visible.
- **Fallback:** Bring the latest-value-wins rate limit per binding forward from V1 into the MVP stage (the owner decides, ROADMAP.md changes).
- **Settled by:** A BLE device scenario between iPad and Mac in TESTING.md (the owner has no third-party BLE hardware, see RISK-09).
- **Related:** REQ-MAP-008, REQ-MAP-009, REQ-MAP-010, REQ-CONN-004; RISK-09, RISK-02.

### RISK-17 — Performance Mode exit protection is limited by the operating system

- **Category:** Product
- **Description:** The app can require a deliberate gesture inside the app (REQ-PERF-007) and, per the architect's proposal, keep the display awake (REQ-PERF-008). It cannot block the system Home gesture, Control Centre or notifications. Guided Access is the system-level answer for a user who needs that. The Guided Access statement is the architect's; research.md does not cover it. Source: PRD.md sections 7.3 and 10 row 13.
- **Likelihood:** High. The limitation is certain.
- **Impact:** Low. It is an inherent platform limit; the in-app protection covers accidental exits from the app's own mode.
- **Early warning:** Reports of a performance interrupted by a system gesture or notification.
- **Mitigation:** The exit gesture; the display stays awake in Performance Mode (REQ-PERF-008, pending open question 8); user documentation mentions Guided Access.
- **Fallback:** None possible in the app. The residual risk is accepted and documented for users.
- **Settled by:** Monitoring. The owner records acceptance.
- **Related:** REQ-PERF-001, REQ-PERF-007, REQ-PERF-008; PRD.md section 10 row 13.

### RISK-18 — Future platforms are not covered by the chosen toolchain

- **Category:** Platform
- **Description:** JUCE's CMake API states "Android targets are not currently supported" (Projucer only); no roadmap was found. On Windows, BLE MIDI works only through the WinRT backend (off by default, no pairing dialogue); virtual ports only through Windows MIDI Services (off by default, NuGet package, C++/WinRT); Windows MIDI Services reached general availability on 2026-02-17 while BLE MIDI, RTP-MIDI and Network MIDI 2.0 remain preview. Android has no RTP-MIDI, and UMP virtual endpoints need API 35+. Source: research.md sections 3 and 4, PLATFORM_SUPPORT.md sections 3.3, 3.4, 9.
- **Likelihood:** High. The gaps are documented.
- **Impact:** Medium. Windows and Android are FUT; a new UI or build path may be needed for Android.
- **Early warning:** The core fails to build with GCC or MSVC in CI; platform code appears in a core module; Android is scheduled.
- **Mitigation:** The core is pure C++20 and is built with AppleClang, GCC and MSVC from the first stage (REQ-QUAL-012); platform code is confined to adapters (REQ-ARCH-003); porting changes adapters and the composition root only (REQ-ARCH-004).
- **Fallback:** At FUT planning, choose a build path and UI for Android (outside the scope of this document), reusing the core.
- **Settled by:** Monitoring; reassessed when the owner schedules a FUT item.
- **Related:** REQ-PLAT-004, REQ-PLAT-005, REQ-ARCH-003, REQ-ARCH-004, REQ-QUAL-012; ADR-02, ADR-17; PLATFORM_SUPPORT.md section 9.

### RISK-19 — The portability layers cost performance or complexity

- **Category:** Technical
- **Description:** Display lists, immutable document snapshots and ports add indirection. The risk is allocation or copying on hot paths: the MIDI callback, the per-frame pull and the paint path. Source: plan K8, K10; ARCHITECTURE.md.
- **Likelihood:** Medium.
- **Impact:** Medium. Costs show up as frame time (RISK-01) or latency (RISK-02) and are fixed locally.
- **Early warning:** G2 or G3 profiles show allocation in the MIDI callback or in the per-control paint path; a snapshot is copied rather than shared.
- **Mitigation:** The rules for the MIDI callback (no allocation, no locks, REQ-ARCH-012); delivery of changes at most once per frame (REQ-ARCH-013); a per-control paint budget (DESIGN_SYSTEM.md); measurement in G2 and G3.
- **Fallback:** Flatten the affected layer inside its module; the layering itself is kept.
- **Settled by:** Gates G2 and G3.
- **Related:** REQ-ARCH-011, REQ-ARCH-012, REQ-ARCH-013, REQ-ARCH-014, REQ-NFR-001, REQ-NFR-002; ADR-03, ADR-08, ADR-12.

### RISK-20 — Assumed thread-safety of JUCE MIDI output

- **Category:** Technical
- **Description:** MidiSurface sends on the main thread (ADR-08); only if the G3 fallback is taken does one dedicated sender thread send, and that thread is not the message thread. The thread-safety of `sendMessageNow` is not documented as a guarantee; the CoreMIDI send path takes a `CriticalSection`. Source: research.md section 3, PLATFORM_SUPPORT.md section 5.
- **Likelihood:** Low.
- **Impact:** High. A data race in the send path corrupts output or crashes.
- **Early warning:** ThreadSanitizer reports in the stress test; sporadic corrupted or lost messages in the loopback.
- **Mitigation:** The full suite runs under ThreadSanitizer (REQ-QUAL-010); all sends stay on the main thread (ADR-08); if the G3 fallback is taken, a ThreadSanitizer stress test of the sender thread is added to TESTING.md section 9 in the same change.
- **Fallback:** A single sender thread, as in RISK-02.
- **Settled by:** Gate G3, with ThreadSanitizer and a stress test.
- **Related:** REQ-ARCH-012, REQ-QUAL-010; ADR-08; RISK-02.

### RISK-21 — JUCE on iOS: text input, file dialogs, sharing and accessibility quality

- **Category:** Technical
- **Description:** Unverified in research.md: the current quality of text input (`JuceTextView` exists; older forum posts report limited iOS keyboard handling), iPad popover anchoring of the share sheet (`ContentSharer`, `UIActivityViewController`), and VoiceOver quality (`JuceUIView` builds `accessibilityElements` from component handlers). `FileChooser` uses `UIDocumentPickerViewController` and was verified from source only. This affects the inspector (text fields) and import and export. Source: research.md section 3, PLATFORM_SUPPORT.md section 6.
- **Likelihood:** Medium.
- **Impact:** Medium. Poor text input hurts every inspector field; sharing problems block export.
- **Early warning:** In the Stage 0 device check, a text field cannot be edited reliably, the share sheet does not appear on iPad, or a file picker returns no usable path.
- **Mitigation:** Checked on the owner's iPad in Stage 0 alongside G1. The scope of UI work in the adapter is limited, and the presentation models are testable without GUI.
- **Fallback:** Small native helpers in the Apple platform adapter.
- **Settled by:** A Stage 0 device check on the owner's iPad: TESTING.md scenarios DT-16 (share sheet anchoring) and DT-17 (text entry with the on-screen keyboard).
- **Related:** REQ-EDIT-015, REQ-DATA-016, REQ-DATA-017, REQ-LAYOUT-007, REQ-ARCH-022; ADR-01; PLATFORM_SUPPORT.md section 6.

### RISK-22 — Minimum OS versions

- **Category:** Platform
- **Description:** K12 proposes iPadOS 16, iOS 16 and macOS 12; the owner's devices and the measured performance may change them. Xcode 26.x supports deployment targets from iOS/iPadOS 15 and macOS 11, so the toolchain does not force a higher floor than the proposal; JUCE 9.0.5 sets its default iOS deployment target to 15.0. App Store uploads since 2026-04-28 need Xcode 26 or later. iPadOS 16 is the last version for the iPad 5th generation and iPad Pro 1st generation; iPadOS 15 is the last for the iPad mini 4 and iPad Air 2 (secondary sources). Source: research.md section 5, PLATFORM_SUPPORT.md section 1.
- **Likelihood:** Medium.
- **Impact:** Low. A raised floor reduces the device base but changes no code.
- **Early warning:** G2 passes only on a newer device, or a needed API requires a later OS.
- **Mitigation:** The values are provisional in PRD.md and PLATFORM_SUPPORT.md until G2 reports.
- **Fallback:** Raise the floor to the lowest value that passes G2 and record it.
- **Settled by:** Owner decision 7 at the end of Stage 0.
- **Related:** REQ-PLAT-006; ADR-19; PLATFORM_SUPPORT.md section 1; RISK-01.

### RISK-23 — Framework version churn and vendor dependence

- **Category:** Technical
- **Description:** The brief named JUCE 8; JUCE 9 is current (9.0.7, released 2026-12-07). A perpetual licence covers one major version, not later majors. Pinning to a tag delays fixes: JUCE 9 shipped together with security patches for 8.0.18 and 7.0.15 on the same day. Source: research.md sections 1 and 2.
- **Likelihood:** Medium.
- **Impact:** Medium. Upgrades are planned work; a forced upgrade can cost a licence.
- **Early warning:** A security fix lands in a version newer than the pinned tag; a new major version is announced.
- **Mitigation:** JUCE is confined to `midi_juce`, `ui_juce` and the composition module `app`; it is pinned as a git submodule at `external/JUCE`; an upgrade is a planned task per release (REQ-DEV-006, REQ-DEV-007).
- **Fallback:** Replace the affected adapter; the core is unaffected.
- **Settled by:** Monitoring; the licence is re-checked before each release (REQ-DEV-010).
- **Related:** REQ-ARCH-019, REQ-DEV-006, REQ-DEV-007, REQ-DEV-010; ADR-01, ADR-07; RISK-03.

### RISK-24 — Scope is large for a first release

- **Category:** Process
- **Description:** The product has fourteen control types, an editor, five transports and three platforms. Source: PRD.md sections 6 and 7.
- **Likelihood:** High.
- **Impact:** High. A missed MVP delays everything after it.
- **Early warning:** MVP tasks slipping into V1 scope or V1 work appearing in MVP; tasks that need more than one agent session; Stage 0 gates still open when editor work starts.
- **Mitigation:** The MVP / V1 / FUT split (K11); Stage 0 gates before editor work (REQ-DEV-012); backlog tasks sized for one agent session.
- **Fallback:** Cut scope within MVP by the owner's decision, recorded in ROADMAP.md and PRD.md.
- **Settled by:** Monitoring at the end of each stage.
- **Related:** REQ-DEV-012, REQ-DEV-013; PRD.md section 6; ROADMAP.md; BACKLOG.md.

### RISK-25 — Development by AI agents erodes the architecture or tests

- **Category:** Process
- **Description:** Coding agents may add shortcuts across module boundaries, write tests that mirror the implementation, or mark device-only criteria as done.
- **Likelihood:** Medium.
- **Impact:** High. Erosion defeats the portability and quality goals silently.
- **Early warning:** The build needs an exception to the dependency matrix; coverage rises while contract tests stay unchanged; a device criterion is ticked without a recorded result.
- **Mitigation:** A build-enforced dependency matrix and architecture tests (REQ-QUAL-009); coverage thresholds that fail the build (REQ-QUAL-002 to REQ-QUAL-004); contract tests per port (REQ-QUAL-005); criteria that need a device carry the explicit marking "verified by human on device" (REQ-QUAL-011); rules in AGENTS.md.
- **Fallback:** Revert the offending change; tighten the architecture test.
- **Settled by:** Monitoring; reviewed at each stage end.
- **Related:** REQ-QUAL-001, REQ-QUAL-002, REQ-QUAL-003, REQ-QUAL-005, REQ-QUAL-009, REQ-QUAL-011, REQ-ARCH-002; ADR-02, ADR-17.

### RISK-26 — Three-compiler builds depend on hosted CI

- **Category:** Process
- **Description:** GCC and MSVC builds run only in CI (GitHub Actions); the owner develops on a Mac with AppleClang. The repository host is GitHub (owner decision, 2026-12-20). Without CI the portability guarantee is unchecked. Source: plan (Portability, owner decisions).
- **Likelihood:** Medium.
- **Impact:** Medium. The core can drift to one compiler.
- **Early warning:** CI is not configured by the start of Stage 0; a core change builds only with AppleClang.
- **Mitigation:** Owner decision 5 before Stage 0 starts. Local builds and tests need no cloud service (REQ-DEV-004).
- **Fallback:** If hosted CI is unavailable, use a local container or another host for GCC, and a Windows machine for MSVC (the owner decides), or accept an unchecked guarantee for FUT platforms.
- **Settled by:** Owner decision 5.
- **Related:** REQ-QUAL-012, REQ-DEV-004; ADR-17; RISK-18.

### RISK-27 — AUv3 mode: library exchange and host behaviour not yet proven on a device

- **Category:** Technical
- **Description:** The AUv3 plug-in shares its library with the app through an App Group folder, kept in step by a three-way merge, a `flock` and a base check (ADR-21). G8 proved the appex loads in AUM, MIDI flows, the transport is readable and the group is shared. Not proven on a device: `flock` between app and appex (a suspended process holding a lock in a shared container is killed), the sync under real use, the look of pop-ups inside the host, AUM's window sizes, and the free account's App ID limit over repeated rebuilds (PLATFORM_SUPPORT.md §10 items 28 to 30).
- **Likelihood:** Medium.
- **Impact:** Medium. The worst case is a duplicate "(AUM)" project; the design and its property test keep every saved version. A kill or hang would cost an AUM session.
- **Early warning:** DT-26 steps 6 to 9; a project that reappears after deletion; "(AUM)" copies the owner did not expect; an AUM session that hangs on load.
- **Mitigation:** the lock is held only inside one main-thread call; plug-in writes check their base; a reset replica never deletes; sync failures are logged.
- **Fallback:** without the group (or if `flock` is unsafe) the plug-in uses its own library and says "Library not shared with the app"; drop the periodic sync.
- **Settled by:** DT-26 (`docs/device-tests/2026-12-22-ipad-auv3.md`).
- **Related:** ARCHITECTURE.md ADR-21; DATA_MODEL.md §9.3; PLATFORM_SUPPORT.md §3.5; FAST_TRACK.md "AUv3 debts".

---

## 4. Conflicts in the brief and how they were resolved

PRD.md section 10 is the source of truth. This table restates it; if the two differ, PRD.md wins and this table is corrected.

| # | Conflict or ambiguity | Resolution | Recorded in | Related risk |
|---|---|---|---|---|
| 1 | §16 asks for architecture after a proof of concept; §17 asks for it now. | Architecture binding now except named assumptions, each with a gate G1–G7 and a fallback. | PRD.md §10 | RISK-01, RISK-02, RISK-07, RISK-11 |
| 2 | §9 responsive layout conflicts with §4 WYSIWYG. | K5: fixed in MVP, adaptive in V1, responsive containers in FUT. | PRD.md §10; ADR-11 | RISK-13 |
| 3 | §6 and §8 ports per control versus §11 shareable files. | K4: logical ports in the project, endpoints in device settings. | PRD.md §10; ADR-10 | RISK-14 |
| 4 | §3 prefers `juce::ValueTree`; §2 and §12 require a portable core. | Own typed immutable C++20 model (REQ-ARCH-021). | PRD.md §10; ADR-03 | RISK-19 |
| 5 | §3 names JUCE 8; JUCE 9 is current. | JUCE 9.0.x pinned to a tag, adapters only (REQ-ARCH-019). | PRD.md §10; ADR-01 | RISK-23 |
| 6 | §6 "group/container" and §5 "grouping" read as one feature. | Group control MVP (REQ-CTRL-015); wrap-into-group command V1 (REQ-EDIT-012). | PRD.md §10 | RISK-24 |
| 7 | §6 "absolute or relative control": touch behaviour or MIDI output? | Proposal: both; REQ-CFG-017, REQ-CFG-018 (MVP), REQ-MAP-005 (V1). | PRD.md §10 | none; open question 10 |
| 8 | §7 "transport and real-time messages as needed" names no messages. | Proposal: Start, Continue, Stop only (REQ-MIDI-013); no clock. | PRD.md §10 | none; open question 9 |
| 9 | Open source chosen; Starter permission to publish source unverified; AGPLv3 disputed for the App Store. | Own-code licence decided (Apache-2.0, 2026-12-20). Starter permission to publish source still unconfirmed by the vendor (not requested; repository already public); if refused, owner picks a paid licence, AGPLv3 without App Store, or native Swift UI. | PRD.md §10; ADR-18 | RISK-03, RISK-04, RISK-05 |
| 10 | §4 low latency may fail with JUCE's CPU renderer on iPad. | Gate G2 first; ladder: caching and Metal layer, GPU surface inside JUCE, native Swift UI. | PRD.md §10; ADR-01 | RISK-01 |
| 11 | §15 free Apple account versus features that may need a paid one. | Gate G6; paid account for affected features if it fails (REQ-DEV-005). | PRD.md §10 | RISK-06, RISK-07, RISK-08 |
| 12 | §2 and §16 mention iOS from the start; §15 verifies iPhone after iPad and Mac. | K11: iPhone in V1; G1 still builds for iOS in Stage 0. | PRD.md §10 | RISK-22, RISK-24 |
| 13 | §5 asks for exit protection; the brief is silent on keeping the screen awake. | Proposal: display awake in Performance Mode only (REQ-PERF-008); owner may withdraw. | PRD.md §10 | RISK-17; open question 8 |

---

## 5. Unverified assumptions register

Every item is unverified in Draft 1 and must not be treated as fact in any document. "PS #" is the item number in PLATFORM_SUPPORT.md section 10.

| # | Assumption | Why it matters | Verified by | If false |
|---|---|---|---|---|
| U1 | Build commands work for macOS, simulator, free-account device (PS #1) | Reproducible builds | G1, start of Stage 0 | Adjust procedure; paid account earlier |
| U2 | CoreGraphics holds the frame budget on the owner's iPad, incl. 120 Hz (PS #2) | Decides UI technology | G2 | Fallback ladder (RISK-01) |
| U3 | Default of `JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS`; effect of the Metal layer (PS #3) | Ladder rung 1 | G2 | Next rung |
| U4 | `juce_opengl` works on current iOS (PS #4) | Ladder rung 2 | G2, if rung 1 fails | Go to native Swift UI |
| U5 | Five simultaneous touches reach separate controls under load (PS #5) | Core use case | G2 on device | Input code changes |
| U6 | iOS text input, share-sheet anchoring, VoiceOver are adequate (PS #6) | Inspector, export, accessibility | Stage 0 device check; VoiceOver follow-up | Native helpers (RISK-21) |
| U7 | Touch-to-send under 4 ms; `sendMessageNow` thread-safe (PS #7) | Low latency | G3 | Sender thread (RISK-02, RISK-20) |
| U8 | Each transport works both ways: USB, IDAM, network, BLE, virtual (PS #8) | MVP transports | G4 | Transport limited |
| U9 | Local-network keys, prompt or multicast entitlement for `MIDINetworkSession` (PS #9) | Plist; free-account fit | G4, G6 | Plist and account plan change (RISK-07) |
| U10 | IDAM works on current iPadOS with USB-C (PS #10) | Brief §8 transport | G4 | Limited (RISK-12) |
| U11 | BLE peripheral API on macOS and behaviour on iOS (PS #11) | V1 feature | G4 | Peripheral limited |
| U12 | Required macOS sandbox entitlements (PS #12) | Mac App Store build | G4; V1 App Store preparation | Entitlement list changes |
| U13 | Reconnect within 3 s; stable hardware endpoint IDs (PS #13) | Auto-reconnect | G5 | Name matching; manual reconnect (RISK-10) |
| U14 | MIDI while backgrounded or locked (PS #14) | Live use | G5 | Manual reconnect (RISK-11) |
| U15 | Free account supports background audio, BLE, local network (PS #15) | When to pay | G6 | Paid account (RISK-06) |
| U16 | App Review accepts `audio` background mode for MIDI-only app (PS #16) | Virtual ports on App Store | Follow-up at V1 preparation | Ports limited (RISK-08) |
| U17 | Mac feedback without loops or jitter (PS #17) | Rules K9 | G7 | Change rules (RISK-15) |
| U18 | Starter permits publishing own source (PS #18) | Open-source plan | Open owner decision (vendor confirmation not requested and may be unobtainable; repository public since 2026-12-20; `docs/LICENSING.md` §2) | Other licence path (RISK-03) |
| U19 | Git submodule is not distribution, clause 1.17 (PS #19) | Repository layout | Open owner decision (vendor confirmation may be unobtainable; `docs/LICENSING.md` §2) | Other delivery of JUCE |
| U20 | Outside PR authors need no seat; cap not aggregated across unaffiliated contributors (PS #20) | Contributor policy | Open owner decision (as U19); before opening to contributors | Seats or no outside code (RISK-04) |
| U21 | `juce_core` has the same dual licence as other modules (PS #21) | Licence analysis | Read 2026-12-20: `juce_core.h` says `AGPLv3/Commercial` | Analysis adjusted |
| U22 | Current Apple terms on copyleft apps (PS #22) | Copyleft builds | Before each release | Route stays closed (RISK-05) |
| U23 | Catch2 and nlohmann/json licences fit (PS #23) | Dependency policy | Read in `docs/LICENSING.md` (2026-12-20): Boost 1.0 and MIT | Replace dependency |
| U24 | Android BLE peripheral support (PS #24) | FUT platform | At FUT planning | Absent on Android |
| U25 | Third-party AGPLv3 JUCE builds versus the permissive licence (PS #25) | Licence clarity | Follow-up | README notice |
| U26 | USB hardware needed on iPad and iPhone (PS #26) | User documentation | G4 | Documentation only |
| U27 | JUCE's kiosk mode on iPadOS and iOS hides the status bar, lets the home indicator auto-hide and defers system edge gestures | Protection against leaving Performance Mode by accident (REQ-PERF-007) | Stage 0 on the owner's iPad; device scenario DT-19 | Decided by an ADR after the check: a limitation documented in PLATFORM_SUPPORT.md, or a new port in `application` implemented by `platform_apple`. `ui_juce` never contains Objective-C++ (ARCHITECTURE.md section 5.18) |
| U28 | CoreMIDI virtual ports work on hosted macOS CI runners | The `midi_juce` loopback tests need them to run in CI | G1, start of Stage 0 | Those tests run on the developer's Mac only (TESTING.md) |
| U29 | A project or state file written by temporary file and rename survives sudden power loss intact | REQ-DATA-015 is met for termination of the process; pure modules cannot call `fsync`, so durability across power loss is not guaranteed | Not measured; recorded as a known limit (DATA_MODEL.md section 9) | A durable-write port implemented in an adapter, added by an ADR if a loss is ever observed |

---

## 6. Open questions for the owner

Each question must be answered by the latest point shown. "Stage 0 code" means any code published in the repository.

**1. Licence of the project's own code.** Context: the plan's reading of JUCE Starter and the App Store calls for a permissive licence for the own code (RISK-05). Options: Apache-2.0 or MIT. Recommendation: Apache-2.0 for its patent grant; both work. Decide: before Stage 0 code is published. **Decided 2026-12-20:** Apache-2.0, copyright holder "the MidiSurface authors"; Apache-2.0 text in the root `LICENSE`; holder wording in `docs/LICENSING.md` §1.

**2. Written vendor confirmation of the Starter tier for a public repository.** Context: RISK-03; the permissive-licence reading of clause 2.3 and the submodule reading of clause 1.17 are inferences. Options: ask the JUCE vendor to confirm in writing that the Starter tier allows a public repository of the app's own source with JUCE as a git submodule. If refused: a paid tier, AGPLv3 without App Store distribution, or native Swift UI without JUCE. Recommendation: ask; it costs one email. Decide: before Stage 0 code is published (passed on 2026-12-20 without an answer); a new deadline is the owner's. **Status 2026-12-20:** the confirmation has not been requested or obtained; the owner made the repository public knowing this. `external/JUCE/LICENSE.md` says the JUCE team gives no compliance confirmations, so a written confirmation may not be obtainable. Which route replaces it (the project's own reading of the EULA, legal advice, a paid tier, or another licence path) is an open owner decision. This question and RISK-03 stay open (`docs/LICENSING.md` §2).

**3. Free or paid app, donations, and the JUCE tier.** Context: RISK-04; the Starter cap is USD 20k of revenue or funding in 12 months and donations count. Options: free without donations (Starter); free with donations (Starter, watch the cap); paid app (Indie, USD 800 perpetual per developer, once the cap is passed). Recommendation: stay on Starter until the cap is approached and plan the Indie purchase from the first revenue. Decide: before the MVP release.

**4. Whether outside contributions are accepted.** Context: every person modifying JUCE-dependent code needs a seat (clause 1.7); outside authors are unverified (U20). Options: accept contributions to the pure modules only; accept all; accept none. Recommendation: no outside code contributions until the vendor answers question 2 and the seat question. Decide: before the repository is opened to contributors.

**5. Repository host and CI.** Context: RISK-26; the three-compiler matrix assumes GitHub Actions. Options: GitHub with Actions; another host with equivalent CI. Recommendation: GitHub with Actions, as the plan assumes. Decide: before Stage 0 starts. **Decided 2026-12-20:** GitHub with Actions; the repository is public.

**6. When to join the paid Apple Developer Program.** Context: RISK-06; USD 99 per year; needed for TestFlight, the App Store and notarisation. Options: now; when G6 fails; at V1. Recommendation: wait for G6 and join earlier if it fails. Decide: at the latest before V1; earlier if gate G6 fails.

**7. Minimum OS versions.** Context: RISK-22; K12 proposes iPadOS/iOS 16 and macOS 12. Options: keep; raise to the lowest version that passes G2 on the owner's devices. Recommendation: keep the proposal unless G2 or an API requires a raise. Decide: end of Stage 0.

**8. Keep the display awake in Performance Mode (REQ-PERF-008).** Context: the architect proposed it because an idle lock ends a performance as surely as an accidental exit; the brief is silent (PRD.md section 10 row 13). Options: confirm; withdraw. Recommendation: confirm; the cost is one system call. Decide: before the MVP release.

**9. Real-time messages.** Context: PRD.md section 10 row 8; the brief says "transport and real-time messages as needed". Options: Start, Continue and Stop only (REQ-MIDI-013); add MIDI clock generation. Recommendation: Start, Continue, Stop only; clock generation brings timing accuracy needs not covered by the gates. Decide: before V1 planning.

**10. "Absolute or relative control".** Context: PRD.md section 10 row 7. Options: read as both a touch mode (REQ-CFG-017, REQ-CFG-018; MVP) and MIDI relative encodings (REQ-MAP-005; V1); or only one of them. Recommendation: both, as written. Decide: confirm before the MVP backlog is finalised.

**11. Visual identity and design questions Q1–Q7 of DESIGN_SYSTEM.md section 16.** Context: Q1 identity (neutral dark greys, cyan tooling accent, amber default control colour, flat ring-style knobs); Q2 light or high-contrast theme (not planned, FUT); Q3 feedback tick on incoming MIDI (shown); Q4 per-key VoiceOver access on the keyboard (not in V1); Q5 chrome text scaling capped at 1.35x (yes); Q6 meter peak-hold markers (not included, beyond brief §6); Q7 default colour for new controls (one colour, `amber`). Recommendation: the proposal in each row. The owner reviews golden images of all controls before MVP UI work starts. Decide: before MVP UI work starts.

**12. The name "MidiSurface".** Context: it is a working name; no trademark or App Store name check has been done. Options: keep after a check; rename. Recommendation: run a name and trademark check before the V1 App Store preparation. Decide: before V1.

**13. Accessibility beyond contrast.** Context: the brief does not mention accessibility; PRD.md requires contrast only (REQ-UX-004), and DESIGN_SYSTEM.md section 14 guarantees non-colour cues. Screen-reader support and system text scaling are specified there as proposals and marked `FUT` (DESIGN_SYSTEM.md sections 14.3, 14.4 and question Q8). Options: leave out; add basic screen-reader labels in V1; add both. Recommendation: add screen-reader labels before an App Store release, text scaling later. Decide: before V1 planning. Following the "Reduce Motion" setting (DESIGN_SYSTEM.md section 9.4) is part of the same decision.

**14. Disabling a control.** Context: DESIGN_SYSTEM.md section 11.0 defines a disabled visual state, but no requirement lets the user or the app disable a control and DATA_MODEL.md has no property for it (DATA_MODEL.md open question Q1). Options: keep the state reserved; add a requirement and a property. Recommendation: keep it reserved. Decide: before V1 planning.

**15. Velocity sensitivity of drum pads and keyboard keys.** Context: the brief does not ask for it; velocity is fixed per binding (DATA_MODEL.md open question Q2). Options: fixed velocity; velocity from the touch position inside the pad or key. Recommendation: fixed in MVP and V1. Decide: before V1 planning.

**16. "Send all values" and "panic" actions.** Context: the brief does not ask for either, so neither is specified. Without them, values reach the target only through gestures and preset recall, and a note left sounding after a lost connection is stopped by playing that note again. Options: none; add "send all values" (re-send every current value to the connected ports) and "panic" (all notes off on every channel) as user actions. Recommendation: add both in V1; they are small and common in MIDI controllers. Decide: before V1 planning.

**17. Interaction questions UQ1–UQ4 of UI_UX_SPEC.md section 15.** Context: UQ1 the Performance Mode strip stays in place and collapses its content instead of hiding fully (hiding would re-fit the surface or cover controls); UQ2 exit hold of 1000 ms, fixed; UQ3 double-tap does not reset faders; UQ4 Performance Mode does not lock the screen orientation. Recommendation: accept the proposals in the draft. Decide: before the MVP user-interface epics start.

**18. Reopening the last project at launch.** Context: the app starts in the project library; the brief asks for nothing else, so nothing else is specified (an earlier draft highlighted the last opened project and was removed for that reason). Options: keep; highlight the last opened project; reopen it directly, in the mode it was left in. Recommendation: decide after the MVP is used on a device, because iPadOS ends background apps and a performer may then want to return to the same project at once.

---

## 7. Review cadence

- The register is re-read at the end of every stage and whenever a gate result is recorded.
- When a gate result is recorded in ARCHITECTURE.md, the agent that records it updates the status of every linked risk in this register in the same change, and removes the matching row from section 5 or marks it verified with the date.
- Stage 0: after each gate result. Stages MVP and V1: at the stage end, with the owner reading the summary table and section 6.
- Status changes of risks owned by `owner` or `both` are confirmed by the owner. Agents propose changes; the owner approves a move to `Accepted` or `Closed` for the Legal, Process and Product risks.
- A new risk is added with the next free ID and the same entry structure; an ID is never reused.
- Draft 1 changes to Draft 2 when the first gate result is recorded.
