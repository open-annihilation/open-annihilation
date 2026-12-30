// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map's three marker sets, their order, positions, clipping and frames on
// the large and small maps, against recorded cases.

#include "oa/boneyards/kingdoms_crusades_markers.hpp"
#include "oa/boneyards/kingdoms_meta_map.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_crusades;
namespace meta = oa::boneyards::kingdoms_ui_screens_by_meta;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/boneyards/kingdoms/crusades/tests/cases/markers_test.txt"};

enum FiresBuffer : int8_t { fires_console, fires_parcel, fires_panel, fires_list };

struct FiresCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    oa::test::Ref console_panel{};
    oa::test::Ref console_pieces[4]{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_owner{};
    uint8_t parcel_count{};
    int32_t parcel_step{};
    oa::test::Ref panel_frames{};
    int32_t panel_handle{};
    oa::test::Ref list_land{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    uint8_t result{};
    /// Index into fires_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FiresCalled : uint8_t { fires_calls_place, fires_calls_activity };

inline const auto& fires_cases = reference_file.cases<FiresCase, 9>("fires");
inline const auto& fires_calls = reference_file.calls<FiresCalled, 4, 20>("fires");


enum BadgesBuffer : int8_t { badges_console, badges_parcel, badges_panel, badges_list, badges_picks, badges_frames };

struct BadgesCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    oa::test::Ref console_panel{};
    oa::test::Ref console_pieces[4]{};
    int32_t console_width{};
    int32_t console_height{};
    int32_t console_small_width{};
    int32_t console_small_height{};
    oa::test::Ref console_first{};
    oa::test::Ref console_last{};
    uint32_t console_tick{};
    oa::test::Ref console_sequence{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_step{};
    oa::test::Ref panel_frames{};
    int32_t panel_handle{};
    oa::test::Ref list_land{};
    int32_t picks_index{};
    int32_t picks_side{};
    uint16_t frames_count{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    oa::test::Ref shown{};
    uint8_t result{};
    /// Index into badges_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BadgesCalled : uint8_t { badges_calls_place, badges_calls_frame, badges_calls_compose };

inline const auto& badges_cases = reference_file.cases<BadgesCase, 4>("badges");
inline const auto& badges_calls = reference_file.calls<BadgesCalled, 3, 18>("badges");


enum BarsBuffer : int8_t { bars_console, bars_parcel, bars_panel, bars_list };

struct BarsCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    oa::test::Ref console_panel{};
    int32_t console_width{};
    int32_t console_height{};
    int32_t console_handles[4]{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_owner{};
    uint8_t parcel_count{};
    int32_t parcel_side{};
    /// Bit pattern.
    uint32_t parcel_scale{};
    oa::test::Ref panel_frames{};
    int32_t panel_handle{};
    oa::test::Ref list_land{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    uint8_t result{};
    /// Index into bars_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bars_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BarsCalled : uint8_t { bars_calls_paint, bars_calls_place };

inline const auto& bars_cases = reference_file.cases<BarsCase, 8>("bars");
inline const auto& bars_changes = reference_file.changes<7>("bars");
inline const auto& bars_calls = reference_file.calls<BarsCalled, 5, 6>("bars");


enum PointsBuffer : int8_t { points_console, points_parcel, points_panel, points_list, points_picks };

struct PointsCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    oa::test::Ref console_panel{};
    oa::test::Ref console_pieces[4]{};
    int32_t console_width{};
    int32_t console_height{};
    int32_t console_small_width{};
    int32_t console_small_height{};
    oa::test::Ref console_first{};
    oa::test::Ref console_last{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    oa::test::Ref panel_frames{};
    int32_t panel_handle{};
    oa::test::Ref list_land{};
    int32_t picks_index{};
    int32_t picks_side{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    oa::test::Ref shown{};
    uint8_t result{};
    /// Index into points_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PointsCalled : uint8_t { points_calls_place, points_calls_choose, points_calls_frame, points_calls_compose };

inline const auto& points_cases = reference_file.cases<PointsCase, 5>("points");
inline const auto& points_calls = reference_file.calls<PointsCalled, 3, 49>("points");


enum CaptionsBuffer : int8_t { captions_console, captions_parcel, captions_panel, captions_list, captions_text, captions_scratch };

struct CaptionsCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    oa::test::Ref console_panel{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    oa::test::Ref parcel_name{};
    oa::test::Ref panel_frames{};
    int32_t panel_handle{};
    oa::test::Ref list_land{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    uint8_t result{};
    /// Index into captions_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CaptionsCalled : uint8_t { captions_calls_allocate, captions_calls_release, captions_calls_measure, captions_calls_draw };

inline const auto& captions_cases = reference_file.cases<CaptionsCase, 6>("captions");
inline const auto& captions_calls = reference_file.calls<CaptionsCalled, 7, 20>("captions");


enum SelectionBuffer : int8_t { selection_console, selection_parcel, selection_panel, selection_list, selection_frames };

struct SelectionCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    oa::test::Ref console_panel{};
    oa::test::Ref console_pieces[4]{};
    uint32_t console_tick{};
    oa::test::Ref console_sequence{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    oa::test::Ref panel_frames{};
    int32_t panel_handle{};
    oa::test::Ref list_land{};
    uint16_t frames_count{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    uint8_t result{};
    /// Index into selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectionCalled : uint8_t { selection_calls_place, selection_calls_frame, selection_calls_compose };

inline const auto& selection_cases = reference_file.cases<SelectionCase, 6>("selection");
inline const auto& selection_calls = reference_file.calls<SelectionCalled, 3, 18>("selection");


enum LayersBuffer : int8_t { layers_console, layers_panel };

struct LayersCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_mode{};
    oa::test::Ref console_grid{};
    int32_t console_selected{};
    oa::test::Ref console_thumb{};
    oa::test::Ref console_border{};
    oa::test::Ref panel_thumb{};
    oa::test::Ref panel_border{};
    /// Index into layers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LayersCalled : uint8_t { layers_calls_base, layers_calls_thumb, layers_calls_scale, layers_calls_fires, layers_calls_badges, layers_calls_bars, layers_calls_points, layers_calls_captions, layers_calls_border, layers_calls_highlight };

inline const auto& layers_cases = reference_file.cases<LayersCase, 3>("layers");
inline const auto& layers_calls = reference_file.calls<LayersCalled, 1, 20>("layers");


enum FireFramesBuffer : int8_t { fire_frames_console, fire_frames_parcel, fire_frames_panel, fire_frames_list, fire_frames_frames };

struct FireFramesCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    oa::test::Ref console_panel{};
    oa::test::Ref console_pieces[4]{};
    uint32_t console_tick{};
    oa::test::Ref console_sequence{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_owner{};
    uint8_t parcel_count{};
    int32_t parcel_step{};
    oa::test::Ref panel_frames{};
    int32_t panel_handle{};
    oa::test::Ref list_land{};
    uint16_t frames_count{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    uint8_t result{};
    /// Index into fire_frames_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FireFramesCalled : uint8_t { fire_frames_calls_place, fire_frames_calls_choose, fire_frames_calls_frame, fire_frames_calls_compose };

inline const auto& fire_frames_cases = reference_file.cases<FireFramesCase, 4>("fire_frames");
inline const auto& fire_frames_calls = reference_file.calls<FireFramesCalled, 3, 25>("fire_frames");


enum MarkerKeysBuffer : int8_t { marker_keys_console, marker_keys_event };

struct MarkerKeysCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref key{};
    int32_t console_mode{};
    int32_t event_code{};
    uint8_t result{};
    /// Index into marker_keys_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& marker_keys_cases = reference_file.cases<MarkerKeysCase, 6>("marker_keys");
inline const auto& marker_keys_changes = reference_file.changes<6>("marker_keys");


// clang-format on

// The recorded calls above give a stack reference for each clip. Here are
// the four words at each reference, in call order.
constexpr MarkerClip fires_clips[] = {
    {0, 0, 32, 32}, {17, 15, 32, 32}, {0, 0, 18, 9}, {0, 0, 32, 32}
};
constexpr MarkerClip badges_clips[] = {{0, 0, 32, 32}, {0, 0, 32, 32}, {0, 0, 32, 32}};
constexpr MarkerClip points_clips[] = {
    {0, 0, 32, 32},
    {0, 0, 32, 32},
    {31, 31, 32, 32},
    {0, 0, 32, 32},
    {0, 0, 0, 0},
    {0, 0, 32, 32},
    {0, 0, 32, 32}
};
constexpr MarkerClip selection_clips[] = {{0, 0, 32, 32}, {12, 11, 32, 32}, {0, 0, 16, 17}};

/// One territory and its window. Use the console's own projection, with
/// the same word and font metrics as the recorded captions.
struct Example {
    CrusadesData data{};
    MarkerView view{};

    /// Use the recorded view and one territory at the given anchor.
    explicit Example(const auto& c, MarkerMode mode) {
        data.painted.width = 1672;
        data.painted.height = 1083;
        data.markers.attack.frames.resize(10);
        data.markers.mini_fire.frames.resize(5);
        auto& parcel = data.map.territories.emplace_back();
        parcel.name = "Arx";
        parcel.fire_x = c.parcel_x;
        parcel.fire_y = c.parcel_y;
        view.x = c.console_x;
        view.y = c.console_y;
        view.selected = c.console_selected;
        view.mode = mode;
        view.project = [this](MarkerPoint p) {
            const auto point = meta::on_small_map(data.painted, {p.x, p.y});
            return MarkerPoint{point.x, point.y};
        };
        view.measure = [](std::string_view text) {
            OA_CHECK(text == "Arx");
            return MarkerPoint{21, 11};
        };
    }
};

/// The recorded positions are words, including negative places at the
/// window's upper and left edges.
int32_t coordinate(int64_t value) {
    return static_cast<int32_t>(static_cast<uint32_t>(value));
}

/// The first of the four pieces gives the whole box's top left. Small
/// boxes are placed against the outer corner of the small map's frame.
void check_sprite(const MapMarker& marker, const auto& place, MarkerKind kind, MarkerClip clip) {
    const bool small = kind == MarkerKind::small_point || kind == MarkerKind::badge;
    OA_CHECK(marker.kind == kind);
    OA_CHECK(marker.territory == 0);
    OA_CHECK(marker.x + (small ? 450 : 0) == coordinate(place.arguments[1].offset));
    OA_CHECK(marker.y + (small ? 112 : 0) == coordinate(place.arguments[2].offset));
    OA_CHECK(marker.clip == clip);
}

/// The selected territory has no large fire. Held and idle ones have none either.
void check_fires() {
    std::size_t clip = 0;
    for (const auto& c : fires_cases) {
        Example example(c, MarkerMode::fires);
        auto& parcel = example.data.map.territories.front();
        parcel.owner = static_cast<Owner>(c.parcel_owner);
        parcel.activity_count = c.parcel_count;
        parcel.fire_step = c.parcel_step;
        auto markers = map_markers(example.data, example.view);
        std::erase_if(markers, [](const auto& marker) {
            return marker.kind == MarkerKind::highlight;
        });
        OA_CHECK(markers.size() == c.call_count / 5);
        if (c.call_count == 0)
            continue;
        const auto& activity = fires_calls[c.first_call + 4];
        OA_CHECK(activity.called == fires_calls_activity);
        if (!markers.empty()) {
            check_sprite(
                markers.front(), fires_calls[c.first_call], MarkerKind::fire, fires_clips[clip]
            );
            OA_CHECK(markers.front().level == activity.arguments[1].offset);
        }
        ++clip;
    }
    OA_CHECK(clip == std::size(fires_clips));
}

/// Only the recorded frame has ink in these three sheets. A fourth level
/// asks for no frame at all, even though the territory is in view.
void check_fire_frames() {
    for (std::size_t i = 0; i < std::size(fire_frames_cases); ++i) {
        const auto& c = fire_frames_cases[i];
        Example example(c, MarkerMode::fires);
        example.view.tick = c.console_tick;
        auto& parcel = example.data.map.territories.front();
        parcel.activity_count = c.parcel_count;
        const auto& activity = fires_cases[i];
        parcel.fire_step = coordinate(fires_calls[activity.first_call + 4].arguments[2].offset);
        const auto level =
            static_cast<std::size_t>(fires_calls[activity.first_call + 4].arguments[1].offset);
        const auto* calls = fire_frames_calls + c.first_call;
        const bool drawn = c.call_count > 4;
        for (auto& sheet : example.data.markers.activity) {
            sheet.frames.resize(c.frames_count, {32, 32, 15, 16, std::vector<uint8_t>(1024, 9)});
        }
        if (drawn) {
            OA_CHECK(calls[5].called == fire_frames_calls_frame);
            const auto frame = static_cast<std::size_t>(calls[5].arguments[1].offset);
            auto& sheet = example.data.markers.activity[level];
            sheet.frames.at(frame).pixels.assign(1024, 1);
        } else {
            for (auto& sheet : example.data.markers.activity)
                for (auto& frame : sheet.frames)
                    frame.pixels.assign(1024, 1);
        }
        ColourPicture window{412, 262, std::vector<uint16_t>(412 * 262)};
        ColourPicture small{160, 103, std::vector<uint16_t>(160 * 103)};
        meta::draw_markers(example.data, example.view, window, small);
        const auto painted =
            std::count_if(window.pixels.begin(), window.pixels.end(), [](uint16_t pixel) {
                return pixel != 0;
            });
        if (!drawn) {
            OA_CHECK(painted == 0);
            continue;
        }
        const auto& clip = fires_clips[i];
        const auto x = coordinate(calls[0].arguments[1].offset) + clip.left;
        const auto y = coordinate(calls[0].arguments[2].offset) + clip.top;
        OA_CHECK(window.pixels.at(static_cast<std::size_t>(y * 412 + x)) != 0);
        OA_CHECK(
            painted ==
            (std::min(31, clip.right) - clip.left + 1) * (std::min(31, clip.bottom) - clip.top + 1)
        );
    }
}

/// A small fire follows the territory on the whole map, even outside the view.
void check_badges() {
    std::size_t clip = 0;
    for (const auto& c : badges_cases) {
        Example example(c, MarkerMode::fires);
        example.data.map.mini_fires.push_back(c.picks_index);
        example.data.map.territories.front().fire_step = c.parcel_step;
        example.data.markers.mini_fire.frames.resize(c.frames_count);
        example.view.tick = c.console_tick;
        auto markers = map_markers(example.data, example.view);
        std::erase_if(markers, [](const auto& marker) {
            return marker.kind == MarkerKind::highlight;
        });
        OA_CHECK(markers.size() == c.call_count / 6);
        if (c.call_count == 0)
            continue;
        const auto* calls = badges_calls + c.first_call;
        if (!markers.empty()) {
            check_sprite(markers.front(), calls[0], MarkerKind::badge, badges_clips[clip]);
            OA_CHECK(markers.front().frame == calls[4].arguments[1].offset);
        }
        ++clip;
    }
    OA_CHECK(clip == std::size(badges_clips));
}

/// The scale's inputs are the four bytes of side, one of count and four
/// of fraction. The case starts with nine zero bytes.
void check_bars() {
    for (const auto& c : bars_cases) {
        Example example(c, MarkerMode::bars);
        auto& parcel = example.data.map.territories.front();
        parcel.activity_count = c.parcel_count;
        parcel.owner = static_cast<Owner>(c.parcel_owner);
        parcel.activity_side = c.parcel_side;
        parcel.activity_scale = std::bit_cast<float>(c.parcel_scale);
        const auto markers = map_markers(example.data, example.view);
        OA_CHECK(markers.size() == c.call_count / 2);
        if (c.call_count == 0 || markers.empty())
            continue;
        const auto& place = bars_calls[c.first_call + 1];
        const auto& bar = markers.front();
        OA_CHECK(bar.kind == MarkerKind::bar);
        OA_CHECK(bar.territory == 0);
        OA_CHECK(bar.x == place.arguments[0].offset);
        OA_CHECK(bar.y == place.arguments[1].offset);
        uint8_t scale[9]{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = bars_changes[c.first_change + i];
            scale[change.offset - 5418] = change.value;
        }
        OA_CHECK(bar.count == scale[4]);
        const auto side = static_cast<uint32_t>(bar.side);
        const auto fraction = std::bit_cast<uint32_t>(bar.fraction);
        for (unsigned i = 0; i < 4; ++i) {
            OA_CHECK(static_cast<uint8_t>(side >> (8 * i)) == scale[i]);
            OA_CHECK(static_cast<uint8_t>(fraction >> (8 * i)) == scale[5 + i]);
        }
    }
}

/// A point in view is drawn before its small counterpart. Out of view
/// only the small one remains, for any side.
void check_points() {
    std::size_t clip = 0;
    for (const auto& c : points_cases) {
        Example example(c, MarkerMode::points);
        const auto side = static_cast<Owner>(c.picks_side);
        example.data.map.needed.push_back({c.picks_index, side});
        const auto markers = map_markers(example.data, example.view);
        const auto count = c.call_count / 7;
        OA_CHECK(markers.size() == count);
        for (uint32_t i = 0; i < count; ++i) {
            const auto* calls = points_calls + c.first_call + 7 * i;
            const auto kind = i + 1 == count ? MarkerKind::small_point : MarkerKind::point;
            if (i < markers.size()) {
                check_sprite(markers[i], calls[0], kind, points_clips[clip]);
                OA_CHECK(markers[i].side == side);
                OA_CHECK(markers[i].frame == calls[5].arguments[1].offset);
            }
            ++clip;
        }
    }
    OA_CHECK(clip == std::size(points_clips));
}

/// Caption positions are independent of the fire anchor.
void check_captions() {
    for (const auto& c : captions_cases) {
        Example example(c, MarkerMode::points);
        auto& parcel = example.data.map.territories.front();
        parcel.text_x = c.parcel_x;
        parcel.text_y = c.parcel_y;
        parcel.fire_x = parcel.fire_y = 0;
        const auto markers = map_markers(example.data, example.view);
        const auto& call = captions_calls[c.first_call + 2];
        const bool drawn = call.called == captions_calls_draw;
        OA_CHECK(markers.size() == (drawn ? 1u : 0u));
        if (!drawn || markers.empty())
            continue;
        const auto& caption = markers.front();
        OA_CHECK(caption.kind == MarkerKind::caption);
        OA_CHECK(caption.territory == 0);
        OA_CHECK(caption.x == call.arguments[1].offset);
        OA_CHECK(caption.y == call.arguments[2].offset);
    }
}

/// Every set ends in the same clipped, animated selection.
void check_selection() {
    std::size_t clip = 0;
    for (const auto& c : selection_cases) {
        for (const auto mode : {MarkerMode::fires, MarkerMode::bars, MarkerMode::points}) {
            Example example(c, mode);
            example.data.map.territories.front().owner = Owner::honor;
            example.data.markers.attack.frames.resize(c.frames_count);
            example.view.tick = c.console_tick;
            const auto markers = map_markers(example.data, example.view);
            OA_CHECK(markers.size() == c.call_count / 6);
            if (c.call_count == 0 || markers.empty())
                continue;
            const auto* calls = selection_calls + c.first_call;
            check_sprite(markers.front(), calls[0], MarkerKind::highlight, selection_clips[clip]);
            OA_CHECK(markers.front().frame == calls[4].arguments[1].offset);
        }
        if (c.call_count != 0)
            ++clip;
    }
    OA_CHECK(clip == std::size(selection_clips));
}

/// One unselected active point and one selected held territory make every
/// marker pass visible once. Compare the order, leaving panel pictures out.
void check_layers() {
    for (const auto& c : layers_cases) {
        Example example(fires_cases[0], static_cast<MarkerMode>(c.console_mode));
        example.view.selected = c.console_selected;
        auto& map = example.data.map;
        auto& active = map.territories.front();
        active.activity_count = 3;
        active.fire_step = 7;
        active.text_x = active.fire_x;
        active.text_y = active.fire_y;
        map.needed.push_back({0, Owner::honor});
        map.mini_fires.push_back(0);
        auto& selected = map.territories.emplace_back();
        selected.name = "Arx";
        selected.owner = Owner::honor;
        selected.fire_x = 530;
        selected.fire_y = 355;
        std::vector<MarkerKind> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            switch (layers_calls[c.first_call + i].called) {
            case layers_calls_fires:
                expected.push_back(MarkerKind::fire);
                break;
            case layers_calls_badges:
                expected.push_back(MarkerKind::badge);
                break;
            case layers_calls_bars:
                expected.push_back(MarkerKind::bar);
                break;
            case layers_calls_points:
                expected.push_back(MarkerKind::point);
                expected.push_back(MarkerKind::small_point);
                break;
            case layers_calls_captions:
                expected.push_back(MarkerKind::caption);
                break;
            case layers_calls_highlight:
                expected.push_back(MarkerKind::highlight);
                break;
            default:
                break;
            }
        }
        std::vector<MarkerKind> actual;
        for (const auto& marker : map_markers(example.data, example.view))
            actual.push_back(marker.kind);
        OA_CHECK(actual == expected);
    }
}

/// Both keys change the same map in place. A red fire and a green point
/// occupy one pixel, and only the bar reaches the column to its left.
void check_keys() {
    CrusadesData data;
    data.map.entered = true;
    data.map.owners_known = true;
    data.painted.width = 412;
    data.painted.height = 262;
    data.painted.pixels.assign(412 * 262, 0xffff);
    data.map.territories.resize(2);
    auto& t = data.map.territories[1];
    t.fire_x = 150;
    t.fire_y = 130;
    t.activity_count = 3;
    data.map.needed.push_back({1, Owner::honor});
    auto& fire = data.markers.activity[0];
    auto& point = data.markers.strategic[1];
    fire.frames.push_back({1, 1, 0, 0, {1}});
    point.frames.push_back({1, 1, 0, 0, {1}});
    fire.palette[1][0] = 255;
    point.palette[1][1] = 255;
    meta::MetaConsole console;
    oa::formats::gui::Widget panel;
    console.open(data, {});
    OA_CHECK(console.refresh_under("bymetaconsole", panel));
    const auto check_mode = [&](int32_t mode) {
        const auto pictures = console.pictures();
        OA_CHECK(!pictures.empty());
        if (pictures.empty())
            return;
        const auto map = pictures.front().samples;
        const auto centre = map[130 * 412 + 149];
        OA_CHECK((centre == 0xfc00) == (mode == 0));
        OA_CHECK((centre == 0x83e0) == (mode == 5));
        OA_CHECK((map[130 * 412 + 140] != 0xffff) == (mode == 3));
    };
    for (const auto& c : marker_keys_cases) {
        check_mode(c.console_mode);
        OA_CHECK(console.key(panel, c.event_code) == (c.result != 0));
        OA_CHECK(console.refresh_under("bymetaconsole", panel));
        OA_CHECK(c.change_count == 1);
        check_mode(marker_keys_changes[c.first_change].value);
    }
}

} // namespace

int main() {
    check_keys();
    check_fires();
    check_fire_frames();
    check_badges();
    check_bars();
    check_points();
    check_captions();
    check_selection();
    check_layers();
    return oa::test::check_exit_status();
}
