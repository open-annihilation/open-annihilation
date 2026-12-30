// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The call that forwards a glyph run to the font handler.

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

} // namespace oa::kingdoms::ui::text::startup
