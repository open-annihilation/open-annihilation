// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animation, movement and decay of map features.
#include "oa/kingdoms/sim/features/update.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/features.hpp"

#include <cstddef>

namespace oa::kingdoms::sim::features {
namespace {
namespace animation = oa::sim::sprite_animation;

constexpr uint8_t burning = 1;
constexpr uint8_t reclaimed = 2;
constexpr uint8_t shadow = 4;
constexpr uint8_t remote = 8;
constexpr unsigned fraction_bits = 16;
constexpr int32_t fixed_unit = 1 << fraction_bits;

/// Checks only the operations required on this tick.
template <class T>
T needed(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Resolves a packed sequence reference for the shared animation clock.
animation::Cursor resolve(const FeatureUpdate& update, const KingdomsFeatureCursor& source) {
    if (!source.sequence)
        return {};
    auto* sequence =
        needed(update.events.sequence, "feature sequence")(update.events.context, source.sequence);
    return {source.frame, source.remaining, source.repeat, needed(sequence, "feature sequence")};
}

/// Advances the frame and timer, dropping a sequence that just finished.
void tick_cursor(const FeatureUpdate& update, KingdomsFeatureCursor& source) {
    if (!source.sequence)
        return;
    auto cursor = resolve(update, source);
    (void)animation::tick(cursor);
    source.frame = cursor.frame_index;
    source.remaining = cursor.remaining_ticks;
    if (!cursor.active())
        source.sequence = 0;
}

/// Ticks one overlapping cursor, returning whether it still has a sequence.
bool tick_picture(const FeatureUpdate& update, FeatureAnimation& anim, std::size_t offset) {
    auto cursor = picture_cursor(anim, offset);
    tick_cursor(update, cursor);
    set_picture_cursor(anim, offset, cursor);
    return cursor.sequence != 0;
}

/// Shifts the whole part of a fixed-point position, preserving its fraction.
int32_t shift_whole(int32_t value, int32_t delta) {
    return static_cast<int32_t>(
        static_cast<uint32_t>(value) + (static_cast<uint32_t>(delta) << fraction_bits)
    );
}

/// Draws an offset inside the middle half of a frame dimension.
int32_t smoke_offset(uint32_t* state, uint16_t size) {
    constexpr auto range = oa::base::rand15::kRand15Max + 1;
    const auto draw = oa::base::rand15::rand15_step(state);
    return draw * (size / 2) / range + size / 4;
}

/// Spawns a puff of smoke near the current frame's centre before advancing the picture.
void emit_smoke(FeatureUpdate& update, FeatureAnimation& anim, const KingdomsFeature& def) {
    auto& objects = update.events.objects;
    const auto key =
        static_cast<uint16_t>(anim.cell_x) | (static_cast<uint32_t>(anim.cell_z) << fraction_bits);
    auto point = sim_feature_centre(objects.game, objects.plots, key, def);
    const auto cursor = resolve(update, picture_cursor(anim, offsetof(FeatureAnimation, model)));
    const auto* frame = needed(animation::current_frame(cursor), "feature frame");
    auto* random_state = needed(update.scan.random_state, "effect random stream");
    point.x = shift_whole(point.x, smoke_offset(random_state, frame->width) - frame->origin_x);
    point.y =
        shift_whole(point.y, 2 * (frame->origin_y - smoke_offset(random_state, frame->height)));
    constexpr uint32_t capacity = 10;
    if (!anim.effect)
        anim.effect = needed(update.create_effect, "feature effect")(update.context, capacity);
    constexpr int32_t count = 1;
    needed(update.smoke, "feature smoke")(update.context, anim.effect, count, point, 0, 0, 0);
}

/// Plays either a picture and its shadow or a picture between two flames.
void update_picture(
    FeatureUpdate& update, FeatureAnimation& anim, const KingdomsFeature& def, bool smoke_due
) {
    const bool fire = (anim.allow & burning) != 0;
    if (!fire && anim.state)
        return;
    if (fire && smoke_due)
        emit_smoke(update, anim, def);
    bool live = tick_picture(update, anim, offsetof(FeatureAnimation, model));
    if (fire && (def.seq_name_front_flame || def.seq_name_back_flame)) {
        tick_cursor(update, anim.front_flame);
        tick_cursor(update, anim.back_flame);
        live = anim.front_flame.sequence || anim.back_flame.sequence;
    } else if (anim.allow & shadow) {
        (void)tick_picture(update, anim, offsetof(FeatureAnimation, pos_z));
    }
    if (!live) {
        if (fire)
            sim_restore_burnt_feature(update.events, anim);
        else
            sim_replace_feature(update.events, anim.cell_x, anim.cell_z, 0);
    } else if (fire && anim.burn_timer && !(anim.allow & remote)) {
        --anim.burn_timer;
        if (!anim.burn_timer)
            sim_spread_feature_fire(update.events, def, {anim.cell_x, anim.cell_z});
    }
}

/// Clears the current cell once its model disappears.
void remove_model(FeatureObjects& objects, const FeatureAnimation& anim) {
    const auto* plot = map::map_plot_cell(objects.game, objects.plots, anim.cell_x, anim.cell_z);
    auto* target =
        plot ? &objects.plots[static_cast<std::size_t>(plot - objects.plots.data())] : nullptr;
    (void)net_test_feature_cell(objects, target, 0);
}

/// Lowers the root, marks its transforms dirty and invalidates piece indices.
void sink(FeatureModelState model) {
    constexpr uint32_t step = fixed_unit / 8;
    auto* root = needed(model.root, "feature root");
    auto* machine = needed(model.machine, "feature model");
    root->offset.y = static_cast<int32_t>(static_cast<uint32_t>(root->offset.y) - step);
    machine->draw_count = 0;
    machine->transform_dirty = 1;
    for (int32_t i = 0; i < machine->piece_count; ++i)
        model.pieces[static_cast<std::size_t>(i)].transform_stamp = 0;
}

/// Advances the decay timer. An expired slot starts sinking on this same tick.
bool decay(FeatureObjects& objects, FeatureAnimation& anim, FeatureModelState model) {
    constexpr int32_t sink_duration = 60;
    constexpr uint8_t retained = 0x8f;
    if (anim.decompose_time && --anim.decompose_time == 0) {
        anim.sink_ticks = 1;
        anim.allow &= retained;
    }
    if (anim.sink_ticks) {
        ++anim.sink_ticks;
        if (static_cast<int32_t>(anim.sink_ticks) > sink_duration) {
            remove_model(objects, anim);
            return true;
        }
        sink(model);
    }
    return false;
}

/// Moves one coordinate with 32-bit wrap.
int32_t move(int32_t position, int32_t speed) {
    return static_cast<int32_t>(static_cast<uint32_t>(position) + static_cast<uint32_t>(speed));
}

/// Moves a falling model to the averaged cell floor. In water it drops at
/// a constant rate and starts fading only over a zero-height floor.
void fall(const FeatureObjects& objects, FeatureAnimation& anim) {
    anim.pos_x = move(anim.pos_x, anim.velocity_x);
    anim.pos_y = move(anim.pos_y, anim.velocity_y);
    anim.pos_z = move(anim.pos_z, anim.velocity_z);
    const map::CellPoint point{anim.pos_x, anim.pos_y, anim.pos_z};
    const auto floor = map::map_average_cell_bytes(objects.game, objects.plots, point) * fixed_unit;
    if (anim.pos_y <= floor) {
        anim.pos_y = floor;
        anim.velocity_x = 0;
        anim.velocity_y = 0;
        anim.velocity_z = 0;
    } else if (anim.pos_y < objects.game.sea_level * fixed_unit) {
        constexpr int32_t drop = 11468;
        anim.velocity_x = 0;
        anim.velocity_y = -drop;
        anim.velocity_z = 0;
        if (!anim.phase && !floor) {
            anim.phase = 1;
            anim.scale = 1.0f;
            constexpr float drop_units = static_cast<float>(drop) / fixed_unit;
            anim.scale_step = drop_units / (static_cast<float>(anim.pos_y) / fixed_unit);
        }
    } else {
        anim.velocity_y = static_cast<int32_t>(
            static_cast<uint32_t>(anim.velocity_y) - static_cast<uint32_t>(objects.game.gravity)
        );
    }
}

/// Fades a model in water, moves it or transfers it to the settled list.
void update_model(FeatureObjects& objects, int32_t index, FeatureAnimation& anim) {
    if (anim.phase) {
        anim.scale -= anim.scale_step;
        if (!(anim.scale > 0.0f)) {
            remove_model(objects, anim);
            return;
        }
    }
    if (anim.velocity_x || anim.velocity_z || anim.velocity_y) {
        fall(objects, anim);
    } else if (!anim.decompose_time && !anim.sink_ticks && !anim.state) {
        auto settled = objects.game.feature_slot;
        sim_unlink_feature_slot(objects.animations.data(), index, &settled, objects.game);
        objects.game.feature_slot = settled;
    }
}

/// Updates attached effects before checking for removal.
void update_slot(FeatureUpdate& update, int32_t index, FeatureAnimation& anim, bool smoke_due) {
    auto& objects = update.events.objects;
    const auto& def = objects.definitions[anim.definition];
    if (anim.effect)
        needed(update.advance, "advance feature effect")(update.context, anim.effect);
    FeatureModelState model{};
    if (!(def.flags & OA_KINGDOMS_FEATURE_PICTURE) && anim.model) {
        model = needed(update.model, "resolve feature model")(update.context, anim.model);
        if (model.effect)
            needed(update.advance, "advance model effect")(update.context, model.effect);
    }
    if (decay(objects, anim, model))
        return;
    if (anim.state) {
        constexpr float reclaim_step = 0.03f;
        anim.scale -= reclaim_step;
        if (!(anim.scale > 0.0f)) {
            anim.scale = 0.0f;
            sim_replace_feature(
                update.events, anim.cell_x, anim.cell_z, (anim.allow & reclaimed) ? 1 : 0
            );
        }
    }
    if (def.flags & OA_KINGDOMS_FEATURE_PICTURE)
        update_picture(update, anim, def, smoke_due);
    else
        update_model(objects, index, anim);
}
} // namespace

void net_tick_map_features(FeatureUpdate& update) {
    auto& objects = update.events.objects;
    for (int32_t i = 0; i < objects.game.feature_def_count; ++i) {
        auto& def = update.definitions[static_cast<std::size_t>(i)];
        if (def.flags & OA_KINGDOMS_FEATURE_ANIMATING) {
            tick_cursor(update, def.animation_cursor);
            tick_cursor(update, def.shadow_cursor);
        }
    }
    net_scan_feature_cells(objects, update.scan);
    constexpr uint32_t smoke_period = 3;
    const bool smoke_due = objects.game.sim_tick % smoke_period == 0;
    auto index = objects.game.feature_index;
    while (index != feature_link_none) {
        auto& anim = objects.animations[static_cast<std::size_t>(index)];
        const int32_t next = anim.next;
        update_slot(update, index, anim, smoke_due);
        index = next;
    }
}
} // namespace oa::kingdoms::sim::features
