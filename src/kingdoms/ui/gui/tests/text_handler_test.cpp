// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// NoFocusBtn, InputHandler, FontHandler, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/text_handler.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "NoFocusBtn::construct",       "NoFocusBtn::load_from_stream", "NoFocusBtn::write_to_stream",
    "InputHandler::is_key_down",   "FontHandler::glyph_extent",    "TextHandler::construct",
    "TextHandler::destroy",        "TextHandler::apply_with_zero", "TextHandler::intern_string",
    "TextHandler::release_string", "TextHandler::read_string",     "TextHandler::write_string",
    "TextHandler::measure_id",     "TextHandler::glyph_span",      "TextHandler::draw_text",
    "TextHandler::measure_text",   "TextHandler::draw_id",         "gui_copy_indexed_string",
    "gui_replace_text_copies",     "gui_copy_indexed_strings",
};

} // namespace

void check_text_handler() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_text_handler();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
