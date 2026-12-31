// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mission script's services: its commands, values, orders and unit queries,
// and the seats a mission or a room names.

#include "match_setup.hpp"

#include "prepare_seat.hpp"

#include "menu_controls.hpp"

#include "oa/app/shell/script_save.hpp"
#include "oa/base/game_math.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/view/start_and_cursor.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/unit_script.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {

namespace {

/// Resolves the map program's string operand and passes its arguments
/// to the same mission commands that operate on the live unit pool.
int32_t mission_command(void* owner, uint32_t index, const uint32_t* args, size_t argc) {
    auto& state = match(owner);
    auto& chapter = *state.chapter;
    chapter.command_error = nullptr;
    const auto& commands = chapter.image->strings;
    std::array<uint32_t, oa::sim::script_vm::stack_capacity> words{};
    if (index >= commands.size() || argc > words.size())
        records::not_implemented("mission command operands");
    if (argc)
        std::copy_n(args, argc, words.begin());
    int32_t count = static_cast<int32_t>(argc);
    return static_cast<int32_t>(map_script::sim_exec_mission_command(
        state.script.holder.script,
        state.game,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        commands[index].c_str(),
        count,
        words.data(),
        state.load.script_hooks.owner
    ));
}

int32_t mission_value(void* owner, int32_t selector, int32_t first, int32_t, int32_t, int32_t) {
    auto& state = match(owner);
    return static_cast<int32_t>(map_script::cob_get_mission_value(
        state.game,
        state.rules,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        selector,
        first,
        state.load.script_hooks.owner
    ));
}

/// Runs a named map event with the same four local slots as a unit script.
void call_map_script(
    void* owner,
    map_script::MapScript& script,
    const char* name,
    int32_t callback,
    int32_t immediate,
    int32_t count,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d
) {
    namespace vm = oa::sim::script_vm;
    namespace us = oa::sim::unit_script;
    auto& state = match(owner);
    if (&script != &state.script.holder.script || callback || count < 0 ||
        static_cast<uint32_t>(count) > us::max_arguments)
        records::not_implemented("map script call");
    auto& chapter = *state.chapter;
    if (std::string_view(name) == "TriggerHit")
        ++chapter.trigger_hits;
    us::UnitScript<vm::Vm> program{&chapter.owner->machine};
    const auto names = sim::script::script_names(*chapter.image, state.names);
    const auto result = us::unit_script_call_name(
        program,
        name,
        names,
        vm::find_script,
        {{a, b, c, d}, static_cast<uint32_t>(count)},
        us::CallForm::arguments,
        immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
    );
    if (result == us::ScriptCallStatus::fault) {
        if (!chapter.command_error)
            records::not_implemented(name);
        if (state.load_failure.empty())
            state.load_failure = chapter.command_error;
        if (state.report)
            *state.report << "Map event " << name << " stopped at " << chapter.command_error
                          << ".\n";
    }
}

} // namespace

