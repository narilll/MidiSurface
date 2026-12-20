# MidiSurface — Roadmap

| | |
|---|---|
| Purpose | The delivery plan: stages, their entry and exit criteria, milestones, the gate decision points of Stage 0 and how the backlog is kept. The work itself is in `BACKLOG.md`. |
| Status | Draft 1 |
| Owns | Stage definitions, milestones M1–M5, contingency epics `C-Gn`, task states and backlog maintenance rules |
| Related documents | `BACKLOG.md` (epics, tasks, stories, requirement coverage), `PRD.md`, `ARCHITECTURE.md` (§16.0 gate outcome log, ADRs), `TESTING.md` (gate procedures, device scenarios, release acceptance), `PLATFORM_SUPPORT.md`, `RISKS.md` (owner questions §6) |

Size is stated as task counts and as human device sessions. This document contains no dates and no durations.

---

## 1. Principles

1. **Gates first.** No MVP work starts until each gate G1–G7 has passed or its fallback has been adopted and recorded (REQ-DEV-012, REQ-DEV-013). The gates test the assumptions the architecture rests on: command-line builds (G1), rendering (G2), latency (G3), transports (G4), reconnection (G5), the free Apple account (G6) and feedback (G7). G2 is measured first after G1, because its fallback ladder has the largest effect on later work.
2. **Stage 0 builds real foundations.** Stage 0 code in production modules is kept and meets every quality rule. Only the synthetic surface and the measurement code in `tools/gate_bench` and `tools/midi_peer` are tooling.
3. **Vertical slices.** Stage 1 is ordered by milestones that each end with something the owner can play on the iPad and the Mac. M1 plays a fixed surface; every later milestone adds a capability to a working app.
4. **Test-first, one task per session.** Every task names the tests to write first and measurable acceptance criteria; an agent takes the lowest-numbered ready task (BACKLOG.md, "Picking the next task").
5. **Human-on-device hand-offs.** What an agent cannot verify — gates, device scenarios, owner decisions — is a separate task verified by a human, with a result file in `docs/gates/` or `docs/device-tests/`. An agent prepares the file and never writes a verdict.
6. **Re-planning rule.** A gate outcome, a failed device scenario or an owner decision that changes scope is turned into backlog changes before the next task starts (section 7). Stage 2 stories become task blocks only when Stage 1 is done.

## 2. Stage overview

| Stage | Goal | Platforms | Epics | Tasks | Human device sessions | Exit criteria (summary) |
|---|---|---|---|---|---|---|
| 0 Foundation and proof of concept | Real repository foundation; thin production slices; gates G1–G7 decided | macOS, iPadOS | E-01 to E-06 | 55 | 7 (one per gate) | Every gate passed or fallback adopted; ADRs, §16.0 and PLATFORM_SUPPORT.md updated; minimum OS decided; backlog re-validated |
| 1 MVP | The MVP scope of the PRD on Mac and iPad | macOS, iPadOS | E-10 to E-23 | 105 | 6 (M1, M2, M3, M4, gate re-runs, acceptance) | MVP checklist of TESTING.md complete |
| 2 V1 | Remaining brief scope, iPhone, App Store preparation | macOS, iPadOS, iOS | E-30 to E-40 | 32 stories (tasks when planned) | 7 (E-30.6, E-32.3, E-35.2, E-35.3, E-37.1, E-40.1, E-40.2) | V1 checklist of TESTING.md complete; DT-21 passed |
| 3 Future | Windows, Android, MIDI 2.0, responsive containers, OSC | + Windows, Android | E-50 to E-54 | not planned | not planned | Defined when planned |

Task counts per epic:

