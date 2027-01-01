// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground picture ownership, section uploads and per-square texture selection.
#include "oa/kingdoms/present/terrain.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace drawing = oa::kingdoms::present::core;
namespace terrain = oa::kingdoms::present::terrain;
namespace sha = oa::base::sha256;
namespace fs = std::filesystem;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/terrain/tests/cases/sections_test.txt"
};

enum SectionCopyBuffer : int8_t {
    section_copy_source,
    section_copy_target,
    section_copy_samples,
    section_copy_plane
};

struct SectionCopyCase {
    const char* name{};
    oa::test::Ref surface{};
    int32_t source_width{};
    int32_t source_height{};
    int32_t source_pitch{};
    oa::test::Ref source_pixels{};
    int16_t source_origin_x{};
    int16_t source_origin_y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
    uint8_t samples_values[8]{};
    oa::test::Ref result{};
    /// Index into section_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into section_copy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SectionCopyCalled : uint8_t { section_copy_calls_create, section_copy_calls_release };

inline const auto& section_copy_cases = reference_file.cases<SectionCopyCase, 7>("section_copy");
inline const auto& section_copy_changes = reference_file.changes<35>("section_copy");
inline const auto& section_copy_calls =
    reference_file.calls<SectionCopyCalled, 3, 12>("section_copy");

enum GroundBuffer : int8_t {
    ground_load,
    ground_game,
    ground_set,
    ground_sections,
    ground_texels,
    ground_cells,
    ground_mission,
    ground_colours,
    ground_driver,
    ground_methods,
    ground_surface,
    ground_pixels,
    ground_file,
    ground_jpeg,
    ground_indices,
    ground_padded,
    ground_plane
};

struct GroundCase {
    const char* name{};
    oa::test::Ref map{};
    int32_t load_width{};
    int32_t load_height{};
    uint8_t game_progress{};
    int32_t set_count{};
    uint32_t set_palette{};
    uint32_t cells_name0{};
    uint8_t cells_col0{};
    uint8_t cells_row0{};
    uint32_t cells_name1{};
    uint8_t cells_col1{};
    uint8_t cells_row1{};
    uint32_t cells_name2{};
    uint8_t cells_col2{};
    uint8_t cells_row2{};
    uint32_t cells_name3{};
    uint8_t cells_col3{};
    uint8_t cells_row3{};
    uint32_t cells_name4{};
    uint8_t cells_col4{};
    uint8_t cells_row4{};
    uint32_t cells_name5{};
    uint8_t cells_col5{};
    uint8_t cells_row5{};
    int32_t surface_width{};
    int32_t surface_height{};
    oa::test::Ref world{};
    /// Index into ground_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroundCalled : uint8_t {
    ground_calls_palette,
    ground_calls_release,
    ground_calls_holder,
    ground_calls_acquire,
    ground_calls_leave,
    ground_calls_query,
    ground_calls_state,
    ground_calls_upload,
    ground_calls_dds,
    ground_calls_length,
    ground_calls_open,
    ground_calls_read,
    ground_calls_close,
    ground_calls_picture,
    ground_calls_decode,
    ground_calls_create,
    ground_calls_discard,
    ground_calls_pcx,
    ground_calls_grow
};

using GroundCall = oa::test::Call<GroundCalled, 7>;

inline const auto& ground_cases = reference_file.cases<GroundCase, 17>("ground");
inline const auto& ground_changes = reference_file.changes<213>("ground");
inline const auto& ground_calls = reference_file.calls<GroundCalled, 7, 166>("ground");

/// Resolves the planes of the input and, when needed, its replacement.
struct Planes {
    std::vector<const void*> rows{};
    std::vector<uint8_t> source{};

