// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/settings/settings.hpp"

namespace oa::ui::settings {

/// Returns what the window applies of the settings.
///
/// @param active the settings in effect
/// @return the window's choices
[[nodiscard]] MenuDisplay display_choices(const engine_settings::EngineSettings& active);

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
    bool escape_opens_menu() const { return active_.escape_opens_menu; }

    /// Returns the choices accepted for the running window.
    [[nodiscard]] MenuDisplay display() const { return display_choices(active_); }

    /// Opens Settings with the last accepted choices.
    ///
    /// @param size_class the class the dialog is laid out at
    /// @param window the game's window and the sizes its display offers
    /// @param acceleration what the renderer does now
    /// @param fonts the menu's text faces, kept by the host
    /// @param details the installations the game has opened
    /// @param request current restrictions on changing games
    /// @param hooks game profile and folder actions supplied by the shell
    /// @param game current match restrictions
    /// @param devices the input devices this run has used
    /// @param packs lists the graphics packs installed for the game
    /// @param stats tells whether the performance statistics show in this run
    void open(
        kit::SizeClass size_class,
        const Overlay::GameWindow& window,
        const engine_settings::AccelerationStatus& acceleration,
        oa::platform::text_font::FontStack* fonts,
        const GameDetails& details,
        const game_switch::OpenRequest& request,
        const game_switch::SwitchHooks& hooks,
        const engine_settings::GameState& game,
        const Overlay::Devices& devices,
        const Overlay::GraphicsPacks& packs = {},
        const Overlay::FrameStats& stats = {}
    );

    /// Lays the open dialog out at a size class.
    ///
    /// @param size_class the class
    /// @return the dialog's width and height, in points
    kit::Point resize(kit::SizeClass size_class);

    /// Consumes the Screen size moved to on the slider and accepted with OK.
    ///
    /// @return the size; empty when the slider was not moved
    [[nodiscard]] std::optional<engine_settings::ScreenSize> take_screen_size() noexcept {
        return std::exchange(screen_size_moved_, std::nullopt);
    }

    /// Consumes Welcome setup's SHOW AGAIN, accepted with OK.
    [[nodiscard]] bool take_welcome_again() noexcept {
        return std::exchange(welcome_again_, false);
    }

    /// The interface size the dialog shows, as kit::layer_viewport takes it.
    /// It takes effect as it is chosen, and Cancel puts the accepted one back.
    [[nodiscard]] int32_t interface_percent() const;

    /// Tells once whether an event changed what the dialog shows.
    [[nodiscard]] bool take_redraw() noexcept { return std::exchange(redraw_, false); }

    /// Builds the controls for painting, reading and automation.
    ///
    /// @return the dialog's display list in local points
    [[nodiscard]] kit::DisplayList layout() const;

    /// Paints the current controls.
    ///
    /// @param canvas a canvas whose first point is the dialog's
    /// @param list the result of layout
    void draw(const kit::Canvas& canvas, const kit::DisplayList& list) const;

    /// Routes a keyboard or controller action.
    ///
    /// @param key the key's meaning
    /// @return true to dismiss Settings
    [[nodiscard]] bool key(kit::Key key);

    /// Scrolls the pane at the pointer.
    /// @param x pointer column in the dialog's points
    /// @param y pointer row in the dialog's points
    /// @param notches wheel travel, positive towards the top
    /// @return true to dismiss Settings
    [[nodiscard]] bool wheel(int x, int y, float notches);

    /// Routes a mouse or touch event.
    ///
    /// @param kind the pointer action
    /// @param x the column in the dialog's points
    /// @param y the row in the dialog's points
    /// @return true to dismiss Settings
    [[nodiscard]] bool pointer(library::PointerKind kind, int x, int y);

    /// Consumes game preferences on OK, leaving cancelled edits alone.
    /// @return the accepted settings while the dialog owns them, or null
    [[nodiscard]] const engine_settings::EngineSettings* take_game_settings() noexcept {
        if (!options_pending_)
            return nullptr;
        options_pending_ = false;
        return &active_;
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
    bool redraw_{};
    bool welcome_again_{};
    const game_switch::SwitchHooks* hooks_{};
    kit::Fonts fonts_{};
    engine_settings::EngineSettings active_{};
    /// The stored choice of the performance statistics, which the state the
    /// dialog opened with may differ from.
    bool stored_frame_stats_{};
    /// The dialog opened showing the window's own size.
    bool window_size_shown_{};
    std::optional<engine_settings::ScreenSize> screen_size_moved_{};
    engine_settings::Dialog dialog_{};
};

} // namespace oa::ui::settings
