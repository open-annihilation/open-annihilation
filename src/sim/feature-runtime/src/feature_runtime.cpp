// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/feature_runtime.hpp"

#include "oa/base/bytes.hpp"
#include "oa/sim/feature_lists.hpp"
#include "oa/sim/features_shared/burning.hpp"
#include "oa/sim/features_shared/placement.hpp"
#include "oa/sim/features_shared/tick.hpp"
#include "oa/sim/occupancy_shared/terrain.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <initializer_list>

namespace oa::sim::feature_runtime {
namespace {

constexpr uint32_t percent = 100;
constexpr int32_t cell_to_world_shift = 20;
static_assert(smoke_period == features_shared::smoke_period);
constexpr int32_t plot_world_units = 16;
constexpr const char* treeburn_sound = "treeburn";

/// Reads a 32-bit little-endian two's-complement value.
///
/// @param bytes the first of four bytes
/// @return the value
int32_t load_i32(const uint8_t* bytes) noexcept {
    return static_cast<int32_t>(base::bytes::load_le32(bytes));
}

/// Returns the unit standing on the plot's ground layer, 0 when there is none.
uint16_t plot_ground_unit(const MapPlot& plot) noexcept {
    return plot.ground_unit;
}

/// Returns the lowest map height over the plot and its neighbours.
uint8_t plot_low_height(const MapPlot& plot) noexcept {
    return plot.low_height;
}

// Continuation cells keep the z offset in the low byte and x in the high byte.
uint8_t back_z(const MapPlot& plot) noexcept {
    return static_cast<uint8_t>(plot.feature_record & 0xffu);
}

uint8_t back_x(const MapPlot& plot) noexcept {
    return static_cast<uint8_t>(plot.feature_record >> 8);
}

/// Returns the feature type a reclaimed feature leaves.
///
/// @param def feature type being reclaimed
/// @return its featurereclamate index, 0xffff for none
uint16_t reclamate_feature(const FeatureDef& def) noexcept {
    return def.reclamate_feature;
}

bool is_sprite(const FeatureDef& def) noexcept {
    return (def.flags & OA_FEATURE_FLAG_SPRITE) != 0;
}

int32_t map_width(const World& world) noexcept {
    return world.game.map_width;
}

std::size_t plot_count(const World& world) noexcept {
    if (world.plots == nullptr || world.game.map_width <= 0 || world.game.map_height <= 0)
        return 0;
    return static_cast<std::size_t>(world.game.map_width) *
           static_cast<std::size_t>(world.game.map_height);
}

MapPlot* plot_at(World& world, int32_t x, int32_t z) noexcept {
    return world_plot(&world, x, z);
}

const MapPlot* plot_at(const World& world, int32_t x, int32_t z) noexcept {
    return world_plot(const_cast<World*>(&world), x, z);
}

std::size_t plot_index(const World& world, const MapPlot* plot) noexcept {
    return static_cast<std::size_t>(plot - world.plots);
}

// FeatureDef by table index, or null past the table.
const FeatureDef* feature_def(const World& world, uint16_t index) noexcept {
    if (world.feature_defs == nullptr || index >= world.feature_def_count)
        return nullptr;
    return &world.feature_defs[index];
}

uint32_t random(const FeatureHost& host, uint32_t limit) noexcept {
    return host.random != nullptr ? host.random(host.context, limit) : 0u;
}

bool lookup_frame(
    const FeatureHost& host, oa_ref32 sequence, uint16_t frame, FeatureSequenceFrame& out
) noexcept {
    out = {};
    return sequence != 0 && host.sequence_frame != nullptr &&
           host.sequence_frame(host.context, sequence, frame, &out);
}

/// Returns how many ticks the cursor's frame stays up.
///
/// @param host feature host resolving the frame
/// @param sequence sequence reference
/// @param index frame to read
/// @return the frame duration, 0 when the frame is unknown, 0xffff with no sequence
uint16_t cursor_duration(const FeatureHost& host, oa_ref32 sequence, uint16_t index) noexcept {
    if (sequence == 0)
        return 0xffff;
    FeatureSequenceFrame frame;
    return lookup_frame(host, sequence, index, frame) ? frame.duration : 0;
}

/// Starts a cursor on a sequence at a frame.
///
/// @param host feature host resolving the sequence
/// @param[out] cursor cursor to start
/// @param sequence sequence ref
/// @param frame starting frame; frame 0 when out of range
void start_cursor(
    const FeatureHost& host, FeatureCursor& cursor, oa_ref32 sequence, int32_t frame
) noexcept {
    FeatureSequenceFrame info;
    lookup_frame(host, sequence, 0, info);
    cursor.frame =
        frame < static_cast<int32_t>(info.frame_count) ? static_cast<uint16_t>(frame) : 0;
    cursor.sequence = sequence;
    cursor.remaining = cursor_duration(host, sequence, cursor.frame);
    cursor.repeat = info.repeat;
}

/// Advances a cursor one tick.
///
/// A finished one-shot sequence clears its reference; a repeating one wraps.
///
/// @param host feature host resolving the frames
/// @param[in,out] cursor cursor to advance
/// @return true when the frame changed or the sequence finished
bool step_cursor(const FeatureHost& host, FeatureCursor& cursor) noexcept {
    if (cursor.sequence == 0)
        return false;
    auto frame = cursor.frame;
    auto remaining = cursor.remaining;
    const auto result = sprite_animation::tick(
        frame,
        remaining,
        cursor.repeat,
        [&](uint16_t index) {
            FeatureSequenceFrame info;
            lookup_frame(host, cursor.sequence, index, info);
            return info.frame_count;
        },
        [&](uint16_t index) { return cursor_duration(host, cursor.sequence, index); }
    );
    cursor.frame = frame;
    cursor.remaining = remaining;
    if (result == sprite_animation::ElapsedStatus::completed)
        cursor.sequence = 0;
    return result != sprite_animation::ElapsedStatus::unchanged;
}

// A placed feature's cursor and a feature type's share one layout, field for field.
static_assert(sizeof(FeatureCursor) == sizeof(FeatureDefCursor));
static_assert(offsetof(FeatureCursor, frame) == offsetof(FeatureDefCursor, frame));
static_assert(offsetof(FeatureCursor, remaining) == offsetof(FeatureDefCursor, remaining));
static_assert(offsetof(FeatureCursor, repeat) == offsetof(FeatureDefCursor, repeat));
static_assert(offsetof(FeatureCursor, sequence) == offsetof(FeatureDefCursor, sequence));

/// Steps one of a feature definition's sequence cursors by a tick.
///
/// @param host frame lookups for the cursor's sequence
/// @param[in,out] def_cursor FeatureDef.animation_cursor or FeatureDef.shadow_cursor
void step_def_cursor(const FeatureHost& host, FeatureDefCursor& def_cursor) noexcept {
    FeatureCursor cursor;
    std::memcpy(static_cast<void*>(&cursor), &def_cursor, sizeof(cursor));
    step_cursor(host, cursor);
    std::memcpy(&def_cursor, &cursor, sizeof(cursor));
}

void feature_changed(
    const FeatureHost& host, FeatureChange change, int32_t x, int32_t z, const Unit* reclaimer
) noexcept {
    if (host.feature_changed != nullptr)
        host.feature_changed(host.context, change, x, z, reclaimer);
}

// Initialises a sprite record's sequence and optional shadow sequence.
void start_sprite_sequences(
    const FeatureHost& host, PlacedFeature& record, oa_ref32 sequence, oa_ref32 shadow
) noexcept {
    start_cursor(host, record.sprite.animation, sequence, 0);
    if (shadow == 0) {
        record.state = static_cast<uint8_t>(record.state & ~state_has_shadow);
    } else {
        start_cursor(host, record.sprite.shadow, shadow, 0);
        record.state = static_cast<uint8_t>(record.state | state_has_shadow);
    }
}

/// Returns the FeatureDef a plot names, following a continuation cell once.
///
/// @param world world holding the plots and feature table
/// @param plot plot to read; may be null
/// @return the definition, or null for no plot, a reserved word or an index past the table
const FeatureDef* feature_on_plot(const World& world, const MapPlot* plot) noexcept {
    if (plot == nullptr)
        return nullptr;
    auto word = plot->feature;
    if (word == feature_continuation) {
        const auto back =
            static_cast<std::size_t>(back_z(*plot)) * static_cast<std::size_t>(map_width(world)) +
            back_x(*plot);
        const auto index = plot_index(world, plot);
        if (back > index)
            return nullptr;
        word = world.plots[index - back].feature;
    }
    if (word >= OA_PLOT_FEATURE_RESERVED)
        return nullptr;
    return feature_def(world, word);
}

/// The match's plots, feature types and record pool, for the placement steps
/// both games share. A cell off the map, a word past the table and a slot
/// outside the pool give null.
struct PlacementAccess {
    using Definition = FeatureDef;
    using Record = PlacedFeature;
    using Point = FixedVec3;
    using Angles = std::array<int16_t, 3>;
    static constexpr uint16_t first_reserved = OA_PLOT_FEATURE_RESERVED;
    static constexpr uint8_t no_seat = no_player;
    static constexpr bool reclaim_clears_indestructible = false;

