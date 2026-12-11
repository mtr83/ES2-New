#include "ui/PrototypeRuntime.hpp"

#include "render/DtsWireframePreview.hpp"
#include "ui/PrototypeAssets.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <string>
#include <utility>

namespace es2::ui {

namespace {

constexpr float RotationIncrement = 0.261799388F;
constexpr float FullRotation = 6.28318530718F;

} // namespace

PrototypeRuntime::PrototypeRuntime(
    SDL_Window* window,
    std::uint64_t performanceFrequency,
    const VolFileSystem& volumes,
    const std::vector<std::string>& dtsModels,
    std::optional<DtsShapeSummary>& dtsShape,
    std::size_t selectedModelIndex
)
    : window_(window),
      volumes_(volumes),
      dtsModels_(dtsModels),
      dtsShape_(dtsShape),
      simulationClock_(performanceFrequency, SDL_GetPerformanceCounter()),
      selectedModelIndex_(selectedModelIndex) {}

bool PrototypeRuntime::running() const noexcept {
    return running_;
}

void PrototypeRuntime::pollEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            running_ = false;
            continue;
        }
        if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) {
            continue;
        }

        if (states_.currentState() == GameState::Shell &&
            (event.key.key == SDLK_UP || event.key.key == SDLK_DOWN)) {
            selectedShellMenuItem_ = selectedShellMenuItem_ == 0 ? 1 : 0;
            continue;
        }
        if (states_.currentState() == GameState::Shell &&
            (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) &&
            selectedShellMenuItem_ == 1) {
            running_ = false;
            continue;
        }

        if (states_.currentState() == GameState::Simulation) {
            if (event.key.key == SDLK_J || event.key.key == SDLK_L) {
                manualRotation_ = std::remainder(
                    manualRotation_ +
                        (event.key.key == SDLK_L ? RotationIncrement : -RotationIncrement),
                    FullRotation);
                autoRotate_ = false;
                continue;
            }
            if (event.key.key == SDLK_T) {
                autoRotate_ = !autoRotate_;
                continue;
            }
            if (event.key.key == SDLK_R) {
                manualRotation_ = 0.0F;
                autoRotate_ = true;
                arena_.reset();
                continue;
            }
        }

        auto command = GameCommand::None;
        if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) {
            command = GameCommand::Confirm;
        } else if (event.key.key == SDLK_ESCAPE) {
            command = GameCommand::Back;
        } else if ((event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT) &&
                   states_.currentState() == GameState::Simulation &&
                   !dtsModels_.empty()) {
            const auto direction = event.key.key == SDLK_RIGHT ? 1 : -1;
            const auto count = static_cast<std::ptrdiff_t>(dtsModels_.size());
            const auto nextIndex = static_cast<std::size_t>(
                (static_cast<std::ptrdiff_t>(selectedModelIndex_) + direction + count) %
                count);
            std::string error;
            auto nextShape = loadDtsPreview(volumes_, dtsModels_[nextIndex], error);
            if (!nextShape) {
                std::cerr << "Cannot switch DTS preview to " << dtsModels_[nextIndex]
                          << ": " << error << '\n';
                continue;
            }
            auto nextPreview = makeDtsWireframePreview(*nextShape);
            if (!nextPreview || nextPreview.lines->empty()) {
                std::cerr << "Cannot switch DTS preview to " << dtsModels_[nextIndex]
                          << ": "
                          << (nextPreview ? "no drawable polygons" : nextPreview.error)
                          << '\n';
                continue;
            }
            if (!SDL_SetWindowTitle(
                    window_, modelTitle(dtsModels_[nextIndex]).c_str())) {
                std::cerr << "Cannot update window title: " << SDL_GetError() << '\n';
                running_ = false;
                continue;
            }
            selectedModelIndex_ = nextIndex;
            dtsShape_ = std::move(nextShape);
            continue;
        } else if (states_.currentState() == GameState::Simulation &&
                   (event.key.key == SDLK_PLUS || event.key.key == SDLK_EQUALS ||
                    event.key.key == SDLK_KP_PLUS)) {
            previewZoom_ = std::min(previewZoom_ * 1.2F, 3.0F);
        } else if (states_.currentState() == GameState::Simulation &&
                   (event.key.key == SDLK_MINUS || event.key.key == SDLK_KP_MINUS)) {
            previewZoom_ = std::max(previewZoom_ / 1.2F, 0.5F);
        } else if (states_.currentState() == GameState::Simulation &&
                   event.key.key == SDLK_0) {
            previewZoom_ = 1.0F;
        }

        const auto commandResult = states_.handleCommand(command);
        if (commandResult == GameCommandResult::ExitRequested) {
            running_ = false;
        } else if (commandResult == GameCommandResult::StateChanged) {
            simulationClock_.reset(SDL_GetPerformanceCounter());
            if (states_.currentState() == GameState::Simulation) {
                previousElapsedSeconds_ = 0.0;
                elapsedSeconds_ = 0.0;
                renderInterpolationAlpha_ = 0.0;
                arena_.reset();
            }
            const std::string title =
                states_.currentState() == GameState::Simulation
                    ? (dtsShape_ ? modelTitle(dtsModels_[selectedModelIndex_])
                                 : "EarthSiege 2 - Simulation")
                    : "EarthSiege 2 - Hangar";
            setWindowTitle(title.c_str());
        }
    }
}

