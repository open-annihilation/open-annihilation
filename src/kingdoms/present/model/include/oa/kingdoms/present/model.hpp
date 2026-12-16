// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/model/textures.hpp"
#include "oa/kingdoms/present/model/geometry.hpp"
#include "oa/kingdoms/present/model/faces.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/present/model/scene.hpp"

#include "oa/kingdoms/present/model/mesh.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::present::model {

/// Reports the requested operation on standard error and stops the program.
[[noreturn]] inline void not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::present::model
