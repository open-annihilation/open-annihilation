// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// oa-tool pack for a map folder, in-process. Two maps share a feature file,
// one preview is checked as a palette PNG, two packs of the same folder have
// the same bytes, and a duplicate section, a name over 63 bytes, a missing
// --game-dir and an existing output are refused. numplayers sets the player
// count, a missing or malformed value falls back to the start positions, a
// folder's name, description and players replace the computed values, and an
// unknown stem is refused. The source folder and the stand-in game folder are
// left in the working folder.

#include "command.hpp"
#include "pack_map.hpp"

#include "map_packs.hpp"

#include "oa/app/package_install.hpp"
#include "oa/app/package_install/oamap.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/map_fit/map_fit.hpp"
#include "oa/data/map_pack/manifest.hpp"
#include "oa/data/map_pack/map_name.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/png.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/formats/zip/stream.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <fstream>
#include <iterator>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace sha256 = oa::base::sha256;
namespace map_pack = oa::data::map_pack;
namespace map_fit = oa::data::map_fit;
namespace png = oa::formats::png;
namespace tnt = oa::formats::tnt;
namespace zip = oa::formats::zip;

struct Scratch {
    fs::path path;

    Scratch() : path(oa::test::make_scratch_directory("oa-tool-pack-map")) {}

    ~Scratch() {
        std::error_code error;
        fs::remove_all(path, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
};

struct Captured {
    int status = 0;
    std::string out;
    std::string err;
};

struct WorkingFolder {
    fs::path previous;

    explicit WorkingFolder(const fs::path& path) : previous(fs::current_path()) {
        fs::current_path(path);
    }

    ~WorkingFolder() {
        std::error_code error;
        fs::current_path(previous, error);
    }

    WorkingFolder(const WorkingFolder&) = delete;
    WorkingFolder& operator=(const WorkingFolder&) = delete;
};

struct OpenFile {
    std::FILE* stream{};
    oa::platform::Files files{};

    OpenFile() = default;
    OpenFile(const OpenFile&) = delete;
    OpenFile& operator=(const OpenFile&) = delete;

    ~OpenFile() {
        if (stream != nullptr)
            std::fclose(stream);
    }
};

bool contains(std::string_view text, std::string_view part) {
    return text.find(part) != std::string_view::npos;
}

void write_bytes(const fs::path& path, const std::vector<uint8_t>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!bytes.empty())
        out.write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    OA_CHECK(static_cast<bool>(out));
}

void write_text(const fs::path& path, std::string_view text) {
    write_bytes(path, std::vector<uint8_t>(text.begin(), text.end()));
}

std::vector<uint8_t> read_bytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string hash_bytes(const std::vector<uint8_t>& bytes) {
    sha256::Hasher hasher{};
    sha256::update(hasher, std::span<const uint8_t>(bytes.data(), bytes.size()));
    const auto hex = sha256::to_hex(sha256::finish(hasher));
    return {hex.begin(), hex.end()};
}

std::string printed_hash(std::string_view text) {
    const std::size_t at = text.rfind("sha256 ");
    if (at == std::string_view::npos || at + 7 + 64 > text.size())
        return {};
    return std::string{text.substr(at + 7, 64)};
}

Captured run(std::vector<std::string> arguments) {
    std::ostringstream out;
    std::ostringstream err;
    oa::tool::Output output{out, err};
    const int status = oa::tool::run_tool(std::move(arguments), output);
    return {status, out.str(), err.str()};
}

void put32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
    bytes[at + 2] = static_cast<uint8_t>(value >> 16U);
    bytes[at + 3] = static_cast<uint8_t>(value >> 24U);
}

void put16(std::vector<uint8_t>& bytes, std::size_t at, uint16_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
}

/// A small TNT: attribute cells of 10 by 16, so the playable share is the
/// whole minimap and the packed size is 1x1. Feature words are the sentinel.
std::vector<uint8_t> make_tnt(const std::vector<std::string>& features, uint8_t first_pixel) {
    constexpr uint32_t width = 10;
    constexpr uint32_t height = 16;
    constexpr uint32_t tile_count = 1;
    constexpr uint32_t minimap_side = 4;
    const uint32_t tile_map_count = (width / 2) * (height / 2);
    const uint32_t attribute_count = width * height;
    const std::size_t tile_map_at = 64;
    const std::size_t attributes_at = tile_map_at + static_cast<std::size_t>(tile_map_count) * 2;
    const std::size_t tiles_at = attributes_at + static_cast<std::size_t>(attribute_count) * 4;
    const std::size_t features_at =
        tiles_at + static_cast<std::size_t>(tile_count) * tnt::layout::tile_bytes;
    const std::size_t minimap_at =
        features_at + features.size() * tnt::layout::feature_record_bytes;
    std::vector<uint8_t> bytes(
        minimap_at + 8 + static_cast<std::size_t>(minimap_side) * minimap_side
    );
    put32(bytes, 0, static_cast<uint32_t>(tnt::Version::total_annihilation));
    put32(bytes, 4, width);
    put32(bytes, 8, height);
    put32(bytes, 12, static_cast<uint32_t>(tile_map_at));
    put32(bytes, 16, static_cast<uint32_t>(attributes_at));
    put32(bytes, 20, static_cast<uint32_t>(tiles_at));
    put32(bytes, 24, tile_count);
    put32(bytes, 28, static_cast<uint32_t>(features.size()));
    put32(bytes, 32, static_cast<uint32_t>(features_at));
    put32(bytes, 40, static_cast<uint32_t>(minimap_at));
    put32(bytes, 44, 1);
    for (uint32_t index = 0; index < attribute_count; ++index)
        put16(bytes, attributes_at + static_cast<std::size_t>(index) * 4 + 1, 0xffff);
    for (std::size_t index = 0; index < features.size(); ++index) {
        const std::size_t at = features_at + index * tnt::layout::feature_record_bytes + 4;
        const std::string& name = features[index];
        for (std::size_t character = 0; character < name.size(); ++character)
            bytes[at + character] = static_cast<uint8_t>(name[character]);
    }
    put32(bytes, minimap_at, minimap_side);
    put32(bytes, minimap_at + 4, minimap_side);
    for (uint32_t pixel = 0; pixel < minimap_side * minimap_side; ++pixel)
        bytes[minimap_at + 8 + pixel] = static_cast<uint8_t>(first_pixel + pixel);
    return bytes;
}

std::string ota_text(
    std::string_view title,
    std::string_view description,
    int starts,
    std::string_view unit,
    std::string_view numplayers = {}
) {
    std::string text = "[GlobalHeader]\n{\nmissionname=";
    text += title;
    text += ";\nmissiondescription=";
    text += description;
    text += ";\n";
    if (!numplayers.empty()) {
        text += "numplayers=";
        text += numplayers;
        text += ";\n";
    }
    text += "[Schema 0]\n{\nType=Network 1;\n[specials]\n{\n";
    for (int index = 0; index < starts; ++index) {
        text += "[special" + std::to_string(index) + "]{specialwhat=StartPos" +
                std::to_string(index + 1) + ";XPos=1;ZPos=1;}\n";
    }
    text += "}\n";
    if (!unit.empty()) {
        text += "[units]\n{\n[unit0]\n{\nUnitname=";
        text += unit;
        text += ";\n}\n}\n";
    }
    text += "}\n}\n";
    return text;
}

std::string source_manifest() {
    return "oamap: 1\n"
           "id: \"shoals\"\n"
           "name: \"Shoal Pack\"\n"
           "version: \"1.2\"\n"
           "author:\n"
           "  name: \"Ridge\"\n"
           "packaging:\n"
           "  revision: 3\n"
           "  date: \"2026-11-01\"\n"
           "  packager: \"oa-tool 0.8\"\n"
           "requires:\n"
           "  base: \"ta-3.1c\"\n"
           "maps:\n"
           "  - stem: \"ash\"\n"
           "  - stem: \"fen\"\n";
}

bool read_at(void* context, uint64_t offset, std::span<uint8_t> bytes) {
    auto& file = *static_cast<OpenFile*>(context);
    auto* handle = reinterpret_cast<oa::platform::FileHandle*>(file.stream);
    if (file.stream == nullptr ||
        file.files.seek(
            nullptr, handle, static_cast<int64_t>(offset), oa::platform::SeekOrigin::begin
        ) != 0)
        return false;
    std::size_t done = 0;
    while (done < bytes.size()) {
        const std::size_t read =
            std::fread(bytes.data() + done, 1, bytes.size() - done, file.stream);
        if (read == 0)
            return false;
        done += read;
    }
    return true;
}

