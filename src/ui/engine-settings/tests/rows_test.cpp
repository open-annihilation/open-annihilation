// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every setting's row, written out as literals: its kind, its label, the
// lines its hint takes without and with Controller's Steam Input notice and
// a Steam Deck's screen rate, the stops, levels or choices it offers, a
// strip's level width or a drop-down's field width, the levels a strip lets
// a player choose, whether its hint lines are its status, its lock while a
// game is in progress, and the field of the dialog's locks that locks it.
// Every row's id and every item's or level's id, each one word, the latter
// the word the preferences keep it as. Then the dialog's display list, on
// every section of every kind of dialog, at its top and its scroll end,
// unlocked and under a game's locks: every control named once, every
// control the dialog's layout lists there, and Tab in the dialog's focus
// order. Graphics card's hint: the cards the host found, and the notice
// that names the card the window is drawn on.

#include "geometry.hpp"
#include "updates_page.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/kit/rows.hpp"
#include "oa/platform/preferences/identity.hpp"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace settings = oa::ui::engine_settings;
namespace geometry = oa::ui::engine_settings::geometry;
namespace kit = oa::ui::kit;

using kit::RowKind;
using settings::Lock;
using settings::Locks;
using settings::Setting;

/// What a setting's row is, as the dialog shows it.
struct Expected {
    Setting setting{};      ///< the setting
    RowKind kind{};         ///< what its control is
    std::string_view label; ///< its label, in English
    std::size_t lines{};    ///< the lines its hint takes
    /// The lines its hint takes with the Steam Input notice and a Steam
    /// Deck's screen rate.
    std::size_t deck_lines{};
    /// A slider's stops, a strip's levels or a drop-down's choices; 0 for none.
    int32_t values{};
    int32_t width{};          ///< a strip's level width or a drop-down's field width; 0 for none
    int32_t offered{};        ///< the levels of a strip a player may choose; 0 for none
    bool hint_is_status{};    ///< its hint lines are its status
    Lock in_game{};           ///< its lock while a game is in progress
    Lock Locks::* own_lock{}; ///< the field of the dialog's locks that locks it; null for none
};

