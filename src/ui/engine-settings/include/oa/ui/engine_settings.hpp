// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Open Annihilation settings: their values and defaults, the keys the
// preferences file keeps them under, and which of them a running game
// locks. Every default plays the game as it plays without the settings;
// the dialog that shows them is in oa/ui/engine_settings/dialog.hpp.
#pragma once

#include "oa/data/languages.hpp"
#include "oa/data/limits.hpp"
#include "oa/data/mod_profile/overrides.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/present/game_text/text_style.hpp"
#include "oa/present/renderer.hpp"
#include "oa/ui/pad_controls.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::data::mod_profile {
struct UiRules;
} // namespace oa::data::mod_profile

namespace oa::ui::engine_settings {

/// The preferences keys of the settings. 3.1c's own SwitchAlt keeps its key
/// in the game's section, which the frontend's preferences read and write.
namespace key {
/// 1 or 0 (EngineSettings::enhanced_mode). Absent means off.
inline constexpr std::string_view enhanced_mode = "open-annihilation.enhanced-mode";
/// Path nodes a game tick, decimal (EngineSettings::path_search_nodes).
inline constexpr std::string_view path_search_nodes = "open-annihilation.path-search-nodes";
/// 1 or 0 (EngineSettings::wheel_zoom).
inline constexpr std::string_view wheel_zoom = "open-annihilation.wheel-zoom";
/// 1 or 0 (EngineSettings::sticky_modifiers). Absent means off.
inline constexpr std::string_view sticky_modifiers = "open-annihilation.access.sticky-modifiers";
/// 1 or 0 (EngineSettings::pointer_keys). Absent means off.
inline constexpr std::string_view pointer_keys = "open-annihilation.access.pointer-keys";
/// 1 or 0 (EngineSettings::hold_to_confirm). Absent means off.
inline constexpr std::string_view hold_to_confirm = "open-annihilation.access.hold-to-confirm";
/// 1 or 0 (EngineSettings::edge_scroll). Absent means on.
inline constexpr std::string_view edge_scroll = "open-annihilation.access.edge-scroll";
/// 1 or 0 (EngineSettings::move_overlays). Absent means off.
inline constexpr std::string_view move_overlays = "open-annihilation.access.move-overlays";
/// "off", "hold-right" or "hold-middle" (EngineSettings::order_wheel). Absent means off.
inline constexpr std::string_view order_wheel = "open-annihilation.access.order-wheel";
/// "automatic", "whole-map", or the share of normal size: "1/32", "1/16",
/// "1/8", "1/4" or "1/2" (EngineSettings::max_zoom_out).
inline constexpr std::string_view max_zoom_out = "open-annihilation.max-zoom-out";
/// Times normal size in decimal: "1", "2", "3" or "4"
/// (EngineSettings::max_zoom_in).
inline constexpr std::string_view max_zoom_in = "open-annihilation.max-zoom-in";
/// "off", or the share of the battlefield in percent: "25" or "50"
/// (EngineSettings::view_past_map_edge).
inline constexpr std::string_view view_past_map_edge = "open-annihilation.view-past-map-edge";
/// "capture", "sticky" or "free" (EngineSettings::window_edge).
inline constexpr std::string_view window_edge = "open-annihilation.window-edge";
/// How firmly Sticky holds, a decimal from "0.0" to "5.0" in tenths
/// (EngineSettings::edge_stickiness).
inline constexpr std::string_view edge_stickiness = "open-annihilation.window-edge-stickiness";
/// 1 or 0 (EngineSettings::middle_click_pan).
inline constexpr std::string_view middle_click_pan = "open-annihilation.middle-click-pan";
/// 1 or 0 (EngineSettings::invert_3d_camera_pan). Absent means off.
inline constexpr std::string_view invert_3d_camera_pan = "open-annihilation.invert-3d-camera-pan";
/// 1 or 0 (EngineSettings::invert_3d_camera_rotation). Absent means off.
inline constexpr std::string_view invert_3d_camera_rotation =
    "open-annihilation.invert-3d-camera-rotation";
/// 1 or 0 (EngineSettings::invert_mouse_zoom). Absent means off.
inline constexpr std::string_view invert_mouse_zoom = "open-annihilation.invert-mouse-zoom";
/// 1 or 0 (EngineSettings::escape_opens_menu).
inline constexpr std::string_view escape_opens_menu = "open-annihilation.escape-opens-menu";
/// 1 or 0 (EngineSettings::play_any_game). Absent means on.
inline constexpr std::string_view play_any_game = "open-annihilation.play-any-game";
/// "double-press", "never" or "every-press" (EngineSettings::group_keys_centre).
/// Absent means double-press.
inline constexpr std::string_view group_keys_centre = "open-annihilation.group-keys-centre";
static_assert(group_keys_centre.find('|') == std::string_view::npos);
static_assert(group_keys_centre.find('\\') == std::string_view::npos);
/// "on-screen" or "on-map" (EngineSettings::double_click_selects). Absent
/// means on-screen.
inline constexpr std::string_view double_click_selects = "open-annihilation.double-click-selects";
static_assert(double_click_selects.find('|') == std::string_view::npos);
static_assert(double_click_selects.find('\\') == std::string_view::npos);
/// "pause" or "keep-playing" (EngineSettings::focus_lost). Absent means
/// pause.
inline constexpr std::string_view focus_lost = "open-annihilation.focus-lost";
static_assert(focus_lost.find('|') == std::string_view::npos);
static_assert(focus_lost.find('\\') == std::string_view::npos);
/// Units per player, decimal (EngineSettings::unit_limit).
inline constexpr std::string_view unit_limit = "open-annihilation.unit-limit";
/// Frames a second, decimal (EngineSettings::max_frame_rate).
inline constexpr std::string_view max_frame_rate = "open-annihilation.max-fps";
/// The level's samples along each axis, 1 for off (EngineSettings::anti_aliasing).
inline constexpr std::string_view anti_aliasing = "open-annihilation.anti-aliasing";
/// 1 or 0 (EngineSettings::frame_stats).
inline constexpr std::string_view frame_stats = "open-annihilation.frame-stats";
/// The seconds of frames the frame statistics' graph shows, 2, 5, 10 or 30,
/// decimal (EngineSettings::frame_graph). A number between reads as the
/// span below it; absent, a number below 2 or any other text reads as 2.
inline constexpr std::string_view frame_graph = "open-annihilation.frame-graph-seconds";
static_assert(frame_graph.find('|') == std::string_view::npos);
static_assert(frame_graph.find('\\') == std::string_view::npos);
/// "desktop", or the width and height in decimal joined by an "x", as
/// "800x600" (EngineSettings::screen_size).
inline constexpr std::string_view screen_size = "open-annihilation.screen-size";
/// The mod folder played from the next start, as a UTF-8 path; absent for
/// none (EngineSettings::mod_folder).
inline constexpr std::string_view mod_directory = "open-annihilation.mod-directory";
/// The folder the player picked with an earlier version's Pick Folder...,
/// as a UTF-8 path, kept only while key::mod_directory names the same
/// folder; the Library lists it while it is still a folder. Absent for
/// none (EngineSettings::picked_mod_folder).
inline constexpr std::string_view picked_mod_directory = "open-annihilation.picked-mod-directory";
/// The base game the player plays: "totala" or "totala-demo"
/// (the content choice). Absent, or any other text, the choice is totala
/// with every copied expansion of it on.
inline constexpr std::string_view base_game = "open-annihilation.base-game";
/// The expansions that are on for one base game. The base game's id completes
/// it, as "open-annihilation.expansions.totala": their ids separated by
/// commas, in the built-in order. Empty means none are on. Absent, every
/// copied expansion of that game is on.
inline constexpr std::string_view expansions_prefix = "open-annihilation.expansions.";
/// "required-expansion" when a mod was cleared because an expansion it needs
/// went off (the content choice). Absent, no such note is waiting. The
/// sentence is chosen from this token.
inline constexpr std::string_view content_note = "open-annihilation.content-note";
/// "software", "hardware-2d" or "full-3d" (EngineSettings::renderer).
/// Absent, hardware_acceleration decides. A file an earlier version wrote
/// may hold "legacy-3d", which reads as "full-3d" (retired_renderer) and is
/// rewritten (move_retired_renderer).
inline constexpr std::string_view renderer = "open-annihilation.renderer";
/// "legacy-3d" when the renderer stored under that word became Full 3D and
/// the main menu has not said so yet (move_retired_renderer). Absent, no
/// such note is waiting. The sentence is chosen from this word.
inline constexpr std::string_view renderer_note = "open-annihilation.renderer-note";
/// The setting before the renderer: "off", "basic" or "full". A whole
/// number reads as the On and Off switch it was before that: 1 or any
/// number above 0 is "full", 0 or below "off". Read only where renderer is
/// absent (Off as Software, Basic as Hardware 2D, Full as Full 3D), and
/// erased whenever renderer is written.
inline constexpr std::string_view hardware_acceleration = "open-annihilation.hardware-acceleration";
/// "automatic", "power-saving" or "high-performance"
/// (EngineSettings::graphics_card). Read before the window opens.
inline constexpr std::string_view graphics_card = "open-annihilation.graphics-card";
/// 1 or 0 (EngineSettings::vertical_sync).
inline constexpr std::string_view vertical_sync = "open-annihilation.vertical-sync";
/// 1 or 0 (EngineSettings::smooth_motion).
inline constexpr std::string_view smooth_motion = "open-annihilation.smooth-motion";
/// 1 or 0 (EngineSettings::allow_full_3d).
inline constexpr std::string_view allow_full_3d = "open-annihilation.allow-full-3d";
/// 1 or 0 (EngineSettings::unlocked_camera).
inline constexpr std::string_view unlocked_camera = "open-annihilation.unlocked-camera";
/// Legacy weapon lighting switch.
inline constexpr std::string_view weapon_lighting = "open-annihilation.weapon-lighting";
/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view weapon_lighting_intensity =
    "open-annihilation.weapon-lighting.intensity";
/// Legacy nanolathe lighting switch, migrated to 0% or 100%.
inline constexpr std::string_view nanolathe_lighting = "open-annihilation.nanolathe-lighting";
/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view nanolathe_lighting_intensity =
    "open-annihilation.nanolathe-lighting.intensity";
/// Legacy wreck glow switch, migrated to 0% or 100%.
inline constexpr std::string_view wreck_glow = "open-annihilation.wreck-glow";
/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view wreck_glow_intensity = "open-annihilation.wreck-glow.intensity";
/// Legacy heat distortion switch, migrated to 0% or 100%.
inline constexpr std::string_view heat_distortion = "open-annihilation.heat-distortion";
/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view heat_distortion_intensity =
    "open-annihilation.heat-distortion.intensity";

/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view water_ripples_intensity =
    "open-annihilation.water-ripples.intensity";
/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view coastal_waves_intensity =
    "open-annihilation.coastal-waves.intensity";
/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view underwater_shimmer_intensity =
    "open-annihilation.underwater-shimmer.intensity";
/// Effect intensity in percent, from 0 to 200.
inline constexpr std::string_view naval_reflections_intensity =
    "open-annihilation.naval-reflections.intensity";

/// 1 or 0: an installed graphics pack is drawn, or left out. The pack's id
/// completes it, as "open-annihilation.graphics-pack.example-units". Absent,
/// the pack is on (EngineSettings::graphics_packs_off).
inline constexpr std::string_view graphics_pack_prefix = "open-annihilation.graphics-pack.";

/// "sharp", "whole-steps" or "unfiltered" (EngineSettings::menu_scaling).
inline constexpr std::string_view menu_scaling = "open-annihilation.menu-scaling";
/// 1 or 0 (EngineSettings::native_density).
inline constexpr std::string_view native_density = "open-annihilation.native-density";
/// "off", "reduced" or "full" (EngineSettings::explosion_flash).
inline constexpr std::string_view explosion_flash = "open-annihilation.explosion-flash";
/// "classic" or "smooth" (EngineSettings::fog_of_war).
inline constexpr std::string_view fog_of_war = "open-annihilation.fog-of-war";
/// 1 or 0 (EngineSettings::lighter_far_units). Absent stays off.
inline constexpr std::string_view lighter_far_units = "open-annihilation.lighter-far-units";
/// 1 or 0 (EngineSettings::new_unit_shadows).
inline constexpr std::string_view new_unit_shadows = "open-annihilation.new-unit-shadows";
/// 1 or 0 (EngineSettings::sun_shadows). Absent keeps the picture's default.
inline constexpr std::string_view sun_shadows = "open-annihilation.sun-shadows";
/// 1 or 0 (EngineSettings::shader_packages). Absent stays on.
inline constexpr std::string_view shader_packages = "open-annihilation.shader-packages";
/// "rendered" or "dots" (EngineSettings::zoomed_out_units).
inline constexpr std::string_view zoomed_out_units = "open-annihilation.zoomed-out-units";
/// Where Zoomed out units applies: "unit-size", or a share of normal size:
/// "2", "1", "1/2", "1/3", "1/4", "1/6", "1/8", "1/12" or "1/16"
/// (EngineSettings::zoomed_out_after).
inline constexpr std::string_view zoomed_out_after = "open-annihilation.zoomed-out-after";
/// "hidden-in-play" or "always-shown" (EngineSettings::window_frame).
inline constexpr std::string_view window_frame = "open-annihilation.window-frame";
/// 1 or 0 (EngineSettings::hud_scaling).
inline constexpr std::string_view hud_scaling = "open-annihilation.hud-scaling";
/// "automatic", or the percent "100", "200", "300" or "400"
/// (EngineSettings::interface_size).
inline constexpr std::string_view interface_size = "open-annihilation.interface-size";
/// The percent "100", "150", "200", "300" or "400" (EngineSettings::cursor_size).
/// Absent, or any other text, is 100.
inline constexpr std::string_view cursor_size = "open-annihilation.cursor-size";
/// 1 or 0 (EngineSettings::hardware_cursor). Absent means off.
inline constexpr std::string_view hardware_cursor = "open-annihilation.hardware-cursor";
/// 1 or 0 (EngineSettings::build_cards). Absent means off.
inline constexpr std::string_view build_cards = "open-annihilation.build-cards";
/// "auto", "compact", "regular" or "large" (EngineSettings::window_size);
/// absent, or any other word, is Auto.
inline constexpr std::string_view window_size = "open-annihilation.ui.window-size";
/// "modern" or "classic" (EngineSettings::look); absent, or any other word,
/// is the default: Modern with the player's own file, Classic with a named
/// one (default_settings).
inline constexpr std::string_view look = "open-annihilation.ui.look";
/// 1 or 0 (EngineSettings::modern_fonts).
inline constexpr std::string_view modern_fonts = "open-annihilation.modern-fonts";
/// 1 or 0 (EngineSettings::text_outline).
inline constexpr std::string_view text_outline = "open-annihilation.text-outline";
/// 1 or 0 (EngineSettings::text_shadow).
inline constexpr std::string_view text_shadow = "open-annihilation.text-shadow";
/// 1 or 0 (EngineSettings::text_background).
inline constexpr std::string_view text_background = "open-annihilation.text-background";
/// 1 or 0 (EngineSettings::unicode_chat).
inline constexpr std::string_view unicode_chat = "open-annihilation.unicode-chat";
/// Percent of the game fonts' sizes, decimal (EngineSettings::text_size).
inline constexpr std::string_view text_size = "open-annihilation.text-size";
/// "system" for the operating system's choice, or a language's BCP-47 tag,
/// as "de" (EngineSettings::language).
inline constexpr std::string_view language = "open-annihilation.language";
/// Tags the player answered with Use English when the game asked, at the
/// start, about a language the operating system wanted that was not
/// installed. Comma-separated. Absent, none have been answered.
inline constexpr std::string_view language_notice_dismissed =
    "open-annihilation.language-notice-dismissed";
/// 1 or 0 (EngineSettings::developer_mode).
inline constexpr std::string_view developer_mode = "open-annihilation.developer-mode";
/// "automatic", "box" or "scroll" (EngineSettings::touch_drag).
inline constexpr std::string_view touch_drag = "open-annihilation.touch-drag";
/// Milliseconds, decimal (EngineSettings::touch_hold_ms).
inline constexpr std::string_view touch_hold_delay = "open-annihilation.touch-hold-delay";
/// "stay-on" or "one-action" (EngineSettings::touch_latches).
inline constexpr std::string_view touch_latches = "open-annihilation.touch-latches";
/// 1 or 0 (EngineSettings::touch_haptics).
inline constexpr std::string_view touch_haptics = "open-annihilation.touch-haptics";
/// 1 or 0 (EngineSettings::touch_left_handed).
inline constexpr std::string_view touch_left_handed = "open-annihilation.touch-left-handed";
/// "standard", "large" or "larger" (EngineSettings::touch_control_size).
inline constexpr std::string_view touch_control_size = "open-annihilation.touch-control-size";
/// "trackpads" or "sticks" (EngineSettings::pad_scheme).
inline constexpr std::string_view pad_scheme = "open-annihilation.pad-scheme";
/// "relative" or "absolute" (EngineSettings::pad_right_trackpad).
inline constexpr std::string_view pad_right_trackpad = "open-annihilation.pad-right-trackpad";
/// Percent, decimal (EngineSettings::pad_pointer_speed).
inline constexpr std::string_view pad_pointer_speed = "open-annihilation.pad-pointer-speed";
/// "off", "low" or "high" (EngineSettings::pad_acceleration).
inline constexpr std::string_view pad_acceleration = "open-annihilation.pad-acceleration";
/// 1 or 0 (EngineSettings::pad_glide).
inline constexpr std::string_view pad_glide = "open-annihilation.pad-glide";
/// "zoom", "pointer" or "nothing" (EngineSettings::pad_right_stick).
inline constexpr std::string_view pad_right_stick = "open-annihilation.pad-right-stick";
/// 1 or 0 (EngineSettings::pad_magnetism).
inline constexpr std::string_view pad_magnetism = "open-annihilation.pad-magnetism";
/// "off", "right-pad", "right-stick" or "always" (EngineSettings::pad_gyro).
inline constexpr std::string_view pad_gyro = "open-annihilation.pad-gyro";
/// Percent, decimal (EngineSettings::pad_gyro_speed).
inline constexpr std::string_view pad_gyro_speed = "open-annihilation.pad-gyro-speed";
/// "off", "light" or "strong" (EngineSettings::pad_haptics).
inline constexpr std::string_view pad_haptics = "open-annihilation.pad-haptics";
/// "automatic", "steam-deck", "xbox", "playstation", "nintendo" or "off"
/// (EngineSettings::pad_prompts).
inline constexpr std::string_view pad_prompts = "open-annihilation.pad-prompts";
/// 1 or 0 (EngineSettings::pad_left_handed).
inline constexpr std::string_view pad_left_handed = "open-annihilation.pad-left-handed";
/// 1 or 0 (EngineSettings::game_files_backed_up).
inline constexpr std::string_view game_files_backed_up = "open-annihilation.game-files-backed-up";
/// The start of the key a profile's overrides of its standard hacks are
/// kept under, which the profile's id ends (Inputs::profile_id), as
/// "open-annihilation.hack-overrides.ta-3.1c": their text as
/// oa::data::mod_profile::overrides_text writes it
/// (EngineSettings::hack_overrides).
inline constexpr std::string_view hack_overrides = "open-annihilation.hack-overrides.";
/// "automatically", "library" or "never" (EngineSettings::content_check).
/// When Open Annihilation looks for new content and updates.
inline constexpr std::string_view content_check = "open-annihilation.content-updates";
/// "automatically", "when-asked" or "never". When Open Annihilation looks
/// for a new release of itself. Absent, or any other text, reads as
/// "automatically".
inline constexpr std::string_view update_check = "open-annihilation.update-check";
/// Seconds since 1970 of the last check for a new release that reached the
/// server. Absent, or any text that is not a whole number, means a check
/// has never reached the server.
inline constexpr std::string_view update_checked = "open-annihilation.update-checked";
/// The highest release number the player skipped. Absent, or any text that
/// is not a whole number, means none. That release and every older one stay
/// quiet; a newer one asks again.
inline constexpr std::string_view update_skipped = "open-annihilation.update-skipped";
/// 1 or 0 (EngineSettings::update_download). Absent reads as 0: a found
/// release is not downloaded until the player asks.
inline constexpr std::string_view update_download = "open-annihilation.update-download";
/// "ask" or "when-i-quit" (EngineSettings::update_install): how a downloaded
/// release is installed. Absent, or any other text, reads as "ask".
inline constexpr std::string_view update_install = "open-annihilation.update-install";
/// "stable" or "testing" (EngineSettings::update_channel): which feed the
/// check for a new release reads. Absent, or any other text, reads as
/// "stable".
inline constexpr std::string_view update_channel = "open-annihilation.update-channel";
/// Seconds since 1970 of the last time a check for a new release was
/// reported to the address its feed names. Absent, or any text that is not
/// a whole number, means none has been.
inline constexpr std::string_view update_pinged = "open-annihilation.update-pinged";
/// "on" or "off" (EngineSettings::file_type_oamod). Absent, or any text
/// other than off, the game opens mod packages.
inline constexpr std::string_view file_type_oamod = "open-annihilation.file-types.oamod";
/// "on" or "off" (EngineSettings::file_type_oamap). Absent, or any text
/// other than off, the game opens map packs.
inline constexpr std::string_view file_type_oamap = "open-annihilation.file-types.oamap";
/// "on" or "off" (EngineSettings::file_type_oalang). Absent, or any text
/// other than off, the game opens language packs.
inline constexpr std::string_view file_type_oalang = "open-annihilation.file-types.oalang";
/// "on" or "off" (EngineSettings::file_type_oareg). Absent, or any text
/// other than off, the game opens registry files.
inline constexpr std::string_view file_type_oareg = "open-annihilation.file-types.oareg";
/// "on" or "off" (EngineSettings::file_type_oamut). Absent, or any text
/// other than off, the game opens mutator packages.
inline constexpr std::string_view file_type_oamut = "open-annihilation.file-types.oamut";
/// "on" or "off" (EngineSettings::file_type_oabrain). Absent, or any text
/// other than off, the game opens brain packages.
inline constexpr std::string_view file_type_oabrain = "open-annihilation.file-types.oabrain";
/// "on" or "off" (EngineSettings::file_type_oakeys). Absent, or any text
/// other than off, the game opens key layout packages.
inline constexpr std::string_view file_type_oakeys = "open-annihilation.file-types.oakeys";
/// "on" or "off" (EngineSettings::file_type_oalaunch). Absent, or any text
/// other than off, the game opens launch files.
inline constexpr std::string_view file_type_oalaunch = "open-annihilation.file-types.oalaunch";
/// "on" or "off" (EngineSettings::replays_record). Only the word off stops
/// the game keeping the games it plays as replays; absent, or any other
/// text, every game is recorded.
inline constexpr std::string_view replays_record = "open-annihilation.replays.record";
/// "30-days", "90-days", "1-year" or "forever" (EngineSettings::replays_keep).
/// How long the replays the game recorded are kept; absent, or any other
/// text, reads as "30-days".
inline constexpr std::string_view replays_keep = "open-annihilation.replays.keep";
/// "on" or "off" (EngineSettings::replays_open_files). Only the word off
/// stops this copy opening .oademo and .tad files; absent, or any other
/// text, it opens them.
inline constexpr std::string_view replays_open_files = "open-annihilation.replays.open-files";
/// The last mutator set a skirmish setup started a game with: the canonical
/// loadout text, mutators in order with versions, package SHA-256s and
/// options. Absent, or text that cannot be read as that loadout, means no
/// set. Restore defaults does not erase it.
inline constexpr std::string_view mutators_skirmish = "open-annihilation.mutators.skirmish";
/// The last mutator set the multiplayer host's setup started a game with:
/// the canonical loadout text, mutators in order with versions, package
/// SHA-256s and options. Absent, or text that cannot be read as that
/// loadout, means no set. Restore defaults does not erase it.
inline constexpr std::string_view mutators_multiplayer = "open-annihilation.mutators.multiplayer";
/// The last mutator set a campaign setup started a game with: the canonical
/// loadout text, mutators in order with versions, package SHA-256s and
/// options. Absent, or text that cannot be read as that loadout, means no
/// set. Restore defaults does not erase it.
inline constexpr std::string_view mutators_campaign = "open-annihilation.mutators.campaign";
/// The default brain's id. Absent, empty, or an id no installed brain has,
/// the built-in computer player is the default. Restore defaults does not
/// erase it. USE BY DEFAULT writes it.
inline constexpr std::string_view brain_default = "open-annihilation.brain.default";
/// The computer seats a skirmish last started with, as the seat text.
/// Absent, or text that cannot be read as seats, means no seats. START
/// writes it when a seat names a brain, or when it is already there.
/// Restore defaults does not erase it.
inline constexpr std::string_view brains_skirmish = "open-annihilation.brains.skirmish";
/// The computer seats the battle room last started with, as the seat text.
/// Absent, or text that cannot be read as seats, means no seats. That
/// setup writes it when a seat names a brain, or when it is already there.
/// Restore defaults does not erase it.
inline constexpr std::string_view brains_multiplayer = "open-annihilation.brains.multiplayer";
/// The computer seats a campaign last started with, as the seat text.
/// Absent, or text that cannot be read as seats, means no seats. A
/// mission's start writes it when a seat names a brain, or when it is
/// already there. Restore defaults does not erase it.
inline constexpr std::string_view brains_campaign = "open-annihilation.brains.campaign";
static_assert(base_game.find('|') == std::string_view::npos);
static_assert(base_game.find('\\') == std::string_view::npos);
static_assert(expansions_prefix.find('|') == std::string_view::npos);
static_assert(expansions_prefix.back() == '.');
static_assert(content_note.find('|') == std::string_view::npos);
static_assert(update_check.find('|') == std::string_view::npos);
static_assert(update_check.find('\\') == std::string_view::npos);
static_assert(update_checked.find('|') == std::string_view::npos);
static_assert(update_checked.find('\\') == std::string_view::npos);
static_assert(update_download.find('|') == std::string_view::npos);
static_assert(update_download.find('\\') == std::string_view::npos);
static_assert(update_install.find('|') == std::string_view::npos);
static_assert(update_install.find('\\') == std::string_view::npos);
static_assert(update_channel.find('|') == std::string_view::npos);
static_assert(update_channel.find('\\') == std::string_view::npos);
static_assert(update_pinged.find('|') == std::string_view::npos);
static_assert(update_pinged.find('\\') == std::string_view::npos);
static_assert(replays_record.find('|') == std::string_view::npos);
static_assert(replays_record.find('\\') == std::string_view::npos);
static_assert(replays_keep.find('|') == std::string_view::npos);
static_assert(replays_keep.find('\\') == std::string_view::npos);
static_assert(replays_open_files.find('|') == std::string_view::npos);
static_assert(replays_open_files.find('\\') == std::string_view::npos);
static_assert(mutators_skirmish.find('|') == std::string_view::npos);
static_assert(mutators_multiplayer.find('|') == std::string_view::npos);
static_assert(mutators_campaign.find('|') == std::string_view::npos);
static_assert(brain_default.find('|') == std::string_view::npos);
static_assert(brains_skirmish.find('|') == std::string_view::npos);
static_assert(brains_multiplayer.find('|') == std::string_view::npos);
static_assert(brains_campaign.find('|') == std::string_view::npos);
/// How long a key is held before it counts, in milliseconds. 0 waits nothing.
inline constexpr std::string_view access_slow_keys = "open-annihilation.access.slow-keys-ms";
/// How soon a second press of the same key is ignored, in milliseconds. 0 ignores nothing.
inline constexpr std::string_view access_bounce_keys = "open-annihilation.access.bounce-keys-ms";
/// How far apart two presses may be and still be a double press, in milliseconds.
/// 0 uses the system's double-click time.
inline constexpr std::string_view access_double_press = "open-annihilation.access.double-press-ms";
/// How long a hold waits, in milliseconds.
inline constexpr std::string_view access_long_press = "open-annihilation.access.long-press-ms";
/// How long a repeating key waits before its first repeat, in milliseconds.
/// 0 uses the system's repeat.
inline constexpr std::string_view access_repeat_delay = "open-annihilation.access.repeat-delay-ms";
/// How many times a second a repeating key repeats after that delay.
/// 0 uses the system's repeat.
inline constexpr std::string_view access_repeat_rate = "open-annihilation.access.repeat-rate";
/// How far a drag may travel and still be a click, in pixels of the 640×480 game.
inline constexpr std::string_view access_drag_threshold = "open-annihilation.access.drag-threshold";
static_assert(hold_to_confirm.find('|') == std::string_view::npos);
static_assert(hold_to_confirm.find('\\') == std::string_view::npos);
static_assert(edge_scroll.find('|') == std::string_view::npos);
static_assert(edge_scroll.find('\\') == std::string_view::npos);
static_assert(move_overlays.find('|') == std::string_view::npos);
static_assert(move_overlays.find('\\') == std::string_view::npos);
/// "off", "protanopia", "deuteranopia", "tritanopia" or "achromatopsia"
/// (EngineSettings::colour_vision). Absent means off.
inline constexpr std::string_view colour_vision = "open-annihilation.access.colour-vision";
/// 1 or 0 (EngineSettings::shape_cues). Absent means off. Achromatopsia stores 1.
inline constexpr std::string_view shape_cues = "open-annihilation.access.shape-cues";
/// "auto", "on" or "off" (EngineSettings::screen_reader). Absent means auto.
inline constexpr std::string_view screen_reader = "open-annihilation.access.screen-reader";
/// "off", "pages" or "all" (EngineSettings::speak_chat). Absent means all.
inline constexpr std::string_view speak_chat = "open-annihilation.access.speak-chat";
/// 1 or 0 (EngineSettings::speak_lobby). Absent means on. 0 is off.
inline constexpr std::string_view speak_lobby = "open-annihilation.access.speak-lobby";
/// 1 or 0 (EngineSettings::speak_ticker). Absent means off. Only 1 is on.
inline constexpr std::string_view speak_ticker = "open-annihilation.access.speak-ticker";
/// 1 or 0 (EngineSettings::always_show_focus). Absent means off.
/// A whole number above 0 is on.
inline constexpr std::string_view always_show_focus = "open-annihilation.access.always-show-focus";
static_assert(colour_vision.find('|') == std::string_view::npos);
static_assert(colour_vision.find('\\') == std::string_view::npos);
static_assert(shape_cues.find('|') == std::string_view::npos);
static_assert(shape_cues.find('\\') == std::string_view::npos);
static_assert(screen_reader.find('|') == std::string_view::npos);
static_assert(screen_reader.find('\\') == std::string_view::npos);
static_assert(speak_chat.find('|') == std::string_view::npos);
static_assert(speak_chat.find('\\') == std::string_view::npos);
static_assert(speak_lobby.find('|') == std::string_view::npos);
static_assert(speak_lobby.find('\\') == std::string_view::npos);
static_assert(speak_ticker.find('|') == std::string_view::npos);
static_assert(speak_ticker.find('\\') == std::string_view::npos);
static_assert(always_show_focus.find('|') == std::string_view::npos);
static_assert(always_show_focus.find('\\') == std::string_view::npos);
static_assert(order_wheel.find('|') == std::string_view::npos);
static_assert(order_wheel.find('\\') == std::string_view::npos);
static_assert(access_slow_keys.find('|') == std::string_view::npos);
static_assert(access_bounce_keys.find('|') == std::string_view::npos);
static_assert(access_double_press.find('|') == std::string_view::npos);
static_assert(access_long_press.find('|') == std::string_view::npos);
static_assert(access_repeat_delay.find('|') == std::string_view::npos);
static_assert(access_repeat_rate.find('|') == std::string_view::npos);
static_assert(access_drag_threshold.find('|') == std::string_view::npos);
static_assert(access_slow_keys.find('\\') == std::string_view::npos);
static_assert(access_drag_threshold.find('\\') == std::string_view::npos);
/// The layout in use. Empty, `oa-default` and `same` are the built-in layout.
/// A mod's own choice is this key, a dot, and the mod's id.
inline constexpr std::string_view keys_layout = "open-annihilation.keys.layout";
/// Whether order buttons and build cells show their key. 1 or 0; absent is on.
inline constexpr std::string_view keys_show_on_buttons = "open-annihilation.keys.show-on-buttons";
static_assert(keys_layout.find('|') == std::string_view::npos);
static_assert(keys_layout.find('\\') == std::string_view::npos);
static_assert(keys_show_on_buttons.find('|') == std::string_view::npos);
static_assert(keys_show_on_buttons.find('\\') == std::string_view::npos);
} // namespace key

/// Tells whether two tags are the same, ignoring ASCII case and reading '_' as '-'.
///
/// @param left a tag
/// @param right a tag
/// @return true when they match
[[nodiscard]] inline bool
language_notice_same_tag(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        const auto fold = [](char letter) noexcept {
            if (letter == '_')
                return '-';
            if (letter >= 'A' && letter <= 'Z')
                return static_cast<char>(letter - 'A' + 'a');
            return letter;
        };
        if (fold(left[index]) != fold(right[index]))
            return false;
    }
    return true;
}

