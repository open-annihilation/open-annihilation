// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the marks of queued orders against reference cases:
// the screen edge codes, the circle round a point, the ring round a target,
// the pips along a path, the cursor at an order's target and a unit's
// range circles.
#include "oa/kingdoms/ui/hud/order_marks.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/ui/order_marks.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace view = oa::kingdoms::present::view;
namespace hud = oa::kingdoms::ui::hud;
using Vertex = present::core::HandlerVertex;
using Point = sim::map::CellPoint;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/hud/tests/cases/order_marks_test.txt"};

enum OutcodeBuffer : int8_t { outcode_game };

struct OutcodeCase {
    const char* name{};
    int32_t x{};
    int32_t y{};
    int32_t game_right{};
    int32_t game_bottom{};
    oa::test::Ref match_slot{};
    uint32_t result{};
};

inline const auto& outcode_cases = reference_file.cases<OutcodeCase, 7>("outcode");

enum TargetRingBuffer : int8_t { target_ring_frame, target_ring_order, target_ring_point, target_ring_unit, target_ring_defs, target_ring_holder, target_ring_device, target_ring_methods };

struct TargetRingCase {
    const char* name{};
    oa::test::Ref frame_ref{};
    oa::test::Ref order_ref{};
    oa::test::Ref point_ref{};
    uint32_t style{};
    int32_t frame_x{};
    int32_t frame_z{};
    oa::test::Ref order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_def{};
    int32_t defs_width{};
    oa::test::Ref device_methods{};
    uint32_t methods_submit{};
    uint32_t methods_state{};
    /// Index into target_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into target_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TargetRingCalled : uint8_t { target_ring_calls_visible, target_ring_calls_holder, target_ring_calls_acquire, target_ring_calls_leave, target_ring_calls_state, target_ring_calls_submit };

inline const auto& target_ring_cases = reference_file.cases<TargetRingCase, 4>("target_ring");
inline const auto& target_ring_changes = reference_file.changes<48>("target_ring");
inline const auto& target_ring_calls = reference_file.calls<TargetRingCalled, 4, 22>("target_ring");

/// The seventeen vertices each drawn ring's submit received in the same recording, x and y.
constexpr std::array<std::array<float, 2>, 17> target_ring_vertices[] = {
    {{{232.0f, 140.0f}, {230.0f, 151.0f}, {223.0f, 160.0f}, {212.0f, 166.0f}, {200.0f, 168.0f}, {188.0f, 166.0f}, {177.0f, 160.0f}, {170.0f, 151.0f}, {168.0f, 140.0f}, {170.0f, 129.0f}, {177.0f, 120.0f}, {188.0f, 114.0f}, {200.0f, 112.0f}, {212.0f, 114.0f}, {223.0f, 120.0f}, {230.0f, 129.0f}, {232.0f, 140.0f}}},
    {{{345.0f, 185.0f}, {342.0f, 200.0f}, {332.0f, 213.0f}, {317.0f, 222.0f}, {300.0f, 225.0f}, {283.0f, 222.0f}, {268.0f, 213.0f}, {258.0f, 200.0f}, {255.0f, 185.0f}, {258.0f, 170.0f}, {268.0f, 157.0f}, {283.0f, 148.0f}, {300.0f, 145.0f}, {317.0f, 148.0f}, {332.0f, 157.0f}, {342.0f, 170.0f}, {345.0f, 185.0f}}},
    {{{4.0f, 22.0f}, {4.0f, 20.0f}, {6.0f, 18.0f}, {8.0f, 17.0f}, {10.0f, 17.0f}, {12.0f, 17.0f}, {14.0f, 18.0f}, {16.0f, 20.0f}, {16.0f, 22.0f}, {16.0f, 24.0f}, {14.0f, 26.0f}, {12.0f, 27.0f}, {10.0f, 27.0f}, {8.0f, 27.0f}, {6.0f, 26.0f}, {4.0f, 24.0f}, {4.0f, 22.0f}}},
};
enum RangeRingBuffer : int8_t { range_ring_frame, range_ring_centre, range_ring_label, range_ring_game, range_ring_verts, range_ring_holder, range_ring_device, range_ring_methods, range_ring_fonts, range_ring_ui };

struct RangeRingCase {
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
    /// Index into range_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into range_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RangeRingCalled : uint8_t { range_ring_calls_ground, range_ring_calls_allocate, range_ring_calls_construct, range_ring_calls_release, range_ring_calls_holder, range_ring_calls_acquire, range_ring_calls_leave, range_ring_calls_state, range_ring_calls_submit, range_ring_calls_fonts, range_ring_calls_lock, range_ring_calls_text, range_ring_calls_unlock };

inline const auto& range_ring_cases = reference_file.cases<RangeRingCase, 7>("range_ring");
inline const auto& range_ring_changes = reference_file.changes<1320>("range_ring");
inline const auto& range_ring_calls = reference_file.calls<RangeRingCalled, 6, 316>("range_ring");

enum CursorPathBuffer : int8_t { cursor_path_frame, cursor_path_order, cursor_path_point, cursor_path_game, cursor_path_pips, cursor_path_pictures };

struct CursorPathCase {
    const char* name{};
    oa::test::Ref frame_ref{};
    oa::test::Ref order_ref{};
    oa::test::Ref point_ref{};
    uint32_t animate{};
    int32_t frame_x{};
    int32_t frame_z{};
    uint32_t order_opened{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    oa::test::Ref game_pips{};
    uint32_t game_tick{};
    uint16_t pips_count{};
    oa::test::Ref pips_frame0{};
    uint16_t pips_rate{};
    oa::test::Ref pips_frame1{};
    oa::test::Ref pips_frame2{};
    oa::test::Ref match_slot{};
    /// Index into cursor_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cursor_path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CursorPathCalled : uint8_t { cursor_path_calls_target, cursor_path_calls_visible, cursor_path_calls_blit };

inline const auto& cursor_path_cases = reference_file.cases<CursorPathCase, 7>("cursor_path");
inline const auto& cursor_path_changes = reference_file.changes<14>("cursor_path");
inline const auto& cursor_path_calls = reference_file.calls<CursorPathCalled, 6, 45>("cursor_path");

enum WeaponOverlayBuffer : int8_t { weapon_overlay_frame, weapon_overlay_order, weapon_overlay_point, weapon_overlay_unit, weapon_overlay_victim, weapon_overlay_defs, weapon_overlay_weapon_a, weapon_overlay_weapon_b, weapon_overlay_kinds, weapon_overlay_game, weapon_overlay_picture, weapon_overlay_pictures, weapon_overlay_holder, weapon_overlay_device, weapon_overlay_methods };

struct WeaponOverlayCase {
    const char* name{};
    oa::test::Ref frame_ref{};
    oa::test::Ref order_ref{};
    oa::test::Ref point_ref{};
    uint32_t style{};
    int32_t frame_x{};
    int32_t frame_z{};
    uint8_t order_kind{};
    oa::test::Ref order_bound{};
    oa::test::Ref order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int16_t order_seen_x{};
    int16_t order_seen_z{};
    int32_t order_a{};
    int32_t order_b{};
    int32_t order_c{};
    int32_t order_d{};
    int32_t order_e{};
    int32_t order_f{};
    uint32_t order_marks{};
    oa::test::Ref unit_weapon0{};
    oa::test::Ref unit_weapon1{};
    oa::test::Ref unit_weapon2{};
    oa::test::Ref unit_def{};
    uint32_t unit_seat{};
    int32_t victim_x{};
    int32_t victim_y{};
    int32_t victim_z{};
    int16_t defs_attack{};
    uint16_t weapon_a_area{};
    int32_t weapon_a_coverage{};
    uint16_t weapon_b_area{};
    int32_t weapon_b_coverage{};
    uint32_t kinds_flags{};
    uint8_t kinds_cursor{};
    uint32_t game_ranges{};
    uint32_t game_tick{};
    oa::test::Ref game_cursor1{};
    oa::test::Ref game_cursor14{};
    uint16_t picture_count{};
    oa::test::Ref picture_frame0{};
    uint16_t picture_rate{};
    oa::test::Ref picture_frame1{};
    oa::test::Ref picture_frame2{};
    oa::test::Ref device_methods{};
    uint32_t methods_set_state{};
    oa::test::Ref match_slot{};
    oa::test::Ref kind_table{};
    /// Index into weapon_overlay_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into weapon_overlay_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WeaponOverlayCalled : uint8_t { weapon_overlay_calls_sight, weapon_overlay_calls_visible, weapon_overlay_calls_ring, weapon_overlay_calls_holder, weapon_overlay_calls_acquire, weapon_overlay_calls_leave, weapon_overlay_calls_set_state, weapon_overlay_calls_blit };

inline const auto& weapon_overlay_cases = reference_file.cases<WeaponOverlayCase, 9>("weapon_overlay");
inline const auto& weapon_overlay_changes = reference_file.changes<123>("weapon_overlay");
inline const auto& weapon_overlay_calls = reference_file.calls<WeaponOverlayCalled, 6, 60>("weapon_overlay");

// clang-format on

// clang-format off
enum CirclesBuffer : int8_t {
    circles_order,
    circles_unit,
    circles_defs,
    circles_blast,
    circles_game
};

struct CirclesCase {
    uint32_t view{};
    oa::test::Ref order_ref{};
    oa::test::Ref order_owner{};
    oa::test::Ref unit_definition{};
    uint32_t unit_motion{};
    uint8_t unit_activity{};
    int16_t defs_cloak{};
    uint32_t defs_flags{};
    oa::test::Ref defs_explode{};
    uint16_t defs_reach{};
    int16_t defs_sight{};
    uint16_t blast_area{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    oa::test::Ref world{};
    /// Index into circles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CirclesCalled : uint8_t { circles_calls_circle };

inline const auto& circles_cases = reference_file.cases<CirclesCase, 3>("circles");
inline const auto& circles_calls = reference_file.calls<CirclesCalled, 6, 9>("circles");

enum UnitRangesBuffer : int8_t { unit_ranges_unit, unit_ranges_defs, unit_ranges_weapon_a, unit_ranges_weapon_b, unit_ranges_game };

struct UnitRangesCase {
    const char* name{};
    uint32_t frame{};
    oa::test::Ref unit_ref{};
    oa::test::Ref unit_weapon0{};
    oa::test::Ref unit_weapon1{};
    oa::test::Ref unit_weapon2{};
    oa::test::Ref unit_def{};
    int32_t defs_armor{};
    int32_t defs_attack{};
    int32_t defs_joy{};
    int16_t defs_sight{};
    int16_t defs_radar{};
    int16_t defs_cloak{};
    int16_t defs_build{};
    int16_t defs_leash{};
    int16_t defs_kamikaze{};
    int16_t defs_transport{};
    int32_t weapon_a_range{};
    int32_t weapon_b_range{};
    uint32_t game_tick{};
    oa::test::Ref match_slot{};
    /// Index into unit_ranges_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitRangesCalled : uint8_t { unit_ranges_calls_ring };

inline const auto& unit_ranges_cases = reference_file.cases<UnitRangesCase, 3>("unit_ranges");
inline const auto& unit_ranges_calls = reference_file.calls<UnitRangesCalled, 6, 16>("unit_ranges");

// clang-format on

/// Hands out recorded answers and logs what the marks asked of the match.
struct Fake {
    KingdomsGame game{};
    std::vector<sim::map::MapPlot> plots{};
    KingdomsUnit unit{};
    KingdomsUnit victim{};
    KingdomsUnitDef type{};
    KingdomsWeapon weapons[2]{};
    uint32_t kind_flags{};
    uint8_t kind_cursor{};
    int32_t sight{};
    std::vector<int32_t> visible{};
    size_t visible_used{};
    oa::formats::gaf::Sequence picture{};
    KingdomsDrawHolder holder{};

    /// What was drawn, in order.
    struct Event {
        enum Kind { state, set_state, submit, blit, label } kind{};

        std::vector<int64_t> values{};
        std::vector<Vertex> vertices{};
        std::string text{};
    };

    std::vector<Event> events{};

    static Fake& from(void* p) { return *static_cast<Fake*>(p); }

    hud::MarkView marks(oa::Rect32 clip) {
        hud::MarkView view{game, plots, clip};
        auto& h = view.hooks;
        h.context = this;
        h.visible = [](void* p, const Point&) -> int32_t {
            auto& f = from(p);
            OA_CHECK(f.visible_used < f.visible.size());
            return f.visible_used < f.visible.size() ? f.visible[f.visible_used++] : 0;
        };
        h.kind_flags = [](void* p, uint8_t) { return from(p).kind_flags; };
        h.kind_cursor = [](void* p, uint8_t) { return from(p).kind_cursor; };
        h.unit = [](void* p, oa_ref32 ref) -> const KingdomsUnit& {
            OA_CHECK(ref == 1 || ref == 2);
            return ref == 2 ? from(p).victim : from(p).unit;
        };
        h.definition = [](void* p, oa_ref32) -> const KingdomsUnitDef& { return from(p).type; };
        h.weapon = [](void* p, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == 1 || ref == 2);
            return from(p).weapons[ref == 2 ? 1 : 0];
        };
        h.in_sight = [](void* p, oa_ref32 seat, const KingdomsUnit& target) {
            OA_CHECK(seat == from(p).unit.seat && &target == &from(p).victim);
            return from(p).sight;
        };
        h.label = [](void* p, int32_t x, int32_t y, const char* text, int32_t slot, int32_t limit) {
            from(p).events.push_back({Event::label, {x, y, slot, limit}, {}, text});
        };
        h.draw.context = this;
        h.draw.holder = [](void* p) -> KingdomsDrawHolder& { return from(p).holder; };
        h.draw.acquire = [](void* p, KingdomsDrawHolder& held) {
            OA_CHECK(&held == &from(p).holder);
            return oa_ref32{9};
        };
        h.draw.leave = [](void* p, KingdomsDrawHolder& held) {
            OA_CHECK(&held == &from(p).holder);
        };
        h.draw.set_state = [](void* p, oa_ref32 backend, int32_t state) {
            OA_CHECK(backend == 9);
            from(p).events.push_back({Event::set_state, {state}});
        };
        h.state = [](void* p, oa_ref32 backend, uint32_t mode, uint32_t value) {
            OA_CHECK(backend == 9);
            from(p).events.push_back({Event::state, {mode, value}});
        };
        h.submit = [](void* p, oa_ref32 backend, uint32_t primitive, std::span<const Vertex> list) {
            OA_CHECK(backend == 9);
            from(p).events.push_back({Event::submit, {primitive}, {list.begin(), list.end()}});
        };
        h.sprites.context = this;
        h.sprites.sequence = [](void* p, oa_ref32 ref) -> const oa::formats::gaf::Sequence& {
            OA_CHECK(ref == 5);
            return from(p).picture;
        };
        h.sprites.draw = [](void* p,
                            const oa::formats::gaf::Frame* frame,
                            int32_t x,
                            int32_t y,
                            uint8_t blend,
                            int32_t tint,
                            uint32_t alpha) {
            const auto index = frame - from(p).picture.frames.data();
            from(p).events.push_back({Event::blit, {index, x, y, blend, tint, alpha}});
        };
        return view;
    }

    /// A picture of `count` frames whose first frame lasts `rate` ticks.
    void pictures(uint16_t count, uint16_t rate) {
        picture.frames.resize(count);
        if (count)
            picture.frames[0].duration = rate;
    }

    /// A 32 by 32 cell map of one height.
    void ground(uint8_t height) {
        game.map_tiles_x = 32;
        game.map_tiles_y = 32;
        plots.assign(32 * 32, {});
        for (auto& plot : plots)
            plot.height = height;
    }
};

/// The bytes of a run of vertices as the program lays them out.
std::vector<uint8_t> bytes_of(std::span<const Vertex> vertices) {
    std::vector<uint8_t> out(vertices.size() * sizeof(Vertex));
    if (!out.empty())
        std::memcpy(out.data(), vertices.data(), out.size());
    return out;
}

/// The bytes of a buffer after a case's changes, starting from `fill`.
template <class Change>
std::vector<uint8_t>
after(std::span<const Change> changes, int8_t buffer, size_t size, uint8_t fill) {
    std::vector<uint8_t> out(size, fill);
    for (const auto& change : changes)
        if (change.buffer == buffer && change.offset < size)
            out[change.offset] = change.value;
    return out;
}

Point point_of(const std::vector<uint8_t>& bytes) {
    Point p{};
    std::memcpy(&p, bytes.data(), sizeof p);
    return p;
}

void check_outcode() {
    for (const auto& c : outcode_cases)
        OA_CHECK(
            oa::present::drawing::clip_outcode(
                0, 0, int64_t{c.game_right} + 1, int64_t{c.game_bottom} + 1, c.x, c.y
            ) == c.result
        );
}

void check_range_ring() {
    for (const auto& c : range_ring_cases) {
        Fake f{};
        const auto calls = std::span(range_ring_calls).subspan(c.first_call, c.call_count);
        // Every call to the ground in a case answers the same height.
        for (const auto& call : calls)
            if (call.called == range_ring_calls_ground)
                f.ground(static_cast<uint8_t>(call.result.offset));
        const auto marks = f.marks({c.game_left, c.game_top, c.game_right, c.game_bottom});
        const char* labels[] = {
            nullptr, "sight", "radar", "maneuver", "mincloak", "sight", "sight"
        };
        const auto index = static_cast<size_t>(&c - range_ring_cases);
        const char* label = c.label_ref.buffer == range_ring_label ? labels[index] : nullptr;
        hud::render_draw_range_ring(
            marks,
            {{}, c.frame_x, c.frame_z},
            {c.centre_x, c.centre_y, c.centre_z},
            c.radius,
            c.colour,
            label,
            c.place
        );
        const auto changes = std::span(range_ring_changes).subspan(c.first_change, c.change_count);
        const auto expected = after(changes, range_ring_verts, 4096, 0);
        size_t event = 0;
        for (const auto& call : calls) {
            if (call.called == range_ring_calls_state) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::state);
                if (event < f.events.size())
                    OA_CHECK(f.events[event].values == (std::vector<int64_t>{1, 0}));
                ++event;
            } else if (call.called == range_ring_calls_submit) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::submit);
                if (event < f.events.size()) {
                    const auto& drawn = f.events[event];
                    OA_CHECK(drawn.values[0] == call.arguments[1].offset);
                    OA_CHECK(int64_t(drawn.vertices.size()) == call.arguments[3].offset);
                    const auto got = bytes_of(drawn.vertices);
                    OA_CHECK(std::equal(got.begin(), got.end(), expected.begin()));
                }
                ++event;
            } else if (call.called == range_ring_calls_text) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::label);
                if (event < f.events.size()) {
                    const auto& drawn = f.events[event];
                    OA_CHECK(drawn.values[0] == call.arguments[1].offset);
                    OA_CHECK(drawn.values[1] == call.arguments[2].offset);
                    OA_CHECK(drawn.text == label);
                    OA_CHECK(uint32_t(drawn.values[2]) == uint32_t(call.arguments[4].offset));
                    OA_CHECK(drawn.values[3] == call.arguments[5].offset);
                }
                ++event;
            }
        }
        OA_CHECK(event == f.events.size());
    }
}

void check_target_ring() {
    for (const auto& c : target_ring_cases) {
        Fake f{};
        const auto calls = std::span(target_ring_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == target_ring_calls_visible)
                f.visible.push_back(int32_t(call.result.offset));
        f.victim.pos_x = c.unit_x;
        f.victim.pos_y = c.unit_y;
        f.victim.pos_z = c.unit_z;
        f.type.extent_width_x = c.defs_width;
        sim::orders::KingdomsOrder order{};
        order.target = c.order_target.buffer == target_ring_unit ? 2 : 0;
        order.pos_x = c.order_x;
        order.pos_y = c.order_y;
        order.pos_z = c.order_z;
        Point point{-1, -1, -1};
        hud::render_draw_target_ring(f.marks({}), {{}, c.frame_x, c.frame_z}, order, point);
        const auto changes = std::span(target_ring_changes).subspan(c.first_change, c.change_count);
        const auto expected = point_of(after(changes, target_ring_point, 12, 0xee));
        OA_CHECK(point.x == expected.x && point.y == expected.y && point.z == expected.z);
        OA_CHECK(f.visible_used == f.visible.size());
        size_t event = 0;
        for (const auto& call : calls) {
            if (call.called == target_ring_calls_state) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::state);
                ++event;
            } else if (call.called == target_ring_calls_submit) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::submit);
                if (event < f.events.size()) {
                    const auto& drawn = f.events[event];
                    OA_CHECK(drawn.values[0] == call.arguments[1].offset);
                    OA_CHECK(int64_t(drawn.vertices.size()) == call.arguments[3].offset);
                    const auto index = static_cast<size_t>(&c - target_ring_cases);
                    if (index < std::size(target_ring_vertices)) {
                        const auto& want = target_ring_vertices[index];
                        for (size_t i = 0; i < drawn.vertices.size() && i < want.size(); ++i) {
                            OA_CHECK(drawn.vertices[i].x == want[i][0]);
                            OA_CHECK(drawn.vertices[i].y == want[i][1]);
                            OA_CHECK(drawn.vertices[i].colour == 0xffff0000u);
                        }
                    }
                }
                ++event;
            }
        }
        OA_CHECK(event == f.events.size());
    }
}

