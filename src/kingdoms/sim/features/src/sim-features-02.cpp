// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Map features, their replacements and the units that use them.
#include "oa/kingdoms/sim/features/placement.hpp"

#include "oa/base/game_math.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <new>

namespace oa::kingdoms::sim::features {

namespace {
/// Finds the writable plot in the owner's terrain array.
map::MapPlot*
placement_cell(const KingdomsGame& game, std::span<map::MapPlot> plots, int32_t x, int32_t z) {
    const auto* cell = map::map_plot_cell(game, plots, x, z);
    return cell ? &plots[static_cast<size_t>(cell - plots.data())] : nullptr;
}

/// Stamps a feature with its default position and orientation.
void place_feature(FeatureObjects& objects, map::MapPlot* plot, uint16_t definition) {
    constexpr uint8_t initial_metal = 10;
    net_place_map_object(objects, plot, definition, nullptr, nullptr, initial_metal);
}

/// Subtracts the signed half-footprint, truncating toward zero and wrapping at 32 bits.
int32_t centred_cell(int32_t coordinate, uint16_t extent) noexcept {
    const int32_t offset = static_cast<int16_t>(extent) / 2;
    return static_cast<int32_t>(static_cast<uint32_t>(coordinate) - static_cast<uint32_t>(offset));
}
} // namespace

uint16_t sim_find_feature_def(const FeatureTable& table, const char* name) noexcept {
    for (int32_t i = 0; i < table.game.feature_def_count; ++i) {
        const auto& definition = table.definitions[static_cast<size_t>(i)];
        // A full-width name has no terminator in the record.
        char text[sizeof definition.name + 1]{};
        std::memcpy(text, definition.name, sizeof definition.name);
        if (oa::formats::tdf::compare_nocase(name, text) == 0)
            return static_cast<uint16_t>(i);
    }
    return OA_KINGDOMS_NO_FEATURE;
}

uint16_t sim_ensure_feature_def(FeatureTable& table, const char* name) noexcept {
    const uint16_t index = sim_find_feature_def(table, name);
    if (index != OA_KINGDOMS_NO_FEATURE)
        return index;
    if (!table.load)
        not_implemented("load_feature");
    return table.load(table.context, name);
}

void sim_command_place_feature(
    const FeatureTable& table,
    const core::commands::ConsoleCommand& command,
    map::CellIndex cursor,
    FeatureObjects& objects,
    const FeaturePlacementHooks& hooks
) {
    constexpr int32_t name_token = 1;
    if (!hooks.token)
        not_implemented("console_get_token");
    const char* name = hooks.token(hooks.context, command, name_token, "");
    const auto index = sim_find_feature_def(table, name);
    if (index != OA_KINGDOMS_NO_FEATURE) {
        objects.definitions = table.definitions;
        place_feature(
            objects, placement_cell(table.game, objects.plots, cursor.x, cursor.z), index
        );
    }
}

void sim_place_mission_features(
    FeatureTable& table,
    std::span<const MissionFeature> rows,
    int32_t count,
    FeatureObjects& objects,
    uint8_t& progress
) {
    constexpr int32_t initial_percent = 40;
    constexpr uint32_t placement_share = 50;
    uint32_t completed = 0;
    for (int32_t i = 0; i < count; ++i, completed += placement_share) {
        const auto& row = rows[static_cast<size_t>(i)];
        if (!row.name[0])
            continue;
        const auto index = sim_ensure_feature_def(table, row.name);
        if (index == OA_KINGDOMS_NO_FEATURE)
            continue;
        objects.definitions = table.definitions;
        const auto& feature = table.definitions[index];
        int32_t x = row.x;
        int32_t z = row.z;
        if ((feature.flags & OA_KINGDOMS_FEATURE_PICTURE) == 0) {
            z = centred_cell(z, feature.footprint_z);
            x = centred_cell(x, feature.footprint_x);
        }
        if (auto* plot = placement_cell(table.game, objects.plots, x, z))
            place_feature(objects, plot, index);
        progress = static_cast<uint8_t>(initial_percent + static_cast<int32_t>(completed) / count);
    }
}

void sim_link_feature_wrecks(
    FeatureTable& table,
    uint8_t& wreck_percent,
    std::span<uint16_t> pending,
    const FeatureWreckHooks& hooks
) noexcept {
    constexpr int32_t percent_scale = 100;
    constexpr std::size_t replacement_name_bytes = 256;
    char name[replacement_name_bytes]{};
    int32_t progress = percent_scale;
    for (int32_t i = 0; i < table.game.feature_def_count; ++i) {
        const auto index = static_cast<std::size_t>(i);
        if (!hooks.select)
            not_implemented("select feature definition");
        const oa_ref32 block = hooks.select(hooks.context, table.definitions[index]);
        if (!hooks.read)
            not_implemented("read feature replacement");
        // Loading a replacement can extend the table. Keep the index and
        // the selected block across both lookups.
        table.definitions[index].dead_feature =
            hooks.read(hooks.context, block, std::span<char>{name}, "featuredead", "")
                ? sim_ensure_feature_def(table, name)
                : OA_KINGDOMS_NO_FEATURE;
        table.definitions[index].burnt_feature =
            hooks.read(hooks.context, block, std::span<char>{name}, "featureburnt", "")
                ? sim_ensure_feature_def(table, name)
                : OA_KINGDOMS_NO_FEATURE;
        wreck_percent = static_cast<uint8_t>(progress / table.game.feature_def_count);
        progress += percent_scale;
    }

    for (int32_t i = 0; i < table.game.feature_def_count; ++i) {
        auto& root = table.definitions[static_cast<std::size_t>(i)];
        if ((root.flags & OA_KINGDOMS_FEATURE_DECAYS) == 0)
            continue;
        std::size_t count = 0;
        const auto append = [&](uint16_t link) {
            if (count == pending.size()) {
                std::fputs("list full: feature replacements\n", stderr);
                std::fflush(stderr);
                std::abort();
            }
            pending[count++] = link;
        };
        append(static_cast<uint16_t>(i));
        for (std::size_t cursor = 0; cursor < count; ++cursor) {
            const auto& current = table.definitions[pending[cursor]];
            if ((current.flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) != 0 &&
                (current.flags & OA_KINGDOMS_FEATURE_BLOCKING) != 0) {
                root.flags &= ~OA_KINGDOMS_FEATURE_DECAYS;
                break;
            }
            for (const uint16_t link : {current.dead_feature, current.burnt_feature}) {
                if (link == OA_KINGDOMS_NO_FEATURE)
                    continue;
                bool seen = false;
                for (std::size_t previous = 0; previous < count; ++previous) {
                    if (pending[previous] == link)
                        seen = true;
                }
                if (!seen)
                    append(link);
            }
        }
    }
}

namespace {

/// Packs the column below the row, wrapping the two coordinates separately.
[[nodiscard]] uint32_t shore_pair(int32_t column, int32_t row) noexcept {
    return static_cast<uint16_t>(column) | (static_cast<uint32_t>(row) << 16);
}

/// Looks up a signed tile in the match's row-major plot array.
[[nodiscard]] const map::MapPlot* shore_plot(const map::MapWorld& world, int16_t x, int16_t z) {
    if (!world.plots)
        return nullptr;
    const KingdomsGame& game = *world.game;
    const auto count =
        static_cast<std::size_t>(game.map_tiles_x) * static_cast<std::size_t>(game.map_tiles_y);
    return map::map_plot_cell(game, {world.plots, count}, x, z);
}

/// Resolves a sacred site, including a plot that points back to its anchor.
[[nodiscard]] const KingdomsFeature*
sacred_definition(const map::MapWorld& world, const map::MapPlot* plot) {
    if (!plot || !world.features)
        return nullptr;
    const uint16_t index = map::feature_index(*world.game, *plot);
    if (index >= map::feature_index_limit ||
        (plot->feature != map::feature_continuation && index >= world.game->feature_def_count))
        return nullptr;
    const float strength = world.features[index].sacred_site;
    return strength > 0.0f || strength < 0.0f ? &world.features[index] : nullptr;
}

/// Converts the centre to the top left tile, wrapping before the signed shift.
[[nodiscard]] int32_t shore_origin(int32_t coordinate, int16_t width) noexcept {
    constexpr uint32_t half_tile = 1u << (movement::path_position_tile_shift - 1);
    const auto adjusted =
        static_cast<uint32_t>(coordinate) - static_cast<uint32_t>(width) * half_tile + half_tile;
    return static_cast<int32_t>(adjusted) >> movement::path_position_tile_shift;
}

/// A placement rectangle with packed column and row in both words.
struct ShoreRect {
    uint32_t origin{};
    uint32_t extent{};
};

/// Adds a margin on each side of a start, sacred site or shore point.
[[nodiscard]] ShoreRect
shore_rect(movement::PathTile tile, int32_t margin, int32_t width, int32_t depth) noexcept {
    return {
        shore_pair(tile.column - margin, tile.row - margin),
        shore_pair(width + margin * 2, depth + margin * 2)
    };
}

/// Uses the footprint only for a centre that still holds a sacred site.
[[nodiscard]] ShoreRect
centre_rect(movement::PathTile tile, bool site, const map::MapWorld& world) {
    constexpr int32_t centre_margin = 6;
    if (site) {
        const map::MapPlot* plot =
            shore_plot(world, static_cast<int16_t>(tile.column), static_cast<int16_t>(tile.row));
        if (const KingdomsFeature* feature = sacred_definition(world, plot)) {
            return shore_rect(tile, centre_margin, feature->footprint_x, feature->footprint_z);
        }
    }
    return shore_rect(tile, centre_margin, 1, 1);
}

} // namespace

uint8_t sim_nearest_open_feature(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    const map::CellPoint& origin,
    int32_t radius,
    uint32_t& cell,
    std::span<const movement::PathShoreSample> sites,
    const map::MapWorld& world,
    const map::FootprintHooks& hooks
) {
    constexpr int32_t tile_units = 16;
    constexpr int32_t test_footprint = 1;
    const int32_t x = shore_origin(origin.x, def.footprint_x);
    const int32_t z = shore_origin(origin.z, def.footprint_z);
    int32_t best = static_cast<int32_t>(static_cast<uint32_t>(radius) * 2u);
    uint8_t found = 0;
    for (const auto& site : sites) {
        if (!site.live)
            continue;
        const auto column = static_cast<int16_t>(site.tile.column);
        const auto row = static_cast<int16_t>(site.tile.row);
        // Each scaled axis fits in twenty magnitude bits. Both
        // squares and their sum are exact before the square root.
        const double dx = (x - column) * tile_units;
        const double dz = (z - row) * tile_units;
        const int32_t distance =
            static_cast<int32_t>(oa::base::game_math::square_root(dx * dx + dz * dz));
        if (distance > radius)
            continue;
        const auto* plot = shore_plot(world, column, row);
        if (!sacred_definition(world, plot) || distance >= best)
            continue;
        const uint32_t candidate = shore_pair(column, row);
        int32_t height{};
        if (map::map_test_move_cells(
                def, yard, 0, candidate, test_footprint, 0, height, world, hooks
            ) != 0) {
            found = 1;
            cell = candidate;
            best = distance;
        }
    }
    return found;
}

void sim_cluster_shore_records(
    const orders::YardGrid& yard,
    std::span<const movement::PathShoreSample, movement::path_start_count> starts,
    std::span<const movement::PathShoreSample> sites,
    const map::MapWorld& world,
    ShoreClusters& groups,
    std::span<uint32_t> border
) {
    constexpr int32_t absent = -1;
    constexpr int32_t unassigned = 0;
    constexpr int32_t shore_margin = 10;
    constexpr uint32_t check_border = 1;
    if (sites.size() > groups.sites.size())
        not_implemented("shore site list full");
    groups.site_count = sites.size();

    // A centre and its shore slots have distinct membership. A start without
    // any shore can still lead a centre group.
    const auto cluster = [&](bool shores, uint32_t& count) {
        count = 0;
        const auto visit = [&](auto action) {
            const auto scan = [&](std::span<const movement::PathShoreSample> samples,
                                  std::span<ShoreGroups> rows,
                                  bool site) {
                for (std::size_t i = 0; i < samples.size(); ++i) {
                    const auto& sample = samples[i];
                    if (shores) {
                        for (int32_t slot = 0; slot < movement::path_shore_slots; ++slot) {
                            const auto point = sample.shores[slot];
                            action(
                                rows[i].directions[slot],
                                sample.live && point.column != UINT16_MAX,
                                point,
                                site
                            );
                        }
                    } else {
                        action(rows[i].centre, sample.live != 0, sample.tile, site);
                    }
                }
            };
            scan(starts, groups.starts, false);
            scan(sites, groups.sites, true);
        };
        visit([&](int32_t& group, bool live, movement::PathTile, bool) {
            group = live ? unassigned : absent;
        });

        // Earlier entries are already settled. The first open entry in each
        // pass leads the group and only later entries need probing.
        for (;;) {
            bool seeded = false;
            ShoreRect seed{};
            visit([&](int32_t& group, bool, movement::PathTile tile, bool site) {
                if (group != unassigned)
                    return;
                const ShoreRect rect =
                    shores ? shore_rect(tile, shore_margin, 1, 1) : centre_rect(tile, site, world);
                if (!seeded) {
                    seeded = true;
                    seed = rect;
                    group = static_cast<int32_t>(++count);
                    return;
                }
                orders::PlacementCells cells{border.data(), static_cast<int32_t>(border.size())};
                if (orders::sim_probe_placement(
                        yard,
                        seed.origin,
                        seed.extent,
                        rect.origin,
                        rect.extent,
                        check_border,
                        0,
                        cells
                    )) {
                    group = static_cast<int32_t>(count);
                }
            });
            if (!seeded)
                break;
        }
    };
    cluster(false, groups.centre_count);
    cluster(true, groups.shore_count);
}

namespace {
namespace reclaim {

namespace math = oa::base::game_math;

constexpr uint32_t cancel = 2;
constexpr uint32_t interrupted = 0x200;
constexpr uint32_t building = 8;
constexpr uint32_t motion_mask = 0xc;
constexpr uint32_t wait_pieces = 0x700;
constexpr uint32_t hold_pieces = 2;
constexpr uint32_t hold_ticks = 2;
constexpr uint32_t quiet_ticks = 300;
constexpr int32_t smoke_threshold = 15;
constexpr double extra_time = 15.0;
constexpr uint32_t heading_range = 0x2492;
constexpr uint32_t distance_range = 8;
constexpr uint32_t retry_range = 25;
constexpr uint32_t fixed_shift = 16;
constexpr uint16_t animation_mark = 0x800;
constexpr int32_t advance = 1;
constexpr int32_t repeat = 4;
constexpr int32_t done = 5;
constexpr int32_t unsupported = 7;
constexpr int32_t failed = 8;
constexpr uint8_t begin = 0;
constexpr uint8_t approach = 1;
constexpr uint8_t start_work = 2;
constexpr uint8_t aim = 3;
constexpr uint8_t wait = 4;
constexpr uint8_t hold = 5;
constexpr uint8_t finish = 6;

/// Requires a match operation on the path that uses it.
template <class T>
T require(T call, const char* name) {
    if (!call)
        not_implemented(name);
    return call;
}

/// Takes the next free goal slot and constructs a flying goal there.
void attach(
    FeatureReclaimEnv& env,
    orders::KingdomsOrder& order,
    map::CellPoint point,
    uint16_t value,
    bool radius
) {
    auto& store = *require(env.goals, "goal store");
    static_assert(sizeof(movement::VtolGoal) <= orders::goal_slot_bytes);
    uint32_t slot = store.cursor;
    for (uint32_t left = store.slot_count; left != 0; --left) {
        if (++slot >= store.slot_count)
            slot = 0;
        if (store.in_use[slot] != 0)
            continue;
        store.in_use[slot] = 1;
        store.cursor = slot;
        auto* bytes = store.bytes + static_cast<std::size_t>(slot) * orders::goal_slot_bytes;
        auto& goal = *::new (bytes) movement::VtolGoal{};
        movement::GoalNavigator navigator{};
        navigator.unit = order.bound;
        (void)movement::path_init_vtol_goal_at_point(goal, &navigator, point, env.goal);
        constexpr oa_ref32 target_kind = 2;
        goal.owner = {target_kind, order.self};
        if (radius)
            orders::air_goal_set_arrival_radius(goal, static_cast<int16_t>(value));
        else
            orders::air_goal_set_bearing(goal, value);
        require(env.queue.replace_goal, "replace_goal")(env.queue.context, order, slot + 1u);
        return;
    }
    std::fputs("goal list full\n", stderr);
    std::abort();
}

/// Keeps a marked animation from expiring during the flyer's pass.
void refresh(
    const KingdomsGame& game,
    FeatureReclaimEnv& env,
    const map::CellPoint& target,
    const KingdomsFeature& feature
) {
    const auto* anchor = map::map_plot_cell_follow_feature(game, env.events.objects.plots, target);
    if (!anchor || anchor->feature >= map::feature_index_limit ||
        anchor->feature >= game.feature_def_count || (anchor->marks & animation_mark) == 0)
        return;
    const auto slot =
        static_cast<std::size_t>(anchor->back_z) | (static_cast<std::size_t>(anchor->back_x) << 8);
    if (env.events.objects.animations.empty() && slot == 0)
        return;
    if (slot >= env.events.objects.animations.size())
        not_implemented("feature animation");
    env.events.objects.animations[slot].decompose_time = feature.decompose_time;
}

} // namespace reclaim
} // namespace

int32_t sim_order_reclaim_feature(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    orders::KingdomsOrder& order,
    uint32_t command,
    FeatureReclaimEnv& env
) {
    using namespace reclaim;
    auto& objects = env.events.objects;
    const auto& game = objects.game;
    auto& random_state = env.events.random_state;
    const auto stop = [&](int32_t result) {
        orders::net_send_unit_activity(unit, building, 0, env.activity);
        return result;
    };
    if ((command & cancel) != 0)
        return stop(done);
    const map::CellPoint target{order.pos_x, order.pos_y, order.pos_z};
    if (!order.target && !target.x && !target.z && !target.y)
        return stop(failed);
    uint32_t cell{};
    uint32_t footprint{};
    const uint16_t index =
        sim_feature_at_point(game, objects.plots, objects.definitions, target, &cell, &footprint);
    if (index == map::feature_none) {
        require(env.hooks.say, "unit chat")(env.hooks.context, unit, "UNITCHATTER_RECLAIMFAILED");
        return stop(failed);
    }
    if (index >= objects.definitions.size())
        not_implemented("feature definition");
    const auto& feature = objects.definitions[index];
    const auto* plot = map::map_plot_cell_at_world(game, objects.plots, target);
    if (orders::feature_low_byte_mark(
            plot, game, objects.definitions.data(), objects.animations.data()
        ) == 0)
        return stop(failed);
    switch (order.state) {
    case begin:
        if (!unit.motion || !(definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) ||
            !(definition.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM))
            return unsupported;
        require(env.flight.play_and_post, "play_and_post")(
            env.flight.context, unit.script, "MaybeBuilding", 0, 1
        );
        movement::sim_begin_flight(
            unit,
            static_cast<int32_t>(order.self),
            0,
            0,
            env.motion,
            game,
            env.links,
            env.classes,
            env.flight
        );
        return advance;
    case approach:
        attach(env, order, target, static_cast<uint16_t>(definition.build_distance * 2u), true);
        order.pieces = wait_pieces;
        return advance;
    case start_work:
        if (command & interrupted)
            return failed;
        require(env.flight.clear_weapon_busy, "clear_weapon_busy")(env.flight.context, &unit, 3);
        orders::net_send_unit_activity(unit, building, 1, env.activity);
        order.count = math::truncate_low32(static_cast<double>(feature.energy) + extra_time);
        return advance;
    case aim: {
        const map::CellPoint from{unit.pos_x, unit.pos_y, unit.pos_z};
        uint32_t angle = static_cast<uint32_t>(movement::sim_heading_between_points(from, target));
        angle -= math::random_bounded(random_state, heading_range);
        angle += math::random_bounded(random_state, heading_range);
        const uint32_t nearer = math::random_bounded(random_state, distance_range);
        const uint32_t farther = math::random_bounded(random_state, distance_range);
        const auto distance =
            static_cast<int32_t>((definition.build_distance - nearer + farther) << fixed_shift);
        const auto heading = static_cast<uint16_t>(angle);
        const auto dx = math::sine_scaled(heading, distance);
        const auto dz = math::cosine_scaled(heading, distance);
        const map::CellPoint point{
            static_cast<int32_t>(static_cast<uint32_t>(target.x) + static_cast<uint32_t>(dx)),
            target.y,
            static_cast<int32_t>(static_cast<uint32_t>(target.z) + static_cast<uint32_t>(dz))
        };
        attach(env, order, point, heading, false);
        order.state = hold;
        return repeat;
    }
    case wait:
        if ((unit.flags & motion_mask) && math::random_bounded(random_state, retry_range))
            return advance;
        order.state = aim;
        return repeat;
    case hold: {
        order.pieces = hold_pieces;
        orders::sim_sleep_piece(order, hold_ticks, game);
        order.count = static_cast<int32_t>(static_cast<uint32_t>(order.count) - hold_ticks);
        if (order.count <= 0)
            return advance;
        const uint32_t until = game.sim_tick + quiet_ticks;
        if (until > unit.callback_cleared)
            unit.callback_cleared = until;
        if (order.count > smoke_threshold)
            require(env.hooks.burst, "particle burst")(
                env.hooks.context, unit.script_machine, 0, 0
            );
        refresh(game, env, {order.pos_x, order.pos_y, order.pos_z}, feature);
        order.state = wait;
        return repeat;
    }
    case finish:
        (void)net_send_map_tile_followup(env.events, unit, target);
        return stop(done);
    default:
        return unsupported;
    }
}

} // namespace oa::kingdoms::sim::features
