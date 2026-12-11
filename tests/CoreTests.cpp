#include "core/AssetPaths.hpp"
#include "core/BinaryReader.hpp"
#include "core/Config.hpp"
#include "core/GameStateManager.hpp"
#include "core/ModernClockLoop.hpp"
#include "core/RuntimeAssetSetup.hpp"
#include "core/VolArchive.hpp"
#include "core/VolFileSystem.hpp"
#include "core/VfsLegalGate.hpp"
#include "parser/DbmBitmap.hpp"
#include "parser/DplPalette.hpp"
#include "parser/DtsShape.hpp"
#include "parser/DtsObjectStream.hpp"
#include "parser/MformsTable.hpp"
#include "render/DtsWireframePreview.hpp"
#include "render/PalettedBitmap.hpp"
#include "sim/ArenaSimulation.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class TemporaryDirectory {
public:
    TemporaryDirectory() {
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("es2-core-tests-" + std::to_string(nonce));
        std::filesystem::create_directories(path_);
    }

    ~TemporaryDirectory() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

struct FixtureEntry {
    std::string directory;
    std::string name;
    std::vector<std::byte> content;
    std::uint8_t compressionType = es2::VolArchive::StoredCompression;
};

void appendU8(std::vector<std::byte>& bytes, std::uint8_t value) {
    bytes.push_back(static_cast<std::byte>(value));
}

void appendU16LE(std::vector<std::byte>& bytes, std::uint16_t value) {
    appendU8(bytes, static_cast<std::uint8_t>(value));
    appendU8(bytes, static_cast<std::uint8_t>(value >> 8));
}

void appendU32LE(std::vector<std::byte>& bytes, std::uint32_t value) {
    appendU8(bytes, static_cast<std::uint8_t>(value));
    appendU8(bytes, static_cast<std::uint8_t>(value >> 8));
    appendU8(bytes, static_cast<std::uint8_t>(value >> 16));
    appendU8(bytes, static_cast<std::uint8_t>(value >> 24));
}

void writeU32LE(std::vector<std::byte>& bytes, std::size_t offset, std::uint32_t value) {
    require(offset <= bytes.size() && bytes.size() - offset >= 4, "Fixture patch is out of bounds.");
    for (std::size_t index = 0; index < 4; ++index) {
        bytes[offset + index] = static_cast<std::byte>(value >> (index * 8));
    }
}

std::vector<std::byte> makeArchive(
    const std::vector<FixtureEntry>& entries,
    std::uint8_t precedence = 5,
    std::uint32_t programMask = 1
) {
    std::vector<std::string> directories;
    for (const auto& entry : entries) {
        if (std::find(directories.begin(), directories.end(), entry.directory) == directories.end()) {
            directories.push_back(entry.directory);
        }
    }
    require(directories.size() <= std::numeric_limits<std::uint8_t>::max(),
            "Too many fixture directories.");
    require(entries.size() <= std::numeric_limits<std::uint16_t>::max(),
            "Too many fixture entries.");

    std::vector<std::byte> directoryBytes;
    for (const auto& directory : directories) {
        for (const auto ch : directory) {
            appendU8(directoryBytes, static_cast<std::uint8_t>(ch));
        }
        appendU8(directoryBytes, 0);
    }
    require(directoryBytes.size() <= std::numeric_limits<std::uint16_t>::max(),
            "Fixture directory list is too large.");

    std::vector<std::byte> bytes;
    for (const auto ch : std::string_view("VOLN")) {
        appendU8(bytes, static_cast<std::uint8_t>(ch));
    }
    appendU32LE(bytes, programMask);
    appendU8(bytes, precedence);
    appendU8(bytes, static_cast<std::uint8_t>(directories.size()));
    appendU16LE(bytes, static_cast<std::uint16_t>(directoryBytes.size()));
    bytes.insert(bytes.end(), directoryBytes.begin(), directoryBytes.end());

    const auto tableSize = entries.size() * 18;
    appendU16LE(bytes, static_cast<std::uint16_t>(entries.size()));
    appendU32LE(bytes, static_cast<std::uint32_t>(tableSize));
    const auto dataStart = bytes.size() + tableSize;

    std::uint64_t nextOffset = dataStart;
    for (const auto& entry : entries) {
        require(entry.name.size() < 13, "Fixture entry name must fit in the fixed field.");
        require(nextOffset <= std::numeric_limits<std::uint32_t>::max(),
                "Fixture entry offset exceeds the format limit.");
        std::array<std::byte, 13> nameBytes{};
        std::memcpy(nameBytes.data(), entry.name.data(), entry.name.size());
        bytes.insert(bytes.end(), nameBytes.begin(), nameBytes.end());

        const auto directory = std::find(directories.begin(), directories.end(), entry.directory);
        appendU8(bytes, static_cast<std::uint8_t>(directory - directories.begin()));
        appendU32LE(bytes, static_cast<std::uint32_t>(nextOffset));
        nextOffset += 10 + entry.content.size();
    }

    for (const auto& entry : entries) {
        appendU8(bytes, entry.compressionType);
        appendU32LE(bytes, static_cast<std::uint32_t>(entry.content.size()));
        appendU16LE(bytes, 0x5821);
        appendU16LE(bytes, 0x7a3c);
        bytes.insert(bytes.end(), entry.content.begin(), entry.content.end());
        appendU8(bytes, entry.content.empty()
                            ? 0
                            : std::to_integer<std::uint8_t>(entry.content.back()));
    }
    return bytes;
}

std::vector<std::byte> makeDplPalette(
    const std::vector<std::vector<std::uint16_t>>& ramps = {},
    std::uint16_t unknownHeaderField = 0,
    std::uint16_t rampTableBase = 0
) {
    std::vector<std::byte> body;
    appendU16LE(body, static_cast<std::uint16_t>(es2::DplPalette::ColorCount));
    appendU16LE(body, unknownHeaderField);
    for (std::size_t index = 0; index < es2::DplPalette::ColorCount; ++index) {
        appendU8(body, static_cast<std::uint8_t>(index % 64));
        appendU8(body, static_cast<std::uint8_t>((index + 1) % 64));
        appendU8(body, static_cast<std::uint8_t>((index + 2) % 64));
        appendU8(body, 1);
    }

    appendU16LE(body, static_cast<std::uint16_t>(ramps.size()));
    appendU16LE(body, rampTableBase);
    for (const auto& ramp : ramps) {
        appendU16LE(body, static_cast<std::uint16_t>(ramp.size()));
        for (const auto colorIndex : ramp) {
            appendU16LE(body, colorIndex);
        }
    }

    std::vector<std::byte> bytes{
        std::byte{0x0f}, std::byte{0x00}, std::byte{0x28}, std::byte{0x00}
    };
    appendU32LE(bytes, static_cast<std::uint32_t>(body.size()));
    bytes.insert(bytes.end(), body.begin(), body.end());
    return bytes;
}

std::vector<std::byte> makeDbmBitmap(
    std::uint16_t width,
    std::uint16_t height,
    const std::vector<std::byte>& pixels,
    std::uint8_t bitsPerPixel = 8,
    std::uint8_t flags = 0,
    std::uint8_t compressionType = 0,
    std::uint16_t embeddedColorCount = 0,
    std::uint32_t declaredPixelBytes = std::numeric_limits<std::uint32_t>::max()
) {
    std::vector<std::byte> body;
    appendU16LE(body, height);
    appendU16LE(body, width);
    appendU8(body, bitsPerPixel);
    appendU8(body, flags);
    appendU8(body, compressionType);
    appendU32LE(body, declaredPixelBytes == std::numeric_limits<std::uint32_t>::max()
                           ? static_cast<std::uint32_t>(pixels.size())
                           : declaredPixelBytes);
    appendU16LE(body, embeddedColorCount);
    body.insert(body.end(), pixels.begin(), pixels.end());

    std::vector<std::byte> bytes{
        std::byte{0x0e}, std::byte{0x00}, std::byte{0x28}, std::byte{0x00}
    };
    appendU32LE(bytes, static_cast<std::uint32_t>(body.size()));
    bytes.insert(bytes.end(), body.begin(), body.end());
    if ((body.size() & 1U) != 0) {
        appendU8(bytes, 0);
    }
    return bytes;
}

std::vector<std::byte> makeDbaBitmapArray(
    const std::vector<std::vector<std::byte>>& bitmaps
) {
    std::vector<std::byte> body;
    appendU32LE(body, static_cast<std::uint32_t>(bitmaps.size()));
    for (const auto& bitmap : bitmaps) {
        body.insert(body.end(), bitmap.begin(), bitmap.end());
    }

    std::vector<std::byte> bytes{
        std::byte{0x01}, std::byte{0x00}, std::byte{0x28}, std::byte{0x00}
    };
    appendU32LE(bytes, static_cast<std::uint32_t>(body.size()));
    bytes.insert(bytes.end(), body.begin(), body.end());
    return bytes;
}

void appendDtsObject(
    std::vector<std::byte>& bytes,
    std::uint32_t classTag,
    const std::vector<std::byte>& body
) {
    appendU32LE(bytes, classTag);
    appendU32LE(bytes, static_cast<std::uint32_t>(body.size()));
    bytes.insert(bytes.end(), body.begin(), body.end());
    if ((bytes.size() & 1U) != 0) {
        appendU8(bytes, 0);
    }
}

std::vector<std::byte> makeEmptyDtsShapeBody() {
    std::vector<std::byte> body(12, std::byte{0});
    appendU16LE(body, 0);
    appendU16LE(body, 0);
    appendU16LE(body, 0);
    return body;
}

std::vector<std::byte> makeEmptyDtsAnimationBody() {
    std::vector<std::byte> body;
    for (int index = 0; index < 5; ++index) {
        appendU16LE(body, 0);
    }
    return body;
}

