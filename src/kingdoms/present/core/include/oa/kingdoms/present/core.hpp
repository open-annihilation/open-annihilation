// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drawing a Kingdoms battle in software.
#pragma once

#include "oa/kingdoms/present/core/gif_playback.hpp"
#include "oa/kingdoms/present/core/image_slots.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/kingdoms/present/core/picture_copies.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/core/scaled_pictures.hpp"
#include "oa/kingdoms/present/core/software_backend.hpp"
#include "oa/kingdoms/present/core/software_drawing.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/present/core/texture_size.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::present::core
