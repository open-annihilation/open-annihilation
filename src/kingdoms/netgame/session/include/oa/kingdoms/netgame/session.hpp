// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The identity a Kingdoms network session publishes on the shared transport:
// application identity, flags, player and seat limits, version words, and the
// length-prefixed session name. The battle room supplies the four user words.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/net.h"
#include "oa/netgame/transport/wire_rules.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace oa::netgame::dplay {
struct Engine;
}

namespace oa::netgame::session {
struct Session;
struct Backend;
} // namespace oa::netgame::session

namespace oa::kingdoms::netgame::session {

/// Players a hosted game publishes. The seat table holds OA_KINGDOMS_PLAYER_COUNT.
inline constexpr uint32_t published_player_limit = 8;

/// Characters a session name may hold, not counting the terminating NUL.
inline constexpr std::size_t session_name_limit = OA_KINGDOMS_NET_SESSION_NAME_BYTES - 1;

/// Characters a player's name may have, as many as a Boneyards account's.
inline constexpr std::size_t player_name_limit = 16;

/// Characters of the host's name a session name carries. The original game's list keeps a
/// terminator behind them; a longer name would run on into the map's.
inline constexpr std::size_t listed_host_limit = 15;

/// Application identity a Kingdoms session publishes, in the text form a player can read.
inline constexpr std::string_view application_guid_text = "{B2820763-1BF1-11D2-949A-00104B1FAC10}";

/// Fills the identity a Kingdoms session publishes.
///
/// Overwrites the application identity, the session flags, the published and
/// lobby player limits, the seat limit and the two join version words. The
/// record layout and every other field stay as the caller left them. User
/// words are not fixed: the host publishes the four words it is given.
///
/// @param[in,out] rules Rules the next host or join will use.
/// @return False when the application identity text is not a GUID.
[[nodiscard]] bool fill_wire_rules(oa::netgame::WireRules& rules) noexcept;

/// Writes a session name of three length-prefixed fields joined by one space.
///
/// Each field is a decimal length, a space and the text, with no leading zeros
/// on the length. The result has no trailing space. A host's name longer than
/// listed_host_limit is cut to it; the room shows it whole. A session name that
/// does not fit, including the terminating NUL, writes nothing useful and
/// returns false.
///
/// @param[out] out Destination, terminated when the name fits.
/// @param capacity Bytes available at out, including the NUL.
/// @param game Game name.
/// @param host Host name.
/// @param map Map name.
/// @return True when the name was written.
[[nodiscard]] bool write_session_name(
    char* out,
    std::size_t capacity,
    std::string_view game,
    std::string_view host,
    std::string_view map
) noexcept;

/// Copies the sixteen rule bytes a host publishes from a player's information.
///
/// The bytes are the player's version field and everything after it.
///
/// @param info Player information the battle room filled in.
/// @param[out] out Four words, in the order a session description stores them.
void user_words(const KingdomsPlayerInfo& info, uint32_t out[4]) noexcept;

/// Publishes the host's session name and the four user words from one player.
///
/// The name is the three length-prefixed fields. The words are copied from
/// the player's version field and stored in that order. Fails, and publishes
/// nothing, when the name does not fit.
///
/// @param[in,out] session Bound session that will host the game.
/// @param game Game name.
/// @param host Host name.
/// @param map Map name.
/// @param info Host player information.
/// @return False when the name does not fit or the session is not connected.
[[nodiscard]] bool publish_advertisement(
    oa::netgame::session::Session& session,
    std::string_view game,
    std::string_view host,
    std::string_view map,
    const KingdomsPlayerInfo& info
) noexcept;

/// Lists a hosted game under new names and user words.
///
/// Players who search from then on see them, and the players already in the
/// game are told. Fails, and changes nothing, when the name does not fit.
///
/// @param[in,out] session Session that hosts the game.
/// @param game Game name.
/// @param host Host name.
/// @param map Map name.
/// @param info Host player information.
/// @return False when the name does not fit or the session does not host a game.
[[nodiscard]] bool update_advertisement(
    oa::netgame::session::Session& session,
    std::string_view game,
    std::string_view host,
    std::string_view map,
    const KingdomsPlayerInfo& info
) noexcept;

/// What an Open Annihilation machine puts before a player's name in the
/// short name it registers. The game shows and reads only the long name, so
/// the short name tells another Open Annihilation machine which peer it can
/// send its agreement to without the original game reading anything new.
inline constexpr std::string_view engine_name_mark = "OA:";

/// The short name an Open Annihilation machine registers for a player.
///
/// It holds the whole name, so it differs wherever the names do. The session
/// messages carry it uncut.
///
/// @param long_name the player's name, as the game shows it
/// @return the mark followed by that name
[[nodiscard]] std::string engine_short_name(std::string_view long_name);

/// Tells whether a peer's names say an Open Annihilation machine registered it.
///
/// @param short_name the player's short name
/// @param long_name the player's long name
/// @return true when the short name is the mark followed by the long name
[[nodiscard]] bool engine_named(std::string_view short_name, std::string_view long_name) noexcept;

/// Binds a session to Kingdoms identity and lets the engine hold a long name.
///
/// Sets the engine's session name limit, then initialises the session on the
/// backend and applies the Kingdoms rules. Guaranteed delivery is left as the
/// caller set it.
///
/// @param[in,out] session Session to bind; any previous state is dropped.
/// @param[in,out] engine Engine the backend drives. Its name limit is replaced.
/// @param backend Engine and I/O callbacks. Its engine must be @p engine.
/// @return False when the application identity cannot be read.
[[nodiscard]] bool bind_identity(
    oa::netgame::session::Session& session,
    oa::netgame::dplay::Engine& engine,
    const oa::netgame::session::Backend& backend
) noexcept;

} // namespace oa::kingdoms::netgame::session
