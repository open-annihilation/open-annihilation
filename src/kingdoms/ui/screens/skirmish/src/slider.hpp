// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The room's horizontal limit and the dialogs' vertical scroll bars.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <array>
#include <optional>
#include <span>

namespace oa::kingdoms::ui::gui {
class ToolkitAccess;
struct WindowNotify;
} // namespace oa::kingdoms::ui::gui

namespace oa::kingdoms::ui::screens_skirmish {

/// Owns a slider, its three buttons and their capture while the panel is open.
class Slider {
  public:

    KingdomsSlider units{};

    /// Binds all three children to the installed control, retained until the panel closes.
    /// @param[in,out] slider installed track with a thumb and two arrow buttons
    /// @return false for missing buttons or an empty track
    [[nodiscard]] bool bind(formats::gui::Widget& slider);

    /// Changes the upper limit. A list without hidden rows disables the bar.
    /// @param maximum last index, or zero to disable the bar
    void range(int32_t maximum);

    /// Places the rows and updates the list's scroll bar together.
    /// @param[in,out] list list owning the rows and the bound slider
    /// @param[in,out] rows children with parents resolved in the list's store
    void layout(KingdomsListBox& list, std::span<KingdomsWindow> rows);

    /// Clamps the index and paints the thumb without sending an activation.
    /// @param value requested slider index
    void position(int32_t value);

    /// Presses a button or the track itself. Coordinates are absolute, along
    /// the track first and across it second. Omit the latter for an axial press.
    /// @param[in,out] child control under the pointer
    /// @param along pointer position along the track in pixels
    /// @param across perpendicular position in pixels
    /// @return true when this slider took the press
    [[nodiscard]] bool
    press(formats::gui::Widget& child, int32_t along, std::optional<int32_t> across = {});

    /// Tracks a held pointer at the same coordinates as press.
    /// @param along pointer position along the track in pixels
    /// @param across perpendicular position in pixels
    /// @return true while this slider holds capture
    [[nodiscard]] bool move(int32_t along, std::optional<int32_t> across = {});

    /// Drops capture, including when the pointer has left the slider.
    /// @return true when this slider held capture
    [[nodiscard]] bool release();

    /// Handles arrow and page keys while the slider has focus.
    /// @param code key code from the desktop
    /// @return true for a handled key
    [[nodiscard]] bool key(int32_t code);

  private:

    KingdomsSButton thumb_{};
    KingdomsSButton inc_{};
    KingdomsSButton dec_{};
    KingdomsUiBlock desktop_{};
    gui::WindowMessage message_{};
    formats::gui::Widget* panel_{};
    std::array<oa_ref32, 3> children_{};
    char bar_name_[7]{"slider"};
    char thumb_name_[8]{"sbutton"};
    char inc_name_[10]{"incbutton"};
    char dec_name_[10]{"decbutton"};
    bool horizontal_{};

    /// Binds the shared operations to the records in this owner.
    /// @return access resolving references in this slider
    [[nodiscard]] gui::ToolkitAccess access();
    /// Resolves a slider child to its live window.
    /// @param widget button or slider under the pointer
    /// @return live record, or null for a different control
    [[nodiscard]] KingdomsWindow* window(formats::gui::Widget& widget);
    /// Updates the faces and the thumb of the open panel.
    void paint();
    /// Prepares the pointer message whose reference a child sends while dragging.
    /// @param code pointer event
    /// @param along pointer position along the track in pixels
    /// @param across perpendicular position in pixels
    void point(int32_t code, int32_t along, std::optional<int32_t> across);
};

} // namespace oa::kingdoms::ui::screens_skirmish