    /// Remembers the original pixels before the old block is released.
    drawing::PictureAccess access() {
        drawing::PictureAccess result{};
        result.context = this;
        result.refer = [](void* ctx, const void* pixels) {
            auto& planes = *static_cast<Planes*>(ctx);
            planes.rows.push_back(pixels);
            return static_cast<uint32_t>(planes.rows.size());
        };
        result.resolve = [](void* ctx, uint32_t ref) {
            auto& planes = *static_cast<Planes*>(ctx);
            auto* pixels = static_cast<const uint8_t*>(planes.rows.at(ref - 1));
            if (ref == 1 && !planes.source.empty())
                std::copy_n(pixels, planes.source.size(), planes.source.begin());
            return const_cast<uint8_t*>(pixels);
        };
        return result;
    }
};

/// Checks identity, the allocation dimensions and the entire output plane.
void check_padding(const SectionCopyCase& sample) {
    drawing::ImageBuffers images;
    Planes planes;
    const auto access = planes.access();
    const auto area = static_cast<size_t>(sample.source_pitch) * sample.source_height;
    const auto input = images.allocate(48 + area);
    auto bytes = images.bytes(input);
    auto* rows = bytes.data() + 48;
    drawing::PictureSurface source{};
    drawing::init_surface(
        source, sample.source_width, sample.source_height, sample.source_pitch, rows, access
    );
    source.origin_x = sample.source_origin_x;
    source.origin_y = sample.source_origin_y;
    std::memcpy(bytes.data(), &source, sizeof source);
    std::copy_n(sample.samples_values, std::min(area, std::size(sample.samples_values)), rows);
    const auto output = terrain::render_note_terrain_gap(input, images, access);
    const auto block = images.bytes(output);
    if (sample.result.buffer == section_copy_source) {
        OA_CHECK(sample.call_count == 0);
        OA_CHECK(input == output);
        OA_CHECK(planes.rows.size() == 1);
        OA_CHECK(std::memcmp(block.data(), &source, sizeof source) == 0);
        OA_CHECK(std::ranges::equal(block.subspan(48, 8), sample.samples_values));
        OA_CHECK(std::ranges::all_of(block.subspan(56), [](auto x) { return x == 0; }));
        return;
    }
    OA_CHECK(sample.call_count == 2);
    const auto& create = section_copy_calls[sample.first_call];
    const auto& release = section_copy_calls[sample.first_call + 1];
    OA_CHECK(
        create.called == section_copy_calls_create && create.result.buffer == sample.result.buffer
    );
    OA_CHECK(
        release.called == section_copy_calls_release &&
        release.arguments[0].buffer == sample.surface.buffer
    );
    OA_CHECK(input != output && images.bytes(input).empty());
    drawing::PictureSurface target{};
    std::memcpy(&target, block.data(), sizeof target);
    OA_CHECK(target.width == create.arguments[1].offset && target.width == sample.target_width);
    OA_CHECK(target.height == create.arguments[2].offset && target.height == sample.target_height);
    OA_CHECK(target.pitch == sample.target_pitch);
    OA_CHECK(target.origin_x == 0 && target.origin_y == 0);
    OA_CHECK(target.clip.x1 == 0 && target.clip.y1 == 0);
    OA_CHECK(
        target.clip.x2 == sample.target_width - 1 && target.clip.y2 == sample.target_height - 1
    );
    OA_CHECK(target.pixels == 2 && planes.rows.at(1) == block.data() + 48);
    OA_CHECK(target.flags == 1 && target.after_pixels == 10000 && target.before_origin == -1);
    std::vector<uint8_t> expected(static_cast<size_t>(sample.target_pitch) * sample.target_height);
    for (const auto change :
         std::span(section_copy_changes).subspan(sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == section_copy_plane);
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::ranges::equal(block.subspan(48), expected));
}

/// Writes a synthetic resource under the test's loose root.
void write(const fs::path& path, std::span<const uint8_t> bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(out.good());
}

constexpr std::array<uint8_t, 4> dds_data{147, 5, 252, 97};

/// Makes distinct indexed sections, a one-colour JPEG and short fallback files.
void pictures(const fs::path& root) {
    fs::create_directory(root / "palettes");
    const auto dir = root / "terrain";
    fs::create_directory(dir);
    std::vector<uint8_t> palette(128 + 768);
    palette[0] = 10;
    palette[1] = 5;
    constexpr uint8_t first[]{5, 15, 25};
    constexpr uint8_t last[]{10, 20, 30, 220, 50, 90};
    std::ranges::copy(first, palette.begin() + 128);
    std::ranges::copy(last, palette.end() - 6);
    write(root / "palettes" / "above.pcx", palette);
    const auto rgb = terrain::ground_palette(palette);
    OA_CHECK(
        rgb &&
        sha::digest_of(*rgb) ==
            sha::parse_hex("42d30fce51865ddc47036afc524dc229f746aa260b473c7bac455a76d32cea31")
    );
    OA_CHECK(!terrain::ground_palette({}));

    std::vector<uint8_t> pcx(128 + 512 * 512 + 769);
    pcx[0] = 10;
    pcx[1] = 5;
    pcx[3] = 8;
    pcx[8] = pcx[10] = 255;
    pcx[9] = pcx[11] = 1;
    pcx[65] = 1;
    pcx[67] = 2;
    for (size_t i = 0; i < 512 * 512; ++i)
        pcx[128 + i] = static_cast<uint8_t>(((i / 512) * 7 + (i % 512) * 3 + i / 256 + 1) % 251);
    pcx[128 + 512 * 512] = 12;
    write(dir / "0000019b.pcx", pcx);
    write(dir / "0000020b.pcx", pcx);
    pcx[1] = 3;
    OA_CHECK(oa::decode_pcx(pcx).ok());
    write(dir / "00000037.pcx", pcx);
    pcx[1] = 5;
    pcx[65] = 3;
    pcx.resize(128 + 3 * 512 * 512);
    const auto rgb_picture = oa::decode_pcx(pcx);
    OA_CHECK(rgb_picture.ok() && rgb_picture.value->indices.empty());
    write(dir / "00000038.pcx", pcx);
    write(dir / "0000020b.dds", {});
    write(dir / "0000019b.jpg", std::array<uint8_t, 6>{147, 5, 252, 97, 0, 0});
    write(dir / "00001abc.dds", dds_data);
    write(dir / "00002abc.dds", dds_data);
    write(dir / "00003abc.dds", dds_data);
    const auto path = oa::platform::path_to_utf8(dir / "000000ab.jpg");
    constexpr uint8_t red[]{
        220, 50, 90, 220, 50, 90, 220, 50, 90, 220, 50, 90, 220, 50, 90, 220, 50, 90
    };
    OA_CHECK(drawing::render_jpeg_open_file(path.c_str(), red, 3, 2, 100) == 1);
}

/// Checks the renderer events in order while the real file readers supply the images.
struct Device {
    std::span<const GroundCall> calls{};
    KingdomsTerrainTileSet& set;
    uint32_t name{};
    KingdomsDrawHolder holder{0, 0, ground_driver};
    size_t uploads{};
    std::vector<uint8_t> jpeg_plane{};