/// Drops spaces and tabs from both ends of a tag list's piece.
///
/// @param text the piece
/// @return the piece
[[nodiscard]] inline std::string_view language_notice_trim(std::string_view text) noexcept {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
        text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t'))
        text.remove_suffix(1);
    return text;
}

/// Tells whether a dismissed-language list holds a tag.
///
/// The list is comma-separated. Each piece is trimmed. The match ignores
/// the case of ASCII letters and reads '_' as '-'.
///
/// @param stored the preference's value; empty when the key is absent
/// @param tag the language's tag
/// @return true when the list holds it
[[nodiscard]] inline bool
language_notice_dismissed_has(std::string_view stored, std::string_view tag) noexcept {
    const std::string_view wanted = language_notice_trim(tag);
    if (wanted.empty())
        return false;
    std::size_t start = 0;
    while (start <= stored.size()) {
        const auto comma = stored.find(',', start);
        const auto end = comma == std::string_view::npos ? stored.size() : comma;
        if (language_notice_same_tag(
                language_notice_trim(stored.substr(start, end - start)), wanted
            ))
            return true;
        if (comma == std::string_view::npos)
            break;
        start = comma + 1;
    }
    return false;
}

/// Returns the dismissed-language list with a tag added, when it is not there.
///
/// A tag already in the list leaves the stored text unchanged. An empty tag
/// leaves it unchanged. Otherwise the tag is appended after a comma.
///
/// @param stored the preference's value; empty when the key is absent
/// @param tag the language's tag
/// @return the value to store
[[nodiscard]] inline std::string
language_notice_dismiss_tag(std::string_view stored, std::string_view tag) {
    const std::string_view wanted = language_notice_trim(tag);
    if (wanted.empty() || language_notice_dismissed_has(stored, wanted))
        return std::string(stored);
    const std::string_view kept = language_notice_trim(stored);
    if (kept.empty())
        return std::string(wanted);
    std::string next(kept);
    next += ", ";
    next.append(wanted);
    return next;
}

