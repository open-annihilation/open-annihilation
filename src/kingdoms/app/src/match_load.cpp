// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reading what a match plays with: the chapter, the definition tables, the
// room's seats, the computer players' names, the unit pool, and the types and
// movement classes published to the simulation.

#include "match_setup.hpp"

#include "campaign.hpp"
#include "menu_controls.hpp"
#include "prepare_seat.hpp"
#include "skirmish.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/base/rand15.hpp"
#include "oa/base/text.hpp"
#include "oa/data/campaign_file.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/audio/music/tracks.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/tdf/asset_open.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/mission_files.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/dialog.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/platform/system.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/ui/team_rules.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ostream>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace oa::kingdoms::app {

namespace {

constexpr int32_t start_marker = 1;
constexpr uint32_t ticks_per_second = 30;

/// Shuffles the menu playlist on a private copy of the match's fifteen-bit stream.
void shuffle_menu_playlist(const AssetStore& store, uint32_t& stream) {
    namespace reader = data::tdf::reader;
    reader::AssetSource source{&store};
    music::InterfaceHooks hooks{};
    hooks.variant = reader::base_variant;
    hooks.build_path = reader::write_base_path;
    hooks.file = reader::asset_open_hooks(source);
    std::array<uint8_t, OA_KINGDOMS_MUSIC_TRACK_COUNT> tracks{};
    music::music_load_interface_tracks(tracks, hooks);
    music::MusicPlayer playlist{};
    music::music_shuffle_numbers(playlist, tracks.data(), stream);
}

} // namespace

