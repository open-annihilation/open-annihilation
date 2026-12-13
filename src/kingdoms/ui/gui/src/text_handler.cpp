// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// NoFocusBtn, InputHandler, FontHandler, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/text_handler.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "NoFocusBtn::construct",        // NoFocusBtn: construct.
    "NoFocusBtn::load_from_stream", // NoFocusBtn: load from stream.
    "NoFocusBtn::write_to_stream",  // NoFocusBtn: write to stream.
    "InputHandler::is_key_down",    // InputHandler: is key down.
    "FontHandler::glyph_extent",    // FontHandler: glyph extent.
    "TextHandler::construct",       // TextHandler: construct.
    "TextHandler::destroy",         // TextHandler: destroy.
    "TextHandler::apply_with_zero", // TextHandler: apply with zero.
    "TextHandler::intern_string",   // TextHandler: intern string.
    "TextHandler::release_string",  // TextHandler: release string.
    "TextHandler::read_string",     // TextHandler: read string.
    "TextHandler::write_string",    // TextHandler: write string.
    "TextHandler::measure_id",      // TextHandler: measure id.
    "TextHandler::glyph_span",      // TextHandler: glyph span.
    "TextHandler::draw_text",       // TextHandler: draw text.
    "TextHandler::measure_text",    // TextHandler: measure text.
    "TextHandler::draw_id",         // TextHandler: draw id.
    "gui_copy_indexed_string",      // Copy indexed string.
    "gui_replace_text_copies",      // Replace text copies.
    "gui_copy_indexed_strings",     // Copy indexed strings.
};

} // namespace

std::span<const std::string_view> not_implemented_text_handler() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
