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

/// Reads the saved settings the Kingdoms window can apply.
[[nodiscard]] MenuDisplay display_choices(const oa::platform::preferences::Values& saved);

/// Hosts the game's six sections in the shared dialog. OK writes just the
/// changed keys to the active profile. Cancel drops all edits.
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

    /// Whether Escape with no selection opens the pause menu.
    bool escape_opens_menu() const {
        const auto stored = saved_.find("kingdoms.controls.escape");
        return stored != saved_.end() && stored->second == "1";
    }

    /// Returns the choices accepted for the running window.
    [[nodiscard]] MenuDisplay display() const { return display_choices(saved_); }

    /// Centres Settings over the menu, with the last accepted choices.
    ///
    /// @param viewport the available width and height in points
    /// @param fonts the menu's text faces, kept by the host
    /// @param details the installations the game has opened
    /// @param request current restrictions on changing games
    /// @param hooks game profile and folder actions supplied by the shell
    /// @param game current match restrictions
    /// @param kingdoms_sections the main menu's six sections; a battle menu
    ///        uses the shared sections instead
    void open(
        kit::Point viewport,
        oa::platform::text_font::FontStack* fonts,
        const GameDetails& details,
        const OpenRequest& request,
        const SwitchHooks& hooks,
        const engine_settings::GameState& game,
        bool kingdoms_sections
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

    Command command_{};
    std::size_t last_page_{};
    /// Choice ids and captions for the language page. The rows keep views of them.
    std::vector<std::string> language_ids_{};
    std::vector<std::string> language_names_{};
    std::vector<std::string_view> language_id_views_{};
    std::vector<std::string_view> language_name_views_{};
    std::vector<kit::PreferenceRow> language_rows_{};
    std::filesystem::path profile_{};
    oa::platform::preferences::Values saved_{};
    std::vector<kit::PreferenceRow> games_{};
    std::vector<kit::PreferenceRow> mods_{};
    bool options_pending_{};
    const SwitchHooks* hooks_{};
    kit::Point origin_{};
    kit::Fonts fonts_{};
    engine_settings::EngineSettings current_{engine_settings::default_settings({})};
    engine_settings::Dialog dialog_{};
};

} // namespace oa::ui::settings