namespace match_calls {

std::string
read_chapter(Setup& setup, const Campaign& story, std::string_view source, std::ostream& out) {
    namespace tdf = formats::tdf;
    namespace files = scenario::mission_files;
    auto& chapter = setup.chapter.emplace();
    chapter.player = story.journal.player();
    chapter.aims = story.orders;
    tdf::OwnedDocument document;
    if (!document.parse(source))
        return "Could not read mission data.";
    const auto* header = tdf::find_child(document.root(), "GlobalHeader");
    constexpr auto section = "Map Data";
    const auto* map = tdf::find_child(header, section);
    if (!map)
        return "Mission has no Map Data.";
    auto& selected = setup.selected;
    out << "Campaign file: " << selected.strings[0]
        << "\nMission description: " << oa::data::campaign_file::description(selected) << '\n';
    auto& objectives = setup.objectives;
    const goals::ConditionSource condition_keys{
        &document, [](void* owner, const char* key) {
            auto& data = *static_cast<tdf::OwnedDocument*>(owner);
            return tdf::find_value(tdf::find_child(data.root(), "GlobalHeader"), key);
        }
    };
    if (!goals::sim_bind_mission_conditions(objectives, selected.header, condition_keys))
        return "Could not register mission objectives.";
    auto& lists = setup.end.lists;
    lists.victory_count = objectives.victory_count;
    lists.defeat_count = objectives.defeat_count;
    for (int32_t i = 0; i < lists.victory_count; ++i)
        lists.victory[i] = static_cast<oa_ref32>(1 + i);
    for (int32_t i = 0; i < lists.defeat_count; ++i)
        lists.defeat[i] = static_cast<oa_ref32>(1 + outcome::group_capacity + i);
    out << "Mission objectives: " << lists.victory_count << " victory, " << lists.defeat_count
        << " defeat.\n";
    for (int32_t i = 0; i < lists.victory_count; ++i) {
        const auto& objective = objectives.victory[static_cast<size_t>(i)];
        if (objective.kind == goals::Kind::move_unit_to_radius)
            out << "MoveUnitToRadius " << objective.type_name << " at " << (objective.point.x >> 20)
                << ',' << (objective.point.z >> 20) << " radius " << (objective.radius >> 20)
                << '\n';
        if (objective.kind == goals::Kind::kill_all_of_type)
            out << "KillAllOfType " << objective.type_name << '\n';
    }
    for (int32_t i = 0; i < lists.defeat_count; ++i) {
        const auto& objective = objectives.defeat[static_cast<size_t>(i)];
        if (objective.kind == goals::Kind::all_units_killed_of_type)
            out << "AllUnitsKilledOfType " << objective.type_name << '\n';
    }
    selected.cell_scale = scale;
    auto& rules = setup.rules;
    rules.unit_modulus = tdf::get_int(header, "MaxUnits", favourite_units);
    if (rules.unit_modulus < 1 || rules.unit_modulus > max_seat_units)
        return "Mission unit limit outside the match pool.";
    // A campaign mission always plays with line of sight. Some mission files
    // carry a LineOfSight key, which the campaign does not read.
    rules.los_on = 1;
    rules.mapping_on = tdf::get_int(header, "Mapping", 0) == 1;
    rules.disable_map_script = 0;
    for (size_t i = 0; i < std::size(selected.seats); ++i) {
        auto& seat = selected.seats[i];
        seat.colour = -1;
        const auto key = "Player" + std::to_string(i + 1);
        const char* row = tdf::find_value(header, key.c_str());
        if (!row)
            continue;
        const std::string_view description(row);
        const auto find = [&](std::string_view token) {
            return std::search(
                description.begin(),
                description.end(),
                token.begin(),
                token.end(),
                [](char a, char b) { return same_name({&a, 1}, {&b, 1}); }
            );
        };
        const auto has = [&](std::string_view token) { return find(token) != description.end(); };
        const bool active = has("strategic"), passive = has("passive");
        const bool opponent = has("opponent"), ally = has("ally"), neutral = has("neutral");
        seat.present = i == 0 || active + passive + opponent + ally + neutral == 2;
        seat.units_live = active && !passive;
        seat.alliance = neutral ? 0 : ally ? 1 : opponent ? 2 : 0;
        assign_declared_side(seat.side, description, setup.game.sides, setup.game.side_count);
        constexpr std::string_view logo = "logo ";
        if (const auto where = description.find(logo); where != std::string_view::npos)
            seat.colour = tdf::parse_int(row + where + logo.size());
        // The row gives the time of the mass attack in seconds.
        constexpr std::string_view mass_attack = "massattack ";
        if (const auto where = find(mass_attack); where != description.end()) {
            const auto after = where - description.begin() + std::ssize(mass_attack);
            seat.mass_attack_tick =
                static_cast<uint32_t>(tdf::parse_int(row + after)) * ticks_per_second;
        }
    }
    const auto count = [map](const char* name) {
        return tdf::child_count(tdf::find_child(map, name));
    };
    chapter.placements.resize(count("units"));
    setup.markers.resize(count("specials"));
    std::vector<files::MissionFeature> features(count("features"));
    // Unit names and orders are substrings of the source. The pool has two spare pages.
    constexpr uint32_t page = 8192;
    chapter.strings.resize(
        mission::unit_block_bytes(static_cast<uint32_t>(source.size()), 0, page, 0)
    );
    files::PlacementStore storage{
        chapter.placements, chapter.strings, setup.markers, features, 1, 1, 1
    };
    files::sim_load_mission_units(selected, section, *document.get(), storage);
    chapter.strings.resize(storage.strings.size());
    chapter.placed.resize(selected.unit_count);
    // The name references count bytes from the beginning of the placement
    // block. Preserve those references for the second pass over the same rows.
    const size_t base = storage.unit_base + storage.units.size_bytes();
    chapter.names.resize(base + chapter.strings.size());
    for (const auto& row : storage.units) {
        for (const auto ref : {row.unit_name, row.identifier, row.initial_mission}) {
            if (!ref)
                continue;
            if (ref < base || ref >= chapter.names.size())
                return "Mission text outside placement storage.";
            chapter.names[ref] = chapter.strings.data() + (ref - base);
        }
    }
    for (const auto& row : storage.features)
        chapter.features.push_back(std::bit_cast<sim::features::MissionFeature>(row));
    auto& schema = setup.schema;
    schema.header = selected.header;
    std::copy_n(selected.seats, std::size(selected.seats), schema.seats);
    base::text::copy_terminated(schema.cob, selected.strings[2]);
    base::text::copy_terminated(schema.crt, selected.strings[3]);
    out << "Campaign mission: " << story.mission_path << ", " << selected.unit_count
        << " unit placements, " << selected.rule_count << " markers, " << selected.feature_count
        << " features\n";
    return {};
}

bool read_features(const AssetStore& store, const formats::tnt::Map& terrain, Setup& setup) {
    features::net_list_feature_files(store, setup.feature_files);
    std::vector<const char*> names;
    for (const auto& feature : terrain.features)
        names.push_back(feature.name.c_str());
    const features::FeatureSources context{
        .sides = setup.game.sides, .side_count = setup.game.side_count
    };
    return features::load_feature_names(setup.feature_files, names, &setup.scenery, &context);
}

std::set<std::string> played_files(
    const AssetStore& store,
    const formats::tnt::Map& terrain,
    std::string_view mission,
    const Setup& setup
) {
    namespace tdf = formats::tdf;
    std::set<std::string> files;
    const auto fold = [](std::string_view name) {
        std::string folded(name);
        for (auto& letter : folded)
            if (letter >= 'A' && letter <= 'Z')
                letter = static_cast<char>(letter - 'A' + 'a');
        return folded;
    };
    const auto add = [&](const char* folder, std::string_view name, const char* extension) {
        if (!name.empty())
            files.insert(folder + fold(name.substr(0, name.rfind('.'))) + extension);
    };
    // A feature leaves others behind when it dies or burns, so the list grows as it is read.
    std::vector<std::string> names;
    const auto want = [&](std::string_view name) {
        auto folded = fold(name);
        if (!folded.empty() && std::ranges::find(names, folded) == names.end())
            names.push_back(std::move(folded));
    };
    for (const auto& feature : terrain.features)
        want(feature.name);
    if (tdf::OwnedDocument text; text.parse(mission)) {
        const auto* header = tdf::find_child(text.root(), "GlobalHeader");
        const auto* placed = tdf::find_child(tdf::find_child(header, "Map Data"), "features");
        const auto count = tdf::child_count(placed);
        for (uint32_t i = 0; i < count; ++i)
            if (const char* name = tdf::find_value(tdf::child_at(placed, i), "Featurename"))
                want(name);
    }
    for (const auto& unit : setup.types.units) {
        add("scripts/", unit.def.unitname, ".cob");
        add("objects3d/", unit.assets.object_name, ".3do");
        want(unit.assets.corpse);
        want(unit.assets.stone);
        want(unit.assets.frozen);
    }
    for (const auto& weapon : setup.types.weapons) {
        add("objects3d/", weapon.assets.model, ".3do");
        add("objects3d/", weapon.assets.veteran_model, ".3do");
    }
    features::FeatureTable table;
    for (std::size_t i = 0; i < names.size(); ++i) {
        const auto index =
            features::load_named_feature(setup.feature_files, names[i].c_str(), table, nullptr);
        if (index == OA_KINGDOMS_NO_FEATURE)
            continue;
        const auto& text = table.text[index];
        add("objects3d/", text.object, ".3do");
        want(text.dead);
        want(text.burnt);
    }
    for (auto& path : store.list_effective_recursive("features", ".tdf")) {
        const auto data = store.read_if_present(path);
        tdf::OwnedDocument document;
        if (!data || !document.parse(
                         {reinterpret_cast<const char*>(data->bytes.data()), data->bytes.size()},
                         nullptr,
                         data->archived
                     ))
            continue;
        const auto count = tdf::child_count(document.root());
        for (uint32_t i = 0; i < count; ++i) {
            const auto name = fold(tdf::child_at(document.root(), i)->name);
            if (std::ranges::find(names, name) != names.end()) {
                files.insert(std::move(path));
                break;
            }
        }
    }
    return files;
}

std::string take_room(Setup& setup, const ui::screens_skirmish::Battle& room) {
    const auto& roster = room.game;
    if (roster.local_seat != 0 || !roster.players[0].occupied ||
        roster.players[OA_KINGDOMS_PLAYER_COUNT].occupied)
        return "Invalid local roster.";
    setup.rules = room.rules;
    setup.game.player_count = roster.player_count;
    take_vacant_seats(setup.game, roster);
    size_t participants = 0;
    size_t assigned = 0;
    for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = roster.players[i];
        if (!seat.occupied)
            continue;
        if (seat.index != i || seat.player_info != i + 1 ||
            seat.status != (i || room.watched ? tick::seat_mode_remote : tick::seat_mode_local))
            return "Invalid skirmish seat.";
        ++assigned;
        const auto& data = room.info[i];
        if (data.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) {
            if (!i)
                return "The local player needs a start.";
            continue;
        }
        if (data.side >= setup.game.side_count || data.colour >= OA_KINGDOMS_PLAYER_COUNT ||
            !setup.game.sides[data.side].commander[0])
            return "Invalid skirmish side or colour.";
        setup.game.players[i] = seat;
        setup.info[i] = data;
        setup.info[i].unit_modulus_low = static_cast<uint16_t>(setup.rules.unit_modulus);
        ++participants;
    }
    if (participants < 2 || assigned != roster.player_count)
        return "Invalid skirmish player count.";
    set_solo_balance(setup.info[0], setup.rules);
    setup.markers.resize(participants);
    return {};
}

