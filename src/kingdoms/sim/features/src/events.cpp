// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match feature actions, including their local animation and map changes.
#include "oa/kingdoms/sim/features/events.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/features.hpp"

#include <cstddef>
#include <span>

namespace oa::kingdoms::sim::features {

namespace {

constexpr uint16_t animated = 0x800;
constexpr uint8_t burning = 1;
constexpr uint8_t reclaimed = 2;
constexpr uint8_t has_shadow = 4;
constexpr uint8_t remote = 8;
constexpr uint8_t initial_metal = 10;
constexpr uint32_t network_session = 3;
constexpr uint8_t destroyed_action = 1;
constexpr uint8_t burn_action = 2;
constexpr uint8_t reclaim_action = 3;
constexpr auto slot_count = OA_KINGDOMS_FEATURE_ANIM_COUNT;

/// Checks the operation or the record on the branch that uses it.
template <typename T>
T require(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Turns a cell lookup into a writable plot of this match.
map::MapPlot* cell(FeatureObjects& objects, int32_t x, int32_t z) {
    const auto* plot = map::map_plot_cell(objects.game, objects.plots, x, z);
    return plot ? &objects.plots[static_cast<std::size_t>(plot - objects.plots.data())] : nullptr;
}

/// Reads the counter or animation index stored in the continuation bytes.
uint16_t counter(const map::MapPlot& plot) {
    return static_cast<uint16_t>(plot.back_z | (plot.back_x << 8));
}

/// Writes the counter or animation index, low byte first.
void set_counter(map::MapPlot& plot, uint16_t value) {
    plot.back_z = static_cast<uint8_t>(value);
    plot.back_x = static_cast<uint8_t>(value >> 8);
}

/// Associates an active animation with the feature at the anchor.
void mark(map::MapPlot& plot, int32_t index) {
    plot.marks |= animated;
    set_counter(plot, static_cast<uint16_t>(index));
}

/// Reads the first ten seats. The extra sentinel record never takes part.
std::span<const KingdomsPlayer> seats(const KingdomsGame& game) {
    return {game.players, OA_KINGDOMS_PLAYER_COUNT};
}

namespace records = oa::sim::match_records;
constexpr records::SeatRules rules{0, 1, 2, 3, UINT32_MAX};

/// Access to the match's transport ids and machine status.
struct Seat {
    static uint32_t id(const KingdomsPlayer& seat) { return seat.directplay_id; }

    static uint8_t status(const KingdomsPlayer& seat) { return seat.status; }

    static uint32_t in_use(const KingdomsPlayer& seat) { return seat.occupied; }
};

/// A host search checks setup records even for unoccupied seats.
struct Host {
    static bool in_use(const KingdomsPlayer&) { return true; }

    static uint8_t mark(const KingdomsPlayerInfo& info) { return info.host; }
};

/// Reads a player's setup block.
const KingdomsPlayerInfo* setup(const FeatureEvents& events, const KingdomsPlayer& seat) {
    return require(
        require(events.info, "player_info")(events.context, seat.player_info), "player_info"
    );
}

/// Resolves the first marked host's id.
uint32_t host_id(const FeatureEvents& events) {
    const auto players = seats(events.objects.game);
    const auto index = records::host_seat_index<KingdomsPlayer, Host, Host>(
        players, UINT8_MAX, [&](const KingdomsPlayer& player) { return setup(events, player); }
    );
    return records::seat_id<KingdomsPlayer, Seat>(players, index, rules);
}

/// Resolves the first player this machine simulates.
uint32_t local_id(const FeatureEvents& events) {
    return records::first_machine_player_id<KingdomsPlayer, Seat>(
        seats(events.objects.game), rules
    );
}

/// Tests the current mission before sending a match record.
bool networked(const FeatureEvents& events) {
    return require(events.session_kind, "session_kind")(
               events.context, events.objects.game.mission
           ) == network_session;
}

/// Announces one completed map change.
void announce(const FeatureEvents& events, uint32_t sender, uint8_t action, int32_t x, int32_t z) {
    require(events.broadcast, "broadcast_feature")(
        events.context,
        sender,
        FeatureEvent{action, static_cast<uint16_t>(x), static_cast<uint16_t>(z)}
    );
}

/// Picture cursors share the model and position storage. Preserve the bytes
/// the sequence operation leaves alone.
void bind_picture(
    const FeatureEvents& events, FeatureAnimation& animation, std::size_t offset, oa_ref32 sequence
) {
    const auto* frames = require(events.sequence, "feature sequence")(events.context, sequence);
    oa::sim::sprite_animation::Cursor cursor{};
    oa::sim::sprite_animation::initialize(cursor, require(frames, "feature sequence"), 0);
    auto value = picture_cursor(animation, offset);
    value.frame = cursor.frame_index;
    value.remaining = cursor.remaining_ticks;
    value.repeat = cursor.repeat_flag;
    value.sequence = sequence;
    set_picture_cursor(animation, offset, value);
}

/// Sets or clears the shadow bit according to the sequence chosen.
void shadow(const FeatureEvents& events, FeatureAnimation& animation, oa_ref32 sequence) {
    if (sequence) {
        bind_picture(events, animation, offsetof(FeatureAnimation, pos_z), sequence);
        animation.allow |= has_shadow;
    } else {
        animation.allow &= static_cast<uint8_t>(~has_shadow);
    }
}

/// Tries to light a neighbouring, unmarked feature. Only flammable
/// candidates draw from the match random stream.
void spread(FeatureEvents& events, int32_t x, int32_t z) {
    const auto* plot = cell(events.objects, x, z);
    if (!plot || plot->feature >= map::feature_index_limit || (plot->marks & animated))
        return;
    const auto& target = events.objects.definitions[plot->feature];
    constexpr uint32_t percent = 100;
    if ((target.flags & OA_KINGDOMS_FEATURE_FLAMABLE) &&
        oa::base::game_math::random_bounded(events.random_state, percent) < target.spread_chance)
        net_send_map_tile_action(events, x, z, 0);
}
} // namespace

void net_send_map_tile_action(FeatureEvents& events, int32_t x, int32_t z, int32_t received) {
    auto& objects = events.objects;
    auto* plot = cell(objects, x, z);
    if (!plot || plot->feature >= map::feature_index_limit || (plot->marks & animated))
        return;
    const auto& def = objects.definitions[plot->feature];
    if (!def.seq_name_burn)
        return;
    const auto index = sim_take_feature_slot(objects);
    if (index >= slot_count)
        return;
    auto& anim = objects.animations[static_cast<std::size_t>(index)];
    anim.definition = plot->feature;
    mark(*plot, index);
    anim.allow |= burning;
    anim.cell_x = static_cast<int16_t>(x);
    anim.cell_z = static_cast<int16_t>(z);
    const uint32_t half = def.spark_time / 2u;
    anim.burn_timer =
        static_cast<uint8_t>(half + oa::base::game_math::random_bounded(events.random_state, half));
    anim.allow = static_cast<uint8_t>((anim.allow & ~remote) | ((received & 1) ? remote : 0));
    bind_picture(events, anim, offsetof(FeatureAnimation, model), def.seq_name_burn);
    if (!def.seq_name_front_flame && !def.seq_name_back_flame) {
        shadow(events, anim, def.seq_name_burn_shadow);
    } else {
        if (def.seq_name_front_flame)
            bind_picture(
                events, anim, offsetof(FeatureAnimation, front_flame), def.seq_name_front_flame
            );
        if (def.seq_name_back_flame)
            bind_picture(
                events, anim, offsetof(FeatureAnimation, back_flame), def.seq_name_back_flame
            );
    }
    if (!received)
        announce(events, local_id(events), burn_action, x, z);
}

void sim_replace_feature(FeatureEvents& events, int32_t x, int32_t z, uint8_t reclaim) {
    auto& objects = events.objects;
    auto* plot = cell(objects, x, z);
    if (!plot || plot->feature >= map::feature_index_limit)
        return;
    uint16_t replacement =
        reclaim ? map::feature_none : objects.definitions[plot->feature].dead_feature;
    const auto* anim = (plot->marks & animated) ? &objects.animations[counter(*plot)] : nullptr;
    if (anim && (anim->allow & reclaimed))
        replacement = map::feature_none;
    (void)net_test_feature_cell(objects, plot, reclaim);
    if (anim) {
        const map::CellPoint point{anim->pos_x, anim->pos_y, anim->pos_z};
        const core::battle::AxisAngles angles{anim->angle_xy, anim->angle_xz, anim->angle_yz};
        (void)net_place_map_object(objects, plot, replacement, &point, &angles, initial_metal);
    } else {
        (void)net_place_map_object(objects, plot, replacement, nullptr, nullptr, initial_metal);
    }
}

void net_apply_map_tile_action(FeatureEvents& events, int32_t x, int32_t z, int32_t reclaim) {
    auto& objects = events.objects;
    auto* plot = cell(objects, x, z);
    if (plot && plot->feature == map::feature_continuation) {
        x -= plot->back_x;
        z -= plot->back_z;
        plot = cell(objects, x, z);
    }
    if (!plot || plot->feature >= map::feature_index_limit)
        return;
    const auto& def = objects.definitions[plot->feature];
    if (reclaim) {
        const auto index = sim_take_feature_slot(objects);
        // Reclaim alone accepts the slot just past the normal pool.
        if (index > slot_count) {
            sim_replace_feature(events, x, z, 1);
            return;
        }
        if (static_cast<std::size_t>(index) >= objects.animations.size())
            not_implemented("reclaim_animation");
        auto& anim = objects.animations[static_cast<std::size_t>(index)];
        anim.definition = plot->feature;
        anim.allow = static_cast<uint8_t>(
            (anim.allow & ~(burning | reclaimed)) | ((reclaim & 1) ? reclaimed : 0)
        );
        anim.cell_x = static_cast<int16_t>(x);
        anim.cell_z = static_cast<int16_t>(z);
        anim.state = 1;
        anim.scale = 1.0f;
        if (plot->marks & animated) {
            const auto prior = counter(*plot);
            auto& old = objects.animations[prior];
            anim.pos_x = old.pos_x;
            anim.pos_y = old.pos_y;
            anim.pos_z = old.pos_z;
            anim.model = old.model;
            old.model = 0;
            auto free_head = static_cast<int32_t>(objects.game.feature_extra);
            sim_unlink_feature_slot(objects.animations.data(), prior, &free_head, objects.game);
            objects.game.feature_extra = static_cast<uint32_t>(free_head);
        }
        mark(*plot, index);
        return;
    }
    if (!(def.flags & OA_KINGDOMS_FEATURE_PICTURE) || !def.seq_name_die) {
        sim_replace_feature(events, x, z, 0);
        return;
    }
    if (plot->marks & animated)
        return;
    const auto index = sim_take_feature_slot(objects);
    if (index >= slot_count)
        return;
    auto& anim = objects.animations[static_cast<std::size_t>(index)];
    anim.definition = plot->feature;
    mark(*plot, index);
    bind_picture(events, anim, offsetof(FeatureAnimation, model), def.seq_name_die);
    shadow(events, anim, def.seq_name_die_shadow);
    anim.allow &= static_cast<uint8_t>(~(burning | reclaimed));
    anim.cell_x = static_cast<int16_t>(x);
    anim.cell_z = static_cast<int16_t>(z);
}

uint32_t net_send_map_tile_followup(
    FeatureEvents& events, const KingdomsUnit& unit, const map::CellPoint& point
) {
    const auto& objects = events.objects;
    constexpr int32_t cell_width = 16 << 16;
    const auto x = point.x / cell_width;
    const auto z = point.z / cell_width;
    const auto* plot = map::map_plot_cell(objects.game, objects.plots, x, z);
    if (!plot || (plot->feature < map::feature_index_limit &&
                  plot->feature >= objects.game.feature_def_count))
        return 0;
    const auto definition = map::feature_index(objects.game, *plot);
    if (definition >= map::feature_index_limit)
        return 0;
    if ((plot->marks & animated) &&
        (objects.definitions[definition].flags & OA_KINGDOMS_FEATURE_PICTURE))
        return 0;
    net_apply_map_tile_action(events, x, z, 1);
    if (networked(events)) {
        const auto* player = require(
            require(events.player, "unit_player")(events.context, unit.seat), "unit_player"
        );
        announce(events, player->directplay_id, reclaim_action, x, z);
    }
    return 1;
}

void sim_spread_feature_fire(
    FeatureEvents& events, const KingdomsFeature& feature, map::CellIndex origin
) {
    constexpr int32_t radius = 3;
    for (int32_t z = origin.z - radius; z <= origin.z + radius; ++z)
        for (int32_t x = origin.x - radius; x <= origin.x + radius; ++x)
            if (x != origin.x || z != origin.z)
                spread(events, x, z);
    const auto& objects = events.objects;
    auto previous = origin;
    auto x = static_cast<uint32_t>(origin.x) << 16;
    auto z = static_cast<uint32_t>(origin.z) << 16;
    constexpr int32_t steps = 5;
    for (int32_t i = 0; i < steps; ++i) {
        x += 2u * static_cast<uint32_t>(objects.game.wind_x);
        z += 2u * static_cast<uint32_t>(objects.game.wind_y);
        const map::CellIndex next{static_cast<int16_t>(x >> 16), static_cast<int16_t>(z >> 16)};
        if (next.x != previous.x || next.z != previous.z) {
            spread(events, next.x, next.z);
            previous = next;
        }
    }
    if (feature.burn_weapon) {
        const uint32_t key =
            static_cast<uint16_t>(origin.x) | (static_cast<uint32_t>(origin.z) << 16);
        const auto point = sim_feature_centre(objects.game, objects.plots, key, feature);
        require(events.ignite, "ignite_feature")(events.context, feature.burn_weapon, point);
    }
}

void sim_restore_burnt_feature(FeatureEvents& events, const FeatureAnimation& animation) {
    auto& objects = events.objects;
    if (auto* plot = cell(objects, animation.cell_x, animation.cell_z)) {
        const auto replacement = objects.definitions[animation.definition].burnt_feature;
        (void)net_test_feature_cell(objects, plot, 0);
        if (replacement != map::feature_none)
            (void)net_place_map_object(objects, plot, replacement, nullptr, nullptr, initial_metal);
    }
}

void net_send_tile_damage(
    FeatureEvents& events, map::MapPlot* plot, int32_t x, int32_t z, uint16_t damage, int32_t fire
) {
    if (events.suppress_damage || !plot || plot->feature >= map::feature_index_limit)
        return;
    auto& objects = events.objects;
    const auto& def = objects.definitions[plot->feature];
    if (def.flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE)
        return;
    const bool network = networked(events);
    if (network && !setup(events, objects.game.players[objects.game.periodic_seat])->host) {
        const auto host = host_id(events);
        const FeatureDamageRequest request{
            .x = static_cast<uint16_t>(x),
            .z = static_cast<uint16_t>(z),
            .amount = damage,
            .fire = static_cast<uint8_t>(fire)
        };
        require(events.directed, "send_feature_damage")(
            events.context, local_id(events), host, request
        );
        return;
    }
    if (plot->marks & animated) {
        if (def.flags & OA_KINGDOMS_FEATURE_PICTURE)
            return;
        auto& anim = objects.animations[counter(*plot)];
        if (x != anim.cell_x || z != anim.cell_z)
            return;
        anim.damage = static_cast<uint16_t>(anim.damage + damage);
        if (anim.damage < def.damage)
            return;
    } else if (fire && (def.flags & OA_KINGDOMS_FEATURE_FLAMABLE)) {
        net_send_map_tile_action(events, x, z, 0);
        return;
    } else {
        const uint32_t sum = static_cast<uint32_t>(damage) + counter(*plot);
        if (sum < def.damage) {
            set_counter(*plot, static_cast<uint16_t>(sum));
            return;
        }
    }
    net_apply_map_tile_action(events, x, z, 0);
    if (network)
        announce(events, local_id(events), destroyed_action, x, z);
}
} // namespace oa::kingdoms::sim::features
