// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The options dialog and the visual page.

#include "oa/kingdoms/ui/frontend/options.hpp"

namespace oa::kingdoms::ui::frontend::options {
namespace {

constexpr std::string_view k_option_names[] = {
    "ui_bind_visual_options",
    "ui_format_screen_size",
    "ui_apply_visual_defaults",
    "ui_select_visual_page",
    "ui_open_options",
    "ui_open_options_section",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_option_names;
}

} // namespace oa::kingdoms::ui::frontend::options