void seat_builtin_computers(Setup& setup, std::string_view brain_match) {
    if (brain_match.empty())
        return;
    std::string error;
    const auto parsed = oa::app::parse_brain_match(brain_match, {}, error);
    if (!parsed)
        return;
    for (std::size_t index = 0; index < parsed->size(); ++index) {
        if (!oa::app::brain_match_builtin((*parsed)[index].spec))
            continue;
        setup.game.players[index].status = tick::seat_mode_remote;
    }
}

void Setup::size_pool(int32_t seat_units) {
    const int32_t units = stored_seat_units(seat_units);
    const std::size_t count = pool_slots(units);
    const auto make = [](auto& storage, std::size_t entries) {
        std::remove_reference_t<decltype(storage)>(entries).swap(storage);
    };
    const auto seat = static_cast<std::size_t>(units);
    make(slots, count);
    make(hot, pool::hot_unit_bytes * seat / sizeof(uint16_t));
    make(radar, pool::hot_radar_bytes * seat / sizeof(sim::orders::PlotMark));
    make(candidates, count);
    make(bolt_targets, count);
    make(ordinary, count);
    make(gates, count);

    make(script_sounds, count);
    make(hosts, count);
    make(machines, count);
    const std::size_t pictures = count + OA_KINGDOMS_FEATURE_ANIM_COUNT;
    make(models, pictures);
    make(build_slots, pictures);
    make(fires, pictures);
    make(sprays, pictures + static_cast<std::size_t>(sim::script::calls::flying_capacity));

    make(given_names, count);
    commands.state.names = given_names;

    const std::size_t movers = count + 1;
    make(motions, movers);
    make(free_motions, movers);
    make(paths, movers);
    make(remote_paths, movers);
    make(local_flyers, movers);
    make(remote_flyers, movers);
    member_capacity = std::bit_ceil(seat);
    make(member_slots, OA_KINGDOMS_PLAYER_COUNT * sim::orders::seat_squad_slots * member_capacity);

    const std::size_t pieces_kept = order_slots(seat_units);
    make(nodes, pieces_kept);
    make(used, pieces_kept);
    make(goal_bytes, pieces_kept * sim::orders::goal_slot_bytes);
    make(goal_used, pieces_kept);
    orders = {
        nodes.data(),
        used.data(),
        static_cast<uint32_t>(nodes.size()),
        0,
        queued_orders,
        units_own_orders
    };
    goal_store = {goal_bytes.data(), goal_used.data(), static_cast<uint32_t>(goal_used.size())};
}