namespace match_calls {

KingdomsPlayerInfo* player_info(void* context, oa_ref32 ref) {
    if (!ref || ref > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        records::not_implemented("player info");
    return &match(context).info[ref - 1];
}

netgame::lobby::RosterHooks match_roster(Setup& setup) {
    return {
        .context = &setup,
        .info_for = player_info,
        .set_status = set_status<player_info>,
        .mission_kind =
            [](void* context, oa_ref32) {
                return static_cast<uint32_t>(
                    mission::campaign_kind(&match(context).selected.header)
                );
            },
        // With no language table selected, text lookup returns its key.
        .lookup = [](void*, const char* key) { return key; }
    };
}

void name_seat(Setup& setup, uint8_t index, int8_t mode, int8_t side, const char* name) {
    const auto hooks = match_roster(setup);
    netgame::lobby::net_init_named_seat(
        setup.game,
        index,
        mode,
        side,
        name,
        setup.chapter ? setup.chapter->player.c_str() : nullptr,
        hooks
    );
    auto& info = setup.info[index];
    info.colour = index;
    info.unit_modulus_low = static_cast<uint16_t>(setup.rules.unit_modulus);
    if (wild_seat(setup, setup.game.players[index]))
        mark_wild_seat(setup, index);
}

void issue_match_order(
    void* owner,
    uint8_t script,
    int32_t gate,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const sim::map::CellPoint* point,
    int32_t count,
    int32_t extra,
    int32_t mode,
    int32_t rectangle,
    const sim::map::CellPoint* first,
    const sim::map::CellPoint* last
) {
    using Position = std::array<int32_t, 3>;
    const auto words = [](const sim::map::CellPoint* value) {
        return value ? Position{value->x, value->y, value->z} : Position{};
    };
    const auto position = words(point);
    const auto from = words(first);
    const auto to = words(last);
    sim::orders::order_issue_built(
        script,
        gate,
        unit,
        target,
        point ? position.data() : nullptr,
        count,
        extra,
        mode,
        rectangle,
        first ? from.data() : nullptr,
        last ? to.data() : nullptr,
        match(owner).order_queue
    );
}

uint8_t melee_query(void* owner, const KingdomsWeapon& spell) {
    return match(owner).walk_state.melee_spell(spell.behavior);
}

uint32_t stone_behavior(void* owner, oa_ref32 behavior) {
    return match(owner).walk_state.spell_kind(behavior) == defs::BehaviorKind::line_stone;
}

uint8_t stone_query(void* owner, const KingdomsWeapon& spell) {
    return static_cast<uint8_t>(stone_behavior(owner, spell.behavior));
}

uint32_t freeze_behavior(void* owner, oa_ref32 behavior) {
    const auto kind = match(owner).walk_state.spell_kind(behavior);
    return kind == defs::BehaviorKind::line_frozen || kind == defs::BehaviorKind::remote_frozen;
}

uint8_t freeze_query(void* owner, const KingdomsWeapon& spell) {
    return static_cast<uint8_t>(freeze_behavior(owner, spell.behavior));
}

uint8_t mind_query(void* owner, const KingdomsWeapon& spell) {
    const auto kind = match(owner).walk_state.spell_kind(spell.behavior);
    return kind == defs::BehaviorKind::line_mind || kind == defs::BehaviorKind::remote_mind;
}

uint8_t spell_behavior(void* owner, const KingdomsWeapon& spell, int32_t query) {
    switch (query) {
    case 0x14:
        return melee_query(owner, spell);
    case 0x1c:
        return stone_query(owner, spell);
    case 0x20:
        return freeze_query(owner, spell);
    case 0x24:
        return mind_query(owner, spell);
    default:
        records::not_implemented("spell behavior query");
    }
}

int32_t spell_damage(void* owner, const KingdomsWeapon& spell, const KingdomsUnit& target) {
    const auto& state = match(owner);
    const auto& types = state.active_types;
    return static_cast<int32_t>(sim::orders::sim_lookup_unit_damage(
        spell, &target, state.definitions, {types.damage_headers, types.damage_nodes}
    ));
}

uint16_t mission_type(void* owner, const char* name) {
    return static_cast<uint16_t>(match(owner).load.script_hooks.owner.type_id(owner, name));
}

int32_t mission_file_length(void* owner, const char* path) {
    if (!path)
        return 0;
    const auto length = match(owner).catalogue.files->file_size(path);
    return length <= INT32_MAX ? static_cast<int32_t>(length) : 0;
}

const KingdomsUnitDef* find_mission_definition(void* owner, const char* name) {
    auto& state = match(owner);
    const auto id = state.load.script_hooks.owner.type_id(owner, name);
    return id && id < static_cast<uint32_t>(state.env.def_count) ? &state.env.defs[id] : nullptr;
}

sim::map::CellHeightHooks footprint_heights(Setup& setup) {
    sim::map::CellHeightHooks heights{};
    heights.context = &setup;
    heights.footprint_height = [](void* owner, const KingdomsUnitDef* def, uint32_t cell) {
        auto& state = match(owner);
        const auto& yard = state.types.units.at(def->id).assets.yard;
        return sim::map::map_footprint_base_height(*def, yard.data(), cell, state.env.map);
    };
    return heights;
}

void bind_story(Setup& setup) {
    auto& hooks = setup.load.script_hooks;
    hooks.context = &setup;
    auto& script = hooks.owner;
    setup.walk_state.events = &script;
    script.invoke = call_map_script;
    script.missing_command = &setup.chapter->command_error;
    script.tokenize =
        [](void* owner, map_script::CommandWords& words, const char* line, const char* end) {
            auto& text = match(owner).chapter->command;
            ui::console::console_tokenize_line(text, line, end);
            words.count = text.tokens.count;
            for (int32_t i = 0; i < words.count; ++i)
                words.words[static_cast<size_t>(i)] = ui::console::console_get_token(text, i, "");
        };
    script.find_def = find_mission_definition;
    script.unit_seat = [](void* owner, const KingdomsUnit& unit) -> KingdomsPlayer* {
        if (!unit.seat || unit.seat > OA_KINGDOMS_PLAYER_RECORD_COUNT)
            return nullptr;
        return &match(owner).game.players[unit.seat - 1];
    };
    script.mission_scale = setup.selected.cell_scale;
    script.queue = &setup.order_queue;
    auto& pieces = setup.pieces;
    auto& commands = setup.chapter->orders.emplace(
        sim::orders::OrderTextHooks{pieces.choice, setup.game, pieces.view, pieces.assist_mode}
    );
    commands.issue_order = issue_match_order;
    commands.find_unit_type_id = mission_type;
    commands.send_carry_link = [](void* owner,
                                  KingdomsUnit& child,
                                  KingdomsUnit& carrier,
                                  int32_t piece,
                                  int32_t mode,
                                  int32_t play) {
        auto& ground = match(owner).walk.world.ground;
        ground.send_carry_link(ground.carry, child, &carrier, piece, mode, play);
    };
    script.order_text = &commands;
    script.deaths = &setup.announcements.death;
    auto& heights = setup.chapter->heights;
    heights = footprint_heights(setup);
    script.heights = &heights;
    setup.hooks.camera_start = [](void* owner) {
        auto& state = match(owner);
        const auto count = static_cast<int32_t>(state.selected.rule_count);
        if (count > 0 && static_cast<size_t>(count) > state.markers.size())
            records::not_implemented("mission start marker count");
        present::view::render_set_camera_to_start_entry(
            state.game, state.markers.data(), count, state.load.script_hooks.owner
        );
    };
    setup.hooks.spawn_units = [](void* owner) {
        auto& state = match(owner);
        auto& chapter = *state.chapter;
        // The mission's own units are placed while the match loads. Their slots
        // and the effects their scripts start at once roll on the loading
        // stream, after the map's rolls. A unit the mission program adds later
        // rolls on the tick stream.
        std::swap(state.runtime_seed, state.load_seed);
        scenario::mission_units::sim_spawn_mission_units(
            state.selected,
            chapter.placements,
            chapter.names,
            chapter.placed,
            state.load.script_hooks.owner,
            state.start.missing_service
        );
        std::swap(state.runtime_seed, state.load_seed);
    };
    hooks.file_length = mission_file_length;
    hooks.file_bytes = setup.scripts.hooks.read;
    hooks.register_image = [](void* owner,
                              formats::cob::CobProgram&& image) -> formats::cob::CobProgram& {
        return match(owner).chapter->image.emplace(std::move(image));
    };
    hooks.release_image = [](void* owner, formats::cob::CobProgram&) {
        match(owner).chapter->image.reset();
    };
    hooks.owner.init_script = [](void* owner, map_script::MapScript&, const char* title) {
        namespace vm = oa::sim::script_vm;
        auto& state = match(owner);
        const auto profile = sim::script::machine::profile(
            state.scripts.time_scale,
            {.context = owner,
             .play_sound =
                 [](void* context, uint32_t index, int32_t kind) {
                     auto& active = match(context);
                     const auto& names = active.chapter->image->strings;
                     if (index >= names.size())
                         records::not_implemented("mission sound name");
                     return map_script::play_mission_cue(
                         active.game, names[index].c_str(), kind, active.load.script_hooks.owner
                     );
                 },
             .mission_command = mission_command,
             .get_unit_value = mission_value,
             .set_unit_value =
                 [](void* context, int32_t selector, int32_t value) {
                     auto& active = match(context);
                     map_script::cob_set_mission_value(
                         active.game,
                         active.rules,
                         active.end.lists,
                         selector,
                         value,
                         active.load.script_hooks.owner
                     );
                 },
             .query_common_values = true,
             .random_bounded =
                 [](void* context, uint32_t bound) {
                     return oa::base::game_math::random_bounded(
                         *match(context).env.draw_state, bound
                     );
                 },
             .mission_error = &state.chapter->command_error}
        );
        state.chapter->owner.emplace(
            sim::script::program::ScriptOwner{title, vm::Vm(vm::Program{}, profile)}
        );
    };
    hooks.owner.alloc_script_state = [](void* owner, map_script::MapScript&, void* image) {
        sim::script::program::cob_alloc_script_state(
            *match(owner).chapter->owner, static_cast<formats::cob::CobProgram*>(image)
        );
    };
    hooks.owner.save_pieces = [](void* owner,
                                 map_script::MapScript&,
                                 oa::data::save_bank::Bank* bank) {
        auto& chapter = *match(owner).chapter;
        if (!chapter.owner || !chapter.image ||
            !oa::app::shell::write_script_state(
                *bank, chapter.owner->machine, *chapter.image, {sim::script::machine::thread_count}
            ))
            throw std::runtime_error("could not save the mission script");
    };
    hooks.owner.load_pieces = [](void* owner,
                                 map_script::MapScript&,
                                 oa::data::save_bank::Bank* bank) {
        auto& chapter = *match(owner).chapter;
        if (!chapter.owner || !chapter.image ||
            !oa::app::shell::read_script_state(
                *bank, chapter.owner->machine, *chapter.image, {sim::script::machine::thread_count}
            ))
            throw std::runtime_error("could not restore the mission script");
    };
    hooks.destroy_owner = [](void* owner, map_script::MapScript&) {
        match(owner).chapter->owner.reset();
    };
    hooks.player_info = [](void* owner, const KingdomsPlayer& seat) -> KingdomsPlayerInfo& {
        return *player_info(owner, seat.player_info);
    };
    hooks.init_seat = [](void* owner, uint8_t index, uint8_t mode, int8_t side, const char* name) {
        auto& state = match(owner);
        name_seat(
            state,
            index,
            static_cast<int8_t>(mode),
            side,
            index ? name : state.chapter->player.c_str()
        );
    };
}

} // namespace match_calls

void take_vacant_seats(KingdomsGame& match, const KingdomsGame& room) noexcept {
    for (size_t i = 0; i < std::size(match.players); ++i) {
        if (room.players[i].occupied)
            continue;
        const auto own_settings = match.players[i].player_info;
        match.players[i] = room.players[i];
        match.players[i].player_info = own_settings;
    }
}

bool assign_declared_side(
    int8_t& side, std::string_view description, const KingdomsSide* sides, int32_t count
) {
    for (int32_t index = 0; index != count; ++index) {
        const std::string_view name(sides[index].name);
        if (name.empty())
            continue;
        const auto found = std::search(
            description.begin(),
            description.end(),
            name.begin(),
            name.end(),
            [](char left, char right) { return same_name({&left, 1}, {&right, 1}); }
        );
        if (found == description.end())
            continue;
        side = static_cast<int8_t>(index);
        return true;
    }
    return false;
}

} // namespace oa::kingdoms::app
