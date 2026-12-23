// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match feature actions, including their local animation and map changes.
#include "oa/kingdoms/sim/features/events.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/features/picture_cursor.hpp"
#include "oa/sim/features_shared/burning.hpp"
#include "placement_access.hpp"

#include <cstddef>
#include <span>

namespace oa::kingdoms::sim::features {

namespace {

constexpr uint8_t burning = 1;
constexpr uint8_t reclaimed = PlacementAccess::reclaimed_bit;
constexpr uint8_t has_shadow = 4;
constexpr uint8_t remote = 8;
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
    auto value = picture_cursor(animation, offset);
    picture::bind(value, require(frames, "feature sequence"), sequence);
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

namespace shared = oa::sim::features_shared;

/// PlacementAccess with what a fire, a hit and the pictures that end a
/// feature need.
struct FireAccess : PlacementAccess {
    /// A feature is struck for an amount, by something that may start fires.
    struct Hit {
        uint16_t damage{};
        int32_t fire{};
    };

    FeatureEvents& events;
    /// The caller's word for a fire lit elsewhere or for a reclaim. Any value
    /// but zero counts; the animation keeps its low bit.
    int32_t given{};
    /// Whether the battle is a network game; settled_elsewhere finds out.
    bool network{};

    /// Reads and changes the match the events name.
    ///
    /// @param events match state and operations
    /// @param given the caller's word for a fire lit elsewhere or a reclaim
    explicit FireAccess(FeatureEvents& events, int32_t given = 0)
        : PlacementAccess{events.objects}, events(events), given(given) {}

    /// Tests for a feature that fire lights.
    static bool is_flammable(const KingdomsFeature& definition) noexcept {
        return (definition.flags & OA_KINGDOMS_FEATURE_FLAMABLE) != 0;
    }

    /// Tests for the pictures of a fire or a destruction. A reclaim has none.
    static bool has_pictures(const KingdomsFeature& definition, shared::Pictures kind) noexcept {
        switch (kind) {
        case shared::Pictures::burning:
            return definition.seq_name_burn != 0;
        case shared::Pictures::dying:
            return definition.seq_name_die != 0;
        case shared::Pictures::reclaimed:
            break;
        }
        return false;
    }

    /// Names the feature an animation plays over, and its anchor.
    static void
    begin_pictures(FeatureAnimation& animation, uint16_t word, int32_t x, int32_t z) noexcept {
        animation.definition = word;
        animation.cell_x = static_cast<int16_t>(x);
        animation.cell_z = static_cast<int16_t>(z);
    }

    /// Starts the picture, then its shadow. A fire with a flame in front or
    /// behind starts those and leaves the shadow as it was.
    void start_pictures(
        FeatureAnimation& animation, const KingdomsFeature& definition, shared::Pictures kind
    ) const {
        const bool fire = kind == shared::Pictures::burning;
        bind_picture(
            events,
            animation,
            offsetof(FeatureAnimation, model),
            fire ? definition.seq_name_burn : definition.seq_name_die
        );
        if (!fire) {
            shadow(events, animation, definition.seq_name_die_shadow);
            return;
        }
        if (!definition.seq_name_front_flame && !definition.seq_name_back_flame) {
            shadow(events, animation, definition.seq_name_burn_shadow);
            return;
        }
        if (definition.seq_name_front_flame)
            bind_picture(
                events,
                animation,
                offsetof(FeatureAnimation, front_flame),
                definition.seq_name_front_flame
            );
        if (definition.seq_name_back_flame)
            bind_picture(
                events,
                animation,
                offsetof(FeatureAnimation, back_flame),
                definition.seq_name_back_flame
            );
    }

    /// Marks the animation as a fire that spreads when its timer runs out.
    void set_burning(FeatureAnimation& animation, uint8_t countdown, bool) const noexcept {
        animation.burn_timer = countdown;
        animation.allow = static_cast<uint8_t>(
            ((animation.allow | burning) & ~remote) | ((given & 1) ? remote : 0)
        );
    }

    /// Marks the animation as the end of a destroyed feature.
    static void set_ending(FeatureAnimation& animation, bool) noexcept {
        animation.allow &= static_cast<uint8_t>(~(burning | reclaimed));
    }

