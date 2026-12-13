// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map chooser, player profiles, and the campaign book.

#include "oa/kingdoms/ui/frontend/profiles.hpp"

namespace oa::kingdoms::ui::frontend::profiles {
namespace {

constexpr std::string_view k_profile_names[] = {
    "ui_open_map_chooser",
    "ui_confirm_delete_profile",
    "ui_rename_player",
    "ui_handle_player_profile_clicks",
    "ui_handle_campaign_book_clicks",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_profile_names;
}

} // namespace oa::kingdoms::ui::frontend::profiles
