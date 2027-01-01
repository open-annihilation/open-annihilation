// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's panels: the unit panel, the build buttons, the leader board and
// drawing them all.

#include "match_setup.hpp"

#include "campaign.hpp"
#include "leader_board.hpp"
#include "menu_controls.hpp"
#include "runtime_camera.hpp"

#include "oa/app/shell/hud_scale.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/radar_frame.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"
#include "oa/kingdoms/ui/hud/readout.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/kingdoms/ui/text/startup.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/resource_figures.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// The match whose font the meter measures. The measure call has no context of its own.
Setup* meter_setup = nullptr;

/// Selects the battle font before measuring, so a width of zero cannot push the line off screen.
void measure_meter_text(int32_t font, const char* text, int32_t* width, int32_t* height) {
    int32_t measured_width = 0;
    int32_t measured_height = 0;
    if (meter_setup && meter_setup->software) {
        auto& fonts = meter_setup->battle_fonts;
        if (font < 0) {
            const auto face = fonts.load_face(
                meter_setup->artwork,
                meter_setup->software->frame,
                ui::text::fonts::default_font_file.data()
            );
            if (face >= 0)
                ui::text::fonts::text_set_active_font(fonts.font_handler(), face);
        }
        ui::text::fonts::gui_measure_font_text(
            fonts.font_handler(), fonts.font_store(), measured_width, measured_height, font, text
        );
    }
    if (width)
        *width = measured_width;
    if (height)
        *height = measured_height;
}

/// Holds a frame to at least 0.0001 s and stores that interval and its reciprocal.
void sample_frame_rate(ui::hud::ProfileMeters& meters) {
    using clock = std::chrono::steady_clock;
    static clock::time_point previous{};
    static bool seen = false;
    const auto now = clock::now();
    double seconds = 0.0001;
    if (seen) {
        seconds = std::chrono::duration<double>(now - previous).count();
        if (seconds < 0.0001)
            seconds = 0.0001;
    }
    seen = true;
    previous = now;
    meters.seconds = seconds;
    meters.fps = 1.0 / seconds;
}

/// Fills part of the battle's picture with a meter colour.
void paint_meter(
    void* context, int32_t left, int32_t top, int32_t width, int32_t height, uint32_t colour
) {
    const int32_t rgba[4]{
        static_cast<int32_t>((colour >> 16) & 0xffu),
        static_cast<int32_t>((colour >> 8) & 0xffu),
        static_cast<int32_t>(colour & 0xffu),
        255
    };
    fill_rectangle(display_match(context).software->frame, left, top, width, height, rgba);
}

/// Fills one profile bar up to its right and lower edges. A phase that took no time has no bar.
void fill_meter(void* context, const present::core::PictureRect& rect, uint32_t colour) {
    if (rect.x1 < rect.x2 && rect.y1 < rect.y2)
        paint_meter(context, rect.x1, rect.y1, rect.x2 - rect.x1, rect.y2 - rect.y1, colour);
}

/// Draws the one-pixel edge of the profile panel, all four of its sides included.
void stroke_meter(void* context, const present::core::PictureRect& rect, uint32_t colour) {
    const int32_t width = rect.x2 - rect.x1 + 1;
    const int32_t height = rect.y2 - rect.y1 + 1;
    paint_meter(context, rect.x1, rect.y1, width, 1, colour);
    paint_meter(context, rect.x1, rect.y2, width, 1, colour);
    paint_meter(context, rect.x1, rect.y1, 1, height, colour);
    paint_meter(context, rect.x2, rect.y1, 1, height, colour);
}

/// Holds the match the meter measures its texts for.
struct MeterOwner {
    /// Takes the measure call for a match.
    explicit MeterOwner(Setup& state) { meter_setup = &state; }

    /// Gives it back.
    ~MeterOwner() { meter_setup = nullptr; }

    MeterOwner(const MeterOwner&) = delete;
    MeterOwner& operator=(const MeterOwner&) = delete;
};

/// Returns the rows at the battlefield's top right that the game's own
/// readouts take: the frame-rate meter's two lines, the clock above the
/// leader board, and the leader board while it is shown.
int32_t top_readout_rows(Setup& setup) {
    constexpr int32_t meter_lines = 2, clock_rows = 25;
    const MeterOwner owner{setup};
    int32_t line = 0;
    measure_meter_text(-1, "0", nullptr, &line);
    return std::max({meter_lines * line, clock_rows, setup.leader_board.bottom});
}

/// Draws the frame-rate line and the profile bars while either display key is on.
void draw_frame_rate_meter(Setup& setup) {
    sample_frame_rate(setup.console_line.meters);
    const bool show =
        setup.console_line.keys.frame_rate != 0 || setup.game.phase_timer.phase_marks != 0;
    if (!show || !setup.software)
        return;
    if (setup.console_line.meters.fps > 0) {
        static bool reported = false;
        if (!reported) {
            reported = true;
            // The battle report is emptied at the end of the frame.
            std::printf("Frame rate %.6g\n", setup.console_line.meters.fps);
            std::fflush(stdout);
        }
    }
    ui::hud::ProfileHooks hooks{};
    hooks.context = &*setup.software;
    hooks.holder = [](void* context) {
        return display_match(context).battle.hooks.text_lock(context);
    };
    hooks.enter = [](void* context, oa_ref32 lock) -> const KingdomsUi& {
        return display_match(context).battle.hooks.enter(context, lock);
    };
    hooks.leave = [](void* context, oa_ref32 lock) {
        display_match(context).battle.hooks.leave(context, lock);
    };
    hooks.measure_string = measure_meter_text;
    hooks.outline = stroke_meter;
    hooks.bar = fill_meter;
    hooks.clock = setup.env.phase;
    hooks.text = setup.battle.text;

    const MeterOwner owner{setup};

    ui::hud::ui_hud_draw_profile_meters(setup.game, setup.console_line.meters, hooks);
}

