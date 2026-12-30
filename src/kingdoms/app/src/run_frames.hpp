// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How many frames a Kingdoms run draws.
#pragma once

#include <cstddef>
#include <optional>

namespace oa::kingdoms::app {

/// Whether a run takes another frame.
///
/// A run given `limit` frames takes none once it has drawn that many. Without
/// a limit, a run with a window takes frames until the window closes (the
/// window's events decide), and a run without one draws one frame.
///
/// @param limit the frames the run was asked for, if any
/// @param drawn the frames drawn so far
/// @param window true when the run has a window
/// @return true when the run may draw another frame
[[nodiscard]] inline bool
another_frame(std::optional<std::size_t> limit, std::size_t drawn, bool window) noexcept {
    if (limit && drawn >= *limit)
        return false;
    if (!window)
        return drawn == 0 || limit.has_value();
    return true;
}

} // namespace oa::kingdoms::app
