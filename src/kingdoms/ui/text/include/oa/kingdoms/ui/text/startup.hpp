// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text startup: the default font load, and the calls
// that forward a glyph run to the font handler.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms {
struct KingdomsUi;
struct KingdomsUiBlock;
struct KingdomsImageHandler;
} // namespace oa::kingdoms

namespace oa::kingdoms::ui::text::startup {

/// Calls this group makes through handlers that are not declared here.
///
/// `context` is passed through with every call and is not read here. An unset
/// call ends the program and names the call.
///
/// `draw_glyphs` — object is the font handler, then the pen x, the pen y, the
/// slot, the text and the byte limit. The result is discarded. A slot of -1
/// asks the handler for the slot it has selected. The font handler binds this.
///
/// `glyph_run_metric` — object is the font handler, then the slot, the wrap
/// width and the text. The result is the whole register. The font handler
/// binds this.
///
/// `copy_font_name` — object is the font handler, then the slot. The result is
/// the pointer the handler returned, including a null pointer. The handler
/// owns the copy. The font handler binds this.
///
/// `apply_palette` — object is the fire surface, then the palette. The result
/// is discarded. The fire surface binds this.
///
/// `reload_images` — object is the image handler and there is no further
/// argument. The result is discarded. The image handler binds this.
///
/// `reload_glyphs` — object is the font handler and there is no further
/// argument. The result is discarded. The font handler binds this.
///
/// `store_width` and `store_height` — object is the interface block, then the
/// width or the height. The called routine stores that word on the block and
/// refreshes the top windows. The result is discarded. The window list binds
/// these.
///
/// `place_surface` — object is the fire surface, then left, top, width and
/// height of the rectangle. The result is discarded. The fire surface binds
/// this.
///
/// `set_directory` — object is the font handler, then the directory. The
/// result is discarded. The font handler binds this.
///
/// `load_font` — object is the font handler, then the file name. The result is
/// the whole register: the slot the load returned. The font handler binds this.
///
/// `select_slot` — object is the font handler, then the slot. The result is
/// discarded. The font handler binds this.
///
/// `set_cursor_images` — object is the cursor, then the image handler. The
/// called routine stores that handler on the cursor. The result is discarded.
/// The cursor binds this.
///
/// `show_cursor` — object is the cursor and there is no further argument. The
/// result is discarded. The cursor binds this.
///
/// Each `publish_*` call takes one handler word and no object. The called
/// routine returns the word it was publishing before, and that result is
/// discarded. The published handler list binds these.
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
    int32_t (*glyph_run_metric)(
        void* context, uint32_t font, int32_t slot, int32_t width, const char* text
    ) = nullptr;
    const char* (*copy_font_name)(void* context, uint32_t font, int32_t slot) = nullptr;
    void (*apply_palette)(void* context, uint32_t fire, int32_t palette) = nullptr;
    void (*reload_images)(void* context, uint32_t image) = nullptr;
    void (*reload_glyphs)(void* context, uint32_t font) = nullptr;
    void (*store_width)(void* context, uint32_t block, int32_t width) = nullptr;
    void (*store_height)(void* context, uint32_t block, int32_t height) = nullptr;
    void (*place_surface)(
        void* context, uint32_t fire, int32_t left, int32_t top, int32_t width, int32_t height
    ) = nullptr;
    void (*set_directory)(void* context, uint32_t font, const char* directory) = nullptr;
    int32_t (*load_font)(void* context, uint32_t font, const char* file) = nullptr;
    void (*select_slot)(void* context, uint32_t font, int32_t slot) = nullptr;
    void (*set_cursor_images)(void* context, uint32_t cursor, uint32_t image) = nullptr;
    void (*show_cursor)(void* context, uint32_t cursor) = nullptr;
    void (*publish_block)(void* context, uint32_t block) = nullptr;
    void (*publish_image)(void* context, uint32_t image) = nullptr;
    void (*publish_text)(void* context, uint32_t text) = nullptr;
    void (*publish_font)(void* context, uint32_t font) = nullptr;
    void (*publish_input)(void* context, uint32_t input) = nullptr;
    void (*publish_brush)(void* context, uint32_t brush) = nullptr;
    void (*publish_cursor)(void* context, uint32_t cursor) = nullptr;
    void (*publish_sound)(void* context, uint32_t sound) = nullptr;
    void (*publish_graphics)(void* context, uint32_t graphics) = nullptr;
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

/// Returns the measure the font handler reports for `text` wrapped to `width`.
///
/// The returned value is the whole result of the handler's measure.
///
/// @param ui interface object; its font handler measures
/// @param slot font slot, or -1 for the slot the handler has selected
/// @param width wrap width, in pixels
/// @param text characters to measure
/// @param hooks measure call; an unset call ends the program
/// @return the measure the handler returned
[[nodiscard]] int32_t text_glyph_run_metric(
    const oa::kingdoms::KingdomsUi& ui,
    int32_t slot,
    int32_t width,
    const char* text,
    const StartupHooks& hooks
);

/// Returns the name the font handler copies for `slot`.
///
/// The pointer is the one the handler returned, including a null pointer.
/// The handler owns the copy.
///
/// @param ui interface object; its font handler copies the name
/// @param slot font slot to copy
/// @param hooks copy call; an unset call ends the program
/// @return the copied name, or null when the handler returns none
[[nodiscard]] const char*
text_copy_font_name(const oa::kingdoms::KingdomsUi& ui, int32_t slot, const StartupHooks& hooks);

/// Reloads the pictures and the font glyphs for a palette.
///
/// The fire surface receives `palette`, then the image handler reloads, then
/// the font handler reloads its glyphs.
///
/// @param ui interface object; its fire surface, image handler and font handler
/// @param palette palette passed to the fire surface
/// @param hooks reload calls; an unset call ends the program
void text_reload_fonts(
    const oa::kingdoms::KingdomsUi& ui, int32_t palette, const StartupHooks& hooks
);

/// Loads the default font and publishes the handlers used to draw it.
///
/// Stores `left` and `top` on the interface block, then asks the block to
/// store `width` and `height`. Those two calls also refresh the top windows.
/// Places that rectangle on the fire surface. Points the font handler at the
/// Fonts directory, remembers the fire surface as the surface the glyphs draw
/// through, loads the default font file, remembers the slot that load
/// returned and selects it. Remembers the fire surface on the image handler
/// and the font handler on the text handler. Points the cursor at the image
/// handler and shows the cursor. Publishes the block, the image handler, the
/// text handler, the font handler, the input handler, the brush handler, the
/// cursor, the sound handler and the graphics handler, in that order.
///
/// @param ui interface object the handlers are read from
/// @param block interface block; left and top are stored here
/// @param image image handler; its tail receives the fire surface
/// @param loaded_slot receives the slot the font load returned
/// @param font_surface receives the fire surface the glyphs draw through
/// @param text_font receives the font handler
/// @param hooks calls this routine does not make itself; an unset one ends the program
/// @param left left edge of the surface, in pixels
/// @param top top edge of the surface, in pixels
/// @param width width stored on the block, in pixels
/// @param height height stored on the block, in pixels
void text_load_bold_times_from_fonts(
    const oa::kingdoms::KingdomsUi& ui,
    oa::kingdoms::KingdomsUiBlock& block,
    oa::kingdoms::KingdomsImageHandler& image,
    int32_t& loaded_slot,
    uint32_t& font_surface,
    uint32_t& text_font,
    const StartupHooks& hooks,
    int32_t left,
    int32_t top,
    int32_t width,
    int32_t height
);

/// Names the routines of this unit that have no body yet.
///
/// @return the names; every routine this unit declares has a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::text::startup
