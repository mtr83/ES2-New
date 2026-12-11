#pragma once

#include "core/GameStateManager.hpp"
#include "core/ModernClockLoop.hpp"
#include "core/VolFileSystem.hpp"
#include "parser/DtsShape.hpp"
#include "sim/ArenaSimulation.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace es2::ui {

struct PrototypeFrameState {
    ArenaSnapshot arena;
    std::string_view dtsModelPath;
    GameState gameState = GameState::Shell;
    std::size_t selectedShellMenuItem = 0;
    double elapsedSeconds = 0.0;
    float manualRotation = 0.0F;
    bool autoRotate = true;
    float previewZoom = 1.0F;
};

class PrototypeRuntime {
public:
    PrototypeRuntime(
        SDL_Window* window,
        std::uint64_t performanceFrequency,
        const VolFileSystem& volumes,
        const std::vector<std::string>& dtsModels,
        std::optional<DtsShapeSummary>& dtsShape,
        std::size_t selectedModelIndex
    );

    [[nodiscard]] bool running() const noexcept;
    void pollEvents();
    bool update();
    [[nodiscard]] PrototypeFrameState frameState() const;

private:
    void setWindowTitle(const char* title);

    SDL_Window* window_;
    const VolFileSystem& volumes_;
    const std::vector<std::string>& dtsModels_;
    std::optional<DtsShapeSummary>& dtsShape_;
    bool running_ = true;
    GameStateManager states_;
    ModernClockLoop simulationClock_;
    ArenaSimulation arena_;
    double previousElapsedSeconds_ = 0.0;
    double elapsedSeconds_ = 0.0;
    double renderElapsedSeconds_ = 0.0;
    double renderInterpolationAlpha_ = 0.0;
    float manualRotation_ = 0.0F;
    bool autoRotate_ = true;
    float previewZoom_ = 1.0F;
    std::size_t selectedShellMenuItem_ = 0;
    std::size_t selectedModelIndex_ = 0;
};

} // namespace es2::ui
