// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brush lifetimes, and the vertices and pixels of flat draws.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/interface_drawing_test.txt"
};

enum AllocColorBuffer : int8_t { alloc_color_obj, alloc_color_colors, alloc_color_fresh };

struct AllocColorCase {
    oa::test::Ref self{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
    oa::test::Ref obj_begin{};
    oa::test::Ref obj_end{};
    oa::test::Ref obj_limit{};
    uint8_t colors_data[15]{};
    int32_t result{};
    /// Index into alloc_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into alloc_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllocColorCalled : uint8_t { alloc_color_calls_alloc, alloc_color_calls_dispose };

inline const auto& alloc_color_cases = reference_file.cases<AllocColorCase, 8>("alloc_color");
inline const auto& alloc_color_changes = reference_file.changes<53>("alloc_color");
inline const auto& alloc_color_calls = reference_file.calls<AllocColorCalled, 1, 4>("alloc_color");

enum FreeColorBuffer : int8_t { free_color_obj, free_color_colors };

struct FreeColorCase {
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref obj_begin{};
    oa::test::Ref obj_end{};
    oa::test::Ref obj_limit{};
    uint8_t colors_data[15]{};
    /// Index into free_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& free_color_cases = reference_file.cases<FreeColorCase, 8>("free_color");
inline const auto& free_color_changes = reference_file.changes<3>("free_color");

enum StartBrushBuffer : int8_t { start_brush_obj };

struct StartBrushCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into start_brush_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& start_brush_cases = reference_file.cases<StartBrushCase, 1>("start_brush");
inline const auto& start_brush_changes = reference_file.changes<17>("start_brush");

enum StopBrushBuffer : int8_t { stop_brush_obj, stop_brush_colors };

struct StopBrushCase {
    oa::test::Ref self{};
    oa::test::Ref obj_begin{};
    oa::test::Ref obj_end{};
    oa::test::Ref obj_limit{};
    /// Index into stop_brush_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stop_brush_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StopBrushCalled : uint8_t { stop_brush_calls_dispose };

inline const auto& stop_brush_cases = reference_file.cases<StopBrushCase, 2>("stop_brush");
inline const auto& stop_brush_changes = reference_file.changes<14>("stop_brush");
inline const auto& stop_brush_calls = reference_file.calls<StopBrushCalled, 1, 2>("stop_brush");

// The draws pass the four vertices on the stack. Each row holds the exact
// words of a corner in the order the renderer receives them.
using CornerWords = std::array<uint32_t, 8>;

// Call tables are owner references. Use distinct handles for each lifetime stage.
constexpr HandlerTables tables{11, 12, 13, 14};

template <class T, class H>
T data_of(const H& object) {
    T data{};
    static_assert(sizeof(data) == sizeof(object.block_after_calls));
    std::memcpy(static_cast<void*>(&data), object.block_after_calls, sizeof data);
    return data;
}

template <class H, class T>
void set_data(H& object, const T& data) {
    static_assert(sizeof(data) == sizeof(object.block_after_calls));
    std::memcpy(object.block_after_calls, &data, sizeof data);
}

template <class T>
bool equal(const T& first, const T& second) {
    return std::memcmp(&first, &second, sizeof(T)) == 0;
}

template <class T, class Changes, class Case>
T changed(T before, const Changes& changes, const Case& row, int buffer) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& item : std::span(changes).subspan(row.first_change, row.change_count))
        if (item.buffer == buffer)
            bytes.at(item.offset) = item.value;
    return std::bit_cast<T>(bytes);
}

struct BrushFixture {
    KingdomsBrushHandler object{};
    ImageBuffers buffers{};
    BrushHandler brush{object, buffers, tables};

    void prepare(const auto& row) {
        if (row.obj_begin.buffer < 0)
            return;
        const auto block = buffers.allocate(static_cast<size_t>(row.obj_limit.offset));
        std::memcpy(buffers.bytes(block).data(), row.colors_data, sizeof row.colors_data);
        set_data(
            object,
            HandlerArray{
                0,
                {},
                block,
                block + static_cast<uint32_t>(row.obj_end.offset),
                block + static_cast<uint32_t>(row.obj_limit.offset)
            }
        );
    }
};

void check_brush_table() {
    for (const auto& row : start_brush_cases) {
        BrushFixture test;
        std::memset(&test.object, 0xab, sizeof test.object);
        auto expected = changed(test.object, start_brush_changes, row, start_brush_obj);
        auto& result = test.brush.construct();
        OA_CHECK(&result == &test.object && row.result.buffer == start_brush_obj);
        OA_CHECK(test.object.calls == 14);
        OA_CHECK(equal(data_of<HandlerArray>(test.object), data_of<HandlerArray>(expected)));
    }
    for (const auto& row : stop_brush_cases) {
        BrushFixture test;
        const auto block = row.obj_begin.buffer < 0 ? 0u : test.buffers.allocate(20);
        set_data(
            test.object,
            HandlerArray{
                0,
                {},
                block,
                block + static_cast<uint32_t>(row.obj_end.offset),
                block + static_cast<uint32_t>(row.obj_limit.offset)
            }
        );
        const auto expected =
            changed(KingdomsBrushHandler{}, stop_brush_changes, row, stop_brush_obj);
        test.brush.destroy();
        OA_CHECK(test.object.calls == 11);
        OA_CHECK(equal(data_of<HandlerArray>(test.object), data_of<HandlerArray>(expected)));
        if (stop_brush_calls[row.first_call].arguments[0].buffer == stop_brush_colors)
            OA_CHECK(test.buffers.allocate(1) == block);
    }
    for (const auto& row : free_color_cases) {
        BrushFixture test;
        test.prepare(row);
        const auto initial = test.object;
        const auto expected =
            changed(std::to_array(row.colors_data), free_color_changes, row, free_color_colors);
        test.brush.free_color(row.index);
        OA_CHECK(equal(initial, test.object));
        const auto list = data_of<HandlerArray>(test.object);
        if (list.begin)
            OA_CHECK(std::ranges::equal(test.buffers.bytes(list.begin), expected));
    }
    for (const auto& row : alloc_color_cases) {
        BrushFixture test;
        test.prepare(row);
        const bool growing = row.call_count != 0;
        std::array<uint8_t, 30> initial{};
        if (!growing)
            std::copy_n(row.colors_data, 15, initial.begin());
        const auto contents = changed(
            initial, alloc_color_changes, row, growing ? alloc_color_fresh : alloc_color_colors
        );
        // Only displacements within a block are meaningful across owners.
        KingdomsBrushHandler before{};
        set_data(
            before,
            HandlerArray{
                0,
                {},
                0,
                static_cast<uint32_t>(row.obj_end.offset),
                static_cast<uint32_t>(row.obj_limit.offset)
            }
        );
        const auto expected =
            data_of<HandlerArray>(changed(before, alloc_color_changes, row, alloc_color_obj));
        OA_CHECK(test.brush.alloc_color(row.red, row.green, row.blue, row.alpha) == row.result);
        const auto list = data_of<HandlerArray>(test.object);
        OA_CHECK(list.end - list.begin == expected.end - expected.begin);
        OA_CHECK(list.capacity - list.begin == expected.capacity - expected.begin);
        if (growing) {
            const auto& allocation = alloc_color_calls[row.first_call];
            OA_CHECK(allocation.called == alloc_color_calls_alloc);
            OA_CHECK(list.capacity - list.begin == allocation.arguments[0].offset);
            if (alloc_color_calls[row.first_call + 1].arguments[0].buffer == alloc_color_colors)
                OA_CHECK(test.buffers.allocate(1) == 1);
        }
        if (list.begin) {
            const auto bytes = test.buffers.bytes(list.begin);
            OA_CHECK(bytes.size() == list.capacity - list.begin);
            OA_CHECK(
                bytes.size() <= contents.size() &&
                std::equal(bytes.begin(), bytes.end(), contents.begin())
            );
        } else
            OA_CHECK(row.result == -1);
    }
}

// The three draw traces use the same sequence of operation identifiers.
// clang-format off
enum CellQuadBuffer : int8_t { cell_quad_device, cell_quad_holder, cell_quad_pixels, cell_quad_box };

struct CellQuadCase {
    const char* name{};
    oa::test::Ref rect{};
    uint32_t colour{};
    int32_t box_left{};
    int32_t box_top{};
    int32_t box_right{};
    int32_t box_bottom{};
    /// Index into cell_quad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cell_quad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CellQuadCalled : uint8_t { cell_quad_calls_holder, cell_quad_calls_enter, cell_quad_calls_query, cell_quad_calls_alloc, cell_quad_calls_bind, cell_quad_calls_state, cell_quad_calls_draw, cell_quad_calls_release, cell_quad_calls_dispose, cell_quad_calls_leave };

inline const auto& cell_quad_cases = reference_file.cases<CellQuadCase, 8>("cell_quad");
inline const auto& cell_quad_changes = reference_file.changes<37>("cell_quad");
inline const auto& cell_quad_calls = reference_file.calls<CellQuadCalled, 6, 104>("cell_quad");

// clang-format on

// clang-format off
enum DragLineBuffer : int8_t { drag_line_device, drag_line_holder };

struct DragLineCase {
    const char* name{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    uint32_t colour{};
    /// Index into drag_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DragLineCalled : uint8_t { drag_line_calls_holder, drag_line_calls_enter, drag_line_calls_state, drag_line_calls_leave, drag_line_calls_property, drag_line_calls_batch };
using DragLineCall = oa::test::Call<DragLineCalled, 4>;

inline const auto& drag_line_cases = reference_file.cases<DragLineCase, 8>("drag_line");
inline const auto& drag_line_calls = reference_file.calls<DragLineCalled, 4, 64>("drag_line");

// clang-format on

/// The submitted vertex words, including the untextured line endpoints.
constexpr CornerWords solid_vertices[]{
    {0xc0400000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x40400000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x40400000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xc0400000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41300000u, 0x41a80000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xc2480000u, 0x41a80000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xc2480000u, 0x41900000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41300000u, 0x41900000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x440dc000u, 0x40e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41100000u, 0x40e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41100000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x440dc000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0xcf000000u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x4f000000u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x4f000000u, 0xc3998000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xcf000000u, 0xc3998000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x428e0000u, 0x44480000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42f20000u, 0x44480000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42f20000u, 0x44548000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x428e0000u, 0x44548000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41f80000u, 0x40a00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xc1d80000u, 0x40a00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xc1d80000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41f80000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x437a0000u, 0x43890000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x43c88000u, 0x43890000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x43c88000u, 0x42f40000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x437a0000u, 0x42f40000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
};
constexpr CornerWords drag_vertices[]{
    {0xc0400000u, 0xc0000000u, 0, 0x3f800000u, 0xff800000u, 0, 0, 0},
    {0x40400000u, 0x40800000u, 0, 0x3f800000u, 0xff800000u, 0, 0, 0},
    {0x41300000u, 0x41a80000u, 0, 0x3f800000u, 0xff008000u, 0, 0, 0},
    {0xc2480000u, 0x41900000u, 0, 0x3f800000u, 0xff008000u, 0, 0, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0x80000000u, 0, 0, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0x80000000u, 0, 0, 0},
    {0x440dc000u, 0x40e00000u, 0, 0x3f800000u, 0x7fffffffu, 0, 0, 0},
    {0x41100000u, 0xc1000000u, 0, 0x3f800000u, 0x7fffffffu, 0, 0, 0},
    {0xcf000000u, 0x4b800000u, 0, 0x3f800000u, 0x89abcdefu, 0, 0, 0},
    {0x4f000000u, 0xc3998000u, 0, 0x3f800000u, 0x89abcdefu, 0, 0, 0},
    {0x428e0000u, 0x44480000u, 0, 0x3f800000u, 0, 0, 0, 0},
    {0x42f20000u, 0x44548000u, 0, 0x3f800000u, 0, 0, 0, 0},
    {0x41f80000u, 0x40a00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xc1d80000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x437a0000u, 0x43890000u, 0, 0x3f800000u, 0x4836756au, 0, 0, 0},
    {0x43c88000u, 0x42f40000u, 0, 0x3f800000u, 0x4836756au, 0, 0, 0},
};

// clang-format off
enum SceneNodeBuffer : int8_t { scene_node_device, scene_node_holder, scene_node_frame, scene_node_binding, scene_node_source, scene_node_pixels, scene_node_game, scene_node_tile, scene_node_refs, scene_node_child, scene_node_other };

struct SceneNodeCase {
    const char* name{};
    oa::test::Ref pic{};
    int32_t x{};
    int32_t y{};
    int32_t shadow{};
    int32_t fade{};
    int32_t alpha{};
    uint16_t frame_w{};
    uint16_t frame_h{};
    int16_t frame_dx{};
    int16_t frame_dy{};
    uint8_t frame_encoding{};
    uint8_t frame_count{};
    uint8_t frame_mode{};
    oa::test::Ref frame_binding{};
    oa::test::Ref frame_list{};
    uint32_t binding_handle{};
    int32_t binding_w{};
    int32_t binding_h{};
    oa::test::Ref binding_source{};
    oa::test::Ref source_pixels{};
    oa::test::Ref game_tile{};
    oa::test::Ref refs_a{};
    oa::test::Ref refs_b{};
    uint16_t child_w{};
    uint16_t child_h{};
    int16_t child_dx{};
    int16_t child_dy{};
    uint8_t child_encoding{};
    uint8_t child_mode{};
    oa::test::Ref child_binding{};
    uint16_t other_w{};
    uint16_t other_h{};
    int16_t other_dx{};
    int16_t other_dy{};
    uint8_t other_encoding{};
    uint8_t other_mode{};
    oa::test::Ref other_binding{};
    oa::test::Ref match{};
    /// Index into scene_node_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scene_node_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SceneNodeCalled : uint8_t { scene_node_calls_holder, scene_node_calls_enter, scene_node_calls_state, scene_node_calls_leave, scene_node_calls_property, scene_node_calls_batch, scene_node_calls_key, scene_node_calls_refresh, scene_node_calls_sprite };
using SceneNodeCall = oa::test::Call<SceneNodeCalled, 4>;

inline const auto& scene_node_cases = reference_file.cases<SceneNodeCase, 24>("scene_node");
inline const auto& scene_node_changes = reference_file.changes<89>("scene_node");
inline const auto& scene_node_calls = reference_file.calls<SceneNodeCalled, 4, 263>("scene_node");

/// Vertex words submitted by each recorded quad and fan.
constexpr CornerWords scene_vertices[]{
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f22e8bau, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f22e8bau, 0x3f0e38e4u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f0e38e4u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x4b800000u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x4b800004u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x4b800004u, 0x4b800003u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x4b800000u, 0x4b800003u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3fd55555u},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3fd55555u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42140000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42140000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0x3f800000u},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42140000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f2aaaabu},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f2aaaabu},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0x3f2aaaabu},
    {0x42140000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f2aaaabu},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x421c0000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x421c0000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42100000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x421c0000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x421c0000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42100000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42100000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f555555u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f555555u},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x421c0000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x421c0000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f555555u},
    {0x42100000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f555555u},
    {0x421c0000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3eaaaaabu, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3eaaaaabu, 0x3f555555u},
    {0x421c0000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f555555u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f2aaaabu},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f2aaaabu},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3ec00000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0x3ec00000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3ec00000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3ec00000u},
};
// clang-format on