void open_pool(
    Setup& setup,
    units::UnitEnv& env,
    bool fixed_seats,
    bool chapter,
    std::optional<uint32_t> match_seed,
    oa::data::save_bank::Bank* saved
) {
    setup.size_pool(setup.rules.unit_modulus);
    setup.picture_seed = match_seed.value_or(setup.runtime_seed);
    shuffle_menu_playlist(setup.artwork, setup.picture_seed);
    if (fixed_seats || chapter) {
        // The roster labels every seat, and gives a vacant seat no network id,
        // before the occupied seats are named. The local label is written over
        // that text, so a vacant seat keeps both. A new match keeps no chat.
        auto hooks = match_roster(setup);
        hooks.clear_chat = [](void*, KingdomsGame& game) { ui::console::clear_message_ring(game); };
        netgame::lobby::net_reset_player_roster(setup.game, 0, hooks);
    }
    if (fixed_seats) {
        const auto modes = saved ? saved_seat_modes(*saved)
                                 : SeatModes{tick::seat_mode_local, tick::seat_mode_remote};
        setup.game.player_count = static_cast<uint16_t>(
            std::ranges::count_if(modes, [](int32_t mode) { return mode != 0; })
        );
        setup.markers.resize(setup.game.player_count);
        // The second seat's computer takes the second shuffled name. The menu's own stream
        // draws it, so the shared generator and the tick stream stay put.
        ui::screens_skirmish::ComputerNames names;
        const char* computer = nullptr;
        if (match_seed) {
            names.load(setup.artwork, setup.picture_seed, setup.battle_labels);
            const char* first = names.next();
            const char* second = names.next();
            // A list of one name starts over and gives the same text again.
            if (second != first && *second)
                computer = second;
        }
        for (uint8_t index = 0; index < modes.size(); ++index) {
            if (modes[index] == 0)
                continue;
            // A saved name is written over the seat's text and keeps what is longer. The
            // seats after the second still hold the label an empty seat has in the room.
            const char* name = index == 0   ? nullptr
                               : index == 1 ? computer
                                            : setup.game.players[index].name;
            auto side = index == 0 ? setup.rules.side : setup.rules.enemy_side;
            if (saved)
                side = std::max(saved_seat_side(setup.game, *saved, index), 0);
            name_seat(
                setup, index, static_cast<int8_t>(modes[index]), static_cast<int8_t>(side), name
            );
        }
        set_solo_balance(setup.info[0], setup.rules);
    }
    setup.game.unit_def_count = static_cast<int32_t>(setup.definitions.size());
    setup.game.feature_def_count = static_cast<int32_t>(setup.scenery.features.size());
    env.game = &setup.game;
    setup.game.unit_defs = 1;
    env.calls.seat_type_limit = [](void* owner, uint32_t seat, uint32_t type, int32_t count) {
        const auto& state = match(owner);
        return sim::ai::knowledge::sim_seat_allows_type(
            state.game, state.seat_data, seat, type, count
        );
    };
    env.defs = setup.definitions.data();
    env.def_count = setup.game.unit_def_count;
    env.settings = &setup.rules;
    env.mission = &setup.selected.header;
    const auto hot_units = 1 + setup.slots.size() * sizeof(KingdomsUnit);
    setup.load.storage = {
        .units = setup.slots,
        .units_ref = 1,
        .hot_units = std::as_writable_bytes(std::span{setup.hot}),
        .hot_units_ref = static_cast<oa_ref32>(hot_units),
        .hot_radar = std::as_writable_bytes(std::span{setup.radar}),
        .hot_radar_ref = static_cast<oa_ref32>(hot_units + setup.hot.size() * sizeof(uint16_t)),
    };
    setup.load.order = {
        .context = &setup.selected.header,
        .order_mode = [](void* context) {
            return mission::campaign_kind(static_cast<units::MissionHeader*>(context));
        },
    };
    pool::sim_allocate_unit_pool(
        env, setup.rules.unit_modulus, setup.load.storage, setup.load.order
    );
}