// The rows, in Setting's order. A strip's offered levels and a drop-down's
// choices are those of a dialog of the engine's settings opened over the
// defaults: Language offers System default and the built-in languages.
// clang-format off
constexpr std::array<Expected, 175> kExpected{{
    {Setting::path_search, RowKind::slider, "Pathfinding cycles", 1, 1, 8, 0, 0, false, Lock::in_game, &Locks::path_search},
    {Setting::wheel_zoom, RowKind::toggle, "Mouse wheel zoom", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::max_zoom_out, RowKind::choice, "Maximum zoom out", 1, 1, 7, 248, 0, false, Lock::none, nullptr},
    {Setting::max_zoom_in, RowKind::choice, "Maximum zoom in", 1, 1, 4, 248, 0, false, Lock::none, nullptr},
    {Setting::view_past_map_edge, RowKind::levels, "View past the map's edge", 1, 1, 3, 34, 3, false, Lock::none, nullptr},
    {Setting::middle_click_pan, RowKind::toggle, "Middle-click pans", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::escape_opens_menu, RowKind::toggle, "Escape opens the game menu", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::switch_alt, RowKind::toggle, "Select groups without Alt", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::window_edge, RowKind::levels, "Window edge", 1, 1, 3, 50, 3, false, Lock::none, nullptr},
    {Setting::window_edge_stickiness, RowKind::slider, "Edge stickiness", 1, 1, 51, 0, 0, false, Lock::none, &Locks::edge_stickiness},
    {Setting::unit_limit, RowKind::slider, "Unit limit", 1, 1, 30, 0, 0, false, Lock::in_game, &Locks::unit_limit},
    {Setting::max_frame_rate, RowKind::slider, "Maximum frame rate", 1, 2, 19, 0, 0, false, Lock::none, &Locks::max_frame_rate},
    {Setting::anti_aliasing, RowKind::levels, "Enhanced anti-aliasing", 1, 1, 5, 23, 5, false, Lock::none, nullptr},
    {Setting::screen_size, RowKind::slider, "Screen size", 1, 1, 5, 0, 0, false, Lock::none, nullptr},
    {Setting::developer_mode, RowKind::toggle, "Enable developer mode", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::frame_stats, RowKind::toggle, "Show performance statistics", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::renderer, RowKind::levels, "Renderer", 2, 2, 3, 76, 3, true, Lock::none, &Locks::renderer},
    {Setting::vertical_sync, RowKind::toggle, "Vertical sync", 1, 1, 0, 0, 0, false, Lock::none, &Locks::vertical_sync},
    {Setting::language, RowKind::choice, "Language", 1, 1, 6, 280, 0, false, Lock::none, &Locks::language},
    {Setting::modern_fonts, RowKind::toggle, "Use modern fonts for game text", 1, 1, 0, 0, 0, false, Lock::none, &Locks::modern_fonts},
    {Setting::text_outline, RowKind::toggle, "Font outline", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::text_shadow, RowKind::toggle, "Font shadow", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::text_background, RowKind::toggle, "Game text background", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::unicode_chat, RowKind::toggle, "Enable Unicode multiplayer chat", 1, 1, 0, 0, 0, false, Lock::none, &Locks::unicode_chat},
    {Setting::text_size, RowKind::slider, "Text size", 1, 1, 26, 0, 0, false, Lock::none, &Locks::text_size},
    {Setting::touch_drag, RowKind::levels, "One-finger drag", 1, 1, 3, 59, 3, false, Lock::none, nullptr},
    {Setting::touch_hold_delay, RowKind::slider, "Hold delay", 1, 1, 10, 0, 0, false, Lock::none, nullptr},
    {Setting::touch_latches, RowKind::levels, "QUEUE and ADD", 1, 1, 2, 64, 2, false, Lock::none, nullptr},
    {Setting::touch_haptics, RowKind::toggle, "Haptics", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::touch_left_handed, RowKind::toggle, "Left-handed layout", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::touch_control_size, RowKind::levels, "Control size", 1, 1, 3, 53, 3, false, Lock::none, nullptr},
    {Setting::pad_scheme, RowKind::levels, "Scheme", 1, 1, 2, 60, 2, false, Lock::none, nullptr},
    {Setting::pad_right_trackpad, RowKind::levels, "Right trackpad", 1, 1, 2, 51, 2, false, Lock::none, nullptr},
    {Setting::pad_pointer_speed, RowKind::slider, "Pointer speed", 1, 1, 26, 0, 0, false, Lock::none, nullptr},
    {Setting::pad_acceleration, RowKind::levels, "Pointer acceleration", 1, 1, 3, 34, 3, false, Lock::none, nullptr},
    {Setting::pad_glide, RowKind::toggle, "Trackpad glide", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::pad_right_stick, RowKind::levels, "Right stick", 1, 1, 3, 46, 3, false, Lock::none, nullptr},
    {Setting::pad_magnetism, RowKind::toggle, "Magnetism (stick pointer)", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::pad_gyro, RowKind::choice, "Gyro pointer", 1, 1, 4, 248, 0, false, Lock::none, nullptr},
    {Setting::pad_gyro_speed, RowKind::slider, "Gyro speed", 1, 1, 36, 0, 0, false, Lock::none, nullptr},
    {Setting::pad_haptics, RowKind::levels, "Haptics", 1, 1, 3, 41, 3, false, Lock::none, nullptr},
    {Setting::pad_prompts, RowKind::choice, "Button prompts", 1, 1, 6, 200, 0, false, Lock::none, nullptr},
    {Setting::pad_left_handed, RowKind::toggle, "Left-handed", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::pad_steam_input_notice, RowKind::text, "Steam Input", 4, 4, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::snap_override_key, RowKind::slider, "Snap override key", 1, 1, 16, 0, 0, false, Lock::none, nullptr},
    {Setting::autoclick_key, RowKind::slider, "Autoclick key", 1, 1, 16, 0, 0, false, Lock::none, nullptr},
    {Setting::rotate_build_key, RowKind::slider, "Rotate build key", 1, 1, 16, 0, 0, false, Lock::none, nullptr},
    {Setting::patrol_hold, RowKind::slider, "Hold position", 1, 1, 3, 0, 0, false, Lock::none, nullptr},
    {Setting::patrol_maneuver, RowKind::slider, "Maneuver", 1, 1, 3, 0, 0, false, Lock::none, nullptr},
    {Setting::patrol_roam, RowKind::slider, "Roam", 1, 1, 3, 0, 0, false, Lock::none, nullptr},
    {Setting::guard_hold, RowKind::slider, "Hold position", 1, 1, 3, 0, 0, false, Lock::none, nullptr},
    {Setting::guard_maneuver, RowKind::slider, "Maneuver", 1, 1, 3, 0, 0, false, Lock::none, nullptr},
    {Setting::guard_roam, RowKind::slider, "Roam", 1, 1, 3, 0, 0, false, Lock::none, nullptr},
    {Setting::mex_snap_radius, RowKind::slider, "Mex snap radius", 1, 1, 2, 0, 0, false, Lock::none, &Locks::mex_snap},
    {Setting::wreck_snap_radius, RowKind::slider, "Wreck snap radius", 1, 1, 2, 0, 0, false, Lock::none, &Locks::wreck_snap},
    {Setting::optimize_dt_rows, RowKind::toggle, "Optimize DT rows", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::full_rings, RowKind::toggle, "Full rings", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::chat_backdrop, RowKind::toggle, "Accessible chat", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::panel_background, RowKind::slider, "Resource bar background", 1, 1, 3, 0, 0, false, Lock::none, nullptr},
    {Setting::game_files_summary, RowKind::value_and_button, "Installed", 2, 2, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::game_files_backed_up, RowKind::toggle, "Include in device backups", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::game_files_location, RowKind::text, "Where the files are", 2, 2, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::user_folder, RowKind::buttons, "Your files", 2, 2, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::menu_scaling, RowKind::levels, "Menu scaling", 1, 1, 3, 71, 3, false, Lock::none, nullptr},
    {Setting::native_density, RowKind::toggle, "Native pixel density", 1, 1, 0, 0, 0, false, Lock::none, &Locks::native_density},
    {Setting::explosion_flash, RowKind::levels, "Explosion flash", 1, 1, 3, 50, 3, false, Lock::none, &Locks::card_effects},
    {Setting::zoomed_out_units, RowKind::levels, "Zoomed out units", 2, 2, 3, 56, 2, false, Lock::none, &Locks::card_effects},
    {Setting::zoomed_out_after, RowKind::choice, "After zoom", 1, 1, 10, 200, 0, false, Lock::none, &Locks::zoomed_out_after},
    {Setting::window_frame, RowKind::levels, "Window frame", 1, 1, 2, 85, 2, false, Lock::none, nullptr},
    {Setting::hud_scaling, RowKind::toggle, "HUD scaling", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::interface_size, RowKind::choice, "Interface size", 1, 1, 5, 200, 0, false, Lock::none, nullptr},
    {Setting::more_in_library, RowKind::value_and_button, "More languages", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::kit_gallery, RowKind::value_and_button, "UI kit gallery", 2, 2, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_registration, RowKind::text, "File type registration", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oamod, RowKind::toggle, "Mod packages (.oamod)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oamap, RowKind::toggle, "Map packs (.oamap)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oalang, RowKind::toggle, "Language packs (.oalang)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oareg, RowKind::toggle, "Registry files (.oareg)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oamut, RowKind::toggle, "Mutator packages (.oamut)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oabrain, RowKind::toggle, "Brain packages (.oabrain)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oakeys, RowKind::toggle, "Key layout packages (.oakeys)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::file_type_oalaunch, RowKind::toggle, "Launch files (.oalaunch)", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    {Setting::file_types_note, RowKind::text, "File types", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
#else
    {Setting::file_types_note, RowKind::text, "File types", 2, 2, 0, 0, 0, false, Lock::none, nullptr},
#endif
    {Setting::skirmish_players, RowKind::slider, "Skirmish players", 1, 1, 9, 0, 0, false, Lock::in_game, &Locks::skirmish_players},
    {Setting::smooth_motion, RowKind::toggle, "Smooth motion", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::weapon_lighting, RowKind::slider, "Coloured weapon lighting", 1, 1, 21, 0, 0, false, Lock::none, &Locks::card_effects},
    {Setting::nanolathe_lighting, RowKind::slider, "Nanolathe glow", 1, 1, 21, 0, 0, false, Lock::none, nullptr},
    {Setting::wreck_glow, RowKind::slider, "Wreck glow", 1, 1, 21, 0, 0, false, Lock::none, nullptr},
    {Setting::heat_distortion, RowKind::slider, "Heat distortion", 1, 1, 21, 0, 0, false, Lock::none, &Locks::card_effects},
    {Setting::water_ripples, RowKind::slider, "Water ripples", 1, 1, 21, 0, 0, false, Lock::none, &Locks::water_effects},
    {Setting::coastal_waves, RowKind::slider, "Coastal waves", 1, 1, 21, 0, 0, false, Lock::none, &Locks::water_effects},
    {Setting::underwater_shimmer, RowKind::slider, "Underwater shimmer", 1, 1, 21, 0, 0, false, Lock::none, &Locks::water_effects},
    {Setting::naval_reflections, RowKind::slider, "Naval reflections", 1, 1, 21, 0, 0, false, Lock::none, &Locks::water_effects},
    {Setting::allow_full_3d, RowKind::toggle, "3D camera", 1, 1, 0, 0, 0, false, Lock::none, &Locks::camera_3d},
    {Setting::unlocked_camera, RowKind::toggle, "Unlocked camera", 1, 1, 0, 0, 0, false, Lock::none, &Locks::unlocked_camera},
    {Setting::welcome_setup, RowKind::value_and_button, "Welcome setup", 2, 2, 0, 0, 0, false, Lock::main_menu, &Locks::welcome_setup},
    {Setting::fog_of_war, RowKind::levels, "Fog of war", 1, 1, 2, 56, 2, false, Lock::none, nullptr},
    {Setting::lighter_far_units, RowKind::toggle, "Lighter far units", 1, 1, 0, 0, 0, false, Lock::none, &Locks::card_effects},
    {Setting::new_unit_shadows, RowKind::toggle, "New unit shadows", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::mod_limits_heading, RowKind::heading, "SET BY THE MOD", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::weapon_types, RowKind::text, "Weapon types at most", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::sides, RowKind::text, "Sides at most", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::key_layout, RowKind::value_and_button, "Key layout", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::key_layout_for_mod, RowKind::choice, "Key layout with {mod}", 1, 1, 1, 248, 0, false, Lock::none, nullptr},
    {Setting::show_keys_on_buttons, RowKind::toggle, "Show keys on buttons", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::latching, RowKind::value_and_button, "Hold keys that latch", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::sticky_modifiers, RowKind::toggle, "Sticky modifiers", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::hold_to_confirm, RowKind::toggle, "Hold to confirm", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::long_press, RowKind::slider, "Long press", 1, 1, 17, 0, 0, false, Lock::none, nullptr},
    {Setting::slow_keys, RowKind::slider, "Slow keys", 1, 1, 21, 0, 0, false, Lock::none, nullptr},
    {Setting::bounce_keys, RowKind::slider, "Bounce keys", 1, 1, 21, 0, 0, false, Lock::none, nullptr},
    {Setting::order_wheel, RowKind::levels, "Order wheel", 1, 1, 3, 76, 3, false, Lock::none, nullptr},
    {Setting::pointer_keys, RowKind::toggle, "Pointer keys", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::double_press, RowKind::slider, "Double press", 1, 1, 18, 0, 0, false, Lock::none, nullptr},
    {Setting::repeat_delay, RowKind::slider, "Key repeat delay", 1, 1, 19, 0, 0, false, Lock::none, nullptr},
    {Setting::repeat_rate, RowKind::slider, "Key repeat rate", 1, 1, 30, 0, 0, false, Lock::none, nullptr},
    {Setting::drag_threshold, RowKind::slider, "Drag threshold", 1, 1, 9, 0, 0, false, Lock::none, nullptr},
    {Setting::edge_scroll, RowKind::toggle, "Edge scrolling", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::move_overlays, RowKind::toggle, "Move overlays", 2, 2, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::arrange_overlays, RowKind::value_and_button, "Overlay places", 1, 1, 0, 0, 0, false, Lock::none, &Locks::arrange_overlays},
    {Setting::window_size, RowKind::choice, "Window size", 1, 1, 4, 200, 0, false, Lock::none, nullptr},
    {Setting::reset_window_positions, RowKind::value_and_button, "Reset window positions", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::group_keys_centre, RowKind::choice, "Group keys centre the view", 1, 1, 3, 248, 0, false, Lock::none, nullptr},
    {Setting::double_click_selects, RowKind::choice, "Double-click selects", 1, 1, 2, 248, 0, false, Lock::none, nullptr},
    {Setting::focus_lost, RowKind::choice, "When the window loses focus", 1, 1, 2, 248, 0, false, Lock::none, nullptr},
    {Setting::invert_3d_camera_pan, RowKind::toggle, "Invert 3D camera pan", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::invert_3d_camera_rotation, RowKind::toggle, "Invert 3D camera rotation", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::invert_mouse_zoom, RowKind::toggle, "Invert mouse zoom", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::look, RowKind::levels, "Look", 1, 1, 2, 60, 2, false, Lock::none, nullptr},
    {Setting::update_channel, RowKind::levels, "Update channel", 1, 1, 2, 56, 2, false, Lock::none, nullptr},
    {Setting::record_games, RowKind::toggle, "Record my games", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::keep_replays, RowKind::choice, "Keep replays for", 1, 1, 4, 200, 0, false, Lock::none, nullptr},
    {Setting::open_replay_files, RowKind::toggle, "Open replay files with Open Annihilation", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::colour_vision, RowKind::choice, "Colour vision", 1, 1, 5, 248, 0, false, Lock::none, nullptr},
    {Setting::shape_cues, RowKind::toggle, "Shape cues", 1, 1, 0, 0, 0, false, Lock::none, &Locks::shape_cues},
    {Setting::colour_preview, RowKind::text, "Preview", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::screen_reader, RowKind::levels, "Screen reader", 1, 1, 3, 88, 3, false, Lock::none, nullptr},
    {Setting::speak_chat, RowKind::levels, "Speak chat", 1, 1, 3, 90, 3, false, Lock::none, nullptr},
    {Setting::speak_lobby, RowKind::toggle, "Speak lobby changes", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::speak_ticker, RowKind::toggle, "Speak the ticker", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::always_show_focus, RowKind::toggle, "Always show focus", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::frame_graph, RowKind::levels, "Performance graph", 1, 1, 4, 31, 4, false, Lock::none, nullptr},
    {Setting::enhanced_mode, RowKind::toggle, "Enhanced Mode", 1, 1, 0, 0, 0, false, Lock::in_game, &Locks::enhanced_mode},
    {Setting::graphics_card, RowKind::choice, "Graphics card", 1, 1, 3, 200, 0, false, Lock::none, &Locks::graphics_card},
    {Setting::display_heading, RowKind::heading, "DISPLAY", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::camera_heading, RowKind::heading, "CAMERA", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::units_heading, RowKind::heading, "UNITS", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::effects_heading, RowKind::heading, "EFFECTS", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::water_heading, RowKind::heading, "WATER", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::play_any_game, RowKind::toggle, "Show Play Any Game", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::cursor_size, RowKind::choice, "Cursor size", 1, 1, 5, 200, 0, false, Lock::none, nullptr},
    {Setting::hardware_cursor, RowKind::toggle, "Hardware cursor", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::build_cards, RowKind::toggle, "Build cards", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::effects_volume, RowKind::slider, "Sound effects", 0, 0, 65, 0, 0, false, Lock::none, nullptr},
    {Setting::music_volume, RowKind::slider, "Music volume", 0, 0, 128, 0, 0, false, Lock::none, nullptr},
    {Setting::music_enabled, RowKind::toggle, "Play music", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::unit_speech, RowKind::toggle, "Unit speech", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::left_click_orders, RowKind::toggle, "Left-click orders", 1, 1, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_packs_heading, RowKind::heading, "GRAPHICS PACKS", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_1, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_2, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_3, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_4, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_5, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_6, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_7, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_8, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_9, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_10, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_11, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_12, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_13, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_14, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_15, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
    {Setting::graphics_pack_16, RowKind::toggle, "", 0, 0, 0, 0, 0, false, Lock::none, nullptr},
}};
// clang-format on

static_assert(
    kExpected.size() == static_cast<std::size_t>(Setting::graphics_pack_16) + 1,
    "every setting has its row"
);

/// Every field of the dialog's locks that locks a row.
constexpr std::array<Lock Locks::*, 24> kLockFields{
    &Locks::path_search,     &Locks::unit_limit,       &Locks::skirmish_players,
    &Locks::max_frame_rate,  &Locks::renderer,         &Locks::vertical_sync,
    &Locks::mex_snap,        &Locks::wreck_snap,       &Locks::text_size,
    &Locks::language,        &Locks::modern_fonts,     &Locks::unicode_chat,
    &Locks::native_density,  &Locks::zoomed_out_after, &Locks::edge_stickiness,
    &Locks::unlocked_camera, &Locks::card_effects,     &Locks::water_effects,
    &Locks::enhanced_mode,   &Locks::welcome_setup,    &Locks::shape_cues,
    &Locks::graphics_card,   &Locks::camera_3d,        &Locks::arrange_overlays,
};

/// Returns a dialog of the engine's settings opened over the defaults.
///
/// @return the dialog
settings::Dialog engine_dialog() {
    settings::Dialog dialog;
    settings::open_dialog(dialog, {}, {}, {}, "v0.8.0", settings::Page::controls);
    return dialog;
}

/// Returns a model of a dialog's chosen settings, the dialog's only read.
///
/// @param dialog the dialog
/// @return the model
geometry::SettingsModel model_of(const settings::Dialog& dialog) {
    return geometry::reading(dialog.chosen, dialog);
}

/// Returns what a setting's row is: its row spec's kind.
///
/// @param setting the setting
/// @return its kind
RowKind row_kind(Setting setting) {
    return geometry::kind_of(setting);
}

/// Returns the lines a setting's hint takes, as its row spec gives them.
///
/// @param setting the setting
/// @param deck with the Steam Input notice and a Steam Deck's 90 Hz screen
/// @return the lines
std::size_t row_lines(Setting setting, bool deck) {
    settings::Dialog dialog = engine_dialog();
    dialog.steam_input = deck;
    dialog.steam_deck_panel_hz = deck ? 90 : 0;
    return kit::view_of(geometry::row_spec(setting), model_of(dialog), {}).hints.size();
}

/// Returns the stops, levels or choices a setting's row offers.
///
/// @param dialog a dialog opened over the defaults
/// @param setting the setting
/// @return the count; 0 for a row that offers none
int32_t row_values(const settings::Dialog& dialog, Setting setting) {
    return kit::row_count(geometry::row_spec(setting), model_of(dialog));
}

/// Returns a strip's level width or a drop-down's field width.
///
/// @param setting the setting
/// @return the width; 0 for any other row
int32_t row_width(Setting setting) {
    const auto& spec = geometry::row_spec(setting);
    if (spec.kind != RowKind::levels && spec.kind != RowKind::choice)
        return 0;
    return spec.control_width;
}

/// Returns the levels a strip lets a player choose.
///
/// @param setting the setting
/// @return the levels; 0 for any other row
int32_t row_offered(Setting setting) {
    const auto& spec = geometry::row_spec(setting);
    if (spec.kind != RowKind::levels)
        return 0;
    return kit::row_offered(spec, model_of(engine_dialog()));
}

/// Returns whether a setting's hint lines are its status.
///
/// @param setting the setting
/// @return true when they are
bool row_status(Setting setting) {
    return geometry::row_spec(setting).hint_is_status;
}

/// Returns a setting's lock among the dialog's locks: the field of the
/// locks its row reads.
///
/// @param locks the dialog's locks
/// @param setting the setting
/// @return its lock
Lock row_lock(const Locks& locks, Setting setting) {
    return geometry::lock_of(locks, setting);
}

/// Returns a setting's label.
///
/// @param setting the setting
/// @return the label, in English
std::string_view row_label(Setting setting) {
    return geometry::row_spec(setting).label;
}

void every_setting_has_its_row() {
    const settings::Dialog dialog = engine_dialog();
    const Locks game = settings::settings_locks(settings::GameState{true, false, false, false});
    for (std::size_t index = 0; index < kExpected.size(); ++index) {
        const Expected& expected = kExpected[index];
        const Setting setting = expected.setting;
        OA_CHECK(static_cast<std::size_t>(setting) == index);
        OA_CHECK(row_kind(setting) == expected.kind);
        OA_CHECK(row_label(setting) == expected.label);
        OA_CHECK(row_lines(setting, false) == expected.lines);
        OA_CHECK(row_lines(setting, true) == expected.deck_lines);
        OA_CHECK(row_values(dialog, setting) == expected.values);
        OA_CHECK(row_width(setting) == expected.width);
        OA_CHECK(row_offered(setting) == expected.offered);
        OA_CHECK(row_status(setting) == expected.hint_is_status);
        OA_CHECK(row_lock(game, setting) == expected.in_game);
    }
}

void each_row_reads_its_own_lock() {
    for (const Expected& expected : kExpected) {
        // Its own field locks it, and no other.
        for (const auto field : kLockFields) {
            Locks locks{};
            locks.*field = Lock::set_by_host;
            const Lock lock = row_lock(locks, expected.setting);
            OA_CHECK(lock == (field == expected.own_lock ? Lock::set_by_host : Lock::none));
        }
        Locks every{};
        for (const auto field : kLockFields)
            every.*field = Lock::command_line;
        OA_CHECK(
            row_lock(every, expected.setting) ==
            (expected.own_lock != nullptr ? Lock::command_line : Lock::none)
        );
    }
}

/// Returns a dialog of the engine's settings.
///
/// @param locks what cannot be changed now
/// @param page the section shown
/// @param touch Touch is listed
/// @param game_files Game files is listed
/// @param controller Controller is listed
/// @return the dialog
settings::Dialog engine_dialog_of(
    const Locks& locks, settings::Page page, bool touch, bool game_files, bool controller
) {
    settings::Dialog dialog;
    settings::open_dialog(
        dialog,
        {},
        {},
        locks,
        "v0.8.0",
        page,
        {},
        settings::highest_unit_limit,
        {},
        nullptr,
        touch,
        game_files,
        controller
    );
    dialog.user_folder = std::string("/Users/player/Documents/Open Annihilation");
    return dialog;
}

/// Checks a dialog's display list: every control named once, by words of a
/// to z, 0 to 9 and hyphens; every control the dialog's layout lists is a
/// control of the same number in the list, the part lying in the control's
/// rectangle (a switch's halves, a strip's levels, Your files' buttons, an
/// entry's words and the scroll bar's well lie inside theirs, and every other
/// part is its whole control); and Tab stops only on the list's focusable,
/// enabled controls, each once. A composite stop stands for its parts.
///
/// @param dialog the dialog
/// @param what what the dialog shows, for a failure's message
void check_list(const settings::Dialog& dialog, const std::string& what) {
    const kit::DisplayList list = geometry::dialog_list(dialog, nullptr);
    const std::string problem = kit::name_problem(list);
    if (!problem.empty())
        std::cerr << what << ": " << problem << '\n';
    OA_CHECK(problem.empty());
    std::set<int32_t> numbers;
    for (const kit::Control& control : list.controls)
        OA_CHECK(numbers.insert(control.id).second);
    for (const settings::LayoutPart& part : settings::dialog_layout(dialog)) {
        if (part.control == settings::no_control)
            continue;
        const kit::Control* control = kit::control_of(list, part.control);
        const bool listed = control != nullptr && kit::wholly_in(part.rect, control->rect);
        if (!listed)
            std::cerr << what << ": control " << part.control << " (" << part.text
                      << ") is not in the list where the layout has it\n";
        OA_CHECK(listed);
    }
    // Tab stops only on the list's focusable, enabled controls, each once.
    // The section list is one stop: its id is not a control, and each part is.
    std::set<int32_t> stops;
    for (const int32_t stop : list.tab_order) {
        const kit::Composite* grouped = nullptr;
        for (const kit::Composite& composite : list.composites) {
            if (composite.id == stop)
                grouped = &composite;
        }
        if (grouped != nullptr) {
            OA_CHECK(stops.insert(stop).second);
            OA_CHECK(!grouped->parts.empty());
            for (const int32_t part : grouped->parts) {
                const kit::Control* part_control = kit::control_of(list, part);
                OA_CHECK(
                    part_control != nullptr && part_control->focusable && part_control->enabled
                );
                OA_CHECK(stops.insert(part).second);
            }
            continue;
        }
        const kit::Control* control = kit::control_of(list, stop);
        OA_CHECK(control != nullptr && control->focusable && control->enabled);
        OA_CHECK(stops.insert(stop).second);
    }
}

/// Checks a dialog's every section at its top and at its scroll end.
///
/// @param dialog the dialog, its kind and its offers set
/// @param what what the dialog is, for a failure's message
void check_every_section(settings::Dialog dialog, const std::string& what) {
    const auto pages =
        settings::dialog_pages(dialog.kind, dialog.touch, dialog.game_files, dialog.controller);
    for (const settings::Page page : pages) {
        dialog.page = page;
        const auto scroll = static_cast<std::size_t>(page);
        const std::string section = what + " section " + std::to_string(scroll);
        dialog.scroll[scroll] = 0;
        check_list(dialog, section + " at its top");
        // The section scrolls no further than its end.
        dialog.scroll[scroll] = 100000;
        check_list(dialog, section + " at its end");
        dialog.scroll[scroll] = 0;
    }
}

void every_section_names_its_controls_and_keeps_their_order() {
    const Locks game = settings::settings_locks(settings::GameState{true, false, false, false});
    for (const bool locked : {false, true}) {
        const Locks locks = locked ? game : Locks{};
        const std::string under = locked ? " under a game's locks" : "";
        for (int listed = 0; listed < 8; ++listed) {
            const bool touch = (listed & 1) != 0;
            const bool game_files = (listed & 2) != 0;
            const bool controller = (listed & 4) != 0;
            settings::Dialog dialog =
                engine_dialog_of(locks, settings::Page::controls, touch, game_files, controller);
            check_every_section(dialog, "engine " + std::to_string(listed) + under);
            // The Steam Input notice and a Steam Deck's rate add lines.
            dialog.steam_input = true;
            dialog.steam_deck_panel_hz = 90;
            check_every_section(dialog, "steam deck " + std::to_string(listed) + under);
        }
        settings::Dialog options;
        settings::open_mod_options_dialog(
            options, {}, {}, locks, "v0.8.0", settings::Page::mod_keys
        );
        check_every_section(options, "mod options" + under);
        settings::Dialog language;
        settings::open_language_text_dialog(language, {}, {}, locks, "v0.8.0");
        check_every_section(language, "language alone" + under);
    }
}

void developer_names_every_hack_and_parameter() {
    // Every area and every hack open, Developer Mode on: an area, a hack, a
    // parameter, a set's value and a list's item and length each have a name.
    settings::Dialog dialog = engine_dialog_of({}, settings::Page::developer, true, true, true);
    dialog.chosen.developer_mode = true;
    for (uint8_t& open : dialog.developer.areas_open)
        open = 1;
    for (uint8_t& open : dialog.developer.hacks_open)
        open = 1;
    check_list(dialog, "developer, every hack open");
    const kit::DisplayList list = geometry::dialog_list(dialog, nullptr);
    OA_CHECK(kit::control_named(list, "settings.hack-area.ai") != settings::no_control);
    OA_CHECK(kit::control_named(list, "settings.active-only") == settings::active_only_control);
    OA_CHECK(
        kit::control_named(list, "settings.restore-profile-values") ==
        settings::restore_profile_control
    );
    dialog.scroll[static_cast<std::size_t>(settings::Page::developer)] = 100000;
    check_list(dialog, "developer, every hack open, at its end");
}

void an_open_list_names_its_controls() {
    // An open drop-down's items are controls of their own while it is open,
    // each named by the word the preferences keep it as.
    settings::Dialog dialog = engine_dialog_of({}, settings::Page::language, true, true, true);
    static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::tab));
    static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::space));
    OA_CHECK(dialog.open_list == settings::first_row_control);
    check_list(dialog, "language, its list open");
    const kit::DisplayList open = geometry::dialog_list(dialog, nullptr);
    OA_CHECK(
        kit::control_named(open, "settings.language.system") == geometry::menu_item_control(0)
    );
    OA_CHECK(
        kit::hit(open, {open.controls.front().rect.x + 1, open.controls.front().rect.y + 1}) ==
        open.controls.front().id
    );
}

