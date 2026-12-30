// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture and text requests. A missing handler does not make the call.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>
#include <istream>

namespace oa::kingdoms::ui::gui {

/// Calls the open handlers make. Each is required when that handler is used.
struct GuiServiceHooks {
    /// Passed back to every call. Null is allowed.
    void* context{};
    /// Reads one frame id and returns the whole 32-bit result.
    /// The stream is passed through unchanged.
    /// Null ends the program and names picture read frame.
    int32_t (*read_frame)(void* context, KingdomsImageHandler& pictures, std::istream& stream){};
    /// Reads one text id and returns the whole 32-bit result.
    /// The stream is passed through unchanged.
    /// Null ends the program and names text read id.
    int32_t (*read_text)(void* context, KingdomsTextHandler& texts, std::istream& stream){};
};

/// Reads one frame id from the open picture handler.
///
/// @param pictures installed picture handler or null
/// @param stream the input stream
/// @param hooks picture operations
/// @return the frame id, or -1 when no picture handler is open
[[nodiscard]] int32_t gui_read_frame_id(
    KingdomsImageHandler* pictures, std::istream& stream, const GuiServiceHooks& hooks
);

/// Reads one text id from the open text handler.
///
/// @param texts installed text handler or null
/// @param stream the input stream
/// @param hooks text operations
/// @return the text id, or -1 when no text handler is open
[[nodiscard]] int32_t
gui_read_text_id(KingdomsTextHandler* texts, std::istream& stream, const GuiServiceHooks& hooks);

} // namespace oa::kingdoms::ui::gui