struct Package {
    std::vector<zip::StreamEntry> entries;
    std::vector<std::vector<uint8_t>> bytes;
};

Package read_package(const fs::path& path) {
    Package package;
    OpenFile file;
    file.stream = oa::platform::open_file(path, "rb");
    OA_CHECK(file.stream != nullptr);
    if (file.stream == nullptr)
        return package;
    file.files = oa::platform::stdio_files();
    auto* handle = reinterpret_cast<oa::platform::FileHandle*>(file.stream);
    OA_CHECK(file.files.seek(nullptr, handle, 0, oa::platform::SeekOrigin::end) == 0);
    const int64_t end = file.files.tell(nullptr, handle);
    OA_CHECK(end >= 0);
    zip::StreamDirectory directory;
    zip::ZipError error{};
    const bool read = zip::read_stream_directory(
        {&file, read_at}, static_cast<uint64_t>(end), {}, directory, error
    );
    OA_CHECK(read);
    if (!read)
        return package;
    package.entries = directory.entries;
    for (const zip::StreamEntry& entry : directory.entries) {
        std::vector<uint8_t> bytes;
        const bool got = zip::read_stream_entry(
            {&file, read_at}, static_cast<uint64_t>(end), entry, entry.bytes, bytes, error
        );
        OA_CHECK(got);
        package.bytes.push_back(std::move(bytes));
    }
    return package;
}

const std::vector<uint8_t>* entry_bytes(const Package& package, std::string_view name) {
    for (std::size_t index = 0; index < package.entries.size(); ++index) {
        if (package.entries[index].name == name)
            return &package.bytes[index];
    }
    return nullptr;
}

void write_palette(const fs::path& game) {
    std::vector<uint8_t> palette(1024);
    for (int index = 0; index < 256; ++index) {
        palette[static_cast<std::size_t>(index) * 4] = static_cast<uint8_t>(index);
        palette[static_cast<std::size_t>(index) * 4 + 1] = static_cast<uint8_t>(255 - index);
        palette[static_cast<std::size_t>(index) * 4 + 2] = 7;
    }
    write_bytes(game / "palettes" / "palette.pal", palette);
}

void write_source(const fs::path& source, const fs::path& game) {
    std::error_code error;
    fs::remove_all(source, error);
    fs::remove_all(game, error);
    write_text(source / "oamap.yaml", source_manifest());
    write_text(source / "maps" / "ash.ota", ota_text("Ash Shore", "A ring of ash.", 2, "scout"));
    std::string fen_description(126, 'a');
    fen_description += "\xE4\xB8\xAD";
    write_text(source / "maps" / "fen.ota", ota_text("Fen Crossing", fen_description, 4, ""));
    const std::vector<uint8_t> ash_tnt = make_tnt({"ash_rock", "game_tree"}, 10);
    const std::vector<uint8_t> fen_tnt = make_tnt({"fen_tree"}, 40);
    const auto ash_parsed = tnt::parse(ash_tnt);
    const auto fen_parsed = tnt::parse(fen_tnt);
    OA_CHECK(ash_parsed.ok());
    OA_CHECK(fen_parsed.ok());
    if (!ash_parsed.ok() && ash_parsed.error)
        std::fprintf(stderr, "ash tnt: %s\n", ash_parsed.error->message.c_str());
    write_bytes(source / "maps" / "ash.tnt", ash_tnt);
    write_bytes(source / "maps" / "fen.tnt", fen_tnt);
    write_text(
        source / "features" / "shore" / "shore.tdf",
        "[ash_rock]\n"
        "{\n"
        "object=wreck;\n"
        "featureburnt=ash_cinder;\n"
        "burnweapon=flare;\n"
        "}\n"
        "[ash_cinder]\n"
        "{\n"
        "filename=cinder;\n"
        "}\n"
        "[fen_tree]\n"
        "{\n"
        "filename=frond;\n"
        "}\n"
    );
    write_text(
        source / "features" / "other" / "idle.tdf",
        "[idle]\n"
        "{\n"
        "filename=unused;\n"
        "}\n"
    );
    write_text(source / "objects3d" / "wreck.3do", "3DO");
    write_text(source / "anims" / "frond.gaf", "GAF");
    write_text(source / "anims" / "unused.gaf", "UNUSED");
    write_text(source / "sounds" / "x.wav", "WAV");
    write_text(source / "units" / "x.fbi", "FBI");
    write_text(source / "weapons" / "flare.tdf", "[flare]\n{\n}\n");
    write_text(source / ".DS_Store", "store");
    write_text(source / "._junk", "apple");
    write_text(source / "__MACOSX" / "foo", "mac");
    write_text(source / ".git" / "config", "git");
    write_text(source / ".backup" / "old", "old");
    write_palette(game);
}

void check_files(const map_pack::MapEntry& map, const std::vector<std::string>& expected) {
    OA_CHECK(map.files == expected);
}

void check_package(const fs::path& path, const std::vector<uint8_t>& source_manifest_bytes) {
    const Package package = read_package(path);
    const char* order[] = {
        "oamap.yaml",
        "anims/frond.gaf",
        "features/shore/shore.tdf",
        "maps/ash.ota",
        "maps/ash.tnt",
        "maps/fen.ota",
        "maps/fen.tnt",
        "objects3d/wreck.3do",
        "previews/ash.png",
        "previews/fen.png",
    };
    OA_CHECK(package.entries.size() == 10);
    if (package.entries.size() == 10) {
        for (std::size_t index = 0; index < 10; ++index)
            OA_CHECK(package.entries[index].name == order[index]);
    }
    OA_CHECK(!package.entries.empty() && package.entries.front().name == "oamap.yaml");
    for (const zip::StreamEntry& entry : package.entries) {
        OA_CHECK(entry.name.rfind("sounds/", 0) != 0);
        OA_CHECK(entry.name.rfind("units/", 0) != 0);
        OA_CHECK(entry.name.rfind("weapons/", 0) != 0);
        OA_CHECK(entry.name.rfind("palettes/", 0) != 0);
        OA_CHECK(!entry.directory);
        const bool stored = entry.name.ends_with(".png");
        OA_CHECK(entry.method == (stored ? zip::Method::stored : zip::Method::deflated));
    }
    const std::vector<uint8_t>* manifest = entry_bytes(package, "oamap.yaml");
    OA_CHECK(manifest != nullptr);
    if (manifest == nullptr)
        return;
    OA_CHECK(*manifest != source_manifest_bytes);
    map_pack::Manifest read;
    std::vector<map_pack::Problem> problems;
    OA_CHECK(map_pack::read_manifest(*manifest, map_pack::ManifestUse::package, read, problems));
    OA_CHECK(problems.empty());
    OA_CHECK(read.id == "shoals");
    OA_CHECK(read.name == "Shoal Pack");
    OA_CHECK(read.author.name == "Ridge");
    OA_CHECK(read.maps.size() == 2);
    if (read.maps.size() != 2)
        return;
    const map_pack::MapEntry& ash = read.maps[0];
    const map_pack::MapEntry& fen = read.maps[1];
    OA_CHECK(ash.stem == "ash");
    OA_CHECK(ash.title == "Ash Shore");
    OA_CHECK(ash.description == "A ring of ash.");
    OA_CHECK(ash.players == 2);
    OA_CHECK(ash.size == "1x1");
    OA_CHECK(ash.preview == "previews/ash.png");
    check_files(
        ash, {"maps/ash.ota", "maps/ash.tnt", "features/shore/shore.tdf", "objects3d/wreck.3do"}
    );
    OA_CHECK(fen.stem == "fen");
    OA_CHECK(fen.title == "Fen Crossing");
    OA_CHECK(fen.description == std::string(126, 'a'));
    OA_CHECK(fen.players == 4);
    OA_CHECK(fen.size == "1x1");
    OA_CHECK(fen.preview == "previews/fen.png");
    check_files(
        fen, {"maps/fen.ota", "maps/fen.tnt", "anims/frond.gaf", "features/shore/shore.tdf"}
    );
    const std::vector<uint8_t>* wreck = entry_bytes(package, "objects3d/wreck.3do");
    const std::vector<uint8_t>* frond = entry_bytes(package, "anims/frond.gaf");
    OA_CHECK(wreck != nullptr && *wreck == std::vector<uint8_t>({'3', 'D', 'O'}));
    OA_CHECK(frond != nullptr && *frond == std::vector<uint8_t>({'G', 'A', 'F'}));

    const std::vector<uint8_t>* preview = entry_bytes(package, "previews/ash.png");
    OA_CHECK(preview != nullptr);
    if (preview == nullptr)
        return;
    png::Info info{};
    png::Messages messages{};
    OA_CHECK(png::read_info(*preview, messages, &info));
    OA_CHECK(info.header.width == 4);
    OA_CHECK(info.header.height == 4);
    OA_CHECK(info.header.bit_depth == 8);
    OA_CHECK(info.header.color_type == png::ColorType::palette);
    OA_CHECK(info.has_palette);
    OA_CHECK(info.palette[10].r == 10 && info.palette[10].g == 245 && info.palette[10].b == 7);
    const std::size_t row = png::row_bytes(info.header, {});
    std::vector<uint8_t> rows(static_cast<std::size_t>(info.header.height) * row);
    OA_CHECK(png::read_image(*preview, info, {}, messages, rows) == png::Progress::end);
    OA_CHECK(!rows.empty() && rows[0] == 10);
}