/// Draws the mana of the players this one may see at the battlefield's top right:
/// each one's colour and name over the stored mana, its bar and the income.
///
/// @param setup the match
/// @param kept_rows the rows the panel stays below
/// @return the rows taken from the top, `kept_rows` when nobody is listed
int32_t draw_mana_panel(Setup& setup, int32_t kept_rows) {
    namespace figures = oa::ui::resource_figures;
    constexpr int32_t edge = 4, bar_rows = 5, amount_width = 48, income_width = 48;
    constexpr int32_t width = 2 * edge + amount_width + figures::bar_width + income_width;
    constexpr uint32_t red = 0x40, green = 0x80, blue = 0xff;
    constexpr uint32_t trough = 0, mana_colour = red << 16 | green << 8 | blue;
    const auto rows = match_calls::mana_rows(setup);
    if (rows.empty() || !setup.software)
        return kept_rows;
    const MeterOwner owner{setup};
    int32_t line = 0;
    measure_meter_text(-1, "0", nullptr, &line);
    const auto& area = battle_screen_area(setup);
    const int32_t left = area.x2 + 1 - edge - width;
    const int32_t top = area.y1 + kept_rows + edge;
    const int32_t height = static_cast<int32_t>(rows.size()) * 2 * line + 2 * edge;
    const int32_t shade[4]{0, 0, 0, 144};
    fill_rectangle(setup.software->frame, left, top, width, height, shade);
    auto& view = setup.battle;
    const auto lock = view.hooks.text_lock(&setup);
    (void)view.hooks.enter(&setup, lock);
    ui::text::fonts::text_set_active_font(
        setup.battle_fonts.font_handler(), view.messages.font_slot(&setup)
    );
    const auto text = [&](int32_t x, int32_t y, const char* words) {
        constexpr int32_t selected_font = -1, plain = 0;
        ui::text::startup::text_draw_glyphs(
            setup.label_ui, x, y, words, selected_font, plain, view.text
        );
    };
    int32_t y = top + edge;
    for (const auto& row : rows) {
        const int32_t amounts = y + line, bar = left + edge + amount_width;
        const int32_t square = line / 2, middle = amounts + (line - bar_rows) / 2;
        char words[32];
        paint_meter(&setup, left + edge, y + (line - square) / 2, square, square, row.colour);
        text(left + 2 * edge + square, y, row.name.c_str());
        figures::format_panel_amount(words, sizeof words, row.mana.level);
        text(left + edge, amounts, words);
        paint_meter(&setup, bar, middle, figures::bar_width, bar_rows, trough);
        if (const auto filled = figures::panel_bar_pixels(row.mana.level, row.mana.cap))
            paint_meter(&setup, bar, middle, filled, bar_rows, mana_colour);
        figures::format_panel_income(words, sizeof words, row.mana.income, false);
        text(bar + figures::bar_width + edge, amounts, words);
        y += 2 * line;
    }
    view.hooks.leave(&setup, lock);
    return kept_rows + edge + height;
}

/// Samples the match's delivery counters and draws both rates under the battle text lock.
void draw_traffic(void* context) {
    auto& setup = display_match(context);
    ui::hud::ReadoutHooks draw{};
    draw.context = context;
    draw.lock = [](void* owner) -> ui::hud::ReadoutText {
        auto& state = display_match(owner);
        auto& view = state.battle;
        const auto& hooks = view.hooks;
        (void)hooks.enter(owner, hooks.text_lock(owner));
        const auto face = view.messages.font_slot(owner);
        ui::text::fonts::text_set_active_font(state.battle_fonts.font_handler(), face);
        return {view.text_hooks, view.text_handler};
    };
    draw.unlock = [](void* owner) {
        const auto& hooks = display_match(owner).battle.hooks;
        hooks.leave(owner, hooks.text_lock(owner));
    };
    draw.text = [](void* owner, int32_t x, int32_t y, const char* line, uint32_t, uint32_t limit) {
        const auto& state = display_match(owner);
        constexpr int32_t selected_font = -1;
        ui::text::startup::text_draw_glyphs(
            state.label_ui,
            x,
            y,
            line,
            selected_font,
            static_cast<int32_t>(limit),
            state.battle.text
        );
    };
    draw.fill = [](void* owner, const ui::hud::ReadoutRect& rect, uint32_t colour) {
        paint_meter(owner, rect.x1, rect.y1, rect.x2 - rect.x1 + 1, rect.y2 - rect.y1 + 1, colour);
    };
    ui::hud::ui_hud_format_bandwidth(
        setup.delivery.traffic,
        setup.battle.display.height,
        setup.display,
        {.seconds = elapsed},
        draw
    );
}

/// Dims the battle and draws the open console edit over it, on the placed dialog.
std::string draw_open_console(Setup& setup, AssetStore& store) {
    if (!console_line_open(setup) || !setup.software)
        return {};
    return draw_controls(
               store,
               setup.console_line.root,
               setup.software->frame,
               setup.panel_pictures,
               version_text,
               setup.console_line.menu.get()
    )
        .problem;
}

} // namespace

