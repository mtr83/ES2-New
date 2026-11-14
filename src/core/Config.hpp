#pragma once

#include <filesystem>
#include <string>

namespace es2 {

struct Config {
    std::filesystem::path assetRoot;
};

struct ConfigResult {
    Config config;
    std::string error;

    explicit operator bool() const noexcept {
        return error.empty();
    }
};

ConfigResult loadConfig(const std::filesystem::path& filePath);
bool saveConfig(const std::filesystem::path& filePath, const Config& config, std::string& error);

} // namespace es2