    World& world;
    const FeatureHost& host;

    int32_t columns() const noexcept { return map_width(world); }

    int32_t rows() const noexcept { return world.game.map_height; }

    MapPlot* cell(features_shared::CellIndex index) const noexcept {
        const auto cells = static_cast<features_shared::CellIndex>(plot_count(world));
        return index >= 0 && index < cells ? &world.plots[index] : nullptr;
    }

    features_shared::CellIndex index_at(int32_t x, int32_t z) const noexcept {
        const auto* plot = plot_at(world, x, z);
        return plot != nullptr ? plot - world.plots : features_shared::off_map;
    }

    const FeatureDef* definition(uint16_t word) const noexcept { return feature_def(world, word); }

    static bool is_picture(const FeatureDef& def) noexcept { return is_sprite(def); }

    static bool is_indestructible(const FeatureDef& def) noexcept {
        return (def.flags & OA_FEATURE_FLAG_INDESTRUCTIBLE) != 0;
    }

    static uint16_t reclaimed_form(const FeatureDef& def) noexcept {
        return reclamate_feature(def);
    }

    static bool has_record(const MapPlot& plot) noexcept {
        return (plot.flags & OA_PLOT_FLAG_ANIMATING_FEATURE) != 0;
    }

    static void set_has_record(MapPlot& plot, bool on) noexcept {
        plot.flags = static_cast<uint8_t>(
            on ? plot.flags | OA_PLOT_FLAG_ANIMATING_FEATURE
               : plot.flags & ~OA_PLOT_FLAG_ANIMATING_FEATURE
        );
    }

