// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's panels: the unit panel, the build buttons, the leader board and
// drawing them all.

#include "match_setup.hpp"

#include "campaign.hpp"
#include "leader_board.hpp"
#include "menu_controls.hpp"
#include "runtime_camera.hpp"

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
#include "oa/kingdoms/ui/hud/plates.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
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
    root.width = setup.window_width;
    root.height = setup.window_height;
    setup.faction_screen = stem;
    setup.panel_layout = std::make_unique<MenuInput>(root);
    setup.panel_layout->align_battle(root);
    setup.panel_root = std::move(root);
    setup.build_buttons.reset();
    setup.build_owner = 0;
    return {};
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
    info.card.level = [](void* owner, const KingdomsUnit& unit) -> int32_t {
        return match(owner).walk_state.level(unit);
    };
    const auto& area = battle_screen_area(setup);
    const bool playfield = setup.pointer_received && game.mouse_x >= area.x1 &&
                           game.mouse_x <= area.x2 && game.mouse_y >= area.y1 &&
                           game.mouse_y <= area.y2;
    // A stationary pointer can outlive the model under it. The selected
    // builder can also disappear between input events, including at defeat.
    if (playfield && setup.presenting)
        pick_battle_pointer(setup);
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
    return {};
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
    hooks.announce = [](void* owner, const char* line) {
        // The game's own announcement: the message list's system kind, no sender code.
        constexpr uint32_t system = 2, no_code = 0;
        constexpr uint8_t everyone = 10;
        auto& pieces = match(owner).pieces.hooks;
        pieces.post_text(pieces.context, line, system, no_code, everyone);
    };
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

std::string draw_battle_panels(
    Setup& setup, AssetStore& store, const GroundPicture* picture, formats::gui::Widget& root
) {
    // A still view, dialog, change of viewing seat or selection made on
    // the finished view needs the controls of that view.
    if (root.children.empty()) {
        if (auto problem = prepare_battle_panels(setup, store, root); !problem.empty())
            return problem;
    }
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
    draw_frame_stats(setup, top_readout_rows(setup));
    present::core::PictureRect word{};
    const auto draw_centred = [&](const std::string& file) {
        root.children.clear();
        auto& panel = root.children.emplace_back();
        if (auto problem = read_panel(store, file.c_str(), panel); !problem.empty())
            return problem;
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