| Stage 0 | Tasks | Stage 1 | Tasks |
|---|---|---|---|
| E-01 Repository, build and quality foundation | 9 | E-10 Domain: model, registry, design tokens | 11 |
| E-02 Core slices for the gates | 13 | E-11 MIDI codec and mapping | 3 |
| E-03 Rendering proof | 12 | E-12 Control engine and built-in MVP control types | 10 |
| E-04 Latency and feedback proof | 6 | E-13 Layout engine | 2 |
| E-05 Transports and lifecycle proof | 10 | E-14 Storage | 18 |
| E-06 Stage 0 close-out | 5 | E-15 Routing and connections | 5 |
| | | E-16 Presentation: display lists and surface models | 8 |
| | | E-17 UI adapter: shell and Performance Mode | 6 |
| | | E-18 Editing core | 7 |
| | | E-19 Edit Mode UI | 14 |
| | | E-20 Project library, import and export | 4 |
| | | E-21 MIDI monitor, logging and settings | 5 |
| | | E-22 Application state machine, lifecycle and settings | 6 |
| | | E-23 MVP hardening and acceptance | 6 |

18 tasks are verified wholly or partly by a human (10 in Stage 0, 8 in Stage 1).

---

## 3. Stage 0 — Foundation and proof of concept

**Goal.** Build the repository foundation (build system, module helper, architecture test, quality tooling, three-compiler CI) and thin, production-quality slices of the modules the gates need, then measure gates G1–G7 with `gate_bench` and `midi_peer`.

**Entry criteria.**
- The documentation set is complete and approved by the owner.
- The owner has chosen the repository host and CI (RISKS.md §6 question 5); T-007 needs it.
- The owner has an iPad, a Mac, a class-compliant USB MIDI device and a free Apple account.

**Scope.**

| Epic | Goal |
|---|---|
| E-01 | The repository builds, tests and checks itself on three compilers; G1 measured (T-009). |
| E-02 | Foundation, MIDI codec for the MVP kinds, value store, routing ports with fakes and the JUCE backend; loopback soak (T-022). |
| E-03 | Design tokens, component tokens and the built-in theme, display lists and paint inputs, knob, XY pad and meter painters, renderer, `ControlView`, goldens, `gate_bench render`; G2 measured (T-034). |
| E-04 | `midi_peer`, timing decorator, feedback scenario; G3 (T-038) and G7 (T-040) measured. |
| E-05 | Network session and Bluetooth ports with adapters, port map and `Router`, capabilities, `gate_bench echo`; G4 (T-048), G5 (T-049), G6 (T-050) measured. |
| E-06 | Gate records copied into PLATFORM_SUPPORT.md and ARCHITECTURE.md, minimum OS decided, licences documented, backlog re-validated (T-051 to T-055). |

**Order of the gates.** G1 (T-009) → G2 (T-034) → G3 (T-038, depends on T-034) → G7 (T-040) → G4, G5, G6 (T-048, T-049, T-050). Agent work of E-02 to E-05 proceeds in parallel with human gate runs where dependencies allow.

**Exit criteria.**
- [ ] `docs/gates/` holds a record with a verdict for each of G1 to G7.
- [ ] ARCHITECTURE.md §16.0 lists every outcome and adopted fallback; no ADR tied to a gate is `Provisional` (T-053).
- [ ] PLATFORM_SUPPORT.md shows every gate verdict, every G4 failure as limited, and the paid-account features (T-051).
- [ ] The minimum OS versions are decided and recorded (T-052, REQ-PLAT-006).
- [ ] `docs/LICENSING.md` exists with the owner's licence decision (T-054).
- [ ] The backlog is re-validated with the owner's approval and contingency tasks for every adopted fallback (T-055).
- [ ] CI is green on every job on the close-out commit.

**Owner actions and decisions.**
- Licence of own code: decided, Apache-2.0 (2026-12-20). JUCE written confirmation: not requested, repository already public; still open (RISKS.md §6 question 2; `docs/LICENSING.md`).
- Before T-007: repository host and CI (question 5).
- At gate runs: run and record G1 to G7 and the scenarios they include (DT-01 to DT-06, DT-08 to DT-11).
- End of Stage 0: minimum OS (question 7; T-052); answers to questions 10, 11 and 17 before MVP UI work (T-055); decision on the window-chrome ADR drafted in T-053 (RISKS.md U27).
- If G6 fails: paid Apple account earlier (question 6).

