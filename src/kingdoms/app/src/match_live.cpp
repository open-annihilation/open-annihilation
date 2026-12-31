// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle on screen as the menus reach it: its finish and menus, what its
// units and weapons are, its cursor, and starting it.

#include "match_setup.hpp"

#include "loading.hpp"
#include "menu_controls.hpp"
#include "picture_pace.hpp"
#include "runtime_camera.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/finish.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/defs_canbuild.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// The unit's first weapon, copied out of the packed definition.
std::optional<oa::kingdoms::KingdomsWeapon>
first_weapon(const LiveBattle& battle, const char* unitname) {
    if (battle.state == nullptr || unitname == nullptr)
        return std::nullopt;
    const data::defs_units::LoadedUnit* unit =
        data::defs_units::find_by_unitname(&battle.state->types, unitname);
    if (unit == nullptr)
        return std::nullopt;
    const oa_ref32 slot = unit->def.weapon_1;
    if (slot == 0 || static_cast<std::size_t>(slot) > battle.state->types.weapons.size())
        return std::nullopt;
    return battle.state->types.weapons[static_cast<std::size_t>(slot) - 1].weapon;
}

} // namespace

namespace match_calls {

std::string_view shown_cursor(Setup& state) {
    return state.active_cursor
               ? std::string_view(state.animations.sequence(state.active_cursor)->name)
               : cursor_sequence;
}

} // namespace match_calls

bool arm_campaign_result(LiveBattle& battle, bool won) {
    if (!battle.state)
        return false;
    auto& setup = *battle.state;
    auto& game = setup.game;
    if (won)
        game.link_flags = static_cast<uint16_t>(game.link_flags | OA_KINGDOMS_LINK_CLEARED);
    else
        game.link_flags = static_cast<uint16_t>(
            game.link_flags & static_cast<uint16_t>(~OA_KINGDOMS_LINK_CLEARED)
        );
    game.finish_clock = 0;
    return setup.battle_controls || setup.panel_layout;
}

