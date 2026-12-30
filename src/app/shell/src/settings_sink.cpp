// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Puts a change of the settings in effect: the shared rows through the
// engine's setters, then the running game's own rows.
#include "oa/app/shell/settings_sink.hpp"

#include <cstdint>

namespace oa::app {

void apply_settings(
    const EngineServices& engine,
    const GameSurface& game,
    const oa::ui::engine_settings::EngineSettings& before,
    const oa::ui::engine_settings::EngineSettings& chosen,
    SettingsStep step
) {
    void* const context = engine.context;
    // The battle camera first: told that Full 3D went off, it leaves the
    // view where a turn had pulled it.
    if (engine.apply_battle_camera != nullptr)
        engine.apply_battle_camera(context, chosen);
    if ((before.allow_full_3d != chosen.allow_full_3d ||
         before.unlocked_camera != chosen.unlocked_camera) &&
        engine.apply_live_camera != nullptr)
        engine.apply_live_camera(context, chosen.allow_full_3d, chosen.unlocked_camera);
    if (before.sticky_modifiers != chosen.sticky_modifiers &&
        engine.apply_sticky_modifiers != nullptr)
        engine.apply_sticky_modifiers(context, chosen.sticky_modifiers);
    if (before.pointer_keys != chosen.pointer_keys && engine.apply_pointer_keys != nullptr)
        engine.apply_pointer_keys(context, chosen.pointer_keys);
    // Turning Hold to confirm off drops a hold that has not finished.
    if (before.hold_to_confirm && !chosen.hold_to_confirm && engine.cancel_hold_confirm != nullptr)
        engine.cancel_hold_confirm(context);
    // Turning the order wheel off, or choosing the other button, drops a
    // press that is waiting and closes a wheel the mouse opened.
    if (before.order_wheel != chosen.order_wheel && engine.cancel_order_wheel != nullptr)
        engine.cancel_order_wheel(context);
    // The graphics card applies from the next start.
    if (before.graphics_card != chosen.graphics_card && engine.note_graphics_card_change != nullptr)
        engine.note_graphics_card_change(context, chosen.graphics_card);
    // A frame rate the command line gave holds for the run.
    const bool rate_given =
        engine.max_frame_rate_given != nullptr && engine.max_frame_rate_given(context);
    if (!rate_given && engine.set_max_frame_rate != nullptr)
        engine.set_max_frame_rate(context, chosen.max_frame_rate);
    if (engine.set_unit_supersampling != nullptr)
        engine.set_unit_supersampling(context, static_cast<uint32_t>(chosen.anti_aliasing));
    if (before.frame_stats != chosen.frame_stats && engine.show_frame_stats != nullptr)
        engine.show_frame_stats(context, chosen.frame_stats);
    if (engine.set_frame_graph_seconds != nullptr)
        engine.set_frame_graph_seconds(context, static_cast<uint32_t>(chosen.frame_graph));
    if ((before.renderer != chosen.renderer ||
         before.hardware_acceleration != chosen.hardware_acceleration) &&
        engine.apply_render_tier != nullptr)
        engine.apply_render_tier(context, chosen.renderer, chosen.hardware_acceleration);
    if (engine.apply_vertical_sync != nullptr)
        engine.apply_vertical_sync(context);
    const bool menu_moved = before.menu_scaling != chosen.menu_scaling;
    const bool hud_moved = before.hud_scaling != chosen.hud_scaling;
    if ((menu_moved || hud_moved) && engine.apply_output_mode != nullptr)
        engine.apply_output_mode(
            context, chosen.menu_scaling, chosen.hud_scaling, menu_moved, hud_moved
        );
    // The rules before the language, which reads them for what it shows.
    if ((before.enhanced_mode != chosen.enhanced_mode ||
         before.developer_mode != chosen.developer_mode ||
         before.hack_overrides != chosen.hack_overrides) &&
        engine.apply_hack_overrides != nullptr)
        engine.apply_hack_overrides(context);
    // The language shows at once, on the screen under the settings too.
    if (engine.set_language_choice != nullptr)
        engine.set_language_choice(context, chosen.language);
    if (before.game_files_backed_up != chosen.game_files_backed_up &&
        engine.apply_game_files_backups != nullptr)
        engine.apply_game_files_backups(context, chosen.game_files_backed_up);
    if (engine.apply_graphics_packs != nullptr)
        engine.apply_graphics_packs(context, chosen.graphics_packs_off, chosen.shader_packages);
    if (engine.apply_key_timings != nullptr)
        engine.apply_key_timings(context);
    // The game's own rows last, once, with what moved.
    if (game.apply_game_rows != nullptr)
        game.apply_game_rows(game.context, before, chosen, step);
}

} // namespace oa::app