    static uint16_t slot_word(const MapPlot& plot) noexcept { return plot.feature_record; }

    static void set_slot_word(MapPlot& plot, uint16_t word) noexcept { plot.feature_record = word; }

    static void set_seat(MapPlot& plot, uint8_t player) noexcept {
        plot.flags = static_cast<uint8_t>(
            ((player & 0xfu) << plot_player_shift) |
            (plot.flags & ~OA_PLOT_FLAG_PLAYER_FEATURE_MASK)
        );
    }

    PlacedFeature* record(uint16_t slot) const noexcept { return feature_record(world, slot); }

    static bool was_reclaimed(const PlacedFeature& record) noexcept {
        return (record.state & state_reclaimed) != 0;
    }

    static features_shared::Pose<Point, Angles> pose(const PlacedFeature& record) noexcept {
        return {
            record.model.position,
            {record.orientation[0], record.orientation[1], record.orientation[2]}
        };
    }

    static void
    set_pose(PlacedFeature& record, const features_shared::Pose<Point, Angles>& pose) noexcept {
        record.model.position = pose.position;
        std::memcpy(record.orientation, pose.angles.data(), sizeof(record.orientation));
    }

    static void begin_record(PlacedFeature& record, uint16_t word, int16_t x, int16_t z) noexcept {
        record.damage = 0;
        record.def_index = word;
        record.cell_x = x;
        record.cell_z = z;
    }

    FixedVec3 centre(int16_t x, int16_t z, const FeatureDef& def) const noexcept {
        return feature_center(world, x, z, def);
    }

    features_shared::Claim<PlacedFeature> take_record() const noexcept {
        const auto slot = alloc_feature_slot(world);
        if (slot >= slot_capacity)
            return {};
        return {feature_record(world, slot), static_cast<uint16_t>(slot)};
    }

    void create_model(PlacedFeature& record, const FeatureDef& def) const noexcept {
        record.model.object =
            host.create_object != nullptr ? host.create_object(host.context, &def) : 0;
    }

    void release(uint16_t slot, const FeatureDef& def) const noexcept {
        auto* freed = record(slot);
        if (freed == nullptr)
            return;
        if (!is_sprite(def)) {
            if (host.destroy_object != nullptr)
                host.destroy_object(host.context, freed->model.object);
            freed->model.object = 0;
        }
        move_feature_slot(world, slot, FeatureList::free_slots);
    }

    static void before_removal(features_shared::CellIndex, const FeatureDef&) noexcept {}

    /// Starts a vent's smoke at the model, or at the middle of a picture.
    void after_placement(
        features_shared::CellIndex index, const FeatureDef& def, const FixedVec3* position
    ) const noexcept {
        if ((def.flags & OA_FEATURE_FLAG_GEOTHERMAL) == 0 || host.emit_feature_fx == nullptr)
            return;
        const auto vent = position != nullptr ? *position
                                              : feature_center(
                                                    world,
                                                    static_cast<int16_t>(index % columns()),
                                                    static_cast<int16_t>(index / columns()),
                                                    def
                                                );
        host.emit_feature_fx(host.context, &vent, geothermal_smoke_layer);
    }

