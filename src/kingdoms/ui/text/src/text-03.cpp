// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text startup: the default font load, and the calls
// that forward a glyph run to the font handler.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/kingdoms/core/ui.h"

namespace oa::kingdoms::ui::text::startup {
namespace {

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

} // namespace

void text_draw_glyphs(
    const oa::kingdoms::KingdomsUi& ui,
    int32_t x,
    int32_t y,
    const char* text,
    int32_t slot,
    int32_t limit,
    const StartupHooks& hooks
) {
    need(hooks.draw_glyphs, "draw the glyphs")(
        hooks.context, ui.font_handler, x, y, slot, text, limit
    );
}

int32_t text_glyph_run_metric(
    const oa::kingdoms::KingdomsUi& ui,
    int32_t slot,
    int32_t width,
    const char* text,
    const StartupHooks& hooks
) {
    return need(hooks.glyph_run_metric, "measure the glyph run")(
        hooks.context, ui.font_handler, slot, width, text
    );
}

const char*
text_copy_font_name(const oa::kingdoms::KingdomsUi& ui, int32_t slot, const StartupHooks& hooks) {
    return need(hooks.copy_font_name, "copy the font name")(hooks.context, ui.font_handler, slot);
}

void text_reload_fonts(
    const oa::kingdoms::KingdomsUi& ui, int32_t palette, const StartupHooks& hooks
) {
    need(hooks.apply_palette, "apply the palette")(hooks.context, ui.firesurf, palette);
    need(hooks.reload_images, "reload the images")(hooks.context, ui.image_handler);
    need(hooks.reload_glyphs, "reload the glyphs")(hooks.context, ui.font_handler);
}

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
) {
    block.leading[0] = left;
    block.leading[1] = top;
    need(hooks.store_width, "store the width")(hooks.context, ui.block, width);
    need(hooks.store_height, "store the height")(hooks.context, ui.block, height);
    need(hooks.place_surface, "place the rectangle")(
        hooks.context, ui.firesurf, left, top, width, height
    );
    need(hooks.set_directory, "set the font directory")(
        hooks.context, ui.font_handler, fonts::font_directory.data()
    );
    font_surface = ui.firesurf;
    loaded_slot = need(hooks.load_font, "load the font file")(
        hooks.context, ui.font_handler, fonts::default_font_file.data()
    );
    need(hooks.select_slot, "select the font slot")(hooks.context, ui.font_handler, loaded_slot);
    image.tail = static_cast<int32_t>(ui.firesurf);
    text_font = ui.font_handler;
    need(hooks.set_cursor_images, "set the cursor images")(
        hooks.context, ui.cursor_handler, ui.image_handler
    );
    need(hooks.show_cursor, "show the cursor")(hooks.context, ui.cursor_handler);
    need(hooks.publish_block, "publish the block")(hooks.context, ui.block);
    need(hooks.publish_image, "publish the image handler")(hooks.context, ui.image_handler);
    need(hooks.publish_text, "publish the text handler")(hooks.context, ui.text_handler);
    need(hooks.publish_font, "publish the font handler")(hooks.context, ui.font_handler);
    need(hooks.publish_input, "publish the input handler")(hooks.context, ui.input_handler);
    need(hooks.publish_brush, "publish the brush handler")(hooks.context, ui.brush_handler);
    need(hooks.publish_cursor, "publish the cursor")(hooks.context, ui.cursor_handler);
    need(hooks.publish_sound, "publish the sound handler")(hooks.context, ui.sound_handler);
    need(hooks.publish_graphics, "publish the graphics handler")(
        hooks.context, ui.graphics_handler
    );
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::text::startup
