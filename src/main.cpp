#include "core/AssetPaths.hpp"
#include "core/Config.hpp"
#include "core/GameStateManager.hpp"
#include "core/ModernClockLoop.hpp"
#include "core/VfsLegalGate.hpp"
#include "core/VolFileSystem.hpp"
#include "parser/DbmBitmap.hpp"
#include "parser/DplPalette.hpp"
#include "parser/DtsObjectStream.hpp"
#include "parser/DtsShape.hpp"
#include "render/DtsWireframePreview.hpp"
#include "render/PalettedBitmap.hpp"
#include "sim/ArenaSimulation.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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
    const es2::DtsShapeSummary& shape,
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
    auto preview = es2::makeDtsWireframePreview(shape, angle, zoom);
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
    const es2::ArenaSnapshot& arena,
    const es2::DtsShapeSummary* dtsPreview,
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
    if (arena.outcome != es2::ArenaOutcome::InProgress) {
        const auto* message = arena.outcome == es2::ArenaOutcome::Victory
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

bool renderFrame(
    SDL_Renderer* renderer,
    SDL_Texture* shellBackground,
    SDL_Texture* terrainTexture,
    const es2::ArenaSnapshot& arena,
    const es2::DtsShapeSummary* dtsPreview,
    std::string_view dtsModelPath,
    es2::GameState state,
    std::size_t selectedShellMenuItem,
    double elapsedSeconds,
    float manualRotation,
    bool autoRotate,
    float previewZoom,
    std::string& error
) {
    const bool rendered = state == es2::GameState::Shell
                              ? renderHangar(renderer, shellBackground,
                                             selectedShellMenuItem)
                              : renderSimulation(renderer, terrainTexture, arena, dtsPreview,
                                                 dtsModelPath, elapsedSeconds,
                                                 manualRotation, autoRotate,
                                                 previewZoom, error);
    return rendered && SDL_RenderPresent(renderer);
}

SDL_Texture* createBitmapTexture(
    SDL_Renderer* renderer,
    const es2::BitmapImage& bitmap,
    const es2::DplPalette& palette,
    const std::string& resourceName,
    std::string& error
) {
    auto rgba = es2::decodePalettedBitmap(bitmap, palette);
    if (!rgba) {
        error = "Cannot convert " + resourceName + ": " + rgba.error;
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STATIC,
        bitmap.width,
        bitmap.height
    );
    if (texture == nullptr) {
        error = "Cannot create texture for " + resourceName + ": " + SDL_GetError();
        return nullptr;
    }
    if (!SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST)) {
        error = "Cannot set nearest-neighbor scaling for " + resourceName + ": " +
                SDL_GetError();
        SDL_DestroyTexture(texture);
        return nullptr;
    }
    const auto pitch = static_cast<int>(rgba.image->width) * 4;
    if (!SDL_UpdateTexture(texture, nullptr, rgba.image->pixels.data(), pitch)) {
        error = "Cannot upload texture for " + resourceName + ": " + SDL_GetError();
        SDL_DestroyTexture(texture);
        return nullptr;
    }
    return texture;
}