bool read_marker(
    Setup& setup, const formats::ota::MapMarker& source, uint8_t seat, sim::map::CellPoint& point
) {
    constexpr int32_t limit = std::numeric_limits<int16_t>::max() / scale;
    if (source.x < 0 || source.x > limit || source.z < 0 || source.z > limit)
        return false;
    setup.markers[seat] = {
        start_marker,
        seat,
        static_cast<int16_t>(source.x * scale),
        static_cast<int16_t>(source.z * scale)
    };
    const map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    return script.marker_point(script.context, setup.game, point, seat) != 0;
}

bool choose_starts(
    void* context,
    bool shuffled,
    uint32_t& seed,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> starts
) {
    namespace rules = oa::ui::team_rules;
    using Mode = oa::data::match_rules::SetupTeamStartPositionsMode;
    auto& setup = match(context);
    const auto& rule = setup.mod_rules.setup.team_start_positions;
    if (!rule.enabled || rule.mode != Mode::team_adjacent)
        return false;
    rules::TeamSlots slots{};
    static_assert(rules::slot_count == OA_KINGDOMS_PLAYER_COUNT);
    for (std::size_t seat = 0; seat < slots.size(); ++seat) {
        const auto& player = setup.game.players[seat];
        auto& slot = slots[seat];
        slot.in_use = player.occupied != 0;
        if (!slot.in_use)
            continue;
        auto& info = *player_info(&setup, player.player_info);
        slot.status = player.status;
        slot.watcher = (info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0;
        const auto mark = sim::core::phases::info_alliance_mark(info).mark;
        slot.team = mark < ui::multiplayer::no_team ? static_cast<int8_t>(mark) : rules::no_team;
        std::ranges::copy(std::span(player.allied).first(slots.size()), slot.alliance.begin());
    }
    const rules::ShuffleRandom shuffle{
        &seed, [](void* state, uint32_t bound) -> uint32_t {
            const auto draw = oa::base::rand15::rand15_step(static_cast<uint32_t*>(state));
            return bound == 0 ? 0 : static_cast<uint32_t>(draw) % bound;
        }
    };
    std::ranges::copy(rules::team_start_positions(slots, shuffled, false, shuffle), starts.begin());
    // The map has a start for each player and may have no more.
    const auto players = static_cast<int32_t>(std::ranges::count_if(slots, rules::counted));
    for (auto& start : starts) {
        if (start < players)
            continue;
        start = 0;
        while (std::ranges::count(starts, start) > 1)
            ++start;
    }
    *setup.report << "Starts keep teams together:";
    for (std::size_t seat = 0; seat < starts.size(); ++seat)
        if (starts[seat] >= 0)
            *setup.report << " seat " << seat << " at " << starts[seat] + 1;
    *setup.report << '\n';
    return true;
}

uint32_t send_roster(void* context) {
    auto& setup = match(context);
    const records::RosterHooks hooks{
        .context = context,
        .player_info = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *player_info(owner, ref);
        },
        .choose_starts = choose_starts,
    };
    return records::net_send_loaded_and_roster(
        setup.delivery, setup.roster, setup.runtime_seed, hooks
    );
}

