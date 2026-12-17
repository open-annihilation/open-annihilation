// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Navigation between the installed battle dialogs and the match.
#pragma once

#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"

#include <stdint.h>
#include <string_view>

namespace oa::kingdoms::ui::screens_ingame_menus {

using screens_loadsave::SaveMode;

/// A dialog to show or a request for the battle owner.
enum class Destination : uint8_t {
    pause,
    exit,
    confirm_exit,
    options,
    information,
    load,
    save,
    diplomacy,
    control,
    resume,
    restart,
    main_menu,
    quit
};

/// Selects the installed dialog for this battle.
///
/// @param battle the current game type
/// @param destination the requested dialog or action
/// @return the resource stem, or null for an action outside the menus
[[nodiscard]] const char* resource(SaveMode battle, Destination destination) noexcept;

/// Routes a title preview without a running battle.
///
/// @param battle the current game type
/// @param current the dialog taking input
/// @param button the button's name from the screen
/// @return the next dialog or action, unchanged for an unrelated control
[[nodiscard]] Destination
preview(SaveMode battle, Destination current, std::string_view button) noexcept;

/// Borrows the battle desktop. Dialogs and their holds belong to that desktop.
class Binding {
  public:

    /// @param menus mission, players, desktop and frontend services for this match
    explicit Binding(ingame_menus::Menus& menus) : menus_(menus) {}

    /// Opens F2 or attaches to the dialog already held by the desktop.
    /// @param[out] battle type selected by the mission
    /// @return true when the desktop supplied the dialog
    [[nodiscard]] bool open(SaveMode& battle);

    /// @return whether the desktop permits the multiplayer Control button
    [[nodiscard]] bool control_enabled() const;

    /// Delivers an installed button to the owner of the topmost dialog.
    /// @param current dialog receiving input
    /// @param button activated control name
    /// @return the next visible panel or the completed match action
    [[nodiscard]] Destination activate(Destination current, std::string_view button);

  private:

    ingame_menus::Menus& menus_;
    ingame_menus::BattleMenu* pause_{};
    ingame_menus::BattleMenu* exit_{};
    ingame_menus::Click pending_{};

    /// Sends a leave request to the frontend and closes completed panels.
    /// @param click exit dialog notification
    /// @return the next panel or completed action
    Destination leave(ingame_menus::Click click);
    /// Releases a dialog and its desktop hold.
    /// @param[in,out] panel cleared after release
    void close(ingame_menus::BattleMenu*& panel);
};

/// @param current dialog taking input
/// @return the installed action bound to Escape or controller Back
[[nodiscard]] const char* dismissal(Destination current) noexcept;

/// The system exit question shown on the Yes and No dialog.
inline constexpr char exit_question[] = "Surrender this battle and exit to the system?";

} // namespace oa::kingdoms::ui::screens_ingame_menus
