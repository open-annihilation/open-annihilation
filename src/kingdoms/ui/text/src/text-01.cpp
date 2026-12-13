// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The kerning table and the 1-bit character raster. This unit declares no
// routine. A call names the routine and ends the program.

#include "oa/kingdoms/ui/text.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::ui::text {
namespace kerning {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace kerning

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::ui::text
