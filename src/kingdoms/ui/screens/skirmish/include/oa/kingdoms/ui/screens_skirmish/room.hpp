// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Single-player battle room seats and rules.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/campaign_runtime/progress.hpp"
#include "oa/ui/brain_picker/model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::ui::screens_skirmish {

/// The result of releasing a room control.
enum class Action { none, previous, options, load, play, changed };

/// The application's current match. Player references are one-based slots in info.
/// The name shuffle continues on the same stream across visits to the menu.
struct Battle {
    KingdomsGame game{};
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
    KingdomsMatchSettings rules{};
    std::string map{};
    /// The unit limit in Settings, which is the most the room's slider offers.
    /// Zero keeps the original game's room.
    int32_t unit_ceiling{};
    /// The lowest unit limit the room's slider offers.
    int32_t unit_floor{OA_KINGDOMS_UNIT_MODULUS_MIN};
    /// The unit limit a new room starts with, held to what its slider offers.
    int32_t unit_start{150};
    /// The format computer players are named from (setup.ai-player-name-format).
    /// Empty takes the next name of the installed list.
    std::string computer_name_format{};
    int32_t capacity{};
    /// First map in view when a battle started from the room. The next room opens with
    /// that part of the list, and with the same seats and rules. Empty for a new room.
    std::optional<int32_t> played_row{};
    uint32_t seed{1};
    bool suppress_expansion{};
    data::campaign_runtime::progress::ExpansionCache expansion{};
    /// Library spec for each seat: `builtin`, an installed id, or a folder.
    /// Empty leaves the original computer player.
    std::array<std::string, OA_KINGDOMS_PLAYER_COUNT> brains{};
    /// The brain, level and options chosen for each seat, whose `brains`
    /// entry names the same brain. An empty brain is the computer player.
    std::array<oa::ui::brain_picker::Choice, OA_KINGDOMS_PLAYER_COUNT> brain_choices{};
    /// Every seat is a computer player's, the first one's too, and the person
    /// only watches. No room makes such a match; Brain Lab does.
    bool watched{};
};

/// Names the brain that plays a seat, keeping the level and the options of a
/// choice that already names it.
///
/// @param[in,out] battle the match
/// @param seat seat index, 0 to 9
/// @param spec `builtin`, an installed brain id, a folder path, or empty for no brain
void name_brain(Battle& battle, std::size_t seat, std::string_view spec);

/// Tells whether a computer player sits in a seat of the room.
/// @param battle the match
/// @param slot seat index
/// @return false for a person, an empty seat, and a number that is no seat
[[nodiscard]] bool computer_seat(const Battle& battle, int32_t slot);

/// Takes the brain, level and options a player chose for a computer player.
///
/// A seat that no computer player sits in keeps what it has. An empty brain
/// is the original computer player.
///
/// @param[in,out] battle the match
/// @param slot seat index
/// @param choice the brain, its level and its options
/// @param every_seat gives the choice to every computer player
void choose_brain(
    Battle& battle, int32_t slot, const oa::ui::brain_picker::Choice& choice, bool every_seat
);

/// Seats the players of another battle, each with its name, side, colour and team.
///
/// Neither what they hold nor how they fare in that battle comes with them.
/// @param[in,out] battle the match, whose own seats are given up
/// @param game the other battle's seats and sides
/// @param info that battle's player settings, by one-based reference
void seat_players(
    Battle& battle, const KingdomsGame& game, std::span<const KingdomsPlayerInfo> info
);

/// Owns the roster and match settings behind the installed battle room.
class Room {
  public:

    /// Prepares storage for the first room.
    Room();
    /// Releases the panel and its local names.
    ~Room();

    /// Opens a skirmish with a human and one computer, or after a battle with the
    /// seats that battle was started with.
    /// @param store mounted game files
    /// @param[out] root installed panel, kept in place until the screen closes
    /// @param[in,out] battle the application’s match, kept until the room closes
    /// @return false if the room or side definitions cannot be read
    [[nodiscard]] bool open(const AssetStore& store, formats::gui::Widget& root, Battle& battle);

    /// Remembers a library spec for `seat` and returns that seat's current status.
    ///
    /// Does not change the status. A closed room or a seat outside the ten
    /// returns -1. The original computer player stays until a match seats the spec.
    ///
    /// @param seat seat index, starting at 0
    /// @param id `builtin`, an installed brain id, or a folder path
    /// @return the seat's status byte, or -1
    [[nodiscard]] int assign_brain(int seat, std::string_view id);

    /// Paints the shared battle controls behind a network map dialog.
    /// @param store mounted game files
    /// @param[in,out] root the caller's installed room panel
    /// @param player the name to show in the local seat
    /// @param viewer true for the guest looking at the host’s selection
    /// @return false if required controls or side definitions are missing
    [[nodiscard]] static bool paint_map_caller(
        const AssetStore& store, formats::gui::Widget& root, const std::string& player, bool viewer
    );

    /// Applies one control activation to the roster, match rules or menu.
    /// @param[in,out] control the activated child of the open panel
    /// @param x pointer column relative to the control
    /// @param y pointer row relative to the control
    /// @return which action the caller should take
    [[nodiscard]] Action click(formats::gui::Widget& control, int32_t x, int32_t y);

    /// Returns the reason a launch was refused.
    /// @return empty after a successful action
    [[nodiscard]] std::string_view notice() const;

    /// Presses the limit slider, its thumb or one of its arrows.
    /// @param[in,out] control child receiving the press
    /// @param x absolute pointer column
    /// @return true for a slider control
    bool press(formats::gui::Widget& control, int32_t x);
    /// Moves the captured thumb.
    /// @param x absolute pointer column
    /// @return true while dragging
    bool move(int32_t x);
    /// Sends navigation keys to the focused limit slider.
    /// @param code toolkit key
    /// @return true for handled keys
    bool key(int32_t code);
    /// Ends a drag and releases capture.
    /// @return true if the slider had capture
    bool release();

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::ui::screens_skirmish
