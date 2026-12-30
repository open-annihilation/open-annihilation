// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One frame of a ring, a bolt and a beam from recorded cases, and the pixels
// it must give. The software bands (world_draws_test.cpp) and the card
// (full_sprites_test.cpp) both draw it.
#pragma once

#include "world_draws.hpp"

#include "oa/present/effects_shared/effects.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace oa::app::effect_cases {

// clang-format off
inline constexpr oa::test::ReferenceCases effect_primitive_cases_file{"src/totala/app/cases/effect_primitive_cases.txt"};

enum FxRingBuffer : int8_t { fx_ring_frame, fx_ring_centre, fx_ring_label, fx_ring_game, fx_ring_verts, fx_ring_holder, fx_ring_device, fx_ring_methods, fx_ring_fonts, fx_ring_ui };

struct FxRingCase {
    const char* name{};
    oa::test::Ref frame_ref{};
    oa::test::Ref centre_ref{};
    int32_t radius{};
    uint32_t colour{};
    oa::test::Ref label_ref{};
    int32_t place{};
    int32_t frame_x{};
    int32_t frame_z{};
    int32_t centre_x{};
    int32_t centre_y{};
    int32_t centre_z{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_right{};
    int32_t game_bottom{};
    oa::test::Ref device_methods{};
    uint32_t methods_submit{};
    uint32_t methods_state{};
    oa::test::Ref match_slot{};
    /// Index into fx_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fx_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FxRingCalled : uint8_t { fx_ring_calls_ground, fx_ring_calls_allocate, fx_ring_calls_construct, fx_ring_calls_release, fx_ring_calls_holder, fx_ring_calls_acquire, fx_ring_calls_leave, fx_ring_calls_state, fx_ring_calls_submit, fx_ring_calls_fonts, fx_ring_calls_lock, fx_ring_calls_text, fx_ring_calls_unlock };

inline const auto& fx_ring_cases = effect_primitive_cases_file.cases<FxRingCase, 1>("fx_ring");
inline const auto& fx_ring_changes = effect_primitive_cases_file.changes<116>("fx_ring");
inline const auto& fx_ring_calls = effect_primitive_cases_file.calls<FxRingCalled, 4, 33>("fx_ring");


enum FxBoltBuffer : int8_t { fx_bolt_start, fx_bolt_end, fx_bolt_style, fx_bolt_game, fx_bolt_points, fx_bolt_device, fx_bolt_holder };

struct FxBoltCase {
    const char* name{};
    oa::test::Ref arg_start{};
    oa::test::Ref arg_end{};
    oa::test::Ref arg_style{};
    int32_t start_pos[3]{};
    int32_t end_pos[3]{};
    int32_t style_passes{};
    int32_t style_amplitude{};
    uint32_t style_colours[3]{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_clip[4]{};
    oa::test::Ref match_ref{};
    /// Index into fx_bolt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fx_bolt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FxBoltCalled : uint8_t { fx_bolt_calls_alloc, fx_bolt_calls_holder, fx_bolt_calls_enter, fx_bolt_calls_state, fx_bolt_calls_draw, fx_bolt_calls_leave, fx_bolt_calls_blend, fx_bolt_calls_split, fx_bolt_calls_free };

inline const auto& fx_bolt_cases = effect_primitive_cases_file.cases<FxBoltCase, 1>("fx_bolt");
inline const auto& fx_bolt_changes = effect_primitive_cases_file.changes<4>("fx_bolt");
inline const auto& fx_bolt_calls = effect_primitive_cases_file.calls<FxBoltCalled, 4, 17>("fx_bolt");


enum FxBeamBuffer : int8_t { fx_beam_kind, fx_beam_shot, fx_beam_weapon, fx_beam_owner, fx_beam_game, fx_beam_texture, fx_beam_points, fx_beam_device, fx_beam_holder };

struct FxBeamCase {
    const char* name{};
    oa::test::Ref arg_kind{};
    oa::test::Ref arg_shot{};
    int32_t kind_passes{};
    int32_t kind_amplitude{};
    uint32_t kind_colours[3]{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_flags{};
    int32_t shot_live[3]{};
    oa::test::Ref shot_effect{};
    uint32_t shot_ready{};
    uint16_t shot_frame{};
    uint32_t shot_sequence{};
    int32_t weapon_art{};
    int32_t owner_pos[3]{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_clip[4]{};
    uint8_t game_seat{};
    uint32_t game_tick{};
    int32_t game_size[2]{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_stride{};
    int32_t texture_rows{};
    int32_t texture_handle{};
    oa::test::Ref match_ref{};
    /// Index into fx_beam_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fx_beam_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FxBeamCalled : uint8_t { fx_beam_calls_query, fx_beam_calls_inside, fx_beam_calls_seen, fx_beam_calls_frame, fx_beam_calls_sprite, fx_beam_calls_expand, fx_beam_calls_holder, fx_beam_calls_enter, fx_beam_calls_state, fx_beam_calls_draw, fx_beam_calls_leave, fx_beam_calls_alloc, fx_beam_calls_blend, fx_beam_calls_split, fx_beam_calls_free };

inline const auto& fx_beam_cases = effect_primitive_cases_file.cases<FxBeamCase, 1>("fx_beam");
inline const auto& fx_beam_changes = effect_primitive_cases_file.changes<7>("fx_beam");
inline const auto& fx_beam_calls = effect_primitive_cases_file.calls<FxBeamCalled, 4, 19>("fx_beam");

// clang-format on

/// Returns the red, green and blue of a recorded vertex colour.
///
/// @param packed the colour, alpha in the highest byte, then red, green, blue
/// @return the three channels
inline std::array<uint8_t, 3> recorded_rgb(uint32_t packed) {
    return {
        static_cast<uint8_t>((packed >> 16) & 0xffU),
        static_cast<uint8_t>((packed >> 8) & 0xffU),
        static_cast<uint8_t>(packed & 0xffU)
    };
}

/// Returns the bytes a recorded case left in one buffer, 0 where it wrote none.
///
/// @param changes the case's changed bytes
/// @param buffer the buffer
/// @return the bytes, to three past the last one changed
inline std::vector<uint8_t> recorded_bytes(auto const& changes, int8_t buffer) {
    uint32_t last = 0;
    bool any = false;
    for (const auto& change : changes) {
        if (change.buffer != buffer)
            continue;
        last = std::max(last, change.offset);
        any = true;
    }
    OA_CHECK(any);
    std::vector<uint8_t> bytes(any ? static_cast<std::size_t>(last) + 4U : 0U);
    for (const auto& change : changes)
        if (change.buffer == buffer)
            bytes[change.offset] = change.value;
    return bytes;
}

/// The recorded ring, bolt and beam. The ring's points are the positions read
/// from the ring block. The bolt's centre is the two positions read from the
/// bolt block, and its three colours are that case's colours. The beam's quad
/// corners are written below: the block does not carry them.
class RecordedPrimitives {
  public:

    /// Appends the three draws to an empty list, which points at this object's
    /// picture.
    ///
    /// @param list the list
    void append_to(WorldDrawList& list) {
        const std::vector<uint8_t> verts = recorded_bytes(fx_ring_changes, fx_ring_verts);
        // A vertex is 32 bytes. The last one ends at its colour, so the buffer
        // stops there rather than at the next vertex.
        for (std::size_t index = 0; index + 20U <= verts.size(); index += 32U) {
            Placed placed;
            std::memcpy(&placed.x, verts.data() + index, sizeof(placed.x));
            std::memcpy(&placed.y, verts.data() + index + 4U, sizeof(placed.y));
            std::memcpy(&placed.color, verts.data() + index + 16U, sizeof(placed.color));
            if (placed.x == 0.F && placed.y == 0.F && placed.color == 0)
                continue;
            ring_points_.push_back(placed);
        }
        OA_CHECK(ring_points_.size() >= 2 && ring_points_.size() % 2U == 0);
        ring_colour_ = recorded_rgb(ring_points_.front().color);
        OA_CHECK(ring_colour_ == recorded_rgb(fx_ring_cases[0].colour));
        for (const Placed& placed : ring_points_)
            OA_CHECK(recorded_rgb(placed.color) == ring_colour_);

        const std::vector<uint8_t> point_bytes = recorded_bytes(fx_bolt_changes, fx_bolt_points);
        for (std::size_t offset = 0; offset + 8U <= point_bytes.size(); offset += 8U) {
            ScreenPoint point;
            std::memcpy(&point.x, point_bytes.data() + offset, sizeof(point.x));
            std::memcpy(&point.y, point_bytes.data() + offset + 4U, sizeof(point.y));
            if (point.x != 0 || point.y != 0)
                bolt_points_.push_back(point);
        }
        OA_CHECK(bolt_points_.size() == 2);
        bolt_inner_ = recorded_rgb(fx_bolt_cases[0].style_colours[0]);
        bolt_middle_ = recorded_rgb(fx_bolt_cases[0].style_colours[1]);
        bolt_outer_ = recorded_rgb(fx_bolt_cases[0].style_colours[2]);

        // The reference cases do not hold the quad's corners. These four are
        // the horizontal quad, in the order the draw submitted them.
        constexpr float recorded_beam_x[]{5.F, 100.F, 100.F, 5.F};
        constexpr float recorded_beam_y[]{43.F, 43.F, 51.F, 51.F};
        const int32_t recorded_height = fx_beam_cases[0].texture_height;
        const int32_t recorded_half = recorded_height / 2;
        const auto recorded_corners = present::effects::beam_corners(
            {static_cast<int32_t>(recorded_beam_x[0]),
             static_cast<int32_t>(recorded_beam_y[0]) + recorded_half},
            {static_cast<int32_t>(recorded_beam_x[1]),
             static_cast<int32_t>(recorded_beam_y[1]) + recorded_half},
            recorded_height
        );
        for (std::size_t index = 0; index < 4; ++index) {
            OA_CHECK(recorded_corners[index].x == recorded_beam_x[index]);
            OA_CHECK(recorded_corners[index].y == recorded_beam_y[index]);
        }

        beam_picture_.pixels = beam_words.data();
        beam_picture_.width = 1;
        beam_picture_.height = 2;
        for (const Placed& placed : ring_points_) {
            PathPoint path;
            OA_CHECK(placed.x == static_cast<float>(static_cast<int32_t>(placed.x)));
            OA_CHECK(placed.y == static_cast<float>(static_cast<int32_t>(placed.y)));
            path.place = {static_cast<int32_t>(placed.x), static_cast<int32_t>(placed.y)};
            list.path_points.push_back(path);
        }
        RingDraw ring;
        ring.count = static_cast<uint32_t>(list.path_points.size());
        ring.color = ring_colour_;
        list.rings.push_back(ring);
        add_world_draw(list, WorldDrawKind::ring, 0);
        const uint32_t bolt_first = static_cast<uint32_t>(list.path_points.size());
        for (const ScreenPoint& point : bolt_points_) {
            PathPoint path;
            path.place = {point.x, point.y};
            list.path_points.push_back(path);
        }
        BoltDraw bolt;
        bolt.first = bolt_first;
        bolt.count = static_cast<uint32_t>(bolt_points_.size());
        bolt.inner = bolt_inner_;
        bolt.middle = bolt_middle_;
        bolt.outer = bolt_outer_;
        list.bolts.push_back(bolt);
        add_world_draw(list, WorldDrawKind::bolt, 0);
        BeamDraw beam;
        beam.from = {8, 20};
        beam.to = {24, 20};
        beam.picture = &beam_picture_;
        list.beams.push_back(beam);
        add_world_draw(list, WorldDrawKind::beam, 0);
    }

    /// Checks the pixels the three draws must give on black.
    ///
    /// @param at returns the RGB pixel at a column and a row of the frame
    template <class At>
    void check(const At& at) const {
        // Every colour nibble is the high nibble of its channel, and full
        // alpha hides what is under it.
        constexpr std::array<uint8_t, 3> beam_colour{240, 240, 0};
        constexpr std::array<uint8_t, 3> black{0, 0, 0};
        for (const Placed& placed : ring_points_) {
            const auto column = static_cast<int32_t>(placed.x);
            const auto row = static_cast<int32_t>(placed.y);
            OA_CHECK(at(column, row) == ring_colour_);
        }
        const int32_t x0 = bolt_points_[0].x;
        const int32_t x1 = bolt_points_[1].x;
        const int32_t y = bolt_points_[0].y;
        for (int32_t x = std::min(x0, x1); x <= std::max(x0, x1); ++x) {
            OA_CHECK(at(x, y) == bolt_inner_);
            OA_CHECK(at(x, y - 1) == bolt_middle_);
            OA_CHECK(at(x, y + 1) == bolt_middle_);
            OA_CHECK(at(x, y - 2) == bolt_outer_);
            OA_CHECK(at(x, y + 2) == bolt_outer_);
        }
        OA_CHECK(at(x0 - 1, y) == black);
        OA_CHECK(at(x0, y - 3) == black);
        OA_CHECK(at(16, 20) == beam_colour);
        OA_CHECK(at(16, 19) == beam_colour);
        OA_CHECK(at(16, 18) == black);
        OA_CHECK(at(4, 20) == black);
    }

  private:

    struct Placed {
        float x{};
        float y{};
        uint32_t color{};
    };

    struct ScreenPoint {
        int32_t x{};
        int32_t y{};
    };

    static constexpr std::array<uint16_t, 2> beam_words{0xFFF0, 0xFFF0};
    std::vector<Placed> ring_points_;
    std::vector<ScreenPoint> bolt_points_;
    std::array<uint8_t, 3> ring_colour_{};
    std::array<uint8_t, 3> bolt_inner_{};
    std::array<uint8_t, 3> bolt_middle_{};
    std::array<uint8_t, 3> bolt_outer_{};
    PackedPicture beam_picture_{};
};

} // namespace oa::app::effect_cases
