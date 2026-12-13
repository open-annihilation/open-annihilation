// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Loading a script file. The shared reader decodes it. This group adds no routine.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::program {

/// VersionSignature a Kingdoms script stores. The shared reader's default is the other game.
inline constexpr uint32_t script_version = 6;

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::program