**Deliverables.** Building repository with CI; production modules `foundation`, `midi` (MVP kinds), `design` (tokens), `control_engine` (value store), `routing` (ports, input pipeline, router), `application` (two ports), `presentation` (three painters), adapters `midi_juce`, `platform_apple`, `ui_juce` (renderer, control view, Bluetooth dialogue); tools `gate_bench` and `midi_peer`; seven gate records; updated ADRs and PLATFORM_SUPPORT.md; `docs/LICENSING.md`.

---

## 4. Stage 1 — MVP

**Goal.** Deliver the MVP scope on macOS and iPadOS: knob, fader, button, XY pad, drum pad, label, group and pages; the editor; MIDI 1.0 CC, notes, program change, pitch bend and channel pressure with feedback, several messages per control, learn and monitor; USB, virtual ports, network session and Bluetooth central; library, autosave, import and export.

**Entry criteria.** Stage 0 exit criteria met (T-055 `done`).

**Scope.** Epic sections in BACKLOG.md follow the milestones, not the id order.

| Epic | Goal |
|---|---|
| E-10 | Immutable model with factories, theme overrides, control-type registry and validation. |
| E-11 | Value transforms, range mapping and surface compilation. |
| E-12 | Engine (gestures, inbound, touch priority and race repair, frames) and the seven MVP control types. |
| E-13 | Fit, resolve, hit test, snapping. |
| E-22 | Facade, modes, MIDI wiring, notices, suspend and resume. |
| E-16 | Painters of all MVP types, value text, surface animator, Performance surface model, notices, minimal connections model. |
| E-17 | Look and feel, main window, Performance view, composition root. |
| E-14 | Codec, migration, validation, repositories, settings, opening projects, minimal library. |
| E-18 | Commands, history, clipboard, autosave. |
| E-19 | Canvas, palette, inspector, binding editor, learn, pages, groups, shortcuts, views. |
| E-20 | Library operations, import and export. |
| E-21 | Monitor, log sinks, settings. |
| E-15 | Complete connections screen and persisted port maps. |
| E-23 | Golden matrix, traceability, soak, gate re-runs, acceptance, inspection. |

**Milestones.**

| Milestone | Outcome | Tasks | Completed by |
|---|---|---|---|
| M1 | A hard-coded surface plays MIDI in both directions on Mac and iPad. | T-056 to T-101 | T-101 (DT-02, DT-03, DT-12, DT-19) |
| M2 | The surface is loaded from a project file. | T-102 to T-119 | T-119 (DT-02, DT-03 with a project file) |
| M3 | The surface can be edited and saved. | T-120 to T-140 | T-140 (DT-17, DT-18, DT-22) |
| M4 | Library, import and export, connections panel and monitor are complete. | T-141 to T-154 | T-154 (DT-04 to DT-06, DT-08 to DT-11, DT-16, DT-23) |
| M5 | Acceptance. | T-155 to T-160 | T-160 |

**Exit criteria** (the MVP checklist of TESTING.md, release acceptance).
- [ ] Every MVP requirement has its evidence; the traceability check passes (T-156).
- [ ] CI green on the release commit; every pure module ≥ 90 % lines and ≥ 80 % branches.
- [ ] Golden matrix complete for every MVP control type and screen and reviewed by the owner (T-155).
- [ ] Every MVP vector of MIDI_SPEC.md and every DATA_MODEL.md §11.2 code an MVP build can raise has a passing test.
- [ ] G2, G3, G4, G5 and G7 re-run on the release build (T-158).
- [ ] DT-01 to DT-06, DT-08 to DT-19, DT-22 and DT-23 PASS on the owner's iPad and Mac (T-159).
- [ ] Limited transports and the final minimum OS recorded in PLATFORM_SUPPORT.md.
- [ ] Inspection review and licence re-check recorded (T-160).
- [ ] The schema check passes on `docs/examples/`.

