// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms menus outside a battle. Each group lives in its own header.
#pragma once

#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/frontend/options.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/frontend/reject.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/frontend/objects.hpp"
#include "oa/kingdoms/ui/frontend/startup.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"

#include <string_view>

namespace oa::kingdoms::ui::frontend {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name routine that was called
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::ui::frontend