/// A level or a drop-down's setting and the key the preferences keep it under.
struct StoredChoice {
    Setting setting{};    ///< the setting
    std::string_view key; ///< its preferences key
};

/// Every strip's and drop-down's setting, with its key.
constexpr std::array<StoredChoice, 39> kStoredChoices{{
    {Setting::key_layout_for_mod, "open-annihilation.keys.layout.ridge"},
    {Setting::max_zoom_out, settings::key::max_zoom_out},
    {Setting::max_zoom_in, settings::key::max_zoom_in},
    {Setting::view_past_map_edge, settings::key::view_past_map_edge},
    {Setting::window_edge, settings::key::window_edge},
    {Setting::anti_aliasing, settings::key::anti_aliasing},
    {Setting::renderer, settings::key::renderer},
    {Setting::graphics_card, settings::key::graphics_card},
    {Setting::language, settings::key::language},
    {Setting::touch_drag, settings::key::touch_drag},
    {Setting::touch_latches, settings::key::touch_latches},
    {Setting::touch_control_size, settings::key::touch_control_size},
    {Setting::pad_scheme, settings::key::pad_scheme},
    {Setting::pad_right_trackpad, settings::key::pad_right_trackpad},
    {Setting::pad_acceleration, settings::key::pad_acceleration},
    {Setting::pad_right_stick, settings::key::pad_right_stick},
    {Setting::pad_gyro, settings::key::pad_gyro},
    {Setting::pad_haptics, settings::key::pad_haptics},
    {Setting::pad_prompts, settings::key::pad_prompts},
    {Setting::menu_scaling, settings::key::menu_scaling},
    {Setting::explosion_flash, settings::key::explosion_flash},
    {Setting::fog_of_war, settings::key::fog_of_war},
    {Setting::zoomed_out_units, settings::key::zoomed_out_units},
    {Setting::zoomed_out_after, settings::key::zoomed_out_after},
    {Setting::window_frame, settings::key::window_frame},
    {Setting::interface_size, settings::key::interface_size},
    {Setting::order_wheel, settings::key::order_wheel},
    {Setting::window_size, settings::key::window_size},
    {Setting::group_keys_centre, settings::key::group_keys_centre},
    {Setting::double_click_selects, settings::key::double_click_selects},
    {Setting::focus_lost, settings::key::focus_lost},
    {Setting::look, settings::key::look},
    {Setting::update_channel, settings::key::update_channel},
    {Setting::keep_replays, settings::key::replays_keep},
    {Setting::colour_vision, settings::key::colour_vision},
    {Setting::screen_reader, settings::key::screen_reader},
    {Setting::speak_chat, settings::key::speak_chat},
    {Setting::frame_graph, settings::key::frame_graph},
    {Setting::cursor_size, settings::key::cursor_size},
}};

