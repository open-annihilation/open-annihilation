// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's console commands and keys: selection filters, speed, sharing,
// diplomacy, cycling through units, and the player's command profile.

#include "match_keys.hpp"
#include "match_setup.hpp"

#include "campaign.hpp"
#include "control_box.hpp"
#include "diplomacy.hpp"
#include "runtime_camera.hpp"
#include "terrain.hpp"
#include "widget_shift.hpp"

#include "oa/app/shell/group_keys.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/base/text.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/kingdoms/data/defs_units/expression.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/directed_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/kingdoms/sim/spells/mana.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/dialog.hpp"
#include "oa/kingdoms/ui/console/startup.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/sim/structure_gifts.hpp"
#include "oa/ui/player_mutes.hpp"
#include "oa/ui/services/commands.hpp"
#include "oa/ui/services/numbered_file.hpp"

#include <algorithm>
#include <chrono>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace oa::kingdoms::app {

namespace {

/// Moves the view onto the selected units, when a group's key asked for that.
void centre_selected_group(Setup& active, const ui::hud::Desktop& desktop) {
    if (!active.camera)
        return;
    int64_t sum_x = 0;
    int64_t sum_y = 0;
    int64_t sum_z = 0;
    int count = 0;
    for (const KingdomsUnit& unit : desktop.units) {
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
            (unit.flags & sim::core::walk::selected_mark) == 0)
            continue;
        sum_x += unit.pos_x;
        sum_y += unit.pos_y;
        sum_z += unit.pos_z;
        ++count;
    }
    if (count == 0)
        return;
    const auto average = [count](int64_t sum) { return static_cast<int32_t>(sum / count); };
    const int32_t x = average(sum_x);
    const int32_t y = average(sum_y);
    const int32_t z = average(sum_z);
    active.camera->centre_on(
        oa::base::geometry::view_pixel(x) << 16, oa::base::geometry::view_row(y, z) << 16
    );
}

/// Supplies the live command, seat and desktop to numbered squad and bookmark actions.
[[nodiscard]] sim::ai::knowledge::SquadCommandHooks
numbered_command_hooks(ui::console::CommandContext& command) {
    namespace knowledge = sim::ai::knowledge;
    namespace console = ui::console;
    knowledge::SquadCommandHooks hooks{};
    hooks.context = &command;
    hooks.token_int = [](void*, void* text, int32_t index, int32_t fallback) {
        return console::console_get_token_int(
            *static_cast<const console::CommandLine*>(text), index, fallback
        );
    };
    hooks.token_text = [](void*, void* text, int32_t index, const char* fallback) {
        return console::console_get_token(
            *static_cast<const console::CommandLine*>(text), index, fallback
        );
    };
    hooks.set_formation = [](void* context, KingdomsPlayer& player, int32_t slot, int32_t mode) {
        auto& active = *static_cast<console::CommandContext*>(context);
        set_squad_formation(active.hooks.context, &player, slot, mode);
    };
    hooks.assign_selection = [](void* context, int32_t slot) {
        auto& active = *static_cast<console::CommandContext*>(context);
        ui::hud::ui_hud_file_control_group(
            *active.desktop, slot, match(active.hooks.context).env.calls
        );
    };
    hooks.recall_squad = [](void* context, int32_t slot, int32_t additive) -> uint8_t {
        auto& active = *static_cast<console::CommandContext*>(context);
        bool already = false;
        const bool recalled = ui::hud::recall_squad(
            *active.desktop, static_cast<uint32_t>(slot), additive != 0, &already
        );
        Setup& battle = match(active.hooks.context);
        const auto now =
            static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                      std::chrono::steady_clock::now().time_since_epoch()
            )
                                      .count());
        oa::app::GroupKeyMemory memory{battle.group_key_squad, battle.group_key_ms};
        const auto move = oa::app::decide_group_view_move(
            battle.group_keys_centre, slot, now, battle.battle_keys.access().double_press_ms, memory
        );
        battle.group_key_squad = memory.squad;
        battle.group_key_ms = memory.time_ms;
        if (recalled && battle.camera && oa::app::group_view_moves(move, already))
            centre_selected_group(battle, *active.desktop);
        return recalled ? 1 : 0;
    };
    hooks.play_named_sound =
        [](void* context, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            auto& active = *static_cast<console::CommandContext*>(context);
            auto& sounds = match(active.hooks.context).named_build;
            if (sounds.play_build_sound)
                sounds.play_build_sound(sounds.context, name, priority, repeat, volume);
        };
    return hooks;
}

/// Runs one numbered squad or bookmark action on the live match.
template <auto Action>
void battle_numbered_command(
    ui::console::CommandContext& command, const ui::console::CommandLine& line
) {
    auto& state = match(command.hooks.context);
    const auto hooks = numbered_command_hooks(command);
    auto tokens = line;
    if constexpr (requires { Action(&tokens, state.game, hooks, state.view_radar); })
        Action(&tokens, state.game, hooks, state.view_radar);
    else if constexpr (requires { Action(&tokens, state.game, hooks); })
        Action(&tokens, state.game, hooks);
    else
        Action(&tokens, hooks);
}

/// Attaches one battle command body to the sorted row of that name.
/// @return the row, whose class mask the caller may widen
ui::console::CommandBinding&
bind_command(Setup& setup, const char* name, ui::console::CommandHandler handler) {
    auto& commands = setup.commands;
    auto& table = commands.state.table;
    auto* bound = oa::ui::services::command_bind_named(
        table.rows.data(),
        table.count,
        [&](const ui::console::CommandBinding& row) {
            const oa_ref32 id = row.name;
            if (!id || id > table.names.size() || table.names[id - 1] == nullptr)
                records::not_implemented("command name");
            return table.names[id - 1];
        },
        [](const ui::console::CommandBinding& row) {
            const oa_ref32 handler_number = row.handler;
            return handler_number;
        },
        commands.handlers.data(),
        commands.handlers.size(),
        name,
        handler
    );
    if (!bound)
        records::not_implemented("battle command");
    return *bound;
}

/// Fills the battlefield with the map, or puts the map back in its corner.
void switch_full_map(ui::console::CommandContext& command, const ui::console::CommandLine&) {
    auto& active = match(command.hooks.context);
    show_full_map(active, active.battle_map->expanded == 0);
}

/// Binds category filters to the definitions and selection of this match.
void bind_selection_filters(Setup& setup) {
    namespace console = ui::console;
    auto& filters = setup.commands.state.unit_filters;
    filters.context = &setup;
    filters.token_count = [](void*, const void* source) {
        return static_cast<const console::CommandLine*>(source)->tokens.count;
    };
    filters.token_word = [](void*, const void* source, int32_t index, const void* fallback) {
        return console::console_get_token(
            *static_cast<const console::CommandLine*>(source),
            index,
            static_cast<const char*>(fallback)
        );
    };
    filters.has_operator = [](void*, const char* text) -> int32_t {
        return defs::category_expression(text);
    };
    filters.is_definition = [](void* owner, const char* text) -> int32_t {
        auto& active = match(owner);
        defs::CategoryLookup lookup{active.types, active.active_types.categories};
        return lookup.names().unit(&lookup, text) != 0;
    };
    filters.is_category = [](void* owner, const char* text) -> int32_t {
        auto& active = match(owner);
        defs::CategoryLookup lookup{active.types, active.active_types.categories};
        return lookup.names().category(&lookup, text) != nullptr;
    };
    filters.compile_name = [](void* owner, const char* text) {
        auto& commands = match(owner).commands.state.hooks;
        console::UnitMask mask{};
        commands.parse_mask(owner, mask, text);
        return mask;
    };
    filters.compile_expression = [](void* owner, const char* text) {
        auto& active = match(owner);
        defs::CategoryLookup lookup{active.types, active.active_types.categories};
        return std::bit_cast<console::UnitMask>(
            defs::defs_compile_category_mask(text, lookup.names())
        );
    };
    filters.apply_mask = [](
                             void* owner, const console::UnitMask& mask, int32_t add, int32_t shown
                         ) {
        auto bits = std::bit_cast<ui::hud::SelectionMask>(mask);
        ui::hud::select_type_mask(*match(owner).commands.state.desktop, bits, add != 0, shown != 0);
    };
}