/// Path nodes the path search may visit in a game tick, all players
/// together, at 1x: the credit every match starts with.
inline constexpr int32_t base_path_search_nodes = 1333;
/// The most the Pathfinding cycles setting multiplies base_path_search_nodes by.
inline constexpr int32_t highest_path_search_multiplier = 8;
/// The most path nodes a game tick the setting allows: 8x.
inline constexpr int32_t highest_path_search_nodes =
    base_path_search_nodes * highest_path_search_multiplier;

/// The lowest unit limit the setting offers, in units per player.
inline constexpr uint16_t lowest_unit_limit = 50;
/// The highest unit limit the setting offers, in units per player, unless a
/// mod's limits allow more (highest_offered_unit_limit).
inline constexpr uint16_t highest_unit_limit = 1500;
/// The unit limit setting's step, in units per player.
inline constexpr uint16_t unit_limit_step = 50;
/// The unit limit without a stored value or an installation's own, in units per player.
inline constexpr uint16_t default_unit_limit = 250;
/// The lowest unit limit the preferences keep, in units per player: the
/// lowest an installation's totala.ini can set, below the setting's stops.
inline constexpr uint16_t lowest_stored_unit_limit = 20;

/// The fewest skirmish player rows the Engine Limits slider offers.
inline constexpr int32_t lowest_skirmish_players = 2;
/// The most skirmish player rows the slider offers: every stored slot but the spare.
inline constexpr int32_t highest_skirmish_players = 10;
/// Skirmish player rows when none are stored. The setup reads the same count.
inline constexpr int32_t default_skirmish_players = 10;

/// The lowest maximum frame rate the setting offers, in frames a second:
/// the simulation's ticks a second, a frame for each tick.
inline constexpr uint32_t lowest_frame_rate = 30;
/// The highest maximum frame rate the setting offers, and its default, in frames a second.
inline constexpr uint32_t highest_frame_rate = 120;
/// The maximum frame rate setting's step, in frames a second.
inline constexpr uint32_t frame_rate_step = 5;
/// The maximum frame rate a Raspberry Pi starts with, in frames a second:
/// what its graphics keep up with at the game's resolutions.
inline constexpr uint32_t raspberry_pi_frame_rate = 60;
/// The maximum frame rate a light machine starts with, in frames a second.
inline constexpr uint32_t light_machine_frame_rate = 60;

/// The smallest text size the setting offers, in percent of the game fonts'
/// sizes.
inline constexpr int32_t lowest_text_size = oa::present::lowest_text_size;
/// The largest text size the setting offers, in percent.
inline constexpr int32_t highest_text_size = oa::present::highest_text_size;
/// The text size setting's step, in percent.
inline constexpr int32_t text_size_step = 10;
/// The text size a player starts with, in percent: a fifth smaller than the
/// game fonts.
inline constexpr int32_t default_text_size = oa::present::default_text_size;

/// The size the game's window, or the screen in full screen, is set to, in
/// pixels; zero by zero is the desktop's own size, the game's default.
struct ScreenSize {
    uint16_t width{};  ///< pixels across; 0 with height 0 for the desktop's size
    uint16_t height{}; ///< pixels down

    friend bool operator==(const ScreenSize&, const ScreenSize&) = default;
};

/// The desktop's size, as ScreenSize keeps it.
inline constexpr ScreenSize desktop_screen_size{};

/// The screen sizes the setting offers where the display's own are not
/// known, in the order the dialog offers them. The game offers Desktop and
/// the display's own sizes instead (Dialog::offered_screen_sizes).
inline constexpr std::array<ScreenSize, 5> screen_sizes{{
    desktop_screen_size,
    {640, 480},
    {800, 600},
    {1024, 768},
    {1280, 1024},
}};

/// The smallest screen size the preferences keep, the game's own screen.
inline constexpr ScreenSize smallest_screen_size{640, 480};
/// The longest side of a screen size the preferences keep, in pixels.
inline constexpr uint16_t longest_screen_side = 8192;

/// The screen size a light machine starts with.
inline constexpr ScreenSize light_machine_screen_size{800, 600};
/// The screen size a light machine starts with when its desktop is smaller
/// than light_machine_screen_size.
inline constexpr ScreenSize small_desktop_screen_size{640, 480};

/// The most bytes of an installation's totala.ini the defaults read.
inline constexpr std::size_t installation_ini_limit = std::size_t{64} * 1024;

/// Enhanced anti-aliasing: how many times finer, along each axis, each
/// unit's model is drawn before it is reduced into the frame. The value is
/// that number; off draws units as without the setting.
enum class AntiAliasing : uint8_t {
    off = 1,
    x2 = 2,
    x4 = 4,
    x8 = 8,
    x16 = 16,
};

/// The levels of enhanced anti-aliasing, in the order the dialog offers them.
inline constexpr std::array<AntiAliasing, 5> anti_aliasing_levels{
    AntiAliasing::off,
    AntiAliasing::x2,
    AntiAliasing::x4,
    AntiAliasing::x8,
    AntiAliasing::x16,
};

/// Performance graph: how many seconds of frames the frame statistics'
/// graph shows. The value is that number. The graph keeps its columns, so a
/// longer span gives each column a longer slice of time, and the column
/// shows the slowest frame of its slice.
enum class FrameGraphSpan : uint8_t {
    seconds_2 = 2,   ///< two seconds, a 120th of a second a column
    seconds_5 = 5,   ///< five seconds, a 48th of a second a column
    seconds_10 = 10, ///< ten seconds, a 24th of a second a column
    seconds_30 = 30, ///< thirty seconds, an eighth of a second a column
};

/// The spans of Performance graph, in the order the dialog offers them.
inline constexpr std::array<FrameGraphSpan, 4> frame_graph_spans{
    FrameGraphSpan::seconds_2,
    FrameGraphSpan::seconds_5,
    FrameGraphSpan::seconds_10,
    FrameGraphSpan::seconds_30,
};

/// A key the mod options' key settings offer: its SDL key code and name.
struct OptionKey {
    uint32_t code{};         ///< the SDL key code
    std::string_view name{}; ///< what the dialog shows
};

/// The keys the mod options' key settings offer, in the order their
/// sliders step through them: the modifier keys, Tab, letters and marks.
inline constexpr std::array<OptionKey, 16> option_keys{{
    {0x400000e2U, "Alt"},
    {0x400000e0U, "Ctrl"},
    {0x400000e1U, "Shift"},
    {'\t', "Tab"},
    {'b', "B"},
    {'c', "C"},
    {'e', "E"},
    {'f', "F"},
    {'g', "G"},
    {'q', "Q"},
    {'r', "R"},
    {'v', "V"},
    {'x', "X"},
    {'z', "Z"},
    {'/', "/"},
    {'\\', "\\"},
}};

/// The most cells the mod options' snap radii go up to.
inline constexpr int32_t most_snap_radius = 9;

/// The settings a mod's display rules let the player change (its options
/// dialog, ui.options-dialog), as the mod options' sections show them. The
/// game keeps them with the mod's own settings, not with these; a dialog
/// opened for the engine's settings leaves them as they are.
struct ModOptions {
    uint32_t snap_override_key{}; ///< SDL key code held to stop a click snapping
    uint32_t autoclick_key{};     ///< SDL key code held to lay lines and rings
    uint32_t rotate_build_key{};  ///< SDL key code that turns a building
    /// Patrolling builders under Hold position, Maneuver and Roam: 0 reclaim
    /// only, 1 both, 2 assist only.
    std::array<uint8_t, 3> patrol{};
    /// Guarding builders under Hold position, Maneuver and Roam: 0 stay, 1
    /// as the game does, 2 scatter.
    std::array<uint8_t, 3> guard{};
    int32_t mex_snap_radius{};   ///< cells, 0 to mex_snap_most
    int32_t wreck_snap_radius{}; ///< cells, 0 to wreck_snap_most
    int32_t mex_snap_most{};     ///< the mod's most; the player cannot change it
    int32_t wreck_snap_most{};   ///< the mod's most; the player cannot change it
    bool optimize_dt_rows{};     ///< 2x2 lines lay out as a staggered double row
    bool full_rings{};           ///< rings include their corner places
    bool chat_backdrop{};        ///< chat lines get a dark backdrop
    uint8_t panel_background{};  ///< 0 none, 1 text, 2 solid

    friend bool operator==(const ModOptions&, const ModOptions&) = default;
};

/// Writes the three key sliders: snap override, then line build, then rotate.
///
/// @param[in,out] options the dialog's settings
/// @param snap_code the snap override slider's key code
/// @param line_code the line build slider's key code
/// @param rotate_code the rotate slider's key code
inline void set_mod_option_keys(
    ModOptions& options, uint32_t snap_code, uint32_t line_code, uint32_t rotate_code
) noexcept {
    options.snap_override_key = snap_code;
    options.autoclick_key = line_code;
    options.rotate_build_key = rotate_code;
}

/// Returns the three key sliders, in the order set_mod_option_keys writes them.
///
/// @param options the dialog's settings
/// @return snap override, line build and rotate
[[nodiscard]] inline std::array<uint32_t, 3> mod_option_keys(const ModOptions& options) noexcept {
    return {options.snap_override_key, options.autoclick_key, options.rotate_build_key};
}

/// Hardware acceleration: how much of each frame the graphics card takes
/// on. The processor still draws every pixel the game decides at Off and
/// Basic.
enum class HardwareAcceleration : uint8_t {
    off,   ///< the processor draws and scales every frame, as without the setting
    basic, ///< the graphics card scales and composes the frames, where it is able to
    /// The graphics card also draws the battlefield. Where it cannot, Basic
    /// draws instead and the status says why: the game cannot save its
    /// files, there is too little memory, the card lacks a feature Full
    /// needs, or Full stopped in this run or failed before on the driver;
    /// a shared game or a replay takes Full from the next game.
    full,
};

/// The levels of hardware acceleration, from the least the graphics card
/// takes on to the most.
inline constexpr std::array<HardwareAcceleration, 3> hardware_acceleration_levels{
    HardwareAcceleration::off,
    HardwareAcceleration::basic,
    HardwareAcceleration::full,
};

/// The renderer: what draws the game and presents its frames. Each presents
/// at one level of HardwareAcceleration (RendererInfo::acceleration), and
/// renderer_info tells what it can do.
enum class Renderer : uint8_t {
    software,    ///< the processor draws and scales every frame (Off)
    hardware_2d, ///< the graphics card scales and composes the frames (Basic)
    /// The graphics card draws the battlefield, and the turned 3D view
    /// placed on the graphics card.
    full_3d,
};

/// What a renderer can do. One claim for each field, written once as the
/// seam's capabilities: the card, the battlefield on the card, the turned
/// view, that view placed on the card, the effects, and, on their own,
/// depth, programmable materials and heat distortion.
using RendererCapabilities = oa::present::renderer::Capabilities;

/// A renderer as the preferences, the command line and the Graphics page
/// name it, what it can do, and what takes over when it cannot start.
struct RendererInfo {
    Renderer renderer{};
    /// The word the preferences and --renderer keep it as.
    std::string_view word;
    /// Its name on the Graphics page, in English (the interface words
    /// translate it).
    std::string_view caption;
    /// The level of hardware acceleration it presents with.
    HardwareAcceleration acceleration{};
    RendererCapabilities can;
    /// The renderer the game uses when this one cannot start or fails;
    /// nothing for Software, which always can.
    std::optional<Renderer> fallback;
};

/// Every renderer, in the order of Renderer and of the Graphics page.
inline constexpr std::array<RendererInfo, 3> renderer_table{{
    {Renderer::software,
     "software",
     "Software",
     HardwareAcceleration::off,
     {.replacement_models = true},
     std::nullopt},
    {Renderer::hardware_2d,
     "hardware-2d",
     "Hardware 2D",
     HardwareAcceleration::basic,
     {.uses_card = true, .replacement_models = true},
     Renderer::software},
    {Renderer::full_3d,
     "full-3d",
     "Full 3D",
     HardwareAcceleration::full,
     {.uses_card = true,
      .draws_on_card = true,
      .turned_view = true,
      .turned_on_card = true,
      .effects = true,
      .depth_buffers = true,
      .programmable_materials = true,
      .heat_distortion = true,
      .replacement_models = true},
     Renderer::hardware_2d},
}};

// renderer_info finds an entry by its renderer's number, and each fallback
// lies lower in the order, so that a fall ends at Software.
static_assert([] {
    for (std::size_t index = 0; index < renderer_table.size(); ++index) {
        const RendererInfo& info = renderer_table[index];
        if (static_cast<std::size_t>(info.renderer) != index)
            return false;
        if (info.fallback ? static_cast<std::size_t>(*info.fallback) >= index : index != 0)
            return false;
    }
    return true;
}());

/// The renderers, in the order the Graphics page offers them.
inline constexpr std::array<Renderer, 3> renderers{
    Renderer::software,
    Renderer::hardware_2d,
    Renderer::full_3d,
};

/// Returns what a renderer is and can do.
///
/// @param renderer the renderer
/// @return its entry in renderer_table
[[nodiscard]] constexpr const RendererInfo& renderer_info(Renderer renderer) noexcept {
    return renderer_table[static_cast<std::size_t>(renderer)];
}

/// Returns the renderer a game shows and draws with for a stored choice.
///
/// @param renderer the renderer stored
/// @param offered the renderers the game offers
/// @return the renderer where the game offers it, else Full 3D
[[nodiscard]] constexpr Renderer
shown_renderer(Renderer renderer, std::span<const Renderer> offered) noexcept {
    for (const Renderer candidate : offered)
        if (candidate == renderer)
            return renderer;
    return Renderer::full_3d;
}

/// Returns the renderer a level of hardware acceleration stood for before
/// the renderer setting: the stored setting, and the --hardware-acceleration
/// flags, read so.
///
/// @param level the level
/// @return Software for Off, Hardware 2D for Basic, Full 3D for Full
[[nodiscard]] constexpr Renderer renderer_for(HardwareAcceleration level) noexcept {
    switch (level) {
    case HardwareAcceleration::off:
        return Renderer::software;
    case HardwareAcceleration::basic:
        return Renderer::hardware_2d;
    case HardwareAcceleration::full:
        return Renderer::full_3d;
    }
    return Renderer::software;
}

/// Returns the word the preferences and --renderer keep a renderer as.
///
/// @param renderer the renderer
/// @return "software", "hardware-2d" or "full-3d"
[[nodiscard]] constexpr std::string_view renderer_text(Renderer renderer) noexcept {
    return renderer_info(renderer).word;
}

/// Returns the renderer a word names.
///
/// @param text the word, in lower case as renderer_text gives it
/// @return the renderer; nothing for any other text
[[nodiscard]] constexpr std::optional<Renderer> renderer_from_text(std::string_view text) noexcept {
    for (const RendererInfo& info : renderer_table)
        if (info.word == text)
            return info.renderer;
    return std::nullopt;
}

/// A renderer the game had and has no more: the word the preferences and
/// --renderer kept it as, and the renderer that draws in its place.
struct RetiredRenderer {
    std::string_view word; ///< as renderer_text gave it
    Renderer now{};        ///< the renderer its word reads as
    /// What a player who had chosen it is told once, in English (the
    /// interface words translate it).
    std::string_view notice;
};

/// Legacy 3D, which drew the turned view with its models placed by the
/// processor. Full 3D draws everything it drew.
inline constexpr RetiredRenderer legacy_3d_retired{
    "legacy-3d",
    Renderer::full_3d,
    "Legacy 3D is now Full 3D, which draws everything Legacy 3D drew. You can choose another "
    "renderer under Graphics in the OA settings."
};

/// Returns the retired renderer a word names.
///
/// @param text the word, in lower case as the preferences keep it
/// @return the retired renderer; null for any other text, the words of
///     renderer_table among them
[[nodiscard]] constexpr const RetiredRenderer* retired_renderer(std::string_view text) noexcept {
    return text == legacy_3d_retired.word ? &legacy_3d_retired : nullptr;
}

/// Which graphics card the game asks the system for, from the next start.
enum class GraphicsCard : uint8_t {
    automatic,        ///< the system's choice, as without the setting
    power_saving,     ///< the card that uses the least power: the built-in one
    high_performance, ///< the fastest card: the separate one
};

/// The graphics card choices, in the order the Graphics page offers them.
inline constexpr std::array<GraphicsCard, 3> graphics_cards{
    GraphicsCard::automatic,
    GraphicsCard::power_saving,
    GraphicsCard::high_performance,
};

/// Returns the word the preferences keep a graphics card choice as.
///
/// @param card the choice
/// @return "automatic", "power-saving" or "high-performance"
[[nodiscard]] constexpr std::string_view graphics_card_text(GraphicsCard card) noexcept {
    switch (card) {
    case GraphicsCard::automatic:
        return "automatic";
    case GraphicsCard::power_saving:
        return "power-saving";
    case GraphicsCard::high_performance:
        return "high-performance";
    }
    return {};
}

