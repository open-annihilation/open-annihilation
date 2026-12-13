// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map chooser, player profiles, and the campaign book.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend::profiles {

/// Names the profile and map-chooser routines that have no body yet.
///
/// ui_open_map_chooser opens the map chooser.
/// ui_confirm_delete_profile handles the player dialog's clicks. The name is known to be wrong.
/// ui_rename_player enables or disables OK from the edit text and the list. It does not write the list. The name is known to be wrong.
/// ui_handle_player_profile_clicks handles clicks on the profile list.
/// ui_handle_campaign_book_clicks handles clicks in the campaign book.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::frontend::profiles