void check_cursor_path() {
    for (const auto& c : cursor_path_cases) {
        Fake f{};
        const auto calls = std::span(cursor_path_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == cursor_path_calls_visible)
                f.visible.push_back(int32_t(call.result.offset));
        f.game.sim_tick = c.game_tick;
        f.game.cursor_path = 5;
        f.pictures(c.pips_count, c.pips_rate);
        // The order's own point is the target: no target unit and no cursor at it.
        const auto changes = std::span(cursor_path_changes).subspan(c.first_change, c.change_count);
        std::vector<uint8_t> start(12);
        std::memcpy(start.data(), &c.point_x, 4);
        std::memcpy(start.data() + 4, &c.point_y, 4);
        std::memcpy(start.data() + 8, &c.point_z, 4);
        auto end = start;
        for (const auto& change : changes)
            if (change.buffer == cursor_path_point)
                end[change.offset] = change.value;
        const auto target = point_of(end);
        sim::orders::KingdomsOrder order{};
        order.bound = 1;
        order.opened_tick = c.order_opened;
        order.pos_x = target.x;
        order.pos_y = target.y;
        order.pos_z = target.z;
        Point point = point_of(start);
        hud::render_draw_cursor_path(
            f.marks({}), {{}, c.frame_x, c.frame_z}, order, point, c.animate
        );
        OA_CHECK(point.x == target.x && point.y == target.y && point.z == target.z);
        OA_CHECK(f.visible_used == f.visible.size());
        size_t event = 0;
        for (const auto& call : calls) {
            if (call.called != cursor_path_calls_blit)
                continue;
            OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::blit);
            if (event < f.events.size()) {
                const auto& v = f.events[event].values;
                OA_CHECK(v[0] == call.arguments[0].offset / 16);
                for (size_t i = 1; i < 6; ++i)
                    OA_CHECK(uint32_t(v[i]) == uint32_t(call.arguments[i].offset));
            }
            ++event;
        }
        OA_CHECK(event == f.events.size());
    }
}

