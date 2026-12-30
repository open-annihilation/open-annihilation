// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every JPEG in the Kingdoms installation, and the bytes of twenty terrain
// pictures drawn with the Aramon palette plus the progressive build picture
// vermana.jpg. Without the installation the test skips.

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/platform/system.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <span>
#include <fstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace jpeg = oa::formats::jpeg;
namespace sha = oa::base::sha256;

namespace {

constexpr int kPictureCount = 3569;
constexpr char kPalettePath[] = "palettes/aramon.pcx";

struct Pin {
    const char* path{};
    bool quantise{};
    const char* sha256{};
};

// Terrain pictures spread from the smallest files to the largest, plus the
// one progressive build picture. Terrain digests include the Aramon palette.
// The build picture is not quantised. A path kept in more than one archive
// is drawn from each copy and counted once.
constexpr Pin kPins[] = {
    {"terrain/6f0769bd.jpg",
     true,
     "68fba492cb61dff26db86f6908ba69064967cf20dece53866cae8b6d381552c8"},
    {"terrain/00000001.jpg",
     true,
     "45f0d2d29ea0477bbd949592db94caa08066637d783a13be656415e9dcf52609"},
    {"terrain/55cd5d2d.jpg",
     true,
     "bcdc9a36676865f3d1133c5eeea73420b48a63039c471ea40da50b7c8fd49ec1"},
    {"terrain/eb0de93f.jpg",
     true,
     "9e6c79b18abe5c57158b885ea4b736f71019cd2d26ddc3dbb0ccb793c8738c57"},
    {"terrain/fc08bc48.jpg",
     true,
     "79094a65d780b59eeb27960fa489e0cbbe1e702309d44305e5a9aa83e0d318ac"},
    {"terrain/54b49e22.jpg",
     true,
     "bcc007d51263c43be9251ae16ba541295cef0448601866839a92186e0c4684d7"},
    {"terrain/f197117f.jpg",
     true,
     "252026cf40914710cbd8b36eaaf2a7a4d730c5b50781a9fd0d9db0f3c86f5072"},
    {"terrain/a232ea9e.jpg",
     true,
     "537a195c6bbcdd128580ecd4423547fac552a334215e3ac13b36bf3151fb3bb6"},
    {"terrain/b1379ddb.jpg",
     true,
     "a310a48604023c3558a5d32eff65e90d860ddb3a4a9f48c43cb678afb841f41a"},
    {"terrain/5828fcc4.jpg",
     true,
     "ef967d77549af5e43e4e0dd38f9ec238afdcc06038694e6c04e4b3a0579ccd4a"},
    {"terrain/601ed680.jpg",
     true,
     "2d128ef2c8d0c9e68efbb13ab7477fc82508fc487f18f6818106c19f2c437f10"},
    {"terrain/c4dcfc4c.jpg",
     true,
     "0ae4581f045d7130a3d00851d7b1497f76242272e0d9492b5a425f6b156495ee"},
    {"terrain/df03fbc3.jpg",
     true,
     "eec07224c8b7d1bffcabccc539d00d4eaf3c77188b0ceb4155cb309267dba104"},
    {"terrain/786cb018.jpg",
     true,
     "71cb0db10d4d4b820ef82cae6aa508549f7071cee35c30ac4157b7fbbe8cb22f"},
    {"terrain/d12fdd1f.jpg",
     true,
     "949451fbc4dd631f3cd0b3f87f4b9efd94dbe849d8ebef69efb753d0ec7c6a8b"},
    {"terrain/8d6bd7d6.jpg",
     true,
     "afb6ee06fa61abca1a07ba7362ec8b816ccd417cc21947e2aecb67026a25748e"},
    {"terrain/b8de1eb4.jpg",
     true,
     "2186bdf3adf65c3be776d7857a0c7e6afb2590b0621b168e37e50f52662ee02e"},
    {"terrain/aa50d6e8.jpg",
     true,
     "b5efeb78e146436fb1d15626baa70e59568f948f1e23fa18934c30be44926a6c"},
    {"terrain/8e008cd2.jpg",
     true,
     "9727cccfc97d96177d0b4ec88eb96e807babd35b28f7d5b18449db1086bc1356"},
    {"terrain/11e58131.jpg",
     true,
     "fd37fa491b64a7fb97bbc28b9cc86a6b99724eda736f82f28e8228f82a32e7b2"},
    {"anims/buildpic/vermana.jpg",
     false,
     "2f1b3af2d302cefd85cafcbbf470cb63b7bde4888aec899b82e606ea56dd06cd"},
};

char lower_ascii(unsigned char character) {
    if (character >= 'A' && character <= 'Z')
        return static_cast<char>(character - 'A' + 'a');
    return static_cast<char>(character);
}

std::string canonical_path(std::string_view path) {
    std::string text;
    text.reserve(path.size());
    for (unsigned char character : path) {
        if (character == '\\')
            character = '/';
        text.push_back(lower_ascii(character));
    }
    return text;
}

bool is_jpeg_name(std::string_view path) {
    const auto canonical = canonical_path(path);
    return canonical.size() >= 4 && canonical.substr(canonical.size() - 4) == ".jpg";
}

std::string digest_of(const jpeg::Picture& picture) {
    sha::Hasher hasher;
    const uint32_t fields[] = {
        picture.width, picture.height, picture.bytes_per_row, picture.color_components
    };
    for (const uint32_t field : fields) {
        const uint8_t bytes[] = {
            static_cast<uint8_t>(field),
            static_cast<uint8_t>(field >> 8),
            static_cast<uint8_t>(field >> 16),
            static_cast<uint8_t>(field >> 24),
        };
        sha::update(hasher, bytes);
    }
    sha::update(hasher, picture.pixels);
    const auto hex = sha::to_hex(sha::finish(hasher));
    return std::string(hex.data(), hex.size());
}

const Pin* pin_for(std::string_view path) {
    const auto canonical = canonical_path(path);
    for (const auto& pin : kPins)
        if (canonical == pin.path)
            return &pin;
    return nullptr;
}

void check_pin(const Pin& pin, const jpeg::Picture& picture) {
    const auto digest = digest_of(picture);
    if (std::strcmp(pin.sha256, "pending") == 0) {
        std::fprintf(stderr, "pending %s %s\n", pin.path, digest.c_str());
        OA_CHECK(std::strcmp(pin.sha256, "pending") != 0);
        return;
    }
    if (digest != pin.sha256) {
        std::fprintf(
            stderr,
            "%s digest %s, pinned %s (%ux%u row %u components %u)\n",
            pin.path,
            digest.c_str(),
            pin.sha256,
            picture.width,
            picture.height,
            picture.bytes_per_row,
            picture.color_components
        );
        OA_CHECK(digest == pin.sha256);
    }
}

void write_dump(
    const std::filesystem::path& directory, std::string_view path, std::span<const uint8_t> bytes
) {
    if (directory.empty())
        return;
    const auto canonical = canonical_path(path);
    std::string name = canonical;
    for (char& character : name)
        if (character == '/')
            character = '_';
    std::ofstream out(directory / name, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

struct Tally {
    int pictures = 0;
    int refused = 0;
    uint32_t max_width = 0;
    uint32_t max_height = 0;
    int grey = 0;
    std::array<bool, std::size(kPins)> seen{};
    std::unordered_set<std::string> paths;
};

void draw_one(
    Tally& tally,
    std::string_view path,
    std::span<const uint8_t> bytes,
    std::span<const uint8_t> palette,
    const std::filesystem::path& dump
) {
    const auto picture = jpeg::decode(bytes);
    if (picture.error != jpeg::Error::none) {
        if (tally.refused < 20)
            std::fprintf(
                stderr,
                "%.*s: %s\n",
                static_cast<int>(path.size()),
                path.data(),
                jpeg::error_text(picture.error)
            );
        ++tally.refused;
        OA_CHECK(picture.error == jpeg::Error::none);
        return;
    }
    if (tally.paths.insert(canonical_path(path)).second) {
        ++tally.pictures;
        if (picture.picture.width > tally.max_width)
            tally.max_width = picture.picture.width;
        if (picture.picture.height > tally.max_height)
            tally.max_height = picture.picture.height;
        if (picture.picture.color_components == 1)
            ++tally.grey;
    }
    const Pin* pin = pin_for(path);
    if (pin == nullptr)
        return;
    write_dump(dump, path, bytes);
    const auto index = static_cast<std::size_t>(pin - kPins);
    tally.seen[index] = true;
    if (!pin->quantise) {
        check_pin(*pin, picture.picture);
        return;
    }
    const auto quantised = jpeg::decode(bytes, palette);
    if (quantised.error != jpeg::Error::none) {
        std::fprintf(stderr, "%s palette: %s\n", pin->path, jpeg::error_text(quantised.error));
        OA_CHECK(quantised.error == jpeg::Error::none);
        return;
    }
    check_pin(*pin, quantised.picture);
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the Kingdoms JPEG pictures");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    const auto palette_file = store.read_if_present(kPalettePath);
    OA_CHECK(palette_file.has_value());
    if (!palette_file)
        return oa::test::check_exit_status();
    const auto palette_image = oa::decode_pcx(palette_file->bytes);
    OA_CHECK(palette_image.ok());
    OA_CHECK(palette_image.ok() && palette_image.value->palette.has_value());
    if (!palette_image.ok() || !palette_image.value->palette)
        return oa::test::check_exit_status();

    std::array<uint8_t, 768> palette{};
    const auto& source = *palette_image.value->palette;
    for (std::size_t index = 0; index < 256; ++index) {
        palette[index * 3] = source[index * 4];
        palette[index * 3 + 1] = source[index * 4 + 1];
        palette[index * 3 + 2] = source[index * 4 + 2];
    }

    const auto dump_env = oa::platform::environment_value("OA_JPEG_DUMP_DIR");
    const std::filesystem::path dump =
        dump_env ? std::filesystem::path(*dump_env) : std::filesystem::path{};
    if (!dump.empty())
        std::filesystem::create_directories(dump);

    Tally tally;
    const auto mounts = store.mount_paths().size();
    for (std::size_t mount = 0; mount < mounts; ++mount) {
        const auto& archive = store.mounted(mount);
        for (const auto& entry : archive.entries()) {
            if (!is_jpeg_name(entry.path))
                continue;
            const auto bytes = archive.read(entry.path);
            if (!bytes.ok()) {
                std::fprintf(stderr, "unreadable %s\n", entry.path.c_str());
                ++tally.refused;
                OA_CHECK(bytes.ok());
                continue;
            }
            draw_one(tally, entry.path, *bytes.value, palette, dump);
        }
    }

    std::error_code walk_error;
    const auto options = std::filesystem::directory_options::skip_permission_denied;
    for (std::filesystem::recursive_directory_iterator it(folder, options, walk_error), end;
         it != end;
         it.increment(walk_error)) {
        if (walk_error) {
            walk_error.clear();
            continue;
        }
        std::error_code status;
        if (!it->is_regular_file(status) || status)
            continue;
        if (!is_jpeg_name(it->path().string()))
            continue;
        std::ifstream input(it->path(), std::ios::binary);
        std::vector<uint8_t> bytes(
            (std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>()
        );
        if (!input) {
            std::fprintf(stderr, "unreadable %s\n", it->path().string().c_str());
            ++tally.refused;
            OA_CHECK(static_cast<bool>(input));
            continue;
        }
        const auto relative = std::filesystem::relative(it->path(), folder).generic_string();
        draw_one(tally, relative, bytes, palette, dump);
    }

    for (std::size_t index = 0; index < std::size(kPins); ++index) {
        if (!tally.seen[index]) {
            std::fprintf(stderr, "missing %s\n", kPins[index].path);
            OA_CHECK(tally.seen[index]);
        }
    }
    if (tally.pictures != kPictureCount || tally.refused != 0) {
        std::fprintf(
            stderr,
            "drew %d pictures, refused %d, wanted %d; largest %u by %u, grey %d\n",
            tally.pictures,
            tally.refused,
            kPictureCount,
            tally.max_width,
            tally.max_height,
            tally.grey
        );
    }
    OA_CHECK(tally.pictures == kPictureCount);
    OA_CHECK(tally.refused == 0);
    std::printf(
        "drew %d JPEG pictures, largest %u by %u, grey %d\n",
        tally.pictures,
        tally.max_width,
        tally.max_height,
        tally.grey
    );
    return oa::test::check_exit_status();
}
