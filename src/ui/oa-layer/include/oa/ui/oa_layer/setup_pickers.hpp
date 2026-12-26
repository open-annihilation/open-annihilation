// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutator picker and the brain picker as screens of the OA layer, and
// the buttons that open them over a game's setup. A picker is modal over the
// screen of the game that asked and closes when that screen goes or a match
// loads. It reads its list from the engine's feed
// (EngineServices::mutator_picker_feed, brain_picker_feed) and hands the
// choice to whoever opened it. Over a setup the game reports
// (GameSurface::setup_shown) the layer draws a kit button at each place the
// game gives, opens the picker from it and hands the choice to the game
// (set_mutators, set_brain). A game that draws its own buttons gives no
// place and opens the pickers itself.
#pragma once

#include "oa/app/shell/picker_feeds.hpp"
#include "oa/ui/oa_layer.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <cstddef>
#include <span>

namespace oa::ui::oa_layer {

/// The control the layer's Mutators button is, as automation names it after
/// the layer's prefix.
inline constexpr std::string_view setup_mutators_control = "mutators";

/// The optional shortcut from setup to the Library's Maps tab.
inline constexpr std::string_view setup_maps_control = "more-maps";

/// What the control of a seat's brain button starts with; the seat's number
/// follows.
inline constexpr std::string_view setup_brain_control = "brain.";
/// A seat whose button opens the short menu.
inline constexpr std::string_view setup_seat_control = "brain-seat.";

/// The most mutators the Mutators card names one by one; past them it
/// reads "and N more".
inline constexpr std::size_t mutators_card_rows = 6;

/// Makes the Mutators button's card: a title that counts the mutators on, each by
/// name in the order they apply (one this machine lacks marked "not
/// installed"), "and N more" past mutators_card_rows, and a line on what a
/// press does.
///
/// @param items the mutators on, in the order they apply
/// @param host the player can change the set; otherwise a press reads it
/// @return the card, its arrow not yet pointed
[[nodiscard]] oa::ui::kit::HoverCardLook
mutators_card(std::span<const oa::app::MutatorsCardItem> items, bool host);

/// Opens the mutator picker on the layer, over the screen of the game shown.
///
/// The list comes from the engine's mutator feed. Refused during a match,
/// while one of the game's message boxes shows, while a modal screen of the
/// layer shows, without the layer's fonts, while the picker is already
/// open, and when the engine gives no feed or the feed gives no list.
///
/// @param layer the layer
/// @param request the setup, the set it opens on, and what it hands back
/// @return false when the picker cannot open
bool open_mutator_picker(OaLayer& layer, oa::app::MutatorPickerRequest request);

/// Opens the brain picker on the layer, over the screen of the game shown.
///
/// The list comes from the engine's brain feed. Refused during a match,
/// while one of the game's message boxes shows, while a modal screen of the
/// layer other than the request's `over_modal` is on top, without the
/// layer's fonts, while the picker is already open, and when the engine
/// gives no feed or the feed gives no list.
///
/// @param layer the layer
/// @param request the setup, the seat, the choice it opens on, and what it hands back
/// @return false when the picker cannot open
bool open_brain_picker(OaLayer& layer, oa::app::BrainPickerRequest request);

/// Keeps the layer's buttons over the setup the game shows: the Mutators
/// button and one brain button for each seat, each where the game places it.
/// A place without a positive width and height draws no button, and a game
/// that reports no setup has none. The Mutators button opens the mutator
/// picker on the game's chosen set and hands USE THESE to set_mutators; a
/// seat's button opens the brain picker on that seat and hands USE THIS to
/// set_brain. The layer calls it each tick, once its screens are laid out.
///
/// @param layer the layer
void keep_setup_pickers(OaLayer& layer);

/// The setup button under the pointer.
struct SetupPointed {
    std::string control{}; ///< its name, without the layer's prefix; empty with none
    bool held{};           ///< it took the press that is still down
};

/// Tells which setup button the pointer is on, for a game that draws its
/// buttons itself (SetupShown::buttons_drawn) and lights them.
///
/// @param layer the layer
/// @return the button; no name while a modal screen covers the setup
[[nodiscard]] SetupPointed setup_button_pointed(const OaLayer& layer);

/// Cuts one line of a seat's button, for a game that draws the button in its
/// own font. A line too wide for the button ends in three full stops, in
/// place of the ellipsis the game's font may lack.
///
/// @param words the line, in UTF-8
/// @param width the button's room, in the measure's units
/// @param measure a text's width in the game's font
/// @return the line as it fits; empty when not even the full stops fit
[[nodiscard]] std::string seat_button_words(
    std::string_view words, int32_t width, const std::function<int32_t(std::string_view)>& measure
);

/// Drops the pictures the open mutator picker's rows point at, and the ones
/// the hold keeps, before the feed that listed them is replaced. Does
/// nothing while the picker is not open.
///
/// @param layer the layer
void forget_mutator_picker_pictures(OaLayer& layer);

/// Drops the pictures the open brain picker's rows point at, before the
/// feed that listed them is replaced. Does nothing while the picker is not
/// open.
///
/// @param layer the layer
void forget_brain_picker_pictures(OaLayer& layer);

} // namespace oa::ui::oa_layer
