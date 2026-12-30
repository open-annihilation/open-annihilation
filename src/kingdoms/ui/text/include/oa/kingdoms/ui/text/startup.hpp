// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The call that forwards a glyph run to the font handler.
#pragma once

#include <cstdint>

namespace oa::kingdoms {
struct KingdomsUi;
struct KingdomsUiBlock;
struct KingdomsImageHandler;
} // namespace oa::kingdoms

namespace oa::kingdoms::ui::text::startup {

/// Calls this group makes through handlers that are not declared here.
///
/// `context` is passed through with every call and is not read here. An unset
/// call ends the program and names the call. `font` names the font handler.
///
/// `draw_glyphs` draws at most `limit` bytes of `text` with the pen at `x`,
/// `y`. A slot of -1 asks the handler for the slot it has selected. The font
/// handler binds this.
struct StartupHooks {
    void* context = nullptr;
    void (*draw_glyphs)(
        void* context,
        uint32_t font,
        int32_t x,
        int32_t y,
        int32_t slot,
        const char* text,
        int32_t limit
    ) = nullptr;
};

/// Draws `text` at `x`, `y` through the font handler.
///
/// The handler receives the pen, then the slot, then the text, then how many
/// bytes to draw.
///
/// @param ui interface object; its font handler draws
/// @param x pen, in pixels
/// @param y pen, in pixels
/// @param text characters to draw
/// @param slot font slot, or -1 for the slot the handler has selected
/// @param limit how many bytes to draw
/// @param hooks draw call; an unset call ends the program
void text_draw_glyphs(
    const oa::kingdoms::KingdomsUi& ui,
    int32_t x,
    int32_t y,
    const char* text,
    int32_t slot,
    int32_t limit,
    const StartupHooks& hooks
);

} // namespace oa::kingdoms::ui::text::startup