**Owner actions and decisions.**
- Before UI epics (E-16, E-17, E-19): design questions DESIGN_SYSTEM.md Q1–Q7 and UI questions UQ1–UQ4 (RISKS.md §6 questions 11 and 17), absolute or relative default (question 10); confirmed in T-055.
- At milestones: device checks T-101, T-119, T-140, T-154.
- At M5: golden review (T-155), gate re-runs (T-158), acceptance sessions (T-159), free or paid distribution and keep-awake behaviour (questions 3 and 8; T-160).
- Questions 14 (disable a control) and 15 (velocity) are answered before the inspector work of T-130 if they change it.

**Deliverables.** MidiSurface MVP for macOS and iPadOS, built from the command line; all MVP device-test records; gate re-run records; review record; updated PLATFORM_SUPPORT.md.

---

## 5. Stage 2 — V1

**Goal.** Complete the brief scope: the remaining control types, advanced MIDI, several logical ports, editor completion, presets, adaptive variants and iPhone, custom themes, Bluetooth peripheral, keyboard operation, project switching in Performance Mode, and App Store preparation.

**Entry criteria.** Stage 1 exit criteria met. Owner questions due before V1 planning answered: realtime messages (RISKS.md §6 question 9), accessibility (13), send-all and panic (16, answered as out of scope: no stories exist for them), paid account (6), name check (12).

**Scope.** E-30 remaining control types; E-31 advanced MIDI; E-32 several logical ports; E-33 editor completion; E-34 presets; E-35 adaptive variants and iPhone; E-36 custom themes; E-37 Bluetooth peripheral; E-38 keyboard operation; E-39 project switching; E-40 App Store preparation. Each epic has stories with requirements, modules and acceptance criteria in BACKLOG.md.

**Milestones.** Defined when Stage 2 is planned. Proposed order: E-31 and E-32 (format changes first, one schema version step), then E-30, E-33, E-34, then E-35 and E-37, then E-36, E-38, E-39, and E-40 last.

**Exit criteria** (the V1 checklist of TESTING.md).
- [ ] Everything of the MVP checklist still holds.
- [ ] Every V1 requirement has its evidence; golden matrix extended to V1 types, variants and iPhone screens.
- [ ] Every V1 vector of MIDI_SPEC.md passes.
- [ ] DT-01 to DT-25 PASS; DT-12, DT-14, DT-15, DT-17 and DT-19 repeated on iPhone.
- [ ] G2, G3 and G5 re-run on iPhone; G4 includes the Bluetooth peripheral.
- [ ] DT-21 PASS: a signed build validates for App Store submission.

**Owner actions.** Paid Apple account; App Store metadata and name; device sessions listed in section 2.

**Deliverables.** V1 for macOS, iPadOS and iOS ready for App Store submission.

---

## 6. Stage 3 — Future

**Goal.** Windows (E-50), Android (E-51), MIDI 2.0 (E-52), responsive containers (E-53), OSC (E-54). Each epic in BACKLOG.md states its goal, prerequisites and open questions. Planning starts after V1 with an owner decision on order; OSC first needs a PRD requirement.

---

## 7. Gate decision points

