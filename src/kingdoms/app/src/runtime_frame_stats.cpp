// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The performance statistics over a battle: this game's figures for the
// shell's panel, and the panel painted into the battle's picture.

#include "runtime_frame_stats.hpp"

#include "match_setup.hpp"
#include "menu_controls.hpp"
#include "window.hpp"

#include "oa/app/shell/settings_store.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/kit/text.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {

namespace pacing = oa::app::frame_pacing;
namespace panel = oa::app::frame_stats_panel;
namespace text_font = oa::platform::text_font;
namespace kit = oa::ui::kit;
using match_calls::Setup;
using oa::ui::display_layout::Rect;
using oa::ui::engine_settings::Renderer;
using pacing::FrameMeasure;
using pacing::steady_now_ns;

BattleFrameStats::BattleFrameStats() = default;
BattleFrameStats::~BattleFrameStats() = default;

namespace {

/// The panel's rows from one line of text to the next.
constexpr int kRowHeight = 13;
/// Rows between a line's top and its capitals.
constexpr int kCapitalsInset = 1;
/// One channel's full light, and a pixel's full cover.
constexpr int32_t kFull = 255;

/// The panel's colours, by PanelColour: red, green and blue.
constexpr std::array<std::array<uint8_t, 3>, panel::kPanelColours> kColours{{
    {156, 148, 128}, // light_edge
    {0, 0, 0},       // dark_edge
    {216, 216, 208}, // label
    {164, 160, 148}, // note
    {92, 88, 80},    // rule
    {168, 164, 152}, // graph_line
    {255, 255, 255}, // graph_cap
    {76, 184, 76},   // within_frame
    {232, 208, 64},  // within_tick
    {232, 60, 48},   // over_tick
}};

/// Returns one of the panel's colours with an opacity.
///
/// @param colour the part of the panel
/// @param alpha the opacity, 0 to 255
/// @return red, green, blue and opacity
std::array<int32_t, 4> panel_rgba(panel::PanelColour colour, int32_t alpha) {
    const auto& rgb = kColours[static_cast<std::size_t>(colour)];
    return {rgb[0], rgb[1], rgb[2], alpha};
}

/// The type the panel is written in: the interface's small text.
constexpr kit::ModernType kPanelType = kit::modern_type(kit::FontRole::small, false);

/// Tells whether the count of units holds to what the player may know: a
/// network game that is not a recording.
bool hides_others(const Setup& state) {
    return state.room != nullptr && !state.recorded;
}

/// Counts the match for the statistics, and names the window's renderer.
void count_match(void* context, panel::FrameStatsCensus& census) {
    auto& state = *static_cast<Setup*>(context);
    auto& stats = *state.frame_stats;
    if (stats.window_shown != nullptr) {
        auto card = stats.window_shown->render_adapter();
        stats.driver = std::move(card.driver);
        stats.adapter = std::move(card.adapter);
        // Software draws on the processor, and its window's adapter only uploads.
        if (stats.drawn != Renderer::software)
            census.memory = card.memory;
    }
    census.units_others = hides_others(state);
    const auto& local = state.game.players[state.game.local_seat];
    const std::size_t first = census.units_others ? static_cast<std::size_t>(local.units_begin) : 0;
    const std::size_t last =
        census.units_others ? static_cast<std::size_t>(local.units_end) + 1 : state.slots.size();
    for (std::size_t slot = first; slot < std::min(last, state.slots.size()); ++slot) {
        if ((state.slots[slot].flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            continue;
        ++census.units;
        if (slot >= state.machines.size() || !state.machines[slot].owner)
            continue;
        ++census.scripted_units;
        census.script_threads +=
            static_cast<uint32_t>(state.machines[slot].owner->machine.active_count());
    }
}

/// Returns the rates and the counts of the frame being drawn.
pacing::FrameStatsNotes stats_notes(void* context) {
    const auto& state = *static_cast<const Setup*>(context);
    const auto& stats = *state.frame_stats;
    pacing::FrameStatsNotes notes{};
    if (stats.window_shown != nullptr)
        notes.max_frames_per_second = stats.window_shown->frame_rate();
    notes.paced_frames_per_second = notes.max_frames_per_second;
    notes.units = stats.census.units;
    notes.units_others = stats.census.units_others;
    notes.scripted_units = stats.census.scripted_units;
    notes.script_threads = stats.census.script_threads;
    notes.units_drawn = static_cast<uint32_t>(std::max<int32_t>(state.game.hot_index, 0));
    notes.textures_shown = true;
    notes.textures = static_cast<uint32_t>(state.geometry.textures.size());
    notes.textures_animated = static_cast<uint32_t>(state.geometry.animations.size());
    return notes;
}

/// Returns the renderer the frame is drawn with, by its name in Settings.
pacing::FrameStatsRenderer stats_renderer(void* context) {
    const auto& stats = *static_cast<const Setup*>(context)->frame_stats;
    pacing::FrameStatsRenderer renderer{};
    renderer.tier = oa::ui::engine_settings::renderer_info(stats.drawn).caption;
    renderer.driver = stats.driver;
    renderer.adapter = stats.adapter;
    renderer.memory = stats.census.memory;
    return renderer;
}

/// Returns how the window shows the battle, and the battlefield's own size.
pacing::FrameStatsDisplay stats_display(void* context) {
    const auto& state = *static_cast<const Setup*>(context);
    const auto& stats = *state.frame_stats;
    pacing::FrameStatsDisplay display{};
    if (stats.window_shown != nullptr)
        stats.window_shown->read_display(display);
    display.frame_width = state.software->frame.width();
    display.frame_height = state.software->frame.height();
    const auto& area = battle_screen_area(state);
    display.target_width = area.x2 - area.x1 + 1;
    display.target_height = area.y2 - area.y1 + 1;
    return display;
}

/// Returns the game, this build's version and the mod.
pacing::FrameStatsGame stats_game(void* context) {
    const auto& stats = *static_cast<const Setup*>(context)->frame_stats;
    pacing::FrameStatsGame game{};
    game.rules = "Kingdoms";
    game.engine_version = panel::build_version();
    game.mod_name = stats.mod_name;
    game.mod_version = stats.mod_version;
    return game;
}

/// Where a battle's panel is painted.
struct PanelCanvas {
    MatchSoftware& display;
    text_font::FontStack& fonts;
    int32_t left{};
    int32_t top{};
    int32_t capitals{}; ///< rows the type's capitals stand, at a scale of 1
};

/// Returns a text's width in the panel's type.
int panel_text_width(void* context, std::string_view view) {
    return kit::modern_width(*static_cast<text_font::FontStack*>(context), view, kPanelType, 0);
}

/// Blends one of the panel's rectangles into the battle's picture. A
/// battlefield the card draws is darkened there (MatchSoftware::shade).
void fill_panel(void* context, const Rect& box, panel::PanelColour colour, uint32_t opacity) {
    const auto& canvas = *static_cast<const PanelCanvas*>(context);
    const auto alpha = std::min(static_cast<int32_t>(opacity), kFull);
    const int32_t left = canvas.left + box.x;
    const int32_t top = canvas.top + box.y;
    if (alpha < kFull) {
        const auto& rgb = kColours[static_cast<std::size_t>(colour)];
        canvas.display.shade({left, top, box.width, box.height, rgb, static_cast<uint8_t>(alpha)});
        return;
    }
    const auto rgba = panel_rgba(colour, alpha);
    const int32_t solid[4]{rgba[0], rgba[1], rgba[2], rgba[3]};
    fill_rectangle(canvas.display.frame, left, top, box.width, box.height, solid);
}

/// Writes one of the panel's texts into the battle's picture.
void write_panel(
    void* context, int x, int y, std::string_view view, panel::PanelColour colour, int scale
) {
    constexpr int32_t percent = 100;
    const auto& canvas = *static_cast<const PanelCanvas*>(context);
    const auto line = kit::modern_line(canvas.fonts, view, kPanelType, 0, scale * percent);
    const int32_t baseline = canvas.top + y + (kCapitalsInset + canvas.capitals) * scale;
    for (const auto& glyph : line.glyphs) {
        const auto& cover = glyph.coverage;
        const int32_t left = canvas.left + x + glyph.pen - cover.origin;
        const int32_t top = baseline - cover.baseline;
        for (int32_t row = 0; row < cover.height; ++row)
            for (int32_t column = 0; column < cover.width; ++column) {
                const auto at = static_cast<std::size_t>(row) * cover.width + column;
                if (cover.alpha[at] == 0)
                    continue;
                const auto rgba = panel_rgba(colour, cover.alpha[at]);
                const int32_t blended[4]{rgba[0], rgba[1], rgba[2], rgba[3]};
                fill_rectangle(canvas.display.frame, left + column, top + row, 1, 1, blended);
            }
    }
}

/// Notes a change of the panel's place for the run's report.
///
/// @param[in,out] stats the run's statistics
/// @param place where the panel is now; empty when it is gone
/// @param kept_rows the rows it stays below
void move_panel(
    BattleFrameStats& stats, const std::optional<panel::DrawnPanel>& place, int32_t kept_rows
) {
    const auto same = [](const Rect& a, const Rect& b) {
        return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
    };
    if (place && (!stats.place || !same(place->panel, stats.place->panel))) {
        std::ostringstream line;
        line << "Performance statistics at " << place->panel.x << ',' << place->panel.y << " size "
             << place->panel.width << 'x' << place->panel.height << " scale " << place->scale
             << ", below " << kept_rows << " rows, detail left out " << place->left_out;
        stats.news = line.str();
    } else if (!place && stats.place) {
        stats.news = "Performance statistics hidden";
    }
    stats.place = place;
}

} // namespace

void apply_stats_settings(
    BattleFrameStats& stats, const oa::ui::engine_settings::EngineSettings& settings
) {
    stats.settings_read = true;
    stats.shown = settings.frame_stats;
    pacing::set_frame_history_seconds(
        stats.window.history, static_cast<uint32_t>(settings.frame_graph)
    );
}

void begin_stats_frame(BattleFrameStats& stats, const Window* window) {
    const uint64_t now = steady_now_ns();
    stats.window_shown = window;
    if (stats.frame_began_ns != 0)
        pacing::note_frame_measure(stats.window, FrameMeasure::frame, now - stats.frame_began_ns);
    pacing::roll_frame_stats(stats.window, now);
    // The frames noted from here on are held to the window's own rate.
    stats.window.allowance_ns = pacing::frame_allowance_ns(
        window != nullptr ? window->frame_rate() : 0, pacing::FrameWait::precise
    );
    stats.frame_began_ns = now;
    stats.frame_ticks_ns = 0;
}

void note_stats_draw(BattleFrameStats& stats, uint64_t step_began_ns) {
    const uint64_t took = steady_now_ns() - step_began_ns;
    pacing::note_frame_measure(
        stats.window, FrameMeasure::draw, took - std::min(took, stats.frame_ticks_ns)
    );
}

void note_stats_present(BattleFrameStats& stats, uint64_t present_began_ns, uint64_t waited_ns) {
    if (stats.frame_began_ns == 0)
        return;
    const uint64_t now = steady_now_ns();
    const auto worked = [&](uint64_t began) {
        const uint64_t took = now - began;
        return took - std::min(took, waited_ns);
    };
    pacing::note_frame_measure(stats.window, FrameMeasure::present, worked(present_began_ns));
    pacing::note_frame_measure(stats.window, FrameMeasure::work, worked(stats.frame_began_ns));
}

void rest_stats(BattleFrameStats& stats) noexcept {
    stats.frame_began_ns = 0;
}

void set_battle_frame_stats(LiveBattle& battle, BattleFrameStats& stats) {
    if (battle.state)
        battle.state->frame_stats = &stats;
}

void begin_stats_tick(BattleFrameStats* stats) {
    if (stats != nullptr)
        stats->tick_began_ns = steady_now_ns();
}

void end_stats_tick(BattleFrameStats* stats) {
    if (stats == nullptr || stats->tick_began_ns == 0)
        return;
    const uint64_t took = steady_now_ns() - std::exchange(stats->tick_began_ns, 0);
    stats->frame_ticks_ns += took;
    pacing::note_frame_measure(stats->window, FrameMeasure::tick, took);
}

namespace match_calls {

void draw_frame_stats(Setup& state, int32_t kept_rows) {
    if (state.frame_stats == nullptr || !state.software)
        return;
    auto& stats = *state.frame_stats;
    if (!stats.shown) {
        move_panel(stats, std::nullopt, 0);
        return;
    }
    if (!stats.fonts)
        stats.fonts = text_font::FontStack::open(text_font::bundled_font_directory());
    if (!stats.fonts) {
        stats.shown = false;
        stats.news = "Performance statistics: the interface fonts could not be opened.";
        return;
    }
    panel::FrameStatsSource source{};
    source.context = &state;
    source.window = &stats.window;
    source.census = &stats.census;
    source.match = &state;
    source.count = count_match;
    source.notes = stats_notes;
    source.renderer = stats_renderer;
    source.display = stats_display;
    source.game = stats_game;
    const auto whole = panel::read_table(source);

    const auto& frame = state.software->frame;
    const auto& area = battle_screen_area(state);
    const panel::PanelGround ground{
        Rect{area.x1, area.y1, area.x2 - area.x1 + 1, area.y2 - area.y1 + 1},
        panel::PanelCorner::top_right,
        kept_rows
    };
    // The largest scale the panel may take is the one the other game's text
    // has at this size; it shrinks to the corner's quarter from there.
    const auto layout = oa::ui::display_layout::make_match_layout(frame.width(), frame.height());
    const int text_scale = std::max(1, static_cast<int>(std::lround(layout.scale)));
    const panel::TextWidthHooks measure{stats.fonts.get(), panel_text_width};
    const auto fit = panel::fit_panel(
        pacing::frame_stats_widest_table(whole.shape), measure, kRowHeight, ground, text_scale
    );
    const auto table = pacing::leave_out_detail(whole, fit.left_out);
    move_panel(stats, panel::drawn_place(fit, table.row_count), kept_rows);

    constexpr int32_t percent = 100;
    PanelCanvas canvas{
        *state.software,
        *stats.fonts,
        fit.place.panel.x,
        fit.place.panel.y,
        kit::modern_capitals(*stats.fonts, kPanelType, percent)
    };
    panel::draw_panel(
        table, stats.window, fit, measure, panel::PanelPainter{&canvas, fill_panel, write_panel}
    );
}

void toggle_frame_stats(Setup& state, int32_t asked) {
    if (state.frame_stats == nullptr)
        return;
    auto& stats = *state.frame_stats;
    if (asked >= 0) {
        stats.shown = asked != 0;
        return;
    }
    stats.shown = !stats.shown;
    oa::app::shell::choose_frame_stats(stats.shown);
}

} // namespace match_calls

} // namespace oa::kingdoms::app