bool PrototypeRuntime::update() {
    if (states_.currentState() == GameState::Simulation) {
        const auto* keyboard = SDL_GetKeyboardState(nullptr);
        if (keyboard == nullptr) {
            std::cerr << "Cannot read SDL keyboard state: " << SDL_GetError() << '\n';
            running_ = false;
            return false;
        }
        const ArenaInput arenaInput{
            .turnLeft = keyboard[SDL_SCANCODE_A],
            .turnRight = keyboard[SDL_SCANCODE_D],
            .moveForward = keyboard[SDL_SCANCODE_W],
            .moveBackward = keyboard[SDL_SCANCODE_S],
            .fire = keyboard[SDL_SCANCODE_SPACE]
        };
        const auto update = simulationClock_.advanceAt(SDL_GetPerformanceCounter());
        const auto fixedStepSeconds = simulationClock_.fixedDeltaSeconds();
        renderInterpolationAlpha_ = update.interpolationAlpha;
        if (update.stepCount > 0) {
            previousElapsedSeconds_ =
                elapsedSeconds_ + fixedStepSeconds * (update.stepCount - 1);
            elapsedSeconds_ += fixedStepSeconds * update.stepCount;
            for (std::uint32_t step = 0; step < update.stepCount; ++step) {
                arena_.tick(arenaInput, fixedStepSeconds);
            }
        }
        renderElapsedSeconds_ =
            previousElapsedSeconds_ +
            (elapsedSeconds_ - previousElapsedSeconds_) * update.interpolationAlpha;
        if (update.droppedTimeSeconds > 0.0) {
            std::cerr << "Simulation catch-up capped; dropped "
                      << update.droppedTimeSeconds << " seconds.\n";
        }
    } else {
        simulationClock_.reset(SDL_GetPerformanceCounter());
        renderElapsedSeconds_ = 0.0;
        renderInterpolationAlpha_ = 0.0;
    }
    return true;
}

PrototypeFrameState PrototypeRuntime::frameState() const {
    return {
        .arena = arena_.interpolatedState(renderInterpolationAlpha_),
        .dtsModelPath = dtsModels_.empty()
                            ? std::string_view{}
                            : std::string_view(dtsModels_[selectedModelIndex_]),
        .gameState = states_.currentState(),
        .selectedShellMenuItem = selectedShellMenuItem_,
        .elapsedSeconds = renderElapsedSeconds_,
        .manualRotation = manualRotation_,
        .autoRotate = autoRotate_,
        .previewZoom = previewZoom_
    };
}

void PrototypeRuntime::setWindowTitle(const char* title) {
    if (!SDL_SetWindowTitle(window_, title)) {
        std::cerr << "Cannot update window title: " << SDL_GetError() << '\n';
        running_ = false;
    }
}

} // namespace es2::ui