    /// Advances to the next device event, checking array growth since the last upload.
    GroundCall next(GroundCalled kind) {
        while (!calls.empty()) {
            const auto call = calls.front();
            calls = calls.subspan(1);
            switch (call.called) {
            case ground_calls_grow:
                OA_CHECK(call.result.buffer == ground_sections);
                OA_CHECK(set.sections == ground_sections);
                OA_CHECK(set.count * 16 == call.arguments[2].offset);
                break;
            case ground_calls_holder:
            case ground_calls_acquire:
            case ground_calls_leave:
            case ground_calls_query:
            case ground_calls_state:
            case ground_calls_upload:
            case ground_calls_dds:
                OA_CHECK(call.called == kind);
                return call;
            default:
                break;
            }
        }
        OA_CHECK(false);
        return {};
    }

    /// Acquires one renderer per new picture, including failed attempts.
    drawing::HandlerDrawHooks draw() {
        drawing::HandlerDrawHooks api{};
        api.context = this;
        api.holder = [](void* ctx) -> KingdomsDrawHolder& {
            auto& self = *static_cast<Device*>(ctx);
            self.next(ground_calls_holder);
            return self.holder;
        };
        api.acquire = [](void* ctx, KingdomsDrawHolder& current) -> oa_ref32 {
            auto& self = *static_cast<Device*>(ctx);
            const auto call = self.next(ground_calls_acquire);
            OA_CHECK(&current == &self.holder && current.use_count == 0);
            OA_CHECK(current.backend == static_cast<oa_ref32>(call.result.buffer));
            current.flag = 1;
            ++current.use_count;
            return current.backend;
        };
        api.leave = [](void* ctx, KingdomsDrawHolder& current) {
            auto& self = *static_cast<Device*>(ctx);
            self.next(ground_calls_leave);
            OA_CHECK(&current == &self.holder && current.use_count == 1);
            --current.use_count;
            current.flag = 0;
        };
        api.query_value = [](void* ctx, oa_ref32 backend, int32_t selector) {
            const auto call = static_cast<Device*>(ctx)->next(ground_calls_query);
            OA_CHECK(
                backend == static_cast<oa_ref32>(call.arguments[0].buffer) &&
                selector == call.arguments[1].offset
            );
            return static_cast<int32_t>(call.result.offset);
        };
        return api;
    }

