#pragma once

#include "core/GameStateManager.hpp"
#include "parser/DtsShape.hpp"
#include "sim/ArenaSimulation.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <string>
#include <string_view>

namespace es2::ui {

bool renderPrototypeFrame(
    SDL_Renderer* renderer,
    SDL_Texture* shellBackground,
    SDL_Texture* terrainTexture,
    const ArenaSnapshot& arena,
    const DtsShapeSummary* dtsPreview,
    std::string_view dtsModelPath,
    GameState state,
    std::size_t selectedShellMenuItem,
    double elapsedSeconds,
    float manualRotation,
    bool autoRotate,
    float previewZoom,
    std::string& error
);

} // namespace es2::ui