void every_row_and_choice_has_an_id_of_one_word() {
    // Each section's rows are named by words, none twice in a section.
    for (std::size_t index = 0; index < settings::page_count; ++index) {
        std::set<std::string_view> seen;
        for (const Setting setting : settings::page_settings(static_cast<settings::Page>(index))) {
            const std::string_view id = geometry::setting_name(setting);
            OA_CHECK(kit::row_word(id) && id == geometry::row_spec(setting).id);
            OA_CHECK(seen.insert(id).second);
        }
    }
    // Every item of a drop-down and every level of a strip has an id, a word
    // none other of its row has: the word the preferences keep it as.
    const settings::Dialog dialog = engine_dialog();
    std::size_t rows = 0;
    for (std::size_t index = 0; index < kExpected.size(); ++index) {
        const auto setting = static_cast<Setting>(index);
        const auto& spec = geometry::row_spec(setting);
        if (spec.kind != RowKind::choice && spec.kind != RowKind::levels)
            continue;
        ++rows;
        const StoredChoice* stored = nullptr;
        for (const StoredChoice& choice : kStoredChoices)
            if (choice.setting == setting)
                stored = &choice;
        OA_CHECK(stored != nullptr);
        // Key layout with a mod is stored under the mod's id, and only while
        // one is played. Same as the game is first; layouts made for it follow.
        if (setting == Setting::key_layout_for_mod) {
            settings::Dialog mod = dialog;
            mod.played_mod = "Ridge";
            mod.played_mod_id = "ridge";
            mod.key_layouts.push_back({"plain-keys", "Plain keys", false});
            mod.key_layouts.push_back({"ridge-keys", "Ridge keys", true});
            const geometry::SettingsModel mod_model = geometry::reading(mod.chosen, mod);
            std::vector<std::string> order;
            std::vector<std::string> captions;
            for (int32_t at = 0; at < kit::row_count(spec, mod_model); ++at) {
                const std::string id = kit::row_choice_id(spec, mod_model, at);
                OA_CHECK(kit::row_word(id));
                order.push_back(id);
                captions.push_back(kit::row_caption(spec, mod_model, at));
            }
            OA_CHECK(order == (std::vector<std::string>{"same", "ridge-keys", "plain-keys"}));
            OA_CHECK(captions[0] == "Same as the game");
            OA_CHECK(captions[1] == "Ridge keys · made for Ridge");
            OA_CHECK(captions[2] == "Plain keys");
            settings::EngineSettings chosen = mod.chosen;
            geometry::SettingsModel choosing{&chosen, &mod};
            kit::set_row_index(spec, choosing, 1);
            settings::EngineSettings opened = chosen;
            geometry::SettingsModel opening{&opened, &mod};
            kit::set_row_index(spec, opening, 0);
            oa::platform::preferences::Values values;
            settings::write_settings(values, opened, chosen, mod.defaults, false, "ridge");
            const auto written = values.find(std::string(stored->key));
            OA_CHECK(written != values.end() && written->second == "ridge-keys");
            continue;
        }
        std::set<std::string> ids;
        const geometry::SettingsModel model = model_of(dialog);
        for (int32_t at = 0; at < kit::row_count(spec, model); ++at) {
            const std::string id = kit::row_choice_id(spec, model, at);
            OA_CHECK(kit::row_word(id) && geometry::choice_word(spec, model, at) == id);
            OA_CHECK(ids.insert(id).second);
            // What the preferences keep once the row is set there, in name form.
            settings::EngineSettings chosen = dialog.chosen;
            geometry::SettingsModel choosing{&chosen, &dialog};
            kit::set_row_index(spec, choosing, at);
            if (kit::row_index(spec, geometry::reading(chosen, dialog)) != at)
                continue; // a level not offered, which no preference keeps
            settings::EngineSettings opened = chosen;
            geometry::SettingsModel opening{&opened, &dialog};
            kit::set_row_index(spec, opening, at == 0 ? 1 : 0);
            oa::platform::preferences::Values values;
            settings::write_settings(values, opened, chosen, dialog.defaults, false);
            const auto written = values.find(std::string(stored != nullptr ? stored->key : ""));
            OA_CHECK(written != values.end());
            if (written != values.end())
                OA_CHECK(geometry::word_form(written->second, false) == id);
        }
    }
    OA_CHECK(rows == kStoredChoices.size());
    // A few, written out.
    const geometry::SettingsModel model = model_of(dialog);
    const auto ids_of = [&model](Setting setting) {
        std::vector<std::string> ids;
        const auto& spec = geometry::row_spec(setting);
        for (int32_t at = 0; at < kit::row_count(spec, model); ++at)
            ids.push_back(kit::row_choice_id(spec, model, at));
        return ids;
    };
    OA_CHECK(
        ids_of(Setting::max_zoom_out) ==
        (std::vector<std::string>{"automatic", "whole-map", "1-32", "1-16", "1-8", "1-4", "1-2"})
    );
    OA_CHECK(
        ids_of(Setting::menu_scaling) ==
        (std::vector<std::string>{"sharp", "whole-steps", "unfiltered"})
    );
    OA_CHECK(
        ids_of(Setting::anti_aliasing) == (std::vector<std::string>{"1", "2", "4", "8", "16"})
    );
    OA_CHECK(
        ids_of(Setting::zoomed_out_units) == (std::vector<std::string>{"rendered", "dots", "icons"})
    );
    OA_CHECK(
        ids_of(Setting::zoomed_out_after) ==
        (std::vector<std::string>{
            "unit-size", "2", "1", "1-2", "1-3", "1-4", "1-6", "1-8", "1-12", "1-16"
        })
    );
    OA_CHECK(ids_of(Setting::fog_of_war) == (std::vector<std::string>{"classic", "smooth"}));
    OA_CHECK(ids_of(Setting::update_channel) == (std::vector<std::string>{"stable", "testing"}));
    OA_CHECK(ids_of(Setting::frame_graph) == (std::vector<std::string>{"2", "5", "10", "30"}));
    OA_CHECK(
        ids_of(Setting::keep_replays) ==
        (std::vector<std::string>{"30-days", "90-days", "1-year", "forever"})
    );
    OA_CHECK(
        ids_of(Setting::interface_size) ==
        (std::vector<std::string>{"automatic", "100", "200", "300", "400"})
    );
    OA_CHECK(
        ids_of(Setting::cursor_size) ==
        (std::vector<std::string>{"100", "150", "200", "300", "400"})
    );
    OA_CHECK(!ids_of(Setting::language).empty() && ids_of(Setting::language)[0] == "system");
    // A tag's capitals and a value's slash become name form.
    OA_CHECK(geometry::word_form("zh-Hans", false) == "zh-hans");
    OA_CHECK(geometry::word_form("1/32", false) == "1-32");
    OA_CHECK(geometry::word_form("ai.no-cheat", true) == "ai.no-cheat");
    OA_CHECK(geometry::word_form("ai.no-cheat", false) == "ai-no-cheat");
}

