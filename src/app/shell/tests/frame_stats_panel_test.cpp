// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The statistics panel as every game shares it: in the battlefield's top
// right corner, under the rows the game keeps for itself, at the scale that
// fits the top right quarter; what its drawing asks of a game's painter, on
// the panel and in the colours of the grades; a game's figures counted once
// for each second and match; and the table of a game that names its rules
// and counts its models' textures.
#include "oa/app/shell/frame_pacing.hpp"
#include "oa/app/shell/frame_stats_panel.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/display_layout.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace frame_pacing = oa::app::frame_pacing;
namespace panel = oa::app::frame_stats_panel;
using frame_pacing::FrameMeasure;
using frame_pacing::FrameStatsRowKind;
using frame_pacing::kNanosecondsPerMillisecond;
using frame_pacing::kNanosecondsPerSecond;
using oa::ui::display_layout::Rect;
using panel::PanelColour;
using panel::PanelCorner;
using panel::PanelGround;

/// Rows the tests' game keeps along the battlefield's top.
constexpr int kKeptRows = 22;
/// Source pixels from one row to the next in these tests.
constexpr int kRowHeight = 10;
/// Source pixels across each character in these tests.
constexpr int kCharacterWidth = 4;

/// Measures every character as kCharacterWidth pixels wide.
///
/// @param text the text
/// @return the text's width
int fixed_width(void* /*context*/, std::string_view text) {
    return static_cast<int>(text.size()) * kCharacterWidth;
}

/// A layout of a size, with nothing in it.
///
/// @param width its columns
/// @param height its rows
/// @return the layout
panel::PanelLayout sized(int width, int height) {
    panel::PanelLayout layout{};
    layout.width = width;
    layout.height = height;
    return layout;
}

/// The panel sits in the battlefield's top right corner under the kept rows,
/// and takes the largest scale the top right quarter has room for.
void check_corner() {
    const PanelGround small{Rect{0, 0, 512, 432}, PanelCorner::top_right, kKeptRows};
    const Rect quarter = panel::battlefield_quarter(small);
    OA_CHECK(quarter.x == 256 && quarter.y == 0);
    OA_CHECK(quarter.width == 256 && quarter.height == 216);
    const auto low = panel::place_panel(sized(200, 150), small, 2);
    OA_CHECK(low.scale == 1);
    OA_CHECK(low.panel.x == 308 && low.panel.y == 26);
    OA_CHECK(low.panel.width == 200 && low.panel.height == 150);
    // The kept rows take room from the quarter: 22, the inset of 4 and 190
    // fill its 216 rows.
    OA_CHECK(panel::fits_quarter(sized(200, 190), small, 1));
    OA_CHECK(!panel::fits_quarter(sized(200, 191), small, 1));
    const PanelGround whole{Rect{0, 0, 512, 432}, PanelCorner::top_right};
    OA_CHECK(panel::fits_quarter(sized(200, 191), whole, 1));

    // A battlefield away from the canvas's corner, at scale 2: the inset
    // grows with the scale, and the kept rows do not.
    const PanelGround large{Rect{10, 30, 1792, 1000}, PanelCorner::top_right, kKeptRows};
    const auto high = panel::place_panel(sized(200, 150), large, 2);
    OA_CHECK(high.scale == 2);
    OA_CHECK(high.panel.x == 10 + 1792 - 8 - 400 && high.panel.y == 30 + 22 + 8);

    // The bottom right corner keeps its rows at the bottom.
    const PanelGround bottom{Rect{0, 0, 512, 432}, PanelCorner::bottom_right, kKeptRows};
    const auto under = panel::place_panel(sized(200, 150), bottom, 1);
    OA_CHECK(under.panel.y == 432 - 22 - 4 - 150);
    // An odd row belongs to the bottom quarter.
    const Rect odd{0, 0, 513, 433};
    OA_CHECK(panel::battlefield_quarter({odd, PanelCorner::top_right}).height == 216);
    OA_CHECK(panel::battlefield_quarter({odd, PanelCorner::bottom_right}).height == 217);
}

/// One rectangle a painter was asked for.
struct Fill {
    Rect box{};
    PanelColour colour{};
    uint32_t opacity{};
};