void check_weapon_overlay() {
    for (const auto& c : weapon_overlay_cases) {
        Fake f{};
        const auto calls = std::span(weapon_overlay_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls) {
            if (call.called == weapon_overlay_calls_visible)
                f.visible.push_back(int32_t(call.result.offset));
            if (call.called == weapon_overlay_calls_sight)
                f.sight = int32_t(call.result.offset);
        }
        f.game.sim_tick = c.game_tick;
        f.game.cursor_attack = 5;
        f.game.cursor_move = 5;
        f.pictures(c.picture_count, c.picture_rate);
        f.kind_flags = c.kinds_flags;
        f.kind_cursor = c.kinds_cursor;
        f.unit.seat = c.unit_seat;
        f.unit.weapons[0].weapon = c.unit_weapon0.buffer == weapon_overlay_weapon_a ? 1 : 0;
        f.unit.weapons[1].weapon = c.unit_weapon1.buffer == weapon_overlay_weapon_a ? 1 : 0;
        f.unit.weapons[2].weapon = c.unit_weapon2.buffer == weapon_overlay_weapon_b ? 2 : 0;
        f.type.attack_run_length = static_cast<uint16_t>(c.defs_attack);
        f.weapons[0].area_of_effect = c.weapon_a_area;
        f.weapons[0].coverage = c.weapon_a_coverage;
        f.weapons[1].area_of_effect = c.weapon_b_area;
        f.weapons[1].coverage = c.weapon_b_coverage;
        f.victim.pos_x = c.victim_x;
        f.victim.pos_y = c.victim_y;
        f.victim.pos_z = c.victim_z;
        sim::orders::KingdomsOrder order{};
        order.kind = c.order_kind;
        order.bound = 1;
        order.target = c.order_target.buffer == weapon_overlay_victim ? 2 : 0;
        order.pos_x = c.order_x;
        order.pos_y = c.order_y;
        order.pos_z = c.order_z;
        order.carried_pair = static_cast<uint16_t>(c.order_seen_x) |
                             (uint32_t(static_cast<uint16_t>(c.order_seen_z)) << 16);
        order.span_a = c.order_a;
        order.span_b = c.order_b;
        order.span_c = c.order_c;
        order.span_d = c.order_d;
        order.span_e = c.order_e;
        order.span_f = c.order_f;
        order.marks = c.order_marks;
        const auto before = order;
        Point point{};
        constexpr int32_t far = 1 << 20;
        auto marks = f.marks({-far, -far, far, far});
        marks.show_ranges = c.game_ranges;
        hud::render_draw_weapon_overlay(marks, {{}, c.frame_x, c.frame_z}, order, point);
        const auto changes =
            std::span(weapon_overlay_changes).subspan(c.first_change, c.change_count);
        const auto expected = point_of(after(changes, weapon_overlay_point, 12, 0xee));
        OA_CHECK(point.x == expected.x && point.y == expected.y && point.z == expected.z);
        std::vector<uint8_t> was(sizeof before);
        std::memcpy(was.data(), &before, sizeof before);
        for (const auto& change : changes)
            if (change.buffer == weapon_overlay_order && change.offset < was.size())
                was[change.offset] = change.value;
        OA_CHECK(std::memcmp(was.data(), &order, sizeof order) == 0);
        OA_CHECK(f.visible_used == f.visible.size());
        size_t event = 0;
        size_t ring = 0;
        const char* labels[] = {
            "weapon 0 - area of effect", "weapon 0 - coverage", "attack length"
        };
        for (const auto& call : calls) {
            if (call.called == weapon_overlay_calls_ring) {
                // The circle draws its segments, all on the battlefield here, then its label.
                const auto radius = static_cast<int32_t>(call.arguments[2].offset);
                const auto segments = oa::ui::order_marks::circle_segments(radius);
                OA_CHECK(event + 2 < f.events.size());
                if (event + 2 >= f.events.size())
                    break;
                OA_CHECK(f.events[event++].kind == Fake::Event::state);
                const auto& drawn = f.events[event++];
                OA_CHECK(drawn.kind == Fake::Event::submit);
                OA_CHECK(drawn.vertices.size() == size_t(segments) * 2);
                OA_CHECK(drawn.vertices[0].colour == uint32_t(call.arguments[3].offset));
                const auto& text = f.events[event++];
                OA_CHECK(text.kind == Fake::Event::label && ring < 3 && text.text == labels[ring]);
                ++ring;
            } else if (call.called == weapon_overlay_calls_set_state) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::set_state);
                if (event < f.events.size())
                    OA_CHECK(f.events[event].values[0] == call.arguments[1].offset);
                ++event;
            } else if (call.called == weapon_overlay_calls_blit) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::blit);
                if (event < f.events.size()) {
                    const auto& v = f.events[event].values;
                    OA_CHECK(v[0] == call.arguments[0].offset / 16);
                    for (size_t i = 1; i < 6; ++i)
                        OA_CHECK(uint32_t(v[i]) == uint32_t(call.arguments[i].offset));
                }
                ++event;
            }
        }
        OA_CHECK(event == f.events.size());
    }
}