std::vector<std::byte> makeDtsAnimationBody() {
    std::vector<std::byte> body;
    appendU16LE(body, 1);
    std::vector<std::byte> sequence;
    appendU16LE(sequence, 300);
    appendU16LE(sequence, 3);
    appendU16LE(sequence, 0);
    appendU16LE(sequence, 1);
    appendU16LE(sequence, 60);
    appendU16LE(sequence, 0);
    appendU16LE(sequence, 1);
    appendU16LE(sequence, 1);
    appendU16LE(sequence, 0);
    appendU16LE(sequence, 0);
    appendDtsObject(body, 0x001e0004, sequence);
    appendU16LE(body, 1);
    appendU16LE(body, 100);
    appendU16LE(body, 0);
    appendU16LE(body, 0);
    appendU16LE(body, 0);
    appendU16LE(body, 1);
    appendU16LE(body, 0);
    appendU16LE(body, 0);
    appendU16LE(body, 0);
    appendU16LE(body, 0);
    appendU16LE(body, static_cast<std::uint16_t>(-5));
    appendU16LE(body, 7);
    appendU16LE(body, 1);
    appendU16LE(body, 0);
    appendU16LE(body, 1);
    appendU16LE(body, static_cast<std::uint16_t>(-1));
    appendU16LE(body, 0);
    return body;
}

std::vector<std::byte> makeDtsObject(
    std::uint32_t classTag,
    const std::vector<std::byte>& body
) {
    std::vector<std::byte> bytes;
    appendDtsObject(bytes, classTag, body);
    return bytes;
}

void writeBytes(const std::filesystem::path& path, const std::vector<std::byte>& bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary);
    require(static_cast<bool>(output), "Could not create fixture file.");
    output.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
    require(static_cast<bool>(output), "Could not write fixture file.");
}

void testConfigRoundTrip(const std::filesystem::path& temporaryRoot) {
    const auto configFile = temporaryRoot / "preferences" / "es2_config.toml";
    const es2::Config expected{temporaryRoot / "install with spaces/# path"};
    std::string error;
    require(es2::saveConfig(configFile, expected, error), error);

    const auto loaded = es2::loadConfig(configFile);
    require(static_cast<bool>(loaded), loaded.error);
    require(loaded.config.assetRoot == expected.assetRoot, "Config path did not round-trip.");
}

void testMissingConfigUsesDefaults(const std::filesystem::path& temporaryRoot) {
    const auto result = es2::loadConfig(temporaryRoot / "missing.toml");
    require(static_cast<bool>(result), result.error);
    require(result.config.assetRoot.empty(), "Missing config should use an empty asset path.");
}

void testMalformedConfigIsReported(const std::filesystem::path& temporaryRoot) {
    const auto configFile = temporaryRoot / "malformed.toml";
    std::ofstream(configFile) << "asset_root = not-a-string\n";
    const auto result = es2::loadConfig(configFile);
    require(!result, "Malformed asset_root should produce an error.");
}

void testDuplicateConfigEntryIsReported(const std::filesystem::path& temporaryRoot) {
    const auto configFile = temporaryRoot / "duplicate.toml";
    std::ofstream(configFile) << "asset_root = \"first\"\nasset_root = \"second\"\n";
    const auto result = es2::loadConfig(configFile);
    require(!result, "Duplicate asset_root entries should produce an error.");
}

void testResolveInstallationRoot(const std::filesystem::path& temporaryRoot) {
    const auto installRoot = temporaryRoot / "game";
    std::filesystem::create_directories(installRoot / "DATA");
    std::filesystem::create_directories(installRoot / "VOL");
    std::ofstream(installRoot / "VOL" / "LANG0.VOL") << "test fixture";

    const auto result = es2::resolveAssetRoot(installRoot);
    require(static_cast<bool>(result), result.error);
    require(result.paths->installRoot == std::filesystem::canonical(installRoot),
            "Resolved installation root is incorrect.");
    require(result.paths->dataDirectory.filename() == "DATA", "DATA directory was not found.");
    require(result.paths->volumeDirectory.filename() == "VOL", "VOL directory was not found.");
}

void testResolveAssetRootRequiresAPath() {
    const auto result = es2::resolveAssetRoot({});
    require(!result && result.error.find("No original game installation path") !=
                           std::string::npos,
            "An empty asset path should be rejected with a clear diagnostic.");
}

void testResolveDataDirectory(const std::filesystem::path& temporaryRoot) {
    const auto installRoot = temporaryRoot / "game-data-selection";
    const auto dataDirectory = installRoot / "DATA";
    std::filesystem::create_directories(dataDirectory);
    std::filesystem::create_directories(installRoot / "VOL");
    std::ofstream(installRoot / "VOL" / "SHELL0.VOL") << "test fixture";

    const auto result = es2::resolveAssetRoot(dataDirectory);
    require(static_cast<bool>(result), result.error);
    require(result.paths->dataDirectory == std::filesystem::canonical(dataDirectory),
            "Selected DATA directory was not retained.");
}

void testRejectInstallationWithoutArchives(const std::filesystem::path& temporaryRoot) {
    const auto installRoot = temporaryRoot / "no-archives";
    std::filesystem::create_directories(installRoot / "DATA");
    std::filesystem::create_directories(installRoot / "VOL");

    const auto result = es2::resolveAssetRoot(installRoot);
    require(!result, "Installation without .VOL archives should be rejected.");
    require(result.error.find(".VOL") != std::string::npos,
            "Missing archives should produce a useful diagnostic.");
}

void testRejectInstallationWithoutDataDirectory(const std::filesystem::path& temporaryRoot) {
    const auto installRoot = temporaryRoot / "no-data-directory";
    std::filesystem::create_directories(installRoot / "VOL");
    std::ofstream(installRoot / "VOL" / "SHELL0.VOL") << "test fixture";

    const auto result = es2::resolveAssetRoot(installRoot);
    require(!result, "Installation without a DATA directory should be rejected.");
    require(result.error.find("DATA") != std::string::npos,
            "Missing DATA directory should produce a useful diagnostic.");
}

void testResolveCaseInsensitiveDirectories(const std::filesystem::path& temporaryRoot) {
    const auto installRoot = temporaryRoot / "case-insensitive";
    std::filesystem::create_directories(installRoot / "data");
    std::filesystem::create_directories(installRoot / "vol");
    std::ofstream(installRoot / "vol" / "lang0.vol") << "test fixture";

    const auto result = es2::resolveAssetRoot(installRoot);
    require(static_cast<bool>(result), result.error);
    require(result.paths->dataDirectory.filename() == "data",
            "Lowercase DATA directory was not found.");
    require(result.paths->volumeDirectory.filename() == "vol",
            "Lowercase VOL directory was not found.");
}

void testBinaryReaderBoundsAndEndian() {
    const std::array bytes{
        std::byte{0x78}, std::byte{0x56}, std::byte{0x34}, std::byte{0x12},
        std::byte{0xef}, std::byte{0xcd}, std::byte{0x00}, std::byte{0x00},
        std::byte{0x00}, std::byte{0x80}
    };
    es2::BinaryReader reader(bytes);
    std::string error;
    std::uint32_t unsignedValue = 0;
    std::uint16_t shortValue = 0;
    std::int32_t signedValue = 0;
    require(reader.readU32LE(unsignedValue, error), error);
    require(unsignedValue == 0x12345678, "Little-endian 32-bit read was incorrect.");
    require(reader.readU16LE(shortValue, error), error);
    require(shortValue == 0xcdef, "Little-endian 16-bit read was incorrect.");
    require(reader.readI32LE(signedValue, error), error);
    require(signedValue == std::numeric_limits<std::int32_t>::min(),
            "Signed little-endian read was incorrect.");
    require(!reader.skip(1, error), "Out-of-bounds skip should fail.");
    require(!reader.seek(reader.size() + 1, error), "Out-of-bounds seek should fail.");
    require(reader.seek(0, error), error);
    std::span<const std::byte> remaining;
    require(reader.readBytes(4, remaining, error), error);
    require(remaining.size() == 4, "Bounded byte slice returned the wrong size.");
    require(!reader.readBytes(7, remaining, error), "Out-of-bounds read should fail.");
}

void testOpenReadAndStreamArchive(const std::filesystem::path& temporaryRoot) {
    const auto content = std::vector<std::byte>{
        std::byte{'H'}, std::byte{'E'}, std::byte{'R'}, std::byte{'C'}
    };
    const auto path = temporaryRoot / "sample.vol";
    writeBytes(path, makeArchive({{"DBA\\", "sample.bin", content}}, 5, 0x101));

    auto result = es2::VolArchive::open(path);
    require(static_cast<bool>(result), result.error);
    auto& archive = *result.archive;
    require(archive.programMask() == 0x101, "Program mask was not read.");
    require(archive.precedence() == 5, "Archive precedence was not read.");
    require(archive.entries().size() == 1, "Entry count was not indexed.");
    require(archive.find("dba\\SAMPLE.BIN") != nullptr,
            "Case-insensitive entry lookup failed.");
    require(archive.find("missing.bin") == nullptr, "Missing entry unexpectedly matched.");
    require(archive.find("dba/sample.bin")->contentSize == content.size(),
            "Entry content length was not read.");

    std::string error;
    std::vector<std::byte> loaded;
    require(archive.readEntry("DBA/sample.bin", loaded, error), error);
    require(loaded == content, "Read entry content differed from its fixture.");

    std::ostringstream stream;
    require(archive.streamEntry("dba/sample.bin", stream, error), error);
    require(stream.str() == "HERC", "Streamed entry content differed from its fixture.");

    loaded = {std::byte{0x42}};
    require(!archive.readEntry("dba/sample.bin", loaded, error, 3),
            "Entry limit should reject an oversized read.");
    require(loaded.size() == 1 && loaded.front() == std::byte{0x42},
            "Failed entry read should not replace the caller's buffer.");
}

