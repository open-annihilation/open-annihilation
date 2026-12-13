// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named profile and map-chooser routines have no body yet.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

using std::string_view;

constexpr string_view k_profiles[] = {
    "ui_open_map_chooser",
    "ui_confirm_delete_profile",
    "ui_rename_player",
    "ui_handle_player_profile_clicks",
    "ui_handle_campaign_book_clicks",
};

} // namespace

void check_profiles() {
    const auto names = oa::kingdoms::ui::frontend::profiles::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_profiles / sizeof k_profiles[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_profiles / sizeof k_profiles[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_profiles[i]);
    }
}
