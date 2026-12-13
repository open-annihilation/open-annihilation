// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Document helpers grouped with definition text. This unit cuts a path at its last dot.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::data::tdf::document {

/// Cuts `path` at its last dot, in the caller's buffer.
///
/// A path with no dot is unchanged. A path whose only dot is its first
/// character becomes empty. Characters after the dot stay in the buffer, past
/// the new terminator. Text before the dot is kept, including when a directory
/// separator follows the dot.
///
/// @param path writable NUL-terminated path
/// @return `path`
/// @quirk Only the dot byte changes. A dot after the terminator is left alone,
///        and so is every byte that is not that last dot.
char* cut_path_at_last_dot(char* path) noexcept;

/// Names the routines of this unit that have no body yet.
///
/// @return the names; none are waiting
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::tdf::document
