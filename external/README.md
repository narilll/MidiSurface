# External dependencies

Git submodules pinned to release tags (ARCHITECTURE.md ADR-07). Nothing is downloaded at configure time.

| Dependency | Path | Tag | Licence |
|---|---|---|---|
| JUCE | `external/JUCE` | 9.0.7 | Dual: AGPLv3 or the JUCE 9 End User Licence Agreement. This project uses the JUCE licence (free Starter tier), not AGPLv3 (ADR-18). Adapters and `app` only. |
| Catch2 | `external/Catch2` | v3.16.1 | Boost Software License 1.0 |
| nlohmann/json | `external/nlohmann_json` | v3.12.0 | MIT |
