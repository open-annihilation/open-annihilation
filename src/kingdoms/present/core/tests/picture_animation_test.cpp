// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Frame timing, first pictures, scaled copies and row encoding.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/present/drawing/rle.hpp"
#include "oa/present/drawing/sprite.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <fstream>
#include <random>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;
namespace drawing = oa::present::drawing;
namespace bytes = oa::base::bytes;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/picture_animation_test.txt"
};

enum PointerBuffer : int8_t { pointer_cur, pointer_seq };

struct PointerCase {
    oa::test::Ref cursor{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    oa::test::Ref cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    uint32_t result{};
};

inline const auto& pointer_cases = reference_file.cases<PointerCase, 3>("pointer");

enum BindFrameBuffer : int8_t { bind_frame_cur, bind_frame_seq };

struct BindFrameCase {
    oa::test::Ref cursor{};
    oa::test::Ref sequence{};
    int32_t index{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    oa::test::Ref cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    /// Index into bind_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bind_frame_cases = reference_file.cases<BindFrameCase, 5>("bind_frame");
inline const auto& bind_frame_changes = reference_file.changes<23>("bind_frame");

enum StepBuffer : int8_t { step_cur, step_seq };

struct StepCase {
    oa::test::Ref cursor{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    oa::test::Ref cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    int32_t result{};
    /// Index into step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& step_cases = reference_file.cases<StepCase, 7>("step");
inline const auto& step_changes = reference_file.changes<12>("step");

enum ScaledBuffer : int8_t {
    scaled_surface,
    scaled_pic,
    scaled_out,
    scaled_samples,
    scaled_parts,
    scaled_leaf,
    scaled_blend,
    scaled_display,
    scaled_table
};

struct ScaledCase {
    oa::test::Ref target{};
    oa::test::Ref picture{};
    int32_t x{};
    int32_t y{};
    uint32_t sx_low{};
    uint32_t sx_high{};
    uint32_t sy_low{};
    uint32_t sy_high{};
    int32_t surface_pitch{};
    oa::test::Ref surface_data{};
    int32_t surface_clip[4]{};
    uint16_t pic_width{};
    uint16_t pic_height{};
    int16_t pic_ox{};
    int16_t pic_oy{};
    uint8_t pic_children{};
    oa::test::Ref pic_data{};
    uint8_t samples_values[12]{};
    uint8_t samples_left{};
    uint8_t samples_right{};
    oa::test::Ref parts_first{};
    oa::test::Ref parts_second{};
    oa::test::Ref leaf_data{};
    oa::test::Ref blend_data{};
    oa::test::Ref display_alpha{};
    oa::test::Ref current{};
    /// Index into scaled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& scaled_cases = reference_file.cases<ScaledCase, 22>("scaled");
inline const auto& scaled_changes = reference_file.changes<168>("scaled");

enum LengthsBuffer : int8_t { lengths_out, lengths_rows, lengths_pic };

struct LengthsCase {
    oa::test::Ref output{};
    oa::test::Ref picture{};
    uint8_t rows_data[24]{};
    uint16_t pic_width{};
    uint16_t pic_height{};
    uint8_t pic_key{};
    oa::test::Ref pic_data{};
    int32_t emitted{};
    int32_t result{};
    bool emitted_written{};
    int32_t emitted_after{};
    /// Index into lengths_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& lengths_cases = reference_file.cases<LengthsCase, 5>("lengths");
inline const auto& lengths_changes = reference_file.changes<51>("lengths");

/// Applies the changes for one output, leaving sentinels and padding intact.
template <class Case, class Changes, class T>
void apply(const Case& c, const Changes& changes, int buffer, T& out) {
    auto* data = reinterpret_cast<uint8_t*>(&out);
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < sizeof out);
        if (change.offset < sizeof out)
            data[change.offset] = change.value;
    }
}

/// The same sequence buffer backs all six sets of cursor cases.
oa_ref32 sequence_reference() {
    KingdomsFeatureCursor bound{};
    apply(bind_frame_cases[0], bind_frame_changes, bind_frame_cur, bound);
    return bound.sequence;
}

struct Animation {
    oa::formats::gaf::Sequence sequence{};
    KingdomsFeatureCursor initial{};
    KingdomsFeatureCursor cursor{};

    explicit Animation(const auto& c) {
        sequence.repeat_flags = c.seq_flags;
        sequence.frames.resize(c.seq_count);
        const uint16_t delays[] = {c.seq_first, c.seq_second, c.seq_third};
        for (size_t i = 0; i < sequence.frames.size(); ++i)
            sequence.frames[i].duration = delays[i];
        initial.frame = c.cur_index;
        initial.remaining = c.cur_ticks;
        initial.repeat = c.cur_repeat;
        std::ranges::copy(c.cur_padding, initial.block_after_repeat);
        initial.sequence = c.cur_bound.buffer < 0 ? 0 : sequence_reference();
        cursor = initial;
    }

    const oa::formats::gaf::Sequence* resolved() const {
        return initial.sequence ? &sequence : nullptr;
    }

    void check(const KingdomsFeatureCursor& expected) const {
        OA_CHECK(cursor.frame == expected.frame);
        OA_CHECK(cursor.remaining == expected.remaining);
        OA_CHECK(cursor.repeat == expected.repeat);
        OA_CHECK(std::ranges::equal(cursor.block_after_repeat, expected.block_after_repeat));
        OA_CHECK(cursor.sequence == expected.sequence);
    }

    void check(const auto& c, const auto& changes) const {
        auto expected = initial;
        apply(c, changes, c.cursor.buffer, expected);
        check(expected);
    }
};

void check_animation() {
    for (const auto& c : pointer_cases) {
        Animation a(c);
        const auto* frame = render_frame_pointer(a.cursor, a.resolved());
        const uint32_t references[] = {21, 22, 23};
        OA_CHECK((frame ? references[frame - a.sequence.frames.data()] : 0) == c.result);
        a.check(a.initial);
    }
    for (const auto& c : bind_frame_cases) {
        Animation a(c);
        render_bind_frame_sequence(a.cursor, sequence_reference(), a.sequence, c.index);
        a.check(c, bind_frame_changes);
    }
    for (const auto& c : step_cases) {
        Animation a(c);
        const auto advanced = render_step_frame(a.cursor, a.resolved());
        OA_CHECK(static_cast<int32_t>(advanced) == c.result);
        a.check(c, step_changes);
    }
}

/// Joins the two words of one scale argument.
double scale(uint32_t low, uint32_t high) {
    return std::bit_cast<double>((uint64_t{high} << 32) | low);
}

struct Drawing {
    PictureSurface target{};
    Picture leaf{};
    Picture blend{};
    std::array<uint8_t, 54> pixels{};
    std::array<uint8_t, 49152> samples{};
    uint8_t parts[8]{};
    std::array<uint8_t, 65536> alpha{};

    static uint8_t* resolve(void* context, PictureReference ref) {
        auto& d = *static_cast<Drawing*>(context);
        switch (ref) {
        case scaled_out:
            return d.pixels.data();
        case scaled_samples:
            return d.samples.data() + 16384;
        case scaled_parts:
            return d.parts;
        case scaled_leaf:
            return reinterpret_cast<uint8_t*>(&d.leaf);
        case scaled_table:
            return d.alpha.data();
        case scaled_blend:
            return reinterpret_cast<uint8_t*>(&d.blend);
        default:
            OA_CHECK(false);
            return nullptr;
        }
    }
};

void check_scaled() {
    for (const auto& c : scaled_cases) {
        Drawing d;
        CursorDisplay display{};
        display.alpha = static_cast<PictureReference>(c.display_alpha.buffer);
        d.alpha.fill(0x79);
        d.target.width = 7;
        d.target.height = 6;
        d.target.pitch = c.surface_pitch;
        d.target.pixels = static_cast<PictureReference>(c.surface_data.buffer);
        const auto& clip = c.surface_clip;
        d.target.clip = {clip[0], clip[1], clip[2], clip[3]};
        Picture picture{
            c.pic_width,
            c.pic_height,
            c.pic_ox,
            c.pic_oy,
            0,
            0,
            c.pic_children,
            0,
            0,
            static_cast<PictureReference>(c.pic_data.buffer),
            0
        };
        d.leaf = {4, 3, 0, 0, 2, 0, 0, 0, 0, static_cast<PictureReference>(c.leaf_data.buffer), 0};
        d.blend = {
            4, 3, 0, 0, 2, 0, 0, 3, 0, static_cast<PictureReference>(c.blend_data.buffer), 0
        };
        bytes::store_le32(d.parts, static_cast<uint32_t>(c.parts_first.buffer));
        bytes::store_le32(d.parts + 4, static_cast<uint32_t>(c.parts_second.buffer));
        std::copy_n(c.samples_values, 12, d.samples.data() + 16384);
        d.samples[0] = c.samples_left;
        d.samples[32768] = c.samples_right;
        d.pixels.fill(0xa5);
        auto expected = d.pixels;
        apply(c, scaled_changes, scaled_out, expected);
        render_blit_picture_or_children(
            d.target,
            picture,
            c.x,
            c.y,
            scale(c.sx_low, c.sx_high),
            scale(c.sy_low, c.sy_high),
            {&d, Drawing::resolve, nullptr},
            c.pic_children ? &display : nullptr
        );
        OA_CHECK(d.pixels == expected);
    }
}

/// Checks both the row commands and the untouched bytes after them.
void check_encoding(const auto& cases, const auto& changes, auto encode) {
    for (const auto& c : cases) {
        std::array<uint8_t, 80> out{};
        out.fill(0xcc);
        auto expected = out;
        apply(c, changes, 0, expected);
        drawing::RleEncoder encoder{};
        encode(c, encoder, c.output.buffer < 0 ? nullptr : out.data());
        OA_CHECK(out == expected);
    }
}

void check_rows() {
    check_encoding(
        lengths_cases,
        lengths_changes,
        [](const LengthsCase& c, drawing::RleEncoder& encoder, uint8_t* out) {
            Picture picture{};
            picture.width = c.pic_width;
            picture.height = c.pic_height;
            picture.key = c.pic_key;
            picture.data = static_cast<PictureReference>(c.pic_data.buffer);
            auto rows = std::to_array(c.rows_data);
            const PictureAccess access{
                rows.data(),
                [](void* p, PictureReference ref) {
                    OA_CHECK(ref == lengths_rows);
                    return static_cast<uint8_t*>(p);
                },
                nullptr
            };
            encoder.emitted = c.emitted;
            OA_CHECK(render_write_gaf_row_lengths(encoder, out, picture, access) == c.result);
            OA_CHECK(encoder.emitted == (c.emitted_written ? c.emitted_after : c.emitted));
        }
    );
}

// clang-format off
enum DepthKeyBuffer : int8_t { depth_key_picture, depth_key_colour, depth_key_depth };

struct DepthKeyCase {
    const char* name{};
    oa::test::Ref picture_ref{};
    uint8_t threshold{};
    uint16_t picture_size[2]{};
    uint8_t picture_key{};
    oa::test::Ref picture_data{};
    oa::test::Ref picture_aux{};
    uint8_t colour_values[10]{};
    uint8_t depth_values[10]{};
    /// Index into depth_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& depth_key_cases = reference_file.cases<DepthKeyCase, 11>("depth_key");
inline const auto& depth_key_changes = reference_file.changes<56>("depth_key");

// clang-format on

/// Compares every sample, including those above the depth limit.
void check_depth_key() {
    for (const auto& c : depth_key_cases) {
        auto planes = c;
        Picture image{c.picture_size[0], c.picture_size[1]};
        image.key = c.picture_key;
        image.data = depth_key_colour;
        image.aux = depth_key_depth;
        const PictureAccess access{&planes, [](void* owner, PictureReference slot) {
                                       auto& input = *static_cast<DepthKeyCase*>(owner);
                                       return slot == depth_key_colour ? input.colour_values
                                                                       : input.depth_values;
                                   }};
        auto expected = std::to_array(c.colour_values);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = depth_key_changes[c.first_change + i];
            OA_CHECK(change.buffer == depth_key_colour);
            expected.at(change.offset) = change.value;
        }
        render_write_picture_key(image, c.threshold, access);
        OA_CHECK(std::to_array(planes.colour_values) == expected);
        OA_CHECK(std::to_array(planes.depth_values) == std::to_array(c.depth_values));
    }
}

enum KeyStampBuffer : int8_t { key_stamp_source, key_stamp_dest, key_stamp_samples, key_stamp_out };

struct KeyStampCase {
    const char* name{};
    oa::test::Ref mask{};
    oa::test::Ref target{};
    int32_t x{};
    int32_t y{};
    uint16_t source_size[2]{};
    int16_t source_origin[2]{};
    uint8_t source_key{};
    uint8_t source_encoding{};
    oa::test::Ref source_data{};
    oa::test::Ref source_aux{};
    uint16_t dest_size[2]{};
    int16_t dest_origin[2]{};
    uint8_t dest_key{};
    uint8_t dest_encoding{};
    oa::test::Ref dest_data{};
    oa::test::Ref dest_aux{};
    uint8_t samples_values[15]{};
    uint8_t out_values[16]{};
    /// Index into key_stamp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& key_stamp_cases = reference_file.cases<KeyStampCase, 10>("key_stamp");
inline const auto& key_stamp_changes = reference_file.changes<35>("key_stamp");

// clang-format on

/// Check the mask and the whole destination, including the extra row for overhang.
void check_key_stamp() {
    for (const auto& c : key_stamp_cases) {
        auto planes = c;
        const PictureAccess access{&planes, [](void* context, PictureReference ref) {
                                       auto& input = *static_cast<KeyStampCase*>(context);
                                       OA_CHECK(ref == key_stamp_samples || ref == key_stamp_out);
                                       return ref == key_stamp_samples ? input.samples_values
                                                                       : input.out_values;
                                   }};
        Picture source{
            c.source_size[0],
            c.source_size[1],
            c.source_origin[0],
            c.source_origin[1],
            c.source_key,
            c.source_encoding
        };
        Picture dest{
            c.dest_size[0],
            c.dest_size[1],
            c.dest_origin[0],
            c.dest_origin[1],
            c.dest_key,
            c.dest_encoding
        };
        source.data = static_cast<PictureReference>(c.source_data.buffer);
        dest.data = static_cast<PictureReference>(c.dest_data.buffer);
        auto expected = std::to_array(c.out_values);
        apply(c, key_stamp_changes, key_stamp_out, expected);
        drawing::stamp_sprite_mask(access, source, dest, c.x, c.y);
        OA_CHECK(std::to_array(planes.out_values) == expected);
        OA_CHECK(std::to_array(planes.samples_values) == std::to_array(c.samples_values));
    }
}
} // namespace

void check_picture_animation() {
    check_key_stamp();
    check_depth_key();
    check_animation();
    check_scaled();
    check_rows();
}