/// Points the camera at the next selected unit.
///
/// TrackUnit walks forward and TrackUnitReverse walks back. The shared
/// selection walk supplies the unit, and the camera follows it on later frames
/// until the view is scrolled.
void render_cycle_focus_unit(ui::console::CommandContext& command, bool backward) {
    auto& desktop = *command.desktop;
    auto& game = desktop.game;
    const KingdomsUnit* start = nullptr;
    const auto base = game.unit_array_begin;
    const auto bytes = static_cast<uint32_t>(sizeof(KingdomsUnit));
    if (game.focus_unit >= base && (game.focus_unit - base) % bytes == 0) {
        const auto index = (game.focus_unit - base) / bytes;
        if (index < desktop.units.size())
            start = &desktop.units[index];
    }
    const auto& seat = game.players[game.local_seat];
    auto* next = ui::hud::next_selected_unit(
        desktop,
        static_cast<uint16_t>(seat.units_begin),
        static_cast<uint16_t>(seat.units_end),
        start,
        backward
    );
    auto& state = match(command.hooks.context);
    game.focus_unit = next == nullptr ? 0 : match_unit_ref(state, *next);
    if (next != nullptr)
        *state.report << "Tracking slot " << next->slot_index << '\n';
}

/// Whether a unit may go to another player: one that is not being built, carried or
/// carrying, and whose type may change sides.
bool may_change_sides(const Setup& state, const KingdomsUnit& unit) {
    constexpr uint32_t building_mask = 3, building = 2, keeps_side = 0x40000;
    const auto& def = state.definitions.at(unit.def);
    return (unit.flags & building_mask) != building && unit.chain == 0 && unit.carrier == 0 &&
           (def.capability_flags & keeps_side) == 0;
}

