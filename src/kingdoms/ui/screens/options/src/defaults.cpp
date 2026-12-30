// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "defaults.hpp"

namespace oa::kingdoms::ui::screens_options {

void interface_defaults(messages::InterfaceSettings& settings) {
    constexpr int normal_speed = 10;
    constexpr int initial_scroll = 32;
    constexpr int initial_lines = 10;
    constexpr int initial_delay = 10;
    settings.display_clock = 0;
    settings.chat_level = 1;
    settings.use_left_click = 1;
    settings.use_default_alt = 1;
    settings.text_scroll_time = initial_delay;
    settings.max_text_lines = initial_lines;
    settings.game_speed = normal_speed;
    settings.scroll_speed = initial_scroll;
}

void music_defaults(messages::MusicSettings& settings) {
    constexpr int initial_volume = 64;
    settings.volume = initial_volume;
    settings.enabled = 1;
}

void sound_defaults(messages::SoundSettings& settings) {
    constexpr int initial_volume = 32;
    settings.volume = initial_volume;
    settings.sound_mode = 1;
    settings.speech_fx = 1;
}

void defs_init_language_defaults(messages::VisualSettings& settings, bool german) {
    constexpr int initial_width = 640;
    constexpr int initial_height = 480;
    constexpr int redraw_all = 101;
    settings.screen_width = initial_width;
    settings.screen_height = initial_height;
    settings.hardware_cursor = 0;
    settings.damage_bars = 0;
    settings.draw_shadows = 1;
    settings.shading = 1;
    settings.minimize_on_deactivate = 1;
    settings.anti_alias = 1;
    settings.bilinear_filter = 0;
    settings.scale_all = 0;
    settings.unit_scale = 0;
    settings.shadow_scale = 0;
    settings.unit_redraw_pct = redraw_all;
    settings.pixel_sampling = !german;
}

} // namespace oa::kingdoms::ui::screens_options