    void footprint_changed(features_shared::CellIndex index, const FeatureDef& def) const noexcept {
        if (host.footprint_changed != nullptr)
            host.footprint_changed(
                host.context,
                static_cast<int16_t>(index % columns()),
                static_cast<int16_t>(index / columns()),
                def.footprint_x,
                def.footprint_z
            );
    }
};

/// PlacementAccess with what a fire, a hit and the pictures that end a
/// feature need.
struct FireAccess : PlacementAccess {
    /// A feature is struck by a weapon.
    using Hit = WeaponDef;

    static bool is_flammable(const FeatureDef& def) noexcept {
        return (def.flags & OA_FEATURE_FLAG_FLAMABLE) != 0;
    }

    /// Returns the sequence a kind of pictures plays, 0 for none.
    static oa_ref32
    picture_sequence(const FeatureDef& def, features_shared::Pictures kind) noexcept {
        switch (kind) {
        case features_shared::Pictures::burning:
            return def.seq_name_burn;
        case features_shared::Pictures::dying:
            return def.seq_name_die;
        case features_shared::Pictures::reclaimed:
            break;
        }
        return def.seq_name_reclamate;
    }

    /// Returns the shadow sequence of a kind of pictures, 0 for none.
    static oa_ref32
    shadow_sequence(const FeatureDef& def, features_shared::Pictures kind) noexcept {
        switch (kind) {
        case features_shared::Pictures::burning:
            return def.seq_name_burn_shadow;
        case features_shared::Pictures::dying:
            return def.seq_name_die_shadow;
        case features_shared::Pictures::reclaimed:
            break;
        }
        return def.seq_name_reclamate_shadow;
    }

    static bool has_pictures(const FeatureDef& def, features_shared::Pictures kind) noexcept {
        return picture_sequence(def, kind) != 0;
    }

    static void
    begin_pictures(PlacedFeature& record, uint16_t word, int32_t x, int32_t z) noexcept {
        record.def_index = word;
        record.cell_x = static_cast<int16_t>(x);
        record.cell_z = static_cast<int16_t>(z);
    }

    void start_pictures(
        PlacedFeature& record, const FeatureDef& def, features_shared::Pictures kind
    ) const noexcept {
        start_sprite_sequences(
            host, record, picture_sequence(def, kind), shadow_sequence(def, kind)
        );
    }

    static void set_burning(PlacedFeature& record, uint8_t countdown, bool remote) noexcept {
        record.spread_countdown = countdown;
        record.state = static_cast<uint8_t>(
            (remote ? state_no_spread : 0) | state_burning | (record.state & ~state_no_spread)
        );
    }

    static void set_ending(PlacedFeature& record, bool reclaimed) noexcept {
        record.state = static_cast<uint8_t>(
            (reclaimed ? state_reclaim_sequence | state_reclaimed : 0) |
            (record.state & ~(state_burning | state_reclaimed | state_reclaim_sequence))
        );
    }

    /// A reclaimed feature plays its reclaim pictures or is swapped at once.
    static bool start_own_reclaim(const MapPlot&, int32_t, int32_t) noexcept { return false; }

    uint32_t draw(uint32_t limit) const noexcept { return random(host, limit); }

    oa_fixed wind_x() const noexcept { return world.game.wind_vector.x; }

    oa_fixed wind_z() const noexcept { return world.game.wind_vector.z; }

    void burn(const FeatureDef& def, const FixedVec3& at) const noexcept {
        if (host.burn_weapon != nullptr)
            host.burn_weapon(host.context, def.burn_weapon, &at);
    }

    /// Plays the sound of a feature catching fire, at its cell.
    void fire_lit(int32_t x, int32_t z) const noexcept {
        if (host.play_sound == nullptr)
            return;
        const FixedVec3 at{
            static_cast<oa_fixed>(static_cast<uint32_t>(x) << cell_to_world_shift),
            0,
            static_cast<oa_fixed>(static_cast<uint32_t>(z) << cell_to_world_shift)
        };
        host.play_sound(host.context, treeburn_sound, &at);
    }

    void announce_fire(int32_t x, int32_t z) const noexcept {
        feature_changed(host, FeatureChange::ignited, x, z, nullptr);
    }

    void announce_destroyed(int32_t x, int32_t z) const noexcept {
        feature_changed(host, FeatureChange::destroyed, x, z, nullptr);
    }

