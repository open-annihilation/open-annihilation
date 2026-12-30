// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/object_pictures.hpp"

#include "oa/kingdoms/present/core/software_backend.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <span>
#include <vector>

namespace {
namespace model = oa::kingdoms::present::model;
using oa::kingdoms::present::core::Picture;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/object_pictures_test.txt"};

enum LayerDepthBuffer : int8_t { layer_depth_model, layer_depth_source, layer_depth_target, layer_depth_a, layer_depth_b };

struct LayerDepthCase {
    const char* name{};
    uint32_t owner{};
    oa::test::Ref model_ref{};
    oa::test::Ref model_first{};
    int32_t model_size[2]{};
    int32_t model_box[4]{};
    oa::test::Ref model_second{};
    int32_t model_dimensions[2]{};
    int32_t model_other[4]{};
    oa::test::Ref source_aux{};
    oa::test::Ref target_aux{};
    uint8_t a_data[30]{};
    uint8_t b_data[30]{};
    uint32_t clip_fn{};
    bool clip_fn_written{};
    uint32_t clip_fn_after{};
    /// Index into layer_depth_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into layer_depth_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LayerDepthCalled : uint8_t { layer_depth_calls_clip };

inline const auto& layer_depth_cases = reference_file.cases<LayerDepthCase, 11>("layer_depth");
inline const auto& layer_depth_changes = reference_file.changes<72>("layer_depth");
inline const auto& layer_depth_calls = reference_file.calls<LayerDepthCalled, 3, 11>("layer_depth");

// clang-format on

/// Checks the auxiliary bytes after clipping two model rectangles.
void check_depth_copy() {
    for (const auto& c : layer_depth_cases) {
        using oa::kingdoms::KingdomsModelLayer;
        using oa::kingdoms::KingdomsModelObject;
        // The original intersects the two embedded layer rectangles before copying depth.
        OA_CHECK(c.call_count == 1);
        OA_CHECK(c.first_call < std::size(layer_depth_calls));
        const auto& clip = layer_depth_calls[c.first_call];
        OA_CHECK(clip.called == layer_depth_calls_clip);
        OA_CHECK(clip.argument_count == 3);
        constexpr int64_t box = offsetof(KingdomsModelLayer, left);
        const auto check_box = [&](oa::test::Ref ref, int64_t surface) {
            OA_CHECK(ref.buffer == c.model_ref.buffer);
            OA_CHECK(ref.offset == c.model_ref.offset + surface + box);
        };
        check_box(clip.arguments[1], offsetof(KingdomsModelObject, first_surface));
        check_box(clip.arguments[2], offsetof(KingdomsModelObject, second_surface));
        KingdomsModelObject object{};
        const auto layer =
            [](oa::kingdoms::KingdomsModelLayer& target, const int32_t* size, const int32_t* rect) {
                target.picture_width = size[0];
                target.picture_height = size[1];
                target.left = rect[0];
                target.top = rect[1];
                target.right = rect[2];
                target.bottom = rect[3];
            };
        layer(object.first_surface, c.model_size, c.model_box);
        layer(object.second_surface, c.model_dimensions, c.model_other);
        auto result = std::to_array(c.b_data);
        auto expected = result;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = layer_depth_changes[c.first_change + i];
            OA_CHECK(change.buffer == layer_depth_b);
            expected.at(change.offset) = change.value;
        }
        model::render_copy_model_depth(object, c.a_data, result);
        OA_CHECK(result == expected);
    }
}

// clang-format off
enum CacheStartBuffer : int8_t { cache_start_cache };

struct CacheStartCase {
    oa::test::Ref object{};
    oa::test::Ref result{};
    /// Index into cache_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& cache_start_cases = reference_file.cases<CacheStartCase, 1>("cache_start");
inline const auto& cache_start_changes = reference_file.changes<1044>("cache_start");

enum CacheSizeBuffer : int8_t { cache_size_game, cache_size_cache, cache_size_session, cache_size_screen };

struct CacheSizeCase {
    oa::test::Ref game_cache{};
    oa::test::Ref session_view{};
    int32_t screen_width{};
    int32_t screen_height{};
    oa::test::Ref game_ptr{};
    oa::test::Ref display{};
    /// Bit pattern.
    uint32_t scale{};
    bool scale_written{};
    uint32_t scale_after{};
    /// Index into cache_size_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CacheSizeCalled : uint8_t { cache_size_calls_bind, cache_size_calls_format, cache_size_calls_debug };

inline const auto& cache_size_cases = reference_file.cases<CacheSizeCase, 12>("cache_size");
inline const auto& cache_size_calls = reference_file.calls<CacheSizeCalled, 3, 36>("cache_size");

enum CacheBlockBuffer : int8_t { cache_block_cache, cache_block_blocks, cache_block_picture };

struct CacheBlockCase {
    oa::test::Ref object{};
    int32_t capacity{};
    uint32_t result{};
    /// Index into cache_block_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cache_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CacheBlockCalled : uint8_t { cache_block_calls_allocate, cache_block_calls_picture_plane };

inline const auto& cache_block_cases = reference_file.cases<CacheBlockCase, 4>("cache_block");
inline const auto& cache_block_changes = reference_file.changes<70>("cache_block");
inline const auto& cache_block_calls = reference_file.calls<CacheBlockCalled, 3, 8>("cache_block");

enum CachePictureBuffer : int8_t { cache_picture_plane, cache_picture_label };

struct CachePictureCase {
    oa::test::Ref name_ref{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref result{};
    /// Index into cache_picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cache_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CachePictureCalled : uint8_t { cache_picture_calls_allocate };

inline const auto& cache_picture_cases = reference_file.cases<CachePictureCase, 4>("cache_picture");
inline const auto& cache_picture_changes = reference_file.changes<92>("cache_picture");
inline const auto& cache_picture_calls = reference_file.calls<CachePictureCalled, 2, 4>("cache_picture");

enum BuildWaveBuffer : int8_t { build_wave_cache, build_wave_frame, build_wave_pixels };

struct BuildWaveCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref image{};
    uint32_t tick{};
    int32_t cache_wave[256]{};
    uint16_t frame_width{};
    uint16_t frame_height{};
    uint8_t frame_key{};
    oa::test::Ref frame_plane{};
    uint8_t pixels_values[39]{};
    /// Index into build_wave_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& build_wave_cases = reference_file.cases<BuildWaveCase, 18>("build_wave");
inline const auto& build_wave_changes = reference_file.changes<394>("build_wave");

enum FilledPlaneBuffer : int8_t { filled_plane_store, filled_plane_cache, filled_plane_slot };

struct FilledPlaneCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref link{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref store_user{};
    uint32_t store_length{};
    uint32_t cache_capacity{};
    oa::test::Ref cache_base{};
    oa::test::Ref cache_next{};
    oa::test::Ref slot_value{};
    int32_t result{};
    /// Index into filled_plane_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& filled_plane_cases = reference_file.cases<FilledPlaneCase, 16>("filled_plane");
inline const auto& filled_plane_changes = reference_file.changes<617>("filled_plane");


enum BothPlanesBuffer : int8_t { both_planes_store, both_planes_cache, both_planes_slot };

struct BothPlanesCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref link{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref store_user{};
    uint32_t store_length{};
    uint32_t cache_capacity{};
    oa::test::Ref cache_base{};
    oa::test::Ref cache_next{};
    oa::test::Ref slot_value{};
    int32_t result{};
    /// Index into both_planes_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& both_planes_cases = reference_file.cases<BothPlanesCase, 16>("both_planes");
inline const auto& both_planes_changes = reference_file.changes<693>("both_planes");

enum LayerSizeBuffer : int8_t { layer_size_frame, layer_size_layer, layer_size_box, layer_size_game, layer_size_cache, layer_size_device, layer_size_holder };

struct LayerSizeCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref rect{};
    uint32_t two{};
    uint16_t frame_w{};
    uint16_t frame_h{};
    uint32_t frame_data{};
    int32_t box_edges[4]{};
    oa::test::Ref game_cache{};
    uint32_t game_scratch{};
    oa::test::Ref match{};
    /// Index into layer_size_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into layer_size_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LayerSizeCalled : uint8_t { layer_size_calls_holder, layer_size_calls_enter, layer_size_calls_leave, layer_size_calls_single, layer_size_calls_pair };

inline const auto& layer_size_cases = reference_file.cases<LayerSizeCase, 24>("layer_size");
inline const auto& layer_size_changes = reference_file.changes<312>("layer_size");
inline const auto& layer_size_calls = reference_file.calls<LayerSizeCalled, 4, 120>("layer_size");

enum ModelQuadBuffer : int8_t { model_quad_device, model_quad_holder, model_quad_frame, model_quad_layer, model_quad_session, model_quad_options, model_quad_pixels, model_quad_tile };

struct ModelQuadCase {
    const char* name{};
    oa::test::Ref owner{};
    int32_t x{};
    int32_t y{};
    int32_t alpha{};
    int16_t frame_dx{};
    int16_t frame_dy{};
    oa::test::Ref frame_data{};
    int32_t layer_w{};
    int32_t layer_h{};
    oa::test::Ref layer_picture{};
    int32_t layer_pw{};
    int32_t layer_ph{};
    uint8_t layer_scale{};
    uint32_t layer_handle{};
    int32_t layer_tw{};
    int32_t layer_th{};
    oa::test::Ref layer_tile{};
    oa::test::Ref session_options{};
    uint8_t options_filter{};
    oa::test::Ref root{};
    /// Index into model_quad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into model_quad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ModelQuadCalled : uint8_t { model_quad_calls_holder, model_quad_calls_enter, model_quad_calls_state, model_quad_calls_leave, model_quad_calls_refresh, model_quad_calls_sprite };
using ModelQuadCall = oa::test::Call<ModelQuadCalled, 3>;

inline const auto& model_quad_cases = reference_file.cases<ModelQuadCase, 20>("model_quad");
inline const auto& model_quad_changes = reference_file.changes<137>("model_quad");
inline const auto& model_quad_calls = reference_file.calls<ModelQuadCalled, 3, 162>("model_quad");

enum ModelInkBuffer : int8_t { model_ink_frame, model_ink_pixels };

struct ModelInkCase {
    const char* name{};
    oa::test::Ref image{};
    uint32_t ink{};
    uint16_t frame_width{};
    uint16_t frame_height{};
    uint8_t frame_key{};
    oa::test::Ref frame_plane{};
    uint8_t pixels_values[39]{};
    /// Index into model_ink_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& model_ink_cases = reference_file.cases<ModelInkCase, 18>("model_ink");
inline const auto& model_ink_changes = reference_file.changes<426>("model_ink");

enum PackModelBuffer : int8_t { pack_model_frame, pack_model_pixels, pack_model_game, pack_model_tile };

struct PackModelCase {
    const char* name{};
    oa::test::Ref pic{};
    uint16_t frame_width{};
    uint16_t frame_height{};
    uint8_t frame_key{};
    oa::test::Ref frame_plane{};
    uint8_t pixels_values[520]{};
    oa::test::Ref game_scratch{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into pack_model_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& pack_model_cases = reference_file.cases<PackModelCase, 27>("pack_model");
inline const auto& pack_model_changes = reference_file.changes<2316>("pack_model");

// clang-format on

template <class Record>
auto bytes(Record& value) {
    return std::as_writable_bytes(std::span{&value, 1});
}

void initialization() {
    for (const auto& row : cache_start_cases) {
        model::ObjectPictureRecord expected{}, actual{};
        std::ranges::fill(bytes(expected), std::byte{0x5a});
        actual = expected;
        for (const auto& change :
             std::span(cache_start_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == cache_start_cache);
            bytes(expected)[change.offset] = std::byte{change.value};
        }
        model::initialize_object_pictures(actual);
        OA_CHECK(std::ranges::equal(bytes(actual), bytes(expected)));
    }
}

void sizing() {
    model::ObjectPictures owner;
    model::initialize_object_pictures(owner.record);
    for (const auto& row : cache_size_cases) {
        const auto scale = std::bit_cast<float>(row.scale);
        const auto requested =
            model::object_picture_bytes(row.screen_width, row.screen_height, scale);
        const auto calls = std::span(cache_size_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(calls.size() == 3);
        OA_CHECK(calls[0].called == cache_size_calls_bind);
        OA_CHECK(calls[0].arguments[1].offset == requested);
        OA_CHECK(calls[1].called == cache_size_calls_format);
        OA_CHECK(calls[1].arguments[2].offset == requested);
        OA_CHECK(calls[2].called == cache_size_calls_debug);
        const auto opened =
            model::resize_object_pictures(owner, row.screen_width, row.screen_height, scale);
        OA_CHECK(opened == (requested != 0));
        OA_CHECK(owner.record.capacity == calls[0].arguments[1].offset);
        OA_CHECK(owner.memory.base == owner.blocks.get());
        OA_CHECK(owner.memory.capacity == owner.record.capacity);
    }
}

void blocks() {
    for (const auto& row : cache_block_cases) {
        model::ObjectPictureRecord expected{};
        Picture target{};
        std::ranges::fill(bytes(target), std::byte{0x4b});
        std::array<uint8_t, 16> first{};
        first.fill(0xa5);
        for (const auto& change :
             std::span(cache_block_changes).subspan(row.first_change, row.change_count)) {
            switch (change.buffer) {
            case cache_block_cache:
                bytes(expected)[change.offset] = std::byte{change.value};
                break;
            case cache_block_blocks:
                first[change.offset] = change.value;
                break;
            case cache_block_picture:
                bytes(target)[change.offset] = std::byte{change.value};
                break;
            }
        }
        model::ObjectPictures owner;
        const bool ok =
            model::ui_hud_bind_composite_buffer(owner, static_cast<uint32_t>(row.capacity));
        OA_CHECK(ok == (row.result != 0));
        if (!ok)
            continue;
        const auto calls = std::span(cache_block_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(calls.size() == 2);
        OA_CHECK(calls[0].called == cache_block_calls_allocate);
        OA_CHECK(calls[0].arguments[1].offset == owner.record.capacity);
        OA_CHECK(calls[1].called == cache_block_calls_picture_plane);
        OA_CHECK(calls[1].arguments[1].offset == owner.picture.width);
        OA_CHECK(calls[1].arguments[2].offset == owner.picture.height);
        OA_CHECK(expected.base && expected.cursor == expected.base && expected.composite);
        expected.cursor = expected.base = expected.composite = 1;
        OA_CHECK(std::ranges::equal(bytes(owner.record), bytes(expected)));
        OA_CHECK(
            std::memcmp(
                owner.blocks.get(), first.data(), sizeof(oa::kingdoms::sim::core::cache::CacheBlock)
            ) == 0
        );
        OA_CHECK(owner.picture.key == target.key);
        OA_CHECK(owner.memory.cursor == 0 && owner.memory.held == expected.held);
    }
}

void planes() {
    for (const auto& row : cache_picture_cases) {
        Picture actual{}, expected{};
        std::ranges::fill(bytes(expected), std::byte{0xa5});
        actual = expected;
        for (const auto& change :
             std::span(cache_picture_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == cache_picture_plane);
            bytes(expected)[change.offset] = std::byte{change.value};
        }
        std::unique_ptr<uint8_t[]> pixels;
        model::render_alloc_two_plane_picture(actual, pixels, row.width, row.height);
        OA_CHECK(pixels != nullptr && row.result.buffer == cache_picture_plane);
        const auto& call = cache_picture_calls[row.first_call];
        OA_CHECK(row.call_count == 1 && call.called == cache_picture_calls_allocate);
        OA_CHECK(
            call.arguments[1].offset ==
            static_cast<int64_t>(sizeof(Picture)) + 2LL * actual.width * actual.height
        );
        expected.aux = expected.aux - expected.data + 1;
        expected.data = 1;
        OA_CHECK(std::ranges::equal(bytes(actual), bytes(expected)));
    }
}

/// Rebuild each first plane from the recorded header and pixel buffer.
void check_model_plane(const auto& sample, auto operation) {
    auto pixels = std::to_array(sample.pixels_values);
    auto expected = pixels;
    Picture frame{};
    frame.width = sample.frame_width;
    frame.height = sample.frame_height;
    frame.key = sample.frame_key;
    frame.data = sample.frame_plane.buffer;
    oa::kingdoms::present::core::PictureAccess access{};
    access.context = pixels.data();
    access.resolve = [](void* p, uint32_t) { return static_cast<uint8_t*>(p); };
    operation(frame, access, expected);
    OA_CHECK(pixels == expected);
}

void silhouette() {
    for (const auto& sample : model_ink_cases)
        check_model_plane(sample, [&](const auto& frame, const auto& access, auto& expected) {
            OA_CHECK(frame.data == model_ink_pixels);
            for (const auto& change :
                 std::span(model_ink_changes).subspan(sample.first_change, sample.change_count)) {
                OA_CHECK(change.buffer == model_ink_pixels);
                expected.at(change.offset) = change.value;
            }
            model::render_model_silhouette(frame, static_cast<uint8_t>(sample.ink), access);
        });
}

void packed_rows() {
    for (const auto& sample : pack_model_cases)
        check_model_plane(sample, [&](const auto& frame, const auto& access, auto& expected) {
            OA_CHECK(frame.data == pack_model_pixels);
            OA_CHECK(sample.game_scratch.buffer == pack_model_tile);
            std::array<uint8_t, 1024> tile{}, packed{};
            for (const auto& change :
                 std::span(pack_model_changes).subspan(sample.first_change, sample.change_count)) {
                if (change.buffer == pack_model_tile)
                    packed.at(change.offset) = change.value;
                else {
                    OA_CHECK(change.buffer == pack_model_pixels);
                    expected.at(change.offset) = change.value;
                }
            }
            const auto smaller = model::render_pack_model_picture(frame, access, tile);
            OA_CHECK(static_cast<uint8_t>(smaller) == static_cast<uint8_t>(sample.result));
            OA_CHECK(tile == packed);
            if (!smaller)
                return;
            // Each row reads back as it was, its key wherever no run lies.
            const auto size = static_cast<std::size_t>(frame.width) * frame.height;
            std::vector<uint8_t> unpacked(size, 0xa5);
            model::render_unpack_model_picture(tile, frame.key, frame.width, unpacked);
            const auto& first = sample.pixels_values;
            OA_CHECK(std::equal(unpacked.begin(), unpacked.end(), std::begin(first)));
        });
}

void shimmer() {
    for (const auto& row : build_wave_cases) {
        model::ObjectPictureRecord table{};
        for (size_t i = 0; i < std::size(row.cache_wave); ++i)
            table.shimmer[i] = row.cache_wave[i];
        auto pixels = std::to_array(row.pixels_values);
        auto expected = pixels;
        for (const auto& change :
             std::span(build_wave_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == build_wave_pixels);
            expected.at(change.offset) = change.value;
        }
        Picture frame{};
        frame.width = row.frame_width;
        frame.height = row.frame_height;
        frame.key = row.frame_key;
        OA_CHECK(row.frame_plane.buffer == build_wave_pixels);
        frame.data = 1;
        oa::kingdoms::present::core::PictureAccess access{};
        access.context = pixels.data();
        access.resolve = [](void* p, uint32_t slot) {
            OA_CHECK(slot == 1);
            return static_cast<uint8_t*>(p);
        };
        const auto* image = row.image.buffer == build_wave_frame ? &frame : nullptr;
        model::render_build_shimmer(table, image, row.tick, access);
        OA_CHECK(pixels == expected);
    }
    // Both waves use the low byte of each entry, even with the high bits set.
    for (bool stepped : {false, true}) {
        model::ObjectPictureRecord table{};
        for (int i = 0; i < 256; ++i) {
            const int wave = stepped ? i * 7 + (i >> 7) * 3 : i * 17 + 3;
            table.shimmer[i] = (wave & 0xff) | (0x5a0000 + i * 0x100);
        }
        std::array<uint8_t, 12> pixels{
            0x01, 0x09, 0x7f, 0x00, 0x10, 0xff, 0x20, 0x09, 0x55, 0x02, 0x03, 0x04
        };
        Picture frame{};
        frame.width = 4;
        frame.height = 3;
        frame.key = 9;
        frame.data = 1;
        oa::kingdoms::present::core::PictureAccess access{};
        access.context = pixels.data();
        access.resolve = [](void* p, uint32_t slot) {
            OA_CHECK(slot == 1);
            return static_cast<uint8_t*>(p);
        };
        model::render_build_shimmer(table, &frame, 0x12345, access);
        constexpr std::array<uint8_t, 12> first{
            0x3f, 0x09, 0x82, 0x34, 0x71, 0x23, 0x34, 0x09, 0x23, 0x55, 0x66, 0x98
        };
        constexpr std::array<uint8_t, 12> second{
            0x88, 0x09, 0x47, 0x7f, 0x40, 0x78, 0x7f, 0x09, 0x78, 0x30, 0x37, 0x72
        };
        OA_CHECK(pixels == (stepped ? second : first));
    }
}

/// Compare all bytes in the block store, including slack and the next free header.
void check_cached_planes(const auto& cases, const auto& changes, auto allocate) {
    using namespace oa::kingdoms;
    using sim::core::cache::CacheBlock;
    // The case stores references to the byte buffer and the slot in separate ranges.
    constexpr oa_ref32 store_base = 0x38001000u;
    constexpr oa_ref32 slot_base = 0x38001200u;
    for (const auto& c : cases) {
        model::ObjectPictures owner{};
        std::array<uint8_t, 128> store{};
        store.fill(0xa5);
        const CacheBlock block{
            c.store_user.buffer == c.link.buffer ? slot_base : 0u,
            static_cast<int32_t>(c.store_length)
        };
        std::memcpy(store.data(), &block, sizeof(block));
        owner.memory.capacity = static_cast<int32_t>(c.cache_capacity);
        owner.memory.base = store.data();
        owner.memory.cursor = static_cast<int32_t>(c.cache_next.offset);
        owner.record.base = store_base;
        owner.record.capacity = owner.memory.capacity;
        owner.record.cursor = store_base + static_cast<uint32_t>(c.cache_next.offset);
        auto expected = store;
        auto record = owner.record;
        auto slot = static_cast<oa_ref32>(c.slot_value.offset);
        auto expected_slot = slot ? store_base + slot : 0u;
        for (const auto& change : std::span{changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == c.cache_base.buffer)
                expected.at(change.offset) = change.value;
            else if (change.buffer == c.owner.buffer)
                bytes(record)[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == c.link.buffer);
                bytes(expected_slot)[change.offset] = std::byte{change.value};
            }
        }
        OA_CHECK(allocate(owner, slot, slot_base, c.width, c.height) == c.result);
        OA_CHECK((slot ? slot + store_base : 0u) == expected_slot);
        OA_CHECK(std::ranges::equal(bytes(record), bytes(owner.record)));
        if (slot) {
            auto& image = *reinterpret_cast<Picture*>(store.data() + slot);
            image.data += store_base;
            if (image.aux)
                image.aux += store_base;
        }
        OA_CHECK(store == expected);
    }
}

void check_layer_sizes() {
    using namespace oa::kingdoms;
    namespace core = oa::kingdoms::present::core;
    for (const auto& row : layer_size_cases) {
        model::ObjectPictures owner{};
        constexpr int32_t capacity = 4096;
        // A preceding plane may leave the next cache header at an odd address.
        alignas(uint32_t) std::array<uint8_t, capacity + 1> storage{};
        auto store = std::span{storage}.subspan(1);
        const oa::kingdoms::sim::core::cache::CacheBlock first{0, capacity};
        std::memcpy(store.data(), &first, sizeof(first));
        owner.memory.base = store.data();
        owner.memory.capacity = capacity;
        KingdomsModelLayer layer{}, expected{};
        Picture picture{};
        picture.width = row.frame_w;
        picture.height = row.frame_h;
        picture.data = row.frame_data;
        for (const auto& change :
             std::span{layer_size_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == layer_size_frame)
                bytes(picture)[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == layer_size_layer);
                bytes(expected)[change.offset] = std::byte{change.value};
            }
        }
        const auto calls = std::span{layer_size_calls}.subspan(row.first_call, row.call_count);
        OA_CHECK(calls.size() == 5);
        OA_CHECK(
            calls[0].called == layer_size_calls_holder && calls[1].called == layer_size_calls_enter
        );
        OA_CHECK(
            calls[2].called == layer_size_calls_holder && calls[3].called == layer_size_calls_leave
        );
        const auto& allocation = calls[4];
        OA_CHECK(allocation.arguments[0].buffer == row.game_cache.buffer);
        OA_CHECK(
            allocation.arguments[1].buffer == row.owner.buffer &&
            allocation.arguments[1].offset == offsetof(KingdomsModelLayer, picture)
        );
        KingdomsDrawHolder holder{};
        core::HandlerDrawHooks draw{};
        draw.context = &holder;
        draw.holder = [](void* p) -> KingdomsDrawHolder& {
            return *static_cast<KingdomsDrawHolder*>(p);
        };
        draw.acquire = [](void*, KingdomsDrawHolder& h) {
            ++h.use_count;
            return oa_ref32{1};
        };
        draw.leave = [](void*, KingdomsDrawHolder& h) { --h.use_count; };
        draw.query_value = [](void*, oa_ref32, int32_t key) {
            return core::SoftwareBackend::query_value(key);
        };
        core::PictureAccess access{};

        struct PixelRef {
            const void* address{};
            oa_ref32 slot{};
        } registered{nullptr, row.frame_data};

        access.context = &registered;
        access.refer = [](void* p, const void* address) {
            auto& ref = *static_cast<PixelRef*>(p);
            ref.address = address;
            return ref.slot;
        };
        const auto rect = std::bit_cast<core::PictureRect>(row.box_edges);
        const auto& image = model::render_size_model_layer(
            owner, layer, 1, rect, uint8_t(row.two), row.game_scratch, draw, access
        );
        OA_CHECK(holder.use_count == 0);
        OA_CHECK(
            registered.address ==
            (expected.pixels == row.frame_data ? store.data() + image.data : nullptr)
        );
        OA_CHECK(
            image.width == allocation.arguments[2].offset &&
            image.height == allocation.arguments[3].offset
        );
        OA_CHECK(image.origin_x == picture.origin_x && image.origin_y == picture.origin_y);
        OA_CHECK((image.aux != 0) == (allocation.called == layer_size_calls_pair));
        OA_CHECK(
            expected.picture && layer.picture &&
            store.data() + layer.picture == reinterpret_cast<const uint8_t*>(&image)
        );
        expected.picture = layer.picture;
        OA_CHECK(std::ranges::equal(bytes(layer), bytes(expected)));
    }
}

using namespace oa::kingdoms;
namespace display = oa::kingdoms::present::core;
using QuadWords = std::array<uint32_t, 32>;

/// The four logged vertices of each sprite in call order.
constexpr QuadWords recorded_quads[] = {
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0x42100000u, 0xc1880000u, 0x0u, 0x3f800000u, 0x1ffffffu, 0x0u, 0x0u,        0x0u,
     0x42480000u, 0xc1880000u, 0x0u, 0x3f800000u, 0x1ffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x42480000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0x1ffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x42100000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0x1ffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0x42280000u, 0xc1c80000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x428c0000u, 0xc1c80000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x428c0000u, 0xc0a00000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x42280000u, 0xc0a00000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0x42100000u, 0xc1880000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42480000u, 0xc1880000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x42480000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x42100000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0x3fffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0x3fffffffu, 0x0u, 0x3f22e8bau, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0x3fffffffu, 0x0u, 0x3f22e8bau, 0x3f0e38e4u,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0x3fffffffu, 0x0u, 0x0u,        0x3f0e38e4u},
    {0x42100000u, 0xc1880000u, 0x0u, 0x3f800000u, 0x80ffffffu, 0x0u, 0x0u,        0x0u,
     0x42480000u, 0xc1880000u, 0x0u, 0x3f800000u, 0x80ffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42480000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0x80ffffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x42100000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0x80ffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x4b800000u, 0x4b800000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x4b800004u, 0x4b800000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x4b800004u, 0x4b800003u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x4b800000u, 0x4b800003u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0xcefffc00u, 0x4efffc00u, 0x0u, 0x3f800000u, 0x72ffffffu, 0x0u, 0x0u,        0x0u,
     0xcefffc00u, 0x4efffc00u, 0x0u, 0x3f800000u, 0x72ffffffu, 0x0u, 0x3f600000u, 0x0u,
     0xcefffc00u, 0x4efffc00u, 0x0u, 0x3f800000u, 0x72ffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0xcefffc00u, 0x4efffc00u, 0x0u, 0x3f800000u, 0x72ffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42140000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42140000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x42040000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x42140000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x0u,
     0x42200000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x3f800000u,
     0x42140000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x42040000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42140000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42140000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f2aaaabu,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f2aaaabu},
    {0x42140000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1200000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x3f2aaaabu,
     0x42140000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f2aaaabu},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42100000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42100000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x42040000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x42100000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x421c0000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x421c0000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x42100000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x42040000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42100000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42100000u, 0xc1100000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x42040000u, 0xc1100000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x42100000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x421c0000u, 0xc1300000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x421c0000u, 0xc1100000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x42100000u, 0xc1100000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x0u,        0x0u,
     0x42100000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42100000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x3f800000u, 0x3f555555u,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x0u,        0x3f555555u},
    {0x42100000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x0u,        0x0u,
     0x421c0000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x421c0000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x3f800000u, 0x3f555555u,
     0x42100000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x0u,        0x3f555555u},
    {0x421c0000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x3eaaaaabu, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x3eaaaaabu, 0x3f555555u,
     0x421c0000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xcffffffu, 0x0u, 0x0u,        0x3f555555u},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42200000u, 0xc1200000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x42040000u, 0xc1200000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x42040000u, 0xc1200000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1200000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x3f800000u, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x3f800000u, 0x3f2aaaabu,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0x1effffffu, 0x0u, 0x0u,        0x3f2aaaabu},
    {0x4b800000u, 0x4b800000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x4b800002u, 0x4b800000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x4b800002u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f800000u,
     0x4b800000u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x4b800002u, 0x4b800000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x4b800004u, 0x4b800000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x0u,
     0x4b800004u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x3f800000u,
     0x4b800002u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f800000u},
    {0x4b800000u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x4b800002u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x0u,
     0x4b800002u, 0x4b800003u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f800000u, 0x3f2aaaabu,
     0x4b800000u, 0x4b800003u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f2aaaabu},
    {0x4b800002u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x4b800004u, 0x4b800002u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x0u,
     0x4b800004u, 0x4b800003u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f400000u, 0x3f2aaaabu,
     0x4b800002u, 0x4b800003u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f2aaaabu},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f200000u},
    {0x42100000u, 0xc1880000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42480000u, 0xc1880000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3fe00000u, 0x0u,
     0x42480000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3fe00000u, 0x3fd55555u,
     0x42100000u, 0xc0e00000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3fd55555u},
    {0x42040000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x0u,
     0x42200000u, 0xc1500000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x0u,
     0x42200000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x3f600000u, 0x3f200000u,
     0x42040000u, 0xc1000000u, 0x0u, 0x3f800000u, 0xffffffffu, 0x0u, 0x0u,        0x3f200000u},
};

struct ModelDraw {
    KingdomsDrawHolder holder{};
    std::array<uint8_t, 64> pixels{}, tile{};
    std::span<const ModelQuadCall> calls{};
    size_t next_quad{};

    void check(ModelQuadCalled name, int64_t argument = 0) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return;
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == name);
        if (call.argument_count > 1) {
            OA_CHECK(call.arguments[0].buffer == model_quad_device);
            OA_CHECK(call.arguments[1].offset == argument);
        }
    }
};

void check_model_quads() {
    ModelDraw state{};
    for (size_t i = 0; i < state.pixels.size(); ++i)
        state.pixels[i] = static_cast<uint8_t>(i + 1);
    display::HandlerDrawHooks draw{};
    draw.context = &state;
    draw.holder = [](void* p) -> KingdomsDrawHolder& {
        auto& output = *static_cast<ModelDraw*>(p);
        output.check(model_quad_calls_holder);
        return output.holder;
    };
    draw.acquire = [](void* p, KingdomsDrawHolder& holder) {
        static_cast<ModelDraw*>(p)->check(model_quad_calls_enter);
        ++holder.use_count;
        return oa_ref32{7};
    };
    draw.leave = [](void* p, KingdomsDrawHolder& holder) {
        static_cast<ModelDraw*>(p)->check(model_quad_calls_leave);
        --holder.use_count;
    };
    draw.set_state = [](void* p, oa_ref32 backend, int32_t mode) {
        OA_CHECK(backend == 7);
        static_cast<ModelDraw*>(p)->check(model_quad_calls_state, mode);
    };
    draw.blit_sprite =
        [](void* p, oa_ref32 backend, oa_ref32 handle, const display::HandlerQuad& quad) {
            OA_CHECK(backend == 7);
            auto& output = *static_cast<ModelDraw*>(p);
            output.check(model_quad_calls_sprite, handle);
            OA_CHECK(output.next_quad < std::size(recorded_quads));
            if (output.next_quad < std::size(recorded_quads))
                OA_CHECK(std::bit_cast<QuadWords>(quad) == recorded_quads[output.next_quad++]);
        };
    display::PictureTiles tiles{};
    tiles.context = &state;
    tiles.tile = state.tile;
    tiles.pixels = [](void* p, oa_ref32 source) -> std::span<const uint8_t> {
        OA_CHECK(source == model_quad_pixels);
        return static_cast<ModelDraw*>(p)->pixels;
    };
    tiles.refresh = [](void* p, oa_ref32 backend, oa_ref32 handle) {
        OA_CHECK(backend == 7);
        static_cast<ModelDraw*>(p)->check(model_quad_calls_refresh, handle);
    };
    for (const auto& row : model_quad_cases) {
        state.calls = std::span(model_quad_calls).subspan(row.first_call, row.call_count);
        state.tile.fill(0);
        KingdomsModelLayer layer{};
        layer.width = row.layer_w;
        layer.height = row.layer_h;
        layer.picture = row.layer_picture.buffer;
        layer.picture_width = row.layer_pw;
        layer.picture_height = row.layer_ph;
        layer.detail_divisor = row.layer_scale;
        layer.resource = row.layer_handle;
        layer.uploaded_width = row.layer_tw;
        layer.uploaded_height = row.layer_th;
        layer.uploaded_pixels = row.layer_tile.buffer;
        Picture image{};
        image.origin_x = row.frame_dx;
        image.origin_y = row.frame_dy;
        image.data = row.frame_data.buffer;
        auto expected = layer;
        auto tile = state.tile;
        for (const auto& change :
             std::span(model_quad_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == model_quad_layer)
                bytes(expected)[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == model_quad_tile);
                tile[change.offset] = change.value;
            }
        }
        model::ui_hud_submit_overlay_quad(
            layer,
            layer.resource ? &image : nullptr,
            {row.x, row.y},
            row.alpha,
            row.options_filter != 0,
            draw,
            tiles
        );
        OA_CHECK(state.calls.empty());
        OA_CHECK(state.holder.use_count == 0);
        OA_CHECK(std::ranges::equal(bytes(layer), bytes(expected)));
        OA_CHECK(state.tile == tile);
    }
    OA_CHECK(state.next_quad == std::size(recorded_quads));
}
} // namespace

int main() {
    initialization();
    check_depth_copy();
    sizing();
    blocks();
    planes();
    shimmer();
    silhouette();
    packed_rows();
    check_layer_sizes();
    check_model_quads();
    check_cached_planes(filled_plane_cases, filled_plane_changes, model::ui_hud_alloc_filled_plane);
    check_cached_planes(both_planes_cases, both_planes_changes, model::ui_hud_alloc_two_planes);
    return oa::test::check_exit_status();
}