    /// Checks indexed samples against digests of the entire uploaded blocks.
    terrain::TerrainHooks textures() {
        terrain::TerrainHooks hooks{};
        hooks.context = this;
        hooks.state = [](void* ctx, oa_ref32 backend, int32_t selector, int32_t value) {
            const auto call = static_cast<Device*>(ctx)->next(ground_calls_state);
            OA_CHECK(backend == static_cast<oa_ref32>(call.arguments[0].buffer));
            OA_CHECK(selector == call.arguments[1].offset && value == call.arguments[2].offset);
        };
        hooks.upload = [](void* ctx,
                          oa_ref32 backend,
                          int32_t format,
                          int32_t width,
                          int32_t height,
                          std::span<const uint8_t> pixels,
                          uint32_t flags,
                          oa_ref32 palette) {
            auto& self = *static_cast<Device*>(ctx);
            const auto call = self.next(ground_calls_upload);
            const auto& args = call.arguments;
            OA_CHECK(backend == static_cast<oa_ref32>(args[0].buffer) && format == args[1].offset);
            OA_CHECK(width == args[2].offset && height == args[3].offset);
            OA_CHECK(flags == args[5].offset && palette == args[6].offset);
            OA_CHECK(pixels.size() == 65536);
            if (self.name == 0xab) {
                OA_CHECK(std::ranges::equal(pixels, self.jpeg_plane));
            } else {
                constexpr std::array digests{
                    "2bc149a5bb4516395a580343f33ee92162048d774e74edf8989a2fd06739881d",
                    "d1d26e59ed57fe76c0577419927536946e77b380118a69c5ae21c630164440cb",
                    "6611b9a4e69b0009f0d36188979ed9c3479d0696ae2bb811c46d7b75db58918f",
                    "3c10ffe87119b8f2791731c3d65eb50b120702513cd38baeef427b55a00a4624"
                };
                OA_CHECK(sha::digest_of(pixels) == sha::parse_hex(digests.at(self.uploads)));
            }
            ++self.uploads;
            return static_cast<oa_ref32>(call.result.offset);
        };
        hooks.dds = [](void* ctx,
                       oa_ref32 backend,
                       std::span<const uint8_t> bytes,
                       uint16_t& width,
                       uint16_t& height) {
            auto& self = *static_cast<Device*>(ctx);
            const auto call = self.next(ground_calls_dds);
            OA_CHECK(
                backend == static_cast<oa_ref32>(call.arguments[0].buffer) &&
                std::ranges::equal(bytes, dds_data)
            );
            if (self.name == 0x1abc) {
                width = 512;
                height = 256;
            } else if (self.name == 0x2abc) {
                width = 256;
                height = 512;
            }
            return static_cast<oa_ref32>(call.result.offset);
        };
        return hooks;
    }
};

/// Applies the complete byte difference to a copy of one typed buffer.
template <class T>
void apply(T& expected, oa::test::Change change) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = static_cast<std::byte>(change.value);
}

