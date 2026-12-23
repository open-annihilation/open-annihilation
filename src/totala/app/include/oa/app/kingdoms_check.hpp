// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms folder route of --check-game-files.
#pragma once

#include "oa/app/shell/game_files_hooks.hpp"
#include "oa/ui/game_files.hpp"

#include <string>

namespace oa::app {

/// Drives the same picker, touch controls and copy as a player. The picker supplies the
/// source on the main thread, leaving the device's destination to the platform.
class KingdomsCheck {
  public:

    /// Prepares the check and makes its platform hooks.
    ///
    /// @param source absolute path of the game folder to choose, in UTF-8
    /// @return the hooks to install before opening the screen
    [[nodiscard]] GameFilesHooks install(std::string source);

    /// Runs one pass after the screen has drawn.
    ///
    /// @param context the check
    /// @param screen the running Game files screen
    template <class Screen>
    static void pass(void* context, Screen& screen) {
        auto& check = *static_cast<KingdomsCheck*>(context);
        const auto control = check.next(
            screen.model(), screen.layout(), screen.held_sources(), screen.waits_for_events_only()
        );
        if (control != ui::game_files::ControlKind::none && !screen.tap({control}))
            check.failure_ = "the requested control is missing";
        if (!check.failure_.empty())
            screen.request_quit();
    }

    /// Prints the verdict after the runtime ends.
    ///
    /// @param status the runtime's exit status
    /// @return zero only after a complete route and a successful start
    [[nodiscard]] int finish(int status) const;

  private:

    /// Checks the screen before each tap and waits while the worker copies the game.
    ///
    /// @param model the current step and parts
    /// @param layout the controls and text drawn this pass
    /// @param held how many picker sources the screen still holds
    /// @param idle whether the screen would wait indefinitely for input
    /// @return the next control to tap, or none
    [[nodiscard]] ui::game_files::ControlKind next(
        const ui::game_files::Model& model,
        const ui::game_files::Layout& layout,
        std::size_t held,
        bool idle
    );

    std::string first_package_{}; ///< optional pick to cancel before choosing source_
    std::string source_{};
    ui::game_files::Step expected_{ui::game_files::Step::first_run};
    bool played_{};
    std::string failure_{};
};

/// Returns the check shared by the picker, the screen and the verdict.
///
/// @return the check for this run
[[nodiscard]] KingdomsCheck& kingdoms_check();

/// Delivers the result to the check that drove this start.
///
/// @param options the options that named the game
/// @param status the game's exit status
/// @param other the check for Total Annihilation
/// @return the selected check's verdict
template <class OptionsType>
[[nodiscard]] int
finish_files_check(const OptionsType& options, int status, int (*other)(const OptionsType&, int)) {
    return options.game == "kingdoms" ? kingdoms_check().finish(status) : other(options, status);
}

} // namespace oa::app