/// One text a painter was asked for.
struct Text {
    int x{};
    int y{};
    std::string view{};
    PanelColour colour{};
    int scale{};
};

/// What a painter was asked for, in order.
struct Asked {
    std::vector<Fill> fills{};
    std::vector<Text> texts{};
};

/// Returns a painter that writes down what it is asked for.
///
/// @param asked where to write
/// @return the painter
panel::PanelPainter recorder(Asked& asked) {
    panel::PanelPainter painter{};
    painter.context = &asked;
    painter.fill = [](void* context, const Rect& box, PanelColour colour, uint32_t opacity) {
        static_cast<Asked*>(context)->fills.push_back({box, colour, opacity});
    };
    painter.text =
        [](void* context, int x, int y, std::string_view view, PanelColour colour, int scale) {
            static_cast<Asked*>(context)->texts.push_back({x, y, std::string(view), colour, scale});
        };
    return painter;
}

/// Finds a text a painter was asked for.
///
/// @param asked what it was asked for
/// @param view the text
/// @return the text; null when it was not asked for
const Text* find_text(const Asked& asked, std::string_view view) {
    for (const Text& text : asked.texts)
        if (text.view == view)
            return &text;
    return nullptr;
}

/// The drawing keeps to the panel, darkens the battlefield first, and shows
/// each graph bar and each time in its grade's colour.
void check_drawing() {
    frame_pacing::FrameStatsWindow window{};
    window.allowance_ns = 10 * kNanosecondsPerMillisecond;
    uint64_t now = kNanosecondsPerSecond;
    frame_pacing::roll_frame_stats(window, now);
    // The latest frame passes a tick and the graph's top.
    for (const uint64_t milliseconds : {8, 20, 60}) {
        const uint64_t frame = milliseconds * kNanosecondsPerMillisecond;
        frame_pacing::note_frame_measure(window, FrameMeasure::frame, frame);
    }
    now += kNanosecondsPerSecond;
    OA_CHECK(frame_pacing::roll_frame_stats(window, now));
    const auto table = frame_pacing::frame_stats_table(window, {}, {});
    const panel::TextWidthHooks measure{nullptr, fixed_width};
    const PanelGround ground{Rect{0, 0, 1600, 1000}, PanelCorner::top_right, kKeptRows};
    const auto fit = panel::fit_panel(
        frame_pacing::frame_stats_widest_table(table.shape), measure, kRowHeight, ground, 2
    );
    OA_CHECK(fit.left_out == 0 && fit.place.scale == 2);
    const auto drawn = panel::drawn_place(fit, table.row_count);
    OA_CHECK(drawn.panel.x + drawn.panel.width == 1600 - 8);
    OA_CHECK(drawn.panel.y == kKeptRows + 8);

    Asked asked{};
    panel::draw_panel(table, window, fit, measure, recorder(asked));
    OA_CHECK(!asked.fills.empty());
    if (asked.fills.empty())
        return;
    const Fill& ground_fill = asked.fills.front();
    OA_CHECK(ground_fill.box.x == 0 && ground_fill.box.y == 0);
    OA_CHECK(ground_fill.box.width == drawn.panel.width);
    OA_CHECK(ground_fill.box.height == drawn.panel.height);
    OA_CHECK(ground_fill.colour == PanelColour::dark_edge);
    OA_CHECK(ground_fill.opacity == panel::kPanelOpacity);
    for (const Fill& fill : asked.fills) {
        OA_CHECK(fill.box.x >= 0 && fill.box.x + fill.box.width <= drawn.panel.width);
        OA_CHECK(fill.box.y >= 0 && fill.box.y + fill.box.height <= drawn.panel.height);
    }
    // The newest frame's bar at the graph's right edge: the graph's whole
    // height, in the colour of a time over a tick, and capped.
    const int right = drawn.graph.x + drawn.graph.width - drawn.panel.x;
    const int top = drawn.graph.y - drawn.panel.y;
    std::size_t bars = 0;
    std::size_t caps = 0;
    for (const Fill& fill : asked.fills) {
        if (fill.box.x + fill.box.width != right || fill.box.y != top)
            continue;
        if (fill.colour == PanelColour::over_tick && fill.box.height == drawn.graph.height)
            ++bars;
        if (fill.colour == PanelColour::graph_cap)
            ++caps;
    }
    OA_CHECK(bars == 1);
    OA_CHECK(caps == 1);
    // The frame row's times: 8 ms within the allowance of 10, 60 past a
    // tick, each ending at its column's right edge.
    const Text* least = find_text(asked, "8.00");
    const Text* most = find_text(asked, "60.00");
    OA_CHECK(least != nullptr && most != nullptr);
    if (least == nullptr || most == nullptr)
        return;
    OA_CHECK(least->colour == PanelColour::within_frame);
    OA_CHECK(most->colour == PanelColour::over_tick);
    OA_CHECK(most->scale == 2);
    const int most_right = most->x + 5 * kCharacterWidth * 2 + drawn.panel.x;
    OA_CHECK(most_right == drawn.value_right[frame_pacing::kFrameStatsMostColumn]);
}