/// Compares whole records, including the cells which retain their previous bytes.
void check_ground(
    const GroundCase& sample, const oa::AssetStore& store, oa::base::threads::PartsHooks parts
) {
    sim::scenario::mission_state::Mission mission{};
    std::memcpy(mission.kingdom, "above", 6);
    auto game = std::make_unique<KingdomsGame>();
    game->terrain_load_percent = sample.game_progress;
    game->terrain_tile_set = ground_set;
    game->terrain_texels = ground_texels;
    game->mission = ground_mission;
    KingdomsTerrainLoad map{};
    map.width = sample.load_width;
    map.height = sample.load_height;
    map.graphic_cells = ground_cells;
    const KingdomsGraphicCell cells[]{
        {sample.cells_name0, sample.cells_col0, sample.cells_row0, 0},
        {sample.cells_name1, sample.cells_col1, sample.cells_row1, 0},
        {sample.cells_name2, sample.cells_col2, sample.cells_row2, 0},
        {sample.cells_name3, sample.cells_col3, sample.cells_row3, 0},
        {sample.cells_name4, sample.cells_col4, sample.cells_row4, 0},
        {sample.cells_name5, sample.cells_col5, sample.cells_row5, 0}
    };
    std::array<KingdomsTerrainTile, 6> tiles{};
    if (sample.set_count)
        tiles[0] = {17, 0, 0, 256, 256, 2};
    if (sample.set_count == 6) {
        tiles[1] = {17, 1, 1, 256, 256, 3};
        tiles[2] = {17, 1, 1, 256, 256, 4};
        tiles[3] = {19, 0, 0, 256, 512, 5};
        tiles[4] = {23, 0, 1, 512, 256, 6};
        tiles[5] = {29, 0, 0, 512, 256, 7};
    }
    KingdomsTerrainTileSet set{
        sample.set_count,
        sample.set_count ? static_cast<oa_ref32>(ground_sections) : 0u,
        sample.set_palette,
        0
    };
    std::array<KingdomsTerrainTexel, 6> texels{};
    texels.fill({0xa5a5, 0xa5, 0xa5});
    auto expected_game = std::make_unique<KingdomsGame>(*game);
    auto expected_tiles = tiles;
    auto expected_set = set;
    auto expected_texels = texels;
    const auto calls = std::span(ground_calls).subspan(sample.first_call, sample.call_count);
    OA_CHECK(
        calls[0].called == ground_calls_palette && calls[0].arguments[0].buffer == ground_mission
    );
    OA_CHECK(
        calls[1].called == ground_calls_release && calls[1].arguments[0].buffer == ground_colours
    );
    Device device{calls.subspan(2), set, sample.cells_name0};
    Planes planes;
    std::vector<uint8_t> expected_pixels;
    if (sample.cells_name0 == 0xab) {
        planes.source.resize(6);
        expected_pixels.resize(6);
        device.jpeg_plane.resize(65536);
    }
    for (const auto change :
         std::span(ground_changes).subspan(sample.first_change, sample.change_count)) {
        switch (change.buffer) {
        case ground_game:
            apply(*expected_game, change);
            break;
        case ground_set:
            apply(expected_set, change);
            break;
        case ground_sections:
            apply(expected_tiles, change);
            break;
        case ground_texels:
            apply(expected_texels, change);
            break;
        case ground_pixels:
            expected_pixels.at(change.offset) = change.value;
            break;
        case ground_plane:
            device.jpeg_plane.at(change.offset) = change.value;
            break;
        default:
            OA_CHECK(false);
        }
    }
    // The resolved section array has one stable reference in this store.
    if (expected_set.sections)
        expected_set.sections = ground_sections;
    drawing::ImageBuffers images;
    terrain::SectionStorage storage{cells, set, tiles, ground_sections, texels};
    // No section reference needs resolving on an empty walk.
    if (map.width == 0)
        storage.sections = {};
    auto draw = device.draw();
    auto hooks = device.textures();
    hooks.parts = parts;
    auto access = planes.access();
    const auto load = [&] {
        terrain::render_load_terrain_section(
            *game, map, mission, storage, store, images, access, draw, hooks
        );
    };
    if (sample.cells_name0 == 0xab) {
        oa::test::expect_abort("terrain: incomplete terrain grids\n", [&] {
            storage.cells = {};
            load();
        });
        oa::test::expect_abort("terrain: incomplete terrain grids\n", [&] {
            storage.texels = {};
            load();
        });
        oa::test::expect_abort("terrain: incomplete terrain grids\n", [&] {
            set.count = 7;
            load();
        });
        oa::test::expect_abort("terrain: section array full\n", [&] {
            storage.sections = {};
            load();
        });
        oa::test::expect_not_implemented("draw holder", [&] {
            draw.holder = nullptr;
            load();
        });
        oa::test::expect_not_implemented("upload indexed terrain", [&] {
            hooks.upload = nullptr;
            load();
        });
        oa::test::expect_not_implemented("picture pixels", [&] {
            access.resolve = nullptr;
            load();
        });
        oa::test::expect_not_implemented("picture pixel reference", [&] {
            access.refer = nullptr;
            load();
        });
    }
    load();
    OA_CHECK(device.calls.empty());
    OA_CHECK(device.holder.use_count == 0 && device.holder.flag == 0);
    OA_CHECK(std::memcmp(game.get(), expected_game.get(), sizeof *game) == 0);
    OA_CHECK(std::memcmp(&set, &expected_set, sizeof set) == 0);
    OA_CHECK(std::memcmp(tiles.data(), expected_tiles.data(), sizeof tiles) == 0);
    OA_CHECK(std::memcmp(texels.data(), expected_texels.data(), sizeof texels) == 0);
    OA_CHECK(planes.source == expected_pixels);
    if (sample.set_count == 1 && sample.load_width == 2 && sample.cells_name0 == 17) {
        // A broken device can leave one period unusable. The origin still
        // maps to a clear texel, without taking a remainder by zero.
        for (const auto period : {0, 1}) {
            tiles[0].u_period = period == 0 ? 0 : 256;
            tiles[0].v_period = period == 1 ? 0 : 256;
            texels.fill({0xa5a5, 0xa5, 0xa5});
            load();
            OA_CHECK(std::memcmp(texels.data(), expected_texels.data(), sizeof texels) == 0);
        }
    }
    for (size_t i = 0; i < planes.rows.size(); ++i)
        OA_CHECK(images.bytes(static_cast<oa_ref32>(i + 1)).empty());
}

} // namespace

int main() {
    OA_CHECK(terrain::section_pixels == 256);
    for (const auto& sample : section_copy_cases)
        check_padding(sample);
    const auto root = oa::test::make_scratch_directory("ground-sections");
    pictures(root);
    const oa::AssetStore assets(root);
    // The same ground again with its pictures decoded ahead, last to first.
    const oa::base::threads::PartsHooks backwards{
        nullptr, [](void*, uint32_t parts, oa::base::threads::PartEntry entry, void* job) {
            while (parts > 0)
                entry(job, --parts);
        }
    };
    for (const auto& sample : ground_cases) {
        check_ground(sample, assets, {});
        check_ground(sample, assets, backwards);
    }
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