void check_summary(const std::string& text) {
    OA_CHECK(contains(
        text,
        "ash@shoals: 4 files; needs from the game: anims/cinder.gaf, flare, game_tree, scout\n"
    ));
    OA_CHECK(contains(text, "fen@shoals: 4 files; needs from the game: nothing\n"));
    OA_CHECK(contains(
        text,
        "left out: anims/unused.gaf, features/other/idle.tdf, sounds/x.wav, units/x.fbi, "
        "weapons/flare.tdf\n"
    ));
}

std::string manifest_text(std::string_view id, std::string_view maps) {
    return std::string("oamap: 1\n") + "id: \"" + std::string{id} + "\"\n" +
           "name: \"Shoal Pack\"\n"
           "version: \"1.2\"\n"
           "author:\n"
           "  name: \"Ridge\"\n"
           "packaging:\n"
           "  revision: 1\n"
           "  date: \"2026-11-01\"\n"
           "  packager: \"oa-tool 0.8\"\n"
           "requires:\n"
           "  base: \"ta-3.1c\"\n"
           "maps:\n" +
           std::string{maps};
}

void test_pack_map() {
    const fs::path root = fs::current_path();
    const fs::path source = root / "pack-map-source";
    const fs::path game = root / "pack-map-game";
    const fs::path out_a = root / "pack-map-a.oamap";
    const fs::path out_b = root / "pack-map-b.oamap";
    std::error_code error;
    fs::remove(out_a, error);
    fs::remove(out_b, error);
    write_source(source, game);
    const std::vector<uint8_t> source_manifest_bytes = read_bytes(source / "oamap.yaml");

    std::ostringstream direct_out;
    std::ostringstream direct_err;
    oa::tool::Output direct{direct_out, direct_err};
    int direct_status = 1;
    try {
        direct_status =
            oa::tool::pack_map(oa::tool::PackMapRequest{source, out_a, false, game}, direct);
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "pack_map threw: %s\n", failure.what());
        OA_CHECK(false);
    }
    OA_CHECK(direct_status == oa::tool::exit_done);
    OA_CHECK(direct_err.str().empty());
    check_summary(direct_out.str());

    const Captured second =
        run({"pack", source.string(), "--game-dir", game.string(), "--out", out_b.string()});
    OA_CHECK(second.status == oa::tool::exit_done);
    OA_CHECK(second.err.empty());
    check_summary(second.out);
    const std::vector<uint8_t> bytes_a = read_bytes(out_a);
    const std::vector<uint8_t> bytes_b = read_bytes(out_b);
    OA_CHECK(!bytes_a.empty());
    OA_CHECK(bytes_a == bytes_b);
    const std::string hash = hash_bytes(bytes_a);
    OA_CHECK(hash_bytes(bytes_b) == hash);
    OA_CHECK(printed_hash(direct_out.str()) == hash);
    OA_CHECK(printed_hash(second.out) == hash);
    check_package(out_a, source_manifest_bytes);

    const Captured missing =
        run({"pack", source.string(), "--out", (root / "pack-map-missing.oamap").string()});
    OA_CHECK(missing.status == oa::tool::exit_failed);
    OA_CHECK(contains(missing.err, "palette"));
    OA_CHECK(contains(missing.err, "map packs need the game's palette for previews"));
    OA_CHECK(!fs::exists(root / "pack-map-missing.oamap"));

    Scratch scratch;
    const fs::path existing = scratch.path / "existing.oamap";
    write_text(existing, "original");
    const Captured kept =
        run({"pack", source.string(), "--game-dir", game.string(), "--out", existing.string()});
    OA_CHECK(kept.status == oa::tool::exit_failed);
    OA_CHECK(contains(kept.err, "the output already exists"));
    OA_CHECK(
        read_bytes(existing) == std::vector<uint8_t>({'o', 'r', 'i', 'g', 'i', 'n', 'a', 'l'})
    );
    OA_CHECK(!fs::exists(fs::path(existing.string() + ".part")));

    const fs::path duplicate = scratch.path / "duplicate";
    write_text(duplicate / "oamap.yaml", manifest_text("shoals", "  - stem: \"ash\"\n"));
    write_text(duplicate / "maps" / "ash.ota", "x");
    write_text(duplicate / "maps" / "ash.tnt", "x");
    write_text(duplicate / "features" / "one.tdf", "[shared]\n{\nobject=wreck;\n}\n");
    write_text(duplicate / "features" / "two.tdf", "[shared]\n{\nobject=wreck;\n}\n");
    const Captured twice = run(
        {"pack",
         duplicate.string(),
         "--game-dir",
         game.string(),
         "--out",
         (scratch.path / "dup.oamap").string()}
    );
    OA_CHECK(twice.status == oa::tool::exit_failed);
    OA_CHECK(contains(twice.err, "features/one.tdf"));
    OA_CHECK(contains(twice.err, "features/two.tdf"));
    OA_CHECK(contains(twice.err, "shared"));

    const std::string long_stem(40, 's');
    const std::string long_id = "abcde-fghij-klmno-pqrst";
    const fs::path named = scratch.path / "long-name";
    write_text(named / "oamap.yaml", manifest_text(long_id, "  - stem: \"" + long_stem + "\"\n"));
    const Captured over = run(
        {"pack",
         named.string(),
         "--game-dir",
         game.string(),
         "--out",
         (scratch.path / "long.oamap").string()}
    );
    OA_CHECK(over.status == oa::tool::exit_failed);
    OA_CHECK(contains(over.err, "64 bytes"));
    OA_CHECK(contains(over.err, "63"));

    const fs::path mod = scratch.path / "mod";
    write_text(mod / "oamod.yaml", "oamod: 1\n");
    const Captured wrong_kind = run(
        {"pack",
         mod.string(),
         "--game-dir",
         game.string(),
         "--out",
         (scratch.path / "mod.oamod").string()}
    );
    OA_CHECK(wrong_kind.status == oa::tool::exit_usage);
    OA_CHECK(contains(wrong_kind.err, "game-dir"));
    OA_CHECK(contains(wrong_kind.err, "help pack"));

    {
        WorkingFolder here(scratch.path);
        const Captured named_out = run({"pack", source.string(), "--game-dir", game.string()});
        OA_CHECK(named_out.status == oa::tool::exit_done);
        OA_CHECK(fs::exists(scratch.path / "shoals-1.2-r3.oamap"));
    }

    fs::remove(out_a, error);
    fs::remove(out_b, error);
}

std::string folder_header(std::string_view id, std::string_view maps) {
    std::string text = std::string("oamap: 1\n") + "id: \"" + std::string{id} + "\"\n" +
                       "name: \"Shoal Pack\"\n"
                       "version: \"1.2\"\n"
                       "author:\n"
                       "  name: \"Ridge\"\n"
                       "packaging:\n"
                       "  revision: 1\n"
                       "  date: \"2026-11-01\"\n"
                       "  packager: \"oa-tool 0.8\"\n"
                       "requires:\n"
                       "  base: \"ta-3.1c\"\n";
    text += maps;
    return text;
}

map_pack::Manifest packed_manifest(const fs::path& path) {
    const Package package = read_package(path);
    const std::vector<uint8_t>* manifest = entry_bytes(package, "oamap.yaml");
    OA_CHECK(manifest != nullptr);
    map_pack::Manifest read;
    std::vector<map_pack::Problem> problems;
    if (manifest != nullptr) {
        OA_CHECK(
            map_pack::read_manifest(*manifest, map_pack::ManifestUse::package, read, problems)
        );
    }
    OA_CHECK(problems.empty());
    return read;
}