/// A game's figures: how often its match was counted.
struct CountedGame {
    uint32_t counts{};
    panel::FrameStatsCensus census{};
};

/// The figures are counted once for each second and match, and every frame of
/// the second shows the same.
void check_census() {
    frame_pacing::FrameStatsWindow window{};
    window.measuring_since_ns = kNanosecondsPerSecond;
    CountedGame game{};
    int first_match = 0;
    int next_match = 0;
    panel::FrameStatsSource source{};
    source.context = &game;
    source.window = &window;
    source.census = &game.census;
    source.match = &first_match;
    source.count = [](void* context, panel::FrameStatsCensus& census) {
        census.units = 100 + ++static_cast<CountedGame*>(context)->counts;
    };
    source.notes = [](void* context) {
        frame_pacing::FrameStatsNotes notes{};
        notes.units = static_cast<CountedGame*>(context)->census.units;
        notes.textures_shown = true;
        notes.textures = 37;
        notes.textures_animated = 4;
        return notes;
    };
    source.renderer = [](void*) { return frame_pacing::FrameStatsRenderer{}; };
    source.display = [](void*) { return frame_pacing::FrameStatsDisplay{}; };
    source.game = [](void*) {
        frame_pacing::FrameStatsGame named{};
        named.rules = "Kingdoms";
        return named;
    };
    const auto table = panel::read_table(source);
    OA_CHECK(game.counts == 1);
    static_cast<void>(panel::read_table(source));
    OA_CHECK(game.counts == 1);
    window.measuring_since_ns += kNanosecondsPerSecond;
    static_cast<void>(panel::read_table(source));
    OA_CHECK(game.counts == 2);
    source.match = &next_match;
    static_cast<void>(panel::read_table(source));
    OA_CHECK(game.counts == 3);

    // The rules by name, the units as counted, and the models' textures in
    // the last row.
    OA_CHECK(table.rows[0].kind == FrameStatsRowKind::mode);
    OA_CHECK(table.rows[0].label.view() == "Kingdoms");
    bool units = false;
    for (std::size_t row = 0; row < table.row_count; ++row)
        units =
            units || (table.rows[row].label.view() == "units" &&
                      table.rows[row].values[frame_pacing::kFrameStatsMeanColumn].view() == "101");
    OA_CHECK(units);
    const auto& last = table.rows[table.row_count - 1];
    OA_CHECK(last.label.view() == "textures");
    OA_CHECK(last.values[frame_pacing::kFrameStatsMeanColumn].view() == "37");
    OA_CHECK(last.note.view() == "4 animated");
    const auto widest = frame_pacing::frame_stats_widest_table(table.shape);
    OA_CHECK(widest.row_count == table.row_count);
    OA_CHECK(widest.rows[widest.row_count - 1].label.view() == "textures");
    // A game that names no rules and counts no textures keeps the units'
    // picture's row.
    const auto plain = frame_pacing::frame_stats_table(window, {}, {});
    OA_CHECK(plain.rows[0].label.view() == "Standard 3.1");
    OA_CHECK(plain.rows[plain.row_count - 1].label.view() == "models");
}

} // namespace

/// Runs the checks.
///
/// @return 0 when every check holds
int main() {
    check_corner();
    check_drawing();
    check_census();
    return oa::test::check_exit_status();
}
