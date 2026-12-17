// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_ingame_menus.hpp"

#include "oa/kingdoms/ui/gui/dialog.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <string>

namespace oa::kingdoms::ui::screens_ingame_menus {

namespace {
/// Selects the installed menu for the current kind of battle.
const char* pause_screen(SaveMode mode) {
    return mode == SaveMode::skirmish      ? "f2menuskirmish"
           : mode == SaveMode::multiplayer ? "f2menumultiplayer"
                                           : "f2menusingleplayer";
}
} // namespace

const char* resource(SaveMode battle, Destination destination) noexcept {
    using enum Destination;
    switch (destination) {
    case pause:
        return pause_screen(battle);
    case exit:
        return battle == SaveMode::multiplayer ? "multiplayerexitmenu" : "singleplayerexitmenu";
    case confirm_exit:
        return "yesno";
    case options:
        return "options";
    case information:
        return "gameinformation";
    case load:
        return "loadgame";
    case save:
        return "savegame";
    case diplomacy:
        return "diplomacy";
    case control:
        return "multiplayercontrol";
    default:
        return nullptr;
    }
}

namespace {
namespace owner = ingame_menus;

/// Panel to draw over F2 while another screen owns its controls.
Destination child_panel(std::string_view button) {
    using enum Destination;
    if (button == "Options")
        return options;
    if (button == "GameInfo")
        return information;
    if (button == "Diplomacy")
        return diplomacy;
    if (button == "Control")
        return control;
    if (button == "LoadGame")
        return load;
    if (button == "SaveGame")
        return save;
    return pause;
}

gui::ToolkitAccess access(const owner::Menus& menus) {
    const auto& desktop = menus.desktop;
    return {desktop.store, desktop.hooks, desktop.desktop};
}
} // namespace

Destination preview(SaveMode battle, Destination current, std::string_view button) noexcept {
    using enum Destination;
    switch (current) {
    case pause:
        if (button == "Exit")
            return exit;
        if (button == "Resume")
            return resume;
        return child_panel(button);
    case exit:
        if (button == "ExitToWindows")
            return confirm_exit;
        if (button == "ExitToMainMenu")
            return main_menu;
        if (button == "Restart" && battle != SaveMode::multiplayer)
            return restart;
        if (button == "Cancel")
            return pause;
        break;
    case confirm_exit:
        if (button == "Yes")
            return quit;
        if (button == "No")
            return exit;
        break;
    default:
        if (button == "Cancel" || button == "Ok")
            return pause;
        break;
    }
    return current;
}

bool Binding::open(SaveMode& battle) {
    const auto& dialogs = menus_.dialogs;
    switch (dialogs.mission_kind(dialogs.context, menus_.game.mission)) {
    case 1:
        battle = SaveMode::campaign;
        break;
    case 2:
        battle = SaveMode::skirmish;
        break;
    case 3:
        battle = SaveMode::multiplayer;
        break;
    default:
        return false;
    }
    if (menus_.f2_open)
        pause_ = owner::ui_open_f2_dialog(menus_);
    else if (const auto ref = owner::ui_open_f2_menu(menus_))
        pause_ = access(menus_).resolve<owner::BattleMenu>(ref);
    return pause_ != nullptr;
}

bool Binding::control_enabled() const {
    const auto* control =
        gui::window_named(menus_.desktop, pause_->dialog.help.window, "Control", "Button");
    return control && control->state_index != 0;
}

void Binding::close(owner::BattleMenu*& panel) {
    const auto ref = access(menus_).reference(panel);
    const auto& store = menus_.desktop.store;
    if (panel == pause_) {
        owner::ui_destroy_f2_menu(*panel, menus_);
    } else {
        // A departure already releases this hold. Cancel and Restart leave it to us.
        if (panel->held) {
            menus_.screen.release_desktop(menus_.screen.context, panel->held);
            store.release(store.context, panel->held);
            panel->held = 0;
        }
        frontend::screens::close_dialog(panel->dialog, menus_.counts, menus_.screen);
    }
    store.release(store.context, ref);
    panel = nullptr;
}

Destination Binding::leave(owner::Click click) {
    using enum Destination;
    frontend::screens::ui_handle_leave_match_clicks(
        *exit_, click, menus_.game, menus_.counts, menus_.screen
    );
    if (!exit_->dialog.help.window.close)
        return exit;
    close(exit_);
    if (pending_.source) {
        pending_ = {};
        close(pause_);
        return quit;
    }
    if (menus_.game.restart || (menus_.game.link_flags & 2u)) {
        close(pause_);
        return menus_.game.restart ? restart : main_menu;
    }
    return pause;
}

Destination Binding::activate(Destination current, std::string_view button) {
    using enum Destination;
    if (current == confirm_exit) {
        if (button == "Yes" && pending_.source) {
            // Surrender the active mission before the frontend leaves the system.
            menus_.screen.dismiss_view(menus_.screen.context, menus_.game.mission_object);
            return leave(pending_);
        }
        if (button == "No") {
            pending_ = {};
            return exit;
        }
        return current;
    }
    if (current != pause && current != exit)
        return button == "Cancel" || button == "Ok" ? pause : current;

    auto& panel = current == pause ? *pause_ : *exit_;
    auto* source = gui::window_named(
        menus_.desktop, panel.dialog.help.window, std::string(button).c_str(), "Button"
    );
    if (!source || (button == "Control" && !control_enabled()))
        return current;
    const owner::Click click{gui::toolkit_rules::activated_code, access(menus_).reference(source)};
    if (current == exit) {
        if (button == "ExitToWindows") {
            pending_ = click;
            return confirm_exit;
        }
        return leave(click);
    }
    exit_ = owner::ui_bind_pause_menu(*pause_, click, menus_);
    if (exit_)
        return exit;
    if (pause_->dialog.help.window.close) {
        close(pause_);
        return resume;
    }
    return child_panel(button);
}

const char* dismissal(Destination current) noexcept {
    if (current == Destination::pause)
        return "Resume";
    return current == Destination::confirm_exit ? "No" : "Cancel";
}

} // namespace oa::kingdoms::ui::screens_ingame_menus
