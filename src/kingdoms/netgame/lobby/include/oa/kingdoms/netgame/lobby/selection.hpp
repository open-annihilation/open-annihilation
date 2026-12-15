// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>

namespace oa::kingdoms::ui::frontend {
struct SelectGame;

namespace screens {
struct ScreenHooks;
}
} // namespace oa::kingdoms::ui::frontend

namespace oa::kingdoms::netgame::records {
struct Session;
}

namespace oa::kingdoms::netgame::lobby {

/// Sets the game search address, leaving bytes after the terminator untouched.
///
/// @param[in,out] dialog game list that displays and uses the address
/// @param address zero-terminated address, empty for the local subnet
/// @quirk Only the first fifteen characters fit before the terminator.
void net_copy_search_address(ui::frontend::SelectGame& dialog, const char* address);

/// Applies the host's decision and clears the selection before releasing the display lock.
///
/// Confirmation sends the rejection before emptying the seat. The session
/// refresh and player setup precede the match update. Other answers keep the seat.
///
/// @param[in,out] session match with seat status, session refresh and match update services
/// @param[in,out] selected playing seat index (0 through 9 on confirmation), set to -1 on exit
/// @param answer full dialog result, 1 to reject the selected player
/// @param screen display lock lookup, acquisition and release, required on both paths
void net_reject_selected_seat(
    records::Session& session,
    int32_t& selected,
    int32_t answer,
    const ui::frontend::screens::ScreenHooks& screen
);

} // namespace oa::kingdoms::netgame::lobby