    bool features_take_damage() const noexcept {
        return (world.game.console_flags & OA_CONSOLE_FLAG_TREE_DEATH) != 0;
    }

    bool settled_elsewhere(const WeaponDef& weapon, int32_t x, int32_t z) const noexcept {
        return host.feature_hit_elsewhere != nullptr &&
               host.feature_hit_elsewhere(host.context, oa_weapon_def_id(&weapon), x, z);
    }

    static uint16_t amount(const WeaponDef& weapon) noexcept {
        return static_cast<uint16_t>(weapon.damage_default);
    }

    static bool starts_fire(const WeaponDef& weapon) noexcept { return weapon.fire_starter != 0; }

    static features_shared::CellAt anchor_of(const PlacedFeature& record) noexcept {
        return {record.cell_x, record.cell_z};
    }

    static uint16_t form_of(const PlacedFeature& record) noexcept { return record.def_index; }

    static uint16_t damage(const PlacedFeature& record) noexcept { return record.damage; }

    static void set_damage(PlacedFeature& record, uint16_t taken) noexcept {
        record.damage = taken;
    }
};

} // namespace

PlacedFeature* feature_records(World& world) noexcept {
    return reinterpret_cast<PlacedFeature*>(world.placed_features);
}

PlacedFeature* feature_record(World& world, int32_t slot) noexcept {
    if (world.placed_features == nullptr || slot < 0 ||
        static_cast<uint32_t>(slot) >= world.placed_feature_count)
        return nullptr;
    return &feature_records(world)[slot];
}

const PlacedFeature* feature_record(const World& world, int32_t slot) noexcept {
    if (world.placed_features == nullptr || slot < 0 ||
        static_cast<uint32_t>(slot) >= world.placed_feature_count)
        return nullptr;
    return &reinterpret_cast<const PlacedFeature*>(world.placed_features)[slot];
}

int32_t feature_list_head(const World& world, FeatureList list) noexcept {
    switch (list) {
    case FeatureList::active:
        return world.game.feature_active_head;
    case FeatureList::settled:
        return world.game.feature_settled_head;
    case FeatureList::free_slots:
        break;
    }
    return world.game.feature_free_head;
}

void set_feature_list_head(World& world, FeatureList list, int32_t slot) noexcept {
    switch (list) {
    case FeatureList::active:
        world.game.feature_active_head = slot;
        return;
    case FeatureList::settled:
        world.game.feature_settled_head = slot;
        return;
    case FeatureList::free_slots:
        break;
    }
    world.game.feature_free_head = slot;
}

int32_t reproduce_cursor(const World& world) noexcept {
    return load_i32(world.game.reproduce_cursor);
}

void set_reproduce_cursor(World& world, int32_t index) noexcept {
    std::memcpy(world.game.reproduce_cursor, &index, sizeof(index));
}

uint8_t plot_height(const World& world, int16_t cell_x, int16_t cell_z) noexcept {
    const auto* plot = plot_at(world, cell_x, cell_z);
    return plot != nullptr ? plot->height : 0;
}

int32_t sample_height(const World& world, oa_fixed x, oa_fixed z) noexcept {
    const auto world_x = static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(x) >> 16));
    const auto world_z = static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(z) >> 16));
    if (!world.plots)
        return -1;
    return occupancy_shared::ground_height(
        world_x,
        world_z,
        world.game.map_width,
        world.game.map_height,
        [&](int32_t column, int32_t row) { return plot_at(world, column, row)->height; }
    );
}

int32_t mean_plot_height(const World& world, oa_fixed x, oa_fixed z) noexcept {
    const auto world_x = static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(x) >> 16));
    const auto world_z = static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(z) >> 16));
    return occupancy_shared::cell_mean(world_x, world_z, [&](int32_t column, int32_t row) {
        return plot_at(world, column, row);
    });
}

FixedVec3
feature_center(const World& world, int16_t cell_x, int16_t cell_z, const FeatureDef& def) noexcept {
    const auto axis = [](int16_t footprint, int16_t cell) noexcept {
        const auto sum = static_cast<uint32_t>(static_cast<int32_t>(footprint) + cell * 2);
        return static_cast<oa_fixed>(sum << 19);
    };
    FixedVec3 position{};
    position.x = axis(def.footprint_x, cell_x);
    position.z = axis(def.footprint_z, cell_z);
    position.y = static_cast<oa_fixed>(
        static_cast<uint32_t>(sample_height(world, position.x, position.z)) << 16
    );
    return position;
}

