// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Fixed skirmish inputs and the empty pool. No match clock or live units.
#include "skirmish.hpp"

#include "loading.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/visibility.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <ostream>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {
namespace {

namespace pool = sim::core::pool;
namespace units = sim::core::units;
namespace tick = sim::core::tick;
namespace features = data::defs_features;
namespace defs = data::defs_units;
namespace sha = oa::base::sha256;
namespace mission = oa::data::mission_bind;

// The battle room applies the favourite limit to every seat. Keep starts in
// seat order, with the local player first and the computer second.
constexpr int32_t skirmish_kind = 2;
constexpr int32_t favourite_units = 150;
constexpr int32_t timeout_seconds = 60;
constexpr KingdomsMatchSettings settings{
    .operations = 0,
    .side = 0,
    .monarch_death = OA_KINGDOMS_MONARCH_DEATH_ON,
    .unit_modulus = favourite_units,
    .multi_timeout_secs = timeout_seconds,
    .random_start_locations = 0,
    .los_on = 1,
    .mapping_on = 1,
    .can_drop_player = 1,
    .allow_cheating = 0,
    .disable_map_script = 1,
    .option_low = 1,
    .option_high = 0,
    .crusades_balance = 0,
    .enemy_side = 1,
    .favorite_units = favourite_units,
};

// App bindings needed before a fresh skirmish can start or advance. Sight
// keeps its own list. Never enter a required call with an empty binding.
constexpr std::string_view pending_start[] = {
    "ui_start_match_loading",
    "prepare_seat",
    "net_init_named_seat",
    "defs_reload_unit_fbi",
    "defs_select_mission_units",
    "core_init_mission_state",
    "sim_open_map_script",
    "sim_init_seat_grids",
    "sim_alloc_seat_resources",
    "net_tick_player_status",
    "net_send_loaded_and_roster",
    "sim_marker_point",
    "sim_assign_unit_squad",
    "sim_bind_unit_script",
};
constexpr std::string_view pending_tick[] = {
    "video_scale_display_clock",
    "sim_scan_live_units",
    "sim_step_shot_records",
};

// Storage for a single check. Pool references are one-based byte positions
// within the three consecutive arrays. Player info uses one-based slots.
struct Setup {
    KingdomsGame game{};
    KingdomsPlayerInfo info[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    units::MissionHeader mission{skirmish_kind};
    KingdomsMatchSettings rules{settings};
    std::array<KingdomsUnit, pool::seat_windows * favourite_units + 1> slots{};
    std::array<std::byte, pool::hot_unit_bytes * favourite_units> hot{};
    std::array<std::byte, pool::hot_radar_bytes * favourite_units> radar{};
    data::defs_sides::SideTable sides{};
    data::defs_movement::MovementTable movement{};
    // The unit environment indexes a contiguous array of packed definitions.
    std::vector<KingdomsUnitDef> definitions{};
    features::FeatureTable scenery{};
};

/// Reads one definition table from the mounted game data.
template <typename Table, typename Reader>
bool read_table(const AssetStore& store, const char* path, Table& table, Reader read) {
    const auto file = store.read_if_present(path);
    return file && file->bytes.size() <= std::numeric_limits<uint32_t>::max() &&
           read(
               reinterpret_cast<const char*>(file->bytes.data()),
               static_cast<uint32_t>(file->bytes.size()),
               &table,
               nullptr
           );
}

/// Loads only the map's feature names, in grid index order, and their wrecks.
bool read_features(const AssetStore& store, const formats::tnt::Map& terrain, Setup& setup) {
    std::vector<AssetData> sources;
    std::vector<features::FeatureFile> files;
    for (const auto& path : store.scan_recursive("features", "*.tdf")) {
        sources.push_back(store.read(path));
        const auto& bytes = sources.back().bytes;
        if (bytes.size() > std::numeric_limits<uint32_t>::max())
            return false;
        files.push_back(
            {reinterpret_cast<const char*>(bytes.data()), static_cast<uint32_t>(bytes.size())}
        );
    }
    std::vector<const char*> names;
    for (const auto& feature : terrain.features)
        names.push_back(feature.name.c_str());
    const features::FeatureSources context{
        .sides = setup.game.sides, .side_count = setup.game.side_count
    };
    return features::load_names(files, names, &setup.scenery, &context, nullptr);
}

/// Opens the empty unit windows with the skirmish seat order.
void open_pool(Setup& setup, units::UnitEnv& env) {
    for (KingdomsPlayer& player : setup.game.players)
        player.index = OA_KINGDOMS_PLAYER_COUNT;
    constexpr uint8_t occupied_seats = 2;
    for (uint8_t index = 0; index < occupied_seats; ++index) {
        auto& player = setup.game.players[index];
        player.occupied = 1;
        player.index = index;
        player.status = index == 0 ? tick::seat_mode_local : tick::seat_mode_remote;
        player.player_info = index + 1u;
        auto& info = setup.info[index];
        info.side = static_cast<uint8_t>(index == 0 ? setup.rules.side : setup.rules.enemy_side);
        info.colour = index;
    }
    setup.game.unit_def_count = static_cast<int32_t>(setup.definitions.size());
    setup.game.feature_def_count = static_cast<int32_t>(setup.scenery.features.size());
    env.game = &setup.game;
    env.defs = setup.definitions.data();
    env.def_count = setup.game.unit_def_count;
    env.settings = &setup.rules;
    env.mission = &setup.mission;
    const pool::PoolStorage storage{
        .units = setup.slots,
        .units_ref = 1,
        .hot_units = setup.hot,
        .hot_units_ref = 1 + sizeof(setup.slots),
        .hot_radar = setup.radar,
        .hot_radar_ref = 1 + sizeof(setup.slots) + sizeof(setup.hot),
    };
    const pool::SeatOrderHooks order{
        .context = &setup.mission,
        .order_mode = [](void* context) {
            return mission::campaign_kind(static_cast<units::MissionHeader*>(context));
        },
    };
    pool::sim_allocate_unit_pool(env, setup.rules.unit_modulus, storage, order);
}

/// Hashes setup fields in little-endian order, independent of host addresses.
void word(sha::Hasher& hash, uint32_t value) {
    uint8_t bytes[sizeof(value)];
    oa::base::bytes::store_le32(bytes, value);
    sha::update(hash, bytes);
}

/// Hashes the actual slot assignments, including the spare and unused seats.
void hash_pool(sha::Hasher& hash, const Setup& setup) {
    for (const auto& seat : setup.game.players) {
        word(hash, seat.index);
        word(hash, seat.occupied);
        word(hash, seat.status);
        word(hash, seat.units_begin);
        word(hash, seat.units_end);
    }
    for (const auto& slot : setup.slots) {
        word(hash, slot.slot_index);
        word(hash, slot.seat);
        word(hash, slot.seat_byte);
        word(hash, slot.flags);
    }
}

} // namespace

std::string check_skirmish(
    AssetStore& store,
    const formats::ota::MapMetadata& metadata,
    const formats::tnt::Map& terrain,
    const formats::ota::MapMarker& first,
    const formats::ota::MapMarker& second,
    std::size_t ticks,
    present::surface::Frame& frame,
    std::ostream& out
) {
    if (!metadata.has_scenario.empty() && metadata.has_scenario != "0")
        return "A scripted map cannot use fixed skirmish starts.";
    auto setup = std::make_unique<Setup>();
    auto& game = setup->game;
    LoadDialog loading(store, frame, metadata.mission_name, setup->mission.kind);
    // The map description, ground and map data have already been read.
    constexpr uint8_t complete = 100;
    ui::frontend::LoadStageMarks stages{.map = complete, .terrain = complete, .map_data = complete};
    loading.update(game, stages);
    const int32_t initial_percent = loading.percent;
    if (!read_table(store, "gamedata/sidedata.tdf", setup->sides, data::defs_sides::load_text))
        return "Could not read the side definitions.";
    data::defs_sides::store(&game, &setup->sides);
    if (game.side_count <= setup->rules.enemy_side)
        return "The two skirmish sides are missing.";
    if (!read_table(
            store, "gamedata/moveinfo.tdf", setup->movement, data::defs_movement::load_text
        ))
        return "Could not read the movement classes.";
    const defs::LoadContext context{
        .movement = &setup->movement,
        .sides = game.sides,
        .side_count = game.side_count,
        .lava_map = metadata.lava_world == "1"
    };
    defs::UnitTable types;
    const auto set =
        setup->rules.crusades_balance ? defs::UnitSet::crusades : defs::UnitSet::standard;
    if (!defs::load_installed(store, set, &types, &context, nullptr) || types.units.size() <= 1 ||
        types.units.size() - 1 > std::numeric_limits<uint16_t>::max())
        return "Could not load the skirmish units.";
    stages.units = complete;
    loading.update(game, stages);
    if (!read_features(store, terrain, *setup))
        return "Could not load the map's feature definitions.";

    stages.features = complete;
    loading.update(game, stages);

    setup->definitions.reserve(types.units.size());
    for (const auto& type : types.units)
        setup->definitions.push_back(type.def);

    units::UnitEnv env{};
    open_pool(*setup, env);
    const auto& map = *terrain.kingdoms;
    game.map_tiles_x = static_cast<int32_t>(map.width);
    game.map_tiles_y = static_cast<int32_t>(map.height);
    game.sea_level = static_cast<uint8_t>(map.sea_level);
    env.height_bytes = map.heights.data();
    sha::Hasher hash;
    word(hash, static_cast<uint32_t>(game.map_tiles_x));
    word(hash, static_cast<uint32_t>(game.map_tiles_y));
    word(hash, game.sea_level);
    sha::update(hash, map.heights);
    for (const auto cell : map.feature_cells)
        word(hash, cell);
    word(hash, static_cast<uint32_t>(game.units_per_player));
    word(hash, setup->rules.monarch_death);
    word(hash, setup->rules.los_on);
    word(hash, setup->rules.mapping_on);
    word(hash, setup->rules.random_start_locations);
    word(hash, setup->rules.crusades_balance);
    hash_pool(hash, *setup);
    stages.move_info = complete;
    loading.update(game, stages);
    out << "Loading screen: " << initial_percent << "% to " << loading.percent << "%";
    if (!loading.picture.pixels.empty())
        out << ", movie picture " << loading.picture.index + 1 << " of "
            << loading.screen.movie_frames;
    out << '\n';
    out << "Skirmish setup: " << game.side_count << " sides, " << env.def_count - 1
        << " unit types, " << game.feature_def_count << " feature types\n"
        << "Unit pool: " << env.unit_count << " slots, " << game.units_per_player
        << " per seat, one spare\n";
    constexpr int32_t scale = formats::tnt::layout::attribute_cell_pixels;
    for (const auto& player : game.players) {
        if (player.occupied == 0)
            continue;
        const auto& info = setup->info[player.player_info - 1];
        const auto& side = game.sides[info.side];
        const auto* unit = defs::find_by_unitname(&types, side.commander);
        if (!unit || unit->def.id == 0 || unit->def.id >= env.def_count)
            return "Missing commander for " + std::string(side.nameprefix) + ".";
        const auto& definition = env.defs[unit->def.id];
        if (!unit->assets.movement_class.empty() && definition.movement_class == 0)
            return "Missing movement class for " + std::string(side.commander) + ".";
        char key[sizeof(KingdomsUnitDef::unitname)];
        sim::core::commands::sim_copy_unit_def_name(key, env.defs, unit->def.id);
        const auto& marker = player.index == 0 ? first : second;
        const int32_t x = mission::placed_horizontal(marker.x, scale);
        const int32_t z = mission::placed_horizontal(marker.z, scale);
        word(hash, info.side);
        word(hash, info.colour);
        word(hash, static_cast<uint32_t>(x));
        word(hash, static_cast<uint32_t>(z));
        word(hash, definition.id);
        word(hash, definition.max_damage);
        word(hash, definition.movement_class);
        const std::string_view name(key);
        sha::update(hash, {reinterpret_cast<const uint8_t*>(name.data()), name.size()});
        out << "Seat " << +player.index << " ("
            << (player.status == tick::seat_mode_local ? "local" : "computer") << ", "
            << side.nameprefix << "), slots " << player.units_begin << '-' << player.units_end
            << ": " << marker.special_what << " " << marker.x << ',' << marker.z
            << " cells, raw XZ " << x << ',' << z << ", definition " << name << " #"
            << definition.id << ", max health " << definition.max_damage << '\n';
    }
    const auto digest = sha::to_hex(sha::finish(hash));
    const auto live =
        std::count_if(setup->slots.begin(), setup->slots.end(), [](const KingdomsUnit& slot) {
            return (slot.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
        });
    out << "Setup SHA-256: " << std::string_view(digest.data(), digest.size()) << '\n'
        << "Match start blocked. Units placed: " << live
        << ". No live positions, facings or health.\n"
        << "Ticks run: 0 of " << ticks << ". No simulation digest.\nPending:";
    for (const auto name : pending_start)
        out << ' ' << name;
    for (const auto name : sim::visibility::not_implemented())
        out << ' ' << name;
    if (ticks != 0)
        for (const auto name : pending_tick)
            out << ' ' << name;
    out << '\n';
    pool::sim_free_unit_pool(env, {});
    return {};
}

} // namespace oa::kingdoms::app
