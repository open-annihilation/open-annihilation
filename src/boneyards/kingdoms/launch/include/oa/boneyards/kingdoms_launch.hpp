// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting a Kingdoms battle from the War Room: a launch reply is stored
// here by the War Room session, and the Kingdoms application takes the
// stored launch to host or join the battle in its own room. Taking a launch
// that carries an overlay installs the shared overlay route, and puts the
// battle's rules in the network game's live settings. The battle's end
// removes both again.
#pragma once

#include "oa/boneyards/overlay_launch.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace oa::boneyards::kingdoms_launch {

/// One battle the War Room has been told to launch.
struct LaunchPlan {
    bool hosting{};          ///< true when this machine hosts the battle
    std::string game_id{};   ///< the battle's game id
    std::string session{};   ///< the reply's session name, which the room names the game with
    std::string address{};   ///< the reply's address: the host's address a joiner reaches
    std::string password{};  ///< the reply's password, empty for an open battle
    std::string mission{};   ///< the reply's mission text, which names the battle's map
    std::string player{};    ///< the War Room login name, which names this machine's player
    bool has_overlay{};      ///< true when the reply carried a usable overlay
    OverlayLaunch overlay{}; ///< the overlay fields, when has_overlay is true
    uint32_t area_id{};      ///< the gathering the launch reply names; the battle's reports use it
    /// The battle's type on the wire. For Fun is 0. -1 when the reply did not name one.
    int32_t wire_type{-1};
    /// the battle's rules, as the reply names them
    oa::kingdoms::ui::frontend::FrontendMissionSetup setup{};
};

/// The player a launch reply is for.
struct LaunchPlayer {
    const char* name{}; ///< the War Room login name, or null when none is known
    bool crusades{};    ///< true while the player is in the Darien Crusades
    bool iron_plague{}; ///< true when The Iron Plague is installed
};

/// What a launch reply asks for.
struct LaunchSetup {
    /// the battle's rules; all zero when the reply launches nothing
    oa::kingdoms::ui::frontend::FrontendMissionSetup setup{};
    std::string notice{}; ///< why the reply launches nothing, or the text's key
    bool launches{};      ///< true when the battle can be played
    /// The key and number kind for the log, empty for the War Room default.
    std::string unit_limit_source{};
};

/// Reads the battle rules a launch reply names.
///
/// The War Room accepts either kind of number for max_units, then maxunits.
/// Without a limit it allows 250 units per player. Other defaults include a
/// monarch's death that does not end the battle, and set starting places.
/// Watchers are then allowed, except in the Darien Crusades.
///
/// @param launch the launch reply
/// @param player the player the reply is for
/// @return the rules, or the reason the battle cannot be played here
[[nodiscard]] LaunchSetup read_launch_setup(const LaunchReport& launch, const LaunchPlayer& player);

/// Stores a launch reply, with a copy of its overlay fields, for the
/// Kingdoms application.
///
/// A reply whose result is not 0 launches nothing and stores nothing, and
/// so does a battle that needs The Iron Plague where it is not installed. No
/// route and no live setting changes here: a reply that arrives while a
/// battle plays leaves that battle's alone.
///
/// @param launch the launch reply; its texts are copied
/// @param overlay the parsed overlay fields, or null when there are none
/// @param player the player the reply is for
/// @param[out] notice why a battle the service launched cannot be played
///        here, or the text's key; unchanged otherwise, may be null
/// @return false when the reply launches nothing
[[nodiscard]] bool note_launch(
    const LaunchReport& launch,
    const OverlayLaunch* overlay,
    const LaunchPlayer& player,
    std::string* notice = nullptr
);

/// Takes the stored launch, if one is waiting, puts its rules in the live
/// settings of the network game and installs the shared overlay route when
/// it carries an overlay. Both stay until finish_launch. A launch with no
/// overlay installs no route.
///
/// @return the launch, or nothing when none is waiting
[[nodiscard]] std::optional<LaunchPlan> take_launch();

/// Tells whether a launch is waiting for the application.
///
/// @return true while a stored launch has not been taken
[[nodiscard]] bool launch_pending() noexcept;

/// Ends the launched battle's launch: removes the shared overlay route and
/// clears the live settings. A launch stored for a later battle is kept;
/// drop_launch drops it when the player leaves the War Room.
void finish_launch();

/// Drops any stored launch without touching the overlay route.
void drop_launch();

/// Packets this battle sent or received directly while a route was
/// installed, as the shared socket layer counts them.
///
/// @return the count since the route was installed
[[nodiscard]] uint64_t direct_packets() noexcept;

/// Takes the relay-failure mark the shared route sets when the relay
/// cannot be reached, so the War Room can show the failure to the player.
///
/// @return true once for each failure the route reported
[[nodiscard]] bool take_relay_failure() noexcept;

} // namespace oa::boneyards::kingdoms_launch