/// Returns the graphics card choice a word names.
///
/// @param text the word, in lower case as graphics_card_text gives it
/// @return the choice; nothing for any other text
[[nodiscard]] constexpr std::optional<GraphicsCard>
graphics_card_from_text(std::string_view text) noexcept {
    for (const GraphicsCard card : graphics_cards)
        if (graphics_card_text(card) == text)
            return card;
    return std::nullopt;
}

/// Menu scaling: how the menus and the other screens the game draws at
/// 640x480 are enlarged to the window.
enum class MenuScaling : uint8_t {
    /// As large as the window holds, each of the screen's pixels as wide as
    /// the next: where the graphics card has the pixel-art filter, the edge
    /// between two of them blends over at most one column of the window;
    /// elsewhere as unfiltered.
    sharp,
    /// The largest whole number of window pixels to each of the screen's
    /// pixels that the window holds, the rest of the window black; as sharp
    /// in a window smaller than 640x480.
    whole_steps,
    /// As large as the window holds, each of the screen's pixels repeated
    /// over the window's pixels it covers, as without the setting.
    unfiltered,
};

/// The ways of Menu scaling, in the order the dialog offers them.
inline constexpr std::array<MenuScaling, 3> menu_scaling_choices{
    MenuScaling::sharp,
    MenuScaling::whole_steps,
    MenuScaling::unfiltered,
};

/// Interface size: how large Open Annihilation's own screens (Settings, its
/// notices and its prompts) are drawn outside a match. A size the window
/// cannot hold the smallest layout at is drawn at the largest whole step
/// that holds it.
enum class InterfaceSize : uint8_t {
    /// The window's own size: its height over 720, the nearest step, and
    /// never below the display's density. While the modern fonts are on and
    /// opened the steps include 150% (1x below 900 lines, 150% from 900, 2x
    /// from 1260); otherwise they are whole steps (1x below 1080, 2x from
    /// 1080). The OA layer passes that to the kit as 0 or
    /// kit::auto_with_fraction_percent (interface_size_percent is 0 either way)
    automatic,
    size_100, ///< one window pixel a point
    /// One and a half window pixels a point, drawn in the modern fonts: it
    /// is offered, and kept, only while Use modern fonts for game text is On
    /// (interface_size_with_fonts), as the game's own fonts take whole steps
    size_150,
    size_200, ///< two window pixels a point
    size_300, ///< three window pixels a point
    size_400, ///< four window pixels a point
};

/// The Interface sizes, in the order the dialog offers them; it offers
/// size_150 only while it shows Use modern fonts for game text On.
inline constexpr std::array<InterfaceSize, 6> interface_size_choices{
    InterfaceSize::automatic,
    InterfaceSize::size_100,
    InterfaceSize::size_150,
    InterfaceSize::size_200,
    InterfaceSize::size_300,
    InterfaceSize::size_400,
};

/// Returns the Interface size a choice is while Use modern fonts for game
/// text is On or Off: 150% is drawn in the modern fonts, so with them Off it
/// is 100%; every other size is itself.
///
/// @param size the Interface size chosen
/// @param modern_fonts Use modern fonts for game text is On
/// @return the size
[[nodiscard]] constexpr InterfaceSize
interface_size_with_fonts(InterfaceSize size, bool modern_fonts) noexcept {
    return size == InterfaceSize::size_150 && !modern_fonts ? InterfaceSize::size_100 : size;
}

/// Returns the scale an Interface size chooses, as the OA layer takes it
/// (oa::ui::kit::layer_viewport).
///
/// @param size the Interface size
/// @return the scale in percent: 100, 150, 200, 300 or 400; 0 for Auto
[[nodiscard]] constexpr int32_t interface_size_percent(InterfaceSize size) noexcept {
    switch (size) {
    case InterfaceSize::size_100:
        return 100;
    case InterfaceSize::size_150:
        return 150;
    case InterfaceSize::size_200:
        return 200;
    case InterfaceSize::size_300:
        return 300;
    case InterfaceSize::size_400:
        return 400;
    case InterfaceSize::automatic:
        break;
    }
    return 0;
}

/// Cursor size: how large the game's cursor is drawn, as a multiple of its
/// sprite's own size. The sprite's hot spot stays on the pointer's point at
/// every size. 100% is the original game's, and the original game's screens
/// and matches are drawn as they were at that size.
enum class CursorSize : uint8_t {
    size_100, ///< the sprite's own size
    size_150, ///< one and a half times
    size_200, ///< twice
    size_300, ///< three times
    size_400, ///< four times
};

/// The Cursor sizes, in the order the dialog offers them.
inline constexpr std::array<CursorSize, 5> cursor_size_choices{
    CursorSize::size_100,
    CursorSize::size_150,
    CursorSize::size_200,
    CursorSize::size_300,
    CursorSize::size_400,
};

/// Returns the scale a Cursor size draws the cursor at.
///
/// @param size the Cursor size
/// @return the scale in percent: 100, 150, 200, 300 or 400
[[nodiscard]] constexpr int32_t cursor_size_percent(CursorSize size) noexcept {
    switch (size) {
    case CursorSize::size_100:
        break;
    case CursorSize::size_150:
        return 150;
    case CursorSize::size_200:
        return 200;
    case CursorSize::size_300:
        return 300;
    case CursorSize::size_400:
        return 400;
    }
    return 100;
}

/// Explosion flash: how strongly the flash of each explosion lights the
/// battlefield under it.
enum class ExplosionFlash : uint8_t {
    off,     ///< no flash is drawn
    reduced, ///< at half its light: about one and a half times as bright at the centre
    full,    ///< as 3.1c draws it: about twice as bright at the centre
};

/// The levels of Explosion flash, in the order the dialog offers them.
inline constexpr std::array<ExplosionFlash, 3> explosion_flash_choices{
    ExplosionFlash::off,
    ExplosionFlash::reduced,
    ExplosionFlash::full,
};

/// Returns how strongly explosions' flashes are drawn: the lower of the
/// player's Explosion flash setting and the level a profile's display rules
/// design them at (ui.explosion-flash), so that a player can always reduce
/// the flash or turn it off whatever the mod asks, and a mod can reduce it
/// but never draw it above the player's choice.
///
/// @param ui the profile's display rules; the game's full flash without the hack
/// @param player the player's Explosion flash setting
/// @return the level drawn
[[nodiscard]] ExplosionFlash
explosion_flash_drawn(const oa::data::mod_profile::UiRules& ui, ExplosionFlash player) noexcept;

/// Fog of War: how the edges of the fog are drawn where the graphics card
/// draws the battlefield (Hardware acceleration Full). Where the processor
/// draws it, the fog is always drawn as the game drew it. Either way it
/// changes only what the frames show, never what any player can see.
enum class FogOfWar : uint8_t {
    /// as the game drew it: black and greyed ground with hard edges that
    /// step from sight cell to sight cell, through the game's own fog tiles
    /// with their dithered fringe
    classic,
    /// soft edges that fade across each sight cell
    smooth,
};

/// The ways of Fog of War, in the order the dialog offers them.
inline constexpr std::array<FogOfWar, 2> fog_of_war_choices{
    FogOfWar::classic,
    FogOfWar::smooth,
};

/// Zoomed out units: how the battlefield's units are drawn farther out than
/// After zoom.
enum class ZoomedOutUnits : uint8_t {
    rendered, ///< as at any zoom: each unit's model, as far out as the view goes
    dots,     ///< each unit a dot of its owner's colour, framed while selected
    icons,    ///< each unit an icon of its kind; offered, not yet chosen
};

/// The ways of Zoomed out units, in the order the dialog's strip shows them.
inline constexpr std::array<ZoomedOutUnits, 3> zoomed_out_units_choices{
    ZoomedOutUnits::rendered,
    ZoomedOutUnits::dots,
    ZoomedOutUnits::icons,
};

/// The ways of Zoomed out units a player may choose, from the strip's left:
/// Icons is shown, but cannot be chosen yet.
inline constexpr std::size_t offered_zoomed_out_units = 2;

/// Window edge: whether a window keeps the pointer while a match's
/// battlefield shows, so the view edge-scrolls. Full screen holds the
/// pointer either way.
enum class WindowEdge : uint8_t {
    /// the pointer cannot leave the window while the battlefield shows and
    /// the window has the focus
    capture,
    sticky, ///< the pointer rests on the edge until a firm push lets it go
    free,   ///< the pointer leaves a window's edge, as before
};

/// The ways of Window edge, in the order the dialog offers them.
inline constexpr std::array<WindowEdge, 3> window_edge_choices{
    WindowEdge::capture,
    WindowEdge::sticky,
    WindowEdge::free,
};

/// Group keys centre the view: when a group's key, which always selects the
/// group, also moves the view to it.
enum class GroupKeysCentre : uint8_t {
    /// the second of two presses of the key within the double-press time
    double_press,
    never, ///< no press moves the view
    /// a press moves the view when the group is already exactly the selection,
    /// however long after the last press: what 0.8.6 did
    every_press,
};

/// The ways of Group keys centre the view, in the order the dialog offers
/// them.
inline constexpr std::array<GroupKeysCentre, 3> group_keys_centre_choices{
    GroupKeysCentre::double_press,
    GroupKeysCentre::never,
    GroupKeysCentre::every_press,
};

/// Double-click selects: which units of the clicked unit's type a
/// double-click on one of the player's units selects.
enum class DoubleClickSelects : uint8_t {
    /// those on screen: the player's units of the type the view shows
    on_screen,
    /// those on the whole map, as 3.1c's double-click does
    on_map,
};

/// The ways of Double-click selects, in the order the dialog offers them.
inline constexpr std::array<DoubleClickSelects, 2> double_click_selects_choices{
    DoubleClickSelects::on_screen,
    DoubleClickSelects::on_map,
};

/// When the window loses focus: what a game played alone on this machine, a
/// campaign mission or a skirmish against computer players, does while the
/// window does not have the focus.
enum class FocusLost : uint8_t {
    /// it pauses, and goes on a moment after the window has the focus again
    pause_single_player,
    /// it plays on while the window is away
    keep_playing,
};

/// The ways of When the window loses focus, in the order the dialog offers
/// them.
inline constexpr std::array<FocusLost, 2> focus_lost_choices{
    FocusLost::pause_single_player,
    FocusLost::keep_playing,
};

/// Edge stickiness's lowest value, in tenths: 0.0, a sticky edge that never
/// holds.
inline constexpr uint32_t lowest_edge_stickiness = 0;
/// Edge stickiness's highest value, in tenths: 5.0, five times as firm as
/// 1.0.
inline constexpr uint32_t highest_edge_stickiness = 50;
/// Edge stickiness's slider steps, in tenths: 0.1.
inline constexpr uint32_t edge_stickiness_step = 1;
/// Edge stickiness's default, in tenths: 1.0.
inline constexpr uint32_t default_edge_stickiness = 10;
/// Tenths in one whole level of Edge stickiness.
inline constexpr uint32_t edge_stickiness_per_level = 10;
static_assert(
    default_edge_stickiness >= lowest_edge_stickiness &&
        default_edge_stickiness <= highest_edge_stickiness,
    "Edge stickiness's default lies on its slider"
);

/// Returns Edge stickiness as the slider and the preferences show it: one
/// decimal, as "1.0" or "2.5".
///
/// @param tenths the level in tenths
/// @return the text
[[nodiscard]] std::string edge_stickiness_text(uint32_t tenths);

/// Reads Edge stickiness from its stored text: a decimal number with at
/// most one sign, digits and a point, as "1.0", "2.5", "3" or "0.25".
///
/// @param text the stored text
/// @return the level in tenths, rounded to the nearest tenth (a half rounds
///     up) and held to lowest_edge_stickiness to highest_edge_stickiness;
///     nothing for any other text
[[nodiscard]] std::optional<uint32_t> edge_stickiness_from_text(std::string_view text) noexcept;

/// Window frame: when the game's window shows its title bar and borders.
/// Full screen has none either way.
enum class WindowFrame : uint8_t {
    /// hidden while a game is played; shown while the game menu or a panel
    /// it opens is over the game, and on every other screen
    hidden_in_play,
    always_shown, ///< shown on every screen, as the window system draws them
};

/// The ways of Window frame, in the order the dialog offers them.
inline constexpr std::array<WindowFrame, 2> window_frame_choices{
    WindowFrame::hidden_in_play,
    WindowFrame::always_shown,
};

/// Window size: the size class Open Annihilation's own windows (Settings,
/// the Library, the key editor, the pickers) are laid out at.
enum class WindowSize : uint8_t {
    /// the largest class whose Settings dialog fits the window with room
    /// round it
    automatic,
    compact, ///< Compact, wherever its dialog fits
    regular, ///< Regular where its dialog fits whole, else the largest that does
    large,   ///< Large where its dialog fits whole, else the largest that does
};

/// The Window sizes, in the order the dialog offers them.
inline constexpr std::array<WindowSize, 4> window_size_choices{
    WindowSize::automatic,
    WindowSize::compact,
    WindowSize::regular,
    WindowSize::large,
};

/// Look: the letters Open Annihilation's own screens and overlays are drawn
/// in. The 3.1c game's own screens keep the game's fonts either way.
enum class Look : uint8_t {
    /// Barlow and Barlow Condensed at the kit's type scale, the bundled
    /// sans faces drawing what Barlow lacks
    modern,
    classic, ///< the game's own two bitmap fonts
};

/// The Looks, in the order the dialog offers them.
inline constexpr std::array<Look, 2> look_choices{
    Look::modern,
    Look::classic,
};

/// After zoom: the zoom farther out than which Zoomed out units applies,
/// from projected unit size or as a share of normal size.
enum class ZoomedOutAfter : uint8_t {
    one_half,          ///< farther out than 1/2
    one_third,         ///< than 1/3
    one_quarter,       ///< than 1/4
    one_sixth,         ///< than 1/6
    one_eighth,        ///< than 1/8
    one_twelfth,       ///< than 1/12
    one_sixteenth,     ///< than 1/16
    normal_size,       ///< than normal size
    twice_normal_size, ///< than twice normal size
    unit_size,         ///< when the average model is less than 20% larger than a dot
};

/// The After zoom choices, in the order the dialog offers them.
inline constexpr std::array<ZoomedOutAfter, 10> zoomed_out_afters{
    ZoomedOutAfter::unit_size,
    ZoomedOutAfter::twice_normal_size,
    ZoomedOutAfter::normal_size,
    ZoomedOutAfter::one_half,
    ZoomedOutAfter::one_third,
    ZoomedOutAfter::one_quarter,
    ZoomedOutAfter::one_sixth,
    ZoomedOutAfter::one_eighth,
    ZoomedOutAfter::one_twelfth,
    ZoomedOutAfter::one_sixteenth,
};

/// Returns the zoom a fixed After zoom choice stands for.
///
/// Unit size is evaluated by the view; where no model sizes are available,
/// its fallback is one sixth of normal size.
///
/// @param after the choice
/// @return screen pixels per map pixel: Zoomed out units applies below it
[[nodiscard]] constexpr float zoomed_out_zoom(ZoomedOutAfter after) noexcept {
    switch (after) {
    case ZoomedOutAfter::normal_size:
        return 1.0F;
    case ZoomedOutAfter::twice_normal_size:
        return 2.0F;
    case ZoomedOutAfter::one_half:
        return 1.0F / 2.0F;
    case ZoomedOutAfter::one_third:
        return 1.0F / 3.0F;
    case ZoomedOutAfter::one_quarter:
        return 1.0F / 4.0F;
    case ZoomedOutAfter::one_sixth:
    case ZoomedOutAfter::unit_size:
        return 1.0F / 6.0F;
    case ZoomedOutAfter::one_eighth:
        return 1.0F / 8.0F;
    case ZoomedOutAfter::one_twelfth:
        return 1.0F / 12.0F;
    case ZoomedOutAfter::one_sixteenth:
        return 1.0F / 16.0F;
    }
    return 1.0F / 6.0F;
}

/// What a one-finger drag on the battlefield does (the Touch section's One-finger drag).
enum class TouchDrag : uint8_t {
    automatic, ///< a selection box on a tablet, scrolling on a phone
    box,       ///< a selection box
    scroll,    ///< the map follows the finger
};

/// Whether QUEUE, ADD and x5 stay on after use (the Touch section's QUEUE and ADD).
enum class TouchLatches : uint8_t {
    stay_on,    ///< a latched control stays on until tapped again
    one_action, ///< a latched control turns off after the first action that uses it
};

/// The shortest hold delay of the touch controls, in milliseconds.
inline constexpr uint32_t lowest_touch_hold_ms = 250;
/// The longest hold delay of the touch controls, in milliseconds.
inline constexpr uint32_t highest_touch_hold_ms = 700;
/// The hold delay's step, in milliseconds.
inline constexpr uint32_t touch_hold_step_ms = 50;
/// The hold delay of the touch controls when the player has chosen none, in milliseconds.
inline constexpr uint32_t default_touch_hold_ms = 350;
static_assert(
    (highest_touch_hold_ms - lowest_touch_hold_ms) % touch_hold_step_ms == 0 &&
        (default_touch_hold_ms - lowest_touch_hold_ms) % touch_hold_step_ms == 0,
    "the hold delay's stops run from its lowest to its highest, its default among them"
);

