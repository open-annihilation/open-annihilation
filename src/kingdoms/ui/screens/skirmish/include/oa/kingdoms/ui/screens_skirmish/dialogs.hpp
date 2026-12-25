// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map and player dialogs used before a match.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::ui::screens_skirmish {

/// The owner redraws on changed and dismisses the dialog on cancel or accept.
enum class DialogAction { none, changed, cancel, accept, main_menu };

/// The campaign owns the selected player and the saved-game folders that
/// populate Change User. An empty folder keeps the list in memory.
struct PlayerProfiles {
    std::vector<std::string> names{};
    std::string current{};
    std::filesystem::path folder{};
};

/// Binds one open dialog to its controls. The owner keeps the widget tree
/// alive and in place until the next opening or dismissal.
class Dialogs {
  public:

    /// Shares the campaign player list across dialog lifetimes.
    /// @param store optional game files for the deletion question
    /// @param[in,out] players list and active name, kept alive by the caller
    Dialogs(const AssetStore* store, PlayerProfiles& players);
    /// Releases the dialog records.
    ~Dialogs();
    Dialogs(const Dialogs&) = delete;
    Dialogs& operator=(const Dialogs&) = delete;

    /// Opens the map chooser or the read-only viewer.
    /// @param[in,out] root loaded dialog with its row templates
    /// @param view_only true for the viewer
    /// @param current map to restore on Cancel
    /// @return false when the required controls are absent
    [[nodiscard]] bool
    open_map(oa::formats::gui::Widget& root, bool view_only, std::string_view current);

    /// Opens the player list from the campaign and its saved-game folders.
    /// @param[in,out] root loaded dialog with its name template
    /// @param current active profile, or empty to keep the current choice
    /// @return false when the required controls are absent
    [[nodiscard]] bool open_players(oa::formats::gui::Widget& root, std::string_view current);

    /// Updates the preview without changing the map saved for Cancel.
    /// @param name name of the highlighted map
    void select_map(std::string_view name);

    /// Delivers a notification after the list or button has handled its input.
    /// @param[in,out] control sender in the current tree
    /// @param double_click true on a second press of the same list item
    /// @return change for the caller to apply
    [[nodiscard]] DialogAction click(oa::formats::gui::Widget& control, bool double_click = false);

    /// Handles a name edit, acceptance, cancellation or a deletion answer.
    /// @param key character or keyboard code
    /// @param held the modifier keys held with it
    /// @return change for the caller to apply
    [[nodiscard]] DialogAction key(int32_t key, gui::LineModifiers held = {});

    /// Returns the active name, updated on acceptance.
    /// @return accepted profile
    [[nodiscard]] std::string player() const;

    /// Returns the names available in the player list.
    /// @return player names in list order
    [[nodiscard]] const std::vector<std::string>& players() const;

    /// Returns the highlighted map or the original map after cancellation.
    /// @return current map name
    [[nodiscard]] const std::string& map() const;

    /// Returns the pending deletion question, empty outside a confirmation.
    /// @return confirmation text or an empty string
    [[nodiscard]] const std::string& question() const;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::ui::screens_skirmish
