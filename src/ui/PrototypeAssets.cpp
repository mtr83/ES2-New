#include "ui/PrototypeAssets.hpp"

#include "core/AssetPaths.hpp"
#include "parser/DbmBitmap.hpp"
#include "parser/DplPalette.hpp"
#include "parser/DtsObjectStream.hpp"
#include "render/DtsWireframePreview.hpp"
#include "render/PalettedBitmap.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <span>
#include <utility>

namespace es2::ui {
namespace {

SdlTexturePtr createBitmapTexture(
    SDL_Renderer* renderer,
    const BitmapImage& bitmap,
    const DplPalette& palette,
    const std::string& resourceName,
    std::string& error
) {
    auto rgba = decodePalettedBitmap(bitmap, palette);
    if (!rgba) {
        error = "Cannot convert " + resourceName + ": " + rgba.error;
        return {};
    }

    SdlTexturePtr texture(SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STATIC,
        bitmap.width,
        bitmap.height
    ));
    if (!texture) {
        error = "Cannot create texture for " + resourceName + ": " + SDL_GetError();
        return {};
    }
    if (!SDL_SetTextureScaleMode(texture.get(), SDL_SCALEMODE_NEAREST)) {
        error = "Cannot set nearest-neighbor scaling for " + resourceName + ": " +
                SDL_GetError();
        return {};
    }
    const auto pitch = static_cast<int>(rgba.image->width) * 4;
    if (!SDL_UpdateTexture(texture.get(), nullptr, rgba.image->pixels.data(), pitch)) {
        error = "Cannot upload texture for " + resourceName + ": " + SDL_GetError();
        return {};
    }
    return texture;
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

} // namespace

void SdlTextureDeleter::operator()(SDL_Texture* texture) const noexcept {
    SDL_DestroyTexture(texture);
}

std::optional<PrototypeAssetBundle> loadPrototypeAssetBundle(
    SDL_Renderer* renderer,
    const VolFileSystem& volumes,
    std::string& error
) {
    error.clear();
    PrototypeAssetBundle assets;
    assets.shellBackground = loadBitmapTexture(
        renderer, volumes, ShellVolumeMask, "DBM/BAY1.DBM", "DPL/BAY.DPL", error);
    if (!assets.shellBackground) {
        return std::nullopt;
    }

    assets.terrainTexture = loadBitmapTexture(
        renderer, volumes, SimulationVolumeMask, "DBA/MOON.DBA", "DPL/WORLD0.DPL", error);
    if (!assets.terrainTexture) {
        return std::nullopt;
    }

    assets.dtsModels = listDtsModels(volumes, error);
    assets.selectedModelIndex = preferredDtsModelIndex(assets.dtsModels);
    if (!error.empty()) {
        assets.dtsCatalogError = std::move(error);
        error.clear();
    } else if (!assets.dtsModels.empty()) {
        auto shape = loadDtsPreview(
            volumes, assets.dtsModels[assets.selectedModelIndex], error);
        if (!shape) {
            assets.dtsPreviewError = std::move(error);
        } else {
            auto preview = makeDtsWireframePreview(*shape);
            if (!preview) {
                assets.dtsPreviewError = preview.error;
            } else if (preview.lines->empty()) {
                assets.dtsPreviewError =
                    assets.dtsModels[assets.selectedModelIndex] +
                    " has no drawable polygons.";
            } else {
                assets.dtsShape = std::move(shape);
            }
        }
        error.clear();
    }
    return assets;
}

SdlTexturePtr loadBitmapTexture(
    SDL_Renderer* renderer,
    const VolFileSystem& volumes,
    std::uint32_t programMask,
    const std::string& bitmapPath,
    const std::string& palettePath,
    std::string& error
) {
    std::vector<std::byte> bitmapBytes;
    if (!volumes.readFile(bitmapPath, programMask, bitmapBytes, error)) {
        error = "Cannot read " + bitmapPath + ": " + error;
        return {};
    }
    std::vector<std::byte> paletteBytes;
    if (!volumes.readFile(palettePath, programMask, paletteBytes, error)) {
        error = "Cannot read " + palettePath + ": " + error;
        return {};
    }

    BitmapImage bitmap;
    if (bitmapPath.ends_with(".DBA")) {
        auto array = DbaBitmapArray::parse(bitmapBytes);
        if (!array) {
            error = "Cannot parse " + bitmapPath + ": " + array.error;
            return {};
        }
        if (array.bitmaps->empty()) {
            error = bitmapPath + " contains no bitmaps.";
            return {};
        }
        bitmap = std::move(array.bitmaps->front());
    } else {
        auto parsed = DbmBitmap::parse(bitmapBytes);
        if (!parsed) {
            error = "Cannot parse " + bitmapPath + ": " + parsed.error;
            return {};
        }
        bitmap = std::move(*parsed.bitmap);
    }

    auto palette = DplPalette::parse(paletteBytes);
    if (!palette) {
        error = "Cannot parse " + palettePath + ": " + palette.error;
        return {};
    }
    return createBitmapTexture(
        renderer, bitmap, *palette.palette, bitmapPath + " with " + palettePath, error);
}

std::optional<DtsShapeSummary> loadDtsPreview(
    const VolFileSystem& volumes,
    std::string_view resourcePath,
    std::string& error
) {
    std::vector<std::byte> bytes;
    if (!volumes.readFile(resourcePath, SimulationVolumeMask, bytes, error)) {
        error = "Cannot read " + std::string(resourcePath) + ": " + error;
        return std::nullopt;
    }
    const auto stream = DtsObjectStream::parse(bytes);
    if (!stream) {
        error = "Cannot parse " + std::string(resourcePath) + ": " + stream.error;
        return std::nullopt;
    }

    for (std::size_t index = 0; index < stream.objects->size(); ++index) {
        const auto& object = (*stream.objects)[index];
        const auto shape = DtsShape::parseBody(
            std::span<const std::byte>(bytes).subspan(object.bodyOffset, object.bodySize),
            object.kind == DtsRootKind::AnShape);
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

std::vector<std::string> listDtsModels(
    const VolFileSystem& volumes,
    std::string& error
) {
    std::vector<std::string> entries;
    if (!volumes.listFiles("DTS/", SimulationVolumeMask, entries, error)) {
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

std::size_t preferredDtsModelIndex(const std::vector<std::string>& models) {
    const auto preferredModel = std::find_if(
        models.begin(), models.end(), [](const auto& model) {
            return normalizedAssetPath(model) == "dts/outlaw.dts";
        });
    return preferredModel == models.end()
               ? 0
               : static_cast<std::size_t>(std::distance(models.begin(), preferredModel));
}

std::string modelTitle(const std::string& assetPath) {
    const auto separator = assetPath.find_last_of("/\\");
    const auto name = separator == std::string::npos
                          ? assetPath
                          : assetPath.substr(separator + 1);
    return "EarthSiege 2 - Simulation - " + name;
}

} // namespace es2::ui
