// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map's scenario in a network match: its file, its stores and its rules.

#include "match_setup.hpp"
#include "oa/data/map_pack/map_name.hpp"

#include "oa/formats/crt.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/sim/scenario/scenario_rules.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <ostream>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::app {

namespace match_calls {

namespace {

namespace crt = formats::crt;

ScenarioLoad& loaded(void* owner) {
    auto& load = match(owner).scenario;
    if (!load)
        records::not_implemented("scenario file");
    return *load;
}

/// Checks that the match can hold a scenario and knows its units.
///
/// @return empty for a scenario the match can play, otherwise what is wrong with it
std::string refuse_scenario(Setup& setup, const crt::Scenario& scenario) {
    if (scenario.rules_unread)
        return "The map's script is damaged.";
    const auto known = [&setup](const std::string& name) {
        return name.size() < sizeof(scenario::ScenarioUnit::name) &&
               find_mission_definition(&setup, name.c_str()) != nullptr;
    };
    for (const auto& unit : scenario.units)
        if (!known(unit.type_name) ||
            unit.instance_name.size() >= sizeof(scenario::ScenarioUnit::instance))
            return "The map's script places a unit this game does not have: " + unit.type_name;
    for (const auto& type : scenario.names)
        if (type.name.size() >= sizeof(scenario::ScenarioType::name))
            return "The map's script names a unit this game does not have: " + type.name;
    // The first list is every player's, and each player's own follows.
    const auto rules_of = [&scenario](std::size_t list) {
        return list < scenario.players.size() ? scenario.players[list].rules.size() : 0;
    };
    constexpr auto most_rules = static_cast<std::size_t>(sim::map::area_pair_limit);
    constexpr auto most_clauses = static_cast<std::size_t>(sim::map::area_entry_limit);
    // One area stands for the whole map.
    bool fits = scenario.triggers.size() < static_cast<std::size_t>(sim::map::area_record_limit);
    for (std::size_t list = 1; list < std::max<std::size_t>(scenario.players.size(), 2); ++list)
        fits = fits && rules_of(0) + rules_of(list) <= most_rules;
    for (const auto& player : scenario.players)
        for (const auto& rule : player.rules)
            fits = fits && rule.conditions.size() <= most_clauses &&
                   rule.actions.size() <= most_clauses;
    return fits ? std::string{} : "The map's script has more rules than a match can hold.";
}

/// Gives the scenario's lists the room its file asks for.
void size_stores(Setup& setup, ScenarioLoad& load, const crt::Scenario& scenario) {
    std::size_t conditions = 0, actions = 0;
    for (const auto& player : scenario.players) {
        for (const auto& rule : player.rules) {
            conditions += rule.conditions.size();
            actions += rule.actions.size();
        }
    }
    constexpr auto seats = static_cast<std::size_t>(sim::map::seat_record_limit);
    constexpr auto lists = std::size_t{2} * sim::map::member_slot_count;
    const auto definitions = static_cast<std::size_t>(setup.env.def_count);
    load.types.resize(scenario.names.size());
    load.units.resize(scenario.units.size());
    load.areas.resize(seats);
    load.counts.resize(definitions * lists * seats);
    load.conditions.resize(conditions * seats);
    load.actions.resize(actions * seats);
    auto& cart = setup.script.cart;
    cart.types = load.types;
    cart.units = load.units;
    cart.areas = load.areas.data();
    cart.counts = load.counts;
    cart.definition_count = static_cast<uint32_t>(definitions);
    load.packing.conditions = load.conditions;
    load.packing.actions = load.actions;
}

/// Reads the kept file from its start. The bytes past its end are zero.
void bind_file(Setup& setup, ScenarioLoad& load) {
    auto& cart = setup.script.cart;
    auto& files = cart.files;
    files.context = &setup;
    files.find_unit_type = [](void* owner, const char* name) -> uint32_t {
        return mission_type(owner, name);
    };
    files.open_file = [](void* owner, const char*) -> void* {
        auto& kept = loaded(owner);
        kept.at = 0;
        return &kept;
    };
    files.read_file = [](void*, void* file, void* out, int32_t size) {
        auto& kept = *static_cast<ScenarioLoad*>(file);
        const auto wanted = static_cast<std::size_t>(std::max(size, 0));
        const auto left = std::span(kept.file).subspan(std::min(kept.at, kept.file.size()));
        const auto taken = std::min(wanted, left.size());
        std::memset(out, 0, wanted);
        if (taken)
            std::memcpy(out, left.data(), taken);
        kept.at += taken;
    };
    files.close_file = [](void*, void*) {};
    files.tell_file = [](void*, void* file) {
        return static_cast<int32_t>(static_cast<ScenarioLoad*>(file)->at);
    };
    files.seek_file = [](void*, void* file, int32_t position) {
        static_cast<ScenarioLoad*>(file)->at = static_cast<std::size_t>(std::max(position, 0));
    };
    files.pack_rule = [](void* owner, sim::map::PackedPair* out, const sim::map::KeptPair* kept) {
        // The seat whose areas a rule names is the one just added.
        auto& cartridge = match(owner).script.cart;
        auto& packing = loaded(owner).packing;
        packing.seat = &cartridge.areas[cartridge.area_count - 1];
        scenario::sim_pack_rule(&packing, out, kept);
    };
    load.packing.hooks = files;
    cart.find_definition = find_mission_definition;
    cart.heights = load.heights;
}

/// Shows a rule's line here, or sends it to the player it is for.
void say_line(void* owner, const KingdomsPlayer& player, const char* line) {
    constexpr uint8_t rule_channel = 4;
    auto& state = match(owner);
    if (player.status == sim::core::tick::seat_mode_local)
        state.session.hooks.chat(owner, line, rule_channel, 0, player.index);
    else if (player.status == sim::core::tick::behind_seat_status)
        records::net_send_chat(state.session, player, line);
}

void send_finish(void* owner, const KingdomsPlayer& player, bool won) {
    auto& state = match(owner);
    const std::array<uint8_t, 2> record{records::record_type::finish, static_cast<uint8_t>(won)};
    const auto& direct = state.session.hooks.direct;
    if (!direct)
        records::not_implemented("net_send_directed_guaranteed");
    static_cast<void>(direct(
        owner,
        state.game.players[state.game.local_seat].directplay_id,
        player.directplay_id,
        record,
        records::Delivery::normal
    ));
}

scenario::ScenarioRuleHooks rule_hooks(Setup& setup) {
    auto& load = loaded(&setup);
    scenario::ScenarioRuleHooks hooks{};
    hooks.context = &setup;
    hooks.script = &setup.load.script_hooks.owner;
    hooks.conditions = load.conditions;
    hooks.actions = load.actions;
    hooks.announcements = &setup.announcements;
    hooks.queue = &setup.order_queue;
    hooks.chance_state = &setup.runtime_seed;
    hooks.minstd_state = &setup.clock.generator;
    hooks.show_clock = [](void* owner) { match(owner).options.display_clock = 1; };
    hooks.finish = [](void* owner, uint8_t seat, bool won) {
        auto& state = match(owner);
        *state.report << "Map script: seat " << +seat << (won ? " wins" : " loses") << " at tick "
                      << state.game.sim_tick << ".\n";
        state.session.hooks.finish(owner, seat, won);
    };
    hooks.send_finish = send_finish;
    hooks.say = say_line;
    return hooks;
}

} // namespace

std::string bind_scenario(Setup& setup, std::ostream& out) {
    auto& schema = setup.schema;
    auto& hooks = setup.load.script_hooks;
    hooks.context = &setup;
    hooks.file_length = mission_file_length;
    if (setup.rules.disable_map_script || !setup.selected.has_scenario)
        return {};
    // The scenario stands beside the map's ground, under the same name.
    std::string path = setup.selected.strings[1];
    if (const auto dot = path.rfind('.'); dot != std::string::npos)
        path.resize(dot);
    // A map of a pack has its script under the plain name; a mission's keeps the pack's id.
    const auto packed = oa::data::map_pack::split_pack_map_name(
        std::string_view(path).substr(path.find_last_of("/\\") + 1)
    );
    if (packed && !path.starts_with("missions"))
        path.resize(path.size() - packed->id.size() - 1);
    path += ".crt";
    if (path.size() >= sizeof schema.crt)
        return "The map name is too long for its script.";
    const auto file = setup.scripts.hooks.read(&setup, path.c_str());
    if (file.empty()) {
        out << "Map script: none, " << path << " is missing\n";
        return {};
    }
    auto& load = setup.scenario.emplace();
    load.file.assign(file.begin(), file.end());
    const auto parsed = crt::parse(load.file);
    // Another version's file is opened, and holds nothing this game reads.
    if (!parsed.ok() && parsed.error->code != crt::ErrorCode::bad_signature)
        return "The map's script is damaged.";
    const crt::Scenario empty;
    const auto& scenario = parsed.ok() ? *parsed.scenario : empty;
    if (auto problem = refuse_scenario(setup, scenario); !problem.empty())
        return problem;
    base::text::copy_terminated(schema.crt, path);
    schema.scenario = setup.selected.has_scenario;
    load.heights = footprint_heights(setup);
    hooks.owner.heights = &load.heights;
    setup.walk_state.events = &hooks.owner;
    size_stores(setup, load, scenario);
    bind_file(setup, load);
    out << "Map script: " << path << ", " << scenario.units.size() << " units, "
        << scenario.triggers.size() << " areas\n";
    return {};
}

void start_scenario(Setup& setup) {
    scenario::ScenarioStartHooks hooks{};
    hooks.context = &setup;
    hooks.script = setup.load.script_hooks.owner;
    hooks.markers = setup.markers;
    hooks.give_name = [](void* owner, KingdomsUnit& unit, const char* name, uint8_t announce) {
        auto& state = match(owner);
        records::net_send_unit_name(state.delivery, unit, state.given_names, name, announce);
    };
    hooks.run_rules = [](void* owner, scenario::ScenarioScript&) { run_scenario(match(owner)); };
    scenario::sim_start_scenario(setup.script.cart, setup.clock.generator, hooks);
}

void run_scenario(Setup& setup) {
    scenario::sim_run_scenario(setup.script.cart, rule_hooks(setup));
}

void scale_scenario_unit(Setup& setup, KingdomsUnit& unit) {
    const auto* definition = unit_definition(&setup, unit);
    if (!definition)
        records::not_implemented("scenario unit definition");
    scenario::sim_apply_scenario_scales(setup.script.cart, &unit, *definition);
}

} // namespace match_calls

} // namespace oa::kingdoms::app