| Gate | Measured in | Pass rule (TESTING.md) | Fallback if it fails | Affected epics and tasks |
|---|---|---|---|---|
| G1 Command-line build | T-009, after T-007 and T-008 | Every step from a clean clone without the Xcode GUI, except the one-time profile trust | Adjust the build procedure (C-G1); or move to the paid account earlier | E-01 (T-001, T-002, T-008), ADR-07; RISKS.md §6 question 6 |
| G2 Rendering | T-034, after T-033 | ≥ 99 % of refresh intervals present a new frame; p99 main-thread work per frame ≤ refresh period | Ladder: C-G2.1, then C-G2.2, then C-G2.3 | E-03 (T-030, T-031), E-17, the views of E-14, E-19, E-20, E-21, E-15; ADR-01, ADR-19 |
| G3 Touch-to-send latency | T-038, after T-034 and T-037 | p99 < 4 ms; longest main-thread callback ≤ 8 ms | Sender thread with a queue and per-frame coalescing of feedback (C-G3) | E-22 (T-085), E-12 (T-072, T-073); ADR-08 |
| G4 Transports | T-048, after T-047 | Per transport both directions deliver every message in order; 30-minute soak with zero loss and reordering | Transport listed as limited in PLATFORM_SUPPORT.md (C-G4) | E-06 (T-051), E-15 (T-151), T-154 |
| G5 Reconnection and resume | T-049, after T-047 | First message both ways within 3 s, no restart, 10 repetitions per case | Manual reconnect in the UI (C-G5) | E-22 (T-087), E-15 (T-150, T-151) |
| G6 Free Apple account | T-050, after T-047 | Every MVP feature works on the free account | Paid account for the affected features (C-G6) | T-046, T-051; RISKS.md §6 question 6 |
| G7 Feedback | T-040, after T-039 | Zero sends caused by inbound values; zero inbound changes on a touched channel; final value equals last sent; no step-back > 2 % for ≥ 2 frames | Release hold-off `kReleaseHold`, also after wheel input (C-G7) | E-12 (T-073, T-074); ADR-14; MIDI_SPEC.md §9.3 |

After each gate-run task:
- **T-009 (G1) fails:** C-G1 is added before T-010 continues on devices; agent work on pure modules continues because it does not depend on device builds.
- **T-034 (G2) fails:** C-G2.1 is planned and G2 re-run; if it still fails, C-G2.2; if that fails, C-G2.3 replaces `ms_ui_juce` per ARCHITECTURE.md §14.6 and the view tasks of Stage 1 are rewritten for the new adapter. `presentation` and everything below stay unchanged.
- **T-038 (G3) fails:** C-G3 adds tasks to `ms_application` (sender thread behind `RouterSink`) and `ms_control_engine` (feedback coalesced per frame) before T-085.
- **T-040 (G7) fails:** C-G7 adds `kReleaseHold` to T-073's scope and its vectors to MIDI_SPEC.md §9.3.
- **T-048 (G4) fails for a transport:** T-051 lists it as limited; the connections tasks (T-151) show it as limited; C-G4 is planned only if the owner wants a native adapter for it (REQ-CONN-008).
- **T-049 (G5) fails:** C-G5 adds a reconnect action to T-150 and T-151.
- **T-050 (G6) fails:** C-G6 records the paid-account features and the owner decides on the account (question 6).

**Contingency epics** (no task detail until adopted; T-055 turns an adopted one into tasks):

| Id | Trigger | Content |
|---|---|---|
| C-G1 | G1 fails | Build-procedure changes, signing scripts, documented one-time steps |
| C-G2.1 | G2 fails | Static-layer caching tuned, dynamic-bounds repaint reduced, Metal-backed rendering on Apple platforms |
| C-G2.2 | G2 fails after C-G2.1 | GPU-backed renderer inside JUCE for `DrawListRenderer` and `ControlView` |
| C-G2.3 | G2 fails after C-G2.2 | Native Swift UI adapter replacing `ms_ui_juce` (ARCHITECTURE.md §14.6) |
| C-G3 | G3 fails | Sender thread with an SPSC queue; per-frame coalescing of feedback |
| C-G4 | G4 fails for a transport and the owner wants it | Native adapter for that transport |
| C-G5 | G5 fails | Manual reconnect action and its notice |
| C-G6 | G6 fails | Paid-account set-up and capability changes |
| C-G7 | G7 fails | Release hold-off `kReleaseHold` (MIDI_SPEC.md §9.3) |

