// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A span row and an image block; the unit's other picture draws are engine code this library does not link yet. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
    "render_blit_span_row",
    "render_blit_image_block",
};

} // namespace

void check_render_core_01() {
    const auto names = oa::kingdoms::present::core::pending_render_core_01();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