void testRejectMalformedVolumeArchives(const std::filesystem::path& temporaryRoot) {
    const FixtureEntry entry{"DBA\\", "sample.bin", {std::byte{0x41}}};
    const auto valid = makeArchive({entry});

    auto badSignature = valid;
    badSignature[0] = std::byte{'X'};
    const auto signaturePath = temporaryRoot / "bad-signature.vol";
    writeBytes(signaturePath, badSignature);
    require(!es2::VolArchive::open(signaturePath), "Invalid VOL signature should be rejected.");

    auto badTableLength = valid;
    const std::size_t directoryBytes = 5;
    writeU32LE(badTableLength, 12 + directoryBytes + 2, 17);
    const auto tablePath = temporaryRoot / "bad-table.vol";
    writeBytes(tablePath, badTableLength);
    require(!es2::VolArchive::open(tablePath), "Inconsistent table size should be rejected.");

    auto unsupportedCompression = valid;
    const auto dataOffset = valid.size() - 11;
    unsupportedCompression[dataOffset] = std::byte{9};
    const auto compressionPath = temporaryRoot / "unsupported-compression.vol";
    writeBytes(compressionPath, unsupportedCompression);
    const auto compressionResult = es2::VolArchive::open(compressionPath);
    require(!compressionResult, "Unsupported compression should be rejected.");
    require(compressionResult.error.find("unsupported compression") != std::string::npos,
            "Unsupported compression should explain the failure.");

    auto negativeSize = valid;
    writeU32LE(negativeSize, dataOffset + 1, 0xffffffffU);
    const auto sizePath = temporaryRoot / "negative-size.vol";
    writeBytes(sizePath, negativeSize);
    require(!es2::VolArchive::open(sizePath), "Negative content size should be rejected.");

    auto invalidOffset = valid;
    const std::size_t tableOffset = 12 + directoryBytes + 6;
    writeU32LE(invalidOffset, tableOffset + 14, 0xffffffffU);
    const auto offsetPath = temporaryRoot / "invalid-offset.vol";
    writeBytes(offsetPath, invalidOffset);
    require(!es2::VolArchive::open(offsetPath), "Out-of-range content offset should be rejected.");

    auto badTrailer = valid;
    badTrailer.back() = std::byte{0x42};
    const auto trailerPath = temporaryRoot / "bad-trailer.vol";
    writeBytes(trailerPath, badTrailer);
    auto trailerResult = es2::VolArchive::open(trailerPath);
    require(static_cast<bool>(trailerResult), trailerResult.error);
    std::vector<std::byte> output;
    std::string error;
    require(!trailerResult.archive->readEntry("DBA/sample.bin", output, error),
            "Invalid content trailer should be rejected when reading the entry.");

    auto duplicateEntries = makeArchive({
        {"DBA\\", "sample.bin", {std::byte{0x41}}},
        {"dba\\", "SAMPLE.BIN", {std::byte{0x42}}}
    });
    const auto duplicatePath = temporaryRoot / "duplicate-entry.vol";
    writeBytes(duplicatePath, duplicateEntries);
    require(!es2::VolArchive::open(duplicatePath),
            "Duplicate case-insensitive paths should be rejected.");
}

void testVolumeFileSystemMountAndPrecedence(const std::filesystem::path& temporaryRoot) {
    const auto volumes = temporaryRoot / "volumes";
    writeBytes(volumes / "BASE.VOL",
               makeArchive({{"DPL\\", "sample.bin", {std::byte{'B'}}},
                            {"DPL\\", "base.bin", {std::byte{'O'}}}},
                           5));
    writeBytes(volumes / "PATCH.VOL",
               makeArchive({{"dpl\\", "SAMPLE.BIN", {std::byte{'P'}}}}, 10));

    es2::VolFileSystem fileSystem;
    std::string error;
    require(fileSystem.mountDirectory(volumes, error), error);
    require(fileSystem.archiveCount() == 2, "VFS did not mount every volume archive.");

    std::vector<std::byte> content;
    require(fileSystem.readFile("dpl/sample.bin", es2::SimulationVolumeMask, content, error),
            error);
    require(content == std::vector<std::byte>{std::byte{'P'}},
            "Higher-precedence volume did not override the base entry.");
    require(fileSystem.readFile("DPL/base.bin", es2::SimulationVolumeMask, content, error),
            error);
    require(content == std::vector<std::byte>{std::byte{'O'}},
            "VFS did not read an entry from the base archive.");
    std::vector<std::string> paths;
    require(fileSystem.listFiles("dpl\\", es2::SimulationVolumeMask, paths, error), error);
    require(paths == std::vector<std::string>({"DPL/base.bin", "dpl/SAMPLE.BIN"}),
            "VFS listing did not filter, deduplicate, or sort paths correctly.");
    require(fileSystem.listFiles("DPL", es2::SimulationVolumeMask, paths, error), error);
    require(paths.size() == 2, "VFS directory prefix without a separator was not normalized.");
    require(fileSystem.listFiles("DPLX", es2::SimulationVolumeMask, paths, error), error);
    require(paths.empty(), "VFS directory listing matched a longer directory name.");
    require(!fileSystem.readFile("DPL/missing.bin", es2::SimulationVolumeMask, content, error),
            "VFS should report a missing entry.");

    const auto invalidVolumes = temporaryRoot / "invalid-volumes";
    writeBytes(invalidVolumes / "BROKEN.VOL", {std::byte{0x01}});
    require(!fileSystem.mountDirectory(invalidVolumes, error),
            "VFS should reject a malformed archive during mount.");
    require(fileSystem.archiveCount() == 2,
            "Failed VFS mount should preserve the previously mounted archives.");
}

void testVolumeFileSystemHonorsProgramMask(const std::filesystem::path& temporaryRoot) {
    const auto volumes = temporaryRoot / "program-mask-volumes";
    writeBytes(volumes / "SIM.VOL",
               makeArchive({{"DFN\\", "font.dfn", {std::byte{'S'}}}},
                           5,
                           es2::SimulationVolumeMask));
    writeBytes(volumes / "SHELL.VOL",
               makeArchive({{"DFN\\", "FONT.DFN", {std::byte{'H'}}}},
                           10,
                           es2::ShellVolumeMask));

    es2::VolFileSystem fileSystem;
    std::string error;
    require(fileSystem.mountDirectory(volumes, error), error);
    std::vector<std::byte> content;
    require(fileSystem.readFile("dfn/font.dfn", es2::SimulationVolumeMask, content, error), error);
    require(content == std::vector<std::byte>{std::byte{'S'}},
            "A shell archive incorrectly shadowed a simulation entry.");
    require(fileSystem.readFile("dfn/font.dfn", es2::ShellVolumeMask, content, error), error);
    require(content == std::vector<std::byte>{std::byte{'H'}},
            "A simulation archive incorrectly shadowed a shell entry.");
    std::vector<std::string> paths;
    require(fileSystem.listFiles("DFN", es2::SimulationVolumeMask, paths, error), error);
    require(paths == std::vector<std::string>{"DFN/font.dfn"},
            "VFS listing did not honor the simulation program mask.");
    require(fileSystem.listFiles("DFN", es2::ShellVolumeMask, paths, error), error);
    require(paths == std::vector<std::string>{"DFN/FONT.DFN"},
            "VFS listing did not honor the shell program mask.");
    require(!fileSystem.readFile("dfn/font.dfn", 0, content, error),
            "A zero program mask should be rejected.");
    require(!fileSystem.listFiles("DFN", 0, paths, error),
            "A zero program mask should be rejected for directory listing.");
}

void testVolumeFileSystemContainsFile(const std::filesystem::path& temporaryRoot) {
    const auto volumes = temporaryRoot / "contains-file-volumes";
    writeBytes(volumes / "SIM.VOL",
               makeArchive({{"DBM\\", "BAY1.DBM", {std::byte{'B'}, std::byte{'1'}}}},
                           5,
                           es2::SimulationVolumeMask));

    es2::VolFileSystem fileSystem;
    std::string error;
    require(fileSystem.mountDirectory(volumes, error), error);
    require(fileSystem.containsFile("dbm/bay1.dbm", es2::SimulationVolumeMask, 2),
            "VFS existence check should be case-insensitive and honor minimum size.");
    require(!fileSystem.containsFile("DBM/BAY1.DBM", es2::SimulationVolumeMask, 3),
            "VFS existence check should reject entries smaller than the minimum.");
    require(!fileSystem.containsFile("DBM/BAY1.DBM", es2::ShellVolumeMask),
            "VFS existence check should honor the archive program mask.");
    require(!fileSystem.containsFile("DBM/BAY1.DBM", 0),
            "VFS existence check should reject a zero program mask.");
}

void testVfsLegalGate(const std::filesystem::path& temporaryRoot) {
    const auto installRoot = temporaryRoot / "legal-gate-install";
    const auto volumes = installRoot / "VOL";
    std::filesystem::create_directories(installRoot / "DATA");
    writeBytes(volumes / "SHELL.VOL",
               makeArchive({
                   {"DBM\\", "BAY1.DBM", {std::byte{'B'}}},
                   {"DPL\\", "BAY.DPL", {std::byte{'P'}}}
               }, 5, es2::ShellVolumeMask));
    writeBytes(volumes / "SIM.VOL",
               makeArchive({
                   {"DBA\\", "MOON.DBA", {std::byte{'M'}}},
                   {"DPL\\", "WORLD0.DPL", {std::byte{'W'}}}
               }, 5, es2::SimulationVolumeMask));

    const auto assetPaths = es2::resolveAssetRoot(installRoot);
    require(static_cast<bool>(assetPaths), assetPaths.error);
    es2::VolFileSystem fileSystem;
    std::string error;
    require(fileSystem.mountDirectory(assetPaths.paths->volumeDirectory, error), error);

    const std::array manifest{
        es2::RequiredRetailFile{"dbm/bay1.dbm", es2::ShellVolumeMask},
        es2::RequiredRetailFile{"DPL/bay.dpl", es2::ShellVolumeMask},
        es2::RequiredRetailFile{"dba/MOON.dba", es2::SimulationVolumeMask},
        es2::RequiredRetailFile{"DPL/world0.dpl", es2::SimulationVolumeMask}
    };
    const auto result = es2::VfsLegalGate::verify(fileSystem, manifest);
    require(static_cast<bool>(result),
            "Legal gate should accept all required files in nested VOL paths.");

    const std::array incompleteManifest{
        es2::RequiredRetailFile{"DTS/OUTLAW.DTS", es2::SimulationVolumeMask}
    };
    const auto missing = es2::VfsLegalGate::verify(fileSystem, incompleteManifest);
    require(!missing && missing.missingFiles == std::vector<std::string>{"DTS/OUTLAW.DTS"},
            "Legal gate should report missing required VOL members.");

    const std::array invalidManifest{
        es2::RequiredRetailFile{"DTS/OUTLAW.DTS", 0}
    };
    const auto invalid = es2::VfsLegalGate::verify(fileSystem, invalidManifest);
    require(!invalid && !invalid.error.empty(),
            "Legal gate should report an invalid manifest instead of accepting it.");
}