enum class DrawOp {
    holder,
    enter,
    query,
    allocate,
    bind,
    state,
    draw,
    release,
    dispose,
    leave,
    property,
    batch,
    key,
    refresh
};

DrawOp operation(SceneNodeCalled call) {
    constexpr DrawOp order[]{
        DrawOp::holder,
        DrawOp::enter,
        DrawOp::state,
        DrawOp::leave,
        DrawOp::property,
        DrawOp::batch,
        DrawOp::key,
        DrawOp::refresh,
        DrawOp::draw
    };
    return order[call];
}

/// The line has its own shorter list of drawing operations.
DrawOp operation(DragLineCalled call) {
    constexpr DrawOp order[]{
        DrawOp::holder, DrawOp::enter, DrawOp::state, DrawOp::leave, DrawOp::property, DrawOp::batch
    };
    return order[call];
}

template <class T>
DrawOp operation(T call) {
    return static_cast<DrawOp>(call);
}

template <class Call>
struct Renderer {
    std::span<const Call> calls{};
    std::span<const CornerWords> vertices{};
    KingdomsDrawHolder holder{};
    std::array<uint8_t, 12> pixels{};
    size_t pixel_bytes{};
    oa_ref32 device{};
    oa_ref32 surface{};
    int32_t depth{1};

