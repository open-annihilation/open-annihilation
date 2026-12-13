// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms definition text. The shared reader parses it.
// The document unit cuts a path at its last dot with the shared text routine.
#pragma once

#include "oa/kingdoms/data/tdf/document.hpp"
#include "oa/kingdoms/data/tdf/lists.hpp"
#include "oa/kingdoms/data/tdf/loads.hpp"
#include "oa/kingdoms/data/tdf/quickstart.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include <string_view>

namespace oa::kingdoms::data::tdf {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::data::tdf