void createRuntimeAssetInstall(const std::filesystem::path& installRoot) {
    const auto volumes = installRoot / "VOL";
    std::filesystem::create_directories(installRoot / "DATA");
    writeBytes(volumes / "SHELL.VOL",
               makeArchive({
                   {"DBM\\", "BAY1.DBM", {std::byte{'B'}}},
                   {"DPL\\", "BAY.DPL", {std::byte{'P'}}}
               }, 5, es2::ShellVolumeMask));
    writeBytes(volumes / "SIM.VOL",
               makeArchive({
                   {"DBA\\", "MOON.DBA", {std::byte{'M'}}},
                   {"DPL\\", "WORLD0.DPL", {std::byte{'W'}}}
               }, 5, es2::SimulationVolumeMask));
}

void testRuntimeAssetSetup(const std::filesystem::path& temporaryRoot) {
    const auto explicitInstall = temporaryRoot / "explicit-runtime-install";
    const auto savedInstall = temporaryRoot / "saved-runtime-install";
    const auto executableDirectory = temporaryRoot / "co-located-game-install";
    createRuntimeAssetInstall(explicitInstall);
    createRuntimeAssetInstall(savedInstall);
    createRuntimeAssetInstall(executableDirectory);

    const auto explicitResult = es2::setupRuntimeAssets(
        explicitInstall, savedInstall, temporaryRoot / "executable");
    require(static_cast<bool>(explicitResult),
            "Runtime setup should accept a valid explicitly selected installation.");
    require(explicitResult.assetPaths->installRoot ==
                std::filesystem::canonical(explicitInstall) &&
                explicitResult.volumes.archiveCount() == 2 &&
                explicitResult.candidateFailures.empty(),
            "Explicit runtime setup returned inconsistent selected assets.");

    const auto colocatedResult = es2::setupRuntimeAssets(
        {}, savedInstall, executableDirectory);
    require(static_cast<bool>(colocatedResult) &&
                colocatedResult.assetPaths->installRoot ==
                    std::filesystem::canonical(executableDirectory),
            "The executable's installation directory should be the first automatic candidate.");

    const auto savedResult = es2::setupRuntimeAssets(
        {}, savedInstall, temporaryRoot / "missing-executable-directory");
    require(static_cast<bool>(savedResult) &&
                savedResult.assetPaths->installRoot == std::filesystem::canonical(savedInstall),
            "Saved configuration should remain a fallback when the executable directory is invalid.");

    const auto invalidOverride = es2::setupRuntimeAssets(
        temporaryRoot / "missing-explicit-install",
        savedInstall,
        executableDirectory);
    require(!invalidOverride && invalidOverride.candidateFailures.size() == 1 &&
                invalidOverride.candidateFailures.front().find("--data-path") !=
                    std::string::npos,
            "An invalid explicit path should not silently fall back to another installation.");
}

void testDplPaletteParse(const std::filesystem::path& temporaryRoot) {
    const auto bytes = makeDplPalette({{1, 4, 9}, {32, 63}}, 0, 0);
    const auto result = es2::DplPalette::parse(bytes);
    require(static_cast<bool>(result), result.error);
    require(result.palette->colors().size() == es2::DplPalette::ColorCount,
            "DPL parser returned the wrong color count.");
    require(result.palette->colors()[5].red == 5 &&
                result.palette->colors()[5].green == 6 &&
                result.palette->colors()[5].blue == 7 &&
                result.palette->colors()[5].flags == 1,
            "DPL color record was not parsed correctly.");
    require(result.palette->ramps().size() == 2, "DPL ramp count was not parsed.");
    require(result.palette->ramps()[0].colorIndices ==
                std::vector<std::uint16_t>({1, 4, 9}),
            "DPL ramp indices were not parsed correctly.");

    const auto archivePath = temporaryRoot / "palette-volumes" / "SHELL.VOL";
    writeBytes(archivePath, makeArchive({{"DPL\\", "fixture.dpl", bytes}}, 5,
                                        es2::ShellVolumeMask));
    es2::VolFileSystem fileSystem;
    std::string error;
    require(fileSystem.mountDirectory(archivePath.parent_path(), error), error);
    std::vector<std::byte> member;
    require(fileSystem.readFile("dpl/FIXTURE.DPL", es2::ShellVolumeMask, member, error), error);
    const auto fromVolume = es2::DplPalette::parse(member);
    require(static_cast<bool>(fromVolume), fromVolume.error);
    require(fromVolume.palette->ramps().size() == 2,
            "DPL parser did not accept a VFS-provided resource.");

    std::vector<std::vector<std::uint16_t>> maximumRampCount(
        es2::DplPalette::MaximumRampCount,
        std::vector<std::uint16_t>{0}
    );
    const auto maximumCountResult =
        es2::DplPalette::parse(makeDplPalette(maximumRampCount));
    require(static_cast<bool>(maximumCountResult), maximumCountResult.error);
    require(maximumCountResult.palette->ramps().size() ==
                es2::DplPalette::MaximumRampCount,
            "DPL parser rejected the supported maximum ramp count.");

    std::vector<std::uint16_t> maximumRampLength;
    for (std::uint16_t index = 0; index < es2::DplPalette::MaximumRampLength; ++index) {
        maximumRampLength.push_back(index);
    }
    const auto maximumLengthResult =
        es2::DplPalette::parse(makeDplPalette({maximumRampLength}));
    require(static_cast<bool>(maximumLengthResult), maximumLengthResult.error);
    require(maximumLengthResult.palette->ramps().front().colorIndices.size() ==
                es2::DplPalette::MaximumRampLength,
            "DPL parser rejected the supported maximum ramp length.");
}

void testPalettedBitmapDecode() {
    const auto paletteBytes = makeDplPalette();
    const auto paletteResult = es2::DplPalette::parse(paletteBytes);
    require(static_cast<bool>(paletteResult), paletteResult.error);

    const auto bitmapBytes = makeDbmBitmap(2, 2, {
        std::byte{0}, std::byte{1}, std::byte{2}, std::byte{63}
    });
    const auto bitmapResult = es2::DbmBitmap::parse(bitmapBytes);
    require(static_cast<bool>(bitmapResult), bitmapResult.error);

    const auto decoded = es2::decodePalettedBitmap(
        *bitmapResult.bitmap, *paletteResult.palette);
    require(static_cast<bool>(decoded), decoded.error);
    require(decoded.image->width == 2 && decoded.image->height == 2 &&
                decoded.image->pixels.size() == 16 &&
                decoded.image->pixels[0] == std::byte{0} &&
                decoded.image->pixels[1] == std::byte{4} &&
                decoded.image->pixels[2] == std::byte{8} &&
                decoded.image->pixels[3] == std::byte{0xff} &&
                decoded.image->pixels[12] == std::byte{0xff} &&
                decoded.image->pixels[13] == std::byte{0} &&
                decoded.image->pixels[14] == std::byte{4},
            "Paletted bitmap did not expand indexed colors into RGBA correctly.");

    auto invalidPaletteBytes = paletteBytes;
    invalidPaletteBytes[12] = std::byte{64};
    const auto invalidPalette = es2::DplPalette::parse(invalidPaletteBytes);
    require(static_cast<bool>(invalidPalette), invalidPalette.error);
    const auto rejectedPalette = es2::decodePalettedBitmap(
        *bitmapResult.bitmap, *invalidPalette.palette);
    require(!rejectedPalette,
            "Paletted bitmap decoder should reject colors outside the observed 6-bit range.");

    auto invalidBitmap = *bitmapResult.bitmap;
    invalidBitmap.pixels.pop_back();
    require(!es2::decodePalettedBitmap(invalidBitmap, *paletteResult.palette),
            "Paletted bitmap decoder should reject mismatched pixel storage.");
}