void publish_types(Setup& setup) {
    auto& env = setup.env;
    env.def_count = setup.game.unit_def_count;
    env.map.definition_count = env.def_count;
    setup.active_types.bind_spells(setup.types.weapons, setup.weapons);
    size_t pictures = 0;
    size_t capacity = 0;
    for (const auto& spell : setup.types.weapons) {
        if (!wave_impact(spell.assets.kind))
            continue;
        const auto& remote = spell.assets.remote;
        pictures += spell.assets.radius_art.size();
        if (remote.sprite_count > 0 && remote.ring_count > 0)
            capacity = std::max(
                capacity,
                static_cast<size_t>(remote.sprite_count) * static_cast<size_t>(remote.ring_count)
            );
    }
    setup.wave_pictures.reserve(pictures);
    // Emitters past the original game's number take their nodes when a spell first needs one.
    for (auto& wave : std::span{setup.waves}.first(sim::combat::ShotPool::capacity)) {
        if (wave.nodes.size() <= capacity) {
            wave.nodes.resize(capacity + 1);
            wave.store.nodes = wave.nodes;
        }
    }
    auto& shots = setup.shot_env;
    shots.definitions = {env.defs, env.def_count};
    shots.weapons = {setup.weapons.data(), static_cast<int32_t>(setup.weapons.size())};
}

namespace {

/// Returns the threads a battle loads on, the calling one included.
uint32_t load_threads() {
    namespace job_pool = oa::platform::job_pool;
    if (const auto text = oa::platform::environment_value("OA_DRAW_THREADS")) {
        uint32_t threads = 0;
        const auto* end = text->data() + text->size();
        const auto read = std::from_chars(text->data(), end, threads);
        if (read.ec == std::errc{} && read.ptr == end && threads >= 1 &&
            threads <= job_pool::max_threads)
            return threads;
    }
    return job_pool::default_threads(oa::platform::processor_count());
}

} // namespace

uint32_t battle_threads() {
    static const uint32_t threads = load_threads();
    return threads;
}