/// The circles the order's bound unit gets, drawn by the view's circle drawing.
struct RingCapture {
    KingdomsUnit unit{};
    KingdomsUnitDef row{};
    KingdomsWeapon blast{};
    KingdomsDrawHolder holder{};
    /// Colour and vertex count of each batch submitted.
    std::vector<std::pair<uint32_t, size_t>> batches{};

    static RingCapture& from(void* p) { return *static_cast<RingCapture*>(p); }

    hud::MarkHooks hooks() {
        hud::MarkHooks h{};
        h.context = this;
        h.unit = [](void* p, oa_ref32 ref) -> const KingdomsUnit& {
            OA_CHECK(ref == 7);
            return from(p).unit;
        };
        h.definition = [](void* p, oa_ref32) -> const KingdomsUnitDef& { return from(p).row; };
        h.weapon = [](void* p, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == 1);
            return from(p).blast;
        };
        h.draw.context = this;
        h.draw.holder = [](void* p) -> KingdomsDrawHolder& { return from(p).holder; };
        h.draw.acquire = [](void*, KingdomsDrawHolder&) { return oa_ref32{5}; };
        h.draw.leave = [](void*, KingdomsDrawHolder&) {};
        h.state = [](void*, oa_ref32 backend, uint32_t mode, uint32_t value) {
            OA_CHECK(backend == 5 && mode == 1 && value == 0);
        };
        h.submit = [](void* p, oa_ref32, uint32_t primitive, std::span<const Vertex> vertices) {
            OA_CHECK(primitive == 2 && !vertices.empty());
            from(p).batches.emplace_back(vertices.front().colour, vertices.size());
        };
        return h;
    }
};

