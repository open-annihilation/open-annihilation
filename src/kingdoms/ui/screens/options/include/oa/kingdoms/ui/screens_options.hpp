// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/platform/display_modes.hpp"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_options {

using Size = oa::platform::display_modes::Size;
using Display = oa::platform::display_modes::DisplayReport;

/// Returns a saved window size, including Desktop, if both dimensions are valid.
[[nodiscard]] std::optional<Size> saved_size(const platform::Options& preferences);

/// Reads the Visual page's show-blood choice as a battle plays it: the saved
/// choice, or on by default except in German.
/// @param preferences the player's saved options and interface language
/// @return one to draw blood, zero to draw none
[[nodiscard]] uint8_t show_blood(const platform::Options& preferences);

/// Two columns of a read-only information list, in display order.
struct Row {
    std::string left;
    std::string right;
};

/// The options dialog or an information panel. The installed controls keep
/// their own pictures, fonts, help and names. Coordinates are menu pixels.
class Screen {
  public:

    /// Loads Options on Interface, keeping edits private until OK.
    /// The store and preferences must outlive the screen.
    /// A window resized by hand supplies its new dimensions in resized.
    Screen(
        const AssetStore& store,
        platform::Options& preferences,
        const Display& display,
        Size resized = {}
    );

    /// Opens the Game Information preview on Game Settings. The installed
    /// shell determines which pages the player can select.
    Screen(AssetStore& store, std::span<const Row> rows, const std::string& language = {});
    /// Releases the screen and any edits still pending.
    ~Screen();

    /// The resource taking input, without its directory or extension.
    [[nodiscard]] std::string_view page() const;
    /// The installed controls in drawing order, including the dialog picture.
    [[nodiscard]] oa::formats::gui::Widget drawing() const;
    /// Highlights help and drags a captured thumb.
    void move(int32_t x, int32_t y);
    /// Captures a control under the pointer.
    void press(int32_t x, int32_t y);
    /// Activates the pressed control if still over it, or ends a drag.
    void release(int32_t x, int32_t y);
    /// Repeats a held track or arrow once its delay has passed.
    /// @return true if the screen needs repainting
    [[nodiscard]] bool pulse();
    /// Steps the focused slider.
    /// @param increase true for right and up, false for left and down
    void arrow(bool increase);
    /// Routes a key to the active dialog, including localized confirmation shortcuts.
    void key(int32_t code);
    /// Sends Enter or Escape. The cursor confirmation inhibits Enter.
    void finish(bool escape);
    /// True once the owner should uncover the previous screen.
    [[nodiscard]] bool closed() const;
    /// True if the player saved the edits.
    [[nodiscard]] bool accepted() const;
    /// The requested window size. Zero by zero means Desktop.
    [[nodiscard]] Size size() const;
    /// Whether the system should draw the game's cursor.
    [[nodiscard]] bool hardware_cursor() const;

  private:

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace oa::kingdoms::ui::screens_options
