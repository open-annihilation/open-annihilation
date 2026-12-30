// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clipped runs, pointer samples, cursor buffers and owned surfaces.
#include "picture_cases.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/present/drawing/cursor.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/sprites_test.txt"};

enum SpanRowsBuffer : int8_t { span_rows_pixels, span_rows_dst, span_rows_rows, span_rows_src };

struct SpanRowsCase {
    const char* name{};
    oa::test::Ref pixels_arg{};
    int32_t pitch{};
    oa::test::Ref dst_arg{};
    oa::test::Ref rows_arg{};
    oa::test::Ref src_arg{};
    int32_t dst_edges[4]{};
    uint8_t rows_data[36]{};
    int32_t src_edges[4]{};
    /// Index into span_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& span_rows_cases = reference_file.cases<SpanRowsCase, 31>("span_rows");
inline const auto& span_rows_changes = reference_file.changes<176>("span_rows");

enum WideRowsBuffer : int8_t { wide_rows_pixels, wide_rows_dst, wide_rows_rows, wide_rows_src };

struct WideRowsCase {
    const char* name{};
    oa::test::Ref pixels_arg{};
    int32_t pitch{};
    oa::test::Ref dst_arg{};
    oa::test::Ref rows_arg{};
    oa::test::Ref src_arg{};
    int32_t dst_edges[4]{};
    uint8_t rows_data[268]{};
    int32_t src_edges[4]{};
    /// Index into wide_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& wide_rows_cases = reference_file.cases<WideRowsCase, 2>("wide_rows");
inline const auto& wide_rows_changes = reference_file.changes<11>("wide_rows");

enum RestoreSampleBuffer : int8_t { restore_sample_display, restore_sample_sample };

struct RestoreSampleCase {
    oa::test::Ref sample_arg{};
    int32_t display_sample[6]{};
    int32_t sample_words[6]{};
    oa::test::Ref current{};
    /// Index into restore_sample_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& restore_sample_cases = reference_file.cases<RestoreSampleCase, 1>("restore_sample");
inline const auto& restore_sample_changes = reference_file.changes<17>("restore_sample");

enum HidePointerBuffer : int8_t { hide_pointer_display, hide_pointer_screen, hide_pointer_back, hide_pointer_capture, hide_pointer_composed, hide_pointer_pic, hide_pointer_frame, hide_pointer_saved, hide_pointer_fresh, hide_pointer_mixed, hide_pointer_ink };

struct HidePointerCase {
    const char* name{};
    int32_t display_sample[6]{};
    oa::test::Ref display_active{};
    int32_t display_hide{};
    oa::test::Ref display_picture{};
    int32_t display_old[2]{};
    oa::test::Ref display_back{};
    oa::test::Ref display_capture{};
    oa::test::Ref display_composed{};
    int32_t display_threaded{};
    int32_t display_enabled{};
    int32_t screen_dims[3]{};
    oa::test::Ref screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    int32_t back_dims[3]{};
    oa::test::Ref back_data{};
    int16_t back_origin[2]{};
    int32_t back_clip[4]{};
    int32_t capture_dims[3]{};
    oa::test::Ref capture_data{};
    int16_t capture_origin[2]{};
    int32_t capture_clip[4]{};
    int32_t composed_dims[3]{};
    oa::test::Ref composed_data{};
    int16_t composed_origin[2]{};
    int32_t composed_clip[4]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    oa::test::Ref pic_data{};
    oa::test::Ref pic_aux{};
    uint8_t frame_pixels[35]{};
    uint8_t saved_pixels[12]{};
    uint8_t ink_pixels[12]{};
    oa::test::Ref current{};
    /// Index into hide_pointer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& hide_pointer_cases = reference_file.cases<HidePointerCase, 7>("hide_pointer");
inline const auto& hide_pointer_changes = reference_file.changes<48>("hide_pointer");

enum MovePointerBuffer : int8_t { move_pointer_display, move_pointer_screen, move_pointer_back, move_pointer_capture, move_pointer_composed, move_pointer_pic, move_pointer_frame, move_pointer_saved, move_pointer_fresh, move_pointer_mixed, move_pointer_ink };

enum ReleaseSurfaceBuffer : int8_t { release_surface_surface };

struct ReleaseSurfaceCase {
    oa::test::Ref surface_arg{};
    uint32_t surface_flags{};
    int32_t surface_dims[3]{};
    oa::test::Ref surface_pixels{};
    /// Index into release_surface_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseSurfaceCalled : uint8_t { release_surface_calls_release };

inline const auto& release_surface_cases = reference_file.cases<ReleaseSurfaceCase, 7>("release_surface");
inline const auto& release_surface_calls = reference_file.calls<ReleaseSurfaceCalled, 1, 3>("release_surface");

enum ReadClipBuffer : int8_t { read_clip_surface, read_clip_out };

struct ReadClipCase {
    oa::test::Ref surface_arg{};
    oa::test::Ref out_arg{};
    int32_t surface_edges[4]{};
    oa::test::Ref result{};
    /// Index into read_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& read_clip_cases = reference_file.cases<ReadClipCase, 4>("read_clip");
inline const auto& read_clip_changes = reference_file.changes<64>("read_clip");

enum TreeBuffer : int8_t { tree_screen, tree_frame, tree_pic, tree_parts, tree_a, tree_b, tree_ink, tree_tint, tree_rows, tree_display, tree_alpha, tree_light, tree_gray };

struct TreeCase {
    const char* name{};
    oa::test::Ref screen_arg{};
    oa::test::Ref pic_arg{};
    int32_t x{};
    int32_t y{};
    uint32_t leaf{};
    int32_t screen_dims[3]{};
    oa::test::Ref screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    oa::test::Ref pic_data{};
    oa::test::Ref parts_first{};
    oa::test::Ref parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    oa::test::Ref a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    oa::test::Ref b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    oa::test::Ref display_active{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    int32_t display_xy[2]{};
    oa::test::Ref display_picture{};
    oa::test::Ref current{};
    /// Index into tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& tree_cases = reference_file.cases<TreeCase, 9>("tree");
inline const auto& tree_changes = reference_file.changes<48>("tree");

enum TrimBuffer : int8_t { trim_src, trim_dst, trim_clip };

struct TrimCase {
    oa::test::Ref src_arg{};
    oa::test::Ref dst_arg{};
    oa::test::Ref clip_arg{};
    int32_t src_edges[4]{};
    int32_t dst_edges[4]{};
    int32_t clip_edges[4]{};
    /// Index into trim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& trim_cases = reference_file.cases<TrimCase, 3>("trim");
inline const auto& trim_changes = reference_file.changes<24>("trim");

enum ViewBuffer : int8_t { view_target, view_pic, view_ink };

struct ViewCase {
    oa::test::Ref target_arg{};
    oa::test::Ref pic_arg{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    oa::test::Ref pic_data{};
    /// Index into view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& view_cases = reference_file.cases<ViewCase, 1>("view");
inline const auto& view_changes = reference_file.changes<45>("view");

enum DescribeBuffer : int8_t { describe_target, describe_plane };

struct DescribeCase {
    oa::test::Ref target_arg{};
    int32_t width{};
    int32_t height{};
    int32_t pitch{};
    oa::test::Ref plane_arg{};
    /// Index into describe_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& describe_cases = reference_file.cases<DescribeCase, 1>("describe");
inline const auto& describe_changes = reference_file.changes<45>("describe");

// clang-format on

/// Reads all four edges without normalising an inverted rectangle.
void check_clip() {
    for (const auto& c : read_clip_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(16, 0xab);
        auto& source = b.record<core::PictureSurface>(read_clip_surface);
        source.clip = {
            c.surface_edges[0], c.surface_edges[1], c.surface_edges[2], c.surface_edges[3]
        };
        const Buffers before = b;
        auto& out = b.record<core::PictureRect>(read_clip_out);
        const auto* result = core::surface_clip(source, out, access_for(b));
        OA_CHECK(result == &b.record<core::PictureRect>(static_cast<size_t>(c.result.buffer)));
        OA_CHECK(matches(before, b, read_clip_changes, c.first_change, c.change_count));
    }
}

/// Makes a rectangle from the four edges of a case.
core::PictureRect edges(const int32_t (&values)[4]) {
    return {values[0], values[1], values[2], values[3]};
}

/// Checks every byte, including the padding between successive rows.
template <class Cases, class Changes>
void check_rows(const Cases& cases, const Changes& changes) {
    for (const auto& c : cases) {
        Buffers b;
        b.add(108, 0xcc);
        const Buffers before = b;
        core::render_blit_span_row(
            b.bytes.front(), c.pitch, edges(c.dst_edges), c.rows_data, edges(c.src_edges)
        );
        OA_CHECK(matches(before, b, changes, c.first_change, c.change_count));
    }
}

/// Stops at incomplete headers and rows, and at the end of either buffer.
void check_short_buffers() {
    constexpr uint8_t rows[]{128, 3, 0, 1, 45};
    uint8_t out[4]{};
    const core::PictureRect corner{};
    for (size_t i = 0; i < sizeof(rows); ++i) {
        core::render_blit_span_row(out, 2, corner, {rows, i}, corner);
        OA_CHECK(out[0] == 0);
    }
    core::render_blit_span_row(out, 2, {2, 0, 2, 0}, rows, corner);
    core::render_blit_span_row(out, 2, {0, 2, 0, 2}, rows, corner);
    // A partial last row cannot hold the destination pitch.
    core::render_blit_span_row({out, 3}, 2, {0, 1, 0, 1}, rows, corner);
    core::render_blit_span_row(out, 2, {0, -1, 0, -1}, rows, corner);
    core::render_blit_span_row(out, 2, {-1, 0, 0, 0}, rows, corner);
    constexpr uint8_t short_literal[]{3, 0, 2, 99};
    core::render_blit_span_row(out, 2, corner, short_literal, {0, 0, 1, 0});
    OA_CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] == 0);
    // A complete literal must fit in the writable span, including the initial skip.
    constexpr uint8_t long_literal[]{4, 1, 2, 17, 31};
    core::render_blit_span_row({out, 2}, 2, corner, long_literal, {0, 0, 2, 0});
    OA_CHECK(out[1] == 0 && out[2] == 0);
}

/// Restores the six input words without interpreting the event.
core::CursorSample sample(const int32_t (&words)[6]) {
    core::CursorSample result{};
    std::memcpy(static_cast<void*>(&result), words, sizeof(words));
    return result;
}

/// Checks both sides of a sample copy.
template <class Cases, class Changes, class Copy>
void check_samples(const Cases& cases, const Changes& changes, Copy copy) {
    for (const auto& c : cases) {
        Buffers b;
        b.add(296, 0);
        b.add(24, 0);
        auto& d = b.record<core::CursorDisplay>(0);
        d.sample = sample(c.display_sample);
        auto& event = b.record<core::CursorSample>(1);
        event = sample(c.sample_words);
        const Buffers before = b;
        copy(d, event);
        OA_CHECK(matches(before, b, changes, c.first_change, c.change_count));
    }
}

/// Converts a case reference into a handle for the picture store.
template <class Ref>
uint32_t handle(const Ref& ref) {
    return ref.buffer < 0 ? 0
                          : Buffers::reference(
                                static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset)
                            );
}

/// Describes a surface without changing its previous clip.
template <class Ref>
core::PictureSurface surface(
    const int32_t (&dims)[3], const Ref& data, const int16_t (&origin)[2], const int32_t (&clip)[4]
) {
    return {dims[0], dims[1], dims[2], handle(data), 0, 0, origin[0], origin[1], edges(clip), 0};
}

/// Makes a picture with the case's placement, drawing mode and data reference.
template <class Ref>
core::Picture make_picture(
    const uint16_t (&size)[2],
    const int16_t (&origin)[2],
    uint8_t key,
    uint8_t encoding,
    uint8_t children,
    uint8_t mode,
    const Ref& data
) {
    return {
        size[0], size[1], origin[0], origin[1], key, encoding, children, mode, 0, handle(data), 0
    };
}

/// Sets up the complete picture tree. With a forced leaf the clip exposes
/// the row of pixels following the two child references.
template <class Case>
Buffers picture_buffers(const Case& c) {
    Buffers b;
    b.add(48, 0);
    b.add(32, 0);
    b.add(24, 0);
    b.add(12, 0);
    b.add(24, 0);
    b.add(24, 0);
    b.add(8, 0);
    b.add(3, 0);
    b.add(16, 0);
    b.add(296, 0);
    b.add(4096, 0);
    b.add(4096, 0);
    b.add(256, 0);
    write_record(
        b, tree_screen, surface(c.screen_dims, c.screen_data, c.screen_origin, c.screen_clip)
    );
    std::memcpy(b.bytes[tree_frame].data(), c.frame_pixels, sizeof(c.frame_pixels));
    write_record(
        b,
        tree_pic,
        make_picture(
            c.pic_size,
            c.pic_origin,
            c.pic_key,
            c.pic_encoding,
            c.pic_children,
            c.pic_mode,
            c.pic_data
        )
    );
    write_record(
        b,
        tree_a,
        make_picture(c.a_size, c.a_origin, c.a_key, c.a_encoding, c.a_children, c.a_mode, c.a_data)
    );
    write_record(
        b,
        tree_b,
        make_picture(c.b_size, c.b_origin, c.b_key, c.b_encoding, c.b_children, c.b_mode, c.b_data)
    );
    b.put_ref(tree_parts, 0, c.parts_first);
    b.put_ref(tree_parts, 4, c.parts_second);
    std::memcpy(b.bytes[tree_parts].data() + 8, c.parts_tail, sizeof(c.parts_tail));
    std::memcpy(b.bytes[tree_ink].data(), c.ink_pixels, sizeof(c.ink_pixels));
    std::memcpy(b.bytes[tree_tint].data(), c.tint_pixels, sizeof(c.tint_pixels));
    std::memcpy(b.bytes[tree_rows].data(), c.rows_pixels, sizeof(c.rows_pixels));
    auto& display = b.record<core::CursorDisplay>(tree_display);
    display.active = handle(c.display_active);
    display.alpha = handle(c.display_alpha);
    display.light = handle(c.display_light);
    display.gray = handle(c.display_gray);
    display.sample.x = c.display_xy[0];
    display.sample.y = c.display_xy[1];
    display.picture = handle(c.display_picture);
    fill_table(b, tree_alpha, Table::alpha);
    fill_table(b, tree_light, Table::light);
    fill_table(b, tree_gray, Table::gray);
    // Only the first sixteen rows of each two-index table have colours.
    b.bytes[tree_alpha].resize(65536);
    b.bytes[tree_light].resize(65536);
    return b;
}

/// Supplies the alternating rows of the root picture or its keyed child.
std::span<const uint8_t> picture_runs(void* context, uint32_t data) {
    auto& b = *static_cast<Buffers*>(context);
    OA_CHECK(resolve_reference(&b, data) == b.bytes[tree_rows].data());
    return b.bytes[tree_rows];
}

/// Exercises each drawing mode on the same display, including its row padding.
void check_pictures() {
    check_cases(
        "tree", tree_cases, tree_changes, picture_buffers<TreeCase>, [](Buffers& b, const auto& c) {
            core::render_blit_frame_tree(
                b.record<core::PictureSurface>(tree_screen),
                b.record<core::Picture>(tree_pic),
                c.x,
                c.y,
                c.leaf,
                access_for(b),
                b.record<core::CursorDisplay>(tree_display),
                {&b, nullptr, picture_runs}
            );
        }
    );
}

/// Checks the pixel reference separately because the store assigns its own handles.
template <class Case, class Change>
void check_description(
    const Buffers& before, Buffers& b, const Case& c, const Change* changes, uint32_t pixels
) {
    OA_CHECK(b.record<core::PictureSurface>(0).pixels == pixels);
    constexpr size_t start = offsetof(core::PictureSurface, pixels);
    OA_CHECK(matches(
        before,
        b,
        changes,
        c.first_change,
        c.change_count,
        {{0, start, start + sizeof(core::PictureReference)}}
    ));
}

/// Checks both kinds of surface, including flag preservation, origins and pitch.
void check_surfaces() {
    for (const auto& c : describe_cases) {
        Buffers b;
        b.add(48, 0xfe);
        const auto& target = b.bytes[describe_target];
        OA_CHECK(refer_to(&b, target.data() + target.size()) == 0);
        b.add(40, 0);
        const Buffers before = b;
        core::init_surface(
            b.record<core::PictureSurface>(describe_target),
            c.width,
            c.height,
            c.pitch,
            b.bytes[describe_plane].data(),
            access_for(b)
        );
        check_description(before, b, c, describe_changes, handle(c.plane_arg));
    }
    for (const auto& c : view_cases) {
        Buffers b;
        b.add(48, 0xfe);
        b.add(24, 0);
        b.add(8, 0);
        write_record(
            b,
            view_pic,
            make_picture(
                c.pic_size,
                c.pic_origin,
                c.pic_key,
                c.pic_encoding,
                c.pic_children,
                c.pic_mode,
                c.pic_data
            )
        );
        const Buffers before = b;
        core::surface_from_sprite(
            b.record<core::PictureSurface>(view_target),
            b.record<core::Picture>(view_pic),
            access_for(b)
        );
        check_description(before, b, c, view_changes, handle(c.pic_data));
    }
}

/// Checks the paired clip adjustments and an unclipped copy between unequal pitches.
void check_rectangles() {
    for (const auto& c : trim_cases) {
        Buffers b;
        for (int i = 0; i < 3; ++i)
            b.add(16, 0);
        write_record(b, trim_src, edges(c.src_edges));
        write_record(b, trim_dst, edges(c.dst_edges));
        write_record(b, trim_clip, edges(c.clip_edges));
        const Buffers before = b;
        core::trim_to_clip(
            b.record<core::PictureRect>(trim_src),
            b.record<core::PictureRect>(trim_dst),
            b.record<core::PictureRect>(trim_clip)
        );
        OA_CHECK(matches(before, b, trim_changes, c.first_change, c.change_count));
    }
}

/// Builds the display and planes of a cursor case.
template <class Case>
Buffers cursor_buffers(const Case& c) {
    Buffers b;
    b.add(296, 0);
    for (int i = 0; i < 4; ++i)
        b.add(48, 0);
    b.add(24, 0);
    b.add(35, 0);
    b.add(12, 0);
    b.add(12, 0xdd);
    b.add(12, 0xaa);
    b.add(12, 0);
    auto& display = b.record<core::CursorDisplay>(move_pointer_display);
    display.active = handle(c.display_active);
    display.sample = sample(c.display_sample);
    display.hide_count = c.display_hide;
    display.picture = handle(c.display_picture);
    display.saved_x = c.display_old[0];
    display.saved_y = c.display_old[1];
    display.backing = handle(c.display_back);
    display.capture = handle(c.display_capture);
    display.composed = handle(c.display_composed);
    display.threaded = c.display_threaded;
    display.enabled = c.display_enabled;
    write_record(
        b,
        move_pointer_screen,
        surface(c.screen_dims, c.screen_data, c.screen_origin, c.screen_clip)
    );
    write_record(
        b, move_pointer_back, surface(c.back_dims, c.back_data, c.back_origin, c.back_clip)
    );
    write_record(
        b,
        move_pointer_capture,
        surface(c.capture_dims, c.capture_data, c.capture_origin, c.capture_clip)
    );
    write_record(
        b,
        move_pointer_composed,
        surface(c.composed_dims, c.composed_data, c.composed_origin, c.composed_clip)
    );
    auto& picture = b.record<core::Picture>(move_pointer_pic);
    picture.width = c.pic_size[0];
    picture.height = c.pic_size[1];
    picture.origin_x = c.pic_origin[0];
    picture.origin_y = c.pic_origin[1];
    picture.key = c.pic_key;
    picture.encoding = c.pic_encoding;
    picture.data = handle(c.pic_data);
    picture.aux = handle(c.pic_aux);
    std::memcpy(b.bytes[move_pointer_frame].data(), c.frame_pixels, sizeof(c.frame_pixels));
    std::memcpy(b.bytes[move_pointer_saved].data(), c.saved_pixels, sizeof(c.saved_pixels));
    std::memcpy(b.bytes[move_pointer_ink].data(), c.ink_pixels, sizeof(c.ink_pixels));
    return b;
}

namespace drawing = oa::present::drawing;

/// Subtracts screen coordinates with 32-bit wraparound.
int32_t apart(int32_t position, int32_t origin) {
    return static_cast<int32_t>(static_cast<uint32_t>(position) - static_cast<uint32_t>(origin));
}

/// Resolves a picture or surface of the cursor display.
template <class T>
T& cursor_record(const core::PictureAccess& access, core::PictureReference reference) {
    return *reinterpret_cast<T*>(access.resolve(access.context, reference));
}

// The recorded hides of the drawn cursor run on the shared restore_under.
// What the display keeps around it (its hide count and the kept place) is
// written out here.

/// Counts one more hide; the first puts the kept pixels back on the screen.
void hide_cursor(core::CursorDisplay& display, const core::PictureAccess& access) {
    constexpr int32_t worker_draws = 1;
    if (display.threaded == worker_draws)
        return;
    const int32_t previous = display.hide_count;
    display.hide_count = static_cast<int32_t>(static_cast<uint32_t>(previous) + 1u);
    if (previous != 0)
        return;
    const auto& saved = cursor_record<core::PictureSurface>(access, display.backing);
    auto screen =
        drawing::plane_of(access, cursor_record<core::PictureSurface>(access, display.active));
    drawing::restore_under(
        screen,
        drawing::plane_of(access, saved),
        apart(display.saved_x, saved.origin_x),
        apart(display.saved_y, saved.origin_y)
    );
}

/// Checks cursor draws and restores on the active display.
void check_active() {
    check_cases(
        "hide",
        hide_pointer_cases,
        hide_pointer_changes,
        [](const auto& c) { return cursor_buffers(c); },
        [](Buffers& b, const auto&) {
            hide_cursor(b.record<core::CursorDisplay>(hide_pointer_display), access_for(b));
        }
    );
}

/// Frees only blocks the surface owns.
void check_release() {
    for (const auto& c : release_surface_cases) {
        // A seven by three image and its header share one allocation.
        auto* block =
            static_cast<core::PictureSurface*>(std::malloc(sizeof(core::PictureSurface) + 21));
        OA_CHECK(block != nullptr);
        if (!block)
            continue;
        *block = {};
        block->width = c.surface_dims[0];
        block->height = c.surface_dims[1];
        block->pitch = c.surface_dims[2];
        block->pixels = handle(c.surface_pixels);
        block->flags = c.surface_flags;
        const bool released =
            core::release_picture_surface(c.surface_arg.buffer < 0 ? nullptr : block);
        const bool owns_block = c.call_count == 1 && release_surface_calls[c.first_call].called ==
                                                         release_surface_calls_release;
        OA_CHECK(released == owns_block);
        if (!released)
            std::free(block);
    }
}
} // namespace

void check_sprites() {
    check_pictures();
    check_surfaces();
    check_rectangles();
    check_rows(span_rows_cases, span_rows_changes);
    check_rows(wide_rows_cases, wide_rows_changes);
    check_short_buffers();
    check_samples(restore_sample_cases, restore_sample_changes, core::restore_cursor_sample);
    check_active();
    check_clip();
    check_release();
}
