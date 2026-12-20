// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <string_view>
#include <utility>
#include <vector>

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/settings/settings.hpp"

namespace oa::ui::settings {

/// The settings in effect and whether the profile asks for the whole desktop.
struct ActiveSettings {
    engine_settings::EngineSettings settings{}; ///< the shell's, or the profile's without one
    /// Desktop is stored as the screen size. Without a stored size the
    /// window keeps its own.
    bool desktop{};
};

/// Reads the settings in effect.
///
/// @param hooks the shell's settings, if it supplies them
/// @param profile the player's preferences; null for none
/// @return the settings
[[nodiscard]] ActiveSettings
active_settings(const SwitchHooks& hooks, const std::filesystem::path* profile);

/// Returns what the window applies of the settings.
///
/// @param active the settings in effect
/// @return the window's choices
[[nodiscard]] MenuDisplay display_choices(const ActiveSettings& active);

/// Hosts the engine's settings dialog, with Kingdoms' own pages after the
/// shared sections. It is the same dialog from every menu. OK keeps the
/// choices in the active profile. Cancel drops all edits.
class SettingsDialog {
  public:

    /// Commands for the game host. Folder actions leave the dialog open.
    enum Command {
        none,
        library,
        play,
        installed,
        other,
        mods,
        saves,
        screenshots,
        recordings,
        change,
        change_ta,
        language_changed,
        atlas,
        key_bindings
    };

    /// Consumes the latest action that needs the surrounding menu.
    Command take_command() { return std::exchange(command_, none); }

    /// The tab the Library opens on for the latest library command.
    [[nodiscard]] library::Tab library_tab() const noexcept { return library_tab_; }

    /// Whether Escape with no selection opens the pause menu.
    bool escape_opens_menu() const { return active_.settings.escape_opens_menu; }

    /// Returns the choices accepted for the running window.
    [[nodiscard]] MenuDisplay display() const { return display_choices(active_); }

    /// Centres Settings over the menu, with the last accepted choices.
    ///
    /// @param viewport the available width and height in points
    /// @param fonts the menu's text faces, kept by the host
    /// @param details the installations the game has opened
    /// @param request current restrictions on changing games
    /// @param hooks game profile and folder actions supplied by the shell
    /// @param game current match restrictions
    /// @param devices the input devices this run has used
    void open(
        kit::Point viewport,
        oa::platform::text_font::FontStack* fonts,
        const GameDetails& details,
        const OpenRequest& request,
        const SwitchHooks& hooks,
        const engine_settings::GameState& game,
        const Overlay::Devices& devices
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
        return &active_.settings;
    }

  private:

    /// Carries out what an event asked for.
    ///
    /// @param action the result of an event
    /// @return true on OK and Cancel
    [[nodiscard]] bool finish(engine_settings::DialogAction action);

    /// Keeps the player's choices on OK.
    void accept();

    Command command_{};
    library::Tab library_tab_{};
    /// The section shown last, which the next opening starts on.
    engine_settings::Page last_page_{engine_settings::Page::controls};
    std::size_t last_registered_{};
    std::filesystem::path profile_{};
    std::vector<kit::PreferenceRow> games_{};
    std::vector<kit::PreferenceRow> mods_{};
    bool options_pending_{};
    const SwitchHooks* hooks_{};
    kit::Point origin_{};
    kit::Fonts fonts_{};
    ActiveSettings active_{};
    /// The dialog opened showing the window's own size.
    bool window_size_shown_{};
    engine_settings::Dialog dialog_{};
};

} // namespace oa::ui::settings
