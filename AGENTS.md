# AGENTS.md

## 1. Orientation

MidiSurface is a standalone universal MIDI controller app for iPadOS and macOS, then iPhone. The repository is specification-first: `docs/` defines the product; code follows it task by task. The status register in `docs/BACKLOG.md` is the current state; empty means start at T-001.

Dependencies point inward: pure modules (ISO C++20) know nothing of JUCE or the operating system, JSON stays private to `storage`, and adapters implement the ports the inner modules own (ARCHITECTURE.md §4).

## 2. The task loop

One session, one task.

1. **Pick** the lowest-numbered `todo` task whose dependencies are `done`, or `awaiting human` where BACKLOG.md "Human-verified criteria" allows; mark it `in progress` in the status register. A human-only task gets its hand-off (step 6), becomes `awaiting human`; pick again. Done when: one task is `in progress`, or you have reported which dependency blocks the lowest open task.
2. **Read** every section the task's **Spec** names, and the module's entries in ARCHITECTURE.md §5 and TESTING.md §8 where they exist. Done when: you can name the section that defines each acceptance criterion.
3. **Red.** Write the tests under **Tests first** (TESTING.md §3, §5). Done when: each fails on its own assertion, not on an unrelated compile error. A `docs` task writes down its stated check instead.
4. **Green.** Write the minimum code to pass them, inside the task's **Module**; refactor while green. Done when: they pass and `git status` shows changes only where the **Module** field allows.
5. **Check.** Run the pre-commit check (section 7). Done when: it exits 0.
6. **Accept.** Walk the acceptance criteria one by one, then the BACKLOG.md Definition of done; an item whose tool a later task builds is reported not yet applicable. Agent criterion: run its command, keep the output. Human-on-device criterion: build, then prepare its result file (section 5) with the gate or `DT-NN` and an empty result. Done when: every criterion is met with output in hand or is a prepared hand-off, which stays `awaiting human`.
7. **Update** the task's status-register row, and every document describing a behaviour, interface or name you changed. Done when: searching `docs/` for each changed name finds only current descriptions.
8. **Commit and report** (section 5): what was done, the command output proving each agent criterion, what waits for the owner, with file paths. Done when: the report holds all three.

While [docs/FAST_TRACK.md](docs/FAST_TRACK.md) is in force, work packages follow it instead of steps 3 to 8.

## 3. Stop and ask

Set the task to `blocked`, note the question, propose the change (document, section, lines) and wait for the owner when:

- the documents leave a needed decision open, or two documents disagree;
- the task needs a change outside its **Module** or a new dependency;
- the next step needs a gate result or device verdict not yet recorded;
- an acceptance criterion cannot be verified as written;
- the work would change a requirement, a release label, a JSON field or a public port.

## 4. Hard rules

- **Module boundaries.** A module includes only what its dependency-matrix row allows (ARCHITECTURE.md §6.1, §6.2); JUCE, platform headers and nlohmann/json stay in their owning modules. New behaviour is a new type plus one registration line (extension recipes, §14).
- **Composition root.** Dependencies arrive through constructors; only `app` names concrete adapters; state lives in owned objects, never in globals or singletons (ADR-16).
- **Real-time path.** The MIDI input path is allocation-free, lock-free apart from the snapshot hand-off, log-free and UI-free; the UI reads values once per frame (§9.3).
- **Errors** cross module boundaries as `Result` (§11).
- **Tests** assert behaviour through public interfaces with shared doubles (TESTING.md §7); every port implementation passes its contract suite (ARCHITECTURE.md §7.1).
- **Design tokens** supply every colour, size and duration in drawing and UI code; `colour_literal_check` enforces it (DESIGN_SYSTEM.md §3, §15).
- **Dependencies and licences.** JUCE, Catch2 and nlohmann/json are the only third-party code dependencies, plus the bundled fonts Barlow Semi Condensed and JetBrains Mono (SIL OFL 1.1, ADR-20); another needs an ADR and the owner's approval. Only permissively licensed code enters the repository, JUCE under its Starter licence excepted (PLATFORM_SUPPORT.md §8.7). The project's own code carries the Apache-2.0 licence the owner chose (`LICENSE`, recorded in `docs/LICENSING.md`).
- **Unverified facts** in PLATFORM_SUPPORT.md (§10) are assumptions until their gate is recorded in ARCHITECTURE.md §16.0; report any you rely on.

## 5. Git and hand-off

- One branch per task, `t-NNN-<slug>`. Small commits that each build, message `T-NNN: <imperative summary>`.
- Correct published history with a new commit.
- The owner merges once CI is green (TESTING.md §12).
- Result files: `docs/gates/Gn-YYYY-MM-DD.md` for gates, `docs/device-tests/YYYY-MM-DD-<device>.md` for device scenarios, from the templates of TESTING.md §13.0 and §14. The agent creates the file and fills commit, preset and build; the human who ran it writes every measurement and verdict; the agent then copies the recorded verdict into ARCHITECTURE.md §16.0 or PLATFORM_SUPPORT.md.

## 6. Document map

| Document | Holds | Read it |
|---|---|---|
| [BACKLOG.md](docs/BACKLOG.md) | tasks, Definition of done, status register | every session |
| [ROADMAP.md](docs/ROADMAP.md) | gate fallbacks §7, task states §9 | when a gate outcome or owner decision changes the plan |
| [ARCHITECTURE.md](docs/ARCHITECTURE.md) | modules, matrix, ports, threading, recipes, build, ADRs | before touching a module or adding a type, port or adapter |
| [TESTING.md](docs/TESTING.md) | test kinds, doubles, commands, gates §13, device scenarios §14 | when writing tests; when **Verified by** names a device scenario or gate |
| [FAST_TRACK.md](docs/FAST_TRACK.md) | ground rules of the owner-approved fast track, its departures and debts | while it is in force |
| [PRD.md](docs/PRD.md) | requirements, glossary §5, releases §6 | when a requirement's wording or a term is in question |
| [DATA_MODEL.md](docs/DATA_MODEL.md) | file format, migrations §10, validation §11 | before changing a JSON field or writing a migration |
| [MIDI_SPEC.md](docs/MIDI_SPEC.md) | encoding, feedback, learn, test vectors | when a task touches MIDI bytes or value conversion |
| [UI_UX_SPEC.md](docs/UI_UX_SPEC.md) | screens, gestures, notices §11, shortcuts §12 | when a gesture, shortcut or screen layout is in question |
| [DESIGN_SYSTEM.md](docs/DESIGN_SYSTEM.md) | tokens, rendering budget §2, anatomy §11 | when choosing a colour, size or animation |
| [PLATFORM_SUPPORT.md](docs/PLATFORM_SUPPORT.md) | transports, entitlements, licensing §8 | before using a platform capability or transport |
| [RISKS.md](docs/RISKS.md) | open owner questions §6 | before stopping to ask |

First session: this file; BACKLOG.md up to the status register; ROADMAP.md §1; ARCHITECTURE.md §4–§6; TESTING.md §2, §5; then the task's **Spec**.

## 7. Commands

The repository is the source: `cmake --list-presets` once T-001 has created the presets; until then TESTING.md §11. The loop needs **the pre-commit check**: TESTING.md §11.2.

Confirmed commands: none yet; gate G1 (T-009) records them here (TESTING.md §13.1 step 6).
