# Licensing

This document records the licence terms that apply to MidiSurface: the licence of its own code, the licence of every dependency, and what is known and unknown about the JUCE and Apple terms. It is not legal advice. Facts are marked `Verified` (read in a file of this repository), `Documented` (established by `PLATFORM_SUPPORT.md` §8 or `RISKS.md`, itself not confirmed by the vendor) or `Unverified`. Last written 2026-12-20 (T-054).

## 1. The project's own code

| Item | Decision |
|---|---|
| Licence | Apache-2.0 |
| Text | `LICENSE` at the repository root (the unmodified Apache-2.0 text) |
| Copyright holder wording | "the MidiSurface authors" |
| Decided by | the owner, 2026-12-20 (`RISKS.md` §6 question 1) |

No `NOTICE` file and no per-file licence headers are added; Apache-2.0 requires neither.

Why a permissive licence: the plan reads clause 2.3 of the JUCE EULA as incompatible with a copyleft licence on the combined work (an inference, `PLATFORM_SUPPORT.md` §8.2), and copyleft apps on the App Store are doubtful (§8.6; current Apple terms are `Unverified`). A permissive licence avoids both questions.

## 2. JUCE written confirmation: absent, still open

The written confirmation from the JUCE vendor that the Starter tier allows a public repository of the app's own source, with JUCE as a git submodule (`RISKS.md` §6 question 2, RISK-03), **has not been requested and has not been obtained**. The repository is public (`RISKS.md` §6 question 5): the owner made it public on 2026-12-20 knowing that this confirmation had not been requested. RISK-03 stays `Open`. The readings it rests on (clause 2.3 on open-source licences and clause 1.17 on distribution of the framework) are inferences, not vendor statements. `juce_core` carries the same dual licence as the other modules (`Verified`: `external/JUCE/modules/juce_core/juce_core.h`, `license: AGPLv3/Commercial`, JUCE 9.0.7).