    Call take(DrawOp kind) {
        if (calls.empty()) {
            OA_CHECK(false);
            return {};
        }
        const auto next = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(operation(next.called) == kind);
        return next;
    }

    static Renderer& get(void* context) { return *static_cast<Renderer*>(context); }

    static KingdomsDrawHolder& current(void* context) {
        auto& r = get(context);
        r.take(DrawOp::holder);
        return r.holder;
    }

    static oa_ref32 acquire(void* context, KingdomsDrawHolder& value) {
        auto& r = get(context);
        OA_CHECK(&value == &r.holder);
        const auto call = r.take(DrawOp::enter);
        r.device = static_cast<uint32_t>(call.result.buffer);
        value.backend = r.device;
        value.use_count++;
        value.flag = 1;
        return value.backend;
    }

    Call use(oa_ref32 backend, DrawOp operation) {
        const auto call = take(operation);
        OA_CHECK(backend == device && backend == static_cast<uint32_t>(call.arguments[0].buffer));
        OA_CHECK(holder.use_count == depth);
        return call;
    }

    static int32_t query(void* context, oa_ref32 backend, int32_t key) {
        const auto call = get(context).use(backend, DrawOp::query);
        OA_CHECK(call.arguments[1].offset == key);
        return static_cast<int32_t>(call.result.offset);
    }

