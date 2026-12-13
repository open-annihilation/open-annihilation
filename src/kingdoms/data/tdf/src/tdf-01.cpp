// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The quick-start profile. A call names the routine and ends the program.
// Nothing here answers as if the routine had run.

#include "oa/kingdoms/data/tdf.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::data::tdf {
namespace {

constexpr std::string_view k_quickstart_not_implemented[] = {
    // Loads a quick-start profile.
    "tdf_load_quickstart",
};

} // namespace

namespace quickstart {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_quickstart_not_implemented;
}

} // namespace quickstart

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::data::tdf