What the submodule's own `external/JUCE/LICENSE.md` says (`Verified`): the framework modules are dual-licensed under AGPLv3 and the JUCE licence (the JUCE 9 End User Licence Agreement); using it without AGPLv3 means agreeing to that EULA; and "The JUCE team cannot provide compliance confirmations, nor any other legal advice" — a question about specific usage needs the EULA itself or the owner's own legal advice. A written vendor confirmation may therefore not be obtainable. Which route replaces it (rely on the project's own reading of the EULA, take legal advice, a paid tier, or another licence path) is an open owner decision.

## 3. Dependencies

Versions are the submodule tags of `external/README.md`; the licence is read from the file named in the last column (`Verified`).

| Dependency | Version | Licence | Licence file read | Linked into |
|---|---|---|---|---|
| JUCE | 9.0.7 | Dual: AGPLv3 or the JUCE 9 End User Licence Agreement. This project uses the JUCE EULA (free Starter tier), not AGPLv3 (ADR-18). | `external/JUCE/LICENSE.md` | the adapters and `app` only |
| Catch2 | v3.16.1 | Boost Software License 1.0 | `external/Catch2/LICENSE.txt` | test targets only |
| nlohmann/json | v3.12.0 | MIT | `external/nlohmann_json/LICENSE.MIT` | `ms_storage` only |
| Barlow Semi Condensed (Medium, SemiBold; fonts) | google/fonts `ofl/barlowsemicondensed`, main | SIL Open Font License 1.1 | `app/resources/fonts/OFL-BarlowSemiCondensed.txt` | `app` (BinaryData `ms_fonts`, ADR-20); notice in Settings → Open-source licences |
| JetBrains Mono (Medium, Bold; fonts) | v2.304 | SIL Open Font License 1.1 | `app/resources/fonts/OFL-JetBrainsMono.txt` | `app` (BinaryData `ms_fonts`, ADR-20); notice in Settings → Open-source licences |
| libwebp (inside JUCE) | as bundled in JUCE 9.0.7 | BSD-3-Clause | `external/JUCE/modules/juce_graphics/image_formats/libwebp/COPYING` | binaries via `adapters/ui_juce` (JUCE); notice in Settings → Open-source licences |
| HarfBuzz (inside JUCE) | as bundled | Old MIT (JUCE SPDX: MIT-Modern-Variant) | `external/JUCE/modules/juce_graphics/fonts/harfbuzz/COPYING` | same |
| SheenBidi (inside JUCE) | as bundled | Apache-2.0 | `external/JUCE/modules/juce_graphics/unicode/sheenbidi/LICENSE` | same |
| LunaSVG, PlutoVG (inside JUCE) | as bundled | MIT | `external/JUCE/modules/juce_graphics/drawables/lunasvg/LICENSE`, `.../plutovg/LICENSE` | same |
| IJG libjpeg (inside JUCE) | release 10 | IJG licence (needs the "based in part on the work of the Independent JPEG Group" statement) | `external/JUCE/modules/juce_graphics/image_formats/jpglib/README` | same |
| libpng, zlib (inside JUCE) | 1.6.58, as bundled | PNG Reference Library License v2, Zlib | `.../pnglib/LICENSE`, `external/JUCE/modules/juce_core/zip/zlib/LICENSE` | same |

The JUCE-bundled rows are the libraries found by `nm` on the iOS Release binaries of the AltStore build (2026-12-27); FLAC, Ogg, Vorbis, Opus, VST3, LV2 and AudioUnitSDK are absent. Re-run the check at each release (§5). The PATENTS file of libwebp is not reproduced.

### Third-party data

| Data | Source | Licence | Used in |
|---|---|---|---|
| Ableton Live Volume fader curve, 128 dB values (CC 0–127) | github.com/2slabs/gain-stage, `references/live-fader-curve.tsv` (measured in Live 12.4 beta) | MIT | `modules/presentation/include/ms/presentation/paint/LiveVolumeCurve.h` |
| Ableton Live Volume fader curve, 128 dB values (CC 0–127), copied into the Bitwig script | github.com/2slabs/gain-stage, `references/live-fader-curve.tsv` (measured in Live 12.4 beta) | MIT | `integrations/bitwig/MidiSurfaceLiveSet.control.js` |

The curve data's MIT notice (copyright 2026 2SLABS, LLC, and the permission text) is reproduced in the header of `LiveVolumeCurve.h`, above the table in the Bitwig script, and in Settings → Open-source licences.

The JUCE licence file points to an SPDX inventory of the third-party software inside JUCE (`external/JUCE/JUCE.spdx.json`). It has not been reviewed for this document (`Unverified`).

### CI-only tools (not linked into the product, not vendored)

Named by ADR-07 and `ARCHITECTURE.md` §15. None is a dependency of the shipped app. Their licences are not stored in this repository and were not checked here (`Unverified`); check them if the tool's output or code ever enters the repository.

| Tool | Version | Where used |
|---|---|---|
| `ajv-cli` | 5.0.0 (`npx`, exact version) | schema check of `docs/examples/` (`ARCHITECTURE.md` §15.7, `DATA_MODEL.md` §13.2) |
| `cmake`, `ninja` | Homebrew, unpinned | configure and build in the macOS jobs |
| Node.js (`npx`) | runner image | runs `ajv-cli` |
| `actions/checkout` | v7.0.1 (pinned commit) | `.github/workflows/ci.yml` |
| `actions/upload-artifact` | v7.0.2 (pinned commit) | `.github/workflows/ci.yml`, coverage report |
| `clang-tidy`, `clang-format` | Homebrew `llvm@22` | lint and format checks (`ARCHITECTURE.md` §15.3) |
| `llvm-cov`, `llvm-profdata` | from the Xcode toolchain, via `xcrun` | coverage (`ARCHITECTURE.md` §15) |

## 4. JUCE and Apple terms

JUCE (`Documented`, `PLATFORM_SUPPORT.md` §8.1 to §8.5; `RISKS.md` RISK-03, RISK-04):
- The free Starter tier has a revenue or funding cap of USD 20k in the trailing 12 months; donations are treated as counting towards it. Above it an Indie licence is needed.
- Every person who contributes to or modifies source that links JUCE needs a licence seat (clause 1.7); whether outside pull-request authors who never build JUCE need one is `Unverified`.
- A perpetual licence covers one major version and its minor updates, not later majors.
- Whether a third party's AGPLv3 build of JUCE interacts with Apache-2.0 on MidiSurface's own code is `Unverified` (`PLATFORM_SUPPORT.md` §8.5).

Anyone who builds the app needs their own JUCE licence (the EULA or AGPLv3); this repository grants none. The Apache-2.0 licence covers MidiSurface's own files only, not JUCE.

Apple (`Documented`, `PLATFORM_SUPPORT.md` §8.6; `RISKS.md` RISK-05): there is no official JUCE statement on AGPLv3 through the App Store, and the current Apple terms on copyleft apps are `Unverified`. 

Apple Developer Program (`Documented`, `PLATFORM_SUPPORT.md` §7; `RISKS.md` RISK-06):
- Distribution through TestFlight or the App Store, or of a macOS build with Developer ID and notarization, needs the paid programme (USD 99 a year); a free account cannot distribute.
- A free account is for development: up to 3 registered devices, provisioning profiles that expire after 7 days.
- The Small Business Program commission is 15 % (up to USD 1M proceeds).
- Whether each feature (virtual ports, BLE, local network) works on a free account is settled by gate G6.
- The current Apple Developer Program agreement itself was not read (`Unverified`).

## 5. Re-check before each release

Before each release (REQ-DEV-010) re-read: the JUCE EULA and the JUCE tier against revenue and donations (`RISKS.md` RISK-04); the Apple Developer Program terms and their rules on copyleft; the licence file of every dependency in §3 at its pinned tag; whether the JUCE confirmation of §2 (or its replacement route) has been settled; and that the app carries the nlohmann/json MIT notice and keeps JUCE copyright notices (JUCE clause 2.9, `PLATFORM_SUPPORT.md` §8.2). Record the date and result in the release record (`TESTING.md` §15.1, T-160).

Release record (binary releases through AltStore, `tools/release_altstore.sh`):

| Version | Date | JUCE EULA re-read (clause 1.2.1 changed 2026-12-10), revenue inside the Starter cap | JUCE seat holder recorded (clause 1.8) | Notices in Settings → Open-source licences complete |
|---|---|---|---|---|
| 0.1.0 | to be filled by owner at release | to be filled by owner at release | to be filled by owner at release | yes (JUCE-bundled libraries added 2026-12-27) |
