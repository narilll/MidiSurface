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

Why a permissive licence: the JUCE EULA and App Store distribution both rule out a copyleft licence on the combined work (`RISKS.md` RISK-05, `PLATFORM_SUPPORT.md` §8.2, §8.6).

## 2. JUCE written confirmation: absent, still open

The written confirmation from the JUCE vendor that the Starter tier allows a public repository of the app's own source, with JUCE as a git submodule (`RISKS.md` §6 question 2, RISK-03), **has not been requested and has not been obtained**. The repository is public (`RISKS.md` §6 question 5), so the owner published it before this confirmation existed. RISK-03 stays `Open`. The readings it rests on (clause 2.3 on open-source licences, clause 1.17 on distribution of the framework, and whether `juce_core` carries the same dual licence as the three module headers read) are inferences, not vendor statements.

What the submodule's own `external/JUCE/LICENSE.md` says (`Verified`): the framework is dual-licensed under AGPLv3 and the JUCE licence (the JUCE 9 End User Licence Agreement); using it without AGPLv3 means agreeing to that EULA; and "The JUCE team cannot provide compliance confirmations, nor any other legal advice" — a question about specific usage needs the EULA itself or the owner's own legal advice. Whether the vendor will give the written confirmation the plan asks for is therefore itself unknown.

## 3. Dependencies

Versions are the submodule tags of `external/README.md`; the licence is read from the file named in the last column (`Verified`).

| Dependency | Version | Licence | Licence file read | Linked into |
|---|---|---|---|---|
| JUCE | 9.0.7 | Dual: AGPLv3 or the JUCE 9 End User Licence Agreement. This project uses the JUCE EULA (free Starter tier), not AGPLv3 (ADR-18). | `external/JUCE/LICENSE.md` | the adapters and `app` only |
| Catch2 | v3.16.1 | Boost Software License 1.0 | `external/Catch2/LICENSE.txt` | test targets only |
| nlohmann/json | v3.12.0 | MIT | `external/nlohmann_json/LICENSE.MIT` | `ms_storage` only |

The JUCE licence file points to an SPDX inventory of the third-party software inside JUCE (`external/JUCE/JUCE.spdx.json`). It has not been reviewed for this document (`Unverified`).

### CI-only tools (not linked into the product, not vendored)

Named by ADR-07 and `ARCHITECTURE.md` §15. None is a dependency of the shipped app. Their licences are not stored in this repository and were not checked here (`Unverified`); check them if the tool's output or code ever enters the repository.

| Tool | Version | Where used |
|---|---|---|
| `ajv-cli` | 5.0.0 (`npx`, exact version) | schema check of `docs/examples/` (`ARCHITECTURE.md` §15.7, `DATA_MODEL.md` §13.2) |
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

Apple (`Documented`, `PLATFORM_SUPPORT.md` §8.6; `RISKS.md` RISK-05): there is no official JUCE statement on AGPLv3 through the App Store, and the current Apple terms on copyleft apps are `Unverified`. The Apple Developer Program terms that apply to a release (and what a free account allows) are not recorded beyond `PLATFORM_SUPPORT.md` (gate G6) and are `Unverified` here.

## 5. Re-check before each release

Before each release (REQ-DEV-010) re-read: the JUCE EULA and the JUCE tier against revenue and donations (`RISKS.md` RISK-04); the Apple Developer Program terms and their rules on copyleft; the licence file of every dependency in §3 at its pinned tag; and whether the JUCE vendor confirmation of §2 has been obtained. Record the date and result in the release record (`TESTING.md` §15.1, T-160).