/// Returns a dialog's Tab order as its display list has it.
///
/// @param dialog the dialog
/// @return the controls Tab moves through, in order
std::vector<int32_t> tab_order(const settings::Dialog& dialog) {
    return geometry::dialog_list(dialog, nullptr).tab_order;
}

/// Returns the section list as one stop, then a section's own controls, then
/// Restore defaults, Cancel, OK and the title bar's close mark: the Tab order
/// the dialog declares. The entries are the list's parts, not stops.
///
/// @param rows the section's own controls, in order
/// @return the whole order
std::vector<int32_t> with_footer_and_list(std::vector<int32_t> rows) {
    std::vector<int32_t> order;
    order.reserve(rows.size() + 5);
    order.push_back(settings::section_list_control);
    order.insert(order.end(), rows.begin(), rows.end());
    for (const int32_t control :
         {settings::restore_control,
          settings::cancel_control,
          settings::ok_control,
          settings::close_x_control})
        order.push_back(control);
    return order;
}

void tab_follows_the_dialogs_focus_order() {
    // Controls: the section list, then the key layout card's Edit keys… and
    // its rows, then the footer and the close mark. The card shows Change
    // layout… only where the Library opens over the dialog.
    const settings::Dialog controls =
        engine_dialog_of({}, settings::Page::controls, true, true, true);
    OA_CHECK(
        tab_order(controls) ==
        with_footer_and_list({20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 33, 34})
    );
    settings::Dialog linked = controls;
    linked.library_link = true;
    OA_CHECK(
        tab_order(linked) == with_footer_and_list(
                                 {settings::change_layout_control,
                                  20,
                                  21,
                                  22,
                                  23,
                                  24,
                                  25,
                                  26,
                                  27,
                                  28,
                                  29,
                                  30,
                                  31,
                                  33,
                                  34}
                             )
    );
    // Accessibility: the section list, then every row, Bounce keys included,
    // then the footer and the close mark. A row below the fold stays in the
    // order, and Tab scrolls it into view. Overlay places' ARRANGE… joins it
    // while Move overlays is on. The practice pad's Turn every helper off
    // follows the rows while a helper is on.
    settings::Dialog accessibility = controls;
    accessibility.page = settings::Page::accessibility;
    // Colour vision and Shape cues, then Screen reader through Always show
    // focus. The preview row takes a number and no Tab stop. Overlay places
    // stays out until Move overlays is on.
    OA_CHECK(tab_order(accessibility) == with_footer_and_list({20, 21, 23, 24, 25, 26, 27,
                                                               28, 29, 30, 31, 32, 33, 34,
                                                               35, 36, 37, 38, 39, 40, 41}));
    accessibility.chosen.move_overlays = true;
    OA_CHECK(tab_order(accessibility) == with_footer_and_list({20, 21, 23, 24, 25, 26, 27, 28,
                                                               29, 30, 31, 32, 33, 34, 35, 36,
                                                               37, 38, 39, 40, 41, 42}));
    accessibility.chosen.move_overlays = false;
    accessibility.chosen.sticky_modifiers = true;
    OA_CHECK(
        tab_order(accessibility) ==
        with_footer_and_list(
            {20, 21, 23, 24, 25, 26, 27, 28, 29, 30, 31,
             32, 33, 34, 35, 36, 37, 38, 39, 40, 41, settings::helpers_off_control}
        )
    );
    // Graphics: the section list, then the rows. The five headings take no
    // stop, and with Software 3D camera, Unlocked camera and the water's
    // sliders stay locked.
    settings::Dialog graphics = controls;
    graphics.page = settings::Page::graphics;
    OA_CHECK(
        tab_order(graphics) ==
        with_footer_and_list(
            {20, 21, 22, 24, 25, 26, 27, 28, 33, 34, 35, 36, 38, 39, 40, 41, 42, 43}
        )
    );
    // Developer with its first area open: the section list, then its rows,
    // Performance graph's strip, UI kit gallery's SHOW and Update channel
    // last of them, its list's headers, Show active only and Restore profile
    // values, then the footer and the close mark.
    settings::Dialog developer = controls;
    developer.page = settings::Page::developer;
    developer.chosen.developer_mode = true;
    developer.developer.areas_open[0] = 1;
    OA_CHECK(tab_order(developer) == with_footer_and_list({20, 21, 22, 23, 24, 27, 28, 29, 30, 31,
                                                           32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
                                                           42, 43, 44, 45, 46, 47, 48, 49, 50, 51,
                                                           52, 53, 54, 55, 56, 57, 25, 26}));
}

