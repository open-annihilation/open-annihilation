// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/ui/kit/components.hpp"

#include <chrono>
#include <optional>

namespace oa::kingdoms::ui::screens_multiplayer {

/// Keeps the selection and pending deletion together while the session owns playback.
struct Recordings {
    std::vector<Recording> files;
    int selected{};
    int first{};
    std::optional<int> held_row{};
    std::optional<int> last_click{};
    std::chrono::steady_clock::time_point when{};
    bool asking{};
    bool refused{};
    std::string hover;
    std::string held;
    std::string help;
    /// Returns the modal button at this pixel or an empty name.
    [[nodiscard]] std::string_view answer(int x, int y) const;
    /// Matches confirmation and dismissal sounds to the current dialog.
    void sound(const Session& session, std::string_view name) const;
    std::string message;
    /// The recording whose map picture has been asked for.
    std::filesystem::path pictured;
    std::unique_ptr<oa::platform::text_font::FontStack> fonts;

    /// Reads the active mod's folder without following file links.
    /// @param session folder and recording reader
    void read(const Session& session);
    /// Handles the list, buttons and confirmation.
    /// @param name the control's name
    /// @param twice a second click in the same row
    /// @param[out] value file requested for playback
    /// @return the action for the owner
    Action press(std::string_view name, bool twice, std::string& value);
    /// Returns the file under the pointer, omitting partial and unoccupied rows.
    [[nodiscard]] std::optional<int> row_at(int x, int y) const;
    /// Moves selection and scrolls it into view.
    /// @param row requested row
    void select(int row);
    /// Paints the connection button and optionally the list.
    /// @param[in,out] frame the menu
    /// @param list true while the dialog is open
    /// @param session the active mod's folder and the map pictures
    void draw(present::surface::Frame& frame, bool list, const Session& session);
};

/// Builds controls with the same bounds the kit paints.
[[nodiscard]] formats::gui::Widget recording_panel();

} // namespace oa::kingdoms::ui::screens_multiplayer