/// Packs one folder twice and returns the first run. The two packages match.
Captured pack_twice(const fs::path& folder, const fs::path& game, const fs::path& out) {
    const fs::path second = out.parent_path() / (out.stem().string() + "-again.oamap");
    const Captured first =
        run({"pack", folder.string(), "--game-dir", game.string(), "--out", out.string()});
    const Captured again =
        run({"pack", folder.string(), "--game-dir", game.string(), "--out", second.string()});
    OA_CHECK(first.status == oa::tool::exit_done);
    OA_CHECK(again.status == oa::tool::exit_done);
    OA_CHECK(first.err.empty());
    OA_CHECK(again.err.empty());
    const std::vector<uint8_t> bytes = read_bytes(out);
    OA_CHECK(!bytes.empty());
    OA_CHECK(bytes == read_bytes(second));
    return first;
}

void test_players_and_names() {
    Scratch scratch;
    const fs::path game = scratch.path / "game";
    write_palette(game);
    const std::vector<uint8_t> tnt = make_tnt({}, 1);

    const fs::path counted = scratch.path / "counted";
    write_text(counted / "oamap.yaml", folder_header("counted", ""));
    write_text(counted / "maps" / "shore.ota", ota_text("Shew Drop", "A bay.", 10, "", "2, 4"));
    write_bytes(counted / "maps" / "shore.tnt", tnt);
    const Captured counted_run = pack_twice(counted, game, scratch.path / "counted.oamap");
    OA_CHECK(!contains(counted_run.out, "numplayers"));
    const map_pack::Manifest counted_manifest = packed_manifest(scratch.path / "counted.oamap");
    OA_CHECK(counted_manifest.maps.size() == 1);
    if (counted_manifest.maps.size() == 1) {
        OA_CHECK(counted_manifest.maps[0].stem == "shore");
        OA_CHECK(counted_manifest.maps[0].title == "Shew Drop");
        OA_CHECK(counted_manifest.maps[0].players == 4);
        OA_CHECK(counted_manifest.maps[0].size == "1x1");
    }

    const fs::path listed = scratch.path / "listed";
    write_text(listed / "oamap.yaml", folder_header("listed", "maps:\n  - stem: \"shore\"\n"));
    write_text(listed / "maps" / "shore.ota", ota_text("Shew Drop", "A bay.", 10, "", "2, 4"));
    write_bytes(listed / "maps" / "shore.tnt", tnt);
    const Captured listed_run = pack_twice(listed, game, scratch.path / "listed.oamap");
    OA_CHECK(!contains(listed_run.out, "numplayers"));
    const map_pack::Manifest listed_manifest = packed_manifest(scratch.path / "listed.oamap");
    OA_CHECK(listed_manifest.maps.size() == 1);
    if (listed_manifest.maps.size() == 1)
        OA_CHECK(listed_manifest.maps[0].players == 4);

    const auto falls_back = [&](std::string_view numplayers, const fs::path& folder) {
        write_text(folder / "oamap.yaml", folder_header("fallback", ""));
        write_text(
            folder / "maps" / "shore.ota", ota_text("Shew Drop", "A bay.", 4, "", numplayers)
        );
        write_bytes(folder / "maps" / "shore.tnt", tnt);
        const Captured packed = pack_twice(folder, game, fs::path(folder.string() + ".oamap"));
        const std::string line = "shore: numplayers '" + std::string{numplayers} +
                                 "' does not list whole numbers from 2 to 10; using 4 start "
                                 "positions\n";
        OA_CHECK(contains(packed.out, line));
        const map_pack::Manifest manifest = packed_manifest(fs::path(folder.string() + ".oamap"));
        OA_CHECK(manifest.maps.size() == 1);
        if (manifest.maps.size() == 1)
            OA_CHECK(manifest.maps[0].players == 4);
    };
    falls_back("12", scratch.path / "twelve");
    falls_back("nope", scratch.path / "nope");
    falls_back("2, 12", scratch.path / "mixed");

    const fs::path absent = scratch.path / "absent";
    write_text(absent / "oamap.yaml", folder_header("absent", ""));
    write_text(absent / "maps" / "shore.ota", ota_text("Shew Drop", "A bay.", 4, ""));
    write_bytes(absent / "maps" / "shore.tnt", tnt);
    const Captured absent_run = pack_twice(absent, game, scratch.path / "absent.oamap");
    OA_CHECK(!contains(absent_run.out, "numplayers"));
    const map_pack::Manifest absent_manifest = packed_manifest(scratch.path / "absent.oamap");
    OA_CHECK(absent_manifest.maps.size() == 1);
    if (absent_manifest.maps.size() == 1)
        OA_CHECK(absent_manifest.maps[0].players == 4);

    const fs::path wider = scratch.path / "wider";
    write_text(wider / "oamap.yaml", folder_header("wider", ""));
    write_text(wider / "maps" / "wide.ota", ota_text("Wide", "Open.", 2, "", "2, 6"));
    write_bytes(wider / "maps" / "wide.tnt", tnt);
    const Captured wider_run = pack_twice(wider, game, scratch.path / "wider.oamap");
    OA_CHECK(contains(
        wider_run.out,
        "wide: numplayers lists 6 players, more than its 2 start positions; using 6\n"
    ));
    const map_pack::Manifest wider_manifest = packed_manifest(scratch.path / "wider.oamap");
    OA_CHECK(wider_manifest.maps.size() == 1);
    if (wider_manifest.maps.size() == 1)
        OA_CHECK(wider_manifest.maps[0].players == 6);

    const fs::path named = scratch.path / "named";
    write_text(
        named / "oamap.yaml",
        folder_header(
            "named",
            "maps:\n"
            "  - stem: \"ash\"\n"
            "    name: \"Known Shore\"\n"
            "    description: \"Packed by the folder.\"\n"
            "    players: 2\n"
            "    size: \"9x9\"\n"
            "    preview: \"previews/other.png\"\n"
            "    files:\n"
            "      - \"maps/ash.ota\"\n"
            "      - \"maps/ash.tnt\"\n"
            "      - \"anims/frond.gaf\"\n"
        )
    );
    write_text(named / "maps" / "ash.ota", ota_text("Ash Shore", "A ring of ash.", 4, "", "2, 4"));
    write_bytes(named / "maps" / "ash.tnt", tnt);
    write_text(named / "maps" / "fen.ota", ota_text("Fen Crossing", "A fen.", 4, "", "2, 4, 6"));
    write_bytes(named / "maps" / "fen.tnt", tnt);
    const Captured named_run = pack_twice(named, game, scratch.path / "named.oamap");
    OA_CHECK(!contains(named_run.out, "ash: numplayers"));
    OA_CHECK(contains(
        named_run.out, "fen: numplayers lists 6 players, more than its 4 start positions; using 6\n"
    ));
    const map_pack::Manifest named_manifest = packed_manifest(scratch.path / "named.oamap");
    OA_CHECK(named_manifest.maps.size() == 2);
    if (named_manifest.maps.size() == 2) {
        const map_pack::MapEntry& ash = named_manifest.maps[0];
        const map_pack::MapEntry& fen = named_manifest.maps[1];
        OA_CHECK(ash.stem == "ash");
        OA_CHECK(ash.title == "Known Shore");
        OA_CHECK(ash.description == "Packed by the folder.");
        OA_CHECK(ash.players == 2);
        OA_CHECK(ash.size == "1x1");
        OA_CHECK(ash.preview == "previews/ash.png");
        check_files(ash, {"maps/ash.ota", "maps/ash.tnt"});
        OA_CHECK(fen.stem == "fen");
        OA_CHECK(fen.title == "Fen Crossing");
        OA_CHECK(fen.description == "A fen.");
        OA_CHECK(fen.players == 6);
        OA_CHECK(fen.size == "1x1");
        OA_CHECK(fen.preview == "previews/fen.png");
    }

    const fs::path cleared = scratch.path / "cleared";
    write_text(
        cleared / "oamap.yaml",
        folder_header("cleared", "maps:\n  - stem: \"shore\"\n    description: \"\"\n")
    );
    write_text(cleared / "maps" / "shore.ota", ota_text("Shew Drop", "A bay.", 2, "", "2, 4"));
    write_bytes(cleared / "maps" / "shore.tnt", tnt);
    pack_twice(cleared, game, scratch.path / "cleared.oamap");
    const map_pack::Manifest cleared_manifest = packed_manifest(scratch.path / "cleared.oamap");
    OA_CHECK(cleared_manifest.maps.size() == 1);
    if (cleared_manifest.maps.size() == 1) {
        OA_CHECK(cleared_manifest.maps[0].title == "Shew Drop");
        OA_CHECK(cleared_manifest.maps[0].description.empty());
        OA_CHECK(cleared_manifest.maps[0].players == 4);
    }

    const fs::path unknown = scratch.path / "unknown";
    write_text(unknown / "oamap.yaml", folder_header("unknown", "maps:\n  - stem: \"missing\"\n"));
    write_text(unknown / "maps" / "shore.ota", ota_text("Shew Drop", "A bay.", 2, ""));
    write_bytes(unknown / "maps" / "shore.tnt", tnt);
    const Captured refused = run(
        {"pack",
         unknown.string(),
         "--game-dir",
         game.string(),
         "--out",
         (scratch.path / "unknown.oamap").string()}
    );
    OA_CHECK(refused.status == oa::tool::exit_failed);
    OA_CHECK(contains(refused.err, "the map 'missing' has no maps/missing.ota"));
    OA_CHECK(!fs::exists(scratch.path / "unknown.oamap"));
}

