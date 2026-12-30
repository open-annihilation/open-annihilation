// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground projection, contour strokes, cell markings and the desktop scroll gate.
#include "oa/kingdoms/ui/hud/footprints.hpp"

#include "contour_cases.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
using namespace recorded_contours;
namespace map = oa::kingdoms::sim::map;
namespace gui = oa::kingdoms::ui::gui;

// clang-format off

inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/hud/tests/cases/footprints_test.txt"};

enum ProjectBuffer : int8_t { project_screen, project_game, project_plots, project_point };

struct ProjectCase {
    oa::test::Ref pos{};
    oa::test::Ref sx{};
    oa::test::Ref sy{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t plots_a{};
    uint8_t plots_b{};
    uint8_t plots_c{};
    uint8_t plots_d{};
    uint32_t point_x{};
    uint32_t point_z{};
    oa::test::Ref match{};
    /// Index into project_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& project_cases = reference_file.cases<ProjectCase, 4>("project");
inline const auto& project_changes = reference_file.changes<24>("project");


enum WholeBuffer : int8_t { whole_screen, whole_game, whole_plots };

struct WholeCase {
    int32_t x{};
    int32_t z{};
    oa::test::Ref sx{};
    oa::test::Ref sy{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t plots_a{};
    uint8_t plots_b{};
    uint8_t plots_c{};
    uint8_t plots_d{};
    oa::test::Ref match{};
    /// Index into whole_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& whole_cases = reference_file.cases<WholeCase, 4>("whole");
inline const auto& whole_changes = reference_file.changes<24>("whole");


enum ContourBuffer : int8_t { contour_game, contour_quad, contour_heights };

struct ContourCase {
    oa::test::Ref corners{};
    oa::test::Ref samples{};
    uint8_t game_sea{};
    uint32_t game_colors[9]{};
    int32_t quad_xy[8]{};
    uint8_t heights_values[4]{};
    oa::test::Ref match{};
    int32_t step{};
    int32_t phase{};
    /// Index into contour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ContourCalled : uint8_t { contour_calls_line };

inline const auto& contour_cases = reference_file.cases<ContourCase, 4>("contour");
inline const auto& contour_calls = reference_file.calls<ContourCalled, 5, 46>("contour");


enum OverlayBuffer : int8_t { overlay_game, overlay_plots, overlay_ui, overlay_screen, overlay_search, overlay_cells, overlay_los, overlay_sight, overlay_units, overlay_def, overlay_grid, overlay_words };

struct OverlayCase {
    const char* name{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_mode{};
    int32_t game_limit{};
    uint8_t game_seat{};
    uint8_t game_sea{};
    uint32_t game_owner{};
    uint32_t game_special{};
    uint32_t game_tone{};
    int32_t game_pitch{};
    uint16_t game_first{};
    uint16_t game_last{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_h4{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h7{};
    uint8_t plots_h8{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint8_t plots_h11{};
    uint8_t plots_h37{};
    uint8_t plots_h38{};
    uint8_t plots_h41{};
    uint8_t plots_h42{};
    uint16_t plots_ground{};
    uint16_t plots_air{};
    uint16_t plots_feature{};
    uint16_t plots_marks{};
    int32_t screen_bottom{};
    int32_t search_width{};
    uint8_t cells_mark{};
    uint8_t cells_dir{};
    uint8_t cells_far{};
    uint8_t los_data[5]{};
    uint16_t sight_bits{};
    uint16_t sight_far{};
    uint32_t units_zero{};
    uint32_t units_past{};
    uint32_t units_flags{};
    int32_t grid_width{};
    int32_t grid_height{};
    uint32_t words_word{};
    uint32_t words_far{};
    oa::test::Ref match{};
    int32_t step{};
    int32_t phase{};
    oa::test::Ref interface_state{};
    /// Index into overlay_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OverlayCalled : uint8_t { overlay_calls_line, overlay_calls_polygon, overlay_calls_box };

inline const auto& overlay_cases = reference_file.cases<OverlayCase, 54>("overlay");
inline const auto& overlay_calls = reference_file.calls<OverlayCalled, 5, 310>("overlay");


enum GuardBuffer : int8_t { guard_slot };

struct GuardCase {
    oa::test::Ref dest{};
    oa::test::Ref result{};
    /// Index into guard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into guard_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GuardCalled : uint8_t { guard_calls_mutex, guard_calls_acquire };

inline const auto& guard_cases = reference_file.cases<GuardCase, 2>("guard");
inline const auto& guard_changes = reference_file.changes<4>("guard");
inline const auto& guard_calls = reference_file.calls<GuardCalled, 1, 4>("guard");


enum ScrollBuffer : int8_t { scroll_root, scroll_slots, scroll_windows, scroll_texts };

struct ScrollCase {
    oa::test::Ref root_begin{};
    oa::test::Ref root_end{};
    uint8_t windows_shown0{};
    uint8_t windows_shown1{};
    uint8_t windows_shown2{};
    uint8_t windows_shown3{};
    uint8_t windows_shown4{};
    uint8_t texts_text0[16]{};
    uint8_t texts_text1[16]{};
    uint8_t texts_text2[16]{};
    uint8_t texts_text3[16]{};
    uint8_t texts_text4[16]{};
    uint8_t result{};
    /// Index into scroll_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScrollCalled : uint8_t { scroll_calls_mutex, scroll_calls_acquire, scroll_calls_root, scroll_calls_release };

inline const auto& scroll_cases = reference_file.cases<ScrollCase, 7>("scroll");
inline const auto& scroll_calls = reference_file.calls<ScrollCalled, 1, 35>("scroll");


// Coordinates passed to the filled shapes, in drawing order.
struct Shape {
    uint32_t call{};
    int32_t xy[8]{};
};
constexpr Shape shapes[] = {
{8,{-8,-43,2,-33}},
{11,{8,-46,18,-36}},
{16,{-8,-25,2,-15}},
{19,{8,-28,18,-18}},
{28,{24,-14,34,-4}},
{31,{-8,-43,2,-33}},
{34,{-8,-43,2,-33}},
{37,{8,-46,18,-36}},
{40,{-8,-25,2,-15}},
{43,{8,-28,18,-18}},
{46,{6,-36,16,-26}},
{51,{-3,-38,13,-41,13,-25,-3,-29}},
{62,{-3,-38,13,-41,13,-25,-3,-29}},
{71,{-3,-38,13,-41,13,-25,-3,-29}},
{240,{-3,-38,13,-41,13,-25,-3,-29}},
{251,{-8,-43,2,-33}},
{254,{8,-46,18,-36}},
{257,{-8,-25,2,-15}},
{260,{8,-28,18,-18}},
{275,{-3,-38,13,-41,13,-25,-3,-29}},
{290,{-3,-38,13,-41,13,-25,-3,-29}},
{299,{-3,-38,13,-41,13,-25,-3,-29}},
};
// clang-format on

template <class Case, class Change>
void check_words(
    const Case& sample, const Change* changes, int buffer, std::span<const uint32_t> actual
) {
    std::array<uint32_t, 2> expected{};
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        OA_CHECK(change.buffer == buffer);
        expected[change.offset / 4] |= static_cast<uint32_t>(change.value)
                                       << (8 * (change.offset % 4));
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
        OA_CHECK(actual[i] == expected[i]);
}

template <class Case, class Change>
void project(const Case& sample, const Change* changes, int buffer) {
    KingdomsGame game{};
    game.view_x = sample.game_view_x;
    game.view_y = sample.game_view_y;
    game.map_tiles_x = sample.game_width;
    game.map_tiles_y = sample.game_height;
    map::MapPlot plots[4]{};
    plots[0].height = sample.plots_a;
    plots[1].height = sample.plots_b;
    plots[2].height = sample.plots_c;
    plots[3].height = sample.plots_d;
    ScreenPoint result{};
    if constexpr (requires { sample.point_x; }) {
        result = ui_hud_project_ground(
            game,
            plots,
            {static_cast<int32_t>(sample.point_x), 0, static_cast<int32_t>(sample.point_z)}
        );
    } else {
        result = ui_hud_project_path_point(game, plots, sample.x, sample.z);
    }
    const uint32_t words[] = {static_cast<uint32_t>(result.x), static_cast<uint32_t>(result.y)};
    check_words(sample, changes, buffer, words);
}

struct Stroke {
    OverlayCalled kind{};
    CellQuad corners{};
    uint32_t ink{};
};

struct Drawing {
    KingdomsGame game{};
    uint32_t palette[256]{};
    std::vector<Stroke> strokes;
    bool intermediate{};

    static void line(void* ctx, ScreenPoint a, ScreenPoint b, uint32_t ink) {
        static_cast<Drawing*>(ctx)->strokes.push_back({overlay_calls_line, {a, b}, ink});
    }

    static void box(void* ctx, ScreenPoint a, ScreenPoint b, uint32_t ink) {
        static_cast<Drawing*>(ctx)->strokes.push_back({overlay_calls_box, {a, b}, ink});
    }

    static void polygon(void* ctx, CellQuad& q, uint8_t index) {
        auto& d = *static_cast<Drawing*>(ctx);
        d.strokes.push_back({overlay_calls_polygon, q, index});
        if (d.intermediate) {
            int32_t left = q[0].x, top = q[0].y;
            for (const auto p : q) {
                if (p.x < left)
                    left = p.x;
                if (p.y < top)
                    top = p.y;
            }
            for (auto& p : q) {
                p.x -= left;
                p.y -= top;
            }
        }
    }

    template <class Case>
    CellDisplay display(const Case& sample) {
        game.sea_level = sample.game_sea;
        if constexpr (requires { sample.game_colors; })
            std::copy_n(sample.game_colors, 9, palette + 12);
        return {game, palette, sample.step, sample.phase, {this, line, polygon, box}};
    }

    template <class Case, class Call>
    void check(const Case& sample, const Call* calls) const {
        OA_CHECK(strokes.size() == sample.call_count);
        for (std::size_t i = 0; i < strokes.size() && i < sample.call_count; ++i) {
            const auto index = sample.first_call + i;
            const auto& expected = calls[index];
            const auto& stroke = strokes[i];
            const auto& q = stroke.corners;
            OA_CHECK(static_cast<int>(expected.called) == static_cast<int>(stroke.kind));
            if (expected.argument_count == 5) {
                OA_CHECK(q[0].x == static_cast<int32_t>(expected.arguments[0].offset));
                OA_CHECK(q[0].y == static_cast<int32_t>(expected.arguments[1].offset));
                OA_CHECK(q[1].x == static_cast<int32_t>(expected.arguments[2].offset));
                OA_CHECK(q[1].y == static_cast<int32_t>(expected.arguments[3].offset));
                OA_CHECK(stroke.ink == expected.arguments[4].offset);
            } else {
                OA_CHECK(expected.argument_count == 2);
                OA_CHECK(expected.arguments[0].buffer == -2);
                if (stroke.kind == overlay_calls_polygon)
                    OA_CHECK(stroke.ink == static_cast<uint8_t>(expected.arguments[1].offset));
                else
                    OA_CHECK(stroke.ink == expected.arguments[1].offset);
                const auto* shape =
                    std::find_if(std::begin(shapes), std::end(shapes), [&](const Shape& item) {
                        return item.call == index;
                    });
                OA_CHECK(shape != std::end(shapes));
                if (shape != std::end(shapes)) {
                    for (std::size_t j = 0; j < 4; ++j) {
                        OA_CHECK(q[j].x == shape->xy[2 * j]);
                        OA_CHECK(q[j].y == shape->xy[2 * j + 1]);
                    }
                }
            }
        }
    }
};

void contours() {
    for (const auto& c : span_cases) {
        Drawing d;
        ui_hud_trace_cell_span(
            d.display(c), {{c.ax, c.ay}, c.ah}, {{c.bx, c.by}, c.bh}, {{c.cx, c.cy}, c.ch}
        );
        d.check(c, span_calls);
    }
    for (const auto& c : contour_cases) {
        Drawing d;
        CellQuad q{};
        CellHeights h{};
        for (std::size_t i = 0; i < 4; ++i) {
            q[i] = {c.quad_xy[2 * i], c.quad_xy[2 * i + 1]};
            h[i] = c.heights_values[i];
        }
        ui_hud_walk_cell_row(d.display(c), q, h);
        d.check(c, contour_calls);
    }
}

void overlays() {
    for (const auto& c : overlay_cases) {
        Drawing d;
        d.intermediate = std::string_view(c.name) == "intermediate surface";
        d.game.view_x = c.game_view_x;
        d.game.view_y = c.game_view_y;
        d.game.map_tiles_x = c.game_width;
        d.game.map_tiles_y = c.game_height;
        d.game.periodic_seat = c.game_seat;
        d.game.players[2].los_pitch = static_cast<uint32_t>(c.game_pitch);
        d.palette[7] = c.game_owner;
        d.palette[128] = c.game_special;
        d.palette[16] = c.game_tone;
        map::MapPlot plots[48]{};
        const uint8_t heights[] = {
            c.plots_h0,
            c.plots_h1,
            c.plots_h2,
            c.plots_h3,
            c.plots_h4,
            c.plots_h5,
            c.plots_h6,
            c.plots_h7,
            c.plots_h8,
            c.plots_h9,
            c.plots_h10,
            c.plots_h11
        };
        for (std::size_t i = 0; i < 12; ++i)
            plots[i].height = heights[i];
        plots[37].height = c.plots_h37;
        plots[38].height = c.plots_h38;
        plots[41].height = c.plots_h41;
        plots[42].height = c.plots_h42;
        plots[0].ground_unit = c.plots_ground;
        plots[0].air_unit = c.plots_air;
        plots[0].feature = c.plots_feature;
        plots[0].marks = c.plots_marks;
        map::PathSearch search{};
        search.width = c.search_width;
        map::SearchCell cells[48]{};
        cells[0] = {c.cells_mark, c.cells_dir, 0};
        cells[37].mark = c.cells_far;
        uint16_t sight[16]{};
        sight[0] = c.sight_bits;
        sight[8] = c.sight_far;
        KingdomsUnit units[4]{};
        units[0].flags = c.units_zero;
        units[0].def = 1;
        units[3].flags = c.units_past;
        units[3].def = 1;
        units[1].flags = c.units_flags;
        units[1].def = 1;
        KingdomsUnitDef definitions[2]{};
        definitions[1].movement_class = 1;
        uint32_t words[8]{};
        words[0] = c.words_word;
        words[5] = c.words_far;
        const MovementGrid grids[] = {
            {{0, 0, static_cast<uint32_t>(c.grid_width), static_cast<uint32_t>(c.grid_height)},
             words}
        };
        const CellOverlay overlay{
            plots,
            c.game_mode,
            c.game_limit,
            c.screen_bottom,
            c.los_data,
            &search,
            cells,
            sight,
            c.game_first,
            c.game_last,
            {units, 3},
            definitions,
            grids
        };
        ui_hud_draw_footprint_cells(d.display(c), overlay);
        d.check(c, overlay_calls);
    }
}

struct Desktop {
    KingdomsUiBlock block{};
    KingdomsWindow windows[5]{};
    char names[5][16]{};
    oa_ref32 slots[5] = {1, 2, 3, 4, 5};
    uint32_t word{};
    std::vector<ScrollCalled> order;
    static constexpr oa_ref32 root_ref = 10;
    static constexpr oa_ref32 entries = 100;

    static uint8_t* bytes(void* ctx, oa_ref32 ref) {
        auto& self = *static_cast<Desktop*>(ctx);
        if (ref == root_ref)
            return reinterpret_cast<uint8_t*>(&self.block);
        if (ref >= entries && ref < entries + 20)
            return reinterpret_cast<uint8_t*>(self.slots) + (ref - entries);
        OA_CHECK(ref >= 1 && ref <= 5);
        return reinterpret_cast<uint8_t*>(&self.windows[ref - 1]);
    }

    static char* name(void* ctx, oa_ref32 ref) {
        return static_cast<Desktop*>(ctx)->names[ref - 1];
    }

    static oa_ref32 mutex(void* ctx) {
        static_cast<Desktop*>(ctx)->order.push_back(scroll_calls_mutex);
        return 77;
    }

    static uint32_t enter(void* ctx, oa_ref32 ref) {
        auto& self = *static_cast<Desktop*>(ctx);
        self.order.push_back(scroll_calls_acquire);
        OA_CHECK(ref == 77);
        return self.word;
    }

    static gui::DesktopRecords root(void* ctx) {
        static_cast<Desktop*>(ctx)->order.push_back(scroll_calls_root);
        gui::ToolkitStore store{};
        store.context = ctx;
        store.bytes = bytes;
        store.name_text = name;
        return {store, {}, root_ref};
    }

    static void leave(void* ctx, oa_ref32 ref) {
        OA_CHECK(ref == 77);
        static_cast<Desktop*>(ctx)->order.push_back(scroll_calls_release);
    }

    ScrollHooks hooks() { return {this, mutex, enter, root, leave}; }

    template <class Case, class Call>
    void check(const Case& sample, const Call* calls) const {
        OA_CHECK(order.size() == sample.call_count);
        for (std::size_t i = 0; i < order.size() && i < sample.call_count; ++i) {
            const auto& expected = calls[sample.first_call + i];
            OA_CHECK(static_cast<int>(order[i]) == static_cast<int>(expected.called));
            if (expected.argument_count)
                OA_CHECK(expected.arguments[0].offset == 77);
            if (order[i] == scroll_calls_mutex)
                OA_CHECK(expected.result.offset == 77);
        }
    }
};

void desktop() {
    for (const auto& c : guard_cases) {
        Desktop d;
        d.word = static_cast<uint32_t>(guard_calls[c.first_call + 1].result.offset);
        uint32_t slot = 123;
        OA_CHECK(&ui_hud_acquire_desktop_lock(slot, d.hooks()) == &slot);
        OA_CHECK(c.result.buffer == c.dest.buffer && c.result.offset == c.dest.offset);
        check_words(c, guard_changes, guard_slot, {&slot, 1});
        d.check(c, guard_calls);
    }
    for (const auto& c : scroll_cases) {
        Desktop d;
        d.word = static_cast<uint32_t>(scroll_calls[c.first_call + 1].result.offset);
        d.block.begin = Desktop::entries + static_cast<uint32_t>(c.root_begin.offset);
        d.block.end = Desktop::entries + static_cast<uint32_t>(c.root_end.offset);
        const uint8_t shown[] = {
            c.windows_shown0, c.windows_shown1, c.windows_shown2, c.windows_shown3, c.windows_shown4
        };
        const uint8_t* names[] = {
            c.texts_text0, c.texts_text1, c.texts_text2, c.texts_text3, c.texts_text4
        };
        for (uint32_t i = 0; i < 5; ++i) {
            d.windows[i].enabled = shown[i];
            d.windows[i].name = i + 1;
            std::memcpy(d.names[i], names[i], 16);
        }
        OA_CHECK(static_cast<uint8_t>(ui_hud_pick_end_banner(d.hooks())) == c.result);
        d.check(c, scroll_calls);
    }
}
} // namespace

int main() {
    for (const auto& c : project_cases)
        project(c, project_changes, project_screen);
    for (const auto& c : whole_cases)
        project(c, whole_changes, whole_screen);
    contours();
    overlays();
    desktop();
    return oa::test::check_exit_status();
}