/// The ways of One-finger drag, in the order the dialog offers them.
inline constexpr std::array<TouchDrag, 3> touch_drag_choices{
    TouchDrag::automatic,
    TouchDrag::box,
    TouchDrag::scroll,
};

/// The ways of QUEUE and ADD, in the order the dialog offers them.
inline constexpr std::array<TouchLatches, 2> touch_latches_choices{
    TouchLatches::stay_on,
    TouchLatches::one_action,
};

/// The touch layer's size on a dense screen (the Touch and Controller sections' Control size).
enum class ControlSize : uint8_t {
    standard, ///< the touch layer's own sizes
    large,    ///< a quarter larger
    larger,   ///< half as large again
};

/// The Control sizes, in the order the dialog offers them.
inline constexpr std::array<ControlSize, 3> control_size_choices{
    ControlSize::standard,
    ControlSize::large,
    ControlSize::larger,
};

/// Maximum zoom out: how far out the battlefield's view zooms. No choice but
/// Automatic zooms out past the point where the whole map fits the view.
enum class ZoomOutLimit : uint8_t {
    /// As far as the drawing allows: a sixth of normal size while the
    /// graphics card draws the battlefield (Full), a half otherwise.
    automatic,
    whole_map,         ///< until the whole map fits the view
    one_thirty_second, ///< to 1/32 of normal size
    one_sixteenth,     ///< to 1/16
    one_eighth,        ///< to 1/8
    one_quarter,       ///< to 1/4
    one_half,          ///< to 1/2
};

/// The Maximum zoom out choices, in the order the dialog offers them.
inline constexpr std::array<ZoomOutLimit, 7> zoom_out_limits{
    ZoomOutLimit::automatic,
    ZoomOutLimit::whole_map,
    ZoomOutLimit::one_thirty_second,
    ZoomOutLimit::one_sixteenth,
    ZoomOutLimit::one_eighth,
    ZoomOutLimit::one_quarter,
    ZoomOutLimit::one_half,
};

/// Returns the share of normal size a Maximum zoom out choice stops at.
///
/// @param limit the choice
/// @return screen pixels per map pixel: 1/32 to 1/2 for a share, 0 for
///     Whole map, which only the whole map's fit stops; nothing for
///     Automatic, which the drawing decides
[[nodiscard]] constexpr std::optional<float> zoom_out_share(ZoomOutLimit limit) noexcept {
    switch (limit) {
    case ZoomOutLimit::automatic:
        return std::nullopt;
    case ZoomOutLimit::whole_map:
        return 0.0F;
    case ZoomOutLimit::one_thirty_second:
        return 1.0F / 32.0F;
    case ZoomOutLimit::one_sixteenth:
        return 1.0F / 16.0F;
    case ZoomOutLimit::one_eighth:
        return 1.0F / 8.0F;
    case ZoomOutLimit::one_quarter:
        return 1.0F / 4.0F;
    case ZoomOutLimit::one_half:
        return 1.0F / 2.0F;
    }
    return std::nullopt;
}

/// Maximum zoom in: how far in the battlefield's view zooms, in times
/// normal size.
enum class ZoomInLimit : uint8_t {
    none = 1,        ///< never past normal size
    twice = 2,       ///< to 2x normal size
    three_times = 3, ///< to 3x
    four_times = 4,  ///< to 4x
};

/// The Maximum zoom in choices, in the order the dialog offers them.
inline constexpr std::array<ZoomInLimit, 4> zoom_in_limits{
    ZoomInLimit::none,
    ZoomInLimit::twice,
    ZoomInLimit::three_times,
    ZoomInLimit::four_times,
};

/// Returns the zoom a Maximum zoom in choice stops at.
///
/// @param limit the choice
/// @return screen pixels per map pixel: 1, 2, 3 or 4
[[nodiscard]] constexpr float closest_zoom(ZoomInLimit limit) noexcept {
    return static_cast<float>(static_cast<uint8_t>(limit));
}

/// View past the map's edge: how much of the battlefield the view may show
/// past the map's edges.
enum class ViewPastMapEdge : uint8_t {
    off,         ///< none: the view stays on the map, as 3.1c's does
    one_quarter, ///< up to a quarter of the battlefield
    one_half,    ///< up to half of it: the map's edge reaches its middle
};

/// The View past the map's edge choices, in the order the dialog offers them.
inline constexpr std::array<ViewPastMapEdge, 3> view_past_map_edge_choices{
    ViewPastMapEdge::off,
    ViewPastMapEdge::one_quarter,
    ViewPastMapEdge::one_half,
};

/// Returns the share of the battlefield a View past the map's edge choice
/// lets the view show past each of the map's edges.
///
/// @param limit the choice
/// @return 0, 0.25 or 0.5
[[nodiscard]] constexpr double past_map_edge_share(ViewPastMapEdge limit) noexcept {
    switch (limit) {
    case ViewPastMapEdge::off:
        return 0.0;
    case ViewPastMapEdge::one_quarter:
        return 0.25;
    case ViewPastMapEdge::one_half:
        return 0.5;
    }
    return 0.5;
}

/// The Control size a Steam Deck starts with: its screen is small and dense,
/// so the touch controls come close to a tablet's in size.
inline constexpr ControlSize steam_deck_control_size = ControlSize::larger;

/// Returns the points scale of a Control size.
///
/// @param size the Control size
/// @return 1, 1.25 or 1.5
[[nodiscard]] float control_size_scale(ControlSize size) noexcept;

/// Returns a hold delay as the setting keeps it: held to its range and put
/// on its nearest stop.
///
/// @param milliseconds the delay, in milliseconds
/// @return lowest_touch_hold_ms to highest_touch_hold_ms, a whole number of
///     touch_hold_step_ms above the lowest; half a step rounds up
[[nodiscard]] constexpr uint32_t snapped_touch_hold_ms(int64_t milliseconds) noexcept {
    const int64_t lowest = lowest_touch_hold_ms;
    const int64_t highest = highest_touch_hold_ms;
    const int64_t step = touch_hold_step_ms;
    const int64_t held = milliseconds < lowest    ? lowest
                         : milliseconds > highest ? highest
                                                  : milliseconds;
    return static_cast<uint32_t>(lowest + (held - lowest + step / 2) / step * step);
}

/// When Open Annihilation looks for new content and updates. It never
/// installs anything until the player says so.
enum class ContentCheck : uint8_t {
    automatically,      ///< at start and when the Library opens
    when_library_opens, ///< only when the Library opens
    never,              ///< only when the player asks
};

/// When Open Annihilation looks for a new release of itself. It never
/// installs one until the player says so. The stored words are the existing
/// preference's: automatically, when-asked, never.
enum class UpdateCheck : uint8_t {
    automatically, ///< at every start, and every hour while the game runs
    when_asked,    ///< only when the player asks
    never,         ///< the player asks, and CHECK NOW is not offered
};

/// How a downloaded release is installed. The stored words are the update
/// centre's own: ask, when-i-quit.
enum class UpdateInstall : uint8_t {
    ask,         ///< the ready prompt asks each time
    when_i_quit, ///< a ready release installs the next time the game quits
};

/// Which feed the check for a new release reads. The stored words are the
/// channels' own names: stable, testing.
enum class UpdateChannel : uint8_t {
    stable,  ///< the release every player gets
    testing, ///< a release before players get it, which may be unfinished
};

/// The channels of Update channel, in the order the dialog offers them.
inline constexpr std::array<UpdateChannel, 2> update_channel_choices{
    UpdateChannel::stable,
    UpdateChannel::testing,
};

/// How long the replays the game recorded are kept. The stored words are
/// the durations' own: 30-days, 90-days, 1-year, forever. A replay the player
/// marked Keep stays until the player deletes it, whatever this says.
enum class ReplayKeep : uint8_t {
    thirty_days, ///< 30 days, the default
    ninety_days, ///< 90 days
    one_year,    ///< a year
    forever,     ///< until the player deletes them
};

/// The choices of Keep replays for, in the order the dialog offers them.
inline constexpr std::array<ReplayKeep, 4> replay_keep_choices{
    ReplayKeep::thirty_days,
    ReplayKeep::ninety_days,
    ReplayKeep::one_year,
    ReplayKeep::forever,
};

/// Coloured weapon lighting's percent with Hardware acceleration Full where
/// the preferences store none (default_effect_intensity).
inline constexpr uint32_t default_weapon_lighting = 20;
/// Nanolathe glow's percent with Hardware acceleration Full where the
/// preferences store none.
inline constexpr uint32_t default_nanolathe_lighting = 20;
/// Wreck glow's percent with Hardware acceleration Full where the
/// preferences store none.
inline constexpr uint32_t default_wreck_glow = 30;
/// Heat distortion's percent with Hardware acceleration Full where the
/// preferences store none.
inline constexpr uint32_t default_heat_distortion = 40;
/// Water ripples' percent where the preferences store none, at every
/// Hardware acceleration.
inline constexpr uint32_t default_water_ripples = 60;
/// Coastal waves' percent where the preferences store none.
inline constexpr uint32_t default_coastal_waves = 30;
/// Underwater shimmer's percent where the preferences store none.
inline constexpr uint32_t default_underwater_shimmer = 100;
/// Naval reflections' percent where the preferences store none.
inline constexpr uint32_t default_naval_reflections = 100;

/// Which mouse button, held, opens the order wheel. Off leaves the buttons as they are.
enum class OrderWheel : uint8_t {
    off,         ///< a click and a drag do what they do today
    hold_right,  ///< holding the right button opens the wheel
    hold_middle, ///< holding the middle button opens the wheel
};

/// How this machine draws player colours. Off is the game's own set.
/// The values match oa::present::colour_vision::Mode.
enum class ColourVision : uint8_t {
    off,           ///< the game's own colours
    protanopia,    ///< red-weak
    deuteranopia,  ///< green-weak
    tritanopia,    ///< blue-weak
    achromatopsia, ///< no colour; shape cues stay on
};

/// When the screen reader attaches. The values match
/// oa::platform::screen_reader::Preference. Absent, and any text other than
/// on and off, is automatic.
enum class ScreenReaderMode : uint8_t {
    automatic, ///< while the system says a screen reader is running
    on,        ///< also with one the system does not report
    off,       ///< never
};

/// Which chat lines are spoken. Absent, and any text other than off and
/// pages, is all. The values match oa::platform::screen_reader::SpeakChat.
enum class SpeakChat : uint8_t {
    off,   ///< no chat, whispers or pages
    pages, ///< pages only
    all,   ///< chat, whispers and pages
};

/// The settings, as the dialog shows them and the game puts them in effect.
struct EngineSettings {
    /// Uses the enhanced rules preset from the next game.
    bool enhanced_mode{false};
    /// Path nodes the path search may visit in a game tick, all players
    /// together: base_path_search_nodes times the Pathfinding cycles.
    int32_t path_search_nodes{base_path_search_nodes};
    bool wheel_zoom{true}; ///< the mouse wheel zooms the battlefield
    /// A tapped Shift, Ctrl or Alt applies to the next key or click.
    bool sticky_modifiers{false};
    /// The numpad moves the pointer, clicks, and holds a button.
    bool pointer_keys{false};
    /// Self-destruct, surrender and quitting need the long-press time.
    bool hold_to_confirm{false};
    /// Holding the right or middle button opens the order wheel at the pointer.
    OrderWheel order_wheel{OrderWheel::off};
    /// How far out the battlefield's view zooms, by the wheel, a pinch, the
    /// touch controls or a controller.
    ZoomOutLimit max_zoom_out{ZoomOutLimit::automatic};
    /// How far in the battlefield's view zooms, by the same.
    ZoomInLimit max_zoom_in{ZoomInLimit::four_times};
    /// How much of the battlefield the view may show past the map's edges.
    ViewPastMapEdge view_past_map_edge{ViewPastMapEdge::one_half};
    /// A middle click pans the view towards the pointer until another press.
    bool middle_click_pan{true};
    /// The mouse's drags that pan the turned 3D view move it the other way:
    /// the view goes the way the pointer goes, and the ground the other.
    bool invert_3d_camera_pan{};
    /// The mouse's drags that orbit the turned 3D view turn and tilt it the
    /// other way.
    bool invert_3d_camera_rotation{};
    /// The mouse wheel, and a trackpad's scroll, zoom the battlefield the
    /// other way, in the classic view and the turned one.
    bool invert_mouse_zoom{};
    bool escape_opens_menu{}; ///< Escape with nothing to cancel opens the game menu
    bool switch_alt{};        ///< 3.1c's SwitchAlt: a number key alone selects its group
    /// Single Player shows Play Any Game from the start, not only once the
    /// DRDEATH code has unlocked every mission.
    bool play_any_game{true};
    /// When a group's key moves the view to the group as well as selecting
    /// it. Applies at once.
    GroupKeysCentre group_keys_centre{GroupKeysCentre::double_press};
    /// Which units of its type a double-click on a unit selects: those on
    /// screen or those on the whole map. Applies at once.
    DoubleClickSelects double_click_selects{DoubleClickSelects::on_screen};
    /// What a game played alone does while the window does not have the
    /// focus: it pauses, or plays on. Applies at once.
    FocusLost focus_lost{FocusLost::pause_single_player};
    /// The layout chosen for the mod being played: `same`, or an installed
    /// layout's id. The dialog's host writes it under
    /// open-annihilation.keys.layout.<mod id> as the choice moves. With no
    /// mod it stays `same` and nothing is written.
    std::string key_layout_for_mod{"same"};
    /// Order buttons and build cells show their key. Off until the player
    /// turns it on: the badges are drawn on the 3.1c game's own panel.
    /// Absent in the preferences is off.
    bool show_keys_on_buttons{false};
    /// Volume levels and switches for games with sound controls on this page.
    uint32_t effects_volume{32};
    uint32_t music_volume{64};
    bool music_enabled{true};
    bool unit_speech{true};
    /// Whether a plain left click gives the selection an order.
    bool left_click_orders{true};
    /// Whether a window keeps the pointer while a match's battlefield
    /// shows. Full screen holds the pointer either way.
    WindowEdge window_edge{WindowEdge::capture};
    /// How firmly Sticky holds the pointer at a window's edges, in tenths:
    /// 10 is 1.0. Kept whatever Window edge is.
    uint32_t edge_stickiness{default_edge_stickiness};
    uint16_t unit_limit{default_unit_limit};       ///< units per player, from the next game
    uint32_t max_frame_rate{highest_frame_rate};   ///< frames a second
    AntiAliasing anti_aliasing{AntiAliasing::off}; ///< enhanced anti-aliasing of units
    bool frame_stats{}; ///< the frame and tick times over the battlefield (+stats)
    /// How many seconds of frames the frame statistics' graph shows.
    /// Developer lists it under Show performance statistics; it applies at
    /// once, whatever Developer Mode is.
    FrameGraphSpan frame_graph{FrameGraphSpan::seconds_2};
    TouchDrag touch_drag{TouchDrag::automatic};            ///< One-finger drag
    uint32_t touch_hold_ms{default_touch_hold_ms};         ///< Hold delay, ms
    TouchLatches touch_latches{TouchLatches::stay_on};     ///< QUEUE and ADD
    bool touch_haptics{true};                              ///< Haptics
    bool touch_left_handed{};                              ///< Left-handed layout
    ControlSize touch_control_size{ControlSize::standard}; ///< Control size
    /// Scheme (Controller).
    oa::ui::pad_controls::Scheme pad_scheme{oa::ui::pad_controls::Scheme::trackpads};
    /// Right trackpad (Controller).
    oa::ui::pad_controls::RightTrackpad pad_right_trackpad{
        oa::ui::pad_controls::RightTrackpad::relative
    };
    /// Pointer speed, percent (Controller).
    uint32_t pad_pointer_speed{oa::ui::pad_controls::default_pointer_speed};
    /// Pointer acceleration (Controller).
    oa::ui::pad_controls::Acceleration pad_acceleration{oa::ui::pad_controls::Acceleration::low};
    bool pad_glide{}; ///< Trackpad glide (Controller)
    /// Right stick (Controller).
    oa::ui::pad_controls::RightStick pad_right_stick{
        oa::ui::pad_controls::RightStick::zoom_and_pages
    };
    bool pad_magnetism{true}; ///< Magnetism (stick pointer) (Controller)
    /// Gyro pointer (Controller).
    oa::ui::pad_controls::Gyro pad_gyro{oa::ui::pad_controls::Gyro::off};
    /// Gyro speed, percent (Controller).
    uint32_t pad_gyro_speed{oa::ui::pad_controls::default_gyro_speed};
    /// Haptics (Controller).
    oa::ui::pad_controls::Haptics pad_haptics{oa::ui::pad_controls::Haptics::light};
    /// Button prompts (Controller).
    oa::ui::pad_controls::Prompts pad_prompts{oa::ui::pad_controls::Prompts::automatic};
    bool pad_left_handed{}; ///< Left-handed (Controller)
    /// The game files are kept in the device's backups (only where the platform keeps them).
    bool game_files_backed_up{};
    /// The window's size, and the screen's in full screen, from the next start.
    ScreenSize screen_size{desktop_screen_size};
    /// The renderer, where it is able to start. Change it with
    /// set_renderer, which keeps hardware_acceleration with it.
    Renderer renderer{Renderer::software};
    /// The level of hardware acceleration the renderer presents with,
    /// always renderer_info(renderer).acceleration: it follows renderer,
    /// is never stored, and is kept for the code that asks the level.
    HardwareAcceleration hardware_acceleration{HardwareAcceleration::off};
    /// Which graphics card the game asks the system for, from the next start.
    GraphicsCard graphics_card{GraphicsCard::automatic};
    /// Each frame waits for the display to be ready for it, so that no frame
    /// tears, and the frame rate keeps just below the display's.
    bool vertical_sync{};
    /// Units, their moving and spinning pieces, shots, debris and effects
    /// are drawn part of the way between the game's ticks, so they move
    /// smoothly at every frame rate. Off, every frame draws them where the
    /// latest tick left them, as the game drew them 30 times a second. It
    /// changes only what the frames show, never the game. A game that keeps
    /// its own keys starts Off (default_settings) and stores the choice
    /// under that key, so the shared choice stays On.
    bool smooth_motion{true};
    /// Allows rotating and tilting the battlefield with Full acceleration.
    bool allow_full_3d{true};
    /// Allows angles beyond the range suited to the map artwork.
    bool unlocked_camera{};
    /// Weapon fire, projectiles and impacts light nearby surfaces; percent.
    /// 0 as constructed, where acceleration is Off (default_effect_intensity).
    uint32_t weapon_lighting{};
    /// Nanolathe streams and construction glow intensity, in percent.
    /// 0 as constructed, where acceleration is Off (default_effect_intensity).
    uint32_t nanolathe_lighting{};
    /// Cooling wreck glow intensity, in percent.
    /// 0 as constructed, where acceleration is Off (default_effect_intensity).
    uint32_t wreck_glow{};
    /// Heat distortion strength around hot weapons and wrecks, in percent.
    /// 0 as constructed, where acceleration is Off (default_effect_intensity).
    uint32_t heat_distortion{};
    /// Water ripples intensity, in percent.
    uint32_t water_ripples{default_water_ripples};
    /// Coastal waves intensity, in percent.
    uint32_t coastal_waves{default_coastal_waves};
    /// Underwater shimmer intensity, in percent.
    uint32_t underwater_shimmer{default_underwater_shimmer};
    /// Naval reflections intensity, in percent.
    uint32_t naval_reflections{default_naval_reflections};
    /// The ids of the graphics packs the player turned off, in ascending
    /// order, each once. A pack it does not name is on. It may name a pack
    /// that is no longer installed. Applies at once.
    std::vector<std::string> graphics_packs_off{};

