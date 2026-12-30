// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The font and sound services used by screen widgets.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

namespace oa::kingdoms::ui::gui {

/// Operations on the installed handlers. The first argument after the context
/// is the receiving record. File names and streams are references in the host.
struct DesktopServiceHooks {
    /// Host that resolves the references, passed unchanged to each operation.
    void* context{};
    /// Acquires a font by name and color and returns its signed slot or -1. Required for a font load.
    int32_t (*load_font)(void*, KingdomsFontHandler&, oa_ref32 file, uint32_t color){};
    /// Reads a name and acquires its channel, returning its signed slot or -1. Required for a read.
    int32_t (*read_sound)(void*, KingdomsSoundHandler&, oa_ref32 stream){};
};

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

/// Reads a widget's sound from a stream.
///
/// @param[in,out] sounds installed sound handler or null
/// @param stream input stream reference
/// @param hooks sound operations
/// @return channel index or -1 when unavailable
[[nodiscard]] int32_t
gui_read_sound_id(KingdomsSoundHandler* sounds, oa_ref32 stream, const DesktopServiceHooks& hooks);

} // namespace oa::kingdoms::ui::gui
