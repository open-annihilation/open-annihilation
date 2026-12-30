// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The name the game's archives give a unit type's model.
#pragma once

#include <string>
#include <string_view>

namespace oa::kingdoms::present::scene {

/// Returns the name the game's archives give the model a unit type is drawn
/// from, `objects3d/NAME.3do`: NAME is the type's object name, or the
/// type's own name where it has none.
///
/// @param object_name the object name the type's definition gives; empty for
///     a type without one
/// @param unit_name the type's name
/// @return the archive name, in the spelling of the two names
[[nodiscard]] std::string
unit_model_archive_name(std::string_view object_name, std::string_view unit_name);

} // namespace oa::kingdoms::present::scene