MatchFinish take_battle_finish(LiveBattle& battle) {
    auto& state = *battle.state;
    auto& game = state.game;
    const std::string_view path = state.selected.strings[1];
    const auto name = path.substr(path.find_last_of("/\\") + 1);
    auto last_picture = state.software->frame;
    if (battle.ground) {
        battle.ground->shown = battle.shown;
        battle.ground->settle(last_picture);
    }
    // The first frame drawn makes the controls. A battle that was over before it, as a
    // scripted one can be, gives the desktop its loading laid out.
    if (!state.battle_controls)
        state.battle_controls = std::move(state.panel_layout);
    return {
        game,
        state.selected,
        state.rules,
        &state,
        [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *player_info(context, ref);
        },
        std::move(state.battle_controls),
        std::move(last_picture),
        std::string(name.substr(0, name.rfind('.'))),
        (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0
    };
}

bool battle_menu_open(const LiveBattle& battle) {
    return battle.state->pause_menu != nullptr;
}

std::vector<std::string> battle_sounds(const LiveBattle& battle) {
    return match_calls::screen_sounds(*battle.state);
}

bool battle_dimmed(const LiveBattle& battle) {
    return battle.state &&
           match_calls::front_battle_box(*battle.state) != match_calls::BattleBox::none;
}

bool battle_menu_in_front(const LiveBattle& battle) {
    return battle_menu_open(battle) && !battle.state->network_box();
}

const KingdomsGame* battle_game(const LiveBattle& battle) {
    return battle.state ? &battle.state->game : nullptr;
}

int32_t battle_speed(const LiveBattle& battle) {
    return battle.state ? battle.state->speed.target : 0;
}

int32_t tell_battle_speed(LiveBattle& battle, int32_t from, int32_t to) {
    auto& state = *battle.state;
    sim::core::commands::GameSpeed told{};
    told.target = from;
    netgame::records::net_send_speed(
        state.delivery, told, to, false, match_calls::speed_hooks(state)
    );
    return told.target;
}

void set_battle_speed(LiveBattle& battle, int32_t speed) {
    auto& state = *battle.state;
    if (const auto range = match_calls::game_speed_range(state))
        speed = std::max(std::min(speed, range->fastest), range->slowest);
    if (state.speed.target == speed)
        return;
    if (state.room) {
        match_calls::change_speed(state, speed, true);
        return;
    }
    state.speed.target = speed;
    state.speed.live = speed;
    *state.report << "Game speed " << speed << " at tick " << state.game.sim_tick << ".\n";
}

const KingdomsPlayerInfo* battle_seat(const LiveBattle& battle, std::size_t seat) {
    const auto* game = battle_game(battle);
    if (game == nullptr || seat >= OA_KINGDOMS_PLAYER_COUNT || !game->players[seat].occupied)
        return nullptr;
    return player_info(battle.state.get(), game->players[seat].player_info);
}

std::span<const formats::gui::Widget> battle_panels(const LiveBattle& battle, bool& over) {
    over = false;
    if (!battle.state)
        return {};
    const auto& state = *battle.state;
    over = state.aims || (state.pause_menu && !state.pause_covered);
    if (state.watch.question) {
        over = true;
        return {&state.watch.question->root(), 1};
    }
    if (state.aims)
        return {&state.aims->root, 1};
    if (state.unit_info && (!over || state.unit_info->over_menu)) {
        over = true;
        return {&state.unit_info->root(), 1};
    }
    if (over && state.network_box())
        return {&state.network_box()->root(), 1};
    if (over)
        return {state.exit_menu ? &state.exit_root : &state.pause_root, 1};
    return state.drawn_panels;
}

BattleTouch battle_touch_at(const LiveBattle& battle, int32_t x, int32_t y) {
    BattleTouch found{};
    if (!battle.state)
        return found;
    const auto& state = *battle.state;
    constexpr uint8_t placement = 14;
    found.placing = state.game.order_mode == placement;
    const auto& field = battle_screen_area(state);
    found.panel_left = field.x1 > 0;
    found.on_panel = state.network_box() != nullptr || state.unit_info != nullptr || x < field.x1 ||
                     x > field.x2 || y < field.y1 || y > field.y2;
    const auto holds = [&](const formats::gui::Widget& widget) {
        return x >= widget.x && x < widget.x + widget.width && y >= widget.y &&
               y < widget.y + widget.height;
    };
    const auto raise = [&](int32_t top) {
        found.floor = found.floor == 0 ? top : std::min(found.floor, top);
    };
    for (const auto& panel : state.drawn_panels) {
        if (!panel.enabled)
            continue;
        if (!same_name(panel.name.text, "BuildMenu")) {
            if (same_name(panel.name.text, "BottomBar"))
                raise(panel.y);
            found.on_panel = found.on_panel || holds(panel);
            continue;
        }
        // The build menu keeps an empty row over a full one, so its buttons say where it is.
        for (const auto& button : panel.children) {
            raise(button.y);
            found.on_panel = found.on_panel || holds(button);
        }
    }
    return found;
}

void drag_battle_view(LiveBattle& battle, float dx, float dy) {
    if (battle.state && battle.state->camera)
        battle.state->camera->drag_by(dx, dy);
}

void pinch_battle_view(LiveBattle& battle, float factor, float x, float y) {
    if (battle.state && battle.state->camera)
        battle.state->camera->pinch(factor, x, y);
}

oa::ui::touch_hud::GroupTally battle_groups(const LiveBattle& battle) {
    oa::ui::touch_hud::GroupTally groups{};
    if (!battle.state)
        return groups;
    const auto& state = *battle.state;
    const auto& local = state.game.players[state.game.local_seat];
    const auto units =
        std::span(state.slots).subspan(local.units_begin, local.units_end - local.units_begin + 1);
    for (const auto& unit : units)
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
            groups.add(unit.squad_index, unit_chosen(unit));
    return groups;
}

ui::touch::BuildMenu battle_build_menu(const LiveBattle& battle) {
    ui::touch::BuildMenu menu{};
    if (!battle.state)
        return menu;
    const auto& state = *battle.state;
    constexpr uint8_t normal_order = 1;
    if (!state.build_buttons || state.game.order_mode != normal_order ||
        state.panel_selection.count != 1 || state.panel_selection.last_slot != state.build_owner)
        return menu;
    menu.factory = (state.slots.at(state.build_owner).flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
    for (const auto& panel : state.drawn_panels) {
        if (!panel.enabled || !same_name(panel.name.text, "BuildMenu"))
            continue;
        for (const auto& button : panel.children)
            if (menu.count < menu.buttons.size() && !button.name.text.empty())
                menu.buttons[menu.count++] = {
                    .at = {button.x, button.y, button.width, button.height}, .available = true
                };
    }
    return menu;
}

BattleInformation battle_information(const LiveBattle& battle) {
    const auto& state = *battle.state;
    // The players of a network game read the map's text only when its script runs.
    return {
        state.rules, state.selected.mission_name, state.room && !state.rules.disable_map_script
    };
}

void cover_battle(LiveBattle& battle, bool covered) {
    auto& state = *battle.state;
    if (covered == state.information_hold.has_value())
        return;
    if (covered) {
        state.information_hold.emplace();
        if (!state.room)
            state.information_hold->pause(state.game);
        return;
    }
    if (!state.room)
        state.information_hold->restore(state.game);
    state.information_hold.reset();
    // The clock does not make up the time the battle stood still.
    state.game.last_clock = display_clock(state);
}

void hide_battle_menu(LiveBattle& battle, bool hidden, std::string help) {
    auto& state = *battle.state;
    // A page opened straight from the battle clears the side panel, as the menu does.
    if (hidden != state.pause_covered && !state.pause_menu) {
        if (hidden)
            ui::hud::ui_hud_query_desktop_root(BattleGesture(state).desktop.hooks);
        else
            match_calls::refresh_unit_panel(&state);
    }
    state.pause_covered = hidden;
    state.pause_help = std::move(help);
}

std::optional<int32_t> match_weapon_range(const LiveBattle& battle, const char* unitname) {
    const std::optional<oa::kingdoms::KingdomsWeapon> weapon = first_weapon(battle, unitname);
    if (!weapon)
        return std::nullopt;
    return weapon->range;
}

std::optional<int32_t> match_closing_weapon_range(const LiveBattle& battle) {
    if (battle.state == nullptr)
        return std::nullopt;
    const std::size_t last = battle.state->types.weapons.size();
    for (const data::defs_units::LoadedUnit& unit : battle.state->types.units) {
        if (static_cast<std::size_t>(unit.def.weapon_1) != last)
            continue;
        return match_weapon_range(battle, unit.def.unitname);
    }
    return std::nullopt;
}

std::optional<std::string> match_weapon_name(const LiveBattle& battle, const char* unitname) {
    const std::optional<oa::kingdoms::KingdomsWeapon> weapon = first_weapon(battle, unitname);
    if (!weapon)
        return std::nullopt;
    std::string name;
    name.reserve(OA_KINGDOMS_WEAPON_NAME_BYTES);
    for (std::size_t index = 0; index != OA_KINGDOMS_WEAPON_NAME_BYTES; ++index) {
        const char byte = weapon->name[index];
        if (byte == '\0')
            break;
        name.push_back(byte);
    }
    return name;
}

std::optional<double>
match_menu_priority(const LiveBattle& battle, const char* builder, const char* product) {
    if (battle.state == nullptr || builder == nullptr || product == nullptr)
        return std::nullopt;
    const data::defs_canbuild::BuilderMenu* menu =
        data::defs_canbuild::find_menu(&battle.state->active_types.menus, builder);
    if (menu == nullptr)
        return std::nullopt;
    const std::vector<data::defs_canbuild::MenuEntry>& entries =
        battle.state->active_types.menus.entries;
    for (uint32_t index = 0; index < menu->count; ++index) {
        const std::size_t at = static_cast<std::size_t>(menu->begin) + index;
        if (at >= entries.size())
            break;
        if (same_name(entries[at].unitname, product))
            return entries[at].priority;
    }
    return std::nullopt;
}

std::pair<int32_t, int32_t> battle_menu_shift(const LiveBattle& battle) {
    return battle.state->pause_shift;
}

std::string_view battle_cursor(LiveBattle& battle) {
    // "Victory" or "Defeat" is up, and the player waits for the statistics.
    if (result_shown(*battle.state) && !battle.state->watch.question)
        return wait_cursor_sequence;
    return shown_cursor(*battle.state);
}

int32_t battle_cursor_frame(LiveBattle& battle) {
    auto& controls = battle.state->battle_controls;
    return controls ? controls->cursor_frame(battle_cursor(battle)) : 0;
}

void report_battle_cursor(
    LiveBattle& battle, std::string_view sequence, int32_t frame, std::vector<std::string>& messages
) {
    auto& state = *battle.state;
    if (!state.pointer_cursor_report ||
        (state.reported_cursor == sequence && state.reported_cursor_frame == frame))
        return;
    state.reported_cursor = sequence;
    state.reported_cursor_frame = frame;
    messages.push_back(
        "Cursor picture " + std::string(sequence) + " frame " + std::to_string(frame)
    );
}

std::shared_ptr<LiveBattle> begin_battle(
    const platform::Options& options,
    bool external_saves,
    PicturePace* pace,
    const oa::data::mod_profile::UiRules& hacks
) {
    auto battle = std::make_shared<LiveBattle>();
    battle->pace = pace;
    battle->external_saves = external_saves;
    set_battle_order_button(*battle, options.flag("InterfaceOptions", "UseLeftClickIface", true));
    battle->interface_choices = ui::screens_options::battle_interface(options);
    set_battle_hacks(*battle, hacks);
    return battle;
}

void take_view_hacks(Setup& setup, const oa::data::mod_profile::UiRules& hacks) noexcept {
    setup.view_hacks = hacks;
    setup.show_countdown = hacks.self_destruct_countdown.enabled;
    setup.five_health_colours = hacks.health_bar_colours.enabled;
    setup.show_veteran_level = hacks.veterancy_label.enabled;
    setup.megamap.rules = hacks.megamap;
    setup.whiteboard.enabled = hacks.whiteboard.enabled;
    setup.view_rules = hacks;
}

void set_battle_hacks(LiveBattle& battle, const oa::data::mod_profile::UiRules& hacks) {
    battle.hacks = hacks;
    if (battle.state)
        take_view_hacks(*battle.state, hacks);
}

void set_battle_order_button(LiveBattle& battle, bool left) noexcept {
    battle.use_left_click = left;
    if (battle.state)
        battle.state->options.use_left_click = left;
}

void set_battle_interface(
    LiveBattle& battle, const ui::frontend::messages::InterfaceSettings& chosen
) noexcept {
    using Settings = ui::frontend::messages::InterfaceSettings;
    const auto before = std::exchange(battle.interface_choices, chosen);
    if (!battle.state)
        return;
    const auto take = [&](auto Settings::* choice) {
        if (chosen.*choice != before.*choice)
            battle.state->options.*choice = chosen.*choice;
    };
    take(&Settings::chat_level);
    take(&Settings::use_default_alt);
    take(&Settings::display_clock);
    take(&Settings::text_scroll_time);
    take(&Settings::max_text_lines);
    take(&Settings::scroll_speed);
}

void set_battle_language(LiveBattle& battle, AssetStore& store, const char* language) {
    if (!battle.state)
        return;
    using Words = data::languages::TranslationTable;
    auto& words = *battle.state->earlier_labels.emplace_back(std::make_unique<InterfaceLabels>());
    words.load(store, language);
    std::swap<Words>(words, battle.state->battle_labels);
}

void set_battle_visuals(
    LiveBattle& battle, const ui::screens_options::BattleVisuals& visuals
) noexcept {
    if (!battle.state)
        return;
    using Visuals = ui::screens_options::BattleVisuals;
    auto& shown = battle.state->visual;
    const auto before = std::exchange(battle.visuals, visuals);
    const auto take = [&](uint8_t Visuals::* choice, uint8_t& value) {
        if (visuals.*choice != before.*choice)
            value = visuals.*choice;
    };
    take(&Visuals::show_blood, shown.pixel_sampling);
    take(&Visuals::anti_alias, shown.anti_alias);
    take(&Visuals::damage_bars, shown.damage_bars);
    take(&Visuals::draw_shadows, shown.draw_shadows);
    take(&Visuals::shading, shown.shading);
    battle.state->shot_env.spread_extra = shown.pixel_sampling;
}

void set_battle_sun(LiveBattle& battle) {
    // A battle whose map is not loaded yet reads its sun with it.
    if (battle.state && battle.state->profile.rules.terrain)
        match_calls::bind_terrain_light(*battle.state);
}

void set_battle_screenshots(LiveBattle& battle, const std::filesystem::path& folder) {
    if (battle.state)
        battle.state->screenshots = folder;
}

ui::ingame_menus::Menus& live_battle_menus(LiveBattle& battle, const Launch& launch) {
    auto& state = *battle.state;
    const auto kind = state.hooks.session_kind(&state, state.game.mission);
    return launch.live_menus(state.game, state.rules, kind);
}

} // namespace oa::kingdoms::app
