// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "diplomacy.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::app {
namespace menus = ui::ingame_menus;

std::unique_ptr<DiplomacyScreen> DiplomacyScreen::open(
    const AssetStore& store,
    int32_t width,
    int32_t height,
    KingdomsGame& game,
    ui::console::ConsoleDialog& console,
    const DiplomacyServices& services,
    std::string& problem
) {
    std::unique_ptr<DiplomacyScreen> box(new DiplomacyScreen(game, console, services));
    problem = box->load(
        store, "diplomacy", width, height, static_cast<uint32_t>(sizeof(menus::Diplomacy))
    );
    if (!problem.empty())
        return {};
    menus::ui_bind_alliance_toggles(
        box->record<menus::Diplomacy>(),
        game,
        console,
        box->desk_->records(),
        box->screen_,
        box->row_hooks()
    );
    box->desk_->apply();
    return box;
}

void DiplomacyScreen::run_button(oa_ref32 button) {
    auto hooks = action_hooks(services_.context);
    hooks.share_units = services_.share_units;
    hooks.share_map = services_.share_map;
    menus::ui_handle_diplomacy_buttons(
        record<menus::Diplomacy>(),
        {ui::gui::toolkit_rules::activated_code, button},
        game_,
        console_,
        hooks
    );
}

void DiplomacyScreen::check_players() {
    menus::ui_reset_diplomacy_for_players(
        record<menus::Diplomacy>(),
        game_,
        console_,
        desk_->records(),
        screen_,
        row_hooks(),
        dialogs_
    );
}

} // namespace oa::kingdoms::app