base::threads::PartsHooks load_parts() {
    static const uint32_t threads = battle_threads();
    if (threads < 2)
        return {};
    return {nullptr, [](void*, uint32_t parts, base::threads::PartEntry entry, void* job) {
                oa::platform::job_pool::Pool pool(std::min(threads, parts));
                pool.run(parts, entry, job);
            }};
}

void bind_class_paths(Setup& setup) {
    namespace movement = sim::movement;
    using MoveClass = data::defs_movement::MovementClass;
    auto& paths = setup.path_hooks;
    paths.context = &setup;
    paths.parts = load_parts();
    paths.start_position = [](void* owner, uint32_t, movement::PathStartPosition* out, int32_t id) {
        sim::map::CellPoint point{};
        const auto found = scenario::sim_marker_point(match(owner).markers, point, id);
        if (found) {
            *out = {
                static_cast<uint32_t>(point.x),
                static_cast<uint32_t>(point.y),
                static_cast<uint32_t>(point.z)
            };
        }
        return found;
    };
    paths.clear_sample = [](void*, movement::PathShoreSample* sample) {
        movement::sim_clear_sample_24(*sample);
    };
    paths.shore_slot =
        [](void* owner, const movement::PathTile* tile, int32_t slot, movement::PathTile* out) {
            const sim::map::CellIndex origin{
                static_cast<int16_t>(tile->column), static_cast<int16_t>(tile->row)
            };
            sim::map::CellIndex point{};
            const auto found =
                sim::map::map_walk_until_shore_change(origin, slot, point, match(owner).env.map);
            if (found)
                *out = {static_cast<uint16_t>(point.x), static_cast<uint16_t>(point.z)};
            return found;
        };
    paths.allocate_path_grid = [](void* owner, MoveClass* move, int32_t width, int32_t height) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        auto& words = active.class_paths[index].words;
        words.resize(movement::sim_class_grid_words(width, height));
        auto& grid = active.passability.grids[index];
        grid.cells = words;
        movement::sim_alloc_class_grid(*move, width, height, grid);
    };
    paths.fill_path_grid = [](void* owner, MoveClass* move) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        std::vector<uint8_t> line(movement::sim_class_grid_line_size(*move));
        movement::sim_fill_class_grid(
            *move,
            active.passability.grids[index],
            active.game,
            active.plots,
            active.features.definitions,
            line
        );
    };
    paths.refresh_move_class = [](void* owner, MoveClass* move) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        auto& storage = active.class_paths[index];
        const auto sites = active.sites.storage.first(static_cast<std::size_t>(active.sites.count));
        storage.sites.resize(sites.size());
        storage.groups.sites = storage.sites;
        // Classes are refreshed at the same time, so each has its own border.
        constexpr std::size_t border_cells = sim::orders::k_placement_cell_limit;
        const auto border = std::make_unique_for_overwrite<uint32_t[]>(border_cells);
        sim::features::sim_cluster_shore_records(
            active.yard(storage),
            active.start_samples,
            sites,
            active.env.map,
            storage.groups,
            {border.get(), border_cells}
        );
        storage.lists = {
            storage.groups.starts, storage.groups.sites.first(storage.groups.site_count)
        };
    };
}

bool profile_member(const ui::console::UnitMask& mask, uint32_t type) {
    constexpr uint32_t word_bits = 32;
    return type / word_bits < std::size(mask.word) &&
           (mask.word[type / word_bits] & (uint32_t{1} << (type % word_bits))) != 0;
}

void downloadable_profile(Setup& state, std::span<const uint32_t> locks) {
    using Lines = sim::ai::profile::ProfileLines;
    auto& console = state.commands.state;
    const Lines lines{state.definitions, locks};
    bool matches{};
    oa::sim::ai_shared::apply_downloadable<Lines, Lines>(
        lines,
        static_cast<uint32_t>(locks.size()),
        matches,
        [&](const char* text, std::size_t length, bool& active) {
            console.plan_matches = active;
            ui::console::CommandLine caller{};
            ui::console::console_clear_tokens(caller);
            static_cast<void>(
                ui::console::console_exec_script(console, {text, length}, caller, UINT32_MAX)
            );
            active = console.plan_matches != 0;
        }
    );
    console.plan_matches = matches;
}

} // namespace match_calls

} // namespace oa::kingdoms::app
