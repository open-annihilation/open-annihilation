// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a game's key resolver answers the OA layer: the key services of
// oa::app::EngineServices, the layout's name on the key layout card, and the
// place of the keys overlay. Both games fill their services from these.
#pragma once

#include "oa/app/shell/engine_services.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/key_bindings/resolver.hpp"
#include "oa/ui/key_editor/overlay.hpp"
#include "oa/ui/oa_layer.hpp"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::oa_layer {

/// Returns the modifier keys of a key event as the bindings name them.
///
/// @param modifiers SDL_Keymod bits
/// @return key_bindings::Modifier bits
[[nodiscard]] uint8_t key_modifiers(uint16_t modifiers) noexcept;

/// Returns the action a key has on a screen of the layer
/// (EngineServices::screen_action_for_key).
///
/// @param resolver the game's resolver
/// @param events the actions the key fired, which answer first
/// @param sdl_key the key code
/// @param modifiers SDL_Keymod bits
/// @return the action's id ("ui.screen-cancel"), or empty
[[nodiscard]] std::string screen_action_for_key(
    const oa::ui::key_bindings::KeyResolver& resolver,
    std::span<const oa::ui::key_bindings::ActionEvent> events,
    uint32_t sdl_key,
    uint16_t modifiers
);

/// Tells whether a key is bound to one action, whatever is on screen: it
/// fired the action, or the action is bound to its chord exactly. A chord by
/// place reads the position the keyboard's layout gives the key now.
///
/// @param resolver the game's resolver
/// @param events the actions the key fired, which answer first
/// @param id the action
/// @param sdl_key the key code
/// @param modifiers SDL_Keymod bits
/// @return true when the key means the action
[[nodiscard]] bool key_means_action(
    const oa::ui::key_bindings::KeyResolver& resolver,
    std::span<const oa::ui::key_bindings::ActionEvent> events,
    std::string_view id,
    uint32_t sdl_key,
    uint16_t modifiers
);

/// Returns the clipboard's text up to its first line break, as a paste into
/// a field of one line takes it.
///
/// @return the text, UTF-8; empty without one
[[nodiscard]] std::string clipboard_line();

/// Returns the words of a latched action's chip, in the player's language.
///
/// @param id the action
/// @return the words
[[nodiscard]] std::string latched_words(std::string_view id);

/// One latch or sticky modifier that is on.
struct KeyLatch {
    std::string key{};         ///< which one, the same while a modifier locks
    oa::app::LatchChip chip{}; ///< its chip
};

/// Lists the latches of a resolver that are on, then its sticky modifiers,
/// each in the order they were turned on.
///
/// @param resolver the game's resolver
/// @return the latches; none before its bindings are made
[[nodiscard]] std::vector<KeyLatch> key_latches(const oa::ui::key_bindings::KeyResolver& resolver);

/// Lists installed layouts and opens the played mod's choice in Controls.
///
/// @param[in,out] dialog the settings dialog with the played mod identified
/// @param[in,out] current the settings in effect
/// @param keys_folder the player's installed layouts
/// @param values the shared and per-mod preferences
void fill_mod_layouts(
    engine_settings::Dialog& dialog,
    engine_settings::EngineSettings& current,
    const std::filesystem::path& keys_folder,
    const oa::platform::preferences::Values& values
);

/// Stores a changed layout for the played mod alone.
///
/// @param dialog the settings dialog with the new or restored choice
/// @param[in,out] values the player's preferences
/// @return whether the game should save and reload its keys
[[nodiscard]] bool
change_mod_layout(const engine_settings::Dialog& dialog, oa::platform::preferences::Values& values);

/// The layout in use as the player reads of it.
struct KeyLayoutShown {
    std::string name{}; ///< its name; empty is OA default
    int32_t changes{};  ///< how many actions the player's own changes name
};

/// Names the layout a resolver plays with.
///
/// @param resolver the game's resolver
/// @param keys_folder the folder the layouts are installed in
/// @return the name its package gives it, or its id where it has none
[[nodiscard]] KeyLayoutShown key_layout_shown(
    const oa::ui::key_bindings::KeyResolver& resolver, const std::filesystem::path& keys_folder
);

/// Fills the keys overlay's inputs (EngineServices::fill_keys_overlay), all
/// but the chips of what is on.
///
/// @param resolver the game's resolver
/// @param layout the layout in use
/// @param contexts what is open in the game
/// @param fonts the fonts the screens draw in, or null
/// @param[out] inputs the inputs; only their words before the bindings are made
void fill_keys_overlay(
    const oa::ui::key_bindings::KeyResolver& resolver,
    const KeyLayoutShown& layout,
    const oa::ui::key_bindings::Contexts& contexts,
    const oa::ui::kit::Fonts* fonts,
    oa::ui::key_editor::OverlayInputs& inputs
);

/// The room the keys overlay lays itself out in, and the scale it is drawn at.
struct KeysOverlayRoom {
    oa::ui::key_editor::OverlayRoom room{}; ///< the battlefield, in points, and the class
    int32_t scale_percent{100};             ///< the in-match dialogs' scale; 0 fitted
};

/// Returns the keys overlay's room beside the side column of a match.
///
/// @param view what the layer shows over; its match has a layout
/// @param field where overlays lie over the match, in canvas pixels
/// @return the room
[[nodiscard]] KeysOverlayRoom
keys_overlay_room(const LayerView& view, const oa::ui::display_layout::Rect& field);

/// Returns a panel laid out in that room, in canvas pixels.
///
/// @param panel the panel, in points
/// @param scale_percent the room's scale
/// @return its place
[[nodiscard]] oa::ui::display_layout::Rect
keys_overlay_pixels(const oa::ui::kit::Rect& panel, int32_t scale_percent);

/// Returns where the keys overlay lays itself out over a match, open or not
/// (EngineServices::keys_overlay_place).
///
/// @param layer the layer
/// @param field where overlays lie over the match, in canvas pixels
/// @param inputs the overlay's inputs
/// @return its place; empty outside a match or without the layer's fonts
[[nodiscard]] oa::ui::display_layout::Rect keys_overlay_place(
    const OaLayer& layer,
    const oa::ui::display_layout::Rect& field,
    const oa::ui::key_editor::OverlayInputs& inputs
);

} // namespace oa::ui::oa_layer
