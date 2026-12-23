// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Plays the battle by its own view: what is posed, shaken and heard in it.

#include "match_fixed_view.hpp"

#include "match_setup.hpp"

#include "oa/audio/mixer.hpp"
#include "oa/kingdoms/audio/sound/world.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/present/view.hpp"
#include "oa/kingdoms/sim/features/scan.hpp"
#include "oa/kingdoms/sim/features/update.hpp"
#include "oa/kingdoms/ui/hud/selection.hpp"

#include <bit>
#include <cstdint>

namespace oa::kingdoms::app::match_calls {
namespace {

constexpr int32_t cell_pixels = 16;
constexpr int32_t extra_sort_rows = 64;

/// The match's fields that say where a view looks.
struct ViewFields {
    int32_t x{}, y{}, target_x{}, target_y{};
    int32_t shake_duration{}, shake_remaining{}, shake_amplitude{};
    uint8_t shake_enabled{};
    oa_ref32 focus_unit{}, focus_object{};
    int16_t hold{};
    float columns{}, rows{};
    int32_t sort_rows{}, unit_count{};
    uint8_t seat{};
};

ViewFields read_view(const KingdomsGame& game) {
    return {
        game.view_x,
        game.view_y,
        game.view_target_x,
        game.view_target_y,
        game.shake_duration,
        game.shake_remaining,
        game.shake_amplitude,
        game.shake_enabled,
        game.focus_unit,
        game.focus_object,
        static_cast<int16_t>(game.view_hold),
        game.map_x,
        game.map_y,
        game.sort_rows,
        game.hot_index,
        game.periodic_seat
    };
}

void write_view(KingdomsGame& game, const ViewFields& view) {
    game.view_x = view.x;
    game.view_y = view.y;
    game.view_target_x = view.target_x;
    game.view_target_y = view.target_y;
    game.shake_duration = view.shake_duration;
    game.shake_remaining = view.shake_remaining;
    game.shake_amplitude = view.shake_amplitude;
    game.shake_enabled = view.shake_enabled;
    game.focus_unit = view.focus_unit;
    game.focus_object = view.focus_object;
    game.view_hold = view.hold;
    game.map_x = view.columns;
    game.map_y = view.rows;
    game.sort_rows = view.sort_rows;
    game.hot_index = view.unit_count;
    game.periodic_seat = view.seat;
}

/// Puts the battle's view in the match's record, where every routine reads the
/// view from, and gives the player's back at the end.
class Looking {
  public:

    explicit Looking(Setup& state) : state_(state), player_(read_view(state.game)) {
        const auto& own = state.fixed_view;
        write_view(
            state.game,
            {own.x,
             own.y,
             own.target_x,
             own.target_y,
             own.shake_duration,
             own.shake_remaining,
             own.shake_amplitude,
             own.shake_enabled,
             0,
             0,
             0,
             std::bit_cast<float>(FixedView::columns),
             std::bit_cast<float>(FixedView::rows),
             FixedView::rows / cell_pixels + extra_sort_rows,
             own.unit_count,
             state.game.local_seat}
        );
    }

    ~Looking() {
        const auto seen = read_view(state_.game);
        auto& own = state_.fixed_view;
        own.x = seen.x;
        own.y = seen.y;
        own.target_x = seen.target_x;
        own.target_y = seen.target_y;
        own.shake_duration = seen.shake_duration;
        own.shake_remaining = seen.shake_remaining;
        own.shake_amplitude = seen.shake_amplitude;
        own.shake_enabled = seen.shake_enabled;
        own.unit_count = seen.unit_count;
        write_view(state_.game, player_);
    }

    Looking(const Looking&) = delete;
    Looking& operator=(const Looking&) = delete;

  private:

