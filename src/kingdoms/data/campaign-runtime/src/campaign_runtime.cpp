// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module umbrella. A call names the routine and ends the program.

#include "oa/kingdoms/data/campaign_runtime.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::data::campaign_runtime {

std::span<const std::string_view> not_implemented_routines() noexcept {
    static const std::array<std::string_view, not_implemented_count> names = [] {
        std::array<std::string_view, not_implemented_count> out{};
        std::size_t n = 0;
        auto add = [&](std::span<const std::string_view> part, std::size_t expect) {
            if (part.size() != expect)
                not_implemented("campaign runtime layout");
            for (const std::string_view name : part)
                out[n++] = name;
        };
        add(instance::not_implemented_routines(), instance::not_implemented_count);
        add(progress::not_implemented_routines(), progress::not_implemented_count);
        return out;
    }();
    return names;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::data::campaign_runtime