void testDplPaletteRejectsMalformedData() {
    const auto valid = makeDplPalette({{0, 1, 2}});
    require(!es2::DplPalette::parse(std::span<const std::byte>(valid).first(7)),
            "Truncated DPL header should be rejected.");

    auto invalidTag = valid;
    invalidTag[0] = std::byte{0};
    require(!es2::DplPalette::parse(invalidTag), "Invalid DPL signature should be rejected.");

    auto invalidBodySize = valid;
    writeU32LE(invalidBodySize, 4,
               static_cast<std::uint32_t>(invalidBodySize.size() - 9));
    require(!es2::DplPalette::parse(invalidBodySize),
            "Mismatched DPL body size should be rejected.");

    auto unsupportedColors = valid;
    unsupportedColors[8] = std::byte{0};
    unsupportedColors[9] = std::byte{0};
    require(!es2::DplPalette::parse(unsupportedColors),
            "Unsupported DPL color count should be rejected.");

    auto truncatedColors = valid;
    truncatedColors.resize(12 + es2::DplPalette::ColorCount * 4 - 1);
    writeU32LE(truncatedColors, 4, static_cast<std::uint32_t>(truncatedColors.size() - 8));
    require(!es2::DplPalette::parse(truncatedColors),
            "Truncated DPL color table should be rejected.");

    auto excessiveRamps = valid;
    const std::size_t rampHeader = 12 + es2::DplPalette::ColorCount * 4;
    excessiveRamps[rampHeader] = std::byte{1};
    excessiveRamps[rampHeader + 1] = std::byte{1};
    require(!es2::DplPalette::parse(excessiveRamps),
            "Excessive DPL ramp count should be rejected.");

    auto invalidRampIndex = makeDplPalette({{256}});
    require(!es2::DplPalette::parse(invalidRampIndex),
            "Out-of-range DPL color index should be rejected.");

    auto truncatedRamp = makeDplPalette({{1, 2}});
    const auto rampStart = 12 + es2::DplPalette::ColorCount * 4 + 4;
    truncatedRamp[rampStart] = std::byte{0xff};
    truncatedRamp[rampStart + 1] = std::byte{0xff};
    require(!es2::DplPalette::parse(truncatedRamp),
            "Truncated DPL ramp should be rejected.");

    auto trailingBytes = valid;
    trailingBytes.push_back(std::byte{0});
    writeU32LE(trailingBytes, 4, static_cast<std::uint32_t>(trailingBytes.size() - 8));
    require(!es2::DplPalette::parse(trailingBytes),
            "Unparsed trailing DPL data should be rejected.");
}

void testMformsTableParse() {
    std::vector<std::byte> bytes;
    appendU16LE(bytes, 2);
    for (std::int16_t value = -14; value <= 13; ++value) {
        appendU16LE(bytes, static_cast<std::uint16_t>(value));
    }

    const auto parsed = es2::MformsTable::parse(bytes);
    require(static_cast<bool>(parsed), parsed.error);
    require(parsed.table->records().size() == 2 &&
                parsed.table->records()[0].size() == es2::MformsTable::PairsPerRecord &&
                parsed.table->records()[0][0].firstRawWord == -14 &&
                parsed.table->records()[0][0].secondRawWord == -13 &&
                parsed.table->records()[1][6].firstRawWord == 12 &&
                parsed.table->records()[1][6].secondRawWord == 13,
            "MFORMS count, records, or signed raw-word pairs were parsed incorrectly.");

    require(!es2::MformsTable::parse({}),
            "MFORMS parser accepted an empty input.");
    require(!es2::MformsTable::parse(std::span<const std::byte>(bytes).first(1)),
            "MFORMS parser accepted a truncated count.");
    require(!es2::MformsTable::parse(std::span<const std::byte>(bytes).first(bytes.size() - 1)),
            "MFORMS parser accepted a truncated record.");
    auto trailingBytes = bytes;
    appendU8(trailingBytes, 0);
    require(!es2::MformsTable::parse(trailingBytes),
            "MFORMS parser accepted trailing bytes.");

    auto mismatchedCount = bytes;
    mismatchedCount[0] = std::byte{1};
    mismatchedCount[1] = std::byte{0};
    require(!es2::MformsTable::parse(mismatchedCount),
            "MFORMS parser accepted a count that disagrees with the member size.");
}

void testDbmBitmapParse(const std::filesystem::path& temporaryRoot) {
    const std::vector<std::byte> pixels{
        std::byte{0}, std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{5}
    };
    const auto bytes = makeDbmBitmap(3, 2, pixels);
    const auto result = es2::DbmBitmap::parse(bytes);
    require(static_cast<bool>(result), result.error);
    require(result.bitmap->width == 3 && result.bitmap->height == 2,
            "DBM dimensions were not parsed correctly.");
    require(result.bitmap->bitsPerPixel == 8 && result.bitmap->compressionType == 0,
            "DBM pixel format was not parsed correctly.");
    require(result.bitmap->pixels == pixels, "DBM pixel data was not preserved.");

    const auto archivePath = temporaryRoot / "bitmap-volumes" / "SHELL.VOL";
    writeBytes(archivePath, makeArchive({{"DBM\\", "fixture.dbm", bytes}}, 5,
                                        es2::ShellVolumeMask));
    es2::VolFileSystem fileSystem;
    std::string error;
    require(fileSystem.mountDirectory(archivePath.parent_path(), error), error);
    std::vector<std::byte> member;
    require(fileSystem.readFile("dbm/FIXTURE.DBM", es2::ShellVolumeMask, member, error), error);
    const auto fromVolume = es2::DbmBitmap::parse(member);
    require(static_cast<bool>(fromVolume), fromVolume.error);
    require(fromVolume.bitmap->pixels == pixels,
            "DBM parser did not accept a VFS-provided resource.");
}

void testDbaBitmapArrayParse() {
    const auto firstPixels = std::vector<std::byte>{std::byte{0x10}, std::byte{0x11}, std::byte{0x12}};
    const auto secondPixels = std::vector<std::byte>{
        std::byte{0x20}, std::byte{0x21}, std::byte{0x22}, std::byte{0x23}
    };
    const auto bytes = makeDbaBitmapArray({
        makeDbmBitmap(3, 1, firstPixels),
        makeDbmBitmap(2, 2, secondPixels)
    });
    const auto result = es2::DbaBitmapArray::parse(bytes);
    require(static_cast<bool>(result), result.error);
    require(result.bitmaps->size() == 2, "DBA bitmap count was not parsed correctly.");
    require((*result.bitmaps)[0].pixels == firstPixels &&
                (*result.bitmaps)[1].pixels == secondPixels,
            "DBA child pixel data was not parsed correctly.");
    require((*result.bitmaps)[1].width == 2 && (*result.bitmaps)[1].height == 2,
            "DBA child dimensions were not parsed correctly.");
}

void testDbmBitmapRejectsMalformedData() {
    const auto valid = makeDbmBitmap(2, 2, {
        std::byte{0}, std::byte{1}, std::byte{2}, std::byte{3}
    });
    require(!es2::DbmBitmap::parse(std::span<const std::byte>(valid).first(7)),
            "Truncated DBM header should be rejected.");

    auto invalidTag = valid;
    invalidTag[0] = std::byte{0};
    require(!es2::DbmBitmap::parse(invalidTag), "Invalid DBM signature should be rejected.");

    auto truncated = valid;
    truncated.pop_back();
    require(!es2::DbmBitmap::parse(truncated), "Truncated DBM pixels should be rejected.");

    auto trailingBytes = valid;
    trailingBytes.push_back(std::byte{0});
    require(!es2::DbmBitmap::parse(trailingBytes),
            "DBM trailing bytes should be rejected.");

    require(!es2::DbmBitmap::parse(makeDbmBitmap(0, 2, {std::byte{0}, std::byte{1}})),
            "Zero-width DBM bitmap should be rejected.");
    require(!es2::DbmBitmap::parse(makeDbmBitmap(4097, 4097, {std::byte{0}})),
            "DBM bitmap exceeding the decoded pixel limit should be rejected.");
    require(!es2::DbmBitmap::parse(makeDbmBitmap(2, 2, {std::byte{0}}, 8, 0, 0, 0, 1)),
            "Mismatched DBM pixel length should be rejected.");
    require(!es2::DbmBitmap::parse(makeDbmBitmap(2, 2, {std::byte{0}}, 4)),
            "Unsupported DBM pixel depth should be rejected.");
    require(!es2::DbmBitmap::parse(makeDbmBitmap(2, 2, {std::byte{0}}, 8, 1)),
            "Unsupported DBM flags should be rejected.");
    require(!es2::DbmBitmap::parse(makeDbmBitmap(2, 2, {std::byte{0}}, 8, 0, 1)),
            "Unsupported DBM compression should be rejected.");
    require(!es2::DbmBitmap::parse(makeDbmBitmap(2, 2, {std::byte{0}}, 8, 0, 0, 1)),
            "Unsupported embedded DBM palette should be rejected.");

    auto nonzeroPadding = makeDbmBitmap(1, 2, {std::byte{0}, std::byte{1}});
    nonzeroPadding.back() = std::byte{1};
    require(!es2::DbmBitmap::parse(nonzeroPadding),
            "Nonzero DBM alignment byte should be rejected.");
}

void testDbaBitmapArrayRejectsMalformedData() {
    const auto child = makeDbmBitmap(1, 1, {std::byte{0}});
    const auto valid = makeDbaBitmapArray({child});
    require(!es2::DbaBitmapArray::parse(std::span<const std::byte>(valid).first(7)),
            "Truncated DBA header should be rejected.");

    auto invalidTag = valid;
    invalidTag[0] = std::byte{0};
    require(!es2::DbaBitmapArray::parse(invalidTag),
            "Invalid DBA signature should be rejected.");

    auto badBodySize = valid;
    writeU32LE(badBodySize, 4, static_cast<std::uint32_t>(badBodySize.size() - 9));
    require(!es2::DbaBitmapArray::parse(badBodySize),
            "Mismatched DBA body size should be rejected.");

    auto excessiveCount = valid;
    writeU32LE(excessiveCount, 8, es2::DbmBitmap::MaximumArrayBitmapCount + 1);
    require(!es2::DbaBitmapArray::parse(excessiveCount),
            "Excessive DBA bitmap count should be rejected.");

    auto truncatedChild = valid;
    truncatedChild.pop_back();
    writeU32LE(truncatedChild, 4, static_cast<std::uint32_t>(truncatedChild.size() - 8));
    require(!es2::DbaBitmapArray::parse(truncatedChild),
            "Truncated DBA child should be rejected.");

    auto childWithTrailingData = makeDbaBitmapArray({child});
    childWithTrailingData.push_back(std::byte{0});
    writeU32LE(childWithTrailingData, 4,
               static_cast<std::uint32_t>(childWithTrailingData.size() - 8));
    require(!es2::DbaBitmapArray::parse(childWithTrailingData),
            "DBA unparsed trailing bytes should be rejected.");
}