namespace match_calls {

/// Draws the battle button's focus ring and the hold ring onto the frame.
void draw_access_rings(Setup& setup);

BattleBox front_battle_box(const Setup& state) {
    if (state.watch.question)
        return BattleBox::question;
    if (console_line_open(state))
        return BattleBox::typed_line;
    if (state.unit_info && state.unit_info->over_menu)
        return BattleBox::unit_info;
    if (state.pause_menu)
        return BattleBox::menu;
    if (state.room && state.room->reject_dialog_open())
        return BattleBox::late_player;
    if (state.diplomacy)
        return BattleBox::diplomacy;
    if (state.unit_info)
        return BattleBox::unit_info;
    return state.aims ? BattleBox::aims : BattleBox::none;
}

sim::core::phases::PhaseClockHooks profile_clock(Setup& setup) {
    sim::core::phases::PhaseClockHooks clock{};
    clock.context = &setup;
    clock.cycles_available = [](void*) -> uint8_t { return 1; };
    clock.current_thread = [](void*) -> uintptr_t { return 0; };
    clock.thread_priority = [](void*, uintptr_t) -> int32_t { return 0; };
    clock.set_thread_priority = [](void*, uintptr_t, int32_t) {};
    clock.read_cycles = [](void* owner) {
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        const auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
        return static_cast<uint64_t>(nanoseconds) + match(owner).profile_ahead;
    };
    // The rate of this clock is known. The timed wait that measures it moves the clock on
    // by the same time, so the battle does not stop for a second.
    clock.wait_milliseconds = [](void* owner, uint32_t milliseconds) {
        constexpr uint64_t nanoseconds = 1000000;
        match(owner).profile_ahead += milliseconds * nanoseconds;
    };
    return clock;
}

void mark_phase(void* owner, KingdomsPhaseTimer& timer, int32_t slot) {
    sim::core::phases::sim_accumulate_phase_cycles(timer, slot, match(owner).env.phase);
}

std::string load_battle_panels(Setup& setup) {
    const auto& game = setup.game;
    const auto& viewer = game.players[game.periodic_seat];
    const auto side = player_info(&setup, viewer.player_info)->side;
    if (side >= game.side_count)
        return "Missing battle panel side.";
    const auto stem = std::string(game.sides[side].nameprefix) + "ingame";
    formats::gui::Widget root{};
    if (auto problem = read_panel(setup.artwork, stem.c_str(), root); !problem.empty())
        return problem;
    if (!same_name(root.name.text, "InGameDesktop"))
        return "Could not read the desktop in " + stem + ".";
    const auto laid =
        oa::app::hud_window(setup.window_width, setup.window_height, setup.hud_scaling);
    root.width = laid.layout_width;
    root.height = laid.layout_height;
    setup.faction_screen = stem;
    // The pictures named inside the panel share paths between kingdoms. Drop
    // the ones already read and take the next ones from this side's archive.
    setup.panel_pictures.release_pictures();
    std::string archive;
    if (const auto found = setup.artwork.providing_archive("guis/" + stem + ".gui"))
        archive = oa::platform::path_to_generic_utf8(*found);
    setup.panel_pictures.prefer_archive(std::move(archive));
    setup.panel_layout = std::make_unique<MenuInput>(root);
    setup.panel_layout->align_battle(root);
    setup.panel_root = std::move(root);
    setup.battle.hooks.traffic = draw_traffic;
    setup.build_buttons.reset();
    setup.build_owner = 0;
    return {};
}

void adopt_hud_scale(Setup& setup) {
    const auto laid =
        oa::app::hud_window(setup.window_width, setup.window_height, setup.hud_scaling);
    setup.panel_scale = laid.scale;
    ui::hud::set_hud_bounds(
        setup.game,
        setup.play_area,
        static_cast<uint32_t>(setup.window_width),
        static_cast<uint32_t>(setup.window_height)
    );
    if (laid.scale > 1) {
        setup.play_area.x2 = laid.play_width - 1;
        setup.play_area.y2 = laid.play_height - 1;
        setup.game.map_x = std::bit_cast<float>(laid.play_width);
        setup.game.map_y = std::bit_cast<float>(laid.play_height);
    }
    if (setup.panel_root && setup.panel_layout) {
        setup.panel_root->width = laid.layout_width;
        setup.panel_root->height = laid.layout_height;
        setup.panel_layout->align_battle(*setup.panel_root);
    }
    if (setup.camera)
        setup.camera->show_on(setup.play_area);
}

void clip_enlarged_play(Setup& setup) {
    if (!setup.software || setup.panel_scale <= 1)
        return;
    const auto& frame = setup.software->frame;
    // A zoomed world is drawn into its own buffer. That buffer is already the
    // battlefield. Only the window frame needs the enlarged panels cut out.
    if (frame.width() != setup.window_width || frame.height() != setup.window_height)
        return;
    const auto laid = oa::app::hud_window(setup.window_width, setup.window_height, true);
    constexpr int32_t side = 128;
    constexpr int32_t bar = 48;
    auto& display = setup.battle.display;
    display.width = laid.play_width + side;
    display.height = laid.play_height + bar;
    setup.battle.overlay.screen_height = display.height;
}

namespace {

void place_radar(Setup& setup, int32_t width, int32_t height) {
    if (!setup.battle_map)
        return;
    ui::hud::render_radar_rectangles(
        setup.game, *setup.battle_map, width, height, setup.radar_images.setup().draw
    );
}

} // namespace

void prepare_scaled_hud(void* context, ui::hud::BattleFrameDisplay& display) {
    auto& setup = display_match(context);
    auto& software = *setup.software;
    const auto laid =
        oa::app::hud_window(setup.window_width, setup.window_height, setup.hud_scaling);
    if (laid.scale <= 1)
        return;
    if (!software.hud_sheet || software.hud_sheet->width() != laid.layout_width ||
        software.hud_sheet->height() != laid.layout_height)
        software.hud_sheet.emplace(laid.layout_width, laid.layout_height);
    std::fill_n(software.hud_sheet->pixels(), software.hud_sheet->pixel_count(), uint16_t{});
    std::swap(software.frame, *software.hud_sheet);
    software.hud_open = true;
    display.width = laid.layout_width;
    display.height = laid.layout_height;
    setup.battle.overlay.screen_height = laid.layout_height;
    place_radar(setup, laid.layout_width, laid.layout_height);
}

void finish_scaled_hud(void* context, ui::hud::BattleFrameDisplay& display) {
    auto& setup = display_match(context);
    auto& software = *setup.software;
    if (!software.hud_open)
        return;
    std::swap(software.frame, *software.hud_sheet);
    software.hud_open = false;
    display.width = software.frame.width();
    display.height = software.frame.height();
    setup.battle.overlay.screen_height = display.height;
}

void display_unit(Setup& active, const KingdomsUnit& unit) {
    present::model::render_draw_unit_models(active.scene, unit);
}

void refresh_unit_panel(void* owner) {
    auto& setup = match(owner);
    auto& selection = setup.panel_selection;
    selection = {};
    setup.panel_units.clear();
    visit_selected(setup, [&](const KingdomsUnit& unit) {
        ++selection.count;
        selection.last_slot = unit.slot_index;
        setup.panel_units.push_back(unit);
    });
    if (setup.picture && setup.picture->select_visible)
        *setup.report << "Selected local units: " << selection.count << ".\n";
}

namespace {

/// Tells whether a page, a menu or a box over the battle blanks its help box. The
/// typed line leaves the hint as it is.
bool help_covered(const Setup& setup) {
    return setup.pause_covered || setup.behind_message ||
           (dialog_open(setup) && front_battle_box(setup) != BattleBox::typed_line);
}

} // namespace

/// Brings the units the panel shows up to date. One that died, or was put out of the
/// selection without the player, keeps the orders it last had there. Only the spell is
/// the one the player has since given the others, as its button is lit by the press.
void follow_panel_units(Setup& setup) {
    std::optional<uint32_t> spell;
    for (auto& shown : setup.panel_units) {
        const auto& unit = setup.slots.at(shown.slot_index);
        if (!unit_chosen(unit))
            continue;
        const uint32_t armed = unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT;
        if (armed != (shown.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT))
            spell = armed;
        shown = unit;
    }
    if (!spell)
        return;
    for (auto& shown : setup.panel_units)
        if (!unit_chosen(setup.slots.at(shown.slot_index)))
            shown.flags = (shown.flags & ~OA_KINGDOMS_UNIT_WEAPON_SELECT) | *spell;
}

/// Tells whether the panel shows orders and the last unit they were for is gone.
bool panel_units_gone(const Setup& setup) {
    return setup.panel_selection.count != 0 &&
           std::ranges::none_of(setup.panel_units, [&](const KingdomsUnit& shown) {
               return unit_chosen(setup.slots.at(shown.slot_index));
           });
}

bool refresh_battle_controls(Setup& setup, formats::gui::Widget& root) {
    const auto& game = setup.game;
    ui::hud::InfoHooks info{};
    info.context = setup.status.hooks.context;
    info.pool = setup.status.hooks.pool;
    info.allied_orders = setup.view_hacks.allied_unit_display.enabled;
    const auto& selection = setup.panel_selection;
    info.unit = [](void* owner, oa_ref32 link) -> const KingdomsUnit* {
        return match(owner).pieces.hooks.unit_for_ref(owner, link);
    };
    info.feature = [](void* owner, oa_ref32, uint16_t id) -> const KingdomsFeature* {
        const auto& features = match(owner).features.definitions;
        return id < features.size() ? &features[id] : nullptr;
    };
    info.action = [](void* owner, const KingdomsUnit& unit) {
        const auto& state = match(owner);
        return ui::console::text_lookup_indexed_string(
            &unit, state.order_queue, state.labels, state.battle_labels
        );
    };
    info.target = [](void* owner, const KingdomsUnit& unit) -> const KingdomsUnit* {
        return sim::orders::sim_worker_target(match(owner).order_queue, &unit);
    };
    info.card.context = &setup;
    info.card.definition = setup.sight.definition;
    info.card.pack_name = [](void* owner, const KingdomsUnitDef& def) -> const char* {
        const auto& units = match(owner).types.units;
        if (def.id >= units.size())
            return nullptr;
        const char* const name = units[def.id].def.name;
        const char* const packed = data::languages::pack_wording(name);
        return packed == name ? nullptr : packed;
    };
    info.card.lookup = setup.pieces.hooks.lookup_text;
    info.card.game_mode = static_cast<uint32_t>(mission::campaign_kind(&setup.selected.header));
    info.card.type = [](void* owner, uint16_t index) -> const KingdomsUnitDef* {
        return &match(owner).definitions.at(index);
    };
    info.card.suffix = [](void* owner, oa_ref32 ref) {
        return static_cast<const char*>(match(owner).given_names.at(ref - 1).text);
    };
    info.card.owner = [](void* owner, oa_ref32 ref) -> const KingdomsPlayer* {
        return match(owner).activity.player_from_ref(owner, ref);
    };
    info.card.level_shown = setup.show_veteran_level;
    info.card.level = [](void* owner, const KingdomsUnit& unit) -> int32_t {
        return match(owner).walk_state.level(unit);
    };
    const auto& area = battle_screen_area(setup);
    const bool playfield = setup.pointer_received && game.mouse_x >= area.x1 &&
                           game.mouse_x <= area.x2 && game.mouse_y >= area.y1 &&
                           game.mouse_y <= area.y2;
    // A stationary pointer can outlive the model under it. The selected
    // builder can also disappear between input events, including at defeat.
    if (playfield && setup.presenting) {
        pick_battle_pointer(setup);
        snap_building_site(setup);
    }
    // The bottom bar covers the edge of the field. The ground pick clips
    // there without making the bar a place where units can receive orders.
    const bool bar = setup.pointer_received && !playfield && game.mouse_y >= area.y2;
    if (bar && setup.battle_map)
        pick_battle_point(setup);
    if (panel_units_gone(setup)) {
        setup.pressed_lamps = {};
        refresh_unit_panel(&setup);
    }
    follow_panel_units(setup);
    std::vector<const KingdomsUnit*> shown;
    std::vector<const KingdomsUnit*> chosen;
    for (const auto& unit : setup.panel_units) {
        shown.push_back(&unit);
        if (const auto& live = setup.slots.at(unit.slot_index); unit_chosen(live))
            chosen.push_back(&live);
    }
    // The card holds no unit under a dialog: the typed line is drawn over it.
    const bool covered = help_covered(setup) || dialog_open(setup);
    const auto* inspected = covered                        ? nullptr
                            : playfield && game.hover_unit ? &setup.slots.at(game.hover_unit)
                            : chosen.size() == 1           ? chosen.front()
                                                           : nullptr;
    MenuInput::update_unit_menu(
        setup.battle_controls,
        root,
        game,
        inspected,
        !covered && (bar || (playfield && !game.hover_unit)),
        info,
        {selection,
         setup.slots,
         shown,
         setup.types.weapons,
         setup.battle.hooks,
         setup.artwork,
         setup.panel_pictures,
         setup.pressed_lamps},
        setup.sound_device
    );
    // The small map keeps the field's hint without picking a feature.
    if (help_covered(setup) || !setup.pointer_received)
        return false;
    // The leader board stands over the field and has no hint of its own.
    if (setup.leader_board.covers(game.mouse_x, game.mouse_y))
        return false;
    if (playfield || !setup.battle_map)
        return playfield;
    return static_cast<uint8_t>(
               on_battle_radar(&setup, *setup.battle_map, game.mouse_x, game.mouse_y)
           ) != 0;
}

/// @param kind a control kind
/// @return true for a button the focus can land on
bool hud_focus_button(formats::gui::Kind kind) {
    return kind == formats::gui::Kind::button || kind == formats::gui::Kind::plain_button ||
           kind == formats::gui::Kind::stage_button || kind == formats::gui::Kind::gadget;
}

/// Adds the buttons the panel paints at their own frame positions. A parent
/// position is not added: the file and the build grid already store that place.
void walk_hud_stop(
    const formats::gui::Widget& widget, std::string_view panel, std::vector<HudStop>& stops
) {
    const std::string_view name = widget.name.text;
    if (name == "HelpText" || name == "CrystalBall")
        return;
    if (hud_focus_button(widget.kind) && widget.enabled != 0 && widget.width > 0 &&
        widget.height > 0)
        stops.push_back(
            HudStop{
                widget.x,
                widget.y,
                widget.width,
                widget.height,
                widget.name.text,
                std::string(panel)
            }
        );
    for (const auto& child : widget.children)
        walk_hud_stop(child, panel, stops);
}

/// Collects the order and build buttons this frame is about to draw.
void gather_hud_stops(Setup& setup, const formats::gui::Widget& root) {
    std::vector<HudStop> stops;
    for (const auto& panel : root.children) {
        const std::string_view name = panel.name.text;
        if (name == "BuildMenu") {
            // The closed template stays in the loaded desktop. The grid that is
            // drawn is this copy, filled for the selected builder.
            if (!setup.build_buttons || panel.enabled == 0 || panel.children.empty())
                continue;
        } else if (name != "UnitMenu") {
            continue;
        }
        for (const auto& child : panel.children)
            walk_hud_stop(child, name, stops);
    }
    setup.battle_keys.set_hud_stops(std::move(stops));
}

std::string prepare_battle_panels(Setup& setup, AssetStore& store, formats::gui::Widget& root) {
    if (!setup.panel_root) {
        if (auto problem = load_battle_panels(setup); !problem.empty())
            return problem;
    }
    root = *setup.panel_root;
    const bool desktop = refresh_battle_controls(setup, root);
    auto& frame = setup.software->frame;
    auto& cache = setup.panel_pictures;
    const auto& selection = setup.panel_selection;
    const auto builder_slot = selection.count == 1 ? selection.last_slot : uint16_t{};
    const bool changed = builder_slot != setup.build_owner;
    if (changed) {
        setup.build_buttons.reset();
        setup.build_owner = builder_slot;
        if (builder_slot) {
            const auto& builder = setup.slots.at(builder_slot);
            const auto products = build_menu(&setup, *unit_definition(&setup, builder));
            setup.build_buttons = MenuInput::update_build_menu(
                root,
                store,
                cache,
                frame,
                setup.animations,
                setup.definitions,
                setup.battle_labels,
                products,
                setup.sound_device
            );
        }
    }
    // Build portraits cover the bottom of the map. Their captions take
    // precedence over the resource readout for the terrain underneath.
    const auto& game = setup.game;
    std::string help;
    if (setup.pointer_received && !help_covered(setup)) {
        if (setup.build_buttons)
            help = setup.build_buttons->battle_help(game.mouse_x, game.mouse_y);
        if (help.empty()) {
            const auto key = setup.battle_controls->battle_help(game.mouse_x, game.mouse_y);
            if (!key.empty())
                help = data::languages::translate(&setup.battle_labels, key.c_str());
        }
    }
    if (help.empty() && desktop)
        help = setup.battle_controls->help_text();
    for (auto& panel : root.children) {
        if (same_name(panel.name.text, "UnitMenu")) {
            setup.battle_controls->apply_help(panel, help);
        } else if (same_name(panel.name.text, "BuildMenu") && setup.build_buttons) {
            if (changed)
                setup.build_panel = panel;
            else
                panel = setup.build_panel;
            setup.build_buttons->build_states(panel);
        }
    }
    // The focus ring is drawn from these stops, on the same rectangles.
    gather_hud_stops(setup, root);
    return {};
}

void announce_battle_line(void* owner, const char* line) {
    constexpr uint32_t system_kind = 2, no_code = 0;
    constexpr uint8_t everyone = 10;
    auto& pieces = match(owner).pieces.hooks;
    pieces.post_text(pieces.context, line, system_kind, no_code, everyone);
}

ui::ingame_menus::LeaderBoardHooks leader_board_hooks(Setup& setup) {
    ui::ingame_menus::LeaderBoardHooks hooks{};
    hooks.context = &setup;
    hooks.player_reference = [](void*, uint8_t seat) { return static_cast<oa_ref32>(seat + 1u); };
    hooks.player = [](void* owner, oa_ref32 row) -> const KingdomsPlayer& {
        if (row == 0 || row > OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("leader board row outside the seats");
        return match(owner).game.players[row - 1];
    };
    hooks.info = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        return *player_info(owner, ref);
    };
    hooks.mission_kind = [](void* owner, oa_ref32 mission) {
        return match(owner).hooks.session_kind(owner, mission);
    };
    hooks.lookup = [](void* owner, const char* key) -> const char* {
        auto& pieces = match(owner).pieces.hooks;
        return pieces.lookup_text(pieces.context, key);
    };
    hooks.announce = announce_battle_line;
    return hooks;
}

/// Takes the orders off the side panel when the frame's steps removed their last unit.
/// The figures of the bar and the mana stay those of the start of the frame.
void drop_gone_orders(Setup& setup, formats::gui::Widget& root) {
    // A still view counts the chosen units again after its last step.
    if (setup.panel_selection.count != 0 && !panel_units_gone(setup))
        return;
    for (auto& panel : root.children) {
        if (panel.state == 0 || !same_name(panel.name.text, "UnitMenu"))
            continue;
        setup.pressed_lamps = {};
        refresh_unit_panel(&setup);
        setup.build_buttons.reset();
        setup.build_owner = 0;
        setup.battle_controls->clear_unit_menu(panel);
    }
}

/// Five-by-seven rows of a capital, a digit or a plus. Empty when unknown.
const char* badge_glyph(char letter) {
    switch (letter) {
    case 'A':
        return ".###."
               "#...#"
               "#...#"
               "#####"
               "#...#"
               "#...#"
               "#...#";
    case 'B':
        return "####."
               "#...#"
               "#...#"
               "####."
               "#...#"
               "#...#"
               "####.";
    case 'C':
        return ".###."
               "#...#"
               "#...."
               "#...."
               "#...."
               "#...#"
               ".###.";
    case 'D':
        return "###.."
               "#..#."
               "#...#"
               "#...#"
               "#...#"
               "#..#."
               "###..";
    case 'E':
        return "#####"
               "#...."
               "#...."
               "####."
               "#...."
               "#...."
               "#####";
    case 'F':
        return "#####"
               "#...."
               "#...."
               "####."
               "#...."
               "#...."
               "#....";
    case 'G':
        return ".###."
               "#...#"
               "#...."
               "#.###"
               "#...#"
               "#...#"
               ".###.";
    case 'H':
        return "#...#"
               "#...#"
               "#...#"
               "#####"
               "#...#"
               "#...#"
               "#...#";
    case 'I':
        return "###.."
               ".#..."
               ".#..."
               ".#..."
               ".#..."
               ".#..."
               "###..";
    case 'J':
        return "..###"
               "...#."
               "...#."
               "...#."
               "#..#."
               "#..#."
               ".##..";
    case 'K':
        return "#..#."
               "#.#.."
               "##..."
               "#...."
               "##..."
               "#.#.."
               "#..#.";
    case 'L':
        return "#...."
               "#...."
               "#...."
               "#...."
               "#...."
               "#...."
               "#####";
    case 'M':
        return "#...#"
               "##.##"
               "#.#.#"
               "#...#"
               "#...#"
               "#...#"
               "#...#";
    case 'N':
        return "#...#"
               "##..#"
               "#.#.#"
               "#..##"
               "#...#"
               "#...#"
               "#...#";
    case 'O':
        return ".###."
               "#...#"
               "#...#"
               "#...#"
               "#...#"
               "#...#"
               ".###.";
    case 'P':
        return "####."
               "#...#"
               "#...#"
               "####."
               "#...."
               "#...."
               "#....";
    case 'Q':
        return ".###."
               "#...#"
               "#...#"
               "#...#"
               "#.#.#"
               "#..#."
               ".##.#";
    case 'R':
        return "####."
               "#...#"
               "#...#"
               "####."
               "#.#.."
               "#..#."
               "#...#";
    case 'S':
        return ".###."
               "#...#"
               "#...."
               ".###."
               "....#"
               "#...#"
               ".###.";
    case 'T':
        return "#####"
               "..#.."
               "..#.."
               "..#.."
               "..#.."
               "..#.."
               "..#..";
    case 'U':
        return "#...#"
               "#...#"
               "#...#"
               "#...#"
               "#...#"
               "#...#"
               ".###.";
    case 'V':
        return "#...#"
               "#...#"
               "#...#"
               "#...#"
               "#...#"
               ".#.#."
               "..#..";
    case 'W':
        return "#...#"
               "#...#"
               "#...#"
               "#.#.#"
               "#.#.#"
               "##.##"
               "#...#";
    case 'X':
        return "#...#"
               "#...#"
               ".#.#."
               "..#.."
               ".#.#."
               "#...#"
               "#...#";
    case 'Y':
        return "#...#"
               "#...#"
               ".#.#."
               "..#.."
               "..#.."
               "..#.."
               "..#..";
    case 'Z':
        return "#####"
               "....#"
               "...#."
               "..#.."
               ".#..."
               "#...."
               "#####";
    case '0':
        return ".###."
               "#...#"
               "#..##"
               "#.#.#"
               "##..#"
               "#...#"
               ".###.";
    case '1':
        return "..#.."
               ".##.."
               "..#.."
               "..#.."
               "..#.."
               "..#.."
               ".###.";
    case '2':
        return ".###."
               "#...#"
               "....#"
               "..##."
               ".#..."
               "#...."
               "#####";
    case '3':
        return ".###."
               "#...#"
               "....#"
               "..##."
               "....#"
               "#...#"
               ".###.";
    case '4':
        return "...#."
               "..##."
               ".#.#."
               "#..#."
               "#####"
               "...#."
               "...#.";
    case '5':
        return "#####"
               "#...."
               "####."
               "....#"
               "....#"
               "#...#"
               ".###.";
    case '6':
        return ".##.."
               "#...."
               "####."
               "#...#"
               "#...#"
               "#...#"
               ".###.";
    case '7':
        return "#####"
               "....#"
               "...#."
               "..#.."
               ".#..."
               "#...."
               "#....";
    case '8':
        return ".###."
               "#...#"
               "#...#"
               ".###."
               "#...#"
               "#...#"
               ".###.";
    case '9':
        return ".###."
               "#...#"
               "#...#"
               ".####"
               "....#"
               "...#."
               ".##..";
    case '+':
        return "..#.."
               "..#.."
               "#####"
               "..#.."
               "..#.."
               "..#.."
               ".....";
    default:
        return nullptr;
    }
}

void put_pixel(present::surface::Frame& frame, int x, int y, uint16_t colour) {
    if (x < 0 || y < 0 || x >= frame.width() || y >= frame.height())
        return;
    frame.pixels()[static_cast<std::size_t>(y * frame.stride() + x)] = colour;
}

void draw_small_text(
    present::surface::Frame& frame, int x, int y, std::string_view text, uint16_t ink
) {
    constexpr int advance = 6;
    int cursor = 0;
    for (unsigned char one : text) {
        if (one <= ' ')
            continue;
        char letter = static_cast<char>(one);
        if (letter >= 'a' && letter <= 'z')
            letter = static_cast<char>(letter - 'a' + 'A');
        const char* rows = badge_glyph(letter);
        const int left = x + cursor * advance;
        ++cursor;
        if (rows == nullptr) {
            // A letter without a picture shows as a block.
            for (int row = 1; row < 6; ++row)
                for (int col = 1; col < 4; ++col)
                    put_pixel(frame, left + col, y + row, ink);
            continue;
        }
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (rows[row * 5 + col] == '#')
                    put_pixel(frame, left + col, y + row, ink);
    }
}

/// The order a panel button gives, when that button has one.
std::string_view button_action(const std::string& name) {
    if (same_name(name, "ATTACK"))
        return "order.attack";
    if (same_name(name, "MOVE"))
        return "order.move";
    if (same_name(name, "PATROL"))
        return "order.patrol";
    if (same_name(name, "GUARD"))
        return "order.guard";
    if (same_name(name, "STOP"))
        return "order.stop";
    if (same_name(name, "LOAD"))
        return "order.load";
    if (same_name(name, "UNLOAD"))
        return "order.unload";
    if (same_name(name, "Cloaked") || same_name(name, "Uncloaked"))
        return "order.cloak";
    if (same_name(name, "SpecialWeapon"))
        return "order.dgun";
    if (same_name(name, "REPAIR") || same_name(name, "HEAL"))
        return "order.repair";
    if (same_name(name, "RECLAIM"))
        return "order.reclaim";
    if (same_name(name, "CAPTURE"))
        return "order.capture";
    return {};
}

std::string button_chord(const Setup& setup, std::string_view action) {
    if (!setup.battle_keys.ready() || action.empty())
        return {};
    for (const auto& bound : setup.battle_keys.bindings().actions)
        if (bound.id == action && !bound.chords.empty())
            return oa::ui::key_bindings::chord_text(bound.chords.front().chord);
    return {};
}

/// Drops a leading modifier when the whole chord will not fit the button.
std::string fitted_chord(std::string text, int glyphs) {
    if (glyphs < 1)
        return {};
    const auto width = [](const std::string& label) {
        int count = 0;
        for (unsigned char one : label)
            if (one > ' ')
                ++count;
        return count;
    };
    if (width(text) > glyphs) {
        const auto plus = text.rfind('+');
        if (plus != std::string::npos && plus + 1 < text.size())
            text = text.substr(plus + 1);
    }
    if (width(text) > glyphs)
        text.erase(0, text.size() - static_cast<std::size_t>(glyphs));
    return text;
}

void paint_badge(
    present::surface::Frame& frame,
    const formats::gui::Widget& button,
    const std::string& label,
    bool top_right
) {
    int glyphs = 0;
    for (unsigned char one : label)
        if (one > ' ')
            ++glyphs;
    if (glyphs < 1)
        return;
    const int badge_w = glyphs * 6 + 1;
    const int badge_h = 9;
    if (button.width < badge_w + 2 || button.height < badge_h + 2)
        return;
    const int x = top_right ? button.x + button.width - badge_w - 1 : button.x + 1;
    const int y = top_right ? button.y + 1 : button.y + button.height - badge_h - 1;
    constexpr uint16_t plate = 0x2104;
    constexpr uint16_t ink = 0xFFFF;
    for (int row = 0; row < badge_h; ++row)
        for (int col = 0; col < badge_w; ++col)
            put_pixel(frame, x + col, y + row, plate);
    draw_small_text(frame, x + 1, y + 1, label, ink);
}

bool order_button(formats::gui::Kind kind) {
    return kind == formats::gui::Kind::button || kind == formats::gui::Kind::plain_button ||
           kind == formats::gui::Kind::stage_button;
}

/// Paints each button's key into its corner, on the panel's own pixels.
void paint_key_badges(Setup& setup, formats::gui::Widget& root, present::surface::Frame& frame) {
    for (const auto& panel : root.children) {
        const bool build = same_name(panel.name.text, "BuildMenu");
        const bool orders =
            same_name(panel.name.text, "UnitMenu") || same_name(panel.name.text, "BottomBar");
        if (!build && !orders)
            continue;
        int cell = 0;
        for (const auto& child : panel.children) {
            if (!order_button(child.kind))
                continue;
            std::string action;
            bool top_right = true;
            if (build) {
                ++cell;
                action = "build.cell-" + std::to_string(cell);
                top_right = false;
            } else if (child.enabled) {
                action = std::string(button_action(child.name.text));
            }
            const std::string chord = button_chord(setup, action);
            if (chord.empty())
                continue;
            const int room = std::max(1, (child.width - 4) / 6);
            paint_badge(frame, child, fitted_chord(chord, room), top_right);
        }
    }
}

void cover_panel(
    int32_t& x, int32_t& y, int32_t& width, int32_t& height, const formats::gui::Widget& panel
) {
    if (panel.width <= 0 || panel.height <= 0)
        return;
    if (width <= 0 || height <= 0) {
        x = panel.x;
        y = panel.y;
        width = panel.width;
        height = panel.height;
        return;
    }
    const int32_t right = std::max(x + width, panel.x + panel.width);
    const int32_t bottom = std::max(y + height, panel.y + panel.height);
    x = std::min(x, panel.x);
    y = std::min(y, panel.y);
    width = right - x;
    height = bottom - y;
}

/// Enlarges the laid-out panels onto the screen. A zero sample is the battlefield,
/// which stays at the screen's own size, so it is not copied.
void stamp_laid_hud(
    present::surface::Frame& screen,
    const present::surface::Frame& sheet,
    const oa::app::HudWindow& laid
) {
    const uint16_t* from = sheet.pixels();
    uint16_t* to = screen.pixels();
    const int sheet_stride = sheet.stride();
    const int screen_stride = screen.stride();
    const int sheet_w = sheet.width();
    const int sheet_h = sheet.height();
    const int screen_w = screen.width();
    const int screen_h = screen.height();
    for (int row = 0; row < sheet_h; ++row) {
        for (int column = 0; column < sheet_w; ++column) {
            const uint16_t pixel = from
                [static_cast<std::size_t>(row) * static_cast<std::size_t>(sheet_stride) +
                 static_cast<std::size_t>(column)];
            if (pixel == 0)
                continue;
            for (int step_y = 0; step_y < laid.scale; ++step_y) {
                const int to_y = laid.origin_y + row * laid.scale + step_y;
                if (to_y < 0 || to_y >= screen_h)
                    continue;
                for (int step_x = 0; step_x < laid.scale; ++step_x) {
                    const int to_x = laid.origin_x + column * laid.scale + step_x;
                    if (to_x < 0 || to_x >= screen_w)
                        continue;
                    to[static_cast<std::size_t>(to_y) * static_cast<std::size_t>(screen_stride) +
                       static_cast<std::size_t>(to_x)] = pixel;
                }
            }
        }
    }
}

/// Draws the side panel, the bar and the build pictures into the laid-out
/// window, then puts the screen frame back. The destructor covers an early return.
struct LaidSheet {
    MatchSoftware* software{};
    bool open{};