oa_fixed feature_drawn_height(const World& world, int32_t cell_x, int32_t cell_z) noexcept {
    const MapPlot* origin = plot_at(world, cell_x, cell_z);
    if (origin == nullptr)
        return 0;
    if ((origin->flags & OA_PLOT_FLAG_ANIMATING_FEATURE) != 0)
        if (const PlacedFeature* record = feature_record(world, origin->feature_record);
            record != nullptr) {
            const FeatureDef* def = feature_def(world, origin->feature);
            if (def != nullptr && !is_sprite(*def))
                return record->model.position.y;
        }
    return static_cast<oa_fixed>(static_cast<uint32_t>(origin->height) << 16);
}

bool init_feature_pool(World& world) noexcept {
    if (world.placed_features == nullptr ||
        world.placed_feature_count < static_cast<uint32_t>(slot_capacity))
        return false;
    oa::sim::feature_lists::initialize_free_list<slot_capacity>(feature_records(world));
    set_feature_list_head(world, FeatureList::active, no_slot);
    set_feature_list_head(world, FeatureList::settled, no_slot);
    set_feature_list_head(world, FeatureList::free_slots, 0);
    return true;
}

void release_feature_objects(World& world, const FeatureHost& host) noexcept {
    for (const auto list : {FeatureList::settled, FeatureList::active}) {
        auto slot = feature_list_head(world, list);
        while (slot != no_slot) {
            auto* record = feature_record(world, slot);
            if (record == nullptr)
                break;
            const auto* def = feature_def(world, record->def_index);
            if (def != nullptr && !is_sprite(*def) && host.destroy_object != nullptr)
                host.destroy_object(host.context, record->model.object);
            slot = record->next;
        }
    }
}

int32_t alloc_feature_slot(World& world) noexcept {
    const auto slot = feature_list_head(world, FeatureList::free_slots);
    if (slot == no_slot)
        return slot_capacity;
    move_feature_slot(world, slot, FeatureList::active);
    auto* record = feature_record(world, slot);
    record->state = static_cast<uint8_t>(record->state & ~state_burning);
    return slot;
}

void move_feature_slot(World& world, int32_t slot, FeatureList to) noexcept {
    // Active, then settled, then free: the first head equal to the slot is the
    // list the record is leaving. A slot outside the table is left untouched.
    constexpr int32_t head_count = 3;
    constexpr bool reject_invalid_slot = true;
    int32_t* heads[head_count] = {
        &world.game.feature_active_head,
        &world.game.feature_settled_head,
        &world.game.feature_free_head,
    };
    int32_t* destination = &world.game.feature_free_head;
    switch (to) {
    case FeatureList::active:
        destination = &world.game.feature_active_head;
        break;
    case FeatureList::settled:
        destination = &world.game.feature_settled_head;
        break;
    case FeatureList::free_slots:
        break;
    }
    oa::sim::feature_lists::move_slot(
        feature_records(world),
        slot,
        destination,
        heads,
        head_count,
        world.placed_feature_count,
        reject_invalid_slot
    );
}

bool clear_plot_feature(
    World& world, const FeatureHost& host, std::size_t index, bool force
) noexcept {
    PlacementAccess access{world, host};
    return features_shared::clear(access, static_cast<features_shared::CellIndex>(index), force);
}

PlacedFeature* place_feature(
    World& world,
    const FeatureHost& host,
    std::size_t index,
    uint16_t def_index,
    const FixedVec3* position,
    const int16_t* orientation,
    uint8_t player
) noexcept {
    PlacementAccess access{world, host};
    PlacementAccess::Angles angles{};
    if (orientation != nullptr)
        std::copy_n(orientation, angles.size(), angles.begin());
    return features_shared::place(
        access, static_cast<features_shared::CellIndex>(index), def_index, position, &angles, player
    );
}

void clear_all_features(World& world, const FeatureHost& host) noexcept {
    const auto cells = plot_count(world);
    for (std::size_t index = 0; index < cells; ++index) {
        const auto word = world.plots[index].feature;
        if (word < OA_PLOT_FEATURE_RESERVED || word == feature_continuation)
            clear_plot_feature(world, host, index, true);
    }
}

void replace_with_remnant(
    World& world, const FeatureHost& host, int32_t cell_x, int32_t cell_z, bool reclaimed
) noexcept {
    PlacementAccess access{world, host};
    features_shared::replace(access, cell_x, cell_z, reclaimed);
}

void start_feature_sequence(
    World& world, const FeatureHost& host, int32_t cell_x, int32_t cell_z, bool reclaimed
) noexcept {
    FireAccess access{{world, host}};
    features_shared::start_ending(access, cell_x, cell_z, reclaimed);
}