void testDtsObjectStreamParse(const std::filesystem::path& temporaryRoot) {
    std::vector<std::byte> bytes;
    appendDtsObject(bytes, 0x00140008, makeEmptyDtsShapeBody());
    auto anShapeBody = makeEmptyDtsShapeBody();
    const auto emptyAnimationBody = makeEmptyDtsAnimationBody();
    appendU32LE(anShapeBody, 0x001e0002);
    appendU32LE(anShapeBody, static_cast<std::uint32_t>(emptyAnimationBody.size()));
    anShapeBody.insert(anShapeBody.end(), emptyAnimationBody.begin(), emptyAnimationBody.end());
    appendDtsObject(bytes, 0x001e0003, anShapeBody);
    const auto result = es2::DtsObjectStream::parse(bytes);
    require(static_cast<bool>(result), result.error);
    require(result.objects->size() == 2, "DTS root object count was not parsed.");
    require((*result.objects)[0].kind == es2::DtsRootKind::TsShape &&
                (*result.objects)[0].classTag == 0x00140008 &&
                (*result.objects)[0].bodySize == 18 &&
                (*result.objects)[0].bodyOffset == 8,
            "DTS TSShape root header was not parsed correctly.");
    require((*result.objects)[1].kind == es2::DtsRootKind::AnShape &&
                (*result.objects)[1].classTag == 0x001e0003 &&
                (*result.objects)[1].bodySize == 36,
            "DTS ANShape root header was not parsed.");
    const auto shape = es2::DtsShape::parseBody(
        std::span<const std::byte>(bytes).subspan((*result.objects)[0].bodyOffset,
                                                  (*result.objects)[0].bodySize));
    require(static_cast<bool>(shape), shape.error);
    require(shape.shape->partObjectCount == 0,
            "Empty DTS TSShape unexpectedly contains parts.");
    const auto animationShape = es2::DtsShape::parseBody(
        std::span<const std::byte>(bytes).subspan((*result.objects)[1].bodyOffset,
                                                  (*result.objects)[1].bodySize),
        true);
    require(static_cast<bool>(animationShape), animationShape.error);
    require(animationShape.shape->animation &&
                animationShape.shape->animation->sequences.empty(),
            "Empty ANAnimList body was not parsed.");

    const auto archivePath = temporaryRoot / "dts-volumes" / "SIM.VOL";
    writeBytes(archivePath, makeArchive({{"DTS\\", "fixture.dts", bytes}}, 5,
                                        es2::SimulationVolumeMask));
    es2::VolFileSystem fileSystem;
    std::string error;
    require(fileSystem.mountDirectory(archivePath.parent_path(), error), error);
    std::vector<std::byte> member;
    require(fileSystem.readFile("dts/FIXTURE.DTS", es2::SimulationVolumeMask, member, error),
            error);
    const auto fromVolume = es2::DtsObjectStream::parse(member);
    require(static_cast<bool>(fromVolume), fromVolume.error);
    require(fromVolume.objects->size() == 2,
            "DTS object stream parser did not accept a VFS resource.");
    const auto shapeFromVolume = es2::DtsShape::parseBody(
        std::span<const std::byte>(member).subspan(
            fromVolume.objects->front().bodyOffset,
            fromVolume.objects->front().bodySize));
    require(static_cast<bool>(shapeFromVolume), shapeFromVolume.error);
}

void testDtsShapeParsesNestedPartsAndGeometry() {
    std::vector<std::byte> groupBody(12, std::byte{0});
    appendU16LE(groupBody, 3);
    appendU16LE(groupBody, 1);
    appendU16LE(groupBody, 1);
    appendU16LE(groupBody, 1);
    appendU16LE(groupBody, 0);
    appendU16LE(groupBody, 0);
    appendU16LE(groupBody, 0);
    appendU16LE(groupBody, static_cast<std::uint16_t>(-5));
    appendU16LE(groupBody, 6);
    appendU16LE(groupBody, 12);
    groupBody.insert(groupBody.end(), {
        std::byte{0x10}, std::byte{0x20}, std::byte{0x30}, std::byte{0x40}
    });

    std::vector<std::byte> polygonBody;
    appendU16LE(polygonBody, 0);
    appendU16LE(polygonBody, 0);
    appendU16LE(polygonBody, 3);
    appendU16LE(polygonBody, 0);
    appendU16LE(polygonBody, 0);
    const auto polygon = makeDtsObject(0x00140002, polygonBody);
    groupBody.insert(groupBody.end(), polygon.begin(), polygon.end());

    std::vector<std::byte> shapeBody(12, std::byte{0});
    appendU16LE(shapeBody, 1);
    const auto group = makeDtsObject(0x00140014, groupBody);
    shapeBody.insert(shapeBody.end(), group.begin(), group.end());
    appendU16LE(shapeBody, 0);
    appendU16LE(shapeBody, 0);

    const auto result = es2::DtsShape::parseBody(shapeBody);
    require(static_cast<bool>(result), result.error);
    require(result.shape->partObjectCount == 1 &&
                result.shape->pointCount == 1 &&
                result.shape->vertexIndexCount == 3 &&
                result.shape->polygonCount == 1,
            "DTS part and geometry counts were not parsed correctly.");
    require(result.shape->groups.size() == 1 &&
                result.shape->groups[0].rawPointCoordinates[0] ==
                    std::array<std::int16_t, 3>{-5, 6, 12} &&
                result.shape->groups[0].vertexIndices ==
                    std::vector<std::uint16_t>({0, 0, 0}) &&
                result.shape->groups[0].surfaces[0] ==
                    std::array<std::byte, 4>{
                        std::byte{0x10}, std::byte{0x20}, std::byte{0x30}, std::byte{0x40}
                    } &&
                result.shape->groups[0].polygons.size() == 1 &&
                result.shape->groups[0].polygons[0].surfaceIndex == 0,
            "DTS geometry data was not retained correctly.");

    auto invalidReference = shapeBody;
    const auto pointIndicesOffset = 12 + 2 + 8 + 12 + 8;
    invalidReference[pointIndicesOffset] = std::byte{1};
    require(!es2::DtsShape::parseBody(invalidReference),
            "Out-of-range DTS group point reference should be rejected.");

    auto invalidPolygon = shapeBody;
    const auto polygonFirstIndexOffset = pointIndicesOffset + 3 * 2 + 6 + 4 + 8 + 6;
    invalidPolygon[polygonFirstIndexOffset] = std::byte{0xff};
    invalidPolygon[polygonFirstIndexOffset + 1] = std::byte{0xff};
    require(!es2::DtsShape::parseBody(invalidPolygon),
            "Out-of-range DTS polygon corner span should be rejected.");
}

void testDtsWireframePreview() {
    es2::DtsShapeSummary shape;
    es2::DtsGroupGeometry group;
    group.rawPointCoordinates = {
        {0, 0, 0},
        {10, 0, 0},
        {10, 10, 0},
        {0, 10, 0}
    };
    group.vertexIndices = {0, 1, 2, 3};
    group.polygons.push_back({0, 0, 4, 0, std::nullopt, std::nullopt});
    shape.groups.push_back(std::move(group));

    const auto preview = es2::makeDtsWireframePreview(shape);
    require(static_cast<bool>(preview), preview.error);
    require(preview.lines->size() == 4,
            "DTS wireframe preview did not emit every polygon edge.");
    for (const auto& line : *preview.lines) {
        require(line.startX >= 0.0F && line.startX <= 1.0F &&
                    line.startY >= 0.0F && line.startY <= 1.0F &&
                    line.endX >= 0.0F && line.endX <= 1.0F &&
                    line.endY >= 0.0F && line.endY <= 1.0F,
                "DTS wireframe preview coordinates escaped normalized bounds.");
    }

    const auto rotatedPreview = es2::makeDtsWireframePreview(shape, 0.6F);
    require(static_cast<bool>(rotatedPreview), rotatedPreview.error);
    require(rotatedPreview.lines->front().startX != preview.lines->front().startX ||
                rotatedPreview.lines->front().startY != preview.lines->front().startY ||
                rotatedPreview.lines->front().endX != preview.lines->front().endX ||
                rotatedPreview.lines->front().endY != preview.lines->front().endY,
            "DTS wireframe preview rotation did not affect projected geometry.");
    const auto zoomedPreview = es2::makeDtsWireframePreview(shape, 0.0F, 2.0F);
    require(static_cast<bool>(zoomedPreview), zoomedPreview.error);
    require(std::abs(zoomedPreview.lines->front().startY - 0.5F) >
                std::abs(preview.lines->front().startY - 0.5F),
            "DTS wireframe preview zoom did not scale around its center.");
    require(!es2::makeDtsWireframePreview(
                shape, std::numeric_limits<float>::infinity()),
            "DTS wireframe preview should reject non-finite rotation.");
    require(!es2::makeDtsWireframePreview(shape, 0.0F, 0.0F),
            "DTS wireframe preview should reject zero zoom.");
    require(!es2::makeDtsWireframePreview(
                shape, 0.0F, std::numeric_limits<float>::quiet_NaN()),
            "DTS wireframe preview should reject non-finite zoom.");

    shape.groups.front().polygons.front().firstVertexIndex = 0xffff;
    const auto invalidPreview = es2::makeDtsWireframePreview(shape);
    require(!invalidPreview,
            "DTS preview should reject a polygon with an invalid vertex span.");
    shape.groups.front().polygons.front().firstVertexIndex = 0;
    shape.groups.front().vertexIndices.front() = 0xffff;
    require(!es2::makeDtsWireframePreview(shape),
            "DTS preview should reject a missing point reference.");
}

