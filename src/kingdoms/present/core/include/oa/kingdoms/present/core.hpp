// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drawing a Kingdoms battle in software. Named routines have no body yet.
#pragma once

#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/present/core/render_core_02.hpp"
#include "oa/kingdoms/present/core/render_core_03.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/present/core/render_core_06.hpp"
#include "oa/kingdoms/present/core/render_core_07.hpp"
#include "oa/kingdoms/present/core/render_core_08.hpp"
#include "oa/kingdoms/present/core/render_core_14.hpp"
#include "oa/kingdoms/present/core/render_core_15.hpp"
#include "oa/kingdoms/present/core/render_core_16.hpp"
#include "oa/kingdoms/present/core/render_core_17.hpp"
#include "oa/kingdoms/present/core/render_core_18.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"
#include "oa/kingdoms/present/core/render_core_20.hpp"
#include "oa/kingdoms/present/core/render_core_21.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::present::core {

/// How many names the units register.
///
/// @return the sum of every unit's list, including the unit that registers none
[[nodiscard]] inline std::size_t pending_name_count() noexcept {
    return pending_render_core_01().size() + pending_render_core_02().size() +
           pending_render_core_03().size() + pending_render_core_04().size() +
           pending_render_core_05().size() + pending_render_core_06().size() +
           pending_render_core_07().size() + pending_render_core_08().size() +
           pending_render_core_14().size() + pending_render_core_15().size() +
           pending_render_core_16().size() + pending_render_core_17().size() +
           pending_render_core_18().size() + pending_render_core_19().size() +
           pending_render_core_20().size() + pending_render_core_21().size();
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::present::core
