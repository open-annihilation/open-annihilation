// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's console commands and keys: selection filters, speed, sharing,
// diplomacy, cycling through units, and the player's command profile.

#include "match_setup.hpp"

namespace oa::kingdoms::app {

namespace {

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
        return ui::hud::recall_squad(*active.desktop, static_cast<uint32_t>(slot), additive != 0);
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

/// Binds category filters to the definitions and selection of this match.
void bind_selection_filters(Setup& setup) {
    namespace console = ui::console;
    constexpr size_t select_units = 6, add_units = 7, matching_units = 9, visible_units = 10,
                     add_visible = 11, matching_visible = 12;
    auto& handlers = setup.commands.handlers;
    handlers[select_units] = console::console_select_units;
    handlers[add_units] = console::console_select_units_add;
    handlers[visible_units] = console::console_select_units_on_screen;
    handlers[add_visible] = console::console_select_units_on_screen_add;
    handlers[matching_units] = console::console_select_all_units_selected_type;
    handlers[matching_visible] = console::console_select_units_on_screen_selected_type;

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

/// Gives the selected local units to a seat whose setup is not marked open:
/// each one that is not being built, carried or carrying, and whose type may
/// change sides.
void battle_share_units(Setup& state, uint8_t seat) {
    constexpr uint32_t building_mask = 3, building = 2, keeps_side = 0x40000;
    auto& target = state.game.players[seat];
    if (target.occupied &&
        (player_info(&state, target.player_info)->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0)
        return;
    int32_t given = 0;
    visit_selected(state, [&](KingdomsUnit& unit) {
        const auto& def = state.definitions.at(unit.def);
        if ((unit.flags & building_mask) != building && unit.chain == 0 && unit.carrier == 0 &&
            (def.capability_flags & keeps_side) == 0) {
            (void)convert_unit(&state, unit, target, 0);
            ++given;
        }
    });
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

/// Opens the diplomacy dialog in a network battle; any other battle has none.
void battle_open_diplomacy(ui::console::CommandContext& command) {
    constexpr int32_t network = 3;
    auto& state = match(command.hooks.context);
    if (state.hooks.session_kind(&state, state.game.mission) != network || state.diplomacy)
        return;
    if (!state.console_recipients) {
        // The recipients start as building the console chooses them.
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
    DiplomacyServices services{};
    services.context = &state;
    services.info = [](void* owner, oa_ref32 ref) -> KingdomsPlayerInfo& {
        return *player_info(owner, ref);
    };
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
        battle_screen_area(state).x2 - battle_screen_area(state).x1,
        state.game,
        state.console,
        services,
        problem
    );
    if (!state.diplomacy)
        throw std::runtime_error(problem);
    *state.report << "Diplomacy opened at tick " << state.game.sim_tick << ". "
                  << state.diplomacy->describe() << '\n';
}

/// Raises or lowers the game speed by one step and tells the other players.
///
/// Nothing changes while both developer switches are on, or when the local
/// seat's player record is marked open. The speed stays within 0 through 20.
void battle_step_speed(ui::console::CommandContext& command, int32_t step) {
    constexpr int32_t slowest = 0, fastest = 20;
    auto& state = match(command.hooks.context);
    if (command.developer && command.breaks)
        return;
    const auto& seat = state.game.players[state.game.local_seat];
    if (seat.occupied && seat.player_info &&
        (player_info(&state, seat.player_info)->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) &&
        !state.recorded)
        return;
    const int32_t target = state.speed.target;
    if (step > 0 ? target >= fastest : target <= slowest)
        return;
    records::net_send_speed(*command.session, state.speed, target + step, true, speed_hooks(state));
    *state.report << "Game speed " << state.speed.target << " at tick " << state.game.sim_tick
                  << ".\n";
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

} // namespace

namespace match_calls {

records::SpeedHooks speed_hooks(Setup& state) {
    records::SpeedHooks hooks{};
    hooks.context = &state;
    // The engine never starts from an online launch that fixes the speed.
    hooks.online_speed_fixed = [](void*) { return false; };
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

void bind_profile(Setup& setup) {
    namespace profile = sim::ai::profile;
    namespace console = ui::console;
    setup.labels.register_orders();
    console::register_profile_commands(setup.commands);
    auto& commands = setup.commands.state.hooks;
    commands.context = &setup;
    commands.run_binding = [](void* owner, int32_t code) {
        auto& active = match(owner);
        console::console_exec_key_binding(active.commands.state, active.keys, code);
    };
    commands.cheats = [](void* owner, const KingdomsMatchSettings& rules) {
        auto& active = match(owner);
        return console::console_effective_cheats(active.game, rules, active.selected.header);
    };
    commands.pop_key = [](void* owner) { return std::exchange(match(owner).pending_key, 0); };
    constexpr size_t unit_command = 0, toggle_pause = 1, select_all = 8;
    setup.commands.handlers[unit_command] = battle_unit_command;
    namespace knowledge = sim::ai::knowledge;
    constexpr size_t create_squad = 2, recall_squad = 3, add_squad = 4;
    setup.commands.handlers[create_squad] =
        battle_numbered_command<knowledge::sim_command_create_squad>;
    setup.commands.handlers[recall_squad] =
        battle_numbered_command<knowledge::sim_command_select_squad>;
    setup.commands.handlers[add_squad] = battle_numbered_command<knowledge::sim_command_add_squad>;
    constexpr size_t store_view = 15, recall_view = 16;
    setup.commands.handlers[store_view] =
        battle_numbered_command<present::view::sim_command_select_group>;
    setup.commands.handlers[recall_view] = [](console::CommandContext& command,
                                              const console::CommandLine& line) {
        auto& active = match(command.hooks.context);
        const auto hooks = numbered_command_hooks(command);
        const present::view::SavedViewPlace place{
            &active, [](void* context, int32_t x, int32_t z) {
                auto& state = *static_cast<Setup*>(context);
                present::view::render_clear_view_focus(state.game);
                if (state.camera)
                    state.camera->set_position(x, z);
                else
                    present::view::render_set_view_or_target(state.game, x, z, 0, state.view_radar);
            }
        };
        auto tokens = line;
        present::view::sim_command_recall_saved_view(&tokens, active.game, hooks, place);
    };
    constexpr size_t toggle_damage_bars = 19, f2_menu = 21, clear_chat = 27;
    setup.commands.handlers[toggle_damage_bars] = console::console_toggle_damage_bars;
    setup.commands.handlers[clear_chat] = console::console_clear_chat;
    setup.commands.handlers[f2_menu] = [](console::CommandContext& command,
                                          const console::CommandLine&) {
        auto& active = match(command.hooks.context);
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
            !active.room,
            !active.room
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
    };
    bind_selection_filters(setup);
    setup.commands.handlers[select_all] = console::console_select_all_units;
    constexpr size_t track_unit = 13, track_back = 14;
    setup.commands.handlers[track_unit] = [](console::CommandContext& command,
                                             const console::CommandLine&) {
        render_cycle_focus_unit(command, false);
    };
    setup.commands.handlers[track_back] = [](console::CommandContext& command,
                                             const console::CommandLine&) {
        render_cycle_focus_unit(command, true);
    };
    constexpr size_t self_destruct = 5, last_report = 17, next_unit = 18, scorecard = 26,
                     faster = 28, slower = 29;
    setup.commands.handlers[self_destruct] = battle_self_destruct;
    setup.commands.handlers[last_report] = [](console::CommandContext& command,
                                              const console::CommandLine&) {
        move_to_last_report(command);
    };
    setup.commands.handlers[next_unit] = [](console::CommandContext& command,
                                            const console::CommandLine&) {
        move_to_next_unit(command);
    };
    setup.commands.handlers[scorecard] = [](console::CommandContext& command,
                                            const console::CommandLine&) {
        constexpr uint16_t scorecard_shown = 0x8;
        auto& active = match(command.hooks.context);
        active.game.link_flags = static_cast<uint16_t>(active.game.link_flags ^ scorecard_shown);
        *active.report << "Scorecard "
                       << ((active.game.link_flags & scorecard_shown) ? "on" : "off") << " at tick "
                       << active.game.sim_tick << ".\n";
    };
    constexpr size_t diplomacy = 22;
    setup.commands.handlers[diplomacy] = [](console::CommandContext& command,
                                            const console::CommandLine&) {
        battle_open_diplomacy(command);
    };
    constexpr size_t briefing = 23;
    setup.commands.handlers[briefing] = [](console::CommandContext& command,
                                           const console::CommandLine&) {
        // A mission with a briefing shows its game information, in a network
        // game only while map scripts are switched off.
        constexpr int32_t network = 3;
        auto& active = match(command.hooks.context);
        if (!active.selected.briefing)
            return;
        if (active.hooks.session_kind(&active, active.game.mission) == network &&
            !active.rules.disable_map_script)
            return;
        active.requested = BattleAction::information;
        *active.report << "Briefing at tick " << active.game.sim_tick << ".\n";
    };
    setup.commands.handlers[faster] = [](console::CommandContext& command,
                                         const console::CommandLine&) {
        battle_step_speed(command, 1);
    };
    setup.commands.handlers[slower] = [](console::CommandContext& command,
                                         const console::CommandLine&) {
        battle_step_speed(command, -1);
    };
    setup.commands.handlers[toggle_pause] = [](console::CommandContext& command,
                                               const console::CommandLine&) {
        records::net_broadcast_pause_toggle(*command.session);
        auto& active = match(command.hooks.context);
        *active.report << ((active.game.pause_bit & OA_KINGDOMS_PAUSE_BIT) ? "Paused" : "Resumed")
                       << " at tick " << active.game.sim_tick << ".\n";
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
}

} // namespace match_calls

} // namespace oa::kingdoms::app