void testDtsAnimationShapeBoundary() {
    auto body = makeEmptyDtsShapeBody();
    const auto animationBody = makeDtsAnimationBody();
    appendU32LE(body, 0x001e0002);
    appendU32LE(body, static_cast<std::uint32_t>(animationBody.size()));
    body.insert(body.end(), animationBody.begin(), animationBody.end());

    const auto result = es2::DtsShape::parseBody(body, true);
    require(static_cast<bool>(result), result.error);
    require(result.shape->animation->sequences.size() == 1 &&
                result.shape->animation->sequences[0].cyclic &&
                result.shape->animation->sequences[0].frames.size() == 1 &&
                result.shape->animation->sequences[0].partSlots ==
                    std::vector<std::int16_t>{0} &&
                result.shape->animation->sequences[0].poseIndices ==
                    std::vector<std::int16_t>{0} &&
                result.shape->animation->transitions.size() == 1 &&
                result.shape->animation->transitions[0].destinationSequence == 0 &&
                result.shape->animation->transitions[0].destinationFrame == 0 &&
                result.shape->animation->poses.size() == 1 &&
                result.shape->animation->poses[0].rawTranslationWords ==
                    std::array<std::int16_t, 3>{0, -5, 7} &&
                result.shape->animation->defaultPoseIndices ==
                    std::vector<std::int16_t>{0} &&
                result.shape->animation->relations.size() == 1 &&
                result.shape->animation->relations[0].parentSlot == -1,
            "DTS animation records were not decoded correctly.");

    auto invalidTag = body;
    writeU32LE(invalidTag, makeEmptyDtsShapeBody().size(), 0x001e0001);
    require(!es2::DtsShape::parseBody(invalidTag, true),
            "Unsupported ANShape animation-list tag should be rejected.");

    auto invalidLength = body;
    writeU32LE(invalidLength, makeEmptyDtsShapeBody().size() + 4, 0xffffffffU);
    require(!es2::DtsShape::parseBody(invalidLength, true),
            "ANAnimList exceeding its ANShape body should be rejected.");

    auto invalidDestination = body;
    const auto transitionDestinationOffset =
        makeEmptyDtsShapeBody().size() + 8 + 2 + 8 + 20 + 2 + 2;
    invalidDestination[transitionDestinationOffset] = std::byte{1};
    invalidDestination[transitionDestinationOffset + 1] = std::byte{0};
    require(!es2::DtsShape::parseBody(invalidDestination, true),
            "Out-of-range animation transition destination should be rejected.");

    auto transitionRangeAnomaly = body;
    const auto transitionCountOffset =
        makeEmptyDtsShapeBody().size() + 8 + 2 + 8 + 12;
    transitionRangeAnomaly[transitionCountOffset] = std::byte{2};
    transitionRangeAnomaly[transitionCountOffset + 1] = std::byte{0};
    require(static_cast<bool>(es2::DtsShape::parseBody(transitionRangeAnomaly, true)),
            "Documented transition-range anomaly should remain parseable.");

    require(!es2::DtsShape::parseBody(makeEmptyDtsShapeBody(), true),
            "ANShape missing its ANAnimList should be rejected.");

    auto invalidPose = body;
    const auto poseIndexOffset = makeEmptyDtsShapeBody().size() + 8 + 2 + 8 + 18;
    invalidPose[poseIndexOffset] = std::byte{1};
    invalidPose[poseIndexOffset + 1] = std::byte{0};
    require(!es2::DtsShape::parseBody(invalidPose, true),
            "Malformed ANAnimList should be rejected.");
}

void testDtsOpaqueTransformAndBspRetention() {
    std::vector<std::byte> bspBody(12, std::byte{0});
    appendU16LE(bspBody, 0);
    appendU16LE(bspBody, 1);
    std::array<std::byte, 14> node{};
    for (std::size_t index = 0; index < node.size(); ++index) {
        node[index] = static_cast<std::byte>(index + 1);
    }
    bspBody.insert(bspBody.end(), node.begin(), node.end());
    appendU16LE(bspBody, 0x5678);

    std::vector<std::byte> shapeBody(12, std::byte{0});
    appendU16LE(shapeBody, 1);
    const auto bsp = makeDtsObject(0x00140015, bspBody);
    shapeBody.insert(shapeBody.end(), bsp.begin(), bsp.end());
    appendU16LE(shapeBody, 1);
    appendU16LE(shapeBody, 1);
    appendU16LE(shapeBody, 0x1234);

    std::array<std::byte, 32> transform{};
    for (std::size_t index = 0; index < transform.size(); ++index) {
        transform[index] = static_cast<std::byte>(0x80 + index);
    }
    shapeBody.insert(shapeBody.end(), transform.begin(), transform.end());

    const auto result = es2::DtsShape::parseBody(shapeBody);
    require(static_cast<bool>(result), result.error);
    require(result.shape->sequenceLengthWords == std::vector<std::uint16_t>{0x1234} &&
                result.shape->transformRecords.size() == 1 &&
                result.shape->transformRecords[0] == transform,
            "DTS sequence-length or transform bytes were not retained.");
    require(result.shape->bspParts.size() == 1 &&
                result.shape->bspParts[0].nodes.size() == 1 &&
                result.shape->bspParts[0].nodes[0] == node &&
                result.shape->bspParts[0].auxiliaryWords ==
                    std::vector<std::uint16_t>{0x5678},
            "DTS BSP records were not retained.");

    bspBody.pop_back();
    std::vector<std::byte> truncatedShape(12, std::byte{0});
    appendU16LE(truncatedShape, 1);
    const auto truncatedBsp = makeDtsObject(0x00140015, bspBody);
    truncatedShape.insert(truncatedShape.end(), truncatedBsp.begin(), truncatedBsp.end());
    appendU16LE(truncatedShape, 0);
    appendU16LE(truncatedShape, 0);
    require(!es2::DtsShape::parseBody(truncatedShape),
            "Truncated DTS BSP auxiliary array should be rejected.");
}

void testDtsObjectStreamRejectsMalformedData() {
    require(!es2::DtsObjectStream::parse({}), "Empty DTS stream should be rejected.");

    std::vector<std::byte> valid;
    appendDtsObject(valid, 0x00140008, {std::byte{0x01}});
    auto truncatedHeader = valid;
    truncatedHeader.resize(7);
    require(!es2::DtsObjectStream::parse(truncatedHeader),
            "Truncated DTS root header should be rejected.");

    auto unknownTag = valid;
    writeU32LE(unknownTag, 0, 0x00140001);
    require(!es2::DtsObjectStream::parse(unknownTag),
            "Unsupported DTS root tag should be rejected.");

    auto oversizedBody = valid;
    writeU32LE(oversizedBody, 4, 0xffffffffU);
    require(!es2::DtsObjectStream::parse(oversizedBody),
            "DTS body extending past the stream should be rejected.");

    auto missingAlignment = valid;
    missingAlignment.pop_back();
    require(!es2::DtsObjectStream::parse(missingAlignment),
            "DTS object with a missing alignment byte should be rejected.");

    auto trailingByte = valid;
    appendU8(trailingByte, 0);
    require(!es2::DtsObjectStream::parse(trailingByte),
            "DTS trailing partial header should be rejected.");

    auto nonzeroAlignment = valid;
    nonzeroAlignment.back() = std::byte{1};
    require(static_cast<bool>(es2::DtsObjectStream::parse(nonzeroAlignment)),
            "DTS alignment byte should be consumed without interpreting its value.");

    auto malformedShape = makeEmptyDtsShapeBody();
    malformedShape.push_back(std::byte{0});
    require(!es2::DtsShape::parseBody(malformedShape),
            "DTS shape with trailing bytes should be rejected.");
}