    Setup& state_;
    ViewFields player_;
};

/// The radar shows the player's view, never this one.
constexpr present::view::ViewRadarHooks no_radar{nullptr, [](void*, const KingdomsGame&) {}};

/// Poses what this view shows, as drawing it would.
void hold_viewed_poses(Setup& state) {
    ui::hud::visit_drawn_units(
        state.game,
        state.slots,
        state.fixed_view.units,
        &state,
        [](void* owner, const KingdomsUnit& unit) {
            (void)present::model::visit_posed_units(
                match(owner).scene, unit, owner, [](void* context, const KingdomsUnit& posed) {
                    auto& model = match_model(context, posed.script_machine);
                    present::model::hold_pose(model.held, *model.state, posed);
                }
            );
        }
    );
}

/// Counts one picture, and moves the detail of new units toward the pace.
void step_pace(FixedPace& pace) {
    pace.step();
    ui::hud::BattleFrameDisplay display{};
    display.automatic = true;
    display.margin = 2;
    display.speed = pace.pace.refresh.detail_limit;
    display.rate = static_cast<uint16_t>(pace.pace.counted);
    ui::hud::ui_hud_follow_rate(display);
    pace.pace.refresh.detail_limit = display.speed;
}

} // namespace

void move_fixed_view(
    Setup& state, int32_t x, int32_t y, int32_t glide, sim::scenario::map_script::ViewOrigin origin
) {
    using sim::scenario::map_script::ViewOrigin;
    const auto& game = state.game;
    switch (origin) {
    case ViewOrigin::start:
        x += std::bit_cast<int32_t>(static_cast<float>(game.map_x)) / 2 - FixedView::columns / 2;
        y += std::bit_cast<int32_t>(static_cast<float>(game.map_y)) / 2 - FixedView::rows / 2;
        break;
    case ViewOrigin::half_window:
        x = FixedView::columns / 2;
        y = FixedView::rows / 2;
        break;
    case ViewOrigin::map_corner:
        break;
    }
    place_fixed_view(state, x, y, glide);
}

void place_fixed_view(Setup& state, int32_t x, int32_t y, int32_t glide) {
    const Looking looking(state);
    present::view::render_set_view_or_target(state.game, x, y, glide, no_radar);
}

void look_fixed_view(Setup& state) {
    if (state.sampled % FixedView::ticks_a_picture != 0)
        return;
    auto& view = state.fixed_view;
    if (state.sampled != 0) {
        step_pace(view.pace);
        step_viewed_shots(state);
    }
    view.units.resize(state.hot.size());
    const Looking looking(state);
    present::view::render_list_playfield_units(
        state.game,
        state.rules,
        {0, 0, FixedView::columns - 1, FixedView::rows - 1},
        state.slots,
        state.definitions,
        state.plots,
        state.sight.buffers,
        view.units
    );
    hold_viewed_poses(state);
}

void chase_fixed_view(Setup& state) {
    const Looking looking(state);
    present::view::render_chase_focus(
        state.game, state.slots, state.shots.shots, state.runtime_seed, no_radar
    );
}

void shake_views(Setup& state, int32_t magnitude, int32_t duration) {
    const auto shake = [&](uint8_t still) {
        constexpr int32_t out_of_view = 2;
        const bool seen =
            present::view::console_test_point_in_view(state.game, state.fixed_view.blast);
        present::view::console_blend_saved_point(
            state.game, still, seen ? magnitude : magnitude / out_of_view, duration
        );
    };
    shake(state.console_settings.no_shake);
    const Looking looking(state);
    shake(0);
}

void hear_features(sim::features::FeatureUpdate& update) {
    auto& state = match(update.context);
    auto& objects = update.events.objects;
    auto scan = update.scan;
    scan.context = &state;
    {
        // A busy speaker keeps a player's sounds waiting. The battle's count
        // down as if none were, so they do so alike for every player.
        const Looking looking(state);
        scan.los_bytes = state.los.at(state.game.periodic_seat);
        scan.voices = [](void*, oa_ref32) { return oa::audio::default_voice_limit; };
        scan.play = [](void* owner, int32_t category, const char* name, int32_t, int32_t) {
            roll_category(match(owner), category, name);
        };
        sim::features::net_scan_feature_cells(objects, scan);
    }
    if (!state.sound_device->is_open())
        return;
    state.heard_seed = state.runtime_seed;
    state.heard_features.resize(state.plots.size());
    scan.timers = state.heard_features;
    scan.los_bytes = state.los.at(state.game.periodic_seat);
    scan.random_state = &state.heard_seed;
    scan.voices = [](void* owner, oa_ref32) {
        return audio::sound::audio_available_voices(match(owner).sound_device->mixer);
    };
    scan.play = play_heard_sound;
    sim::features::net_scan_feature_cells(objects, scan);
}

} // namespace oa::kingdoms::app::match_calls