    /// How the menus are enlarged to the window.
    MenuScaling menu_scaling{MenuScaling::sharp};
    /// The window opens at the display's own pixel density, from the next
    /// start: on macOS the Retina resolution, elsewhere the display's scale.
    /// Always on where the platform opens every window so
    /// (Inputs::native_density_windows).
    bool native_density{};
    /// How strongly explosions' flashes light the battlefield; a mod's
    /// profile may hold them lower still (ui.explosion-flash).
    ExplosionFlash explosion_flash{ExplosionFlash::full};
    /// How the fog's edges are drawn while the graphics card draws the
    /// battlefield; the processor's drawing is always Classic.
    FogOfWar fog_of_war{FogOfWar::smooth};
    /// In an Enhanced Mode game, far units are drawn with simpler animated
    /// bodies on the graphics card. Off keeps the full picture. Enhanced
    /// Mode Off draws nothing from it.
    bool lighter_far_units{false};
    /// Units' and wrecks' shadows as Open Annihilation draws them where the
    /// graphics card draws the battlefield (Full): laid on the ground under
    /// everything, overlaps darkening once, an aircraft's with a soft edge.
    /// Off draws each as the game does, with its unit, as the processor
    /// always draws them. It changes only what the frames show.
    bool new_unit_shadows{true};
    /// Shadows from the map's sun on the ground and across other units and
    /// features, where the picture draws the battlefield on the card and
    /// keeps a depth buffer. Off on a light machine, and off when the
    /// picture does not. A stored 0 or 1 wins. It changes only the frame.
    bool sun_shadows{false};
    /// The shader packages of the player's Shaders folder shade units where
    /// the picture runs a pack's shaders (Full 3D). Off opens none of them;
    /// a graphics pack's own shaders come and go with the pack.
    bool shader_packages{true};
    /// How units are drawn farther out than zoomed_out_after: as at any
    /// zoom, or as dots. Never icons, which the dialog shows but does not
    /// offer yet.
    ZoomedOutUnits zoomed_out_units{ZoomedOutUnits::dots};
    /// The model size or zoom farther out than which zoomed_out_units applies.
    ZoomedOutAfter zoomed_out_after{ZoomedOutAfter::unit_size};
    /// When the game's window shows its title bar and borders.
    WindowFrame window_frame{WindowFrame::hidden_in_play};
    /// The size class Open Annihilation's own windows are laid out at. It
    /// takes effect when the dialog's OK is pressed, as Interface size does.
    WindowSize window_size{WindowSize::automatic};
    /// The letters Open Annihilation's own screens and overlays are drawn
    /// in. It applies as it is chosen, the open dialog among them. Modern
    /// with the player's own preferences file (default_settings).
    Look look{Look::classic};
    /// The side column and the top and bottom bars of a game grow with the
    /// window, up to twice the original game's size; off, they keep the
    /// original game's size on every window. The touch controls' layouts
    /// keep their own sizes either way.
    bool hud_scaling{true};
    /// How large Open Annihilation's own screens are drawn outside a match:
    /// the window's Auto scale, or a step the OA layer holds to what fits
    /// the smallest layout in the window; 150% only with modern_fonts On. It
    /// takes effect when the dialog's OK is pressed, and changes no game
    /// text, HUD or menu.
    InterfaceSize interface_size{InterfaceSize::automatic};
    /// 150% is drawn and offered with Use modern fonts for game text Off.
    /// Kingdoms sets this (default_settings, when it keeps its own keys).
    /// It is not stored: the other game still needs the modern fonts for 150%.
    bool interface_half_step{};
    /// How large the game's cursor is drawn, in a match and on every
    /// screen. 100% draws it as the original game does and changes no
    /// screen of it. It applies as it is chosen, the open dialog among
    /// them.
    CursorSize cursor_size{CursorSize::size_100};
    /// The system draws the game's cursor as its own pointer, at the
    /// sprite's own size whatever cursor_size says, rather than the game
    /// drawing it into each frame. Off by default: the game draws it, as the
    /// original game does. It applies as it is switched, the open dialog
    /// among them.
    bool hardware_cursor{false};
    /// The card beside the build picture under the pointer, in both games. It
    /// applies as it is chosen, and the game's own line in the bottom bar or
    /// the help box stays as it is.
    bool build_cards{false};
    /// Game text is drawn in the modern fonts, which hold the letters of
    /// many languages, rather than the game's own 8-bit fonts. On by default
    /// with the player's own preferences file (default_settings).
    bool modern_fonts{};
    bool text_outline{true}; ///< modern text has a dark outline round each letter
    bool text_shadow{true};  ///< modern text casts a dark shadow
    bool text_background{};  ///< each line of modern text is drawn on a shaded box
    /// Multiplayer chat is sent and read as UTF-8, in any language, to the
    /// players' machines that read it, and as the code page with '?' for
    /// the letters it lacks to the others. Off by default; a language pack
    /// that asks for it turns it on while its language is shown. It changes
    /// only how chat lines are written, never the simulation or a saved
    /// game, so players with different settings play together.
    bool unicode_chat{};
    /// The size of game text in the modern fonts, in percent of the game
    /// fonts' sizes, lowest_text_size to highest_text_size; the game's own
    /// fonts keep their sizes.
    int32_t text_size{default_text_size};
    /// The language the game shows its text in: system_choice
    /// (oa/data/languages.hpp) for the operating system's preferred
    /// language, else a known language's tag; English, the game's own,
    /// unless default_settings says otherwise. It changes only what players
    /// read: the simulation, a saved game and what a shared game sends are
    /// the same in every language.
    std::string language{oa::data::languages::english().tag};
    /// The mod folder played from the next start, as an absolute UTF-8 path:
    /// one of Inputs::mod_folders, or a folder the player picked; empty for
    /// none, the game as 3.1c plays it.
    std::string mod_folder;
    /// The folder the player picked with an earlier version's Pick
    /// Folder..., as an absolute UTF-8 path, while it is the mod
    /// (mod_folder); the Library lists it while it is still a folder.
    /// Empty for none.
    std::string picked_mod_folder;
    /// Developer Mode: the player's overrides of the standard hacks
    /// (hack_overrides) are laid over the profile the game plays. Off, the
    /// profile plays as it ships, and the overrides are kept.
    bool developer_mode{};
    /// The player's overrides of the standard hacks of the profile the game
    /// plays, or of the plain 3.1c baseline without a mod: at most one for
    /// each hack, kept under the profile's id (Inputs::profile_id). They
    /// apply while developer_mode is on: a display (view-scope) hack's at
    /// once, a rule (sim-scope) hack's from the next match's start.
    std::vector<oa::data::mod_profile::HackOverride> hack_overrides;
    /// The mod's own options, which only a dialog opened for them changes;
    /// read_settings and write_settings leave them out.
    ModOptions mod_options{};
    /// When Open Annihilation looks for new content and updates. It takes
    /// effect when OK is pressed; Cancel and Restore defaults apply.
    ContentCheck content_check{ContentCheck::automatically};
    /// When Open Annihilation looks for a new release of itself. It takes
    /// effect when OK is pressed, as the check for content does. CHECK NOW
    /// looks at once and does not store this.
    UpdateCheck update_check{UpdateCheck::automatically};
    /// Downloads a found release while the player is in the menus, and
    /// stops during a match. Off unless the preference is 1. It takes
    /// effect when OK is pressed.
    bool update_download{};
    /// How a downloaded release is installed: the ready prompt asks, or it
    /// installs when the game quits. It takes effect when OK is pressed.
    UpdateInstall update_install{UpdateInstall::ask};
    /// Which feed the check for a new release reads: the stable one every
    /// player gets, or the testing one beside it. Developer lists it. It
    /// takes effect when OK is pressed, whatever Developer Mode is.
    UpdateChannel update_channel{UpdateChannel::stable};
    /// The game opens mod packages (.oamod). On unless the preference is the
    /// word off. Windows and Linux register it when OK is pressed. On macOS
    /// the switch shows whether this copy is the default opener, and OK
    /// changes that only when the switch moved. iOS takes the type from the app.
    bool file_type_oamod{true};
    bool file_type_oamap{true};   ///< the game opens map packs (.oamap)
    bool file_type_oalang{true};  ///< the game opens language packs (.oalang)
    bool file_type_oareg{true};   ///< the game opens registry files (.oareg)
    bool file_type_oamut{true};   ///< the game opens mutator packages (.oamut)
    bool file_type_oabrain{true}; ///< the game opens brain packages (.oabrain)
    bool file_type_oakeys{true};  ///< the game opens key layout packages (.oakeys)
    /// The game opens launch files (.oalaunch), which start it in their
    /// battle room, as -c does.
    bool file_type_oalaunch{true};
    /// The game keeps every game it plays as a replay: campaign missions,
    /// skirmish, multiplayer and Boneyards battles. On unless the preference
    /// is the word off. A change applies from the next game.
    bool replays_record{true};
    /// How long the recorded replays are kept. This only holds the choice;
    /// what removes older replays reads it.
    ReplayKeep replays_keep{ReplayKeep::thirty_days};
    /// This copy opens .oademo files, and is offered for .tad files. On
    /// unless the preference is the word off. Windows and Linux register
    /// both when OK is pressed. On macOS the switch shows whether this copy
    /// is the default opener of .oademo, and OK changes that only when the
    /// switch moved. iOS and Android do not list the row.
    bool replays_open_files{true};
    /// How many player rows the skirmish setup shows. The dialog's working
    /// copy of NumSkirmishPlayers: read_settings and write_settings leave it
    /// out, and OK stores it as that one count.
    int32_t skirmish_players{default_skirmish_players};
    /// How long a key is held before it counts, in milliseconds. 0 waits nothing.
    /// A key is never delayed while text is being typed, and a mouse button never is.
    uint32_t slow_keys_ms{0};
    /// How soon a second press of the same key is ignored, in milliseconds. 0 ignores nothing.
    uint32_t bounce_keys_ms{0};
    /// How far apart two presses may be and still be a double press, in milliseconds.
    /// 0 uses the system's double-click time, which is 500 ms for a `:double` chord.
    uint32_t double_press_ms{0};
    /// How long a hold waits, in milliseconds.
    uint32_t long_press_ms{500};
    /// How long a repeating key waits before its first repeat, in milliseconds.
    /// 0 means 500 ms with a chosen rate. Two zeros use the system's repeat.
    uint32_t repeat_delay_ms{0};
    /// Repeats per second. 0 means 10 with a chosen delay.
    uint32_t repeat_rate{0};
    /// How far a drag may travel and still be a click, in pixels of the 640×480 game.
    /// The tick limit widens in proportion with it.
    uint32_t drag_threshold{32};
    /// The view scrolls while the pointer rests at the window's edge. Off stops
    /// that scroll only. Arrow keys, and the touch edge band while a drag is
    /// held, keep scrolling. Absent in the preferences is on.
    bool edge_scroll{true};
    /// The keys overlay, the chat line and the latch chips show where the
    /// player put them (Accessibility's Arrange…). Off, they show where they
    /// lay themselves out, and the places the player gave them are kept for
    /// when it is on again. Absent in the preferences is off.
    bool move_overlays{false};
    /// How this machine draws player colours. Off leaves the game's own.
    /// Absent in the preferences is off.
    ColourVision colour_vision{ColourVision::off};
    /// A shape with each player colour. Choosing a colour-vision mode other
    /// than Off turns it on. Achromatopsia keeps it on. Absent is off.
    bool shape_cues{false};
    /// When the game works with a screen reader. Automatic does while the
    /// system says one is running. Absent is automatic.
    ScreenReaderMode screen_reader{ScreenReaderMode::automatic};
    /// Which chat lines are spoken. Absent is all.
    SpeakChat speak_chat{SpeakChat::all};
    /// A player joining or leaving the battle room, and a change of ready,
    /// side, colour, team, map or option. Absent is on. The word 0 is off.
    bool speak_lobby{true};
    /// The ticker. It repeats, so it stays quiet until this is on. Only the
    /// word 1 is on. Absent is off.
    bool speak_ticker{false};
    /// The focus ring is drawn on the first item when a screen opens.
    /// A whole number above 0 is on. Absent is off.
    bool always_show_focus{false};

    /// Chooses the renderer, and with it the level of hardware acceleration
    /// it presents with.
    ///
    /// @param chosen the renderer
    constexpr void set_renderer(Renderer chosen) noexcept {
        renderer = chosen;
        hardware_acceleration = renderer_info(chosen).acceleration;
    }

    friend bool operator==(const EngineSettings&, const EngineSettings&) = default;
};

/// What the defaults depend on besides the engine itself.
struct Inputs {
    /// The preferences file is the player's own: --preferences-file did not
    /// name one. With a named file every default is the game's own
    /// behaviour on every platform, and the installation is not read.
    bool players_own_profile{};
    bool macos{}; ///< the game runs on macOS
    /// The installation's totala.ini, at most installation_ini_limit bytes
    /// of it; empty when it has none.
    std::string_view installation_ini{};
    bool raspberry_pi{}; ///< the game runs on a Raspberry Pi
    /// The game runs on a light machine (oa::platform::light_machine): one
    /// processor, no SSE2 or under 512 MiB of memory.
    bool light_machine{};
    /// The desktop's size; zero by zero when it is not known.
    ScreenSize desktop{};
    /// The unit limits the game allows: the limit a player starts with, and
    /// the range a stored or installation limit is clamped to. 3.1c's by
    /// default; a mod's profile may raise them.
    oa::data::limits::UnitsPerPlayer units_per_player{};
    /// The mod folders the game folder offers, as the preferences keep a
    /// chosen one (an absolute UTF-8 path), in the order the setting offers
    /// them.
    std::span<const std::string> mod_folders{};
    /// The id of the profile the game plays, which its overrides are kept
    /// under (key::hack_overrides): the mod's, or
    /// oa::data::mod_profile::base_game_id without a mod. Empty reads no
    /// overrides.
    std::string_view profile_id{};
    /// The game runs on a Steam Deck whose screen refreshes this many times a second (60 on
    /// the LCD model, 90 on the OLED); 0 on every other machine.
    uint32_t steam_deck_panel_hz{};
    /// The platform the game is built for opens every window at the
    /// display's own pixel density, so that Native pixel density is always
    /// on.
    bool native_density_windows{};
    /// The start of the names under which a game that shares its preferences
    /// with another keeps its own settings (kept_key), such as
    /// "open-annihilation.kingdoms.". Its settings read no mod folder and
    /// take the modern fonts as on: those entries are the other game's.
    /// Empty reads every setting under its own key.
    std::string_view own_keys{};
};

/// Returns the highest unit limit the setting offers and keeps.
///
/// @param units the unit limits the game allows
/// @param enhanced_mode offers the participating-player capacity
/// @return the mode's unit ceiling, retaining the setting's ordinary highest stop
[[nodiscard]] constexpr uint16_t highest_offered_unit_limit(
    const oa::data::limits::UnitsPerPlayer& units, bool enhanced_mode = false
) noexcept {
    if (enhanced_mode)
        return oa::data::limits::highest_enhanced_units_per_player;
    const uint16_t offered =
        units.maximum > highest_unit_limit ? units.maximum : highest_unit_limit;
    return offered < oa::data::limits::highest_units_per_player
               ? offered
               : oa::data::limits::highest_units_per_player;
}