void testModernClockLoop() {
    es2::ModernClockLoop clock(3000, 0);
    auto update = clock.advanceAt(50);
    require(update.stepCount == 0 &&
                std::abs(update.interpolationAlpha - 0.5) < 1e-9,
            "Modern clock did not retain a partial fixed step.");

    update = clock.advanceAt(100);
    require(update.stepCount == 1 && update.interpolationAlpha < 1e-9,
            "Modern clock did not emit a fixed step at its boundary.");

    update = clock.advanceAt(325);
    require(update.stepCount == 2 &&
                std::abs(update.interpolationAlpha - 0.25) < 1e-9,
            "Modern clock did not preserve irregular elapsed time.");

    update = clock.advanceAt(300);
    require(update.stepCount == 0 &&
                std::abs(update.interpolationAlpha - 0.25) < 1e-9,
            "Modern clock mishandled a non-monotonic counter.");

    clock.reset(1000);
    update = clock.advanceAt(4000);
    const auto expectedDropped = 25.0 * clock.fixedDeltaSeconds();
    require(update.stepCount == es2::ModernClockLoop::DefaultMaximumCatchUpSteps &&
                std::abs(update.droppedTimeSeconds - expectedDropped) < 1e-9 &&
                std::abs(update.interpolationAlpha) < 1e-9,
            "Modern clock did not cap catch-up and report discarded time.");
    update = clock.advanceAt(4030);
    require(update.stepCount == 0 &&
                std::abs(update.interpolationAlpha - 0.3) < 1e-9,
            "Modern clock did not preserve the fractional remainder after catch-up.");

    const auto rejected = [](std::uint64_t frequency, double rate, std::uint32_t limit) {
        try {
            static_cast<void>(es2::ModernClockLoop(frequency, 0, rate, limit));
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    require(rejected(0, 30.0, 5),
            "Modern clock accepted a zero counter frequency.");
    require(rejected(3000, 0.0, 5),
            "Modern clock accepted a non-positive simulation rate.");
    require(rejected(3000, 30.0, 0),
            "Modern clock accepted a zero catch-up limit.");
}

void testSimulationCadenceIndependence() {
    const auto runSchedule = [](std::uint32_t renderHz) {
        constexpr std::uint64_t CounterFrequency = 14400;
        es2::ModernClockLoop clock(CounterFrequency, 0);
        es2::ArenaSimulation simulation;
        const auto counterStep = CounterFrequency / renderHz;
        for (std::uint32_t frame = 1; frame <= renderHz / 2; ++frame) {
            const auto update = clock.advanceAt(counterStep * frame);
            for (std::uint32_t step = 0; step < update.stepCount; ++step) {
                simulation.tick({.fire = true}, clock.fixedDeltaSeconds());
            }
        }
        require(clock.totalSteps() == 15,
                "Render cadence changed the fixed-step simulation duration.");
        return simulation.snapshot();
    };

    const auto at60Hz = runSchedule(60);
    const auto at120Hz = runSchedule(120);
    const auto at240Hz = runSchedule(240);
    for (const auto* snapshot : {&at120Hz, &at240Hz}) {
        require(snapshot->player.xMeters == at60Hz.player.xMeters &&
                    snapshot->player.yMeters == at60Hz.player.yMeters &&
                    snapshot->player.headingRadians == at60Hz.player.headingRadians &&
                    snapshot->enemy.xMeters == at60Hz.enemy.xMeters &&
                    snapshot->enemy.yMeters == at60Hz.enemy.yMeters &&
                    snapshot->enemy.headingRadians == at60Hz.enemy.headingRadians &&
                    snapshot->outcome == at60Hz.outcome &&
                    snapshot->projectiles.size() == at60Hz.projectiles.size(),
                "Equivalent elapsed time produced different arena states by render cadence.");
        for (std::size_t index = 0; index < at60Hz.projectiles.size(); ++index) {
            require(snapshot->projectiles[index].xMeters ==
                        at60Hz.projectiles[index].xMeters &&
                        snapshot->projectiles[index].yMeters ==
                        at60Hz.projectiles[index].yMeters,
                    "Equivalent elapsed time produced different projectile states.");
        }
    }
}

void testArenaSimulation() {
    es2::ArenaSimulation simulation;
    const auto initialPlayer = simulation.player();
    constexpr double FixedStepSeconds = 1.0 / 30.0;
    bool rejectedInvalidDelta = false;
    try {
        simulation.tick({}, 0.0);
    } catch (const std::invalid_argument&) {
        rejectedInvalidDelta = true;
    }
    require(rejectedInvalidDelta && simulation.player().xMeters == initialPlayer.xMeters,
            "Arena simulation accepted an invalid delta or changed state on rejection.");

    simulation.tick({.moveForward = true}, FixedStepSeconds);
    require(std::abs(simulation.player().xMeters -
                     (initialPlayer.xMeters + 0.6F)) < 1e-5F &&
                std::abs(simulation.player().yMeters - initialPlayer.yMeters) < 1e-5F,
            "Arena player did not move at its SI-unit speed.");

    simulation.reset();
    simulation.tick({.turnRight = true}, FixedStepSeconds);
    require(std::abs(simulation.player().headingRadians - 0.08F) < 1e-5F,
            "Arena player angular velocity did not use elapsed seconds.");

    simulation.reset();
    simulation.tick({.fire = true}, FixedStepSeconds);
    require(simulation.projectiles().size() == 1,
            "Arena firing did not spawn a projectile.");
    for (int tick = 0; tick < 8; ++tick) {
        simulation.tick({.fire = true}, FixedStepSeconds);
    }
    require(simulation.projectiles().size() == 1,
            "Arena weapon cooldown allowed firing too quickly.");
    simulation.tick({.fire = true}, FixedStepSeconds);
    require(simulation.projectiles().size() == 2,
            "Arena weapon did not fire again after its cooldown.");

    simulation.reset();
    for (int tick = 0; tick < 120 &&
                        simulation.outcome() == es2::ArenaOutcome::InProgress;
         ++tick) {
        simulation.tick({.fire = true}, FixedStepSeconds);
    }
    require(simulation.outcome() == es2::ArenaOutcome::Victory &&
                simulation.enemy().health == 0,
            "Arena player could not defeat the approaching target.");
    const auto victoryHealth = simulation.player().health;
    simulation.tick({.moveForward = true, .fire = true}, FixedStepSeconds);
    require(simulation.player().health == victoryHealth &&
                simulation.outcome() == es2::ArenaOutcome::Victory,
            "Arena simulation continued after victory.");

    simulation.reset();
    for (int tick = 0; tick < 400 &&
                        simulation.outcome() == es2::ArenaOutcome::InProgress;
         ++tick) {
        simulation.tick({}, FixedStepSeconds);
    }
    require(simulation.outcome() == es2::ArenaOutcome::Defeat &&
                simulation.player().health == 0,
            "Arena target did not defeat an idle player.");

    simulation.reset();
    require(simulation.outcome() == es2::ArenaOutcome::InProgress &&
                simulation.player().health == 5 &&
                simulation.enemy().health == 3 &&
                simulation.projectiles().empty(),
            "Arena reset did not restore the initial encounter.");
}

void testArenaInterpolation() {
    constexpr double FixedStepSeconds = 1.0 / 30.0;
    es2::ArenaSimulation simulation;
    simulation.tick({.moveForward = true}, FixedStepSeconds);
    const auto before = simulation.interpolatedState(0.0);
    const auto middle = simulation.interpolatedState(0.5);
    const auto after = simulation.interpolatedState(1.0);
    require(std::abs(before.player.xMeters - 25.0F) < 1e-5F &&
                std::abs(middle.player.xMeters - 25.3F) < 1e-5F &&
                std::abs(after.player.xMeters - simulation.player().xMeters) < 1e-5F,
            "Arena position interpolation failed at its boundaries or midpoint.");

    simulation.reset();
    for (int step = 0; step < 39; ++step) {
        simulation.tick({.turnRight = true}, FixedStepSeconds);
    }
    simulation.tick({.turnRight = true}, FixedStepSeconds);
    const auto wrappedAngle = simulation.interpolatedState(0.5).player.headingRadians;
    require(std::abs(wrappedAngle) > 3.0F,
            "Arena angle interpolation crossed the long path through zero.");

    const auto rejected = [](double alpha) {
        try {
            static_cast<void>(es2::ArenaSimulation{}.interpolatedState(alpha));
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    require(rejected(-0.1) && rejected(1.1) &&
                rejected(std::numeric_limits<double>::quiet_NaN()),
            "Arena interpolation accepted an invalid alpha.");
}

void testGameStateManagerTransitions() {
    es2::GameStateManager manager;
    require(manager.currentState() == es2::GameState::Shell,
            "Game state manager should start in the shell.");
    require(manager.handleCommand(es2::GameCommand::Confirm) ==
                    es2::GameCommandResult::StateChanged &&
                manager.currentState() == es2::GameState::Simulation,
            "Confirm command did not transition from shell to simulation.");
    require(manager.handleCommand(es2::GameCommand::Back) ==
                    es2::GameCommandResult::StateChanged &&
                manager.currentState() == es2::GameState::Shell,
            "Back command did not return simulation to the shell.");
    require(manager.handleCommand(es2::GameCommand::Back) ==
                    es2::GameCommandResult::ExitRequested &&
                manager.currentState() == es2::GameState::Shell,
            "Back command in the shell should request application exit.");
    require(manager.handleCommand(es2::GameCommand::None) ==
                    es2::GameCommandResult::Unhandled &&
                manager.currentState() == es2::GameState::Shell,
            "None command should not change the active state.");
    require(manager.transitionTo(es2::GameState::Simulation) &&
                manager.handleCommand(es2::GameCommand::Confirm) ==
                    es2::GameCommandResult::Unhandled &&
                manager.currentState() == es2::GameState::Simulation,
            "Confirm command in simulation should be unhandled.");
    require(!manager.transitionTo(static_cast<es2::GameState>(-1)) &&
                manager.currentState() == es2::GameState::Simulation,
            "Unknown game state should be rejected without changing state.");
}
} // namespace

int main() {
    try {
        TemporaryDirectory temporaryDirectory;
        testConfigRoundTrip(temporaryDirectory.path());
        testMissingConfigUsesDefaults(temporaryDirectory.path());
        testMalformedConfigIsReported(temporaryDirectory.path());
        testDuplicateConfigEntryIsReported(temporaryDirectory.path());
        testResolveInstallationRoot(temporaryDirectory.path());
        testResolveAssetRootRequiresAPath();
        testResolveDataDirectory(temporaryDirectory.path());
        testRejectInstallationWithoutArchives(temporaryDirectory.path());
        testRejectInstallationWithoutDataDirectory(temporaryDirectory.path());
        testResolveCaseInsensitiveDirectories(temporaryDirectory.path());
        testBinaryReaderBoundsAndEndian();
        testOpenReadAndStreamArchive(temporaryDirectory.path());
        testRejectMalformedVolumeArchives(temporaryDirectory.path());
        testVolumeFileSystemMountAndPrecedence(temporaryDirectory.path());
        testVolumeFileSystemHonorsProgramMask(temporaryDirectory.path());
        testVolumeFileSystemContainsFile(temporaryDirectory.path());
        testVfsLegalGate(temporaryDirectory.path());
        testRuntimeAssetSetup(temporaryDirectory.path());
        testDplPaletteParse(temporaryDirectory.path());
        testPalettedBitmapDecode();
        testDplPaletteRejectsMalformedData();
        testMformsTableParse();
        testDbmBitmapParse(temporaryDirectory.path());
        testDbaBitmapArrayParse();
        testDbmBitmapRejectsMalformedData();
        testDbaBitmapArrayRejectsMalformedData();
        testDtsObjectStreamParse(temporaryDirectory.path());
        testDtsShapeParsesNestedPartsAndGeometry();
        testDtsWireframePreview();
        testDtsAnimationShapeBoundary();
        testDtsOpaqueTransformAndBspRetention();
        testDtsObjectStreamRejectsMalformedData();
        testModernClockLoop();
        testSimulationCadenceIndependence();
        testArenaSimulation();
        testArenaInterpolation();
        testGameStateManagerTransitions();
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << '\n';
        return 1;
    }
    return 0;
}