/// Hands over a batch of structures. Each goes only while it is still the same unit of
/// the same player and may change sides, and the player it goes to still plays.
///
/// @return the structures handed over
uint16_t
give_structures(Setup& state, std::span<const oa::sim::structure_gifts::StructureGift> batch) {
    uint16_t given = 0;
    for (const auto& gift : batch) {
        auto& target = state.game.players[gift.recipient];
        auto& unit = state.env.units[gift.unit];
        if (!target.occupied || (unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
            unit.type_index != gift.type || unit.seat_byte != gift.owner ||
            !may_change_sides(state, unit))
            continue;
        (void)convert_unit(&state, unit, target, 0);
        ++given;
    }
    return given;
}

/// Gives the selected local units that may change sides to a seat whose setup is not
/// marked open. Under sharing.structure-gift-rate-limit its structures may have to wait.
void battle_share_units(Setup& state, uint8_t seat) {
    auto& target = state.game.players[seat];
    if (target.occupied &&
        (player_info(&state, target.player_info)->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0)
        return;
    auto* gifts = state.structure_gifts.get();
    if (gifts != nullptr)
        gifts->collected_count = 0;
    int32_t given = 0;
    visit_selected(state, [&](KingdomsUnit& unit) {
        if (!may_change_sides(state, unit))
            return;
        if (gifts != nullptr && (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0) {
            if (gifts->collected_count < gifts->collected.size())
                gifts->collected[gifts->collected_count++] = {
                    unit.slot_index, unit.type_index, unit.seat_byte, seat
                };
            return;
        }
        (void)convert_unit(&state, unit, target, 0);
        ++given;
    });
    if (gifts != nullptr) {
        const auto outcome = oa::sim::structure_gifts::settle_structure_gift(
            *gifts,
            state.mod_rules.sharing.structure_gift_rate_limit,
            state.game.sim_tick,
            [&](auto batch) { return give_structures(state, batch); }
        );
        given += outcome.given;
        if (outcome.waiting != 0) {
            char text[96];
            std::snprintf(
                text,
                sizeof text,
                "Sharing %u structures - transfer will complete in %d seconds.",
                static_cast<unsigned>(outcome.waiting),
                static_cast<int>(outcome.wait_seconds)
            );
            ui::console::console_notice(state.commands.state, text);
        }
    }
    *state.report << "Shared " << given << " units with seat " << +seat << " at tick "
                  << state.game.sim_tick << ".\n";
}

/// Shares the local player's sight with a seat or stops sharing it. A remote
/// player who is not watching is told with a directed team record.
void battle_share_map(Setup& state, uint8_t seat, bool enabled) {
    constexpr uint8_t remote = 3;
    auto& game = state.game;
    auto& local = game.players[game.local_seat];
    const auto& target = game.players[seat];
    if (target.occupied && target.status == remote) {
        records::DirectedHooks hooks{};
        hooks.context = &state;
        hooks.guaranteed = [](void* owner,
                              uint32_t from,
                              uint32_t to,
                              const records::wire::DirectedMessage& message) {
            // The match's delivery queues a directed record with guaranteed delivery.
            auto& delivery = match(owner).delivery;
            const auto* bytes = reinterpret_cast<const uint8_t*>(&message);
            if (!delivery.hooks.directed)
                records::not_implemented("net_send_directed_guaranteed");
            return delivery.hooks.directed(
                delivery.hooks.context, from, to, {bytes, sizeof message}
            );
        };
        records::net_send_directed_byte(state.session, local, seat, enabled ? 1 : 0, hooks);
    }
    local.team_follow[seat] = enabled ? 1 : 0;
    *state.report << "Sight " << (enabled ? "shared with" : "withheld from") << " seat " << +seat
                  << " at tick " << game.sim_tick << ".\n";
}

/// Fills the console's command and chat recipients the way the dialog does.
void choose_battle_recipients(Setup& state) {
    if (state.console_recipients)
        return;

    struct SetupLookup {
        /// The match whose seats are read.
        Setup* state{};
        /// The setup of the seat last asked for.
        KingdomsNetPlayerSetup setup{};
    } lookup{&state};

    ui::console::ConsoleOpenHooks open{};
    open.context = &lookup;
    open.setup = [](void* context, oa_ref32 ref) -> const KingdomsNetPlayerSetup& {
        auto& found = *static_cast<SetupLookup*>(context);
        found.setup = std::bit_cast<KingdomsNetPlayerSetup>(*player_info(found.state, ref));
        return found.setup;
    };
    ui::console::console_choose_recipients(state.console, state.game, open);
    state.console_recipients = true;
}

/// Reads the match's player information for a network box.
PlayerInfoSource player_info_source(Setup& state) {
    return {&state, [](void* owner, oa_ref32 ref) -> KingdomsPlayerInfo& {
                return *player_info(owner, ref);
            }};
}

} // namespace

namespace match_calls {

void open_unit_info(Setup& state) {
    if (!state.battle_controls || !state.software)
        return;

    // The routine reads the battle's desktop first and the box after it, each through
    // the services of its own windows.
    struct Opening {
        Setup& state;
        MenuInput& desktop;
        ui::hud::InfoHooks hooks{};

        static Opening& from(void* context) { return *static_cast<Opening*>(context); }

        void read_through(const ui::gui::DesktopRecords& windows) {
            hooks.card.store = windows.store;
            hooks.card.toolkit = windows.hooks;
            hooks.desktop = windows.desktop;
        }
    } opening{state, state.build_buttons ? *state.build_buttons : *state.battle_controls};

    opening.read_through(opening.desktop.records());
    auto& hooks = opening.hooks;
    hooks.context = hooks.card.context = &opening;
    hooks.get_lock = [](void*) -> oa_ref32 { return 0; };
    hooks.acquire = [](void*, oa_ref32) -> oa_ref32 { return 0; };
    hooks.release = [](void*, oa_ref32) {};
    hooks.cursor = [](void* context, oa_ref32, int32_t& x, int32_t& y) {
        const auto& game = Opening::from(context).state.game;
        x = game.mouse_x;
        y = game.mouse_y;
    };
    hooks.find = [](void* context, const char* name, const char* kind) -> KingdomsWindow* {
        auto& open = Opening::from(context);
        if (name == std::string_view("InGameDesktop"))
            return const_cast<KingdomsWindow*>(open.desktop.battle_panel(name, kind));
        auto& box = open.state.unit_info;
        if (!box) {
            const auto& frame = open.state.software->frame;
            box = std::make_unique<UnitInfoBox>(
                *open.state.catalogue.files,
                frame.width(),
                frame.height(),
                open.state.sound_device,
                screen_sounds(open.state)
            );
            box->over_menu = open.state.pause_menu != nullptr;
        }
        open.read_through(box->records());
        return &box->dialog().base.help.window;
    };
    hooks.type_id = [](void* context, oa_ref32 name) -> uint16_t {
        auto& open = Opening::from(context);
        const auto& store = open.hooks.card.store;
        return name ? mission_type(&open.state, store.name_text(store.context, name)) : uint16_t{};
    };
    hooks.hover = [](void* context) -> const KingdomsUnit* {
        auto& active = Opening::from(context).state;
        return ui::hud::hovered_unit({active.game, active.slots}, active.unit_info_contact);
    };
    hooks.sight = [](void* context, const KingdomsPlayer& viewer, const KingdomsUnit& unit) {
        return unit_in_sight(&Opening::from(context).state, viewer, unit);
    };
    hooks.card.type = [](void* context, uint16_t type) -> const KingdomsUnitDef* {
        return &Opening::from(context).state.definitions.at(type);
    };
    hooks.card.lookup = [](void* context, const char* key) {
        return data::languages::translate(&Opening::from(context).state.battle_labels, key);
    };
    hooks.card.caption = [](
                             void* context, KingdomsWindow& control, const char* text, int32_t style
                         ) { Opening::from(context).state.unit_info->write(control, text, style); };
    hooks.probe = [](void* context, KingdomsGafFile&, const char* unit) {
        auto& active = Opening::from(context).state;
        return has_sequence(active.artwork, active.panel_pictures, "buildbuttons.gaf", unit);
    };
    hooks.image = [](void* context,
                     KingdomsWindow& control,
                     const char* file,
                     const char* sequence,
                     int32_t frame,
                     int32_t mode) {
        Opening::from(context).state.unit_info->show_picture(control, file, sequence, frame, mode);
    };
    // A battle runs thirty ticks a second.
    hooks.scale = [](void*) -> int32_t { return 30; };

    ui::hud::ui_hud_open_unit_info(state.game, hooks);
    if (!state.unit_info)
        return;
    state.unit_info->apply();
    *state.report << "Unit info at ";
    state.unit_info->describe(*state.report);
    *state.report << " at tick " << state.game.sim_tick << ".\n";
}

bool diplomacy_opens(Setup& state) {
    constexpr int32_t skirmish = 2, network = 3;
    const auto kind = state.hooks.session_kind(&state, state.game.mission);
    return kind == network ||
           (kind == skirmish && state.mod_rules.teams.alliance_menu_all_game_types.enabled);
}

void open_diplomacy(Setup& state) {
    if (!diplomacy_opens(state) || state.network_box())
        return;
    choose_battle_recipients(state);
    DiplomacyServices services{};
    services.players = player_info_source(state);
    services.context = &state;
    services.share_units = [](void* owner, uint8_t seat) {
        battle_share_units(match(owner), seat);
    };
    services.share_map = [](void* owner, uint8_t seat, bool enabled) {
        battle_share_map(match(owner), seat, enabled);
    };
    const auto& frame = state.software->frame;
    std::string problem;
    state.diplomacy = DiplomacyScreen::open(
        *state.catalogue.files,
        frame.width(),
        frame.height(),
        state.game,
        state.console,
        services,
        problem
    );
    if (!state.diplomacy)
        throw std::runtime_error(problem);
    // The box takes the battle's menu with it as it closes, so only the panels are under it.
    state.diplomacy->sound_through(
        state.sound_device,
        state.battle_controls ? state.battle_controls->open_sounds() : std::vector<std::string>{}
    );
    *state.report << "Diplomacy opened at tick " << state.game.sim_tick << ". "
                  << state.diplomacy->describe() << '\n';
}

bool may_control(Setup& state) {
    const auto& seat = state.game.players[state.game.local_seat];
    return state.room && seat.occupied && player_info(&state, seat.player_info)->host != 0 &&
           netgame::launch::net_get_online_launch_block()->tournament == 0;
}

void open_control(Setup& state) {
    if (!may_control(state) || state.network_box())
        return;
    const auto& frame = state.software->frame;
    std::string problem;
    state.control = ControlScreen::open(
        *state.catalogue.files,
        frame.width(),
        frame.height(),
        state.room->session(),
        player_info_source(state),
        problem
    );
    if (!state.control)
        throw std::runtime_error(problem);
    state.control->sound_through(
        state.sound_device,
        state.pause_menu ? state.pause_menu->open_sounds() : std::vector<std::string>{}
    );
    *state.report << "Control opened at tick " << state.game.sim_tick << ". "
                  << state.control->describe() << '\n';
}

void refill_match_sight(Setup& active) {
    KingdomsUnit* begin = nullptr;
    KingdomsUnit* end = nullptr;
    if (active.env.unit_count > 0 && active.env.units) {
        begin = active.env.units;
        end = active.env.units + active.env.unit_count - 1;
    }
    sim::visibility::refill_sight(
        active.game, active.rules, begin, end, active.sight.buffers, active.queue, active.sight
    );
}

void hand_over_units(void* owner) {
    auto& state = match(owner);
    announce_base(state);
    step_take_command(state);
    if (state.structure_gifts == nullptr)
        return;
    oa::sim::structure_gifts::give_due_structure_gifts(
        *state.structure_gifts,
        state.mod_rules.sharing.structure_gift_rate_limit,
        state.game.sim_tick,
        [&](auto batch) { return give_structures(state, batch); }
    );
}

} // namespace match_calls

namespace {

/// Raises or lowers the game speed by one step and tells the other players.
///
/// Nothing changes while both developer switches are on, or when the local
/// seat's player record is marked open. The speed stays within 0 through 20,
/// or within console.game-speed-range.
void battle_step_speed(ui::console::CommandContext& command, int32_t step) {
    constexpr oa::sim::speed::Range own{0, oa::sim::speed::fastest};
    auto& state = match(command.hooks.context);
    if (command.developer && command.breaks)
        return;
    const int32_t target = state.speed.target;
    const auto range = game_speed_range(state).value_or(own);
    if (step > 0 ? target >= range.fastest : target <= range.slowest)
        return;
    change_speed(state, target + step, false);
}

/// Centres on the local player's next unit not yet visited and marks it.
///
/// The units then on screen are marked visited too, so later presses move on
/// to units elsewhere.
void move_to_next_unit(ui::console::CommandContext& command) {
    namespace walk = sim::core::walk;
    auto& desktop = *command.desktop;
    auto& state = match(command.hooks.context);
    auto& game = state.game;
    auto* unit = ui::hud::next_unvisited_unit(desktop);
    if (unit == nullptr)
        return;
    const uint16_t slot = unit->slot_index;
    static_assert(sizeof game.block_after_plot_count == sizeof slot);
    std::memcpy(game.block_after_plot_count, &slot, sizeof slot);
    constexpr int32_t glide = 1;
    present::view::render_center_view_on_point(
        game, {unit->pos_x, unit->pos_y, unit->pos_z}, glide, state.view_radar
    );
    state.hooks.list_units(state.hooks.context);
    ui::hud::mark_visible(desktop);
    unit->flags = (unit->flags & ~walk::extra_mark) | walk::grouped_mark;
    *state.report << "Next unit slot " << slot << " at tick " << game.sim_tick << ".\n";
}

/// Glides to the unit of the next report and says which report it was.
void move_to_last_report(ui::console::CommandContext& command) {
    auto& state = match(command.hooks.context);
    auto& game = state.game;
    present::view::ReportViewHooks hooks{};
    hooks.place.context = &state.view_radar;
    hooks.place.place_view =
        [](void* context, KingdomsGame& active, int32_t x, int32_t y, int32_t aim) {
            present::view::render_set_view_or_target(
                active, x, y, aim, *static_cast<const present::view::ViewRadarHooks*>(context)
            );
        };
    present::view::render_center_view_on_last_report(
        game, {state.slots.data(), state.slots.size()}, hooks
    );
    constexpr uint8_t current = 0x20;
    for (const auto& message : game.messages)
        if (message.tag & current)
            *state.report << "Report unit slot " << message.code << " at tick " << game.sim_tick
                          << ".\n";
}

/// Toggles line of sight, or stores Off or On, then refills the map.
void apply_console_los(void* owner, const ui::console::CommandLine* line) {
    static const ui::console::CommandLine* words = nullptr;
    words = line;
    auto& active = match(owner);
    auto sight = active.sight;
    sight.refresh_settings = [](void*, int32_t, int32_t) {};
    sight.command_word = [](void*, int32_t index, const char* fallback) {
        return words ? ui::console::console_get_token(*words, index, fallback) : fallback;
    };
    KingdomsUnit* begin = nullptr;
    KingdomsUnit* end = nullptr;
    if (active.env.unit_count > 0 && active.env.units) {
        begin = active.env.units;
        end = active.env.units + active.env.unit_count - 1;
    }
    const int32_t selector = !line || line->tokens.count <= 1 ? 1 : 0;
    sim::visibility::apply_los_setting(
        selector, active.game, active.rules, begin, end, active.sight.buffers, active.queue, sight
    );
}

/// Toggles the mapped view and refills sight.
void apply_console_mapping(void* owner) {
    auto& active = match(owner);
    active.rules.mapping_on =
        active.rules.mapping_on == 0 ? static_cast<uint8_t>(1) : static_cast<uint8_t>(0);
    refill_match_sight(active);
}

/// Clears line of sight and the mapped view, then refills sight.
void apply_console_reveal(void* owner) {
    auto& active = match(owner);
    active.rules.los_on = 0;
    active.rules.mapping_on = 0;
    refill_match_sight(active);
}

/// Shows every living unit on the radar while the byte is set.
void reveal_console_radar(void* owner, uint8_t shown) {
    auto& active = match(owner);
    active.radar_device.reveal = shown != 0;
    refresh_radar_picture(active);
}

/// Draws the match's world into a picture of its own, without the zoom and turn of the
/// player's view. The desktop, the camera and the ground picture come back at the end.
class PosterPicture {
  public:

    PosterPicture(Setup& state, present::core::PicturePoint size)
        : state_(state), camera_(std::move(state.camera)),
          ground_(std::exchange(state.picture, nullptr)), frame_(size.x, size.y) {
        std::swap(state_.software->frame, frame_);
    }

    ~PosterPicture() {
        std::swap(state_.software->frame, frame_);
        state_.picture = ground_;
        state_.camera = std::move(camera_);
        state_.capturing = 0;
    }

    PosterPicture(const PosterPicture&) = delete;
    PosterPicture& operator=(const PosterPicture&) = delete;

  private:

    Setup& state_;
    std::unique_ptr<MatchCamera> camera_;
    GroundPicture* ground_;
    present::surface::Frame frame_;
};

/// Copies a rectangle of the drawn picture. A poster takes the desktop's own samples.
void read_poster_pixels(
    void* owner, int32_t left, int32_t top, int32_t width, int32_t height, std::span<uint16_t> out
) {
    const auto& frame = match(owner).software->frame;
    auto target = out.begin();
    for (int32_t row = 0; row < height; ++row) {
        const auto* line = frame.pixels() + static_cast<ptrdiff_t>(top + row) * frame.stride();
        target = std::copy_n(line + left, width, target);
    }
}

/// The path of the next poster in a folder.
std::filesystem::path
next_poster(void* owner, std::string_view folder, std::string_view stem, std::string_view ext) {
    ::oa::ui::services::NumberedFiles files{stem.size()};
    const auto parent = oa::platform::path_from_utf8(folder);
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(parent, error)) {
        const auto name = oa::platform::path_to_utf8(entry.path().filename());
        const auto type = oa::platform::path_to_utf8(entry.path().extension());
        if (::oa::base::text::iequals(type, "." + std::string(ext)) &&
            ::oa::base::text::iequals(std::string_view(name).substr(0, stem.size()), stem))
            files.keep(name.c_str());
    }
    const auto path = parent / files.next(stem, ext);
    *match(owner).report << "Poster " << oa::platform::path_to_utf8(path) << '\n';
    return path;
}

/// Writes one rectangle of the map through the tiled picture writer.
void write_poster_tiles(
    Setup& active,
    std::string_view folder,
    std::string_view prefix,
    present::view::CaptureRegion region
) {
    KingdomsUnit* begin = nullptr;
    KingdomsUnit* end = nullptr;
    if (active.env.unit_count > 0 && active.env.units) {
        begin = active.env.units;
        end = active.env.units + active.env.unit_count - 1;
    }
    const auto& area = active.play_area;
    const present::view::CaptureState captured{
        active.game,
        active.rules,
        active.queue,
        active.sight,
        active.capturing,
        {begin, end},
        {area.x1, area.y1, area.x2, area.y2},
        active.game.view_columns,
        active.game.view_rows
    };
    present::view::CaptureHooks hooks{};
    hooks.context = &active;
    hooks.numbered = next_poster;
    // The match draws in software, with no display to take or give back.
    hooks.acquire = hooks.begin = hooks.lock = [](void*) {};
    hooks.unlock = hooks.end = hooks.release = [](void*) {};
    hooks.select_pass = [](void*, int32_t) {};
    hooks.move = [](void* context, KingdomsGame& game, int32_t at_x, int32_t at_y, int32_t glide) {
        present::view::render_set_view_or_target(
            game, at_x, at_y, glide, match(context).view_radar
        );
    };
    hooks.list_units = active.hooks.list_units;
    hooks.draw = active.hooks.refresh_desktop;
    hooks.read = read_poster_pixels;
    {
        const PosterPicture picture(active, world_frame_size(active.play_area));
        present::view::render_write_tiled_bmp(
            folder, prefix, region, captured, active.options, hooks
        );
    }
    active.hooks.list_units(&active);
    active.view_radar.refresh(active.view_radar.context, active.game);
}

/// A typed poster request while it is carried out.
struct PosterRequest {
    Setup& state;
    const ui::console::CommandLine& line;
    std::string folder{};
};

/// The request a poster callback serves.
PosterRequest& poster_request(void* context) {
    return *static_cast<PosterRequest*>(context);
}

/// Writes the poster named by the typed width and height.
void write_console_poster(void* owner, const ui::console::CommandLine* line) {
    auto& active = match(owner);
    if (!line || !active.software || !active.battle_map)
        return;
    PosterRequest request{active, *line};
    present::view::ScreenshotHooks hooks{};
    hooks.context = &request;
    hooks.integer = [](void* context,
                       const sim::ai::profile::ProfileTokens&,
                       int32_t index,
                       int32_t fallback) {
        return ui::console::console_get_token_int(poster_request(context).line, index, fallback);
    };
    hooks.word = [](void* context,
                    const sim::ai::profile::ProfileTokens&,
                    int32_t index,
                    const char* fallback) {
        return ui::console::console_get_token(poster_request(context).line, index, fallback);
    };
    // Posters go with the player's other screenshots until a film folder is chosen.
    hooks.create_directories = [](void* context, const char* path) {
        auto& asked = poster_request(context);
        auto& folder = asked.folder;
        folder = asked.state.game.base_dir[0]
                     ? path
                     : oa::platform::path_to_generic_utf8(asked.state.screenshots);
        std::replace(folder.begin(), folder.end(), '\\', '/');
        std::error_code error;
        std::filesystem::create_directories(oa::platform::path_from_utf8(folder), error);
    };
    hooks.write_tiled_bmp = [](void* context,
                               const char*,
                               const char* prefix,
                               int32_t x,
                               int32_t z,
                               int32_t width,
                               int32_t height) {
        const auto& asked = poster_request(context);
        write_poster_tiles(asked.state, asked.folder, prefix, {x, z, width, height});
    };
    const auto& tokens = reinterpret_cast<const sim::ai::profile::ProfileTokens&>(line->tokens);
    present::view::render_write_screenshot(
        active.game,
        tokens,
        active.game.view_columns,
        active.game.view_rows,
        active.display,
        {.seconds = elapsed},
        hooks
    );
}

/// Adds mana to each selected unit, up to that unit's own maximum.
void fill_console_mana(void* owner) {
    auto& active = match(owner);
    std::array<KingdomsUnit*, 256> store{};
    sim::spells::SelectedList selected{store.data(), static_cast<uint32_t>(store.size()), 0};
    sim::spells::ManaHooks hooks{};
    hooks.context = &active;
    hooks.collect = [](void* context, sim::spells::SelectedList& list) {
        visit_selected(match(context), [&](KingdomsUnit& unit) {
            sim::spells::append_selected_unit(list, &unit);
        });
    };
    hooks.add_mana = [](void* context, KingdomsUnit& unit, float amount) {
        sim::core::commands::util_add_clamped_to_cap(unit, amount);
        const float current = unit.mana_current;
        const float most = unit.mana_max;
        *match(context).report << "Unit slot " << unit.slot_index << " mana " << current << '/'
                               << most << '\n';
    };
    sim::spells::fill_selected_mana(selected, hooks);
}

/// Focuses the console edit so its caret and text are drawn.
void focus_console_edit(Setup& state) {
    auto* menu = state.console_line.menu.get();
    if (!menu)
        return;
    for (std::size_t index = 0; index < state.console_line.root.children.size(); ++index) {
        auto* edit = menu->single_edit(index);
        if (!edit)
            continue;
        edit->window.active = 1;
        edit->repeat_on = 1;
        edit->scrolls = 1;
        edit->repeat_gated = 0;
        return;
    }
}

/// The dialog operations the console key routine reaches.
/// Carries out a .mute or .unmute line (ui.player-mute), which is not sent.
///
/// @param[in,out] state the match
/// @param line the line typed
/// @return true when it was one, its answer in the messages
bool take_mute_line(Setup& state, std::string_view line) {
    if (!state.view_hacks.player_mute.enabled)
        return false;
    std::array<std::string, OA_KINGDOMS_PLAYER_COUNT> names{};
    for (std::size_t seat = 0; seat < names.size(); ++seat)
        if (const auto& player = state.game.players[seat]; player.occupied)
            names[seat] = player.name;
    const auto answer = oa::ui::player_mutes::run_mute_line(line, names, state.mutes);
    if (!answer)
        return false;
    constexpr uint8_t always_shown = 8, no_sender = OA_KINGDOMS_PLAYER_COUNT;
    const auto& pieces = state.pieces.hooks;
    for (const auto& shown : *answer) {
        pieces.post_text(pieces.context, shown.c_str(), always_shown, 0, no_sender);
        *state.report << "Mute line answered: " << shown << '\n';
    }
    return true;
}

ui::console::DialogHooks console_dialog_hooks(Setup& state) {
    ui::console::DialogHooks hooks{};
    hooks.context = &state;
    hooks.edit_text = [](void* context, oa_ref32) -> const char* {
        auto& active = match(context);
        if (!active.console_line.menu)
            return nullptr;
        active.console_line.typed = active.console_line.menu->edit_text();
        return active.console_line.typed.c_str();
    };
    hooks.close_edit = [](void* context, ui::console::ConsoleDialog* dialog) -> int32_t {
        auto& active = match(context);
        if (dialog) {
            dialog->editing = 0;
            dialog->edit = 0;
        }
        active.console_line.menu.reset();
        active.console_line.typed.clear();
        *active.report << "Console line closed at tick " << active.game.sim_tick << ".\n";
        return 1;
    };
    hooks.dispatch_command = [](void* context, const char* text, int32_t) -> int32_t {
        auto& active = match(context);
        // A typed battle command uses the same desktop a key binding installs.
        BattleGesture input(active);
        const ui::console::CommandDesktop lent(active.commands.state, input.desktop);
        const auto mask = ui::console::console_exec_typed_line(active.commands.state, text, 0);
        float level = 0;
        float cap = 0;
        const auto seat = active.game.local_seat;
        if (seat < OA_KINGDOMS_PLAYER_RECORD_COUNT) {
            const auto ref = active.game.players[seat].float_object;
            if (ref > 0 && ref <= active.pools.size()) {
                level = active.pools[ref - 1].level;
                cap = active.pools[ref - 1].cap;
            }
        }
        char written[160];
        std::snprintf(
            written,
            sizeof written,
            "Console command %s mask %u pool %.9g/%.9g",
            text ? text : "",
            static_cast<unsigned>(mask),
            static_cast<double>(level),
            static_cast<double>(cap)
        );
        *active.report << written << '\n';
        return static_cast<int32_t>(mask);
    };
    hooks.send_line = [](void* context,
                         KingdomsPlayer* player,
                         std::span<const uint8_t, 10> recipients,
                         const char* text,
                         int32_t kind,
                         int32_t) {
        auto& active = match(context);
        if (text && (take_mute_line(active, text) || take_camera_line(active, text) ||
                     take_vote_line(active, text)))
            return;
        uint8_t seat = active.game.local_seat;
        if (player) {
            const auto index = player - active.game.players;
            if (index >= 0 && index < OA_KINGDOMS_PLAYER_COUNT)
                seat = static_cast<uint8_t>(index);
        }
        if (text && seat == active.game.local_seat &&
            (!say_take_command(active, text) || !say_base_command(active, text)))
            return;
        records::DirectedHooks directed{};
        directed.context = &active;
        directed.report = [](void* owner, std::string_view line) {
            auto& state = match(owner);
            return netgame::match_status::net_submit_chat_report(
                state.game, state.reports, line, {}
            );
        };
        records::net_send_selected_chat(
            active.session,
            seat,
            recipients,
            text ? text : "",
            static_cast<uint8_t>(kind),
            nullptr,
            directed
        );
    };
    hooks.focus_edit = [](void* context, oa_ref32) { focus_console_edit(match(context)); };
    hooks.other_key = [](void*,
                         ui::console::ConsoleDialog*,
                         const ui::console::ConsoleKeyEvent*) -> int32_t { return 0; };
    return hooks;
}

} // namespace

namespace match_calls {

void change_speed(Setup& state, int32_t speed, bool shown) {
    const auto& seat = state.game.players[state.game.local_seat];
    if (seat.occupied && seat.player_info &&
        (player_info(&state, seat.player_info)->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) &&
        !state.recorded)
        return;
    auto hooks = speed_hooks(state);
    if (shown)
        hooks.post_text = [](void*, const char*, uint32_t, uint32_t, uint8_t) {};
    records::net_send_speed(state.delivery, state.speed, speed, true, hooks);
    *state.report << "Game speed " << state.speed.target << " at tick " << state.game.sim_tick
                  << ".\n";
}

std::optional<oa::sim::speed::Range> game_speed_range(const Setup& state) {
    const auto& rule = state.mod_rules.console.game_speed_range;
    if (!rule.enabled)
        return std::nullopt;
    return state.speed_lock ? state.speed_lock : oa::sim::speed::range_of(rule);
}

void take_speed_lock_line(Setup& state, uint8_t seat, std::string_view line) {
    namespace speed = oa::sim::speed;
    const auto& rule = state.mod_rules.console.game_speed_range;
    if (!rule.enabled || !rule.syncon || seat >= OA_KINGDOMS_PLAYER_COUNT ||
        (state.room && state.room->host_seat() != seat))
        return;
    // A chat line starts with the name of the player who typed it.
    constexpr std::string_view separator = ": ";
    const std::string_view name = state.game.players[seat].name;
    if (!line.starts_with(name) || !line.substr(name.size()).starts_with(separator))
        return;
    const std::string typed(line.substr(name.size() + separator.size()));
    const auto asked = speed::read_lock_line(typed.c_str());
    if (asked.request == speed::LockRequest::none)
        return;
    state.speed_lock.reset();
    if (asked.request == speed::LockRequest::lock)
        state.speed_lock = speed::locked(speed::range_of(rule), asked.low, asked.high);
    *state.report << "Speed " << (state.speed_lock ? "locked" : "unlocked") << " at tick "
                  << state.game.sim_tick << ".\n";
    const auto range = *game_speed_range(state);
    if (state.speed.target < range.slowest || state.speed.target > range.fastest)
        change_speed(state, state.speed.target, false);
}

records::SpeedHooks speed_hooks(Setup& state) {
    records::SpeedHooks hooks{};
    hooks.context = &state;
    hooks.range = game_speed_range(state);
    hooks.online_speed_fixed = [](void* owner) { return match(owner).online_speed_fixed; };
    hooks.mission_kind = [](void* owner) {
        auto& active = match(owner);
        return active.hooks.session_kind(owner, active.game.mission);
    };
    hooks.lookup_text = [](void* owner, const char* key) -> const char* {
        auto& pieces = match(owner).pieces.hooks;
        return pieces.lookup_text(pieces.context, key);
    };
    hooks.post_text =
        [](void* owner, const char* line, uint32_t kind, uint32_t code, uint8_t seat) {
            auto& pieces = match(owner).pieces.hooks;
            pieces.post_text(pieces.context, line, kind, code, seat);
        };
    return hooks;
}

bool console_line_open(const Setup& state) {
    return state.console.editing != 0 && state.console_line.menu != nullptr;
}

void open_console_line(Setup& state) {
    if (state.network_box() || state.pause_menu)
        return;
    if (console_line_open(state)) {
        focus_console_edit(state);
        return;
    }
    if (!state.software || !state.catalogue.files)
        throw std::runtime_error("The console line has no battle picture.");
    choose_battle_recipients(state);
    auto& line = state.console_line;
    line.typed.clear();
    if (auto problem = read_panel(*state.catalogue.files, "console", line.root); !problem.empty())
        throw std::runtime_error(problem);
    const int32_t desktop = state.software->frame.height();
    const int32_t y = ui::console::console_dialog_bottom_y(desktop, line.root.height);
    shift_widget(line.root, -line.root.x, y - line.root.y);
    line.menu = std::make_unique<MenuInput>(line.root);
    focus_console_edit(state);
    if (!line.menu->single_edit(0) && line.root.children.size() == 1)
        throw std::runtime_error("Console.gui has no ConsoleString edit.");
    bool found = false;
    for (std::size_t index = 0; index < line.root.children.size(); ++index)
        found = found || line.menu->single_edit(index) != nullptr;
    if (!found)
        throw std::runtime_error("Console.gui has no ConsoleString edit.");
    state.console.edit = 1;
    state.console.editing = 1;
    state.console.window.left = line.root.x;
    state.console.window.top = line.root.y;
    state.console.window.width = line.root.width;
    state.console.window.height = line.root.height;
    *state.report << "Console line at " << line.root.x << ',' << line.root.y << " size "
                  << line.root.width << 'x' << line.root.height << '\n';
}

void type_console_line(Setup& state, std::string_view text) {
    if (!console_line_open(state))
        return;
    for (const char byte : text) {
        const auto ch = static_cast<unsigned char>(byte);
        const auto before = state.console_line.keys.frame_rate;
        const auto profile = state.game.phase_timer.phase_marks;
        (void)ui::console::console_handle_display_key(
            state.console_line.keys, state.game.phase_timer, ch
        );
        if (!before && state.console_line.keys.frame_rate)
            *state.report << "Frame rate meter on\n";
        if (!profile && state.game.phase_timer.phase_marks)
            *state.report << "Profile meters on\n";
    }
    for (const auto key : ui::gui::letter_keys(text)) {
        MenuEvent typed;
        typed.kind = MenuEvent::Kind::key;
        typed.key = key;
        state.console_line.menu->handle(typed);
    }
}

void submit_console_line(Setup& state) {
    if (!console_line_open(state))
        return;
    ui::console::ConsoleKeyEvent event{};
    event.code = menu_keys::enter;
    (void)ui::console::console_handle_dialog_keys(
        state.console, event, state.game, console_dialog_hooks(state)
    );
}

void close_console_line(Setup& state) {
    if (!console_line_open(state))
        return;
    ui::console::ConsoleKeyEvent event{};
    event.code = menu_keys::escape;
    (void)ui::console::console_handle_dialog_keys(
        state.console, event, state.game, console_dialog_hooks(state)
    );
}

void bind_full_map_option(Setup& setup) {
    bind_command(setup, "fsr", switch_full_map);
}

void bind_player_options(Setup& setup) {
    namespace console = ui::console;
    bind_command(
        setup, "Kingdoms", [](console::CommandContext& command, const console::CommandLine& line) {
            auto& extra = match(command.hooks.context).extra_settings;
            sim::combat::EffectLabels labels{};
            labels.count = line.tokens.count;
            for (int32_t i = 0; i < labels.count && i < labels.capacity; ++i)
                labels.entry[i] = console::console_get_token(line, i, "");
            sim::combat::sim_command_bluefire_reload(
                labels, extra.corpse_allowed_frozen_bluefire_reloadtime
            );
        }
    );
    bind_command(
        setup, "Logo", [](console::CommandContext& command, const console::CommandLine& line) {
            namespace commands = sim::core::commands;
            auto& state = match(command.hooks.context);
            auto tokens = line;
            commands::ConsoleHooks hooks{};
            hooks.context = &tokens;
            hooks.token_int = [](void* source,
                                 const commands::ConsoleCommand&,
                                 int32_t index,
                                 int32_t fallback) noexcept {
                return console::console_get_token_int(
                    *static_cast<const console::CommandLine*>(source), index, fallback
                );
            };
            records::net_set_slot_logo(
                state.session, {line.tokens.count}, hooks, state.active_types.pictures.memory
            );
        }
    );
    bind_command(
        setup, "FogColor", [](console::CommandContext& command, const console::CommandLine& line) {
            auto& picture = match(command.hooks.context).terrain.shroud.picture;
            if (!picture)
                return;
            auto tokens = line;
            sim::map::SearchHooks hooks{};
            hooks.context = &tokens;
            hooks.token_int = [](void* source, int32_t index, int32_t fallback) {
                return console::console_get_token_int(
                    *static_cast<const console::CommandLine*>(source), index, fallback
                );
            };
            sim::map::map_set_tint_rgb(line.tokens.count, picture->shroud, hooks);
        }
    );
    bind_command(
        setup, "sing", [](console::CommandContext& command, const console::CommandLine& line) {
            sim::orders::SeatEnv env{};
            env.hooks.context = command.hooks.context;
            env.hooks.token_count = [](void*, void* source) {
                return static_cast<const console::CommandLine*>(source)->tokens.count;
            };
            env.hooks.token_text = [](void*, void* source, int32_t index, const char* fallback) {
                return console::console_get_token(
                    *static_cast<const console::CommandLine*>(source), index, fallback
                );
            };
            env.hooks.store_category = [](void* owner, const char* name) {
                auto& state = match(owner);
                audio::sound::audio_store_sound_category(state.sounds, name, state.order_voice);
            };
            auto tokens = line;
            sim::orders::sim_command_order_token(&tokens, env);
        }
    );
    bind_command(
        setup, "MusicPlay", [](console::CommandContext& command, const console::CommandLine& line) {
            auto& state = match(command.hooks.context);
            state.sound_device->play_track(state.game, line);
        }
    );
    bind_command(setup, "BPS", [](console::CommandContext& command, const console::CommandLine&) {
        match(command.hooks.context).battle.display.traffic ^= 1u;
    });
    bind_command(
        setup,
        "LightRange",
        [](console::CommandContext& command, const console::CommandLine& line) {
            auto& state = match(command.hooks.context);
            struct Lighting {
                const console::CommandLine& words;
                oa::present::ModelPolicy& policy;
            } light{line, state.profile.rules.model};
            ui::hud::BattleHooks hooks{};
            hooks.context = &light;
            hooks.token = [](void* owner, int32_t index, int32_t fallback) {
                return console::console_get_token_int(
                    static_cast<Lighting*>(owner)->words, index, fallback
                );
            };
            hooks.shades = [](void* owner, int32_t ambient, int32_t diffuse) {
                constexpr int32_t last_row = 31;
                // Refuse a range that could index outside the shade table.
                if (ambient < 0 || ambient > last_row || diffuse < -ambient)
                    return;
                auto& policy = static_cast<Lighting*>(owner)->policy;
                policy.ambient = ambient;
                policy.light_scale = static_cast<float>(std::min(diffuse, last_row - ambient));
            };
            ui::hud::ui_hud_store_shade_pair(state.active_types.pictures.memory, hooks);
        }
    );
}

void bind_stats_command(Setup& state) {
    namespace console = ui::console;
    auto& row = bind_command(
        state, "stats", [](console::CommandContext& command, const console::CommandLine& line) {
            if (command.developer)
                console::console_set_stats(command, line);
            else
                toggle_frame_stats(
                    match(command.hooks.context), console::console_get_token_int(line, 1, -1)
                );
        }
    );
    // The original keeps the word for its developers, whose class no player's
    // line has. As an option any player may type it.
    row.mask |= oa::ui::services::command_class::option;
}

void bind_profile(Setup& setup) {
    namespace profile = sim::ai::profile;
    namespace console = ui::console;
    console::core_register_status_labels(setup.labels, setup.commands);
    auto& commands = setup.commands.state.hooks;
    // One clock serves every owner that adds to the profile bars.
    setup.env.phase = setup.hooks.phase = setup.status.clock = profile_clock(setup);
    commands.context = &setup;
    commands.line_of_sight = apply_console_los;
    commands.mapping = apply_console_mapping;
    commands.reveal = apply_console_reveal;
    commands.refresh_radar = reveal_console_radar;
    commands.poster = write_console_poster;
    commands.fill_mana = fill_console_mana;
    commands.apply = [](void*, ui::frontend::messages::InterfaceSettings&, int32_t, int32_t) {};
    commands.selected = [](void* owner) -> std::span<KingdomsUnit* const> {
        static std::array<KingdomsUnit*, 256> store{};
        std::size_t count = 0;
        visit_selected(match(owner), [&](KingdomsUnit& unit) {
            if (count < store.size())
                store[count++] = &unit;
        });
        return {store.data(), count};
    };
    commands.run_binding = [](void* owner, int32_t code) {
        auto& active = match(owner);
        console::console_exec_key_binding(active.commands.state, active.keys, code);
    };
    commands.cheats = [](void* owner, const KingdomsMatchSettings& rules) {
        auto& active = match(owner);
        return console::console_effective_cheats(active.game, rules, active.selected.header);
    };
    commands.pop_key = [](void* owner) { return std::exchange(match(owner).pending_key, 0); };
    commands.show_dialog = [](void* owner, KingdomsGame&) {
        auto& active = match(owner);
        if (console_line_open(active))
            focus_console_edit(active);
        else
            open_console_line(active);
    };
    commands.parse_mask = [](void* owner, console::UnitMask& mask, const char* text) -> int32_t {
        auto& state = match(owner);
        return defs::defs_or_name_into_bitset(
            mask.word, text, state.types, state.active_types.categories
        );
    };
    commands.weight =
        [](void* owner, int32_t seat, const console::UnitMask& mask, float factor, int32_t lock) {
            using Weights = profile::ProfileEntries<uint8_t>;
            auto& storage = match(owner).picture_storage.at(static_cast<std::size_t>(seat));
            Weights rows{storage.weight_percent, storage.weight_locked};
            oa::sim::ai_shared::scale_weights<Weights, Weights>(
                rows,
                static_cast<uint32_t>(rows.values.size()),
                lock != 0,
                factor,
                [&](uint32_t type) { return profile_member(mask, type); },
                oa::base::game_math::truncate_low32
            );
        };
    commands.limit =
        [](void* owner, int32_t seat, const console::UnitMask& mask, int32_t value, int32_t lock) {
            using Limits = profile::ProfileEntries<uint32_t>;
            auto& storage = match(owner).picture_storage.at(static_cast<std::size_t>(seat));
            Limits rows{storage.limits, storage.limit_locked};
            oa::sim::ai_shared::store_limits<Limits, Limits>(
                rows,
                static_cast<uint32_t>(rows.values.size()),
                lock != 0,
                value,
                [&](uint32_t type) { return profile_member(mask, type); }
            );
        };
    auto& hooks = setup.load.profile;
    hooks.context = &setup;
    hooks.mission_string = [](void* owner, oa_ref32 mission, int32_t slot) {
        auto& state = match(owner);
        if (!mission || mission != state.game.mission)
            records::not_implemented("profile mission");
        return scenario::mission_units::sim_mission_string(state.selected, slot);
    };
    hooks.load_file = [](void* owner, const char* path, int32_t& size) -> const char* {
        auto& state = match(owner);
        size = -1;
        if (!path || !*path)
            return nullptr;
        state.profile_file = state.catalogue.files->read_if_present(path);
        if (!state.profile_file)
            return nullptr;
        const auto& data = state.profile_file->bytes;
        if (data.size() > static_cast<std::size_t>(INT32_MAX))
            records::not_implemented("profile size");
        size = static_cast<int32_t>(data.size());
        return data.empty() ? "" : reinterpret_cast<const char*>(data.data());
    };
    hooks.clear_tokens = [](void*, profile::ProfileTokens& tokens) {
        console::CommandLine line{std::bit_cast<console::TokenRecord>(tokens)};
        console::console_clear_tokens(line);
        tokens = std::bit_cast<profile::ProfileTokens>(line.tokens);
    };
    hooks.exec_script = [](void* owner,
                           const char* text,
                           int32_t size,
                           const profile::ProfileTokens& tokens,
                           uint32_t mask) {
        auto& state = match(owner);
        const console::CommandLine caller{std::bit_cast<console::TokenRecord>(tokens)};
        const auto result = console::console_exec_script(
            state.commands.state, {text, static_cast<std::size_t>(size)}, caller, mask
        );
        state.profile_file.reset();
        return result;
    };
    hooks.apply_weights = [](void* owner, uint32_t seat) {
        auto& state = match(owner);
        downloadable_profile(state, state.picture_storage.at(seat).weight_locked);
    };
    hooks.apply_limits = [](void* owner, uint32_t seat) {
        auto& state = match(owner);
        downloadable_profile(state, state.picture_storage.at(seat).limit_locked);
    };
    bind_selection_filters(setup);
}

/// Attaches the battle's command bodies once the unit rows exist.
///
/// Session setup runs bind_profile before the mission-start service registers
/// those rows, so a lookup by name here is the first one that can succeed.
void bind_battle_commands(Setup& setup) {
    namespace console = ui::console;
    namespace knowledge = sim::ai::knowledge;
    start_rule_state(setup);
    bind_command(setup, "UnitCommand", battle_unit_command);
    bind_command(
        setup, "CreateSquad", battle_numbered_command<knowledge::sim_command_create_squad>
    );
    bind_command(
        setup, "RetrieveSquad", battle_numbered_command<knowledge::sim_command_select_squad>
    );
    bind_command(
        setup, "RetrieveSquadAdd", battle_numbered_command<knowledge::sim_command_add_squad>
    );
    bind_command(
        setup, "MapBookmarkStore", battle_numbered_command<present::view::sim_command_select_group>
    );
    bind_command(
        setup,
        "MapBookmarkRetrieve",
        [](console::CommandContext& command, const console::CommandLine& line) {
            auto& active = match(command.hooks.context);
            const auto hooks = numbered_command_hooks(command);
            const present::view::SavedViewPlace place{
                &active, [](void* context, int32_t x, int32_t z) {
                    auto& state = *static_cast<Setup*>(context);
                    present::view::render_clear_view_focus(state.game);
                    if (state.camera)
                        state.camera->set_position(x, z);
                    else
                        present::view::render_set_view_or_target(
                            state.game, x, z, 0, state.view_radar
                        );
                }
            };
            auto tokens = line;
            present::view::sim_command_recall_saved_view(&tokens, active.game, hooks, place);
        }
    );
    bind_command(setup, "FullScreenRadar", switch_full_map);
    bind_command(setup, "ToggleDamageBars", console::console_toggle_damage_bars);
    bind_command(setup, "ClearChat", console::console_clear_chat);
    bind_command(setup, "SelectUnits", console::console_select_units);
    bind_command(setup, "SelectUnitsAdd", console::console_select_units_add);
    bind_command(setup, "SelectUnitsOnScreen", console::console_select_units_on_screen);
    bind_command(setup, "SelectUnitsOnScreenAdd", console::console_select_units_on_screen_add);
    bind_command(
        setup, "SelectAllUnitsSelectedType", console::console_select_all_units_selected_type
    );
    bind_command(
        setup,
        "SelectUnitsOnScreenSelectedType",
        console::console_select_units_on_screen_selected_type
    );
    bind_command(setup, "SelectAllUnits", console::console_select_all_units);
    bind_command(
        setup, "F2Menu", [](console::CommandContext& command, const console::CommandLine&) {
            auto& active = match(command.hooks.context);
            // A network box keeps the menu it covers, or opens none.
            if (active.network_box())
                return;
            auto& root = active.pause_root;
            root = formats::gui::Widget{};
            const auto* screen = active.chapter ? "f2menusingleplayer"
                                 : active.room  ? "f2menumultiplayer"
                                                : "f2menuskirmish";
            if (auto problem = read_panel(*active.catalogue.files, screen, root); !problem.empty())
                throw std::runtime_error(problem);
            const auto left = root.x;
            const auto top = root.y;
            active.pause_menu = active.battle_controls->open_battle_menu(
                root,
                active.game,
                active.rules,
                *command.desktop,
                active.software->frame,
                BattleMenuButtons{
                    .save = !active.room,
                    .load = !active.room,
                    .diplomacy = diplomacy_opens(active),
                    .control = may_control(active)
                }
            );
            if (active.pause_menu) {
                active.pause_shift = {root.x - left, root.y - top};
                active.pause_menu->update_battle_hold(
                    *active.battle_controls,
                    *command.desktop,
                    active.hooks.session_kind(&active, active.game.mission)
                );
                *active.report << "F2Menu at " << root.x << ',' << root.y << " opened at tick "
                               << active.game.sim_tick << ".\n";
            }
        }
    );
    bind_command(
        setup, "TrackUnit", [](console::CommandContext& command, const console::CommandLine&) {
            render_cycle_focus_unit(command, false);
        }
    );
    bind_command(
        setup,
        "TrackUnitReverse",
        [](console::CommandContext& command, const console::CommandLine&) {
            render_cycle_focus_unit(command, true);
        }
    );
    bind_command(setup, "SelfDestruct", battle_self_destruct);
    bind_command(
        setup,
        "MoveToLastReport",
        [](console::CommandContext& command, const console::CommandLine&) {
            move_to_last_report(command);
        }
    );
    bind_command(
        setup, "MoveToNextUnit", [](console::CommandContext& command, const console::CommandLine&) {
            move_to_next_unit(command);
        }
    );
    bind_command(
        setup, "NetScorecard", [](console::CommandContext& command, const console::CommandLine&) {
            constexpr uint16_t scorecard_shown = 0x8;
            auto& active = match(command.hooks.context);
            active.game.link_flags =
                static_cast<uint16_t>(active.game.link_flags ^ scorecard_shown);
            *active.report << "Scorecard "
                           << ((active.game.link_flags & scorecard_shown) ? "on" : "off")
                           << " at tick " << active.game.sim_tick << ".\n";
        }
    );
    bind_command(
        setup, "UnitInfo", [](console::CommandContext& command, const console::CommandLine&) {
            open_unit_info(match(command.hooks.context));
        }
    );
    bind_command(
        setup, "DiplomacyMenu", [](console::CommandContext& command, const console::CommandLine&) {
            open_diplomacy(match(command.hooks.context));
        }
    );
    bind_command(
        setup, "Briefing", [](console::CommandContext& command, const console::CommandLine&) {
            auto& active = match(command.hooks.context);
            active.requested = BattleAction::information;
            *active.report << "Briefing at tick " << active.game.sim_tick << ".\n";
        }
    );
    bind_command(
        setup, "IncreaseSpeed", [](console::CommandContext& command, const console::CommandLine&) {
            battle_step_speed(command, 1);
        }
    );
    bind_command(
        setup, "DecreaseSpeed", [](console::CommandContext& command, const console::CommandLine&) {
            battle_step_speed(command, -1);
        }
    );
    bind_command(
        setup, "TogglePause", [](console::CommandContext& command, const console::CommandLine&) {
            records::net_broadcast_pause_toggle(*command.session);
            auto& active = match(command.hooks.context);
            *active.report << ((active.game.pause_bit & OA_KINGDOMS_PAUSE_BIT) ? "Paused"
                                                                               : "Resumed")
                           << " at tick " << active.game.sim_tick << ".\n";
        }
    );
}

} // namespace match_calls

bool battle_console_open(const LiveBattle& battle) {
    return battle.state && console_line_open(*battle.state);
}

bool battle_takes_text(const LiveBattle& battle) {
    return battle_console_open(battle) || (battle.state && whiteboard_text_open(*battle.state));
}

int32_t battle_console_height(const LiveBattle& battle) {
    return battle_console_open(battle) ? battle.state->console_line.root.height : 0;
}

} // namespace oa::kingdoms::app
