// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture masks, inclusive depth tests and clipped draws of raw pictures and their children.
#include "picture_cases.hpp"
#include "oa/kingdoms/present/core/scaled_pictures.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <iterator>

namespace {
using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/scaled_pictures_test.txt"};

enum ClearPixelsBuffer : int8_t { clear_pixels_picture, clear_pixels_pixels, clear_pixels_mask };

struct ClearPixelsCase {
    const char* name{};
    oa::test::Ref image{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    uint8_t picture_key{};
    oa::test::Ref picture_data{};
    oa::test::Ref picture_aux{};
    /// Index into clear_pixels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_pixels_cases = reference_file.cases<ClearPixelsCase, 4>("clear_pixels");
inline const auto& clear_pixels_changes = reference_file.changes<13>("clear_pixels");

enum BluePixelsBuffer : int8_t { blue_pixels_picture, blue_pixels_pixels, blue_pixels_mask, blue_pixels_display, blue_pixels_table };

struct BluePixelsCase {
    const char* name{};
    oa::test::Ref image{};
    uint8_t limit{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    uint8_t picture_key{};
    oa::test::Ref picture_data{};
    oa::test::Ref picture_aux{};
    oa::test::Ref display_blue{};
    oa::test::Ref current{};
    /// Index into blue_pixels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& blue_pixels_cases = reference_file.cases<BluePixelsCase, 7>("blue_pixels");
inline const auto& blue_pixels_changes = reference_file.changes<21>("blue_pixels");

enum StretchBuffer : int8_t { stretch_surface, stretch_picture, stretch_out, stretch_pixels, stretch_children, stretch_first, stretch_second, stretch_display, stretch_table };

enum BlendBuffer : int8_t { blend_surface, blend_picture, blend_out, blend_pixels, blend_children, blend_first, blend_second, blend_display, blend_table };

struct BlendCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref image{};
    int32_t x{};
    int32_t y{};
    uint32_t sx_lo{};
    uint32_t sx_hi{};
    uint32_t sy_lo{};
    uint32_t sy_hi{};
    int32_t surface_pitch{};
    oa::test::Ref surface_data{};
    int32_t surface_clip[4]{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    int16_t picture_ox{};
    int16_t picture_oy{};
    uint8_t picture_key{};
    uint8_t picture_encoding{};
    uint8_t picture_count{};
    oa::test::Ref picture_data{};
    oa::test::Ref children_refs[2]{};
    oa::test::Ref first_data{};
    oa::test::Ref second_data{};
    oa::test::Ref display_alpha{};
    oa::test::Ref current{};
    /// Index into blend_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& blend_cases = reference_file.cases<BlendCase, 30>("blend");
inline const auto& blend_changes = reference_file.changes<96>("blend");

// clang-format on

constexpr uint8_t ink[] = {7, 0, 200, 1, 255, 7, 3, 14, 11, 9, 7, 101};

/// Resolves a case's buffer number and displacement into a picture reference.
core::PictureReference reference(auto ref) {
    if (ref.buffer < 0)
        return static_cast<core::PictureReference>(ref.offset);
    return Buffers::reference(static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset));
}

/// Sets up the raw picture and the four guard bytes after its last row.
template <typename Case>
Buffers picture_buffers(const Case& c) {
    Buffers b;
    b.add(sizeof(core::Picture), 0);
    b.add(16, 0xcd);
    b.add(12, 0);
    auto& picture = b.record<core::Picture>(clear_pixels_picture);
    picture.width = c.picture_width;
    picture.height = c.picture_height;
    picture.key = c.picture_key;
    picture.data = reference(c.picture_data);
    picture.aux = reference(c.picture_aux);
    std::ranges::copy(ink, b.bytes[static_cast<size_t>(c.picture_data.buffer)].begin());
    return b;
}

/// Empty pictures have no planes to resolve.
core::PictureAccess pixel_access(Buffers& b, const auto& c) {
    return c.picture_width && c.picture_height ? access_for(b) : core::PictureAccess{};
}

/// Adds the depth plane and a blue table with distinct entries.
Buffers blue_buffers(const BluePixelsCase& c) {
    Buffers b = picture_buffers(c);
    b.bytes[blue_pixels_mask] = {2, 1, 3, 4, 2, 3, 0, 255, 254, 4, 3, 1};
    b.add(sizeof(core::CursorDisplay), 0);
    b.add(256, 0);
    b.record<core::CursorDisplay>(blue_pixels_display).blue = reference(c.display_blue);
    for (size_t i = 0; i < 256; ++i)
        b.bytes[blue_pixels_table][i] = static_cast<uint8_t>(255 - i);
    return b;
}

/// Builds the padded surface, picture, two overlapping children and asymmetric blend table.
template <typename Case>
Buffers draw_buffers(const Case& c) {
    Buffers b;
    b.add(sizeof(core::PictureSurface), 0);
    b.add(sizeof(core::Picture), 0);
    b.add(56, 0x45);
    b.add(24, 0);
    b.add(8, 0);
    b.add(sizeof(core::Picture), 0);
    b.add(sizeof(core::Picture), 0);
    b.add(sizeof(core::CursorDisplay), 0);
    b.add(65536, 0);

    auto& surface = b.record<core::PictureSurface>(stretch_surface);
    surface.pitch = c.surface_pitch;
    surface.pixels = reference(c.surface_data);
    const auto& clip = c.surface_clip;
    surface.clip = {clip[0], clip[1], clip[2], clip[3]};
    auto& picture = b.record<core::Picture>(static_cast<size_t>(c.image.buffer));
    picture.width = c.picture_width;
    picture.height = c.picture_height;
    picture.origin_x = c.picture_ox;
    picture.origin_y = c.picture_oy;
    picture.key = c.picture_key;
    picture.encoding = c.picture_encoding;
    picture.child_count = c.picture_count;
    picture.data = reference(c.picture_data);

    const uint8_t background[] = {3, 2, 1, 7, 5, 0, 200, 12};
    std::ranges::copy(background, b.bytes[stretch_out].begin());
    auto& pixels = b.bytes[static_cast<size_t>(c.first_data.buffer)];
    std::ranges::copy(ink, pixels.begin());
    const uint8_t tail[] = {4, 2, 6, 12, 13, 15, 8, 0, 11, 6, 200, 1};
    std::ranges::copy(tail, pixels.begin() + std::size(ink));
    b.put_ref(stretch_children, 0, c.children_refs[0]);
    b.put_ref(stretch_children, 4, c.children_refs[1]);
    auto& first = b.record<core::Picture>(static_cast<size_t>(c.children_refs[0].buffer));
    first = {3, 2, 0, 0, 7, 2, 0, 0, 0, reference(c.first_data), 0};
    auto& second = b.record<core::Picture>(static_cast<size_t>(c.children_refs[1].buffer));
    second = {3, 2, 1, 0, 7, 2, 0, 255, 0, reference(c.second_data), 0};
    auto& display = b.record<core::CursorDisplay>(static_cast<size_t>(c.current.buffer));
    display.alpha = reference(c.display_alpha);
    fill_table(b, static_cast<size_t>(c.display_alpha.buffer), Table::alpha);
    return b;
}

/// Combines the two words of a scale factor without rounding it.
double scale(uint32_t lo, uint32_t hi) {
    return std::bit_cast<double>((uint64_t{hi} << 32) | lo);
}

/// Runs a picture draw, keeping both scale factors independent.
template <auto Draw, typename Case>
void draw(Buffers& b, const Case& c) {
    auto* target = c.target.buffer < 0
                       ? nullptr
                       : &b.record<core::PictureSurface>(static_cast<size_t>(c.target.buffer));
    const auto access = c.picture_data.buffer < 0 ? core::PictureAccess{} : access_for(b);
    Draw(
        target,
        b.record<core::Picture>(static_cast<size_t>(c.image.buffer)),
        c.x,
        c.y,
        scale(c.sx_lo, c.sx_hi),
        scale(c.sy_lo, c.sy_hi),
        access,
        b.record<core::CursorDisplay>(static_cast<size_t>(c.current.buffer))
    );
}

// clang-format off
enum ReduceColourBuffer : int8_t { reduce_colour_source, reduce_colour_target, reduce_colour_inplane, reduce_colour_outplane, reduce_colour_display, reduce_colour_table };

struct ReduceColourCase {
    const char* name{};
    oa::test::Ref source_ref{};
    oa::test::Ref target_ref{};
    uint16_t source_width{};
    uint16_t source_height{};
    uint8_t source_key{};
    oa::test::Ref source_data{};
    oa::test::Ref source_aux{};
    uint16_t target_width{};
    uint16_t target_height{};
    uint8_t target_key{};
    oa::test::Ref target_data{};
    oa::test::Ref target_aux{};
    uint8_t inplane_data[32]{};
    uint8_t outplane_data[8]{};
    oa::test::Ref display_alpha{};
    uint8_t table_rows[64]{};
    uint8_t table_pairs[4]{};
    oa::test::Ref active{};
    /// Index into reduce_colour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& reduce_colour_cases = reference_file.cases<ReduceColourCase, 16>("reduce_colour");
inline const auto& reduce_colour_changes = reference_file.changes<128>("reduce_colour");

// clang-format on

/// Compares the complete colour plane for all combinations of transparent samples.
void check_reduction() {
    for (auto c : reduce_colour_cases) {
        const core::PictureAccess pixels{&c, [](void* ptr, core::PictureReference ref) {
                                             auto& test = *static_cast<ReduceColourCase*>(ptr);
                                             return ref == reduce_colour_inplane
                                                        ? test.inplane_data
                                                        : test.outplane_data;
                                         }};
        core::Picture source{c.source_width, c.source_height};
        source.key = c.source_key;
        source.data = reduce_colour_inplane;
        core::Picture target{c.target_width, c.target_height};
        target.data = reduce_colour_outplane;
        auto expected = std::to_array(c.outplane_data);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = reduce_colour_changes[c.first_change + i];
            OA_CHECK(change.buffer == reduce_colour_outplane);
            expected.at(change.offset) = change.value;
        }
        std::array<uint8_t, 65536> alpha{};
        alpha.fill(0x61);
        std::copy_n(c.table_rows, 64, alpha.data());
        std::copy_n(c.table_pairs, 4, alpha.data() + 258);
        core::render_halve_picture(source, target, pixels, alpha);
        OA_CHECK(std::to_array(c.outplane_data) == expected);
    }
}
} // namespace

void check_scaled_pictures() {
    check_reduction();

    check_cases(
        "clear",
        clear_pixels_cases,
        clear_pixels_changes,
        picture_buffers<ClearPixelsCase>,
        [](Buffers& b, const ClearPixelsCase& c) {
            core::render_clear_nonkey_pixels(
                b.record<core::Picture>(static_cast<size_t>(c.image.buffer)), pixel_access(b, c)
            );
        }
    );
    check_cases(
        "blue",
        blue_pixels_cases,
        blue_pixels_changes,
        blue_buffers,
        [](Buffers& b, const BluePixelsCase& c) {
            auto* image = c.image.buffer < 0
                              ? nullptr
                              : &b.record<core::Picture>(static_cast<size_t>(c.image.buffer));
            core::render_remap_picture(
                image,
                c.limit,
                pixel_access(b, c),
                b.record<core::CursorDisplay>(static_cast<size_t>(c.current.buffer))
            );
        }
    );
    check_cases(
        "blend",
        blend_cases,
        blend_changes,
        draw_buffers<BlendCase>,
        draw<core::render_blit_picture_blended, BlendCase>
    );
}
