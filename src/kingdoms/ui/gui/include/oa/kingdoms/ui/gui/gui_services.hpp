// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop, picture and text requests. A missing handler does not make the call.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>
#include <istream>
#include <ostream>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Calls the open handlers make. Each is required when that handler is used.
struct GuiServiceHooks {
    /// Passed back to every call. Null is allowed.
    void* context{};
    /// Stores the desktop width and ticks the open windows.
    /// The width is the whole word, including zero.
    /// Null ends the program and names desktop set width.
    void (*set_width)(void* context, KingdomsUiBlock& desktop, int32_t width){};
    /// Stores the desktop height and ticks the open windows.
    /// The height is the whole word, including zero.
    /// Null ends the program and names desktop set height.
    void (*set_height)(void* context, KingdomsUiBlock& desktop, int32_t height){};
    /// Reads one frame id and returns the whole 32-bit result.
    /// The stream is passed through unchanged.
    /// Null ends the program and names picture read frame.
    int32_t (*read_frame)(void* context, KingdomsImageHandler& pictures, std::istream& stream){};
    /// Writes one picture into a stream. The result is discarded.
    /// The stream is passed through unchanged. The frame id follows it.
    /// Null ends the program and names picture write frame.
    void (*write_frame)(
        void* context, KingdomsImageHandler& pictures, std::ostream& stream, int32_t frame
    ){};
    /// Reads one text id and returns the whole 32-bit result.
    /// The stream is passed through unchanged.
    /// Null ends the program and names text read id.
    int32_t (*read_text)(void* context, KingdomsTextHandler& texts, std::istream& stream){};
    /// Measures the width of a text prefix and returns the whole 32-bit result.
    /// The words are the font, the text reference and the last index, passed through unchanged.
    /// Null ends the program and names text prefix width.
    int32_t (*prefix_width)(
        void* context, KingdomsTextHandler& texts, int32_t font, oa_ref32 text, int32_t last
    ){};
};

/// Stores the desktop width and ticks the open windows when a desktop is open.
///
/// @param desktop installed desktop or null
/// @param width the width in pixels
/// @param hooks desktop operations
/// @quirk A width of zero is still stored.
void gui_set_top_and_notify(KingdomsUiBlock* desktop, int32_t width, const GuiServiceHooks& hooks);

/// Stores the desktop height and ticks the open windows when a desktop is open.
///
/// @param desktop installed desktop or null
/// @param height the height in pixels
/// @param hooks desktop operations
/// @quirk A height of zero is still stored.
void gui_set_width_and_notify(
    KingdomsUiBlock* desktop, int32_t height, const GuiServiceHooks& hooks
);

/// Reads one frame id from the open picture handler.
///
/// @param pictures installed picture handler or null
/// @param stream the input stream
/// @param hooks picture operations
/// @return the frame id, or -1 when no picture handler is open
[[nodiscard]] int32_t gui_read_frame_id(
    KingdomsImageHandler* pictures, std::istream& stream, const GuiServiceHooks& hooks
);

/// Writes one picture into a stream when a picture handler is open.
///
/// @param pictures installed picture handler or null
/// @param stream the output stream
/// @param frame the frame id
/// @param hooks picture operations
/// @quirk A frame of zero is still written.
void gui_forward_frame_pair(
    KingdomsImageHandler* pictures,
    std::ostream& stream,
    int32_t frame,
    const GuiServiceHooks& hooks
);

/// Reads one text id from the open text handler.
///
/// @param texts installed text handler or null
/// @param stream the input stream
/// @param hooks text operations
/// @return the text id, or -1 when no text handler is open
[[nodiscard]] int32_t
gui_read_text_id(KingdomsTextHandler* texts, std::istream& stream, const GuiServiceHooks& hooks);

/// Measures the width of a text prefix when a text handler is open.
///
/// @param texts installed text handler or null
/// @param font the font word
/// @param text reference to the text
/// @param last the index of the last character
/// @param hooks text operations
/// @return the width in pixels, or 0 when no text handler is open
/// @quirk A missing text handler reports a width of 0, not -1.
[[nodiscard]] int32_t gui_forward_text_three(
    KingdomsTextHandler* texts,
    int32_t font,
    oa_ref32 text,
    int32_t last,
    const GuiServiceHooks& hooks
);

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_gui_services() noexcept;

} // namespace oa::kingdoms::ui::gui
