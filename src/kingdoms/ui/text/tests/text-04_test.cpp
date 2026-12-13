// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The handler's directory, default file, slot count, and glyph count are
// the values text startup uses. This unit declares no routine.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/test/check.hpp"

void check_fonts() {
    namespace fonts = oa::kingdoms::ui::text::fonts;
    OA_CHECK(fonts::not_implemented_routines().empty());
    OA_CHECK(fonts::font_directory == "Fonts\\");
    OA_CHECK(fonts::default_font_file == "Times New Roman (100B).gaf");
    OA_CHECK(fonts::font_slot_count == 12);
    OA_CHECK(fonts::glyphs_per_font == 256);
}
