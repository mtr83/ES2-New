#include "ui/PrototypeViews.hpp"

#include "render/DtsWireframePreview.hpp"

#include <cmath>
#include <iterator>

namespace es2::ui {
namespace {

bool fillRect(
    SDL_Renderer* renderer,
    const SDL_FRect& rect,
    Uint8 red,
    Uint8 green,
    Uint8 blue
) {
    return SDL_SetRenderDrawColor(renderer, red, green, blue, SDL_ALPHA_OPAQUE) &&
           SDL_RenderFillRect(renderer, &rect);
}

bool drawLine(
    SDL_Renderer* renderer,
    float x1,
    float y1,
    float x2,
    float y2,
    Uint8 red,
    Uint8 green,
    Uint8 blue
) {
    return SDL_SetRenderDrawColor(renderer, red, green, blue, SDL_ALPHA_OPAQUE) &&
           SDL_RenderLine(renderer, x1, y1, x2, y2);
}

bool renderHangar(
    SDL_Renderer* renderer,
    SDL_Texture* background,
    std::size_t selectedItem
) {
    if (!SDL_RenderTexture(renderer, background, nullptr, nullptr)) {
        return false;
    }
    if (!fillRect(renderer, {12, 12, 276, 112}, 5, 14, 21) ||
        !SDL_SetRenderDrawColor(renderer, 117, 160, 83, SDL_ALPHA_OPAQUE) ||
        !SDL_RenderDebugText(renderer, 24, 22, "EARTHSIEGE 2 - REBUILD") ||
        !SDL_RenderDebugText(renderer, 24, 38, "PROTOTYPE - NOT A PLAYABLE GAME")) {
        return false;
    }

    const char* options[] = {
        "SIMULATION PREVIEW",
        "EXIT"
    };
    for (std::size_t index = 0; index < std::size(options); ++index) {
        const auto y = 57.0F + static_cast<float>(index) * 16.0F;
        if (index == selectedItem &&
            !fillRect(renderer, {20, y - 2.0F, 258, 14}, 25, 47, 42)) {
            return false;
        }
        if (!SDL_SetRenderDrawColor(
                renderer,
                index == selectedItem ? 180 : 117,
                index == selectedItem ? 211 : 160,
                index == selectedItem ? 121 : 83,
                SDL_ALPHA_OPAQUE) ||
            !SDL_RenderDebugText(
                renderer, 27, y, index == selectedItem ? "> " : "  ") ||
            !SDL_RenderDebugText(renderer, 43, y, options[index])) {
            return false;
        }
    }
    return SDL_SetRenderDrawColor(renderer, 175, 184, 164, SDL_ALPHA_OPAQUE) &&
           SDL_RenderDebugText(renderer, 24, 94, "UP/DOWN SELECT  ENTER ACTIVATE") &&
           SDL_RenderDebugText(renderer, 24, 108, "ESC EXIT");
}

bool renderDtsPreview(
    SDL_Renderer* renderer,
    const DtsShapeSummary& shape,
    double elapsedSeconds,
    float manualRotation,
    bool autoRotate,
    float zoom,
    std::string& error
) {
    constexpr SDL_Rect previewClip{390, 160, 220, 220};
    constexpr SDL_FRect previewRect{390, 160, 220, 220};
    if (!fillRect(renderer, {378, 145, 244, 244}, 7, 18, 22) ||
        !SDL_SetRenderDrawColor(renderer, 49, 91, 73, SDL_ALPHA_OPAQUE) ||
        !SDL_RenderDebugText(renderer, 390, 150, "RAW DTS GEOMETRY")) {
        return false;
    }
    constexpr double RotationPeriod = 6.2831853071795864769 / 0.35;
    const auto angle = manualRotation +
        (autoRotate
             ? static_cast<float>(std::fmod(elapsedSeconds, RotationPeriod) * 0.35)
             : 0.0F);
    auto preview = makeDtsWireframePreview(shape, angle, zoom);
    if (!preview) {
        error = preview.error;
        return false;
    }
    if (!SDL_SetRenderClipRect(renderer, &previewClip)) {
        error = "Cannot clip DTS preview to its panel: " + std::string(SDL_GetError());
        return false;
    }
    for (const auto& line : *preview.lines) {
        if (!drawLine(
                renderer,
                previewRect.x + line.startX * previewRect.w,
                previewRect.y + line.startY * previewRect.h,
                previewRect.x + line.endX * previewRect.w,
                previewRect.y + line.endY * previewRect.h,
                94, 157, 125)) {
            error = "Cannot draw DTS preview: " + std::string(SDL_GetError());
            SDL_SetRenderClipRect(renderer, nullptr);
            return false;
        }
    }
    if (!SDL_SetRenderClipRect(renderer, nullptr)) {
        error = "Cannot reset DTS preview clipping: " + std::string(SDL_GetError());
        return false;
    }
    return drawLine(renderer, 378, 145, 621, 145, 49, 91, 73) &&
           drawLine(renderer, 621, 145, 621, 388, 49, 91, 73) &&
           drawLine(renderer, 621, 388, 378, 388, 49, 91, 73) &&
           drawLine(renderer, 378, 388, 378, 145, 49, 91, 73) &&
           SDL_SetRenderDrawColor(renderer, 175, 184, 164, SDL_ALPHA_OPAQUE) &&
           SDL_RenderDebugText(renderer, 378, 396, "DIAGNOSTIC ONLY - NO GAME TRANSFORMS");
}

bool renderSimulation(
    SDL_Renderer* renderer,
    SDL_Texture* terrainTexture,
    const ArenaSnapshot& arena,
    const DtsShapeSummary* dtsPreview,
    std::string_view dtsModelPath,
    double elapsedSeconds,
    float manualRotation,
    bool autoRotate,
    float previewZoom,
    std::string& error
) {
    if (!SDL_SetRenderDrawColor(renderer, 5, 14, 21, SDL_ALPHA_OPAQUE) ||
        !SDL_RenderClear(renderer) ||
        !fillRect(renderer, {0, 0, 640, 152}, 8, 24, 31) ||
        !fillRect(renderer, {0, 153, 640, 327}, 19, 30, 28) ||
        !fillRect(renderer, {0, 411, 640, 69}, 10, 23, 29)) {
        return false;
    }
    if (!SDL_SetRenderDrawColor(renderer, 117, 160, 83, SDL_ALPHA_OPAQUE) ||
        !SDL_RenderDebugText(renderer, 18, 18, "SIMULATION PROTOTYPE - ARENA + DTS PREVIEW") ||
        !SDL_RenderDebugText(
            renderer, 18, 32, "W/S MOVE  A/D TURN  SPACE FIRE  R RESTART") ||
        !SDL_RenderDebugText(
            renderer, 18, 46, "LEFT/RIGHT MODEL  J/L VIEW  T AUTO  +/- ZOOM  0 RESET")) {
        return false;
    }
    if (!dtsModelPath.empty()) {
        const auto modelLabel = std::string("MODEL: ") + std::string(dtsModelPath);
        if (!SDL_RenderDebugText(renderer, 18, 60, modelLabel.c_str())) {
            return false;
        }
    }
    const SDL_FRect terrainRect{0, 153, 370, 258};
    if (!SDL_RenderTexture(renderer, terrainTexture, nullptr, &terrainRect)) {
        return false;
    }

    const auto toScreenX = [](float worldX) {
        return 12.0F + worldX * 3.46F;
    };
    const auto toScreenY = [](float worldY) {
        return 162.0F + worldY * 2.4F;
    };
    const auto& player = arena.player;
    const auto playerX = toScreenX(player.xMeters);
    const auto playerY = toScreenY(player.yMeters);
    for (float x = 38; x < 370; x += 36) {
        if (!drawLine(renderer, x, 153, x, 411, 31, 54, 42)) {
            return false;
        }
    }
    for (float y = 171; y < 411; y += 24) {
        if (!drawLine(renderer, 0, y, 370, y, 31, 54, 42)) {
            return false;
        }
    }
    if (!fillRect(renderer, {playerX - 5, playerY - 5, 10, 10}, 117, 160, 83) ||
        !drawLine(renderer, playerX, playerY,
                  playerX + std::cos(player.headingRadians) * 12.0F,
                  playerY + std::sin(player.headingRadians) * 12.0F,
                  210, 220, 180)) {
        return false;
    }
    if (arena.enemy.health > 0) {
        const auto enemyX = toScreenX(arena.enemy.xMeters);
        const auto enemyY = toScreenY(arena.enemy.yMeters);
        if (!fillRect(renderer, {enemyX - 5, enemyY - 5, 10, 10}, 180, 62, 52) ||
            !drawLine(renderer, enemyX, enemyY,
                      enemyX + std::cos(arena.enemy.headingRadians) * 10.0F,
                      enemyY + std::sin(arena.enemy.headingRadians) * 10.0F,
                      220, 130, 100)) {
            return false;
        }
    }
    for (const auto& projectile : arena.projectiles) {
        if (!fillRect(renderer, {toScreenX(projectile.xMeters) - 2,
                                 toScreenY(projectile.yMeters) - 2, 4, 4},
                      238, 201, 93)) {
            return false;
        }
    }
    if (!fillRect(renderer, {16, 441, static_cast<float>(player.health) * 28, 12},
                  117, 160, 83) ||
        !SDL_SetRenderDrawColor(renderer, 175, 184, 164, SDL_ALPHA_OPAQUE)) {
        return false;
    }
    const auto healthLabel = std::string("HERC ARMOR: ") +
                             std::to_string(player.health) + " / 5";
    const auto enemyLabel = std::string("TARGET: ") +
                            std::to_string(arena.enemy.health) + " / 3";
    if (!SDL_RenderDebugText(renderer, 16, 422, healthLabel.c_str()) ||
        !SDL_RenderDebugText(renderer, 190, 422, enemyLabel.c_str())) {
        return false;
    }
    if (arena.outcome != ArenaOutcome::InProgress) {
        const auto* message = arena.outcome == ArenaOutcome::Victory
                                  ? "TARGET DESTROYED - R TO RESTART"
                                  : "HERC DISABLED - R TO RESTART";
        if (!fillRect(renderer, {40, 260, 282, 36}, 5, 14, 21) ||
            !SDL_SetRenderDrawColor(renderer, 210, 220, 180, SDL_ALPHA_OPAQUE) ||
            !SDL_RenderDebugText(renderer, 48, 274, message)) {
            return false;
        }
    }
    return dtsPreview == nullptr ||
           renderDtsPreview(renderer, *dtsPreview, elapsedSeconds, manualRotation,
                            autoRotate, previewZoom, error);
}

} // namespace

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
) {
    const bool rendered = state == GameState::Shell
                              ? renderHangar(renderer, shellBackground,
                                             selectedShellMenuItem)
                              : renderSimulation(renderer, terrainTexture, arena, dtsPreview,
                                                 dtsModelPath, elapsedSeconds,
                                                 manualRotation, autoRotate,
                                                 previewZoom, error);
    return rendered && SDL_RenderPresent(renderer);
}

} // namespace es2::ui