    static oa_ref32 bind(
        void* context,
        oa_ref32 backend,
        int32_t format,
        int32_t w,
        int32_t h,
        std::span<const uint16_t> samples,
        int32_t flags
    ) {
        auto& r = get(context);
        const auto call = r.use(backend, DrawOp::bind);
        OA_CHECK(call.arguments[1].offset == format);
        OA_CHECK(call.arguments[2].offset == w);
        OA_CHECK(call.arguments[3].offset == h);
        OA_CHECK(call.arguments[5].offset == flags);
        OA_CHECK(samples.size_bytes() == r.pixel_bytes);
        OA_CHECK(samples.size_bytes() <= r.pixels.size());
        if (!samples.empty() && samples.size_bytes() <= r.pixels.size())
            std::memcpy(r.pixels.data(), samples.data(), samples.size_bytes());
        r.surface = static_cast<uint32_t>(call.result.offset);
        return r.surface;
    }

    static void state(void* context, oa_ref32 backend, int32_t mode) {
        const auto call = get(context).use(backend, DrawOp::state);
        OA_CHECK(call.arguments[1].offset == mode);
    }

    static void draw(void* context, oa_ref32 backend, oa_ref32 handle, const HandlerQuad& quad) {
        auto& r = get(context);
        const auto call = r.use(backend, DrawOp::draw);
        OA_CHECK(call.arguments[1].offset == handle);
        r.check_vertices(quad);
    }

