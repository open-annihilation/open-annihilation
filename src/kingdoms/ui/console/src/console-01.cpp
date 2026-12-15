// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Status-label counts for the Kingdoms in-game console. This unit declares no routine.

#include "oa/kingdoms/ui/console.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::ui::console {
namespace {

static_assert(ready_label_count + ground_label_count + air_label_count + order_label_count == 77);

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    static constexpr std::string_view pending[] = {"core_register_startup_hooks"};
    return pending;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::ui::console
