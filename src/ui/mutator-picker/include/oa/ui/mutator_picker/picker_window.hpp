// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window the mutator picker and the brain picker share: its rows and
// columns, its footer and the widths of its buttons and drop-downs, all in
// the sizes Settings gives its own.
#pragma once

#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstdint>
#include <string_view>

namespace oa::ui::mutator_picker {

/// A picker's window's rows and columns, in points.
struct PickerWindow {
    int32_t width{};          ///< the window's width
    int32_t height{};         ///< the window's height
    int32_t padding{};        ///< Kit 2's window padding, as Settings keeps it
    int32_t left{};           ///< the content's left column
    int32_t right{};          ///< the column after the content's last
    int32_t header_height{};  ///< the header's band: Kit 2's window header, Compact's at Compact
    int32_t body_top{};       ///< the first row under the header's rule
    int32_t footer_rule{};    ///< the row of the line over the footer
    int32_t footer_top{};     ///< the footer's first row
    int32_t footer_height{};  ///< the footer's rows under its line: Kit 2's window footer
    int32_t button_top{};     ///< the footer's buttons' top row
    int32_t control_height{}; ///< Kit 2's control height: the buttons, the fields and the strips
    int32_t gap{};            ///< the rows between stacked parts
    int32_t bottom_gap{};     ///< the rows between the panes and the footer's rule: a space
};

/// Returns a picker's window's rows and columns, in the sizes Settings gives
/// its window: Kit 2's window header at Regular and Large and Compact's band
/// at Compact, Kit 2's window padding, and Kit 2's window footer with its
/// controls in the middle. Stacked parts sit a space apart at Compact and
/// Kit 2's row gap apart at Regular and Large, as the Library's do.
///
/// @param size_class the size class
/// @param size the window's size
/// @return the window
[[nodiscard]] PickerWindow picker_window(kit::SizeClass size_class, kit::Point size) noexcept;

/// Returns a button's width as Settings sizes its buttons (Cancel, OK): its
/// caption in the regular font with two spaces either side, and at least
/// twice the control height.
///
/// @param fonts the fonts
/// @param metrics the class's metrics
/// @param caption the words, already looked up
/// @return the width, in points
[[nodiscard]] int32_t
picker_button_width(const kit::Fonts& fonts, const kit::Metrics& metrics, std::string_view caption);

/// Returns a drop-down's width: Settings' choice_width, or as wide as its
/// widest choice, up to the room it has.
///
/// @param metrics the class's metrics
/// @param widest the widest choice in the regular font, in points
/// @param room the room, in points
/// @return the width, in points
[[nodiscard]] int32_t
picker_choice_width(const kit::Metrics& metrics, int32_t widest, int32_t room) noexcept;

/// Appends the footer's band and its line, as tall as the window's footer.
///
/// @param[in,out] list the display list
/// @param metrics the class's metrics
/// @param window the window
void add_picker_footer(
    kit::DisplayList& list, const kit::Metrics& metrics, const PickerWindow& window
);

} // namespace oa::ui::mutator_picker
