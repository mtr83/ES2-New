#include "core/Config.hpp"
#include "core/RuntimeAssetSetup.hpp"
#include "parser/DtsShape.hpp"
#include "render/DtsWireframePreview.hpp"
#include "ui/PrototypeAssets.hpp"
#include "ui/PrototypeRuntime.hpp"
#include "ui/PrototypeViews.hpp"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace {

struct SdlQuitOnExit {
    ~SdlQuitOnExit() {
        SDL_Quit();
    }
};

struct SdlWindowDeleter {
    void operator()(SDL_Window* window) const noexcept {
        SDL_DestroyWindow(window);
    }
};

struct SdlRendererDeleter {
    void operator()(SDL_Renderer* renderer) const noexcept {
        SDL_DestroyRenderer(renderer);
    }
};

using SdlWindowPtr = std::unique_ptr<SDL_Window, SdlWindowDeleter>;
using SdlRendererPtr = std::unique_ptr<SDL_Renderer, SdlRendererDeleter>;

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
    std::filesystem::path executableDirectory;
    if (selectedAssets.empty()) {
        if (const char* basePath = SDL_GetBasePath()) {
            executableDirectory = basePath;
        }
    }
    auto runtimeAssets = es2::setupRuntimeAssets(
        selectedAssets, config.assetRoot, executableDirectory);
    if (!runtimeAssets) {
        std::cerr << "No valid EarthSiege 2 retail data installation was found.\n";
        for (const auto& failure : runtimeAssets.candidateFailures) {
            std::cerr << "  " << failure << '\n';
        }
        return EXIT_FAILURE;
    }
    for (const auto& failure : runtimeAssets.candidateFailures) {
        std::cerr << "Skipping invalid asset candidate: " << failure << '\n';
    }
    config.assetRoot = runtimeAssets.assetPaths->installRoot;
    auto& volumes = runtimeAssets.volumes;
    std::string configError;
    if (!es2::saveConfig(configFile, config, configError)) {
        std::cerr << configError << '\n';
        return EXIT_FAILURE;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "Cannot initialize SDL: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }
    const SdlQuitOnExit sdlQuitOnExit;
    const auto performanceFrequency = SDL_GetPerformanceFrequency();
    if (performanceFrequency == 0) {
        std::cerr << "SDL reported a zero performance-counter frequency.\n";
        return EXIT_FAILURE;
    }

    SdlWindowPtr window(SDL_CreateWindow(
        "EarthSiege 2 - Hangar",
        1280,
        720,
        SDL_WINDOW_RESIZABLE
    ));
    if (!window) {
        std::cerr << "Cannot create application window: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }

    SdlRendererPtr renderer(SDL_CreateRenderer(window.get(), nullptr));
    if (!renderer) {
        std::cerr << "Cannot create SDL renderer: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }
    if (const auto* rendererName = SDL_GetRendererName(renderer.get())) {
        std::cout << "SDL renderer: " << rendererName << '\n';
    } else {
        std::cerr << "Cannot query SDL renderer: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }
    if (!SDL_SetRenderLogicalPresentation(
            renderer.get(), 640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        std::cerr << "Cannot configure 4:3 render presentation: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }

    auto assetBundleResult =
        es2::ui::loadPrototypeAssetBundle(renderer.get(), volumes, configError);
    if (!assetBundleResult) {
        std::cerr << configError << '\n';
        return EXIT_FAILURE;
    }
    auto assetBundle = std::move(*assetBundleResult);
    if (!assetBundle.dtsCatalogError.empty()) {
        std::cerr << "DTS catalog unavailable: " << assetBundle.dtsCatalogError << '\n';
    } else if (assetBundle.dtsModels.empty()) {
        std::cerr << "DTS catalog unavailable: no .DTS resources were found under DTS/.\n";
    } else {
        std::cout << "DTS model resources: " << assetBundle.dtsModels.size()
                  << " (Left/Right to browse in Simulation)\n";
        if (assetBundle.dtsShape) {
            std::cout << "DTS preview: "
                      << assetBundle.dtsModels[assetBundle.selectedModelIndex] << ", "
                      << assetBundle.dtsShape->groups.size() << " geometry groups, "
                      << assetBundle.dtsShape->polygonCount
                      << " polygons (raw, untransformed)\n";
        } else if (!assetBundle.dtsPreviewError.empty()) {
            std::cerr << "DTS preview unavailable: " << assetBundle.dtsPreviewError << '\n';
        }
    }

    es2::ui::PrototypeRuntime runtime(
        window.get(), performanceFrequency, volumes, assetBundle.dtsModels,
        assetBundle.dtsShape, assetBundle.selectedModelIndex);
    while (runtime.running()) {
        runtime.pollEvents();
        if (!runtime.update()) {
            continue;
        }
        const auto frame = runtime.frameState();
        configError.clear();
        if (!es2::ui::renderPrototypeFrame(
                renderer.get(), assetBundle.shellBackground.get(),
                assetBundle.terrainTexture.get(), frame.arena,
                assetBundle.dtsShape ? &*assetBundle.dtsShape : nullptr,
                frame.dtsModelPath, frame.gameState, frame.selectedShellMenuItem,
                frame.elapsedSeconds, frame.manualRotation, frame.autoRotate,
                frame.previewZoom, configError)) {
            std::cerr << "Cannot render frame: "
                      << (configError.empty() ? SDL_GetError() : configError) << '\n';
            break;
        }
    }

    return EXIT_SUCCESS;
}