void updates_names_its_ways() {
    geometry::Row check_row;
    check_row.updates = 1;
    OA_CHECK(settings::updates::choice_count(check_row) == 3);
    OA_CHECK(settings::updates::choice_id(check_row, 0) == "automatically");
    OA_CHECK(settings::updates::choice_id(check_row, 1) == "when-asked");
    OA_CHECK(settings::updates::choice_id(check_row, 2) == "never");
    OA_CHECK(settings::updates::choice_caption(check_row, 0) == "Automatically");
    OA_CHECK(settings::updates::choice_caption(check_row, 1) == "Only when I ask");
    OA_CHECK(settings::updates::choice_caption(check_row, 2) == "Never");
    OA_CHECK(settings::updates::choice_word(check_row) == "update-check");
    // Install updates: Ask each time or When I quit, stored as the update
    // centre reads them.
    geometry::Row install_row;
    install_row.updates = 4;
    OA_CHECK(settings::updates::is_choice(install_row));
    OA_CHECK(settings::updates::choice_count(install_row) == 2);
    OA_CHECK(settings::updates::choice_id(install_row, 0) == "ask");
    OA_CHECK(settings::updates::choice_id(install_row, 1) == "when-i-quit");
    OA_CHECK(settings::updates::choice_caption(install_row, 0) == "Ask each time");
    OA_CHECK(settings::updates::choice_caption(install_row, 1) == "When I quit");
    OA_CHECK(settings::updates::choice_word(install_row) == "update-install");
    {
        settings::EngineSettings before;
        settings::EngineSettings after;
        after.update_install = settings::UpdateInstall::when_i_quit;
        oa::platform::preferences::Values stored;
        settings::write_settings(stored, before, after, before, false);
        const auto install = stored.find(std::string(settings::key::update_install));
        OA_CHECK(install != stored.end() && install->second == "when-i-quit");
        OA_CHECK(
            settings::read_settings(stored, settings::Inputs{}, false).update_install ==
            settings::UpdateInstall::when_i_quit
        );
        stored[std::string(settings::key::update_install)] = "sometimes";
        OA_CHECK(
            settings::read_settings(stored, settings::Inputs{}, false).update_install ==
            settings::UpdateInstall::ask
        );
    }

    settings::EngineSettings opened;
    settings::EngineSettings chosen;
    chosen.update_check = settings::UpdateCheck::never;
    oa::platform::preferences::Values values;
    settings::write_settings(values, opened, chosen, opened, false);
    const auto written = values.find(std::string(settings::key::update_check));
    OA_CHECK(written != values.end() && written->second == "never");
    const settings::EngineSettings read =
        settings::read_settings(values, settings::Inputs{}, false);
    OA_CHECK(read.update_check == settings::UpdateCheck::never);

    settings::Dialog dialog = engine_dialog();
    dialog.page = settings::Page::updates;
    dialog.updates.version_line = "Open Annihilation 0.8.6";
    dialog.updates.status = "Not checked yet";
    dialog.updates.can_check = true;
    dialog.updates.mode = static_cast<int32_t>(settings::UpdateCheck::automatically);
    const kit::DisplayList list = geometry::dialog_list(dialog, nullptr);
    OA_CHECK(kit::control_named(list, "settings.update-status.check-now") != settings::no_control);
    OA_CHECK(kit::control_named(list, "settings.update-check") != settings::no_control);

    // The open list's items are controls, named as the preference stores them.
    // A click reaches the item where it is drawn.
    dialog.focused = settings::first_row_control + 1;
    dialog.focus_shown = true;
    OA_CHECK(
        settings::dialog_key(dialog, settings::DialogKey::space) == settings::DialogAction::redraw
    );
    OA_CHECK(dialog.open_list == settings::first_row_control + 1);
    const kit::DisplayList open = geometry::dialog_list(dialog, nullptr);
    OA_CHECK(
        kit::control_named(open, "settings.update-check.automatically") ==
        geometry::menu_item_control(0)
    );
    OA_CHECK(
        kit::control_named(open, "settings.update-check.when-asked") ==
        geometry::menu_item_control(1)
    );
    OA_CHECK(
        kit::control_named(open, "settings.update-check.never") == geometry::menu_item_control(2)
    );
    const kit::Control* asked = nullptr;
    for (const kit::Control& control : open.controls) {
        if (control.id != geometry::menu_item_control(1))
            continue;
        asked = &control;
        break;
    }
    OA_CHECK(asked != nullptr);
    OA_CHECK(
        kit::hit(open, {asked->rect.x + asked->rect.width / 2, asked->rect.y + 1}) == asked->id
    );
}

/// Accessibility's sliders name both ends, and 0 is Off or System.
void accessibility_captions_name_both_ends() {
    const settings::Dialog dialog = engine_dialog();
    const geometry::SettingsModel model = model_of(dialog);
    const auto caption = [&model](Setting setting, int32_t stop) {
        return kit::row_caption(geometry::row_spec(setting), model, stop);
    };
    const auto last = [&model](Setting setting) {
        return kit::row_count(geometry::row_spec(setting), model) - 1;
    };
    OA_CHECK(caption(Setting::long_press, 0) == "200 ms");
    OA_CHECK(caption(Setting::long_press, 6) == "500 ms");
    OA_CHECK(caption(Setting::long_press, last(Setting::long_press)) == "1000 ms");
    OA_CHECK(caption(Setting::slow_keys, 0) == "Off");
    OA_CHECK(caption(Setting::slow_keys, last(Setting::slow_keys)) == "1000 ms");
    OA_CHECK(caption(Setting::bounce_keys, 0) == "Off");
    OA_CHECK(caption(Setting::bounce_keys, last(Setting::bounce_keys)) == "1000 ms");
    OA_CHECK(caption(Setting::double_press, 0) == "System");
    OA_CHECK(caption(Setting::double_press, 1) == "200 ms");
    OA_CHECK(caption(Setting::double_press, last(Setting::double_press)) == "1000 ms");
    OA_CHECK(caption(Setting::repeat_delay, 0) == "System");
    OA_CHECK(caption(Setting::repeat_delay, 1) == "150 ms");
    OA_CHECK(caption(Setting::repeat_delay, last(Setting::repeat_delay)) == "1000 ms");
    OA_CHECK(caption(Setting::repeat_rate, 0) == "System");
    OA_CHECK(caption(Setting::repeat_rate, 1) == "2 a second");
    OA_CHECK(caption(Setting::repeat_rate, last(Setting::repeat_rate)) == "30 a second");
    OA_CHECK(caption(Setting::drag_threshold, 0) == "32 px");
    OA_CHECK(caption(Setting::drag_threshold, last(Setting::drag_threshold)) == "96 px");
    OA_CHECK(caption(Setting::order_wheel, 0) == "Off");
    OA_CHECK(caption(Setting::order_wheel, 1) == "Hold right");
    OA_CHECK(caption(Setting::order_wheel, 2) == "Hold middle");
    OA_CHECK(caption(Setting::colour_vision, 0) == "Off");
    OA_CHECK(caption(Setting::colour_vision, 1) == "Protanopia");
    OA_CHECK(caption(Setting::colour_vision, 2) == "Deuteranopia");
    OA_CHECK(caption(Setting::colour_vision, 3) == "Tritanopia");
    OA_CHECK(caption(Setting::colour_vision, 4) == "Achromatopsia");
    OA_CHECK(caption(Setting::screen_reader, 0) == "Automatic");
    OA_CHECK(caption(Setting::screen_reader, 1) == "On");
    OA_CHECK(caption(Setting::screen_reader, 2) == "Off");
    OA_CHECK(caption(Setting::speak_chat, 0) == "Off");
    OA_CHECK(caption(Setting::speak_chat, 1) == "Pages only");
    OA_CHECK(caption(Setting::speak_chat, 2) == "All");
    const kit::RowView latch = kit::view_of(geometry::row_spec(Setting::latching), model, {});
    OA_CHECK(latch.value == "0 of 7");
    OA_CHECK(latch.buttons.size() == 1 && latch.buttons[0] == "Choose…");
}

/// Offers unit size first, then fixed thresholds with their complete hints.
void enlarged_zoom_threshold_choices_keep_their_captions_and_hints() {
    auto dialog = engine_dialog();
    constexpr std::array<std::string_view, 10> captions = {
        "Unit size", "2x", "1x", "1/2", "1/3", "1/4", "1/6", "1/8", "1/12", "1/16"
    };
    OA_CHECK(geometry::choice_count(dialog, Setting::zoomed_out_after) == captions.size());
    for (std::size_t index = 0; index < captions.size(); ++index)
        OA_CHECK(
            geometry::choice_text(dialog, Setting::zoomed_out_after, index) == captions[index]
        );
    dialog.chosen.zoomed_out_after = settings::ZoomedOutAfter::unit_size;
    OA_CHECK(
        geometry::hint_line(Setting::zoomed_out_after, dialog.chosen, {}, 0) ==
        "Models while the average unit is at least 20% larger than a dot. Dots farther out."
    );
    OA_CHECK(geometry::hint_line(Setting::zoomed_out_after, dialog.chosen, {}, 1).empty());
    dialog.chosen.zoomed_out_after = settings::ZoomedOutAfter::normal_size;
    OA_CHECK(
        geometry::hint_line(Setting::zoomed_out_after, dialog.chosen, {}, 0) ==
        "Dots farther out than normal size. Closer in, units are drawn as models."
    );
    OA_CHECK(geometry::hint_line(Setting::zoomed_out_after, dialog.chosen, {}, 1).empty());
    dialog.chosen.zoomed_out_after = settings::ZoomedOutAfter::twice_normal_size;
    OA_CHECK(
        geometry::hint_line(Setting::zoomed_out_after, dialog.chosen, {}, 0) ==
        "Dots farther out than twice normal size. Closer in, units are drawn as models."
    );
    OA_CHECK(geometry::hint_line(Setting::zoomed_out_after, dialog.chosen, {}, 1).empty());
}

void enhanced_mode_changes_only_the_new_game_rules_choice() {
    settings::Dialog dialog;
    settings::open_dialog(dialog, {}, {}, {}, "v0.9.0", settings::Page::common_tweaks);
    for (int row = 0; row < 4; ++row)
        static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::tab));
    OA_CHECK(dialog.focused == settings::first_row_control + 3);
    const settings::EngineSettings before = dialog.chosen;
    OA_CHECK(
        settings::dialog_key(dialog, settings::DialogKey::space) == settings::DialogAction::changed
    );
    auto expected = before;
    expected.enhanced_mode = true;
    OA_CHECK(dialog.chosen == expected);
    OA_CHECK(
        settings::dialog_key(dialog, settings::DialogKey::space) == settings::DialogAction::changed
    );
    OA_CHECK(dialog.chosen == before);
    dialog.locks = settings::settings_locks(settings::GameState{true});
    static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::space));
    OA_CHECK(dialog.chosen == before);
}