void ignite_feature(
    World& world, const FeatureHost& host, int32_t cell_x, int32_t cell_z, bool mirrored
) noexcept {
    FireAccess access{{world, host}};
    features_shared::light(access, cell_x, cell_z, mirrored);
}

void spread_fire(
    World& world, const FeatureHost& host, const FeatureDef& def, int16_t cell_x, int16_t cell_z
) noexcept {
    FireAccess access{{world, host}};
    features_shared::spread_fire(access, def, cell_x, cell_z);
}

void burn_out_feature(World& world, const FeatureHost& host, const PlacedFeature& record) noexcept {
    FireAccess access{{world, host}};
    features_shared::burn_out(access, record);
}

FixedVec3 smoke_position(
    const World& world, const FeatureHost& host, const FeatureDef& def, const PlacedFeature& record
) noexcept {
    auto position = feature_center(world, record.cell_x, record.cell_z, def);
    FeatureSequenceFrame frame;
    if (!lookup_frame(host, record.sprite.animation.sequence, record.sprite.animation.frame, frame))
        return position;
    features_shared::smoke_position(position, frame, [&] {
        return host.lcg_random != nullptr ? host.lcg_random(host.context) : 0;
    });
    return position;
}

void damage_feature(
    World& world,
    const FeatureHost& host,
    std::size_t index,
    int32_t cell_x,
    int32_t cell_z,
    const WeaponDef& weapon
) noexcept {
    FireAccess access{{world, host}};
    features_shared::damage(
        access, static_cast<features_shared::CellIndex>(index), cell_x, cell_z, weapon
    );
}

bool reclaim_feature(
    World& world, const FeatureHost& host, Unit& unit, const FixedVec3& position
) noexcept {
    const auto cell_x = position.x / 0x100000;
    const auto cell_z = position.z / 0x100000;
    const auto* plot = plot_at(world, cell_x, cell_z);
    const auto* def = feature_on_plot(world, plot);
    if (def == nullptr || ((plot->flags & OA_PLOT_FLAG_ANIMATING_FEATURE) != 0 && is_sprite(*def)))
        return false;
    if (host.credit_reclaim != nullptr)
        host.credit_reclaim(host.context, &unit, def->energy, def->metal);
    start_feature_sequence(world, host, cell_x, cell_z, true);
    feature_changed(host, FeatureChange::reclaimed, cell_x, cell_z, &unit);
    return true;
}

void tick_features(World& world, const FeatureHost& host) noexcept {
    for (uint32_t index = 0; world.feature_defs != nullptr && index < world.feature_def_count &&
                             static_cast<int32_t>(index) < world.game.feature_def_count;
         ++index) {
        auto& def = world.feature_defs[index];
        if ((def.flags & OA_FEATURE_FLAG_ANIMATING) != 0) {
            step_def_cursor(host, def.animation_cursor);
            step_def_cursor(host, def.shadow_cursor);
        }
    }

    // Reproduction visits one plot per tick, walking the map backwards.
    auto cursor = reproduce_cursor(world) - 1;
    set_reproduce_cursor(world, cursor);
    const auto width = world.game.map_width;
    if (cursor < 0) {
        set_reproduce_cursor(world, world.game.map_height * width - 1);
    } else if (static_cast<std::size_t>(cursor) < plot_count(world)) {
        const auto& source = world.plots[cursor];
        const auto* def = source.feature < OA_PLOT_FEATURE_RESERVED
                              ? feature_def(world, source.feature)
                              : nullptr;
        if (def != nullptr && (source.flags & OA_PLOT_FLAG_ANIMATING_FEATURE) == 0 &&
            static_cast<int32_t>(random(host, percent)) <
                static_cast<int32_t>(static_cast<uint8_t>(def->reproduce))) {
            // The row divides by the map height, not the width.
            auto x = cursor % width;
            auto z = cursor / world.game.map_height;
            const auto area = static_cast<uint32_t>(static_cast<uint8_t>(def->reproduce_area));
            x += static_cast<int32_t>(random(host, area) - (area >> 1));
            z += static_cast<int32_t>(random(host, area) - (area >> 1));
            const auto* target = plot_at(world, x, z);
            if (target != nullptr && plot_ground_unit(source) == 0 && target->feature == no_feature)
                place_feature(
                    world,
                    host,
                    plot_index(world, target),
                    source.feature,
                    nullptr,
                    nullptr,
                    no_player
                );
        }
    }

    features_shared::tick_active(
        world.game.tick,
        feature_list_head(world, FeatureList::active),
        [&](int32_t slot) { return feature_record(world, slot); },
        [&](int32_t slot, PlacedFeature& record, bool smoke_tick) {
            const auto* def = feature_def(world, record.def_index);
            if (!def)
                return;
            if (!is_sprite(*def)) {
                auto& model = record.model;
                if (model.velocity.x == 0 && model.velocity.z == 0 && model.velocity.y == 0) {
                    move_feature_slot(world, slot, FeatureList::settled);
                } else {
                    features_shared::fall(
                        model.position,
                        model.velocity,
                        world.game.sea_level,
                        world.game.gravity,
                        [&](const FixedVec3& point) {
                            return mean_plot_height(world, point.x, point.z);
                        }
                    );
                }
            } else if ((record.state & state_burning) != 0) {
                if (smoke_tick && host.emit_smoke != nullptr) {
                    const auto at = smoke_position(world, host, *def, record);
                    host.emit_smoke(host.context, &at, burning_smoke_layer);
                }
                step_cursor(host, record.sprite.animation);
                if ((record.state & state_has_shadow) != 0)
                    step_cursor(host, record.sprite.shadow);
                if (record.sprite.animation.sequence == 0) {
                    burn_out_feature(world, host, record);
                } else if (record.spread_countdown != 0 && (record.state & state_no_spread) == 0) {
                    if (--record.spread_countdown == 0)
                        spread_fire(world, host, *def, record.cell_x, record.cell_z);
                }
            } else {
                step_cursor(host, record.sprite.animation);
                if ((record.state & state_has_shadow) != 0)
                    step_cursor(host, record.sprite.shadow);
                if (record.sprite.animation.sequence == 0)
                    replace_with_remnant(world, host, record.cell_x, record.cell_z, false);
            }
        }
    );
}

