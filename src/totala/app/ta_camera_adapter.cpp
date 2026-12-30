// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation's match tells the battle camera every game shares.
#include "ta_camera_adapter.hpp"

#include "oa/app/runtime.hpp"
#include "oa/app/shell/frame_pacing.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/present/renderer.hpp"
#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/sim/messages.hpp"
#include "oa/sim/unit_movement/terrain.hpp"

#include <array>
#include <memory>

namespace oa::app {

namespace {

namespace keys = ui::key_bindings;

/// The runtime the camera's adapter was made with.
Runtime& runtime_of(void* context) {
    return *static_cast<Runtime*>(context);
}

} // namespace

CameraRenderer TaCamera::renderer(const Runtime& runtime) noexcept {
    // Only a renderer with a turned view draws one, and Full 3D none where
    // no graphics device could be made for it; a headless check draws it
    // off screen whatever the tier.
    const bool turns = (engine_picture_supports(
                            runtime.active_renderer(), oa::present::renderer::Setting::turned_view
                        ) &&
                        runtime.turned_view() != renderer_registry::TurnedView::refused) ||
                       runtime.options_.headless_check;
    return {turns, runtime.detail_zoom_floor()};
}

bool TaCamera::input_owned(const Runtime& runtime) {
    return runtime.match_question_open() || runtime.chat_composing_ ||
           runtime.whiteboard_input_.editing || runtime.match_paused_;
}

std::unique_ptr<BattleCamera> Runtime::make_battle_camera(Runtime& runtime) {
    CameraAdapter adapter;
    adapter.context = &runtime;
    adapter.play_area = [](void* context) {
        const auto& layout = runtime_of(context).match_layout_;
        return CameraArea{
            layout.left, layout.top, layout.battlefield_width(), layout.battlefield_height()
        };
    };
    adapter.shown_map = [](void* context) {
        const Runtime& game = runtime_of(context);
        // A tile of a photo is one piece of a view the limits held already.
        // Held again for its own smaller picture, it would show another part
        // of the map.
        if (!game.selected_tnt_ || game.photo_tile_map_offset_.has_value() ||
            game.photo_tile_frame_)
            return std::array<int32_t, 2>{};
        return game.shown_map_size();
    };
    adapter.height_at = [](void* context, int32_t map_x, int32_t map_z) {
        const Runtime& game = runtime_of(context);
        if (!game.selected_tnt_)
            return 0.0F;
        const oa::sim::unit_movement::Terrain terrain(*game.selected_tnt_);
        return static_cast<float>(terrain.height(map_x << 16, map_z << 16));
    };
    adapter.scroll_distance = [](void* context, uint64_t elapsed_ns) {
        const Runtime& game = runtime_of(context);
        // A turned view whose frame failed stays until it is drawn again.
        if (game.live_renderer_active() && game.live_renderer_failed())
            return 0.0;
        // Pixels per 30 Hz clock unit, as in 3.1c: the match record's speed,
        // which the console's ScrollSpeed sets, or the preference.
        const auto speed = game.match_ != nullptr ? game.match_->state().game.scroll_speed
                                                  : game.preferences_.scroll_speed;
        return frame_pacing::scroll_distance(speed, elapsed_ns);
    };
    adapter.start_view = [](void* context) { return runtime_of(context).campaign_start_view(); };
    adapter.next_report = [](void* context) {
        Runtime& game = runtime_of(context);
        oa::sim::messages::cycle_reported_units(game.match_->state(), game.message_hooks());
    };
    adapter.view_placed = [](void* context, const PlacedView&) {
        // A pan during a photo seek keeps the place the player just set.
        runtime_of(context).note_photo_replay_camera();
    };
    adapter.store_view = [](void* context, int32_t slot, int32_t, int32_t) {
        Runtime& game = runtime_of(context);
        game.bind_match_view();
        auto& record = game.match_->state().game;
        // The view's own place: a view saved while a blast shakes it comes
        // back to where it rests.
        const auto place = game.resting_camera();
        record.camera_x = static_cast<uint32_t>(place[0]);
        record.camera_y = static_cast<uint32_t>(place[1]);
        oa::present::world_renderer::camera_store_slot(record, slot);
    };
    adapter.recall_view = [](void* context, int32_t slot) -> std::optional<std::array<int32_t, 2>> {
        auto& record = runtime_of(context).match_->state().game;
        // The slot holds the view that was stored, which may sit past the
        // map's edge. Recalling through the record clamps that place to the
        // corner, so the view takes the slot itself.
        const std::array<int32_t, 2> stored{record.camera_slot_x[slot], record.camera_slot_y[slot]};
        oa::present::world_renderer::camera_recall_slot(record, slot);
        return stored;
    };
    adapter.shake_offset = [](void* context) { return runtime_of(context).view_shake(); };
    adapter.ground_hit = [](void* context, float x, float y) -> std::optional<GroundPoint> {
        const auto hit = runtime_of(context).live_ground_hit(x, y);
        if (!hit)
            return std::nullopt;
        return GroundPoint{(*hit)[0], (*hit)[1], (*hit)[2]};
    };
    adapter.ground_projection = [](void* context) {
        return runtime_of(context).live_ground_projection();
    };
    adapter.view_held = [](void* context) { return runtime_of(context).photo_camera_locked(); };
    adapter.scripted = [](void* context) { return runtime_of(context).director_mode(); };
    adapter.input_owned = [](void* context) { return TaCamera::input_owned(runtime_of(context)); };
    adapter.order_armed = [](void* context) {
        const Runtime& game = runtime_of(context);
        return game.match_command_ != MatchCommand::none || game.pending_build_type_ != 0;
    };
    adapter.followed_point = [](void* context) -> std::optional<GroundPoint> {
        const Runtime& game = runtime_of(context);
        if (!game.match_tracking_ || !game.match_unit_present(game.tracked_match_unit_))
            return std::nullopt;
        return game.unit_view_point(game.tracked_match_unit_);
    };
    adapter.follow_stopped = [](void* context) { runtime_of(context).stop_match_tracking(); };
    adapter.zoom_range = [](void* context) -> std::optional<std::array<float, 2>> {
        const Runtime& game = runtime_of(context);
        // Photo mode uses its own range, so play's settings are left as they are.
        if (!game.photo_mode())
            return std::nullopt;
        return game.photo_zoom_limits();
    };
    return std::make_unique<BattleCamera>(adapter);
}

std::optional<keys::InputEvent> TaCamera::input(const Runtime& runtime, const SDL_Event& event) {
    keys::InputEvent input;
    input.modifiers = runtime.pointer_modifier_bits();
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        input.kind = keys::InputKind::key;
        input.down = event.type == SDL_EVENT_KEY_DOWN;
        return input;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        input.kind = keys::InputKind::button;
        input.down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        input.button = renumber(event.button.button);
        return input;
    case SDL_EVENT_MOUSE_WHEEL:
        input.kind = keys::InputKind::wheel;
        input.down = true;
        // The modifiers as the bindings read this turn: the keys held, and a
        // sticky modifier as it was when the event began.
        input.modifiers = static_cast<uint8_t>(input.modifiers | runtime.sticky_modifier_bits());
        return input;
    default:
        return std::nullopt;
    }
}

CameraPointer TaCamera::pointer(const SDL_Event& event) noexcept {
    CameraPointer pointer;
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        pointer.x = event.motion.x;
        pointer.y = event.motion.y;
        pointer.dx = event.motion.xrel;
        pointer.dy = event.motion.yrel;
        pointer.moved = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        pointer.x = event.button.x;
        pointer.y = event.button.y;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        pointer.x = event.wheel.mouse_x;
        pointer.y = event.wheel.mouse_y;
        pointer.wheel = event.wheel.y;
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        pointer.focus_lost = true;
        break;
    default:
        break;
    }
    return pointer;
}

} // namespace oa::app
