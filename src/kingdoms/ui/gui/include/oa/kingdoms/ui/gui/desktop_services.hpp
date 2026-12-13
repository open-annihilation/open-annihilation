// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop hit testing and the font and sound services used by screen widgets.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

namespace oa::kingdoms::ui::gui {

/// Operations on the installed handlers. The first argument after the context
/// is the receiving record. File names and streams are references in the host.
struct DesktopServiceHooks {
    /// Host that resolves the references, passed unchanged to each operation.
    void* context{};
    /// Returns the last window hit at the pixel coordinates, or zero. Required for a desktop.
    oa_ref32 (*window_at)(void*, KingdomsUiBlock&, int32_t x, int32_t y){};
    /// Acquires a font by name and color and returns its signed slot or -1. Required for a font load.
    int32_t (*load_font)(void*, KingdomsFontHandler&, oa_ref32 file, uint32_t color){};
    /// Increments the use count of a live channel. Required when retaining a sound.
    void (*add_sound_ref)(void*, KingdomsSoundHandler&, int32_t sound){};
    /// Receives the channel without changing it in the standard handler. Required for notification.
    void (*notify_sound)(void*, KingdomsSoundHandler&, int32_t sound){};
    /// Reads a name and acquires its channel, returning its signed slot or -1. Required for a read.
    int32_t (*read_sound)(void*, KingdomsSoundHandler&, oa_ref32 stream){};
    /// Writes the channel name or an empty entry to the stream. Required for a write.
    void (*write_sound)(void*, KingdomsSoundHandler&, oa_ref32 stream, int32_t sound){};
};

/// Finds the last window under a desktop point.
///
/// @param desktop installed desktop or null
/// @param x horizontal position in pixels
/// @param y vertical position in pixels
/// @param hooks desktop operations
/// @return window reference or zero for no desktop or no hit
[[nodiscard]] oa_ref32 gui_desktop_window_at(
    KingdomsUiBlock* desktop, int32_t x, int32_t y, const DesktopServiceHooks& hooks
);

/// Loads a font with the requested color.
///
/// @param[in,out] fonts installed font handler or null
/// @param file reference to the font name
/// @param color packed color, with a nonzero high byte for the font's own colors
/// @param hooks font operations
/// @return font slot or -1 when unavailable
[[nodiscard]] int32_t gui_load_font_with_color(
    KingdomsFontHandler* fonts, oa_ref32 file, uint32_t color, const DesktopServiceHooks& hooks
);

/// Retains a sound for another widget if a sound handler is installed.
///
/// @param[in,out] sounds installed sound handler or null
/// @param sound channel index
/// @param hooks sound operations
void gui_add_sound_ref(
    KingdomsSoundHandler* sounds, int32_t sound, const DesktopServiceHooks& hooks
);

/// Sends a channel notification to the installed sound handler.
///
/// @param sounds installed sound handler or null
/// @param sound channel index
/// @param hooks sound operations
void gui_notify_sound(
    KingdomsSoundHandler* sounds, int32_t sound, const DesktopServiceHooks& hooks
);

/// Reads a widget's sound from a stream.
///
/// @param[in,out] sounds installed sound handler or null
/// @param stream input stream reference
/// @param hooks sound operations
/// @return channel index or -1 when unavailable
[[nodiscard]] int32_t
gui_read_sound_id(KingdomsSoundHandler* sounds, oa_ref32 stream, const DesktopServiceHooks& hooks);

/// Writes a widget's sound to a stream if a sound handler is installed.
///
/// @param sounds installed sound handler or null
/// @param stream output stream reference
/// @param sound channel index or -1 for none
/// @param hooks sound operations
void gui_write_sound_id(
    KingdomsSoundHandler* sounds, oa_ref32 stream, int32_t sound, const DesktopServiceHooks& hooks
);

} // namespace oa::kingdoms::ui::gui
