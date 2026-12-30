// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The text table, image names and text widths.
#pragma once

#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::gui {

/// Slots in one text table.
inline constexpr int32_t text_slot_count = 0x5dc;

/// Style bit: the characters are already the text to show.
inline constexpr uint32_t direct_text = 0x8000;

/// Image names a catalog can hold.
inline constexpr int32_t image_slot_count = 0x400;

/// Counts, text references, and styles the owner has already split out of a text handler.
///
/// This is not the layout of the bytes after `KingdomsTextHandler::calls`, which this
/// unit does not read.
struct TextSpans {
    oa_ref32& font_reference;
    std::span<int32_t> counts;
    std::span<oa_ref32> texts;
    std::span<uint32_t> styles;
};

/// Calls the text, button, and input routines do not make themselves.
///
/// An unset call ends the program and names that call. Character blocks are
/// allocated here; the owner turns each block into a text reference.
struct TextHooks {
    void* context{};
    /// Method references installed by the desktop.
    oa_ref32 no_focus_calls{};
    oa_ref32 text_calls{};
    oa_ref32 base_calls{};

    /// Builds the button body before the focus-free calls word is stored.
    /// Null ends the program.
    void (*construct_button)(void* context, KingdomsNoFocusButton* button){};

    /// Returns the name for a displayed string, or null on a miss.
    /// The result is ignored when a table is released.
    /// A null call ends the program when a lookup is required.
    const char* (*find_text)(void* context, const char* stored){};

    /// Characters for a text reference. A zero reference is null without this call.
    /// A null call ends the program when a live reference is read.
    char* (*text_of)(void* context, oa_ref32 text){};

    /// Registers a block including its terminator and returns its reference.
    /// A null call ends the program.
    oa_ref32 (*adopt_text)(void* context, std::span<char> text){};

    /// Drops a reference after this unit has released the block.
    /// A null call ends the program when a live reference is dropped.
    void (*forget_text)(void* context, oa_ref32 text){};

    /// Font handler for this table. A null call, or a null handler, ends the program
    /// when a font is required.
    const KingdomsFontHandler* (*font_handler)(void* context, const KingdomsTextHandler& handler){};

    /// Measures `text` in `font`. `font` -1 uses the current font.
    /// Writes the pixel extents only for a loaded font. Null ends the program.
    void (*measure_text)(
        void* context,
        const KingdomsFontHandler* fonts,
        int32_t* width,
        int32_t* height,
        int32_t font,
        const char* text
    ){};

    /// Generation the owner reads from the input handler.
    /// The bytes after `KingdomsInputHandler::calls` are unnamed.
    /// Null ends the program when a display sample is compared.
    int32_t (*generation)(void* context, const KingdomsInputHandler& handler){};

    /// Inline image name. The bytes before `KingdomsImageSlot::name` are unnamed.
    /// Null ends the program when a live slot is copied.
    const char* (*image_name)(void* context, const KingdomsImageSlot& slot){};

    /// Caption for the slot's name reference. Null means the caption is missing.
    /// A null call ends the program when a live slot is copied.
    const char* (*image_caption)(void* context, oa_ref32 name){};
};

/// Builds a button that never takes focus.
///
/// The button body is built first, then the calls word is replaced.
///
/// @param[out] button button to build
/// @param hooks button construction
/// @return the same button
[[nodiscard]] KingdomsNoFocusButton* construct(KingdomsNoFocusButton& button, TextHooks& hooks);

/// Builds an empty text table.
///
/// Each slot gets a one-byte empty string, a zero count, and a zero style.
/// Clears the font reference before creating the empty strings.
///
/// @param[in,out] handler handler whose calls word is stored
/// @param[out] slots font reference, counts, references, and styles the owner split out
/// @param hooks adoption of each empty block
/// @return the same handler
[[nodiscard]] KingdomsTextHandler*
construct(KingdomsTextHandler& handler, TextSpans slots, TextHooks& hooks);

/// Releases every stored string.
///
/// A live slot whose style is not direct is looked up first. The lookup result
/// is ignored. Releases every block, clears the font reference and restores the base methods.
///
/// @param[in,out] handler handler whose calls word is replaced
/// @param[in,out] slots slots to release
/// @param hooks name lookup and reference release
void destroy(KingdomsTextHandler& handler, TextSpans slots, TextHooks& hooks);

/// Measures `text` in the table's font handler.
///
/// @param handler handler whose font the owner resolves
/// @param font font, passed after the outputs
/// @param[out] width width in pixels; left unchanged when `text` is null
/// @param[out] height height in pixels; left unchanged when `text` is null
/// @param text text to measure; null does nothing
/// @param hooks measure and font resolution
void measure_text(
    const KingdomsTextHandler& handler,
    int32_t font,
    int32_t* width,
    int32_t* height,
    const char* text,
    TextHooks& hooks
);

/// Copies one image slot's two strings, or two empty strings when it is unused.
///
/// A live slot is one whose `cleared_after_name` is not 0. The primary word is
/// `name_tag` and the secondary word is `kind_code`. The caption is the text the
/// owner resolves from `name`. The other string is the inline name the owner
/// supplies; the bytes before `name` are unnamed and are not read here.
///
/// @param images catalog to read
/// @param index slot; -1, below -1, above 1023, or a dead slot yields two empty strings
/// @param[out] name_out copy of the inline name
/// @param[out] caption_out copy of the caption
/// @param[out] primary primary word; written only for a live slot
/// @param[out] secondary secondary word; written only for a live slot
/// @param hooks inline name and caption resolution
void gui_copy_indexed_strings(
    const KingdomsImageHandler& images,
    int32_t index,
    char** name_out,
    char** caption_out,
    int32_t* primary,
    int32_t* secondary,
    TextHooks& hooks
);

} // namespace oa::kingdoms::ui::gui
