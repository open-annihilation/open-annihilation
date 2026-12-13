// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text startup and the unnamed calls that forward to the font handler.
// This unit declares no routine.

#include "oa/kingdoms/ui/text.hpp"

namespace oa::kingdoms::ui::text::startup {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::text::startup