SDL_Texture* loadBitmapTexture(
    SDL_Renderer* renderer,
    const es2::VolFileSystem& volumes,
    std::uint32_t programMask,
    const std::string& bitmapPath,
    const std::string& palettePath,
    std::string& error
) {
    std::vector<std::byte> bitmapBytes;
    if (!volumes.readFile(bitmapPath, programMask, bitmapBytes, error)) {
        error = "Cannot read " + bitmapPath + ": " + error;
        return nullptr;
    }
    std::vector<std::byte> paletteBytes;
    if (!volumes.readFile(palettePath, programMask, paletteBytes, error)) {
        error = "Cannot read " + palettePath + ": " + error;
        return nullptr;
    }

    es2::BitmapImage bitmap;
    if (bitmapPath.ends_with(".DBA")) {
        auto array = es2::DbaBitmapArray::parse(bitmapBytes);
        if (!array) {
            error = "Cannot parse " + bitmapPath + ": " + array.error;
            return nullptr;
        }
        if (array.bitmaps->empty()) {
            error = bitmapPath + " contains no bitmaps.";
            return nullptr;
        }
        bitmap = std::move(array.bitmaps->front());
    } else {
        auto parsed = es2::DbmBitmap::parse(bitmapBytes);
        if (!parsed) {
            error = "Cannot parse " + bitmapPath + ": " + parsed.error;
            return nullptr;
        }
        bitmap = std::move(*parsed.bitmap);
    }

    auto palette = es2::DplPalette::parse(paletteBytes);
    if (!palette) {
        error = "Cannot parse " + palettePath + ": " + palette.error;
        return nullptr;
    }
    return createBitmapTexture(
        renderer, bitmap, *palette.palette, bitmapPath + " with " + palettePath, error);
}

std::optional<es2::DtsShapeSummary> loadDtsPreview(
    const es2::VolFileSystem& volumes,
    std::string_view resourcePath,
    std::string& error
) {
    std::vector<std::byte> bytes;
    if (!volumes.readFile(resourcePath, es2::SimulationVolumeMask, bytes, error)) {
        error = "Cannot read " + std::string(resourcePath) + ": " + error;
        return std::nullopt;
    }
    const auto stream = es2::DtsObjectStream::parse(bytes);
    if (!stream) {
        error = "Cannot parse " + std::string(resourcePath) + ": " + stream.error;
        return std::nullopt;
    }

    for (std::size_t index = 0; index < stream.objects->size(); ++index) {
        const auto& object = (*stream.objects)[index];
        const auto shape = es2::DtsShape::parseBody(
            std::span<const std::byte>(bytes).subspan(object.bodyOffset, object.bodySize),
            object.kind == es2::DtsRootKind::AnShape);
        if (!shape) {
            error = "Cannot parse " + std::string(resourcePath) + " root " +
                    std::to_string(index) + ": " + shape.error;
            return std::nullopt;
        }
        if (shape.shape->polygonCount != 0) {
            return std::move(*shape.shape);
        }
    }

    error = std::string(resourcePath) + " contains no supported polygon geometry.";
    return std::nullopt;
}

std::string normalizedAssetPath(std::string_view path) {
    std::string normalized;
    normalized.reserve(path.size());
    for (const auto character : path) {
        const auto ch = static_cast<unsigned char>(character);
        normalized.push_back(ch == '\\'
                                 ? '/'
                                 : (ch >= 'A' && ch <= 'Z'
                                        ? static_cast<char>(ch - 'A' + 'a')
                                        : static_cast<char>(ch)));
    }
    return normalized;
}

std::vector<std::string> listDtsModels(
    const es2::VolFileSystem& volumes,
    std::string& error
) {
    std::vector<std::string> entries;
    if (!volumes.listFiles("DTS/", es2::SimulationVolumeMask, entries, error)) {
        return {};
    }
    std::vector<std::string> models;
    for (auto& entry : entries) {
        if (normalizedAssetPath(entry).ends_with(".dts")) {
            models.push_back(std::move(entry));
        }
    }
    return models;
}

std::string modelTitle(const std::string& assetPath) {
    const auto separator = assetPath.find_last_of("/\\");
    const auto name = separator == std::string::npos
                          ? assetPath
                          : assetPath.substr(separator + 1);
    return "EarthSiege 2 - Simulation - " + name;
}

void printUsage(const char* executable) {
    std::cout << "Usage: " << executable << " [--data-path PATH] [--assets PATH] [--help]\n"
              << "  --data-path PATH  Original installation root, DATA directory, or CD mount.\n"
              << "  --assets PATH     Compatibility alias for --data-path.\n"
              << "  --help            Show this message.\n";
}