/// Names in mixed case, dotfiles, empty files and nested folders keep the rule of what the
/// folder's index leaves out and what is stored.
void test_entry_rules() {
    Scratch scratch;
    const fs::path game = scratch.path / "game";
    write_palette(game);
    const fs::path folder = scratch.path / "entry-rules";
    write_text(folder / "oamap.yaml", folder_header("rules", ""));
    write_text(folder / "Maps" / "Shore.OTA", ota_text("Shew Drop", "A bay.", 2, ""));
    write_bytes(folder / "Maps" / "Shore.TNT", make_tnt({"shore_rock"}, 1));
    write_text(folder / "features" / "rock.tdf", "[shore_rock]\n{\nobject=rock;\n}\n");
    write_text(folder / "objects3d" / "rock.3do", "");
    // Left out wherever they lie.
    write_text(folder / ".Git" / "config", "git");
    write_text(folder / "units" / ".GIT" / "config", "git");
    write_text(folder / "units" / ".OA-Origin.yaml", "origin");
    write_text(folder / "units" / ".dS_sTORE", "finder");
    write_text(folder / "units" / "._Shield.png", "apple");
    // Left out only at the top.
    write_text(folder / "__MacOsX" / "junk", "attr");
    write_text(folder / ".BackUp" / "old.txt", "kept");
    write_text(folder / "units" / "__MACOSX" / "note.txt", "note");
    write_text(folder / "units" / ".backup" / "old.txt", "old");
    // The folder is left out, and what it holds is not.
    write_text(folder / "units" / "._Folder" / "inner.txt", "inner");

    const fs::path out = scratch.path / "entry-rules.oamap";
    const Captured packed = pack_twice(folder, game, out);
    // The files the index holds and no map needs.
    OA_CHECK(contains(
        packed.out,
        "left out: units/._Folder/inner.txt, units/.backup/old.txt, units/__MACOSX/note.txt\n"
    ));
    const Package package = read_package(out);
    bool empty_seen = false;
    for (const zip::StreamEntry& entry : package.entries) {
        const bool empty = entry.name == "objects3d/rock.3do";
        empty_seen = empty_seen || empty;
        const bool stored = empty || entry.name.ends_with(".png");
        OA_CHECK(entry.method == (stored ? zip::Method::stored : zip::Method::deflated));
    }
    OA_CHECK(empty_seen);
    OA_CHECK(package.entries.size() == 6);
}

/// Packs a map when the palette is inside the revision archive, not a loose file.
void test_palette_inside_archive() {
    const fs::path root = fs::current_path();
    const fs::path source = root / "pack-map-archived-source";
    const fs::path game = root / "pack-map-archived-game";
    const fs::path out = root / "pack-map-archived.oamap";
    std::error_code error;
    fs::remove(out, error);
    write_source(source, game);
    fs::remove_all(game / "palettes", error);
    std::vector<uint8_t> palette(1024);
    for (int index = 0; index < 256; ++index) {
        palette[static_cast<std::size_t>(index) * 4] = static_cast<uint8_t>(index);
        palette[static_cast<std::size_t>(index) * 4 + 1] = static_cast<uint8_t>(255 - index);
        palette[static_cast<std::size_t>(index) * 4 + 2] = 7;
    }
    const std::vector<oa::HpiWriteFile> files{{"palettes/palette.pal", palette, 0}};
    write_bytes(game / "rev31.GP3", oa::write_hpi(files));
    OA_CHECK(!fs::exists(game / "palettes" / "palette.pal"));

    std::ostringstream direct_out;
    std::ostringstream direct_err;
    oa::tool::Output direct{direct_out, direct_err};
    const int status =
        oa::tool::pack_map(oa::tool::PackMapRequest{source, out, false, game}, direct);
    OA_CHECK(status == oa::tool::exit_done);
    OA_CHECK(direct_err.str().empty());
    OA_CHECK(fs::file_size(out) > 0);
}

/// A 1 by 1 indexed PCX whose palette a preview can use.
///
/// @return the file
std::vector<uint8_t> make_pcx() {
    std::vector<uint8_t> bytes(128 + 1 + 1 + 768);
    bytes[0] = 0x0A;
    bytes[1] = 5;
    bytes[2] = 1;
    bytes[3] = 8;
    bytes[65] = 1;
    bytes[66] = 1;
    bytes[128] = 1;
    bytes[129] = 0x0C;
    bytes[129 + 1 + 3] = 40;
    bytes[129 + 1 + 4] = 80;
    bytes[129 + 1 + 5] = 120;
    return bytes;
}

/// A 32 by 32 Kingdoms terrain file with a small minimap and texture id 7.
///
/// @return the file
std::vector<uint8_t> make_kingdoms_tnt() {
    constexpr uint32_t width = 32;
    constexpr uint32_t height = 32;
    constexpr uint32_t cells = width * height;
    constexpr uint32_t graphics = (width / 2) * (height / 2);
    constexpr uint32_t minimap_side = 8;
    const std::size_t header = tnt::layout::kingdoms_header_bytes;
    const std::size_t heights = header;
    const std::size_t grid = heights + cells;
    const std::size_t names = grid + static_cast<std::size_t>(cells) * sizeof(uint16_t);
    const std::size_t textures = names + tnt::layout::feature_record_bytes;
    const std::size_t columns = textures + static_cast<std::size_t>(graphics) * sizeof(uint32_t);
    const std::size_t rows = columns + graphics;
    const std::size_t minimap = rows + graphics;
    std::vector<uint8_t> bytes(minimap + 8 + static_cast<std::size_t>(minimap_side) * minimap_side);
    put32(bytes, 0, static_cast<uint32_t>(tnt::Version::kingdoms));
    put32(bytes, 4, width);
    put32(bytes, 8, height);
    put32(bytes, 16, static_cast<uint32_t>(heights));
    put32(bytes, 20, static_cast<uint32_t>(grid));
    put32(bytes, 24, static_cast<uint32_t>(names));
    put32(bytes, 28, 1);
    put32(bytes, 32, static_cast<uint32_t>(textures));
    put32(bytes, 36, static_cast<uint32_t>(columns));
    put32(bytes, 40, static_cast<uint32_t>(rows));
    put32(bytes, 44, static_cast<uint32_t>(minimap));
    const char name[] = "Rock";
    for (std::size_t index = 0; name[index] != '\0'; ++index)
        bytes[names + 4 + index] = static_cast<uint8_t>(name[index]);
    for (uint32_t index = 0; index < graphics; ++index)
        put32(bytes, textures + static_cast<std::size_t>(index) * 4, 7);
    put32(bytes, minimap, minimap_side);
    put32(bytes, minimap + 4, minimap_side);
    return bytes;
}

/// A scenario file that places one unit.
///
/// @param type the unit type
/// @return the file
std::vector<uint8_t> make_scenario(std::string_view type) {
    std::vector<uint8_t> bytes(12 + 0x238);
    put32(bytes, 0, 0x3f800000U);
    put32(bytes, 8, 1);
    for (std::size_t index = 0; index < type.size(); ++index)
        bytes[12 + index] = static_cast<uint8_t>(type[index]);
    return bytes;
}

/// The OTA of a two-player Kingdoms map named Gate, kingdom Taros.
///
/// @return the text
std::string kingdoms_ota() {
    return "[GlobalHeader]{\n"
           "kingdom=Taros;\n"
           "missionname=Gate;\n"
           "missiondescription=A gate.;\n"
           "numplayers=2;\n"
           "hasscenario=1;\n"
           "[Map Data]{\n"
           "[specials]{\n"
           "[special0]{specialwhat=StartPos1;XPos=1;ZPos=1;}\n"
           "[special1]{specialwhat=StartPos2;XPos=2;ZPos=2;}\n"
           "}\n"
           "[units]{[unit0]{unitname=FOOT;XPos=1;ZPos=1;}}\n"
           "}\n"
           "}\n";
}

