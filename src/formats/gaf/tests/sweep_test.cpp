// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Loads every GAF, TAF and GAO picture in the Kingdoms installation, with
// Kingdoms' frame formats. When several archives hold one path, the copy with
// the greater stamp is the one read. Counts of files, versions, sequences,
// frame sizes and sample formats are pinned. anims/zonlogo.gaf has no bytes.
// A file with no bytes is not an archive, and it is the one file that does
// not parse.

#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gaf = oa::formats::gaf;

namespace {

enum class Kind : int { gaf = 0, taf = 1, gao = 2, gao2 = 3, count = 4 };

constexpr const char* kKindName[] = {".gaf", ".taf", ".gao", ".gao2"};

struct Acc {
    uint64_t n = 0;
    uint64_t w = 0;
    uint64_t h = 0;
    uint64_t px = 0;
};

struct Totals {
    std::array<uint64_t, 4> files{};
    std::array<uint64_t, 4> version_10100{};
    std::array<uint64_t, 4> version_0{};
    std::array<uint64_t, 4> sequences{};
    std::array<uint64_t, 4> records{};
    std::array<std::array<uint64_t, 256>, 4> format{};
    std::array<std::array<uint64_t, 256>, 4> top_format{};
    std::array<std::array<uint64_t, 256>, 4> flags{};
    std::array<std::array<uint64_t, 256>, 4> layers{};
    std::array<std::array<Acc, 256>, 4> top{};
    std::array<std::array<Acc, 256>, 4> layer{};
};

Totals totals;
int empty_files = 0;

std::string fold(std::string_view path) {
    std::string out;
    out.reserve(path.size());
    for (unsigned char character : path) {
        if (character == '\\')
            character = '/';
        else if (character >= 'A' && character <= 'Z')
            character = static_cast<unsigned char>(character - 'A' + 'a');
        out.push_back(static_cast<char>(character));
    }
    return out;
}

std::string extension_of(std::string_view folded) {
    const auto slash = folded.find_last_of('/');
    const auto base = slash == std::string_view::npos ? folded : folded.substr(slash + 1);
    const auto dot = base.find_last_of('.');
    if (dot == std::string_view::npos)
        return {};
    return std::string(base.substr(dot));
}

bool kind_of(std::string_view extension, Kind& kind) {
    if (extension == ".gaf")
        kind = Kind::gaf;
    else if (extension == ".taf")
        kind = Kind::taf;
    else if (extension == ".gao")
        kind = Kind::gao;
    else if (extension == ".gao2")
        kind = Kind::gao2;
    else
        return false;
    return true;
}

void add_frame(Acc& bucket, const gaf::Frame& frame) {
    ++bucket.n;
    bucket.w += frame.width;
    bucket.h += frame.height;
    bucket.px += static_cast<uint64_t>(frame.width) * frame.height;
}

void walk(const gaf::Frame& frame, bool top, Kind kind) {
    const auto index = static_cast<int>(kind);
    ++totals.records[static_cast<std::size_t>(index)];
    ++totals.format[static_cast<std::size_t>(index)][frame.format_byte];
    ++totals.flags[static_cast<std::size_t>(index)][frame.special_render_flag];
    ++totals.layers[static_cast<std::size_t>(index)][frame.layer_count];
    auto& bucket = top ? totals.top[static_cast<std::size_t>(index)][frame.format_byte]
                       : totals.layer[static_cast<std::size_t>(index)][frame.format_byte];
    add_frame(bucket, frame);
    if (top)
        ++totals.top_format[static_cast<std::size_t>(index)][frame.format_byte];
    for (const auto& layer : frame.layers)
        walk(layer, false, kind);
}

void expect_u64(const char* what, uint64_t got, uint64_t want) {
    if (got == want)
        return;
    std::fprintf(
        stderr,
        "%s: got %llu, pinned %llu\n",
        what,
        static_cast<unsigned long long>(got),
        static_cast<unsigned long long>(want)
    );
    OA_CHECK(got == want);
}

void expect_bucket(
    const char* what, const Acc& got, uint64_t n, uint64_t w, uint64_t h, uint64_t px
) {
    if (got.n == n && got.w == w && got.h == h && got.px == px)
        return;
    std::fprintf(
        stderr,
        "%s: [%llu %llu %llu %llu], pinned [%llu %llu %llu %llu]\n",
        what,
        static_cast<unsigned long long>(got.n),
        static_cast<unsigned long long>(got.w),
        static_cast<unsigned long long>(got.h),
        static_cast<unsigned long long>(got.px),
        static_cast<unsigned long long>(n),
        static_cast<unsigned long long>(w),
        static_cast<unsigned long long>(h),
        static_cast<unsigned long long>(px)
    );
    OA_CHECK(got.n == n && got.w == w && got.h == h && got.px == px);
}

void count_archive(Kind kind, const gaf::Archive& archive) {
    const auto index = static_cast<std::size_t>(kind);
    if (archive.version == 0x00010100U)
        ++totals.version_10100[index];
    else if (archive.version == 0)
        ++totals.version_0[index];
    else {
        std::fprintf(stderr, "unexpected version %08x\n", archive.version);
        OA_CHECK(false);
    }
    totals.sequences[index] += archive.sequences.size();
    for (const auto& sequence : archive.sequences)
        for (const auto& frame : sequence.frames)
            walk(frame, true, kind);
}

void load_checked(const oa::AssetStore& store, const std::string& path, Kind kind) {
    oa::AssetData data;
    try {
        data = store.read(path);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s: %s\n", path.c_str(), error.what());
        OA_CHECK(false);
        return;
    }
    if (data.bytes.empty()) {
        ++empty_files;
        const auto parsed =
            gaf::parse(data.bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms);
        OA_CHECK(!parsed.ok() && parsed.error->code == gaf::ErrorCode::truncated);
        OA_CHECK(fold(path) == "anims/zonlogo.gaf");
        return;
    }
    const auto parsed =
        gaf::parse(data.bytes, gaf::PixelData::checked, UINT16_MAX, gaf::Game::kingdoms);
    if (!parsed.ok()) {
        std::fprintf(
            stderr, "%s: %s\n", path.c_str(), parsed.error ? parsed.error->message.c_str() : "parse"
        );
        OA_CHECK(parsed.ok());
        return;
    }
    ++totals.files[static_cast<std::size_t>(kind)];
    count_archive(kind, *parsed.archive);
}

uint16_t sample_at(const gaf::Frame& frame, std::size_t index) {
    return static_cast<uint16_t>(
        frame.pixels[index * 2] | (static_cast<uint16_t>(frame.pixels[index * 2 + 1]) << 8U)
    );
}

void expect_flame(
    const oa::AssetStore& store,
    const char* path,
    gaf::PixelFormat format,
    uint8_t format_byte,
    uint16_t centre,
    int opaque,
    int zeros
) {
    const auto data = store.read(path);
    const auto parsed =
        gaf::parse(data.bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms);
    if (!parsed.ok() || parsed.archive->sequences.empty() ||
        parsed.archive->sequences[0].frames.empty()) {
        std::fprintf(
            stderr, "%s: %s\n", path, parsed.error ? parsed.error->message.c_str() : "no frame"
        );
        OA_CHECK(parsed.ok());
        return;
    }
    const auto& frame = parsed.archive->sequences[0].frames[0];
    const auto centre_index =
        static_cast<std::size_t>(frame.height / 2) * frame.width + frame.width / 2;
    int covered = 0;
    int clear = 0;
    const auto pixels = static_cast<std::size_t>(frame.width) * frame.height;
    for (std::size_t index = 0; index < pixels; ++index) {
        if (frame.coverage[index] != 0)
            ++covered;
        if (sample_at(frame, index) == 0)
            ++clear;
    }
    OA_CHECK(frame.width == 19 && frame.height == 18);
    OA_CHECK(frame.transparency_index == 0 && frame.format_byte == format_byte);
    OA_CHECK(frame.layer_count == 0 && frame.special_render_flag == 0);
    OA_CHECK(frame.pixel_format == format && !frame.compressed);
    OA_CHECK(centre_index == 180);
    OA_CHECK(sample_at(frame, centre_index) == centre && frame.coverage[centre_index] == 1);
    OA_CHECK(frame.coverage[0] == 0);
    OA_CHECK(covered == opaque && clear == zeros);
    OA_CHECK(frame.pixels.size() == pixels * 2);
}

void expect_named(const oa::AssetStore& store) {
    const auto terrain_bytes = store.read("anims/terrain.gaf");
    OA_CHECK(terrain_bytes.bytes.size() == 95400);
    const auto terrain =
        gaf::parse(terrain_bytes.bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms);
    OA_CHECK(terrain.ok() && terrain.archive->version == 0);
    if (!terrain.ok())
        return;

    struct Pin {
        const char* name;
        std::size_t frames;
    };

    constexpr Pin kTerrain[] = {
        {"tree", 4},
        {"treegrow", 5},
        {"treeburn", 6},
        {"blaktree", 3},
        {"rocks", 4},
        {"treeburn2", 6},
        {"treeburn3", 6},
    };
    OA_CHECK(terrain.archive->sequences.size() == 7);
    bool grew = false;
    std::size_t frames = 0;
    for (std::size_t index = 0; index < terrain.archive->sequences.size() && index < 7; ++index) {
        const auto& sequence = terrain.archive->sequences[index];
        if (sequence.name != kTerrain[index].name ||
            sequence.frames.size() != kTerrain[index].frames) {
            std::fprintf(
                stderr,
                "terrain sequence %zu is %s (%zu frames)\n",
                index,
                sequence.name.c_str(),
                sequence.frames.size()
            );
            OA_CHECK(false);
        }
        for (const auto& frame : sequence.frames) {
            ++frames;
            OA_CHECK(frame.format_byte == 1 && frame.layer_count == 0);
            OA_CHECK(frame.pixel_format == gaf::PixelFormat::index8_rows && frame.compressed);
            if (sequence.name == "treegrow" && frame.width == 640 && frame.height == 480)
                grew = true;
        }
    }
    OA_CHECK(frames == 34 && grew);

    const auto gao_bytes = store.read("anims/teamlogos.gao");
    OA_CHECK(gao_bytes.bytes.size() == 41444);
    const auto gao =
        gaf::parse(gao_bytes.bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms);
    OA_CHECK(gao.ok() && gao.archive->version == 0x00010100U);
    if (gao.ok()) {
        constexpr const char* kNames[] = {"AraTeam", "TarTeam", "VerTeam", "ZonTeam"};
        OA_CHECK(gao.archive->sequences.size() == 4);
        for (std::size_t index = 0; index < gao.archive->sequences.size() && index < 4; ++index) {
            const auto& sequence = gao.archive->sequences[index];
            OA_CHECK(sequence.name == kNames[index] && sequence.frames.size() == 12);
            for (const auto& frame : sequence.frames) {
                OA_CHECK(frame.format_byte == 1 && frame.layers.empty());
                OA_CHECK(frame.pixel_format == gaf::PixelFormat::index8_rows);
            }
        }
    }

    const auto gao2_bytes = store.read("anims/teamlogos.gao2");
    OA_CHECK(gao2_bytes.bytes.size() == 16168);
    const auto gao2 =
        gaf::parse(gao2_bytes.bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms);
    OA_CHECK(gao2.ok() && gao2.archive->version == 0x00010100U);
    if (gao2.ok()) {
        int one = 0;
        int wide = 0;
        const auto& first = gao2.archive->sequences[0].frames[0];
        OA_CHECK(first.width == 1 && first.height == 1 && first.pixels.size() == 1);
        OA_CHECK(first.pixels[0] == 0 && first.pixel_format == gaf::PixelFormat::index8);
        OA_CHECK(first.format_byte == 0 && !first.compressed);
        for (const auto& sequence : gao2.archive->sequences)
            for (const auto& frame : sequence.frames) {
                if (frame.width == 1 && frame.height == 1)
                    ++one;
                if (frame.width == 19 && frame.height == 19)
                    ++wide;
            }
        OA_CHECK(one == 8 && wide == 40);
    }

    expect_flame(store, "anims/flame_1555.taf", gaf::PixelFormat::argb1555, 5, 0xe240, 87, 255);
    expect_flame(store, "anims/flame_4444.taf", gaf::PixelFormat::argb4444, 4, 0xcc90, 166, 176);
}

void expect_pins() {
    expect_u64("gaf files", totals.files[0], 534);
    expect_u64("empty gaf", static_cast<uint64_t>(empty_files), 1);
    expect_u64("taf files", totals.files[1], 274);
    expect_u64("gao files", totals.files[2], 1);
    expect_u64("gao2 files", totals.files[3], 1);

    expect_u64("gaf version 00010100", totals.version_10100[0], 533);
    expect_u64("gaf version 0", totals.version_0[0], 1);
    expect_u64("taf version", totals.version_10100[1], 274);
    expect_u64("gao version", totals.version_10100[2], 1);
    expect_u64("gao2 version", totals.version_10100[3], 1);
    expect_u64("taf version 0", totals.version_0[1], 0);
    expect_u64("gao version 0", totals.version_0[2], 0);

    expect_u64("gaf sequences", totals.sequences[0], 11206);
    expect_u64("taf sequences", totals.sequences[1], 274);
    expect_u64("gao sequences", totals.sequences[2], 4);
    expect_u64("gao2 sequences", totals.sequences[3], 4);

    expect_u64("gaf records", totals.records[0], 49697);
    expect_u64("taf records", totals.records[1], 4050);
    expect_u64("gao records", totals.records[2], 48);
    expect_u64("gao2 records", totals.records[3], 48);

    expect_u64("gaf top format 0", totals.top_format[0][0], 9899);
    expect_u64("gaf top format 1", totals.top_format[0][1], 29428);
    expect_u64("gaf format 0", totals.format[0][0], 9899);
    expect_u64("gaf format 1", totals.format[0][1], 39798);
    expect_u64("taf top format 4", totals.top_format[1][4], 2025);
    expect_u64("taf top format 5", totals.top_format[1][5], 2025);
    expect_u64("taf format 4", totals.format[1][4], 2025);
    expect_u64("taf format 5", totals.format[1][5], 2025);
    expect_u64("gao top format 1", totals.top_format[2][1], 48);
    expect_u64("gao2 top format 0", totals.top_format[3][0], 48);

    for (int format = 0; format < 256; ++format) {
        char what[64];
        const auto slot = static_cast<std::size_t>(format);
        if (format != 0 && format != 1 && totals.format[0][slot] != 0) {
            std::snprintf(what, sizeof what, "gaf format %d", format);
            expect_u64(what, totals.format[0][slot], 0);
        }
        if (format != 4 && format != 5 && totals.format[1][slot] != 0) {
            std::snprintf(what, sizeof what, "taf format %d", format);
            expect_u64(what, totals.format[1][slot], 0);
        }
        if (format != 1 && totals.format[2][slot] != 0) {
            std::snprintf(what, sizeof what, "gao format %d", format);
            expect_u64(what, totals.format[2][slot], 0);
        }
        if (format != 0 && totals.format[3][slot] != 0) {
            std::snprintf(what, sizeof what, "gao2 format %d", format);
            expect_u64(what, totals.format[3][slot], 0);
        }
    }

    expect_bucket("gaf format 0 top", totals.top[0][0], 9899, 220631, 268067, 10808645);
    expect_bucket("gaf format 1 layer", totals.layer[0][1], 10370, 508759, 480435, 61235905);
    expect_bucket("gaf format 1 top", totals.top[0][1], 29428, 1979712, 1900853, 242008731);
    expect_bucket("gao format 1 top", totals.top[2][1], 48, 1367, 1368, 43101);
    expect_bucket("gao2 format 0 top", totals.top[3][0], 48, 768, 768, 14448);
    expect_bucket("taf format 4 top", totals.top[1][4], 2025, 100655, 112799, 7036406);
    expect_bucket("taf format 5 top", totals.top[1][5], 2025, 100655, 112799, 7036406);

    expect_u64("gaf flag 0", totals.flags[0][0], 49697);
    expect_u64("taf flag 0", totals.flags[1][0], 3114);
    expect_u64("taf flag 255", totals.flags[1][255], 936);
    expect_u64("gao flag 0", totals.flags[2][0], 48);
    expect_u64("gao2 flag 0", totals.flags[3][0], 48);
    for (int flag = 1; flag < 256; ++flag) {
        expect_u64("gaf other flag", totals.flags[0][static_cast<std::size_t>(flag)], 0);
        if (flag != 255)
            expect_u64("taf other flag", totals.flags[1][static_cast<std::size_t>(flag)], 0);
        expect_u64("gao other flag", totals.flags[2][static_cast<std::size_t>(flag)], 0);
        expect_u64("gao2 other flag", totals.flags[3][static_cast<std::size_t>(flag)], 0);
    }

    struct LayerPin {
        uint8_t layers;
        uint64_t records;
    };

    constexpr LayerPin kGafLayers[] = {
        {0, 44917},
        {2, 4386},
        {3, 235},
        {4, 95},
        {5, 10},
        {6, 26},
        {7, 2},
        {8, 1},
        {9, 10},
        {11, 1},
        {12, 2},
        {13, 8},
        {14, 4},
    };
    std::array<bool, 256> pinned{};
    uint64_t layered = 0;
    for (const auto& pin : kGafLayers) {
        expect_u64("gaf layer count", totals.layers[0][pin.layers], pin.records);
        pinned[pin.layers] = true;
        layered += pin.records;
    }
    expect_u64("gaf layer pin sum", layered, 49697);
    for (int layers = 0; layers < 256; ++layers) {
        if (!pinned[static_cast<std::size_t>(layers)])
            expect_u64("gaf other layers", totals.layers[0][static_cast<std::size_t>(layers)], 0);
        if (layers != 0) {
            expect_u64("taf layers", totals.layers[1][static_cast<std::size_t>(layers)], 0);
            expect_u64("gao layers", totals.layers[2][static_cast<std::size_t>(layers)], 0);
            expect_u64("gao2 layers", totals.layers[3][static_cast<std::size_t>(layers)], 0);
        }
    }
    expect_u64("taf simple", totals.layers[1][0], 4050);
    expect_u64("gao simple", totals.layers[2][0], 48);
    expect_u64("gao2 simple", totals.layers[3][0], 48);
    (void)kKindName;
}

} // namespace

int main() {
    const auto folder =
        oa::test::require_kingdoms_game_directory("Kingdoms GAF, TAF and GAO pictures");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    OA_CHECK(store.mount_paths().size() == 16);

    std::map<std::string, std::string> paths;
    for (std::size_t mount = 0; mount < store.mount_paths().size(); ++mount) {
        for (const auto& entry : store.mounted(mount).entries())
            paths.emplace(fold(entry.path), entry.path);
    }

    for (const auto& [folded, path] : paths) {
        Kind kind{};
        if (!kind_of(extension_of(folded), kind))
            continue;
        load_checked(store, path, kind);
    }
    expect_pins();
    if (oa::test::failed_checks() == 0)
        expect_named(store);

    if (oa::test::failed_checks() == 0)
        std::printf("Kingdoms pictures: 534 gaf, 1 empty, 274 taf, 1 gao, 1 gao2\n");
    return oa::test::check_exit_status();
}