bool parseArguments(int argc, char** argv, std::filesystem::path& selectedAssets) {
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument(argv[index]);
        if (argument == "--help") {
            printUsage(argv[0]);
            return false;
        }
        if (argument == "--data-path" || argument == "--assets") {
            if (index + 1 >= argc) {
                std::cerr << argument << " requires a directory path.\n";
                return false;
            }
            selectedAssets = argv[++index];
            continue;
        }
        std::cerr << "Unknown argument: " << argument << '\n';
        printUsage(argv[0]);
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::filesystem::path selectedAssets;
    if (!parseArguments(argc, argv, selectedAssets)) {
        return argc > 1 && std::string_view(argv[1]) == "--help" ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    char* preferencePath = SDL_GetPrefPath("EarthSiege2", "earth_siege_2");
    if (preferencePath == nullptr) {
        std::cerr << "Cannot locate the user configuration directory: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }
    const std::filesystem::path configFile =
        std::filesystem::path(preferencePath) / "es2_config.toml";
    SDL_free(preferencePath);

    auto configResult = es2::loadConfig(configFile);
    if (!configResult) {
        std::cerr << configResult.error << '\n';
        return EXIT_FAILURE;
    }
    auto config = std::move(configResult.config);
    std::vector<std::pair<std::filesystem::path, std::string>> candidates;
    const auto addCandidate = [&candidates](
                                  const std::filesystem::path& path,
                                  std::string source) {
        if (path.empty()) {
            return;
        }
        const auto normalized = path.lexically_normal();
        const auto duplicate = std::find_if(
            candidates.begin(), candidates.end(), [&normalized](const auto& candidate) {
                return candidate.first.lexically_normal() == normalized;
            });
        if (duplicate == candidates.end()) {
            candidates.emplace_back(path, std::move(source));
        }
    };
    if (!selectedAssets.empty()) {
        addCandidate(selectedAssets, "--data-path");
    } else {
        addCandidate(config.assetRoot, "saved configuration");
        addCandidate("./orig_data", "./orig_data");
        if (const char* basePath = SDL_GetBasePath()) {
            const std::filesystem::path executableDirectory(basePath);
            addCandidate(executableDirectory / "orig_data", "executable directory/orig_data");
            addCandidate(executableDirectory, "executable directory");
        }
    }

    constexpr std::array RequiredRuntimeFiles{
        es2::RequiredRetailFile{"DBM/BAY1.DBM", es2::ShellVolumeMask},
        es2::RequiredRetailFile{"DPL/BAY.DPL", es2::ShellVolumeMask},
        es2::RequiredRetailFile{"DBA/MOON.DBA", es2::SimulationVolumeMask},
        es2::RequiredRetailFile{"DPL/WORLD0.DPL", es2::SimulationVolumeMask}
    };
    std::optional<es2::AssetPaths> acceptedAssetPaths;
    es2::VolFileSystem volumes;
    std::vector<std::string> candidateFailures;
    std::string configError;
    for (const auto& [candidate, source] : candidates) {
        const auto assetPathResult = es2::resolveAssetRoot(candidate);
        if (!assetPathResult) {
            candidateFailures.push_back(
                source + " ('" + candidate.string() + "'): " + assetPathResult.error);
            continue;
        }

        es2::VolFileSystem candidateVolumes;
        if (!candidateVolumes.mountDirectory(
                assetPathResult.paths->volumeDirectory, configError)) {
            candidateFailures.push_back(
                source + " ('" + candidate.string() + "'): " + configError);
            continue;
        }

        const auto legalGate = es2::VfsLegalGate::verify(candidateVolumes, RequiredRuntimeFiles);
        if (!legalGate) {
            std::string failure = legalGate.error;
            for (const auto& missing : legalGate.missingFiles) {
                if (!failure.empty()) {
                    failure += '\n';
                }
                failure += "Missing required VOL member: " + missing;
            }
            candidateFailures.push_back(
                source + " ('" + candidate.string() + "'): " + failure);
            continue;
        }

        acceptedAssetPaths = *assetPathResult.paths;
        volumes = std::move(candidateVolumes);
        config.assetRoot = acceptedAssetPaths->installRoot;
        break;
    }
    if (!acceptedAssetPaths) {
        std::cerr << "No valid EarthSiege 2 retail data installation was found.\n";
        for (const auto& failure : candidateFailures) {
            std::cerr << "  " << failure << '\n';
        }
        return EXIT_FAILURE;
    }
    for (const auto& failure : candidateFailures) {
        std::cerr << "Skipping invalid asset candidate: " << failure << '\n';
    }

    if (!es2::saveConfig(configFile, config, configError)) {
        std::cerr << configError << '\n';
        return EXIT_FAILURE;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "Cannot initialize SDL: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }
    const auto performanceFrequency = SDL_GetPerformanceFrequency();
    if (performanceFrequency == 0) {
        std::cerr << "SDL reported a zero performance-counter frequency.\n";
        SDL_Quit();
        return EXIT_FAILURE;
    }

    SDL_Window* window = SDL_CreateWindow(
        "EarthSiege 2 - Hangar",
        1280,
        720,
        SDL_WINDOW_RESIZABLE
    );
    if (window == nullptr) {
        std::cerr << "Cannot create application window: " << SDL_GetError() << '\n';
        SDL_Quit();
        return EXIT_FAILURE;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (renderer == nullptr) {
        std::cerr << "Cannot create SDL renderer: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }
    if (const auto* rendererName = SDL_GetRendererName(renderer)) {
        std::cout << "SDL renderer: " << rendererName << '\n';
    } else {
        std::cerr << "Cannot query SDL renderer: " << SDL_GetError() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }
    if (!SDL_SetRenderLogicalPresentation(
            renderer, 640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        std::cerr << "Cannot configure 4:3 render presentation: " << SDL_GetError() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }

    SDL_Texture* shellBackground = loadBitmapTexture(
        renderer, volumes, es2::ShellVolumeMask, "DBM/BAY1.DBM", "DPL/BAY.DPL",
        configError);
    if (shellBackground == nullptr) {
        std::cerr << configError << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }
    SDL_Texture* terrainTexture = loadBitmapTexture(
        renderer, volumes, es2::SimulationVolumeMask, "DBA/MOON.DBA", "DPL/WORLD0.DPL",
        configError);
    if (terrainTexture == nullptr) {
        std::cerr << configError << '\n';
        SDL_DestroyTexture(shellBackground);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }
    auto dtsModels = listDtsModels(volumes, configError);
    std::size_t selectedModelIndex = 0;
    const auto preferredModel = std::find_if(
        dtsModels.begin(), dtsModels.end(), [](const auto& model) {
            return normalizedAssetPath(model) == "dts/outlaw.dts";
        });
    if (preferredModel != dtsModels.end()) {
        selectedModelIndex = static_cast<std::size_t>(
            std::distance(dtsModels.begin(), preferredModel));
    }
    std::optional<es2::DtsShapeSummary> dtsShape;
    if (!configError.empty()) {
        std::cerr << "DTS catalog unavailable: " << configError << '\n';
    } else if (dtsModels.empty()) {
        std::cerr << "DTS catalog unavailable: no .DTS resources were found under DTS/.\n";
    } else {
        std::cout << "DTS model resources: " << dtsModels.size()
                  << " (Left/Right to browse in Simulation)\n";
        dtsShape = loadDtsPreview(volumes, dtsModels[selectedModelIndex], configError);
    }
    if (dtsShape) {
        auto preview = es2::makeDtsWireframePreview(*dtsShape);
        if (!preview) {
            std::cerr << "DTS preview unavailable: " << preview.error << '\n';
            dtsShape.reset();
        } else if (preview.lines->empty()) {
            std::cerr << "DTS preview unavailable: DTS/OUTLAW.DTS has no drawable polygons.\n";
            dtsShape.reset();
        } else {
            std::cout << "DTS preview: " << dtsModels[selectedModelIndex] << ", "
                      << dtsShape->groups.size() << " geometry groups, "
                      << dtsShape->polygonCount << " polygons (raw, untransformed)\n";
        }
    } else if (!dtsModels.empty() && !configError.empty()) {
        std::cerr << "DTS preview unavailable: " << configError << '\n';
    }

    bool running = true;
    es2::GameStateManager states;
    es2::ModernClockLoop simulationClock(
        performanceFrequency, SDL_GetPerformanceCounter());
    es2::ArenaSimulation arena;
    double previousElapsedSeconds = 0.0;
    double elapsedSeconds = 0.0;
    double renderElapsedSeconds = 0.0;
    double renderInterpolationAlpha = 0.0;
    constexpr float RotationIncrement = 0.261799388F;
    constexpr float FullRotation = 6.28318530718F;
    float manualRotation = 0.0F;
    bool autoRotate = true;
    float previewZoom = 1.0F;
    std::size_t selectedShellMenuItem = 0;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
                continue;
            }
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) {
                continue;
            }

            if (states.currentState() == es2::GameState::Shell &&
                (event.key.key == SDLK_UP || event.key.key == SDLK_DOWN)) {
                selectedShellMenuItem = selectedShellMenuItem == 0 ? 1 : 0;
                continue;
            }
            if (states.currentState() == es2::GameState::Shell &&
                (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) &&
                selectedShellMenuItem == 1) {
                running = false;
                continue;
            }

            if (states.currentState() == es2::GameState::Simulation) {
                if (event.key.key == SDLK_J || event.key.key == SDLK_L) {
                    manualRotation = std::remainder(
                        manualRotation +
                            (event.key.key == SDLK_L ? RotationIncrement
                                                     : -RotationIncrement),
                        FullRotation);
                    autoRotate = false;
                    continue;
                }
                if (event.key.key == SDLK_T) {
                    autoRotate = !autoRotate;
                    continue;
                }
                if (event.key.key == SDLK_R) {
                    manualRotation = 0.0F;
                    autoRotate = true;
                    arena.reset();
                    continue;
                }
            }

            auto command = es2::GameCommand::None;
            if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) {
                command = es2::GameCommand::Confirm;
            } else if (event.key.key == SDLK_ESCAPE) {
                command = es2::GameCommand::Back;
            } else if ((event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT) &&
                       states.currentState() == es2::GameState::Simulation &&
                       !dtsModels.empty()) {
                const auto direction = event.key.key == SDLK_RIGHT ? 1 : -1;
                const auto count = static_cast<std::ptrdiff_t>(dtsModels.size());
                const auto nextIndex = static_cast<std::size_t>(
                    (static_cast<std::ptrdiff_t>(selectedModelIndex) + direction + count) %
                    count);
                auto nextShape = loadDtsPreview(
                    volumes, dtsModels[nextIndex], configError);
                if (!nextShape) {
                    std::cerr << "Cannot switch DTS preview to " << dtsModels[nextIndex]
                              << ": " << configError << '\n';
                    continue;
                }
                auto nextPreview = es2::makeDtsWireframePreview(*nextShape);
                if (!nextPreview || nextPreview.lines->empty()) {
                    std::cerr << "Cannot switch DTS preview to " << dtsModels[nextIndex]
                              << ": "
                              << (nextPreview ? "no drawable polygons" : nextPreview.error)
                              << '\n';
                    continue;
                }
                if (!SDL_SetWindowTitle(window, modelTitle(dtsModels[nextIndex]).c_str())) {
                    std::cerr << "Cannot update window title: " << SDL_GetError() << '\n';
                    running = false;
                    continue;
                }
                selectedModelIndex = nextIndex;
                dtsShape = std::move(nextShape);
                continue;
            } else if (states.currentState() == es2::GameState::Simulation &&
                       (event.key.key == SDLK_PLUS || event.key.key == SDLK_EQUALS ||
                        event.key.key == SDLK_KP_PLUS)) {
                previewZoom = std::min(previewZoom * 1.2F, 3.0F);
            } else if (states.currentState() == es2::GameState::Simulation &&
                       (event.key.key == SDLK_MINUS || event.key.key == SDLK_KP_MINUS)) {
                previewZoom = std::max(previewZoom / 1.2F, 0.5F);
            } else if (states.currentState() == es2::GameState::Simulation &&
                       event.key.key == SDLK_0) {
                previewZoom = 1.0F;
            }

            const auto commandResult = states.handleCommand(command);
            if (commandResult == es2::GameCommandResult::ExitRequested) {
                running = false;
            } else if (commandResult == es2::GameCommandResult::StateChanged) {
                simulationClock.reset(SDL_GetPerformanceCounter());
                if (states.currentState() == es2::GameState::Simulation) {
                    previousElapsedSeconds = 0.0;
                    elapsedSeconds = 0.0;
                    renderInterpolationAlpha = 0.0;
                    arena.reset();
                }
                const auto title = states.currentState() == es2::GameState::Simulation
                                       ? (dtsShape
                                              ? modelTitle(dtsModels[selectedModelIndex])
                                              : "EarthSiege 2 - Simulation")
                                       : "EarthSiege 2 - Hangar";
                if (!SDL_SetWindowTitle(window, title.c_str())) {
                    std::cerr << "Cannot update window title: " << SDL_GetError() << '\n';
                    running = false;
                }
            }
        }
        if (states.currentState() == es2::GameState::Simulation) {
            const auto* keyboard = SDL_GetKeyboardState(nullptr);
            if (keyboard == nullptr) {
                std::cerr << "Cannot read SDL keyboard state: " << SDL_GetError() << '\n';
                running = false;
                continue;
            }
            const es2::ArenaInput arenaInput{
                .turnLeft = keyboard[SDL_SCANCODE_A],
                .turnRight = keyboard[SDL_SCANCODE_D],
                .moveForward = keyboard[SDL_SCANCODE_W],
                .moveBackward = keyboard[SDL_SCANCODE_S],
                .fire = keyboard[SDL_SCANCODE_SPACE]
            };
            const auto update = simulationClock.advanceAt(SDL_GetPerformanceCounter());
            const auto fixedStepSeconds = simulationClock.fixedDeltaSeconds();
            renderInterpolationAlpha = update.interpolationAlpha;
            if (update.stepCount > 0) {
                previousElapsedSeconds =
                    elapsedSeconds + fixedStepSeconds * (update.stepCount - 1);
                elapsedSeconds += fixedStepSeconds * update.stepCount;
                for (std::uint32_t step = 0; step < update.stepCount; ++step) {
                    arena.tick(arenaInput, fixedStepSeconds);
                }
            }
            renderElapsedSeconds =
                previousElapsedSeconds +
                (elapsedSeconds - previousElapsedSeconds) * update.interpolationAlpha;
            if (update.droppedTimeSeconds > 0.0) {
                std::cerr << "Simulation catch-up capped; dropped "
                          << update.droppedTimeSeconds << " seconds.\n";
            }
        } else {
            simulationClock.reset(SDL_GetPerformanceCounter());
            renderElapsedSeconds = 0.0;
            renderInterpolationAlpha = 0.0;
        }
        const auto renderArena = arena.interpolatedState(renderInterpolationAlpha);
        configError.clear();
        if (!renderFrame(
                renderer, shellBackground, terrainTexture, renderArena,
                dtsShape ? &*dtsShape : nullptr,
                dtsModels.empty() ? std::string_view{}
                                  : std::string_view(dtsModels[selectedModelIndex]),
                states.currentState(),
                selectedShellMenuItem, renderElapsedSeconds, manualRotation,
                autoRotate, previewZoom, configError)) {
            std::cerr << "Cannot render frame: "
                      << (configError.empty() ? SDL_GetError() : configError) << '\n';
            running = false;
        }
    }

    SDL_DestroyTexture(terrainTexture);
    SDL_DestroyTexture(shellBackground);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return EXIT_SUCCESS;
}
