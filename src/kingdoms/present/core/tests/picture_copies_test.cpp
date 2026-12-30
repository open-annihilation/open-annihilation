// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's 8-bit rectangle copies and row commands, including padding, transparent pixels
// and the ends of clipped runs.
#include "picture_cases.hpp"

#include "oa/kingdoms/present/core/picture_copies.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/picture_copies_test.txt"
};
} // namespace

namespace {

using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
enum ClippedBuffer : int8_t { clipped_dst, clipped_src, clipped_out, clipped_input };

struct ClippedCase {
    const char* name{};
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    oa::test::Ref dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    oa::test::Ref src_pixels{};
    /// Index into clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clipped_cases = reference_file.cases<ClippedCase, 8>("clipped");
inline const auto& clipped_changes = reference_file.changes<49>("clipped");

enum OverlapClippedBuffer : int8_t { overlap_clipped_dst, overlap_clipped_src, overlap_clipped_out };

struct OverlapClippedCase {
    const char* name{};
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    oa::test::Ref dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    oa::test::Ref src_pixels{};
    /// Index into overlap_clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& overlap_clipped_cases = reference_file.cases<OverlapClippedCase, 1>("overlap_clipped");
inline const auto& overlap_clipped_changes = reference_file.changes<8>("overlap_clipped");


enum WidthsClippedBuffer : int8_t { widths_clipped_dst, widths_clipped_src, widths_clipped_out };

struct WidthsClippedCase {
    const char* name{};
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    oa::test::Ref dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    oa::test::Ref src_pixels{};
    /// Index into widths_clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& widths_clipped_cases = reference_file.cases<WidthsClippedCase, 6>("widths_clipped");
inline const auto& widths_clipped_changes = reference_file.changes<44>("widths_clipped");

enum PlainRowsBuffer : int8_t { plain_rows_out, plain_rows_pos, plain_rows_stream, plain_rows_area };

struct PlainRowsCase {
    const char* name{};
    oa::test::Ref out_arg{};
    int32_t pitch{};
    oa::test::Ref pos_arg{};
    oa::test::Ref stream_arg{};
    oa::test::Ref area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into plain_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& plain_rows_cases = reference_file.cases<PlainRowsCase, 8>("plain_rows");
inline const auto& plain_rows_changes = reference_file.changes<37>("plain_rows");

enum ShortPlainRowsBuffer : int8_t { short_plain_rows_out, short_plain_rows_pos, short_plain_rows_stream, short_plain_rows_area };

struct ShortPlainRowsCase {
    const char* name{};
    oa::test::Ref out_arg{};
    int32_t pitch{};
    oa::test::Ref pos_arg{};
    oa::test::Ref stream_arg{};
    oa::test::Ref area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into short_plain_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& short_plain_rows_cases = reference_file.cases<ShortPlainRowsCase, 1>("short_plain_rows");
inline const auto& short_plain_rows_changes = reference_file.changes<4>("short_plain_rows");

enum PairsBuffer : int8_t { pairs_pos, pairs_stream, pairs_area };

struct PairsCase {
    const char* name{};
    oa::test::Ref out_arg{};
    int32_t pitch{};
    oa::test::Ref pos_arg{};
    oa::test::Ref stream_arg{};
    oa::test::Ref area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into pairs_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& pairs_cases = reference_file.cases<PairsCase, 4>("pairs");
inline const auto& pairs_changes = reference_file.changes<14>("pairs");

enum EdgeRowsBuffer : int8_t { edge_rows_out, edge_rows_pos, edge_rows_stream, edge_rows_area };

struct EdgeRowsCase {
    const char* name{};
    oa::test::Ref out_arg{};
    int32_t pitch{};
    oa::test::Ref pos_arg{};
    oa::test::Ref stream_arg{};
    oa::test::Ref area_arg{};
    int32_t pos_x1{};
    int32_t pos_y1{};
    int32_t pos_x2{};
    int32_t pos_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    /// Index into edge_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& edge_rows_cases = reference_file.cases<EdgeRowsCase, 11>("edge_rows");
inline const auto& edge_rows_changes = reference_file.changes<24>("edge_rows");

enum OutsideBuffer : int8_t { outside_dst, outside_src };

struct OutsideCase {
    const char* name{};
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    oa::test::Ref dst_pixels{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    oa::test::Ref src_pixels{};
};

inline const auto& outside_cases = reference_file.cases<OutsideCase, 6>("outside");

// clang-format on

/// Converts a case's pixel reference to the surface's reference.
template <typename Ref>
core::PictureReference pixel_reference(Ref ref) {
    if (ref.buffer < 0) {
        return static_cast<core::PictureReference>(ref.offset);
    }
    return Buffers::reference(static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset));
}

/// Locates an argument in the case's buffers.
template <typename Ref>
uint8_t* address(Buffers& b, Ref ref) {
    return resolve_reference(&b, pixel_reference(ref));
}

/// Adds a destination whose colours vary with the pixel position.
void add_pixels(Buffers& b, size_t count) {
    b.add(count, 0);
    auto& pixels = b.bytes.back();
    for (size_t i = 0; i < count; ++i) {
        pixels[i] = static_cast<uint8_t>(17 * i + 33);
    }
}

/// Builds the surface a case draws on.
template <typename Case>
core::PictureSurface destination(const Case& c) {
    return {c.dst_width, c.dst_height, c.dst_pitch, pixel_reference(c.dst_pixels)};
}

/// Sets up two surfaces with different pitches and a key on each source row.
template <typename Case>
Buffers surfaces(const Case& c) {
    Buffers b;
    b.add(sizeof(core::PictureSurface), 0);
    b.add(sizeof(core::PictureSurface), 0);
    add_pixels(b, 96);
    b.add(60, 0);
    b.put_hex(
        3,
        0,
        "50ff234e4f0051acaabb"
        "fe23504f4eff2355ccdd"
        "2352230051cb4f4eeeff"
        "12554f4e237aff239988"
    );
    write_record(b, 0, destination(c));
    const core::PictureSurface src{
        c.src_width, c.src_height, c.src_pitch, pixel_reference(c.src_pixels)
    };
    write_record(b, 1, src);
    return b;
}

/// A picture wholly outside the destination needs no pixel storage on either surface.
void check_outside() {
    core::PictureAccess access{};
    access.resolve = [](void*, core::PictureReference ref) -> uint8_t* {
        OA_CHECK(ref != 0);
        return nullptr;
    };
    for (const auto& c : outside_cases) {
        auto dst = destination(c);
        const core::PictureSurface src{
            c.src_width, c.src_height, c.src_pitch, pixel_reference(c.src_pixels)
        };
        core::render_copy_rect_clipped(access, dst, src, c.x, c.y);
    }
}

/// Checks clipped and unclipped copies with and without a colour key.
void check_copies() {
    check_cases(
        "clipped",
        clipped_cases,
        clipped_changes,
        surfaces<ClippedCase>,
        [](Buffers& b, const ClippedCase& c) {
            core::render_copy_rect_clipped(
                access_for(b),
                b.record<core::PictureSurface>(clipped_dst),
                b.record<core::PictureSurface>(clipped_src),
                c.x,
                c.y
            );
        }
    );
}

/// Builds two views of the same pixels, with the destination one byte ahead.
template <typename Case>
Buffers overlap_buffers(const Case& c) {
    Buffers b;
    b.add(sizeof(core::PictureSurface), 0);
    b.add(sizeof(core::PictureSurface), 0);
    add_pixels(b, 32);
    write_record(b, 0, destination(c));
    write_record(
        b,
        1,
        core::PictureSurface{c.src_width, c.src_height, c.src_pitch, pixel_reference(c.src_pixels)}
    );
    return b;
}

template <typename Case, size_t N, typename Change>
void check_overlap(const char* name, const Case (&cases)[N], const Change* changes) {
    check_cases(name, cases, changes, overlap_buffers<Case>, [](Buffers& b, const Case& c) {
        core::render_copy_rect_clipped(
            access_for(b),
            b.record<core::PictureSurface>(0),
            b.record<core::PictureSurface>(1),
            c.x,
            c.y
        );
    });
}

/// Checks copies whose two surfaces share pixels, at every width of a row.
void check_overlaps() {
    check_overlap("overlap clipped", overlap_clipped_cases, overlap_clipped_changes);
    check_overlap("widths clipped", widths_clipped_cases, widths_clipped_changes);
}

/// The streams for cases that vary the commands as well as the clip.
constexpr std::string_view edge_streams[] = {
    "02000c0d02000e390000", // length locates next row
    "02000c0d02000e390000", // start second row
    "000002000a520000",     // empty then fill
    "02000a520000",         // negative column
    "02000a520000",         // last of repeat
    "02000a520000",         // first two repeat
    "05000c010203040000",   // last of literal
    "01000b0000",           // end in skip
    "03000700ce0000",       // skip then single
    "03000100ab0000",       // zero run and literal
    "0100070000",           // exact skip
};

/// Builds a row draw, including draws onto the literal bytes themselves.
template <typename Case>
Buffers row_buffers(const Case& c) {
    Buffers b;
    if constexpr (!std::is_same_v<Case, PairsCase>) {
        add_pixels(b, 112);
    }
    b.add(sizeof(core::PictureRect), 0);
    b.add(27, 0);
    b.add(sizeof(core::PictureRect), 0);
    const auto stream = static_cast<size_t>(c.stream_arg.buffer);
    if constexpr (std::is_same_v<Case, PairsCase>) {
        b.put_hex(stream, 0, "06001001020304050000");
    } else if constexpr (std::is_same_v<Case, EdgeRowsCase>) {
        b.put_hex(stream, 0, edge_streams[&c - edge_rows_cases]);
    } else {
        b.put_hex(
            stream,
            0,
            "09000c4f4eff23070e5103"
            "0000"
            "0a000a500510594eff4f2307"
            "0000"
        );
        if constexpr (std::is_same_v<Case, ShortPlainRowsCase>) {
            b.put16(stream, 0, 2);
        }
    }
    write_record(
        b,
        static_cast<size_t>(c.pos_arg.buffer),
        core::PictureRect{c.pos_x1, c.pos_y1, c.pos_x2, c.pos_y2}
    );
    write_record(
        b,
        static_cast<size_t>(c.area_arg.buffer),
        core::PictureRect{c.area_x1, c.area_y1, c.area_x2, c.area_y2}
    );
    return b;
}

template <typename Case, typename Draw>
bool decode(Buffers& b, const Case& c, Draw draw) {
    auto* out = address(b, c.out_arg);
    const auto& pos = b.record<core::PictureRect>(static_cast<size_t>(c.pos_arg.buffer));
    const auto& area = b.record<core::PictureRect>(static_cast<size_t>(c.area_arg.buffer));
    const auto& stream = b.bytes[static_cast<size_t>(c.stream_arg.buffer)];
    return draw(out, c.pitch, pos, stream, area);
}

/// Checks the bytes of every draw, including literals that cross a row length.
template <typename Case, size_t N, typename Change, typename Draw>
void check_rows(const char* name, const Case (&cases)[N], const Change* changes, Draw draw) {
    check_cases(name, cases, changes, row_buffers<Case>, [draw](Buffers& b, const Case& c) {
        OA_CHECK(decode(b, c, draw));
    });
}

/// The fourth literal is the last byte required, regardless of the row length.
template <typename Case, typename Change, typename Draw>
void check_storage(const Case& c, const Change* changes, Draw draw) {
    auto b = row_buffers(c);
    auto& bytes = b.bytes[static_cast<size_t>(c.stream_arg.buffer)];
    bytes.resize(7);
    const Buffers before = b;
    OA_CHECK(decode(b, c, draw));
    OA_CHECK(matches(before, b, changes, c.first_change, c.change_count));
    while (!bytes.empty()) {
        bytes.pop_back();
        OA_CHECK(!decode(b, c, draw));
    }
}

void check_stream_bounds() {
    const core::PictureRect pos{};
    uint8_t out{};
    const uint8_t fill[] = {1, 0, 2};
    const uint8_t skip[] = {1, 0, 3};
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, fill, pos));
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, skip, {0, 0, 1, 0}));
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, skip, {0, -1, 0, 0}));
    OA_CHECK(!core::gui_blit_encoded_row_data(&out, 1, pos, skip, {0, 1, 0, 1}));
    check_storage(
        short_plain_rows_cases[0], short_plain_rows_changes, core::gui_blit_encoded_row_data
    );
}

} // namespace

/// Checks the 8-bit draws.
void check_picture_copies() {
    check_copies();
    check_overlaps();
    check_outside();
    check_rows("plain rows", plain_rows_cases, plain_rows_changes, core::gui_blit_encoded_row_data);
    check_rows(
        "short plain rows",
        short_plain_rows_cases,
        short_plain_rows_changes,
        core::gui_blit_encoded_row_data
    );
    check_rows("row edges", edge_rows_cases, edge_rows_changes, core::gui_blit_encoded_row_data);
    check_rows("literal pairs", pairs_cases, pairs_changes, core::gui_blit_encoded_row_data);
    check_stream_bounds();
}