    /// Shrinks a reclaimed feature away in an animation of its own, which
    /// takes over the model of the animation the feature had. With no slot
    /// left the feature is removed at once.
    ///
    /// @return true: a reclaim plays no pictures
    /// @quirk The slot just past the pool is accepted.
    bool start_own_reclaim(map::MapPlot& plot, int32_t x, int32_t z) const {
        const auto index = sim_take_feature_slot(objects);
        if (index > slot_count) {
            sim_replace_feature(events, x, z, 1);
            return true;
        }
        if (static_cast<std::size_t>(index) >= objects.animations.size())
            not_implemented("reclaim_animation");
        auto& anim = objects.animations[static_cast<std::size_t>(index)];
        anim.definition = plot.feature;
        anim.allow = static_cast<uint8_t>(
            (anim.allow & ~(burning | reclaimed)) | ((given & 1) ? reclaimed : 0)
        );
        anim.cell_x = static_cast<int16_t>(x);
        anim.cell_z = static_cast<int16_t>(z);
        anim.state = 1;
        anim.scale = 1.0f;
        if (has_record(plot)) {
            const auto prior = slot_word(plot);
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
        set_has_record(plot, true);
        set_slot_word(plot, static_cast<uint16_t>(index));
        return true;
    }

    /// Draws from the match random stream.
    uint32_t draw(uint32_t limit) const {
        return oa::base::game_math::random_bounded(events.random_state, limit);
    }

    /// Returns the wind along the columns, in 16.16 cells a step.
    int32_t wind_x() const noexcept { return objects.game.wind_x; }

    /// Returns the wind along the rows, in 16.16 cells a step.
    int32_t wind_z() const noexcept { return objects.game.wind_y; }

    /// Applies the burning feature's effect at the middle of its footprint.
    void burn(const KingdomsFeature& definition, const map::CellPoint& point) const {
        require(events.ignite, "ignite_feature")(events.context, definition.burn_weapon, point);
    }

    /// A fire starts without a sound of its own.
    static void fire_lit(int32_t, int32_t) noexcept {}

    /// Announces a fire lit here.
    void announce_fire(int32_t x, int32_t z) const {
        announce(events, local_id(events), burn_action, x, z);
    }

    /// Announces a destroyed feature in a network game.
    void announce_destroyed(int32_t x, int32_t z) const {
        if (network)
            announce(events, local_id(events), destroyed_action, x, z);
    }

    /// Tests whether hits on features count at all.
    bool features_take_damage() const noexcept { return !events.suppress_damage; }

    /// Sends the hit to the host when this machine is a guest of a network
    /// game, and reports that nothing is to be applied here.
    bool settled_elsewhere(const Hit& hit, int32_t x, int32_t z) {
        network = networked(events);
        if (!network || setup(events, objects.game.players[objects.game.periodic_seat])->host)
            return false;
        const auto host = host_id(events);
        const FeatureDamageRequest request{
            .x = static_cast<uint16_t>(x),
            .z = static_cast<uint16_t>(z),
            .amount = hit.damage,
            .fire = static_cast<uint8_t>(hit.fire)
        };
        require(events.directed, "send_feature_damage")(
            events.context, local_id(events), host, request
        );
        return true;
    }

    /// Returns the damage points of a hit.
    static uint16_t amount(const Hit& hit) noexcept { return hit.damage; }

    /// Tests for a hit that lights what it strikes.
    static bool starts_fire(const Hit& hit) noexcept { return hit.fire != 0; }

    /// Returns the anchor an animation plays at.
    static shared::CellAt anchor_of(const FeatureAnimation& animation) noexcept {
        return {animation.cell_x, animation.cell_z};
    }

    /// Returns the feature an animation plays over.
    static uint16_t form_of(const FeatureAnimation& animation) noexcept {
        return animation.definition;
    }

    /// Returns the damage a model has taken.
    static uint16_t damage(const FeatureAnimation& animation) noexcept { return animation.damage; }

    /// Keeps the damage a model has taken.
    static void set_damage(FeatureAnimation& animation, uint16_t taken) noexcept {
        animation.damage = taken;
    }
};
} // namespace

void net_send_map_tile_action(FeatureEvents& events, int32_t x, int32_t z, int32_t received) {
    FireAccess access{events, received};
    shared::light(access, x, z, received != 0);
}

const FeatureAnimation*
burning_feature(const FeatureObjects& objects, const map::MapPlot& plot) noexcept {
    if (plot.feature >= objects.definitions.size() || !PlacementAccess::has_record(plot) ||
        !PlacementAccess::is_picture(objects.definitions[plot.feature]))
        return nullptr;
    const std::size_t slot = PlacementAccess::slot_word(plot);
    if (slot >= objects.animations.size() || !(objects.animations[slot].allow & burning))
        return nullptr;
    return &objects.animations[slot];
}

void sim_replace_feature(FeatureEvents& events, int32_t x, int32_t z, uint8_t reclaim) {
    PlacementAccess access{events.objects};
    oa::sim::features_shared::replace(access, x, z, reclaim != 0);
}

void net_apply_map_tile_action(FeatureEvents& events, int32_t x, int32_t z, int32_t reclaim) {
    FireAccess access{events, reclaim};
    shared::start_ending(access, x, z, reclaim != 0);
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
    if (PlacementAccess::has_record(*plot) &&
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
    FireAccess access{events};
    shared::spread_fire(access, feature, origin.x, origin.z);
}

void sim_restore_burnt_feature(FeatureEvents& events, const FeatureAnimation& animation) {
    FireAccess access{events};
    shared::burn_out(access, animation);
}

void net_send_tile_damage(
    FeatureEvents& events, map::MapPlot* plot, int32_t x, int32_t z, uint16_t damage, int32_t fire
) {
    if (!plot)
        return;
    FireAccess access{events};
    shared::damage(access, access.index_of(plot), x, z, {damage, fire});
}
} // namespace oa::kingdoms::sim::features
