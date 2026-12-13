// Demo scenes for the graphics engine (platform neutral: run on the device and in the PC
// preview, tools/fw:gfx_preview).
#pragma once

#include <cstddef>

#include "src/gfx/gfx.h"

namespace ui {

// Number of demo scenes and the name of scene i (nullptr if i is out of range).
size_t sceneCount();
const char* sceneName(size_t i);

// Defines the named scene on the engine (clear, beginScene ... endScene). Returns false for
// an unknown name and leaves the engine untouched.
bool buildScene(const char* name, gfx::Engine& engine);

}  // namespace ui