void a_loaded_match_shows_its_mode_without_writing_the_preference() {
    for (const bool enabled : {false, true}) {
        for (const Lock lock : {Lock::in_game, Lock::set_by_host}) {
            settings::EngineSettings current{};
            current.enhanced_mode = !enabled;
            Locks locks{};
            locks.enhanced_mode = lock;
            settings::Dialog dialog;
            settings::open_dialog(
                dialog, current, {}, locks, "v0.9.0", settings::Page::common_tweaks
            );
            dialog.match_enhanced_mode = enabled;
            OA_CHECK(
                kit::row_on(geometry::row_spec(Setting::enhanced_mode), model_of(dialog)) == enabled
            );
            OA_CHECK(row_values(dialog, Setting::unit_limit) == (enabled ? 200 : 30));
            OA_CHECK(dialog.opened == current && dialog.chosen == current);
            oa::platform::preferences::Values values;
            settings::write_settings(values, dialog.opened, dialog.chosen, dialog.defaults, false);
            OA_CHECK(values.empty());
            dialog.locks = {};
            OA_CHECK(
                kit::row_on(geometry::row_spec(Setting::enhanced_mode), model_of(dialog)) ==
                current.enhanced_mode
            );
            settings::open_dialog(dialog, current, {}, {}, "v0.9.0", settings::Page::common_tweaks);
            OA_CHECK(!dialog.match_enhanced_mode.has_value());
        }
    }
}

void enhanced_mode_offers_ten_thousand_units_without_developer_mode() {
    for (const uint16_t classic_limit : {uint16_t{1500}, uint16_t{5000}, uint16_t{6553}}) {
        settings::Dialog dialog;
        settings::open_dialog(
            dialog, {}, {}, {}, "v0.9.0", settings::Page::common_tweaks, {}, classic_limit
        );
        geometry::SettingsModel model{&dialog.chosen, &dialog};
        const auto& mode = geometry::row_spec(Setting::enhanced_mode);
        const auto& units = geometry::row_spec(Setting::unit_limit);
        const int32_t classic_stops = kit::row_count(units, model);
        OA_CHECK(!dialog.chosen.developer_mode);
        kit::set_row_on(mode, model, true);
        OA_CHECK(dialog.chosen.enhanced_mode);
        OA_CHECK(kit::row_count(units, model) == 200);
        kit::set_row_index(units, model, 199);
        OA_CHECK(dialog.chosen.unit_limit == 10'000);
        OA_CHECK(!dialog.chosen.developer_mode);
        kit::set_row_on(mode, model, false);
        OA_CHECK(!dialog.chosen.enhanced_mode);
        OA_CHECK(dialog.chosen.unit_limit == classic_limit);
        OA_CHECK(kit::row_count(units, model) == classic_stops);
        kit::set_row_index(units, model, 199);
        OA_CHECK(dialog.chosen.unit_limit <= classic_limit);
    }
}

// The skirmish setup's switch chooses Enhanced Mode through
// choose_enhanced_mode, and shows a lock in lock_words: both as the row does.
void the_setups_switch_chooses_and_locks_as_the_row_does() {
    for (const uint16_t classic_limit : {uint16_t{1500}, uint16_t{5000}, uint16_t{6553}}) {
        for (const uint16_t limit : {uint16_t{250}, classic_limit, uint16_t{10'000}}) {
            for (const bool on : {false, true}) {
                settings::EngineSettings current{};
                current.enhanced_mode = !on;
                current.unit_limit = limit;
                settings::Dialog dialog;
                settings::open_dialog(
                    dialog,
                    current,
                    {},
                    {},
                    "v0.9.0",
                    settings::Page::common_tweaks,
                    {},
                    classic_limit
                );
                settings::EngineSettings chosen = dialog.chosen;
                const uint16_t before = chosen.unit_limit;
                geometry::SettingsModel model{&dialog.chosen, &dialog};
                kit::set_row_on(geometry::row_spec(Setting::enhanced_mode), model, on);
                settings::choose_enhanced_mode(chosen, on, classic_limit);
                OA_CHECK(chosen == dialog.chosen);
                OA_CHECK(chosen.enhanced_mode == on);
                OA_CHECK(chosen.unit_limit == (on ? before : std::min(before, classic_limit)));
            }
        }
    }
    for (const Lock lock :
         {Lock::none, Lock::in_game, Lock::set_by_host, Lock::command_line, Lock::set_by_mod}) {
        OA_CHECK(settings::lock_words(lock) == geometry::lock_text(lock));
        OA_CHECK(settings::lock_words(lock).empty() == (lock == Lock::none));
    }
    OA_CHECK(settings::lock_words(Lock::command_line) == "Set on the command line");
}

// Graphics card's hint says when it applies; names the cards the host found
// where there are two or more; and, as a notice, names the card the window is
// drawn on where the host says it is not the one asked for.
void the_graphics_card_row_names_the_card_the_window_is_drawn_on() {
    settings::Dialog dialog = engine_dialog();
    const auto row = [&] {
        return kit::view_of(geometry::row_spec(Setting::graphics_card), model_of(dialog), {});
    };
    kit::RowView view = row();
    OA_CHECK(view.hints.size() == 1 && view.hints[0] == "Applies from the next start.");
    OA_CHECK(std::none_of(view.notices.begin(), view.notices.end(), [](bool notice) {
        return notice;
    }));
    // One card locks the row and lists nothing; a window card is no notice
    // without a second card to be drawn on.
    OA_CHECK(
        settings::set_graphics_cards(dialog, settings::GraphicsCards{{"Radeon"}, {}}) ==
        settings::DialogAction::redraw
    );
    OA_CHECK(row().hints.size() == 1);
    OA_CHECK(
        settings::set_graphics_cards(dialog, settings::GraphicsCards{{"Radeon", "GeForce"}, {}}) ==
        settings::DialogAction::redraw
    );
    view = row();
    OA_CHECK(view.hints.size() == 2 && view.hints[1] == "Graphics cards here: Radeon, GeForce");
    OA_CHECK(!view.notices[1]);
    // The host's word that the window is on the card it did not ask for.
    OA_CHECK(
        settings::set_graphics_cards(
            dialog, settings::GraphicsCards{{"Radeon", "GeForce"}, "Radeon"}
        ) == settings::DialogAction::redraw
    );
    view = row();
    OA_CHECK(view.hints.size() == 3);
    OA_CHECK(view.hints[2] == "The window is drawn on Radeon, not the card asked for.");
    OA_CHECK(!view.notices[0] && !view.notices[1] && view.notices[2]);
    // The same list and note change nothing; clearing the note takes the line away.
    OA_CHECK(
        settings::set_graphics_cards(
            dialog, settings::GraphicsCards{{"Radeon", "GeForce"}, "Radeon"}
        ) == settings::DialogAction::none
    );
    OA_CHECK(
        settings::set_graphics_cards(dialog, settings::GraphicsCards{{"Radeon", "GeForce"}, {}}) ==
        settings::DialogAction::redraw
    );
    OA_CHECK(row().hints.size() == 2);
}

} // namespace

/// Returns Graphics opened over settings, with the host's packs listed.
///
/// @param packs the packs installed for the game in play
/// @param current the settings in effect
/// @param locks what cannot be changed now
/// @return the dialog
settings::Dialog graphics_with_packs(
    std::vector<settings::GraphicsPackRow> packs,
    const settings::EngineSettings& current = {},
    const Locks& locks = {}
) {
    settings::Dialog dialog;
    settings::open_dialog(dialog, current, {}, locks, "v0.8.0", settings::Page::graphics);
    dialog.graphics_packs = std::move(packs);
    return dialog;
}

/// Returns the settings Graphics shows in a dialog, top to bottom.
std::vector<Setting> graphics_rows(const settings::Dialog& dialog) {
    return geometry::section_settings(
        settings::Page::graphics, nullptr, geometry::row_context(dialog)
    );
}

/// Tells whether any part the dialog draws shows a text, at every offset
/// its open section scrolls to.
bool shows_anywhere(settings::Dialog dialog, std::string_view text) {
    static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::home));
    for (int32_t page = 0; page < 64; ++page) {
        for (const settings::LayoutPart& part : settings::dialog_layout(dialog))
            if (part.text == text)
                return true;
        const int32_t before = dialog.scroll[static_cast<std::size_t>(settings::Page::graphics)];
        static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::page_down));
        if (dialog.scroll[static_cast<std::size_t>(settings::Page::graphics)] == before)
            break;
    }
    return false;
}

/// Presses Space on a row of the open section.
settings::DialogAction space_on(settings::Dialog& dialog, std::size_t row) {
    dialog.focused = settings::first_row_control + static_cast<int32_t>(row);
    dialog.focus_shown = true;
    return settings::dialog_key(dialog, settings::DialogKey::space);
}

