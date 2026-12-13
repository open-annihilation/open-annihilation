// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The options dialog and the visual page.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend::options {

/// Names the options routines that have no body yet.
///
/// ui_bind_visual_options binds the visual option controls.
/// ui_format_screen_size refreshes the visual page. The name is known to be wrong.
/// ui_apply_visual_defaults handles a click on the visual page. Restoring the defaults is one branch. The name is known to be wrong.
/// ui_select_visual_page answers the hardware-cursor question by turning that cursor off. The name is known to be wrong.
/// ui_open_options opens the options dialog.
/// ui_open_options_section opens one options section.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::frontend::options
