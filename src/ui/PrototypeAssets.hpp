#pragma once

#include "core/VolFileSystem.hpp"
#include "parser/DtsShape.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace es2::ui {

struct SdlTextureDeleter {
    void operator()(SDL_Texture* texture) const noexcept;
};

using SdlTexturePtr = std::unique_ptr<SDL_Texture, SdlTextureDeleter>;

struct PrototypeAssetBundle {
    SdlTexturePtr shellBackground;
    SdlTexturePtr terrainTexture;
    std::vector<std::string> dtsModels;
    std::size_t selectedModelIndex = 0;
    std::optional<DtsShapeSummary> dtsShape;
    std::string dtsCatalogError;
    std::string dtsPreviewError;
};

std::optional<PrototypeAssetBundle> loadPrototypeAssetBundle(
    SDL_Renderer* renderer,
    const VolFileSystem& volumes,
    std::string& error
);

SdlTexturePtr loadBitmapTexture(
    SDL_Renderer* renderer,
    const VolFileSystem& volumes,
    std::uint32_t programMask,
    const std::string& bitmapPath,
    const std::string& palettePath,
    std::string& error
);

std::optional<DtsShapeSummary> loadDtsPreview(
    const VolFileSystem& volumes,
    std::string_view resourcePath,
    std::string& error
);

std::vector<std::string> listDtsModels(
    const VolFileSystem& volumes,
    std::string& error
);

std::size_t preferredDtsModelIndex(const std::vector<std::string>& models);
std::string modelTitle(const std::string& assetPath);

} // namespace es2::ui