    void close() {
        if (!open)
            return;
        std::swap(software->frame, *software->hud_sheet);
        open = false;
    }

    ~LaidSheet() { close(); }
};

std::string draw_battle_panels(
    Setup& setup, AssetStore& store, const GroundPicture* picture, formats::gui::Widget& root
) {
    const auto laid =
        oa::app::hud_window(setup.window_width, setup.window_height, setup.hud_scaling);
    setup.panel_scale = laid.scale;
    LaidSheet sheet;
    if (laid.scale > 1 && setup.software) {
        auto& software = *setup.software;
        if (!software.hud_sheet || software.hud_sheet->width() != laid.layout_width ||
            software.hud_sheet->height() != laid.layout_height)
            software.hud_sheet.emplace(laid.layout_width, laid.layout_height);
        std::swap(software.frame, *software.hud_sheet);
        sheet.software = &software;
        sheet.open = true;
    }
    // A still view, dialog, change of viewing seat or selection made on
    // the finished view needs the controls of that view.
    if (root.children.empty()) {
        if (auto problem = prepare_battle_panels(setup, store, root); !problem.empty())
            return problem;
    }
    setup.side_w = 0;
    setup.side_h = 0;
    setup.bar_w = 0;
    setup.bar_h = 0;
    drop_gone_orders(setup, root);
    const auto& game = setup.game;
    auto& frame = setup.software->frame;
    auto& cache = setup.panel_pictures;
    for (auto& panel : root.children) {
        if (same_name(panel.name.text, "BuildMenu")) {
            if (setup.build_buttons && panel.enabled && !panel.children.empty()) {
                ui::hud::Desktop desktop{setup.game, setup.slots};
                ui::gui::UnitLinkReader links{};
                links.context = &setup;
                links.read =
                    [](void* owner, oa_ref32 ref, uint32_t& marks, uint32_t& id, int32_t& amount) {
                        const auto* order = match(owner).formations.order(ref);
                        if (!order)
                            records::not_implemented("missing builder order");
                        marks = order->marks;
                        id = static_cast<uint32_t>(order->count);
                        amount = order->extra;
                        return order->next;
                    };
                MenuInput::PortraitFade fade{};
                if (ui::hud::BuildButton::faded(
                        setup.panel_selection, desktop, front_battle_box(setup) != BattleBox::none
                    )) {
                    fade.context = &*setup.software;
                    fade.draw = [](void* software,
                                   const present::surface::Frame& portrait,
                                   int32_t x,
                                   int32_t y) {
                        static_cast<MatchSoftware*>(software)->fade(portrait, x, y);
                    };
                }
                auto problem = setup.build_buttons->draw_build_menu(
                    store, cache, frame, setup.panel_selection, desktop, links, fade
                );
                if (!problem.empty())
                    return problem;
                *setup.report << "Build menu:";
                for (const auto& button : panel.children)
                    *setup.report << ' ' << button.name.text;
                *setup.report << '\n';
                cover_panel(setup.side_x, setup.side_y, setup.side_w, setup.side_h, panel);
            }
            continue;
        }
        if (panel.kind != formats::gui::Kind::panel ||
            !(same_name(panel.name.text, "UnitMenu") || same_name(panel.name.text, "BottomBar")))
            continue;
        const bool bar = same_name(panel.name.text, "BottomBar");
        if (auto problem = bar ? setup.battle_controls->draw_bottom_bar(frame)
                               : draw_panel(store, panel, frame, cache);
            !problem.empty())
            return problem;
        *setup.report << "Panel " << panel.name.text << " at " << panel.x << ',' << panel.y
                      << " size " << panel.width << 'x' << panel.height << " state " << panel.state
                      << '\n';
        if (bar) {
            setup.bar_x = panel.x;
            setup.bar_y = panel.y;
            setup.bar_w = panel.width;
            setup.bar_h = panel.height;
        } else {
            cover_panel(setup.side_x, setup.side_y, setup.side_w, setup.side_h, panel);
        }
        // Group coordinates are absolute. The bottom bar aligns its
        // unit-info group on the card windows, which move every child
        // together; this draw reads that moved place so the backgrounds,
        // card text and action text it paints land with the gauges the
        // cards draw from their own records.
        const int32_t group_shift = bar ? setup.battle_controls->unit_group_shift() : 0;
        std::vector<formats::gui::Widget> fields;
        const auto collect = [&](auto&& self, auto& parent, bool grouped) -> void {
            for (auto& child : parent.children) {
                if (!child.enabled)
                    continue;
                if (child.kind == formats::gui::Kind::group_box)
                    self(self, child, true);
                else if (
                    (child.kind == formats::gui::Kind::static_widget ||
                     child.kind == formats::gui::Kind::button ||
                     child.kind == formats::gui::Kind::check_box ||
                     child.kind == formats::gui::Kind::radio_button) &&
                    (!grouped || same_name(panel.name.text, "UnitMenu") ||
                     same_name(child.name.text, "Static0") ||
                     (same_name(parent.name.text, "UnitInfoGroup") &&
                      (same_name(child.name.text, "ActionText") ||
                       same_name(child.name.text, "ActionTextBack"))) ||
                     ((same_name(parent.name.text, "UnitInfo1") ||
                       same_name(parent.name.text, "UnitInfo2")) &&
                      !same_name(child.name.text, "HealthBar") &&
                      !same_name(child.name.text, "ManaBar")))
                ) {
                    if (grouped)
                        child.x += group_shift;
                    fields.push_back(std::move(child));
                }
            }
        };
        collect(collect, panel, false);
        panel.children = std::move(fields);
        if (auto drawn = draw_controls(store, panel, frame, cache); !drawn.problem.empty())
            return drawn.problem;
    }
    setup.battle_controls->draw_cards(frame);
    draw_factory_controls(setup, root, frame);
    if (setup.show_keys_on_buttons)
        paint_key_badges(setup, root, frame);
    draw_build_card(setup, root, frame);
    if (sheet.open) {
        sheet.close();
        stamp_laid_hud(setup.software->frame, *setup.software->hud_sheet, laid);
    }
    setup.drawn_panels = std::move(root.children);
    if (auto problem = draw_leader_board(
            setup.leader_board,
            game,
            setup.options.display_clock != 0,
            leader_board_hooks(setup),
            store,
            *setup.software,
            cache
        );
        !problem.empty())
        return problem;
    // Every dialog of the battle lies over the performance statistics.
    draw_frame_stats(setup, draw_mana_panel(setup, top_readout_rows(setup)));
    present::core::PictureRect word{};
    const auto draw_centred = [&](const std::string& file) {
        root.children.clear();
        auto& panel = root.children.emplace_back();
        if (auto problem = read_panel(store, file.c_str(), panel); !problem.empty())
            return problem;
        // The game draws these words as its files hold them; only a pack replaces them.
        ui::gui::panel::word_captions(panel, data::languages::pack_wording);
        MenuInput::center_result(root, frame);
        word = {panel.x, panel.y, panel.x + panel.width - 1, panel.y + panel.height - 1};
        auto drawn = draw_controls(store, root, frame, cache);
        for (const auto& line : drawn.lines)
            *setup.report << line << '\n';
        return std::move(drawn.problem);
    };
    // Only the box in front dims, over the battle and every box beneath it. A
    // page over the whole battle dims all of this itself.
    const BattleBox front = setup.pause_covered ? BattleBox::none : front_battle_box(setup);
    const auto dim_under = [&](BattleBox box) {
        if (box == front)
            setup.software->dim(setup.picture != nullptr);
    };
    setup.paused_word.reset();
    const auto draw_paused = [&] {
        auto problem = draw_centred("pausedtext");
        if (problem.empty())
            setup.paused_word = word;
        return problem;
    };
    // Time stands still under a pause, so the pause came after a result that shows.
    const bool paused = !setup.aims && (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
    const bool over_result = paused && result_shown(setup);
    // The aims say that the battle is paused in words of their own.
    if (setup.aims) {
        dim_under(BattleBox::aims);
        if (auto problem = draw_aims(setup, store); !problem.empty())
            return problem;
    } else if (paused && !over_result) {
        if (auto problem = draw_paused(); !problem.empty())
            return problem;
    }
    const auto draw_info = [&](bool over_menu) -> std::string {
        if (!setup.unit_info || setup.unit_info->over_menu != over_menu)
            return {};
        dim_under(BattleBox::unit_info);
        return setup.unit_info->draw(store, frame, cache);
    };
    if (auto problem = draw_info(false); !problem.empty())
        return problem;
    if (setup.diplomacy && !setup.pause_menu) {
        const auto dim = [&] { dim_under(BattleBox::diplomacy); };
        if (auto problem = setup.diplomacy->draw(store, frame, cache, dim); !problem.empty())
            return problem;
    }
    if (setup.room) {
        dim_under(BattleBox::late_player);
        if (auto problem = setup.room->draw_reject_dialog(store, frame, cache); !problem.empty())
            return problem;
    }
    if (result_shown(setup)) {
        const bool cleared = (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0;
        const std::string_view file = cleared ? ui::hud::victory_file : ui::hud::defeat_file;
        if (auto problem = draw_centred(std::string(file.substr(0, file.rfind('.'))));
            !problem.empty())
            return problem;
    }
    if (over_result) {
        if (auto problem = draw_paused(); !problem.empty())
            return problem;
    }
    if (setup.pause_menu && !setup.pause_covered) {
        const auto dim = [&] { dim_under(BattleBox::menu); };
        // Diplomacy takes the menu's place. Control stands in front of it, and
        // the front box dims the menu together with the battle.
        if (!setup.diplomacy) {
            if (!setup.control)
                dim();
            auto& menu = setup.exit_menu ? setup.exit_root : setup.pause_root;
            auto& dialog = setup.exit_menu ? setup.exit_menu : setup.pause_menu;
            dialog->build_states(menu);
            const auto& hint = setup.pause_help;
            dialog->apply_help(
                menu,
                hint.empty()
                    ? data::languages::translate(&setup.battle_labels, dialog->help_text().c_str())
                    : hint
            );
            if (auto problem = draw_panel(store, menu, frame, cache); !problem.empty())
                return problem;
            if (auto drawn = draw_controls(store, menu, frame, cache); !drawn.problem.empty())
                return drawn.problem;
        }
        if (auto* box = setup.network_box()) {
            if (auto problem = box->draw(store, frame, cache, dim); !problem.empty())
                return problem;
        }
    }
    if (auto problem = draw_info(true); !problem.empty())
        return problem;
    dim_under(BattleBox::typed_line);
    if (auto problem = draw_open_console(setup, store); !problem.empty())
        return problem;
    draw_frame_rate_meter(setup);
    draw_access_rings(setup);
    if (setup.watch.question) {
        dim_under(BattleBox::question);
        if (auto problem = setup.watch.question->draw(store, frame, cache); !problem.empty())
            return problem;
    }
    if (picture && picture->pointer) {
        const auto [x, y] = *picture->pointer;
        return draw_cursor(store, frame, x, y, cache);
    }
    return {};
}

} // namespace match_calls

} // namespace oa::kingdoms::app