/// Packs a made-up Kingdoms map: scenario, description, override, one terrain
/// picture and a preview drawn from the kingdom's palette.
void test_kingdoms_pack() {
    const fs::path root = fs::current_path();
    const fs::path source = root / "pack-map-kingdoms-source";
    const fs::path game = root / "pack-map-kingdoms-game";
    const fs::path out = root / "pack-map-kingdoms.oamap";
    std::error_code error;
    fs::remove_all(source, error);
    fs::remove_all(game, error);
    fs::remove(out, error);
    write_text(
        source / "oamap.yaml",
        "oamap: 1\n"
        "id: \"shores\"\n"
        "name: \"Shores\"\n"
        "version: \"1\"\n"
        "author:\n"
        "  name: \"Core Prime\"\n"
        "packaging:\n"
        "  revision: 1\n"
        "  date: \"2026-11-01\"\n"
        "  packager: \"oa-tool 0.8\"\n"
        "maps:\n"
        "  - stem: \"gate\"\n"
    );
    write_text(source / "maps" / "gate.ota", kingdoms_ota());
    write_bytes(source / "maps" / "gate.tnt", make_kingdoms_tnt());
    write_bytes(source / "maps" / "gate.crt", make_scenario("ARCHER"));
    write_text(source / "maps" / "gate.txt", "A gate.\n");
    write_text(source / "maps" / "gate.tdf", "[gate marker]\n{\n}\n");
    write_bytes(source / "terrain" / "00000007.jpg", {0xFF, 0xD8, 0xFF});
    write_bytes(game / "palettes" / "Taros.pcx", make_pcx());

    std::ostringstream direct_out;
    std::ostringstream direct_err;
    oa::tool::Output direct{direct_out, direct_err};
    const int status =
        oa::tool::pack_map(oa::tool::PackMapRequest{source, out, false, game}, direct);
    if (status != oa::tool::exit_done)
        std::fprintf(stderr, "kingdoms pack: %s\n", direct_err.str().c_str());
    OA_CHECK(status == oa::tool::exit_done);
    OA_CHECK(direct_err.str().empty());
    const Package package = read_package(out);
    const std::vector<uint8_t>* manifest = entry_bytes(package, "oamap.yaml");
    OA_CHECK(manifest != nullptr);
    if (manifest == nullptr)
        return;
    map_pack::Manifest read;
    std::vector<map_pack::Problem> problems;
    OA_CHECK(map_pack::read_manifest(*manifest, map_pack::ManifestUse::package, read, problems));
    OA_CHECK(read.supported_games == std::vector<std::string>{"kingdoms"});
    OA_CHECK(read.requires_base.empty());
    OA_CHECK(read.maps.size() == 1);
    if (read.maps.size() != 1)
        return;
    const map_pack::MapEntry& map = read.maps[0];
    OA_CHECK(map.players == 2);
    OA_CHECK(map.size == "1x1");
    OA_CHECK(map.preview == "previews/gate.png");
    OA_CHECK(entry_bytes(package, "maps/gate.crt") != nullptr);
    OA_CHECK(entry_bytes(package, "maps/gate.txt") != nullptr);
    OA_CHECK(entry_bytes(package, "maps/gate.tdf") != nullptr);
    OA_CHECK(entry_bytes(package, "terrain/00000007.jpg") != nullptr);
    const std::vector<uint8_t>* preview = entry_bytes(package, map.preview);
    OA_CHECK(preview != nullptr);
    if (preview != nullptr) {
        png::Info info{};
        png::Messages messages{};
        OA_CHECK(png::read_info(*preview, messages, &info));
        OA_CHECK(info.header.color_type == png::ColorType::palette);
    }
    const auto opened = oa::app::package_install::open_package(out);
    if (!opened.package)
        std::fprintf(stderr, "kingdoms install: %s\n", opened.problem.detail.c_str());
    OA_CHECK(opened.package.has_value());

    const std::string kept{oa::platform::kingdoms().profile_id};
    write_text(
        source / "oamap.yaml",
        "oamap: 1\n"
        "id: \"shores\"\n"
        "name: \"Shores\"\n"
        "version: \"1\"\n"
        "requires:\n"
        "  base: \"" +
            kept +
            "\"\n"
            "author:\n"
            "  name: \"Core Prime\"\n"
            "packaging:\n"
            "  revision: 1\n"
            "  date: \"2026-11-01\"\n"
            "  packager: \"oa-tool 0.8\"\n"
            "maps:\n"
            "  - stem: \"gate\"\n"
    );
    const fs::path kept_out = root / "pack-map-kingdoms-kept.oamap";
    fs::remove(kept_out, error);
    std::ostringstream kept_stream;
    std::ostringstream kept_err;
    oa::tool::Output kept_output{kept_stream, kept_err};
    const int kept_status =
        oa::tool::pack_map(oa::tool::PackMapRequest{source, kept_out, false, game}, kept_output);
    if (kept_status != oa::tool::exit_done)
        std::fprintf(stderr, "kept base: %s\n", kept_err.str().c_str());
    OA_CHECK(kept_status == oa::tool::exit_done);
    const Package kept_package = read_package(kept_out);
    const std::vector<uint8_t>* kept_manifest = entry_bytes(kept_package, "oamap.yaml");
    OA_CHECK(kept_manifest != nullptr);
    if (kept_manifest != nullptr) {
        map_pack::Manifest kept_read;
        std::vector<map_pack::Problem> kept_problems;
        OA_CHECK(
            map_pack::read_manifest(
                *kept_manifest, map_pack::ManifestUse::package, kept_read, kept_problems
            )
        );
        OA_CHECK(kept_read.supported_games == std::vector<std::string>{"kingdoms"});
        OA_CHECK(kept_read.requires_base == kept);
    }

    write_text(
        source / "oamap.yaml",
        "oamap: 1\n"
        "id: \"shores\"\n"
        "name: \"Shores\"\n"
        "version: \"1\"\n"
        "supportedGames: [\"totala-demo\"]\n"
        "author:\n"
        "  name: \"Core Prime\"\n"
        "packaging:\n"
        "  revision: 1\n"
        "  date: \"2026-11-01\"\n"
        "  packager: \"oa-tool 0.8\"\n"
        "maps:\n"
        "  - stem: \"gate\"\n"
    );
    const fs::path refused_path = root / "pack-map-kingdoms-refused.oamap";
    fs::remove(refused_path, error);
    bool refused = false;
    std::string refused_text;
    try {
        std::ostringstream refused_out;
        std::ostringstream refused_err;
        oa::tool::Output refused_output{refused_out, refused_err};
        const int refused_status = oa::tool::pack_map(
            oa::tool::PackMapRequest{source, refused_path, true, game}, refused_output
        );
        refused = refused_status == oa::tool::exit_failed;
        refused_text = refused_err.str();
    } catch (const oa::tool::Failure& failure) {
        refused = true;
        refused_text = failure.what();
    }
    OA_CHECK(refused);
    OA_CHECK(contains(refused_text, "another game"));

    write_text(
        source / "oamap.yaml",
        "oamap: 1\n"
        "id: \"shores\"\n"
        "name: \"Shores\"\n"
        "version: \"1\"\n"
        "supportedGames: [\"totala\"]\n"
        "author:\n"
        "  name: \"Core Prime\"\n"
        "packaging:\n"
        "  revision: 1\n"
        "  date: \"2026-11-01\"\n"
        "  packager: \"oa-tool 0.8\"\n"
        "maps:\n"
        "  - stem: \"gate\"\n"
    );
    const fs::path named_totala = root / "pack-map-kingdoms-totala.oamap";
    fs::remove(named_totala, error);
    bool named_refused = false;
    std::string named_text;
    try {
        std::ostringstream named_out;
        std::ostringstream named_err;
        oa::tool::Output named_output{named_out, named_err};
        const int named_status = oa::tool::pack_map(
            oa::tool::PackMapRequest{source, named_totala, true, game}, named_output
        );
        named_refused = named_status == oa::tool::exit_failed;
        named_text = named_err.str();
    } catch (const oa::tool::Failure& failure) {
        named_refused = true;
        named_text = failure.what();
    }
    OA_CHECK(named_refused);
    OA_CHECK(contains(named_text, "another game"));
    OA_CHECK(!fs::exists(named_totala));
}

/// The Kingdoms store a fit hook checks, and how many times it was called.
struct KingdomsFitState {
    oa::AssetStore* store{};
    int calls{};
};

