// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/library/screen.hpp"

namespace oa::ui::settings {

struct SwitchHooks;

/// Hosts the shared Settings dialog over the Kingdoms menu.
class SettingsDialog {
  public:

    /// Centres Settings over the menu, with the last accepted choices.
    ///
    /// @param viewport the available width and height in points
    /// @param fonts the menu's text faces, kept by the host
    /// @param hooks profile maintained by the shell while the menu is open
    /// @param game current match restrictions
    void open(
        kit::Point viewport,
        oa::platform::text_font::FontStack* fonts,
        const SwitchHooks& hooks,
        const engine_settings::GameState& game
    );

    /// Locates the dialog's controls in the menu.
    ///
    /// @return the top left of the dialog in points
    [[nodiscard]] kit::Point origin() const noexcept { return origin_; }

    /// Builds the controls for painting, reading and automation.
    ///
    /// @return the dialog's display list in local points
    [[nodiscard]] kit::DisplayList layout() const;

    /// Paints the current controls.
    ///
    /// @param canvas the full menu canvas
    /// @param list the result of layout
    void draw(const kit::Canvas& canvas, const kit::DisplayList& list) const;

    /// Routes a keyboard or controller action.
    ///
    /// @param key the key's meaning
    /// @return true to dismiss Settings
    [[nodiscard]] bool key(kit::Key key);

    /// Scrolls the pane at the pointer.
    /// @param x pointer column in menu points
    /// @param y pointer row in menu points
    /// @param notches wheel travel, positive towards the top
    /// @return true to dismiss Settings
    [[nodiscard]] bool wheel(int x, int y, float notches);

    /// Routes a mouse or touch event.
    ///
    /// @param kind the pointer action
    /// @param x the column in menu points
    /// @param y the row in menu points
    /// @return true to dismiss Settings
    [[nodiscard]] bool pointer(library::PointerKind kind, int x, int y);

    /// Consumes game preferences on OK, leaving cancelled edits alone.
    /// @return the accepted settings while the dialog owns them, or null
    [[nodiscard]] const engine_settings::EngineSettings* take_game_settings() noexcept {
        if (!options_pending_)
            return nullptr;
        options_pending_ = false;
        return &current_;
    }

  private:

    /// Keeps the player's choices on OK.
    ///
    /// @param action the result of an event
    /// @return true on OK and Cancel
    [[nodiscard]] bool finish(engine_settings::DialogAction action);

    bool options_pending_{};
    const SwitchHooks* hooks_{};
    kit::Point origin_{};
    kit::Fonts fonts_{};
    engine_settings::EngineSettings current_{engine_settings::default_settings({})};
    engine_settings::Dialog dialog_{};
};

} // namespace oa::ui::settings