    static void property(void* context, oa_ref32 backend, int32_t stage, oa_ref32 texture) {
        const auto call = get(context).use(backend, DrawOp::property);
        OA_CHECK(call.arguments[1].offset == stage);
        OA_CHECK(call.arguments[2].offset == texture);
    }

    static void lines(
        void* context, oa_ref32 backend, int32_t primitive, std::span<const HandlerVertex> batch
    ) {
        auto& r = get(context);
        const auto call = r.use(backend, DrawOp::batch);
        OA_CHECK(call.arguments[1].offset == primitive);
        OA_CHECK(call.arguments[3].offset == static_cast<int64_t>(batch.size()));
        r.check_vertices(batch);
    }

    void check_vertices(std::span<const HandlerVertex> batch) {
        for (const auto& v : batch) {
            if (vertices.empty()) {
                OA_CHECK(false);
                return;
            }
            OA_CHECK(std::bit_cast<CornerWords>(v) == vertices.front());
            vertices = vertices.subspan(1);
        }
    }

    static void release(void* context, oa_ref32 backend, oa_ref32& handle) {
        auto& r = get(context);
        r.use(backend, DrawOp::release);
        OA_CHECK(handle == r.surface);
        handle = 0;
    }

    static void leave(void* context, KingdomsDrawHolder& value) {
        auto& r = get(context);
        OA_CHECK(&value == &r.holder);
        r.take(DrawOp::leave);
        value.use_count--;
        value.flag = value.use_count != 0;
    }