/// The program's own label of each listed range, in its order.
constexpr std::string_view range_labels[] = {
    "mincloak",
    "sight",
    "radar",
    "build distance",
    "transport distance",
    "maneuver",
    "kamikazedistance",
    "armor adjustment",
    "attack adjustment",
    "joy adjustment",
};

/// Each labelled range drawn by the view's circle drawing, all on the battlefield.
void check_unit_ranges() {
    for (const auto& c : unit_ranges_cases) {
        struct Capture : RingCapture {
            std::vector<std::string> labels{};
        } capture{};

        auto& row = capture.row;
        row.adjust_armor.radius = c.defs_armor;
        row.adjust_attack.radius = c.defs_attack;
        row.adjust_joy.radius = c.defs_joy;
        row.sight_distance = c.defs_sight;
        row.radar_distance = c.defs_radar;
        row.min_cloak_distance = c.defs_cloak;
        row.build_distance = static_cast<uint16_t>(c.defs_build);
        row.maneuver_leash = static_cast<uint16_t>(c.defs_leash);
        row.kamikaze_distance = static_cast<uint16_t>(c.defs_kamikaze);
        row.transport_distance = static_cast<uint16_t>(c.defs_transport);
        KingdomsWeapon ranged[2]{};
        ranged[0].range = c.weapon_a_range;
        ranged[1].range = c.weapon_b_range;
        const auto slot = [](oa::test::Ref ref) -> oa_ref32 {
            return ref.buffer == unit_ranges_weapon_a   ? 1
                   : ref.buffer == unit_ranges_weapon_b ? 2
                                                        : 0;
        };
        auto& unit = capture.unit;
        unit.weapons[0].weapon = slot(c.unit_weapon0);
        unit.weapons[1].weapon = slot(c.unit_weapon1);
        unit.weapons[2].weapon = slot(c.unit_weapon2);
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        constexpr int32_t far = 1 << 20;
        auto hooks = capture.hooks();
        static KingdomsWeapon* weapons{};
        weapons = ranged;
        hooks.weapon = [](void*, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == 1 || ref == 2);
            return weapons[ref == 2 ? 1 : 0];
        };
        hooks.label = [](void* p, int32_t, int32_t, const char* text, int32_t font, int32_t limit) {
            OA_CHECK(font == -1 && limit == 0x200);
            static_cast<Capture*>(static_cast<RingCapture*>(p))->labels.emplace_back(text);
        };
        hud::MarkView marks{game, {}, {-far, -far, far, far}, 0, hooks};
        hud::sim_load_unit_ranges(marks, view::OrderFrame{}, unit);
        size_t batch = 0;
        size_t text = 0;
        for (const auto& call : std::span(unit_ranges_calls).subspan(c.first_call, c.call_count)) {
            const auto radius = static_cast<int32_t>(call.arguments[2].offset);
            const auto segments = oa::ui::order_marks::circle_segments(radius);
            if (segments <= 0)
                continue;
            OA_CHECK(batch < capture.batches.size());
            if (batch >= capture.batches.size())
                break;
            OA_CHECK(capture.batches[batch].first == uint32_t(call.arguments[3].offset));
            OA_CHECK(capture.batches[batch].second == size_t(segments) * 2);
            ++batch;
            OA_CHECK(text < capture.labels.size());
            ++text;
        }
        OA_CHECK(batch == capture.batches.size() && text == capture.labels.size());
        // The labels follow the program's list, and the weapons theirs.
        size_t listed = 0;
        for (const auto& label : capture.labels) {
            if (label.starts_with("weapon"))
                continue;
            while (listed < std::size(range_labels) && range_labels[listed] != label)
                ++listed;
            OA_CHECK(listed < std::size(range_labels));
        }
    }
}