---

## 8. Epic dependencies and critical path

```
Stage 0
  E-01 ──► E-02 ──► E-03 (G2) ──► E-04 (G3, G7) ──┐
              │                                     ├──► E-06 (close-out)
              └──────────► E-05 (G4, G5, G6) ──────┘
Stage 1
  E-06 ──► E-10 ──► E-11 ──► E-12 ──┐
              └──► E-13 ────────────┼──► E-22 ──► E-16 ──► E-17 ══ M1
                                    │
  E-17 ──► E-14 ══ M2 ──► E-18 ──► E-19 ══ M3
  E-19 ──► E-20 ──► E-21 ──► E-15 ══ M4 ──► E-23 ══ M5
Stage 2
  E-23 ──► E-31, E-32 ──► E-30, E-33, E-34 ──► E-35, E-37 ──► E-36, E-38, E-39 ──► E-40
Stage 3
  E-40 ──► E-50 ──► E-51;  E-52, E-53, E-54 independent after E-40
```

**Critical path.** T-001 → T-002 → T-003 → T-010 → T-023 → T-024 → T-025 → T-026 → T-027 → T-030 → T-031 → T-032 → T-033 → T-034 (G2) → T-038 (G3) → T-051 → T-052 → T-055 → model (T-056 to T-061) → registry (T-064 to T-066) → mapping (T-067 to T-069) → engine (T-070 to T-074) → T-083 → T-085 → T-086 → T-087 → T-092 to T-094 → T-098 → T-099 → T-100 → T-101 (M1) → storage (T-102 to T-114) → T-118 → T-119 (M2) → T-125 → T-126 → T-139 → T-140 (M3) → T-153 → T-154 (M4) → T-158 → T-159 → T-160 (M5). The human gate runs T-034 and T-038 are on the path; G4 to G7 run alongside it.

---

## 9. Backlog maintenance

**Task states.**

| State | Meaning |
|---|---|
| `todo` | Not started (default; not listed in the status register). |
| `in progress` | An agent or person is working on it. |
| `awaiting human` | Agent criteria met; a human criterion is open. |
| `blocked` | Cannot proceed; the note names the blocker (a failed gate, an owner question, a defect in another task). |
| `done` | Every acceptance criterion met and the Definition of done holds. |
| `dropped` | Removed from scope by a recorded decision; the id stays. |

States are recorded in the status register of BACKLOG.md.

**Numbering.** Task ids `T-NNN` are numbered in file order and are never reused or renumbered. A task added later takes the next free number and is placed in the epic it belongs to; its **Depends on** may name only lower ids, so a task that must precede existing work is written as a new task and the existing task's dependencies are updated. Epic ids are two digits and never reused; contingency epics use `C-Gn` until adopted, when they get the next free epic id of their stage. Story ids are `E-NN.n`.

**From V1 stories to tasks.** When Stage 1 is done, each Stage 2 story is split into task blocks in the format of BACKLOG.md (one module per task, about 400 lines of production code with tests at most), keeping the story's requirements and acceptance criteria; the story row then lists its task ids. Stories that change the file format are planned first and share one schema version step.

**Gate outcomes.** T-055 applies them: for each adopted fallback, the contingency epic becomes tasks, affected tasks get new dependencies or a changed scope with a dated note, and ARCHITECTURE.md §16.0 links the change. The same applies when a re-run in T-158 fails.

**Coverage.** The appendix of BACKLOG.md maps every requirement to tasks and stories. It is regenerated whenever a **Requirements** line or story row changes; every MVP requirement must be named by a Stage 0 or Stage 1 task and every V1 requirement by a story or task.

**Review cadence.** At the end of each milestone and stage the owner reviews this roadmap, the status register and RISKS.md (§7 review cadence).