    HandlerDrawHooks hooks() {
        return {this, current, acquire, query, bind, state, draw, release, leave};
    }
};

template <class Cases, class Calls>
void check_draws(
    const Cases& cases,
    const Calls& calls,
    const auto& changes,
    int buffer,
    std::span<const CornerWords> corners,
    auto draw
) {
    using Call = std::remove_cvref_t<decltype(calls[0])>;
    for (const auto& row : cases) {
        // Allocation and disposal belong to the recorded trace only. Check its buffer
        // identities here, then compare the observable renderer calls and actual pixel span.
        std::vector<Call> operations;
        size_t pixel_bytes = 0;
        for (const auto& call : std::span(calls).subspan(row.first_call, row.call_count)) {
            const auto kind = static_cast<DrawOp>(call.called);
            if (kind == DrawOp::allocate) {
                OA_CHECK(call.result.buffer == buffer);
                pixel_bytes = static_cast<size_t>(call.arguments[0].offset);
            } else if (kind == DrawOp::dispose) {
                OA_CHECK(call.arguments[0].buffer == buffer);
            } else {
                if (kind == DrawOp::bind)
                    OA_CHECK(call.arguments[4].buffer == buffer);
                operations.push_back(call);
            }
        }
        Renderer<Call> renderer{operations, corners};
        renderer.pixel_bytes = pixel_bytes;
        const auto expected = changed(renderer.pixels, changes, row, buffer);
        draw(row, renderer.hooks());
        OA_CHECK(renderer.calls.empty());
        OA_CHECK(renderer.holder.use_count == 0 && !renderer.holder.flag);
        OA_CHECK(renderer.pixels == expected);
        corners = renderer.vertices;
    }
    OA_CHECK(corners.empty());
}