void check_ranges() {
    for (const auto& c : circles_cases) {
        RingCapture capture{};
        auto& unit = capture.unit;
        unit.motion = c.unit_motion;
        unit.activity = c.unit_activity;
        auto& row = capture.row;
        row.sight_distance = c.defs_sight;
        row.min_cloak_distance = c.defs_cloak;
        row.kamikaze_distance = c.defs_reach;
        row.trait_flags = c.defs_flags;
        row.explode_as = 1;
        capture.blast.area_of_effect = c.blast_area;
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        constexpr int32_t far = 1 << 30;
        hud::MarkView marks{game, {}, {-far, -far, far, far}, 0, capture.hooks()};
        sim::orders::KingdomsOrder order{};
        order.bound = 7;
        hud::render_draw_range_rings(marks, view::OrderFrame{}, order);
        // Every circle of a positive radius is one batch of two vertices a segment, all inside.
        size_t batch = 0;
        for (const auto& call : std::span(circles_calls).subspan(c.first_call, c.call_count)) {
            const auto radius = static_cast<int32_t>(call.arguments[2].offset);
            const auto segments = oa::ui::order_marks::circle_segments(radius);
            if (segments <= 0)
                continue;
            OA_CHECK(batch < capture.batches.size());
            if (batch >= capture.batches.size())
                break;
            OA_CHECK(capture.batches[batch].first == uint32_t(call.arguments[3].offset));
            OA_CHECK(capture.batches[batch].second == size_t(segments) * 2);
            ++batch;
        }
        OA_CHECK(batch == capture.batches.size());
    }
}

} // namespace

int main() {
    check_outcode();
    check_range_ring();
    check_target_ring();
    check_cursor_path();
    check_weapon_overlay();
    check_ranges();
    check_unit_ranges();
    return oa::test::check_exit_status();
}