void feature_placement_cell(
    const FeatureDef& def, const FeaturePlacement& placement, int32_t* cell_x, int32_t* cell_z
) noexcept {
    *cell_x = placement.x;
    *cell_z = placement.z;
    if (!is_sprite(def)) {
        *cell_z -= def.footprint_z / 2;
        *cell_x -= def.footprint_x / 2;
    }
}

void apply_feature_placements(
    World& world,
    const FeatureHost& host,
    const FeaturePlacement* placements,
    int32_t count,
    uint16_t (*find_feature)(void* context, const char* name)
) noexcept {
    if (placements == nullptr || find_feature == nullptr)
        return;
    for (int32_t i = 0; i < count; ++i) {
        const auto& placement = placements[i];
        if (placement.name[0] == '\0')
            continue;
        char name[sizeof(placement.name) + 1] = {};
        std::memcpy(name, placement.name, sizeof(placement.name));
        const auto index = find_feature(host.context, name);
        if (index == no_feature)
            continue;
        const auto* def = feature_def(world, index);
        if (def == nullptr)
            continue;
        int32_t x = 0;
        int32_t z = 0;
        feature_placement_cell(*def, placement, &x, &z);
        const auto* plot = plot_at(world, x, z);
        if (plot != nullptr)
            place_feature(world, host, plot_index(world, plot), index, nullptr, nullptr, no_player);
    }
}

void void_hidden_edges(World& world, bool lava_world) noexcept {
    auto& game = world.game;
    game.map_pixel_width = game.map_width_world - hidden_right_edge;
    game.map_pixel_height = game.map_height_world - hidden_bottom_edge;
    if (plot_count(world) == 0)
        return;
    const int32_t width = game.map_width;
    const int32_t height = game.map_height;
    const auto hide = [](MapPlot* plot) {
        if (plot->feature == no_feature || plot->feature == feature_continuation)
            plot->feature = hidden_edge;
    };
    // A plot is drawn half its height above its row.
    const auto drawn_row = [&world](int32_t x, int32_t z) {
        return z * plot_world_units - (plot_at(world, x, z)->height >> 1);
    };
    if (width >= 2)
        for (int32_t z = 0; z < height; ++z) {
            hide(plot_at(world, width - 2, z));
            hide(plot_at(world, width - 1, z));
        }
    for (int32_t x = 0; x < width; ++x)
        for (int32_t z = 0; z < height && drawn_row(x, z) < 0; ++z)
            hide(plot_at(world, x, z));
    // The plot hidden is the one above the plot tested.
    for (int32_t x = 0; x < width; ++x)
        for (int32_t z = height - 1; z >= 1 && drawn_row(x, z) > game.map_pixel_height; --z)
            hide(plot_at(world, x, z - 1));
    if (lava_world)
        for (std::size_t index = 0; index < plot_count(world); ++index)
            if (plot_low_height(world.plots[index]) <= game.sea_level)
                hide(&world.plots[index]);
}

} // namespace oa::sim::feature_runtime