/// With no pack for the game in play Graphics ends at its own rows and
/// shows no heading; with packs it lists the heading and a switch for each,
/// named by the pack and its version, On until the player turns it off.
void graphics_lists_a_switch_for_each_installed_pack() {
    const std::size_t own = settings::page_settings(settings::Page::graphics).size();
    OA_CHECK(own == 29);

    // No pack, as when the only pack installed is for the other game: the
    // host lists none.
    const settings::Dialog none = graphics_with_packs({});
    OA_CHECK(graphics_rows(none).size() == own);
    OA_CHECK(graphics_rows(none).back() == Setting::naval_reflections);
    OA_CHECK(!shows_anywhere(none, "GRAPHICS PACKS"));
    OA_CHECK(shows_anywhere(none, "WATER"));

    settings::Dialog dialog = graphics_with_packs({
        {"units", "Better units", "1.2.3"},
        {"plain", "", ""},
    });
    const auto rows = graphics_rows(dialog);
    OA_CHECK(rows.size() == own + 3);
    if (rows.size() != own + 3)
        return;
    OA_CHECK(rows[own - 1] == Setting::naval_reflections);
    OA_CHECK(rows[own] == Setting::graphics_packs_heading);
    OA_CHECK(rows[own + 1] == Setting::graphics_pack_1);
    OA_CHECK(rows[own + 2] == Setting::graphics_pack_2);
    OA_CHECK(shows_anywhere(dialog, "GRAPHICS PACKS"));
    OA_CHECK(shows_anywhere(dialog, "Better units"));
    OA_CHECK(shows_anywhere(dialog, "Version 1.2.3"));
    // A pack with no name is named by its id, and one with no version has
    // no line under it.
    OA_CHECK(shows_anywhere(dialog, "plain"));
    const kit::RowView first =
        kit::view_of(geometry::row_spec(Setting::graphics_pack_1), model_of(dialog), {});
    OA_CHECK(first.kind == RowKind::toggle && first.on && first.label == "Better units");
    OA_CHECK(first.hints == std::vector<std::string>{"Version 1.2.3"});
    const kit::RowView second =
        kit::view_of(geometry::row_spec(Setting::graphics_pack_2), model_of(dialog), {});
    OA_CHECK(second.on && second.label == "plain" && second.hints.empty());

    // Every control of the page with the packs is named once, the switches
    // by their rows.
    check_list(dialog, "Graphics with two packs");
    static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::end));
    check_list(dialog, "Graphics with two packs, at its end");
    const kit::DisplayList list = geometry::dialog_list(dialog, nullptr);
    const kit::Control* pack_switch =
        kit::control_of(list, settings::first_row_control + static_cast<int32_t>(own + 1));
    OA_CHECK(pack_switch != nullptr && pack_switch->name == "settings.graphics-pack-1");

    // Space turns the first pack off, and only it.
    OA_CHECK(settings::changed_settings_count(dialog) == 0);
    OA_CHECK(space_on(dialog, own + 1) == settings::DialogAction::changed);
    OA_CHECK(!settings::graphics_pack_on(dialog.chosen, "units"));
    OA_CHECK(settings::graphics_pack_on(dialog.chosen, "plain"));
    OA_CHECK(dialog.chosen.graphics_packs_off == std::vector<std::string>{"units"});
    OA_CHECK(settings::changed_settings_count(dialog) == 1);
    OA_CHECK(!kit::view_of(geometry::row_spec(Setting::graphics_pack_1), model_of(dialog), {}).on);
    // OK stores 0 under the pack's key, and nothing for the pack left on.
    oa::platform::preferences::Values values;
    settings::write_settings(
        values, dialog.opened, dialog.chosen, dialog.defaults, dialog.restored
    );
    OA_CHECK(values.size() == 1 && values["open-annihilation.graphics-pack.units"] == "0");
    // The heading takes no press.
    OA_CHECK(space_on(dialog, own) != settings::DialogAction::changed);
    OA_CHECK(dialog.chosen.graphics_packs_off == std::vector<std::string>{"units"});

    // A press on the switch where it is drawn turns the pack on again.
    static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::end));
    const geometry::Row row = geometry::open_rows(dialog).rows.rows[own + 1];
    OA_CHECK(row.setting == Setting::graphics_pack_1 && row.lock == Lock::none);
    const int32_t x = row.control_area.x + row.control_area.width - 3;
    const int32_t y = row.control_area.y + row.control_area.height / 2;
    static_cast<void>(settings::dialog_pointer_move(dialog, x, y));
    static_cast<void>(settings::dialog_pointer_down(dialog, x, y));
    OA_CHECK(settings::dialog_pointer_up(dialog, x, y) == settings::DialogAction::changed);
    OA_CHECK(dialog.chosen.graphics_packs_off.empty());
    OA_CHECK(settings::changed_settings_count(dialog) == 0);

    // Cancel leaves the packs as the dialog opened with them.
    OA_CHECK(space_on(dialog, own + 2) == settings::DialogAction::changed);
    OA_CHECK(dialog.chosen.graphics_packs_off == std::vector<std::string>{"plain"});
    OA_CHECK(
        settings::dialog_key(dialog, settings::DialogKey::escape) ==
        settings::DialogAction::cancelled
    );
    OA_CHECK(dialog.chosen.graphics_packs_off.empty());
}

/// The switches work whatever draws the battle, and during one: no renderer
/// and no game in progress locks them.
void pack_switches_work_in_every_renderer() {
    const std::size_t own = settings::page_settings(settings::Page::graphics).size();
    const Locks in_game = settings::settings_locks(settings::GameState{true, false, false, false});
    for (const settings::Renderer renderer :
         {settings::Renderer::software,
          settings::Renderer::hardware_2d,
          settings::Renderer::full_3d}) {
        for (const Locks& locks : {Locks{}, in_game}) {
            settings::EngineSettings current{};
            current.set_renderer(renderer);
            settings::Dialog dialog =
                graphics_with_packs({{"units", "Better units", "1.2.3"}}, current, locks);
            OA_CHECK(dialog.chosen.renderer == renderer);
            const auto rows = graphics_rows(dialog);
            OA_CHECK(rows.size() == own + 2 && rows.back() == Setting::graphics_pack_1);
            static_cast<void>(settings::dialog_key(dialog, settings::DialogKey::end));
            const geometry::Rows placed = geometry::open_rows(dialog).rows;
            OA_CHECK(placed.rows.size() == own + 2);
            if (placed.rows.size() != own + 2)
                continue;
            OA_CHECK(placed.rows[own].setting == Setting::graphics_packs_heading);
            OA_CHECK(placed.rows[own + 1].setting == Setting::graphics_pack_1);
            OA_CHECK(placed.rows[own + 1].lock == Lock::none);
            OA_CHECK(space_on(dialog, own + 1) == settings::DialogAction::changed);
            OA_CHECK(dialog.chosen.graphics_packs_off == std::vector<std::string>{"units"});
            OA_CHECK(dialog.chosen.renderer == renderer);
            OA_CHECK(space_on(dialog, own + 1) == settings::DialogAction::changed);
            OA_CHECK(dialog.chosen.graphics_packs_off.empty());
        }
    }
}

/// Restore defaults turns the listed packs on and leaves another game's
/// pack, which has no row here, as it was; Graphics lists at most
/// most_graphics_pack_rows switches; a mod's options list none.
void restore_defaults_turns_the_listed_packs_on() {
    const std::size_t own = settings::page_settings(settings::Page::graphics).size();
    settings::EngineSettings current{};
    current.graphics_packs_off = {"other-game", "units"};
    settings::Dialog dialog = graphics_with_packs(
        {{"units", "Better units", "1.2.3"}, {"water", "Water", "2.0"}}, current
    );
    OA_CHECK(!kit::view_of(geometry::row_spec(Setting::graphics_pack_1), model_of(dialog), {}).on);
    OA_CHECK(kit::view_of(geometry::row_spec(Setting::graphics_pack_2), model_of(dialog), {}).on);
    OA_CHECK(space_on(dialog, own + 2) == settings::DialogAction::changed);
    OA_CHECK(
        dialog.chosen.graphics_packs_off ==
        (std::vector<std::string>{"other-game", "units", "water"})
    );
    dialog.focused = settings::restore_control;
    dialog.focus_shown = true;
    OA_CHECK(
        settings::dialog_key(dialog, settings::DialogKey::space) == settings::DialogAction::changed
    );
    OA_CHECK(dialog.restored);
    OA_CHECK(dialog.chosen.graphics_packs_off == std::vector<std::string>{"other-game"});
    // OK then erases the key of the pack that went back on, and keeps the
    // other game's.
    oa::platform::preferences::Values values{
        {"open-annihilation.graphics-pack.other-game", "0"},
        {"open-annihilation.graphics-pack.units", "0"},
    };
    settings::write_settings(
        values, dialog.opened, dialog.chosen, dialog.defaults, dialog.restored
    );
    OA_CHECK(values.contains("open-annihilation.graphics-pack.other-game"));
    OA_CHECK(!values.contains("open-annihilation.graphics-pack.units"));
    OA_CHECK(!values.contains("open-annihilation.graphics-pack.water"));

    // Twenty packs: the heading and the first sixteen.
    std::vector<settings::GraphicsPackRow> many;
    for (int32_t pack = 0; pack < 20; ++pack)
        many.push_back({"pack-" + std::to_string(pack), "Pack " + std::to_string(pack), "1.0"});
    const settings::Dialog crowded = graphics_with_packs(many);
    OA_CHECK(settings::most_graphics_pack_rows == 16);
    OA_CHECK(graphics_rows(crowded).size() == own + 1 + 16);
    OA_CHECK(graphics_rows(crowded).back() == Setting::graphics_pack_16);
    OA_CHECK(shows_anywhere(crowded, "Pack 15") && !shows_anywhere(crowded, "Pack 16"));

    // A mod's options have no Graphics section and list no pack.
    settings::Dialog options;
    settings::open_mod_options_dialog(options, {}, {}, {}, "v0.8.0", settings::Page::mod_keys);
    options.graphics_packs = many;
    OA_CHECK(geometry::row_context(options).graphics_packs == 0);
}

int main() {
    the_graphics_card_row_names_the_card_the_window_is_drawn_on();
    the_setups_switch_chooses_and_locks_as_the_row_does();
    enhanced_mode_offers_ten_thousand_units_without_developer_mode();
    a_loaded_match_shows_its_mode_without_writing_the_preference();
    enhanced_mode_changes_only_the_new_game_rules_choice();
    enlarged_zoom_threshold_choices_keep_their_captions_and_hints();
    every_setting_has_its_row();
    accessibility_captions_name_both_ends();
    each_row_reads_its_own_lock();
    every_row_and_choice_has_an_id_of_one_word();
    every_section_names_its_controls_and_keeps_their_order();
    developer_names_every_hack_and_parameter();
    an_open_list_names_its_controls();
    tab_follows_the_dialogs_focus_order();
    updates_names_its_ways();
    graphics_lists_a_switch_for_each_installed_pack();
    pack_switches_work_in_every_renderer();
    restore_defaults_turns_the_listed_packs_on();
    return oa::test::check_exit_status();
}
