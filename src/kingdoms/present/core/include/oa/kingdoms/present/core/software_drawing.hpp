// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Software frame drawing, texture ownership and frame statistics.
#pragma once

#include "oa/kingdoms/present/core/software_backend.hpp"

namespace oa::kingdoms::present::core {

/// One clipped draw. A paired writer may transfer two adjacent samples together.
struct SoftwareSpan {
    surface::Frame& frame;
    const SoftwareTexture& texture;
    blit::Draw draw{};
    bool paired{};
};

} // namespace oa::kingdoms::present::core