/// Fits one staged map against the Kingdoms store.
///
/// @param context a KingdomsFitState
/// @param staged the unpacked pack
/// @param map the map
/// @param id the pack's id
/// @return the fit
map_fit::Fit fit_against_kingdoms(
    void* context,
    const fs::path& staged,
    const map_pack::MapEntry& map,
    std::string_view id,
    std::span<const std::string>,
    std::span<const std::string>
) {
    auto* state = static_cast<KingdomsFitState*>(context);
    ++state->calls;
    const oa::data::defs::DataLayout layout{};
    const map_fit::GameNames names = map_fit::collect_game_names(*state->store, layout);
    const std::unique_ptr<map_fit::MapFiles> files = map_fit::folder_map_files(staged, map, id);
    if (!files) {
        map_fit::Fit missing;
        missing.failures.push_back(
            {map_fit::Rule::complete, std::string(id), "the map's files cannot be read"}
        );
        return missing;
    }
    return map_fit::check_map(
        *state->store, names, *files, map, id, layout, map_fit::TerrainVersions::kingdoms
    );
}

/// One map from an installed Kingdoms map package: it packs, the installer
/// accepts it, its preview is in the package, and it fits that game.
void installed_kingdoms_pack() {
    const fs::path folder = oa::test::require_kingdoms_game_directory("a Kingdoms map pack");
    const std::vector<fs::path> packages = oa::kingdoms_map_packages(folder);
    OA_CHECK(!packages.empty());
    if (packages.empty())
        return;

    auto lower_copy = [](std::string_view text) {
        std::string out(text);
        for (char& character : out) {
            const auto byte = static_cast<unsigned char>(character);
            if (byte >= 'A' && byte <= 'Z')
                character = static_cast<char>(byte - 'A' + 'a');
        }
        return out;
    };
    auto word_at = [](const std::vector<uint8_t>& bytes, std::size_t at) {
        return static_cast<uint32_t>(bytes[at]) | (static_cast<uint32_t>(bytes[at + 1]) << 8U) |
               (static_cast<uint32_t>(bytes[at + 2]) << 16U) |
               (static_cast<uint32_t>(bytes[at + 3]) << 24U);
    };

    struct Chosen {
        std::string stem;
        bool scenario{false};
        std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    };

    std::optional<Chosen> preferred;
    std::optional<Chosen> fallback;
    for (const fs::path& package : packages) {
        auto opened = oa::open_hpi_file(package);
        if (!opened.ok() || !opened.value)
            continue;
        const oa::HpiArchive& archive = *opened.value;
        std::string stem;
        for (const auto& entry : archive.entries()) {
            const std::string path = lower_copy(entry.path);
            if (!path.starts_with("kmap/") || path.find('/', 5) != std::string::npos)
                continue;
            if (!path.ends_with(".ota"))
                continue;
            const auto slash = entry.path.find_last_of("/\\");
            const std::string file =
                slash == std::string::npos ? entry.path : entry.path.substr(slash + 1);
            if (file.size() <= 4)
                continue;
            stem = file.substr(0, file.size() - 4);
            break;
        }
        if (stem.empty() || !map_pack::valid_stem(stem))
            continue;
        auto read_named = [&](std::string_view extension) -> std::optional<std::vector<uint8_t>> {
            const std::string want = lower_copy("kmap/" + stem + std::string(extension));
            for (const auto& entry : archive.entries()) {
                if (lower_copy(entry.path) != want)
                    continue;
                auto bytes = archive.read(entry.path);
                if (!bytes.ok() || !bytes.value)
                    return std::nullopt;
                return *bytes.value;
            }
            return std::nullopt;
        };
        auto ota = read_named(".ota");
        auto tnt = read_named(".tnt");
        if (!ota || !tnt || tnt->size() < tnt::layout::kingdoms_header_bytes)
            continue;
        if (word_at(*tnt, 0) != static_cast<uint32_t>(tnt::Version::kingdoms))
            continue;
        const uint32_t width = word_at(*tnt, 4);
        const uint32_t height = word_at(*tnt, 8);
        if (width < 32 || width > 256 || height < 32 || height > 256)
            continue;
        Chosen chosen;
        chosen.stem = stem;
        chosen.files.push_back({"maps/" + stem + ".ota", std::move(*ota)});
        chosen.files.push_back({"maps/" + stem + ".tnt", std::move(*tnt)});
        if (auto scenario = read_named(".crt")) {
            chosen.scenario = true;
            chosen.files.push_back({"maps/" + stem + ".crt", std::move(*scenario)});
        }
        if (auto text = read_named(".txt"))
            chosen.files.push_back({"maps/" + stem + ".txt", std::move(*text)});
        if (auto definitions = read_named(".tdf"))
            chosen.files.push_back({"maps/" + stem + ".tdf", std::move(*definitions)});
        const std::string folded_name = lower_copy(oa::platform::path_to_utf8(package.filename()));
        if (folded_name.find("alchemist") != std::string::npos ||
            lower_copy(stem).find("alchemist") != std::string::npos) {
            preferred = std::move(chosen);
            break;
        }
        if (!fallback)
            fallback = std::move(chosen);
    }
    if (!preferred)
        preferred = std::move(fallback);
    OA_CHECK(preferred.has_value());
    if (!preferred)
        return;

    const fs::path root = fs::current_path();
    const fs::path source = root / "pack-map-installed-source";
    const fs::path out = root / "pack-map-installed.oamap";
    std::error_code error;
    fs::remove_all(source, error);
    fs::remove(out, error);
    std::string yaml = "oamap: 1\n"
                       "id: \"shores\"\n"
                       "name: \"Shores\"\n"
                       "version: \"1\"\n"
                       "author:\n"
                       "  name: \"Core Prime\"\n"
                       "packaging:\n"
                       "  revision: 1\n"
                       "  date: \"2026-11-01\"\n"
                       "  packager: \"oa-tool 0.8\"\n"
                       "maps:\n"
                       "  - stem: \"" +
                       preferred->stem + "\"\n";
    write_text(source / "oamap.yaml", yaml);
    for (const auto& [path, bytes] : preferred->files)
        write_bytes(source / path, bytes);

    std::ostringstream direct_out;
    std::ostringstream direct_err;
    oa::tool::Output direct{direct_out, direct_err};
    const int status =
        oa::tool::pack_map(oa::tool::PackMapRequest{source, out, false, folder}, direct);
    if (status != oa::tool::exit_done)
        std::fprintf(stderr, "installed kingdoms pack: %s\n", direct_err.str().c_str());
    OA_CHECK(status == oa::tool::exit_done);
    if (status != oa::tool::exit_done)
        return;
    const Package package = read_package(out);
    const std::vector<uint8_t>* manifest = entry_bytes(package, "oamap.yaml");
    OA_CHECK(manifest != nullptr);
    if (manifest == nullptr)
        return;
    map_pack::Manifest read;
    std::vector<map_pack::Problem> problems;
    OA_CHECK(map_pack::read_manifest(*manifest, map_pack::ManifestUse::package, read, problems));
    OA_CHECK(read.supported_games == std::vector<std::string>{"kingdoms"});
    OA_CHECK(read.requires_base.empty());
    OA_CHECK(read.maps.size() == 1);
    if (read.maps.size() != 1)
        return;
    OA_CHECK(!read.maps[0].preview.empty());
    OA_CHECK(entry_bytes(package, read.maps[0].preview) != nullptr);
    if (preferred->scenario)
        OA_CHECK(entry_bytes(package, "maps/" + preferred->stem + ".crt") != nullptr);
    const auto opened = oa::app::package_install::open_package(out);
    if (!opened.package)
        std::fprintf(stderr, "installed kingdoms open: %s\n", opened.problem.detail.c_str());
    OA_CHECK(opened.package.has_value());
    if (!opened.package)
        return;
    const oa::app::package_install::PackageKind* kind = opened.package->kind;
    OA_CHECK(kind != nullptr && kind->check_staged != nullptr);
    if (kind == nullptr || kind->check_staged == nullptr)
        return;

    const fs::path maps = root / "pack-map-installed-maps";
    fs::remove_all(maps, error);
    oa::app::package_install::Problem problem{};
    oa::app::package_install::Unpacking unpacking;
    oa::app::package_install::Origin origin{};
    origin.installed = "2000-01-01";
    OA_CHECK(unpacking.start(*opened.package, maps, read.id, {}, origin, problem));
    auto step = oa::formats::zip::StreamStep::more;
    while (step == oa::formats::zip::StreamStep::more)
        step = unpacking.step(uint64_t{1} << 20, problem);
    if (step != oa::formats::zip::StreamStep::done)
        std::fprintf(stderr, "unpack: %s\n", problem.detail.c_str());
    OA_CHECK(step == oa::formats::zip::StreamStep::done);

    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    KingdomsFitState state{&store, 0};
    oa::app::package_install::oamap::FitHooks hooks{};
    hooks.context = &state;
    hooks.check_base_fit = &fit_against_kingdoms;
    oa::app::package_install::PackageOptions options{};
    options.context = &hooks;
    OA_CHECK(kind->check_staged(unpacking.staging(), *opened.package, options, problem));
    // While the game in play is Total Annihilation the installer does not fit
    // a Kingdoms pack. The same hook, asked over the Kingdoms store, does.
    OA_CHECK(state.calls == 0);
    // The application's own fit, over the Kingdoms install, not a hook that
    // names the versions itself. The same call told the pack is Total
    // Annihilation refuses the terrain version.
    const map_fit::Fit fit = oa::app::check_base_game_fit(
        folder, unpacking.staging(), read.maps[0], read.id, read.supported_games
    );
    for (const map_fit::Failure& failure : fit.failures)
        std::fprintf(stderr, "%s\n", map_fit::describe(failure).c_str());
    OA_CHECK(fit.failures.empty());
    const std::vector<std::string> as_totala{std::string(oa::platform::total_annihilation().id)};
    const map_fit::Fit refused =
        oa::app::check_base_game_fit(folder, unpacking.staging(), read.maps[0], read.id, as_totala);
    bool version = false;
    for (const map_fit::Failure& failure : refused.failures) {
        if (failure.detail.find("unsupported TNT version") != std::string::npos)
            version = true;
    }
    if (!version) {
        for (const map_fit::Failure& failure : refused.failures)
            std::fprintf(stderr, "as totala: %s\n", map_fit::describe(failure).c_str());
    }
    OA_CHECK(version);
    unpacking.cancel();
}