/// Turns Enhanced Mode on or off for new games, as its switch under Engine
/// Limits does and the skirmish setup's switch does: Off holds the unit
/// limit to the highest one offered without Enhanced Mode.
///
/// @param[in,out] settings the settings
/// @param on whether Enhanced Mode is chosen
/// @param classic_ceiling the highest unit limit offered with Enhanced Mode off
void choose_enhanced_mode(EngineSettings& settings, bool on, uint16_t classic_ceiling) noexcept;

/// Returns the settings a player has before changing any.
///
/// Escape opens the game menu by default with the player's own
/// preferences file; the unit limit is the installation's
/// (installation_unit_limit) with the player's own file, else
/// the limits' default_limit (default_unit_limit for 3.1c). On a Raspberry Pi with the player's own file the
/// maximum frame rate is raspberry_pi_frame_rate and enhanced
/// anti-aliasing is off. On a light machine with the player's own file the
/// maximum frame rate is light_machine_frame_rate, enhanced anti-aliasing is
/// off and the screen size is light_machine_screen_size, or
/// small_desktop_screen_size on a known desktop narrower or shorter than it.
/// Sun shadows start on only when the machine is not a light machine and the
/// picture draws the battlefield on the card and keeps a depth buffer.
/// A named file starts on Software, so they start off.
/// The renderer is Full 3D with the player's own file, on every machine,
/// and Software with a named one; whether the graphics card is used is
/// decided apart from the setting. The graphics card is Automatic. Look is Modern with the player's own
/// file, a file written before the setting existed among them, and
/// Classic, the game's own fonts, with a named one. Vertical sync is Off everywhere. Menu
/// scaling is Sharp everywhere. Mouse wheel zoom is On, Maximum zoom out
/// Automatic, Maximum zoom in 4x and View past the map's edge 50%
/// everywhere. Native pixel density is
/// Off, but On where the platform opens every window at native density.
/// Explosion flash is Full everywhere, as 3.1c draws it. Zoomed out units
/// are Rendered and After zoom 1/6 everywhere. Window frame is Hidden in
/// play, HUD scaling On, Interface size Auto, Cursor size 100% and Hardware
/// cursor Off everywhere. Modern
/// fonts for game text are On with the player's own file and Off with a
/// named one; their outline and shadow are On, their background Off and
/// their size default_text_size everywhere. The language is the operating
/// system's choice with the player's own file and English, the game's own
/// default, with a named one. Developer Mode is Off, with no overrides. The
/// Touch section is the same everywhere: One-finger drag Automatic, Hold
/// delay default_touch_hold_ms, QUEUE and ADD Stay on, Haptics On,
/// Left-handed layout Off and Control size Standard. On a Steam Deck
/// (Inputs::steam_deck_panel_hz above 0) with the player's own file the
/// maximum frame rate is the screen's rate, held to lowest_frame_rate to
/// highest_frame_rate and put on its nearest stop, and Control size is
/// steam_deck_control_size; nothing else changes there. The Controller
/// section is the same everywhere: Scheme Trackpads, Right trackpad
/// relative, Pointer speed default_pointer_speed, Pointer acceleration Low,
/// Trackpad glide Off, Right stick Zoom and build pages, Magnetism On, Gyro
/// pointer Off, Gyro speed default_gyro_speed, Haptics Light, Button prompts
/// Automatic and Left-handed Off (oa/ui/pad_controls.hpp). Slow keys and
/// bounce keys are off, a double press and key repeat use the system's, a
/// long press waits 500 ms and a drag of 32 pixels of the 640×480 game is
/// still a click. The order wheel is off. A game that keeps its own keys
/// (Inputs::own_keys) starts Water ripples, Coastal waves, Underwater
/// shimmer and Naval reflections at 0%. One that does not starts them at
/// default_water_ripples, default_coastal_waves, default_underwater_shimmer
/// and default_naval_reflections. A game that keeps its own keys also
/// starts Use modern fonts for game text Off, Text size at 100, and Font
/// outline, Font shadow and Game text background Off, so a language pack
/// that forces the modern letters is drawn as it is with those rows left
/// unset. One that does not keeps the modern-font, outline, shadow,
/// background and text-size defaults above. Cursor size stays the shared
/// 100%: that size is the one already drawn in the approved pictures.
///
/// @param inputs the platform, the preferences file and the installation
/// @return the defaults
[[nodiscard]] EngineSettings default_settings(const Inputs& inputs);

/// Tells whether a graphics pack is on: the settings do not name it off.
///
/// @param settings the settings
/// @param id the pack's id
/// @return true for On
[[nodiscard]] bool graphics_pack_on(const EngineSettings& settings, std::string_view id) noexcept;

/// Turns a graphics pack on or off, keeping EngineSettings::graphics_packs_off
/// in order with each id once.
///
/// @param[in,out] settings the settings
/// @param id the pack's id; an empty one changes nothing
/// @param on true for On
void set_graphics_pack(EngineSettings& settings, std::string_view id, bool on);

/// A Graphics effect drawn at a percent, from 0% to 200% in steps of 10%.
struct EffectSlider {
    /// Its name: the word of its preferences key between "open-annihilation."
    /// and ".intensity", such as "weapon-lighting".
    std::string_view name{};
    uint32_t EngineSettings::* percent{}; ///< its percent in the settings
    /// With no stored percent it reads as its acceleration gives
    /// (default_effect_intensity), rather than as its default alone.
    bool follows_acceleration{};
    /// Its percent with Hardware acceleration Full where the preferences
    /// store none, such as default_weapon_lighting.
    uint32_t full_default{};
};

/// Every effect drawn at a percent: Coloured weapon lighting, Nanolathe
/// glow, Wreck glow and Heat distortion, then the water's four.
inline constexpr std::array<EffectSlider, 8> effect_sliders{{
    {"weapon-lighting", &EngineSettings::weapon_lighting, true, default_weapon_lighting},
    {"nanolathe-lighting", &EngineSettings::nanolathe_lighting, true, default_nanolathe_lighting},
    {"wreck-glow", &EngineSettings::wreck_glow, true, default_wreck_glow},
    {"heat-distortion", &EngineSettings::heat_distortion, true, default_heat_distortion},
    {"water-ripples", &EngineSettings::water_ripples, false, default_water_ripples},
    {"coastal-waves", &EngineSettings::coastal_waves, false, default_coastal_waves},
    {"underwater-shimmer", &EngineSettings::underwater_shimmer, false, default_underwater_shimmer},
    {"naval-reflections", &EngineSettings::naval_reflections, false, default_naval_reflections},
}};

/// Returns the percent an effect reads as when none is stored: its own
/// default with Hardware acceleration Full (EffectSlider::full_default).
/// Below Full, Coloured weapon lighting, Nanolathe glow, Wreck glow and Heat
/// distortion read 0, so a battlefield drawn without Full keeps the game's
/// own look until the player turns an effect on; the water's four, locked
/// there, keep their default.
///
/// @param percent the effect's percent in the settings (EffectSlider::percent)
/// @param acceleration the Hardware acceleration setting
/// @return 0 to 200; 0 for a field that is no effect's
[[nodiscard]] constexpr uint32_t default_effect_intensity(
    uint32_t EngineSettings::* percent, HardwareAcceleration acceleration
) noexcept {
    for (const EffectSlider& slider : effect_sliders)
        if (slider.percent == percent)
            return slider.follows_acceleration && acceleration != HardwareAcceleration::full
                       ? 0U
                       : slider.full_default;
    return 0U;
}

/// Moves the four effects with Hardware acceleration: leaving Full sets
/// Coloured weapon lighting, Nanolathe glow, Wreck glow and Heat distortion
/// to 0%, and reaching Full sets each to its own default there
/// (default_effect_intensity). A change that neither leaves nor reaches Full
/// leaves them, so a player may turn them on below Full.
///
/// @param[in,out] settings the settings after the change
/// @param before Hardware acceleration before the change
void follow_acceleration_with_effects(
    EngineSettings& settings, HardwareAcceleration before
) noexcept;

/// Sets each effect that follows acceleration (EffectSlider) and whose
/// percent the preferences do not store, nor its earlier On or Off, to the
/// percent an acceleration gives an unset one, as read_settings sets it from
/// the stored acceleration. An effect the preferences store keeps its
/// percent.
///
/// @param[in,out] settings the settings read from `values`
/// @param values the preferences the settings were read from
/// @param acceleration the acceleration whose unset percent applies
void follow_acceleration_with_unset_effects(
    EngineSettings& settings,
    const oa::platform::preferences::Values& values,
    HardwareAcceleration acceleration
);

/// Reads the settings from the preferences.
///
/// A key that is absent, or whose value is not a whole decimal number,
/// gives the default; a value out of a setting's range is clamped into it.
/// The ranges: path nodes base_path_search_nodes to
/// highest_path_search_nodes; unit limit the limits' minimum
/// (lowest_stored_unit_limit for 3.1c) to highest_offered_unit_limit; frame rate lowest_frame_rate to highest_frame_rate;
/// anti-aliasing the highest level not above the stored number, off below
/// 2; a switch is on for a number above 0. A value between a setting's
/// stops is kept as stored. The screen size is "desktop" or a size as
/// "WIDTHxHEIGHT" (screen_size_from_text); any other value gives the
/// default.
/// The renderer is its word (renderer_from_text). Where that key is absent
/// or holds any other text, the hardware acceleration key the setting was
/// before decides: "off" is Software, "basic" Hardware 2D, "full" or a
/// whole number above 0 Full 3D, and 0 or below Software; any other value,
/// or neither key, gives the default. The graphics card is its word
/// (graphics_card_from_text); any other value gives the default.
/// The mod is the stored folder, and the picked folder the one
/// remembered_picked_folder gives; a mod folder the game folder does not
/// offer is the picked folder whatever that key holds, so that the
/// Library lists it. The Language switches
/// (modern fonts, text outline, shadow and background) and Developer Mode
/// read as every
/// switch does, and the text size as every number, lowest_text_size to
/// highest_text_size. The language is stored_language's. The overrides are
/// read from the key that Inputs::profile_id ends, as
/// oa::data::mod_profile::read_overrides reads them: none without the key,
/// from a text the profile grammar does not read as a mapping (one that
/// names a hack twice among them), or with an empty profile id. Slow keys
/// and bounce keys are 0 to 1,000 ms, a double press is 0 for the system's
/// or else 200 to 1,000, a long press is 200 to 1,000, a repeat delay is 0
/// for the system's or else 150 to 1,000, a repeat rate is 0 for the
/// system's or else 2 to 30 a second, and the drag threshold is 32 to 96
/// pixels of the 640×480 game. A value below a range that does not keep
/// zero is raised to the range's start, and one above it is lowered to its
/// end. In the
/// Touch section, One-finger drag and QUEUE and ADD read the words
/// touch_drag_text and touch_latches_text write, and any other value gives
/// the default; the hold delay reads as a number, put on its nearest stop
/// within its range (snapped_touch_hold_ms); Haptics and Left-handed layout
/// read as every switch does. Menu scaling reads the words
/// menu_scaling_text writes, and any other value gives the default; Native
/// pixel density reads as every switch does, but stays on where the
/// platform opens every window at native density. Explosion flash reads
/// "off", "reduced" or "full", and any other value gives the default.
/// Control size and the
/// Controller section's choices read the words their keys name ("standard",
/// "large", "larger"; "trackpads", "sticks"; "relative", "absolute"; "off",
/// "low", "high"; "zoom", "pointer", "nothing"; "off", "right-pad",
/// "right-stick", "always"; "off", "light", "strong"; "automatic",
/// "steam-deck", "xbox", "playstation", "nintendo", "off"), and any other
/// value gives the default; Pointer speed and Gyro speed read as numbers,
/// held to their ranges and put on their nearest stops (half a step rounds
/// up); Trackpad glide, Magnetism and Left-handed read as every switch does.
/// Maximum zoom out reads "automatic", "whole-map", "1/32", "1/16", "1/8",
/// "1/4" or "1/2", Maximum zoom in "1", "2", "3" or "4", and View past the
/// map's edge "off", "25" or "50"; any other value gives the default.
/// Zoomed out units reads "rendered" or "dots", and After zoom
/// "1/2", "1/3", "1/4", "1/6", "1/8", "1/12" or "1/16"; any other value,
/// "icons" among them, gives the default. Window frame reads
/// "hidden-in-play" or "always-shown", and any other value gives the
/// default. Interface size reads the words interface_size_text writes, and
/// any other value, "0" and an empty one among them, gives Auto; "150" read
/// while Use modern fonts for game text reads Off gives 100%
/// (interface_size_with_fonts). Cursor size reads the words cursor_size_text
/// writes, and any other value gives 100%. Hardware cursor is on for a
/// number above zero, and so is Build cards. A stored value always wins over a Steam Deck's
/// defaults. A graphics pack is off for a number of zero or less under its
/// own key, key::graphics_pack_prefix and then its id; with any other text,
/// or no key, it is on.
///
/// @param values the preferences
/// @param inputs the platform, the preferences file and the installation
/// @param switch_alt 3.1c's SwitchAlt as the frontend's preferences hold it
/// @return the settings
[[nodiscard]] EngineSettings read_settings(
    const oa::platform::preferences::Values& values, const Inputs& inputs, bool switch_alt
);

/// Reads Record my games, Keep replays for and Open replay files from the
/// preferences, as read_settings reads them.
///
/// Other parts of the game write the record and keep keys straight into the
/// preferences (the Library's Turn on recording among them), so the dialog
/// reads them again each time it opens, not once at the game's start. Record
/// my games and Open replay files are off only for the word off; Keep replays
/// for reads its four words, and any other text, or none, gives 30 days.
///
/// @param values the preferences
/// @param[in,out] settings the settings; only the three Replays fields change
void read_replays_settings(
    const oa::platform::preferences::Values& values, EngineSettings& settings
);

/// Puts back a game's own Keep replays for after read_replays_settings.
///
/// read_replays_settings always reads the shared key, and a missing word is
/// 30 days. A game that keeps its own span (`own_keys` not empty) starts again
/// from default_settings for that game, then reads the prefixed key. An empty
/// `own_keys` changes nothing. The shared key is not read and not written.
///
/// @param values the preferences
/// @param[in,out] settings the settings; only replays_keep may change
/// @param own_keys where the game keeps its own settings (Inputs::own_keys)
void restore_own_replay_keep(
    const oa::platform::preferences::Values& values,
    EngineSettings& settings,
    std::string_view own_keys
);

/// Writes the settings a player chose into the preferences.
///
/// For each setting but switch_alt and skirmish_players (the setup stores
/// that count as NumSkirmishPlayers): after Restore defaults (`restored`), a
/// setting at its default has its key erased; otherwise a setting that
/// differs from `opened` has its key written, in decimal, a switch as 1 or
/// 0, Show keys on buttons among them, the screen size as "desktop" or
/// "WIDTHxHEIGHT", hardware
/// acceleration as "off", "basic" or "full", Menu scaling, One-finger drag
/// and QUEUE and ADD as their words (menu_scaling_text, touch_drag_text,
/// touch_latches_text), Explosion flash as "off", "reduced" or "full", the
/// hold delay in milliseconds, Maximum zoom out, Maximum zoom in, View past
/// the map's edge, Zoomed out units, After zoom, Window frame, Interface
/// size (interface_size_text), Control size and the Controller section's
/// choices as the words read_settings reads,
/// Pointer speed and Gyro speed in percent, the mod and the picked folder as their
/// paths, or erased
/// for none; Restore defaults leaves the picked folder as it is. The picked
/// folder's key is then erased unless the mod key names the same folder,
/// a key an earlier save left included: once another mod or No Mod is
/// chosen, the picked folder is forgotten. The overrides, when they differ
/// from `opened`, are written under the key `profile_id` ends, as
/// oa::data::mod_profile::overrides_text writes them, or that key is
/// erased when none are left; Restore defaults leaves them as they are.
/// While `profile_id` names a mod, not the base game, Key layout with that
/// mod is written under open-annihilation.keys.layout.<id> (`same` or a
/// layout id), or erased when Restore defaults puts it back to `same`.
/// A graphics pack that `opened` or `chosen` has off is written under its
/// own key as every switch is: 1 or 0 when it differs from `opened`, and
/// erased after Restore defaults when it is on. The key of a pack neither
/// has off is left as it is.
/// Every other key is left as it is. switch_alt is never written here:
/// 3.1c's SwitchAlt key goes with the frontend's own preferences.
///
/// @param[in,out] values the preferences
/// @param opened the settings when the dialog opened
/// @param chosen the settings the player keeps
/// @param defaults the defaults (default_settings)
/// @param restored Restore defaults was pressed while the dialog was open
/// @param profile_id the id the overrides are kept under (Inputs::profile_id);
///     empty writes no overrides
/// @param own_keys where the game keeps its own settings (Inputs::own_keys);
///     unless empty, the mod's keys and the modern fonts' stay as they are
void write_settings(
    oa::platform::preferences::Values& values,
    const EngineSettings& opened,
    const EngineSettings& chosen,
    const EngineSettings& defaults,
    bool restored,
    std::string_view profile_id = {},
    std::string_view own_keys = {}
);

