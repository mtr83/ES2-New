#include "core/Config.hpp"

#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace es2 {
namespace {

std::string_view trim(std::string_view value) {
    constexpr std::string_view whitespace = " \t\r\n";
    const auto first = value.find_first_not_of(whitespace);
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

bool parseString(std::string_view value, std::string& result) {
    value = trim(value);
    if (value.size() < 2 || value.front() != '"') {
        return false;
    }

    std::string decoded;
    bool closed = false;
    std::size_t index = 1;
    for (; index < value.size(); ++index) {
        const char ch = value[index];
        if (ch == '"') {
            closed = true;
            ++index;
            break;
        }
        if (ch != '\\') {
            decoded.push_back(ch);
            continue;
        }

        if (++index >= value.size()) {
            return false;
        }
        switch (value[index]) {
        case '"': decoded.push_back('"'); break;
        case '\\': decoded.push_back('\\'); break;
        case 'b': decoded.push_back('\b'); break;
        case 'f': decoded.push_back('\f'); break;
        case 'n': decoded.push_back('\n'); break;
        case 'r': decoded.push_back('\r'); break;
        case 't': decoded.push_back('\t'); break;
        default: return false;
        }
    }

    const auto remainder = trim(value.substr(index));
    if (!closed || (!remainder.empty() && remainder.front() != '#')) {
        return false;
    }

    result = std::move(decoded);
    return true;
}

std::string quoteTomlString(const std::string& value) {
    std::string result = "\"";
    for (const char ch : value) {
        switch (ch) {
        case '"': result += "\\\""; break;
        case '\\': result += "\\\\"; break;
        case '\b': result += "\\b"; break;
        case '\f': result += "\\f"; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default: result.push_back(ch); break;
        }
    }
    result.push_back('"');
    return result;
}

} // namespace

ConfigResult loadConfig(const std::filesystem::path& filePath) {
    std::error_code ec;
    const bool exists = std::filesystem::exists(filePath, ec);
    if (ec) {
        return {{}, "Cannot inspect configuration file '" + filePath.string() +
                         "': " + ec.message()};
    }
    if (!exists) {
        return {{}, {}};
    }

    std::ifstream input(filePath);
    if (!input) {
        return {{}, "Cannot open configuration file '" + filePath.string() + "'."};
    }

    Config config;
    std::string line;
    std::size_t lineNumber = 0;
    bool hasAssetRoot = false;
    while (std::getline(input, line)) {
        ++lineNumber;
        auto content = trim(line);
        if (content.empty() || content.front() == '#') {
            continue;
        }

        const auto equals = content.find('=');
        if (equals == std::string_view::npos) {
            return {{}, "Invalid configuration entry on line " +
                             std::to_string(lineNumber) + "."};
        }

        const auto key = trim(content.substr(0, equals));
        if (key != "asset_root") {
            continue;
        }
        if (hasAssetRoot) {
            return {{}, "Duplicate asset_root entry on line " +
                             std::to_string(lineNumber) + "."};
        }

        std::string assetRoot;
        if (!parseString(content.substr(equals + 1), assetRoot)) {
            return {{}, "Invalid asset_root string on line " +
                             std::to_string(lineNumber) + "."};
        }
        config.assetRoot = std::filesystem::path(assetRoot);
        hasAssetRoot = true;
    }
    if (input.bad()) {
        return {{}, "Error while reading configuration file '" + filePath.string() + "'."};
    }

    return {std::move(config), {}};
}

bool saveConfig(
    const std::filesystem::path& filePath,
    const Config& config,
    std::string& error
) {
    std::error_code ec;
    if (!filePath.parent_path().empty()) {
        std::filesystem::create_directories(filePath.parent_path(), ec);
        if (ec) {
            error = "Cannot create configuration directory '" +
                    filePath.parent_path().string() + "': " + ec.message();
            return false;
        }
    }

    std::ofstream output(filePath, std::ios::trunc);
    if (!output) {
        error = "Cannot write configuration file '" + filePath.string() + "'.";
        return false;
    }

    output << "# EarthSiege 2 configuration\n"
           << "asset_root = "
           << quoteTomlString(config.assetRoot.string())
           << '\n';
    output.flush();
    if (!output) {
        error = "Error while writing configuration file '" + filePath.string() + "'.";
        return false;
    }

    error.clear();
    return true;
}

} // namespace es2