void check_scene_pictures() {
    using Device = Renderer<SceneNodeCall>;

    struct Store {
        PictureTexture binding{};
        PictureSurface source{};
        std::array<uint8_t, 64> pixels{};
        std::array<oa_ref32, 2> refs{};
        Picture child{};
        Picture other{};
        Device* device{};
    };

    std::span<const CornerWords> vertices{scene_vertices};
    for (const auto& c : scene_node_cases) {
        Device device{std::span{scene_node_calls}.subspan(c.first_call, c.call_count), vertices};
        device.depth = c.frame_count ? 2 : 1;
        Store store{};
        store.device = &device;
        const auto ref = [](oa::test::Ref slot) -> oa_ref32 {
            return slot.buffer < 0 ? static_cast<oa_ref32>(slot.offset)
                                   : static_cast<oa_ref32>(slot.buffer);
        };
        store.binding = {c.binding_handle, c.binding_w, c.binding_h, ref(c.binding_source)};
        store.source.pixels = ref(c.source_pixels);
        std::iota(store.pixels.begin(), store.pixels.end(), uint8_t{1});
        store.refs = {ref(c.refs_a), ref(c.refs_b)};
        store.child = {
            c.child_w,
            c.child_h,
            c.child_dx,
            c.child_dy,
            0,
            c.child_encoding,
            0,
            c.child_mode,
            ref(c.child_binding)
        };
        store.other = {
            c.other_w,
            c.other_h,
            c.other_dx,
            c.other_dy,
            0,
            c.other_encoding,
            0,
            c.other_mode,
            ref(c.other_binding)
        };
        Picture frame{
            c.frame_w,
            c.frame_h,
            c.frame_dx,
            c.frame_dy,
            0,
            c.frame_encoding,
            c.frame_count,
            c.frame_mode,
            ref(c.frame_binding),
            ref(c.frame_list)
        };
        ScenePictures scene{};
        scene.access.context = &store;
        scene.access.resolve = [](void* context, oa_ref32 slot) -> uint8_t* {
            auto& active = *static_cast<Store*>(context);
            switch (slot) {
            case scene_node_refs:
                return reinterpret_cast<uint8_t*>(active.refs.data());
            case scene_node_child:
                return reinterpret_cast<uint8_t*>(&active.child);
            case scene_node_other:
                return reinterpret_cast<uint8_t*>(&active.other);
            case scene_node_binding:
                return reinterpret_cast<uint8_t*>(&active.binding);
            default:
                OA_CHECK(false);
                return nullptr;
            }
        };
        std::array<uint8_t, 64> tile{};
        auto expected = tile;
        for (const auto& change :
             std::span{scene_node_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == c.game_tile.buffer);
            expected[change.offset] = change.value;
        }
        scene.tiles.context = &store;
        scene.tiles.tile = tile;
        scene.tiles.picture = [](void* context, oa_ref32 slot) -> const PictureSurface& {
            OA_CHECK(slot == scene_node_source);
            return static_cast<Store*>(context)->source;
        };
        scene.tiles.pixels = [](void* context, oa_ref32 slot) -> std::span<const uint8_t> {
            OA_CHECK(slot == scene_node_pixels);
            return static_cast<Store*>(context)->pixels;
        };
        scene.tiles.refresh = [](void* context, oa_ref32 backend, oa_ref32 handle) {
            auto& active = *static_cast<Store*>(context);
            const auto call = active.device->use(backend, DrawOp::refresh);
            OA_CHECK(handle == call.arguments[1].offset);
        };
        scene.draw.context = &device;
        scene.draw.holder = Device::current;
        scene.draw.acquire = Device::acquire;
        scene.draw.leave = Device::leave;
        scene.draw.set_state = Device::state;
        scene.draw.bind = Device::property;
        scene.draw.lines = Device::lines;
        scene.draw.blit_sprite = Device::draw;
        scene.key = [](void* context, oa_ref32 backend, uint32_t colour) {
            const auto call = Device::get(context).use(backend, DrawOp::key);
            OA_CHECK(colour == call.arguments[1].offset);
        };
        ui_hud_draw_scene_node(
            scene,
            frame,
            {c.x, c.y},
            static_cast<uint8_t>(c.shadow),
            c.fade,
            static_cast<uint32_t>(c.alpha)
        );
        OA_CHECK(device.calls.empty());
        OA_CHECK(device.holder.use_count == 0 && !device.holder.flag);
        OA_CHECK(tile == expected);
        vertices = device.vertices;
    }
    OA_CHECK(vertices.empty());
}

void check_shapes() {
    check_scene_pictures();
    check_draws(
        cell_quad_cases,
        cell_quad_calls,
        cell_quad_changes,
        cell_quad_pixels,
        solid_vertices,
        [](const auto& row, HandlerDrawHooks hooks) {
            ui_hud_draw_cell_quad(
                hooks, {row.box_left, row.box_top, row.box_right, row.box_bottom}, row.colour
            );
        }
    );
    std::span<const CornerWords> vertices{drag_vertices};
    for (const auto& row : drag_line_cases) {
        using Line = Renderer<DragLineCall>;
        Line renderer{std::span{drag_line_calls}.subspan(row.first_call, row.call_count), vertices};
        HandlerDrawHooks hooks{};
        hooks.context = &renderer;
        hooks.holder = Line::current;
        hooks.acquire = Line::acquire;
        hooks.leave = Line::leave;
        hooks.set_state = Line::state;
        hooks.bind = Line::property;
        hooks.lines = Line::lines;
        render_draw_marker_line(hooks, {row.left, row.top}, {row.right, row.bottom}, row.colour);
        OA_CHECK(renderer.calls.empty());
        OA_CHECK(renderer.holder.use_count == 0 && !renderer.holder.flag);
        vertices = renderer.vertices;
    }
    OA_CHECK(vertices.empty());
}

} // namespace

void check_interface_drawing() {
    check_shapes();
    check_brush_table();
}