/// Returns the preferences key a game keeps a setting under. The search
/// limit, Enhanced Mode, Hardware cursor, Developer Mode, Smooth motion, the
/// performance statistics with their graph, the four water intensities,
/// Group keys centre the view and Keep replays for are each game's own;
/// every other setting has one key for both games.
///
/// @param name the setting's key
/// @param own_keys where the game keeps its own settings (Inputs::own_keys)
/// @return the key in the preferences
[[nodiscard]] std::string kept_key(std::string_view name, std::string_view own_keys);

/// Moves a stored renderer the game has no more to the renderer that draws
/// in its place: "legacy-3d" under key::renderer becomes "full-3d", and
/// key::renderer_note takes the old word until the player has been told
/// (noted_retired_renderer, forget_renderer_note). A later call finds
/// nothing to move.
///
/// @param[in,out] values the preferences
/// @return the retired renderer moved; null where the renderer key holds
///     no retired word
const RetiredRenderer* move_retired_renderer(oa::platform::preferences::Values& values);

/// Returns the retired renderer whose move the player has not been told of.
///
/// @param values the preferences
/// @return the renderer key::renderer_note names; null without a note
[[nodiscard]] const RetiredRenderer*
noted_retired_renderer(const oa::platform::preferences::Values& values);

/// Erases the note of a retired renderer, once the player has been told.
///
/// @param[in,out] values the preferences
/// @return true when a note was erased
bool forget_renderer_note(oa::platform::preferences::Values& values);

/// One access preference as the file held it when Settings opened.
struct AccessPreference {
    bool present{};   ///< the key was in the file
    std::string text; ///< its text; empty when it was absent
};

/// The seven Accessibility preferences Settings writes, as the file held
/// them when the dialog opened. Cancel puts these back. OK writes against
/// them, so a live change does not leave a key the file did not have.
struct AccessSnapshot {
    AccessPreference colour_vision{};
    AccessPreference shape_cues{};
    AccessPreference screen_reader{};
    AccessPreference speak_chat{};
    AccessPreference speak_lobby{};
    AccessPreference speak_ticker{};
    AccessPreference always_show_focus{};
};

/// Reads the seven access keys as the file holds them now.
///
/// @param values the preferences
/// @return one entry for each key, present when the key is there
[[nodiscard]] AccessSnapshot
capture_access_preferences(const oa::platform::preferences::Values& values);

/// Puts the seven access keys back as a snapshot holds them. A key that was
/// absent is erased. Every other key is left as it is.
///
/// @param[in,out] values the preferences
/// @param snapshot the keys as the dialog opened
void restore_access_preferences(
    oa::platform::preferences::Values& values, const AccessSnapshot& snapshot
);

/// Writes the seven access keys from the settings the dialog shows, for a
/// live change. A setting at its default has its key erased. Any other value
/// is written in the word the readers of those keys expect. Achromatopsia
/// writes shape cues as 1.
///
/// @param[in,out] values the preferences
/// @param chosen the settings the dialog shows
void store_access_preferences(
    oa::platform::preferences::Values& values, const EngineSettings& chosen
);

/// Returns the folder the player picked, as the preferences remember it.
///
/// A picked folder is remembered only while it is the mod played: the
/// picked folder's key (key::picked_mod_directory) counts while the mod key
/// (key::mod_directory) holds the same path; a key naming any other folder,
/// or with no mod stored, is stale and gives none.
///
/// @param values the preferences
/// @return the picked folder's path; empty for none
[[nodiscard]] std::string remembered_picked_folder(const oa::platform::preferences::Values& values);

/// Returns the language the preferences choose: the language key's value
/// when it is oa::data::languages::system_choice or the tag of a language
/// this build draws, matched without regard to case. A language that is
/// not installed yet is kept too, when this build can draw it, so a choice
/// of one stays until the pack is there. Anything else, a file without the
/// key included, is the default. "pt" is not the tag "pt-BR".
///
/// @param values the preferences
/// @param players_own_profile the preferences file is the player's own
///     (Inputs::players_own_profile)
/// @return system_choice or a known tag, as the registry writes it; the
///     default is system_choice with the player's own file and "en" with a
///     named one
[[nodiscard]] std::string
stored_language(const oa::platform::preferences::Values& values, bool players_own_profile);

/// Returns how game text is drawn under the settings.
///
/// @param settings the settings in effect
/// @return modern fonts, their outline, shadow, background and size as the
///     settings' Language section sets them
[[nodiscard]] constexpr oa::present::TextStyle text_style(const EngineSettings& settings) noexcept {
    return {
        .modern_fonts = settings.modern_fonts,
        .outline = settings.text_outline,
        .shadow = settings.text_shadow,
        .background = settings.text_background,
        .size = settings.text_size,
    };
}

/// Returns the text the preferences keep a screen size as.
///
/// @param size the screen size
/// @return "desktop" for desktop_screen_size, else "WIDTHxHEIGHT" in decimal
[[nodiscard]] std::string screen_size_text(ScreenSize size);

/// Returns the screen size a preferences text names.
///
/// @param text the stored text
/// @return the size, when the text is "desktop" or "WIDTHxHEIGHT" as
///     screen_size_text writes it: whole decimal numbers with no sign or
///     leading zero joined by a lower-case "x", at least smallest_screen_size
///     and neither side above longest_screen_side; nothing otherwise
[[nodiscard]] std::optional<ScreenSize> screen_size_from_text(std::string_view text);

/// Returns the word the preferences and the command line keep a level of
/// hardware acceleration as.
///
/// @param level the level
/// @return "off", "basic" or "full"
[[nodiscard]] std::string_view hardware_acceleration_text(HardwareAcceleration level) noexcept;

/// Returns the level of hardware acceleration a word names.
///
/// @param text the word, in lower case as hardware_acceleration_text gives it
/// @return the level; nothing for any other text
[[nodiscard]] std::optional<HardwareAcceleration>
hardware_acceleration_from_text(std::string_view text) noexcept;

/// Returns the word the preferences keep a way of Menu scaling as.
///
/// @param scaling the way
/// @return "sharp", "whole-steps" or "unfiltered"
[[nodiscard]] std::string_view menu_scaling_text(MenuScaling scaling) noexcept;

/// Returns the way of Menu scaling a word names.
///
/// @param text the word, in lower case as menu_scaling_text gives it
/// @return the way; nothing for any other text
[[nodiscard]] std::optional<MenuScaling> menu_scaling_from_text(std::string_view text) noexcept;

/// Returns the word the preferences keep an Interface size as.
///
/// @param size the Interface size
/// @return "automatic", "100", "150", "200", "300" or "400"
[[nodiscard]] std::string_view interface_size_text(InterfaceSize size) noexcept;

/// Returns an Interface size as oa::ui::kit::layer_viewport takes it, for
/// Open Annihilation's own screens over either game.
///
/// @param size the Interface size chosen
/// @param modern_fonts the modern fonts are on and open: 150% is drawn in
///     them alone, so without them it is 100% and Auto takes whole steps
/// @return the scale in percent; 0 for Auto on whole steps;
///     kit::auto_with_fraction_percent for Auto with 150% among its steps
[[nodiscard]] int32_t layer_interface_percent(InterfaceSize size, bool modern_fonts) noexcept;

/// Returns the Interface size a word names.
///
/// @param text the word, as interface_size_text gives it
/// @return the size; nothing for any other text, "0" among them
[[nodiscard]] std::optional<InterfaceSize> interface_size_from_text(std::string_view text) noexcept;

/// Returns the word the preferences keep a Cursor size as.
///
/// @param size the Cursor size
/// @return "100", "150", "200", "300" or "400"
[[nodiscard]] std::string_view cursor_size_text(CursorSize size) noexcept;

/// Returns the Cursor size a word names.
///
/// @param text the word, as cursor_size_text gives it
/// @return the size; nothing for any other text
[[nodiscard]] std::optional<CursorSize> cursor_size_from_text(std::string_view text) noexcept;

/// Returns the word the preferences keep a way of One-finger drag as.
///
/// @param drag the way
/// @return "automatic", "box" or "scroll"
[[nodiscard]] std::string_view touch_drag_text(TouchDrag drag) noexcept;

/// Returns the way of One-finger drag a word names.
///
/// @param text the word, in lower case as touch_drag_text gives it
/// @return the way; nothing for any other text
[[nodiscard]] std::optional<TouchDrag> touch_drag_from_text(std::string_view text) noexcept;

/// Returns the word the preferences keep a way of QUEUE and ADD as.
///
/// @param latches the way
/// @return "stay-on" or "one-action"
[[nodiscard]] std::string_view touch_latches_text(TouchLatches latches) noexcept;

/// Returns the way of QUEUE and ADD a word names.
///
/// @param text the word, in lower case as touch_latches_text gives it
/// @return the way; nothing for any other text
[[nodiscard]] std::optional<TouchLatches> touch_latches_from_text(std::string_view text) noexcept;

/// Returns the unit limit an installation's totala.ini sets.
///
/// Reads [Preferences] UnitLimit, the section and key matched without
/// regard to case, from the first [Preferences] section; the first
/// UnitLimit line there counts. The value is its leading whole number, 0 when it has none or is negative,
/// clamped to the game's range, 3.1c's own 20 to 500 by default. Lines may end in CR LF or LF;
/// a line starting with ';' is a comment. Only the first
/// installation_ini_limit bytes are read.
///
/// @param ini_text the file's text
/// @param units the unit limits the game allows; the value is clamped to
///     their minimum and maximum
/// @return the limit in units per player; nothing when the file sets none
[[nodiscard]] std::optional<uint16_t> installation_unit_limit(
    std::string_view ini_text, const oa::data::limits::UnitsPerPlayer& units = {}
);

/// Returns the Pathfinding cycles a path credit shows as.
///
/// @param nodes path nodes a game tick
/// @return nodes over base_path_search_nodes, to the nearest whole number,
///     from 1 to highest_path_search_multiplier
[[nodiscard]] int32_t path_search_multiplier(int32_t nodes) noexcept;

/// Returns the path credit a match plays at.
///
/// The setting's Pathfinding cycles multiply the game's own credit, which a
/// mod's limits may raise (data::limits::PathSearch::nodes).
///
/// @param settings the settings in effect
/// @param shared_or_replay the match is played with other machines or
///     replays a recording
/// @param game_nodes the game's own path nodes a tick: base_path_search_nodes
///     for 3.1c
/// @return game_nodes in a shared game or a replay, else the setting's
///     path_search_nodes scaled by game_nodes / base_path_search_nodes,
///     truncated and held to data::limits::highest_path_search_nodes
[[nodiscard]] int32_t match_path_search_nodes(
    const EngineSettings& settings,
    bool shared_or_replay,
    int32_t game_nodes = base_path_search_nodes
) noexcept;

/// Why a setting cannot be changed now.
enum class Lock : uint8_t {
    none,        ///< it can be changed
    in_game,     ///< a game is running; it can be changed outside a game
    set_by_host, ///< a shared game or a replay decides it
    /// --max-fps decides the frame rate, --renderer,
    /// --hardware-acceleration, in any of its forms, or
    /// --no-hardware-acceleration decides the renderer, or --enhanced-mode,
    /// in any of its forms, or --no-enhanced-mode decides Enhanced Mode,
    /// for this run
    command_line,
    unavailable, ///< nothing in the game could make the setting help this run
    set_by_mod,  ///< the mod allows no other value
    /// The modern fonts are off: the game's own fonts, which draw game text
    /// then, have fixed sizes.
    needs_modern_fonts,
    /// The platform opens every window at the display's own pixel density,
    /// so the setting is always on.
    always_on,
    /// The language shown needs it: its text draws in the modern fonts, or
    /// its pack asks for multiplayer chat in UTF-8. The setting shows On.
    set_by_language,
    /// Zoomed out units is Rendered: units are drawn the same at every
    /// zoom, so After zoom changes nothing.
    needs_dots,
    /// Window edge is Capture or Free: only a sticky edge has a firmness.
    needs_sticky,
    /// Move overlays is off: the overlays lie where the game puts them.
    needs_move_overlays,
    /// The welcome setup is walked through again only from the main menu.
    main_menu,
    /// The renderer chosen cannot use it: only one that draws the
    /// battlefield on the graphics card, Full 3D, can
    /// (RendererCapabilities).
    needs_3d_renderer,
    needs_full_3d, ///< 3D camera is off.
    /// The host found one graphics card, which the lock names.
    one_graphics_card,
    /// Colour vision is Achromatopsia: shape cues stay on.
    keeps_shapes,
    /// Check for updates is Never: no release is found to download or install.
    needs_update_checks,
};

/// The game the dialog opens over.
struct GameState {
    bool in_game{};                      ///< a match is running
    bool shared_game{};                  ///< the match is played with other machines
    bool replay{};                       ///< the match replays a recording
    bool frame_rate_from_command_line{}; ///< --max-fps was given
    /// --renderer, --hardware-acceleration, in any of its forms, or
    /// --no-hardware-acceleration was given.
    bool renderer_from_command_line{};
    /// Nothing in the game could have the graphics card scale this run's
    /// frames: the environment names a render driver, the renderer cannot,
    /// or the machine has under 2 GiB of memory.
    bool acceleration_unavailable{};
    /// The renderer cannot wait for the display, as far as the game can tell,
    /// or cannot change it without resetting its device.
    bool vertical_sync_unavailable{};
    /// 3.1c's command line names the language, which then decides it for the
    /// run.
    bool language_from_command_line{};
    /// The platform opens every window at the display's own pixel density
    /// (Inputs::native_density_windows).
    bool native_density_windows{};
    /// --native-density was given, which opened this run's window at the
    /// display's own pixel density.
    bool native_density_from_command_line{};
};

/// What the dialog cannot change, and what its header says of the game.
struct Locks {
    Lock enhanced_mode{}; ///< Enhanced Mode
    Lock water_effects{}; ///< the water's effects: needs_3d_renderer
    /// Explosion flash, weapon lighting, heat distortion and the far units'
    /// rows: needs_3d_renderer where card_draws_effects.
    Lock card_effects{};
    /// The game draws those effects in Full 3D alone.
    bool card_draws_effects{};
    Lock unlocked_camera{};  ///< Unlocked camera: needs_3d_renderer, needs_full_3d
    Lock path_search{};      ///< Pathfinding cycles
    Lock unit_limit{};       ///< Unit limit
    Lock skirmish_players{}; ///< Skirmish players
    Lock max_frame_rate{};   ///< Maximum frame rate
    bool shared_game{};      ///< the header says the shared game is still running
    Lock renderer{};         ///< Renderer
    /// Graphics card: the dialog itself locks it one_graphics_card where the
    /// host found one card.
    Lock graphics_card{};
    /// 3D camera: the dialog itself locks it needs_3d_renderer while it
    /// shows a renderer without the turned view.
    Lock camera_3d{};
    Lock vertical_sync{}; ///< Vertical sync
    Lock mex_snap{};      ///< the mod options' Mex snap radius
    Lock wreck_snap{};    ///< the mod options' Wreck snap radius
    /// Text size: the dialog itself locks it needs_modern_fonts while it
    /// shows Use modern fonts for game text Off.
    Lock text_size{};
    Lock language{}; ///< Language
    /// Use modern fonts for game text: the dialog itself locks it
    /// set_by_language while the language it shows draws in them.
    Lock modern_fonts{};
    /// Enable Unicode Multiplayer Chat: the dialog itself locks it
    /// set_by_language while a pack of the language it shows asks for it.
    Lock unicode_chat{};
    /// Native pixel density: locked command_line, the stored choice stays
    /// shown and takes effect from a start without the flag.
    Lock native_density{};
    /// After zoom: the dialog itself locks it needs_dots while it shows
    /// Zoomed out units Rendered.
    Lock zoomed_out_after{};
    /// Edge stickiness: the dialog itself locks it needs_sticky while it
    /// shows Window edge Capture or Free.
    Lock edge_stickiness{};
    /// Overlay places: the dialog itself locks it needs_move_overlays while
    /// it shows Move overlays Off.
    Lock arrange_overlays{};
    /// Welcome setup: locked while a game is running. SHOW AGAIN is chosen
    /// from the main menu.
    Lock welcome_setup{};
    /// Shape cues: the dialog itself locks it keeps_shapes while it shows
    /// Colour vision Achromatopsia.
    Lock shape_cues{};
};

/// Returns the locks a game state puts on the settings.
///
/// Enhanced Mode, Pathfinding cycles, Unit limit and Skirmish players are
/// locked during any game, as set_by_host in a shared game or a replay; the maximum frame rate is
/// locked while --max-fps decides it. The renderer is locked
/// command_line while a flag decides it, else unavailable when nothing in
/// the game could help, and never by a game, so that it can always be set
/// to Off. Vertical sync is locked unavailable where the renderer
/// cannot wait for the display, else in_game in a shared game or a replay,
/// where its value holds until the match ends. The language is locked
/// command_line while 3.1c's command line names one, and never by a game:
/// it changes only what players read. Native pixel density is locked always_on where
/// the platform opens every window at native density, else command_line
/// while --native-density decides it, and never by a game: it takes effect
/// from the next start. No game locks Menu scaling or Interface size.
///
/// @param state the game the dialog opens over
/// @return the locks
[[nodiscard]] Locks settings_locks(const GameState& state) noexcept;

} // namespace oa::ui::engine_settings
