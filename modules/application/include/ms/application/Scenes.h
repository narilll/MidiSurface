#pragma once

#include "ms/model/Project.h"

#include <string>
#include <vector>

namespace ms::application {

// Scenes of a sceneMorph control (UI_UX_SPEC §7.8b, DATA_MODEL §8): slot k (1-based) is the
// preset "preset-k". Pure helpers; AppFacade wires them. Thread: main.
[[nodiscard]] std::string sceneId(int slot);
[[nodiscard]] const model::Preset* findScene(const model::Project& project, int slot);

// The letter slot k (1-based) shows: 'A' for slot 1, 'B' for slot 2, ...
[[nodiscard]] char sceneLetter(int slot);

// lerp(a, b, t) of every (control, channel) present in both presets; the rest is left out.
[[nodiscard]] std::vector<model::PresetEntry> morphEntries(const model::Preset& a,
                                                           const model::Preset& b, double t);

}  // namespace ms::application