/// The manifest of a made-up campaign folder, whose missions the packer finds.
///
/// @param game the base game's id
/// @return the text
std::string campaign_manifest(std::string_view game) {
    return "oamap: 1\nid: \"lost\"\nname: \"Lost\"\nversion: \"1\"\nsupportedGames: [\"" +
           std::string(game) +
           "\"]\nauthor: {name: \"Core Prime\"}\n"
           "packaging: {revision: 1, date: \"2026-12-31\", packager: \"oa-tool 0.9\"}\n"
           "campaign:\n  title: \"The Lost\"\n  closing: \"Found.\"\n";
}

/// Packs a campaign folder and reads the manifest back.
///
/// @param source the folder
/// @param game the game's folder
/// @param out the package
/// @param[out] package the package
/// @return the manifest; one without a campaign when anything failed
map_pack::Manifest pack_campaign_folder(
    const fs::path& source, const fs::path& game, const fs::path& out, Package& package
) {
    std::error_code error;
    fs::remove(out, error);
    std::ostringstream text;
    std::ostringstream faults;
    oa::tool::Output output{text, faults};
    map_pack::Manifest read;
    const int status =
        oa::tool::pack_map(oa::tool::PackMapRequest{source, out, false, game}, output);
    OA_CHECK(status == oa::tool::exit_done);
    if (status != oa::tool::exit_done) {
        std::fprintf(stderr, "campaign pack: %s\n", faults.str().c_str());
        return read;
    }
    package = read_package(out);
    std::vector<map_pack::Problem> problems;
    const std::vector<uint8_t>* manifest = entry_bytes(package, "oamap.yaml");
    OA_CHECK(manifest != nullptr);
    if (manifest != nullptr)
        OA_CHECK(
            map_pack::read_manifest(*manifest, map_pack::ManifestUse::package, read, problems)
        );
    return read;
}

/// Packs a made-up campaign for each game from its campaign table.
void test_campaign_packs() {
    const fs::path root = fs::current_path();
    const fs::path game = root / "pack-campaign-game";
    std::error_code error;
    fs::remove_all(game, error);
    write_bytes(game / "palettes" / "Taros.pcx", make_pcx());
    write_palette(game);

    const fs::path kingdoms = root / "pack-campaign-kingdoms";
    fs::remove_all(kingdoms, error);
    write_text(kingdoms / "oamap.yaml", campaign_manifest("kingdoms"));
    write_text(
        kingdoms / "camps" / "lost.tdf",
        "[HEADER]{campaignside=Taros;}\n"
        "[MISSION0]{missionfile=Gate.ota;missionname=The Gate;}\n"
        "[MISSION1]{missionfile=Cave.ota;missionname=The Cave;}\n"
    );
    // The missions have a script of their own in place of a map's scenario.
    constexpr std::string_view scenario = "hasscenario=1;\n";
    std::string ota = kingdoms_ota();
    ota.erase(ota.find(scenario), scenario.size());
    for (const std::string stem : {"Gate", "Cave"}) {
        write_text(kingdoms / "missions" / (stem + ".ota"), ota);
        write_bytes(kingdoms / "missions" / (stem + ".tnt"), make_kingdoms_tnt());
    }
    write_text(kingdoms / "missions" / "Gate.txt", "Hold the gate.\n");
    write_bytes(kingdoms / "missions" / "Gate.cob", {1, 2, 3, 4});
    write_bytes(kingdoms / "movies" / "postCave.bik", {1});
    write_bytes(kingdoms / "sounds" / "wail.wav", {1});
    Package package;
    map_pack::Manifest read =
        pack_campaign_folder(kingdoms, game, root / "pack-campaign-kingdoms.oamap", package);
    OA_CHECK(read.campaign && read.campaign->missions.size() == 2);
    if (read.campaign && read.campaign->missions.size() == 2) {
        const map_pack::Mission& gate = read.campaign->missions[0];
        OA_CHECK(gate.stem == "Gate" && gate.title == "The Gate");
        OA_CHECK(gate.briefing == "missions/Gate.txt");
        OA_CHECK(!gate.side.empty());
        OA_CHECK(entry_bytes(package, "missions/Gate.cob") != nullptr);
        OA_CHECK(entry_bytes(package, "movies/postCave.bik") != nullptr);
        OA_CHECK(entry_bytes(package, "sounds/wail.wav") != nullptr);
        OA_CHECK(entry_bytes(package, read.campaign->picture) != nullptr);
        OA_CHECK(read.campaign->closing == "Found.");
        OA_CHECK(entry_bytes(package, "camps/lost.tdf") == nullptr);
    }

    const fs::path totala = root / "pack-campaign-totala";
    fs::remove_all(totala, error);
    write_text(totala / "oamap.yaml", campaign_manifest("totala"));
    write_text(
        totala / "camps" / "lost.tdf",
        "[HEADER]{campaignside=ARM;}\n[MISSION0]{missionfile=ash.ota;missionname=Ash;}\n"
    );
    write_text(
        totala / "maps" / "ash.ota",
        "[GlobalHeader]{\nmissionname=Ash;\nbrief=ash.txt;\nnarration=ash.wav;\n"
        "[Schema 0]{\nType=Easy;\n[units]{\n}\n}\n}\n"
    );
    write_bytes(totala / "maps" / "ash.tnt", make_tnt({"tree"}, 3));
    write_text(totala / "camps" / "briefs" / "ash.txt", "Take the hill.\n");
    write_bytes(totala / "camps" / "briefs" / "ash.wav", {1});
    read = pack_campaign_folder(totala, game, root / "pack-campaign-totala.oamap", package);
    OA_CHECK(read.campaign && read.campaign->missions.size() == 1);
    if (read.campaign && read.campaign->missions.size() == 1) {
        OA_CHECK(read.campaign->missions[0].side == "ARM");
        OA_CHECK(read.campaign->missions[0].briefing == "camps/briefs/ash.txt");
        OA_CHECK(entry_bytes(package, "camps/briefs/ash.wav") != nullptr);
    }

    // A folder whose table names a map it lacks is not packed.
    fs::remove(totala / "maps" / "ash.tnt", error);
    const Captured refused = run(
        {"pack",
         totala.string(),
         "--game-dir",
         game.string(),
         "--out",
         (root / "pack-campaign-refused.oamap").string()}
    );
    OA_CHECK(refused.status == oa::tool::exit_failed);
    OA_CHECK(contains(refused.err, "ash"));
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1 && std::string_view(argv[1]) == "--kingdoms") {
            installed_kingdoms_pack();
        } else {
            test_pack_map();
            test_players_and_names();
            test_entry_rules();
            test_palette_inside_archive();
            test_kingdoms_pack();
            test_campaign_packs();
        }
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "pack map test threw: %s\n", failure.what());
        OA_CHECK(false);
    }
    return oa::test::check_exit_status();
}
