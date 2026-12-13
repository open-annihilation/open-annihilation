// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text table, font glyph widths, image names, and the button that never takes focus.
#pragma once

#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Slots in one text table.
inline constexpr int32_t text_slot_count = 0x5dc;

/// Style bit: the characters are already the text to show.
inline constexpr uint32_t direct_text = 0x8000;

/// Image names a catalog can hold.
inline constexpr int32_t image_slot_count = 0x400;

/// Message kind stored for a key.
inline constexpr int32_t key_message = 6;

/// Smallest version that carries a style word.
inline constexpr int32_t version_with_style = 2;

/// Version written for one stored text.
inline constexpr int32_t text_write_version = 2;

/// Version written ahead of a button.
inline constexpr int32_t button_write_version = 1;

/// How far a read skips to find the fill character.
inline constexpr int32_t skip_limit = 0x7fffffff;

/// Bits kept when a result replaces only its low byte.
inline constexpr uint32_t kept_high_bits = 0xffffff00u;

/// Counts, text references, and styles the owner has already split out of a text handler.
///
/// The bytes after `KingdomsTextHandler::calls` are unnamed. This is not their layout,
/// and this unit does not read them.
struct TextSpans {
    oa_ref32& font_reference;
    std::span<int32_t> counts;
    std::span<oa_ref32> texts;
    std::span<uint32_t> styles;
};

#pragma pack(push, 1)

/// One sample from the mouse, the keyboard, or the display.
struct PointerSample {
    int32_t x{};
    int32_t y{};
    int32_t extra{};
    int32_t generation{};
    int32_t kind{};
    int32_t unused{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(PointerSample, 0x18);
OA_ASSERT_OFFSET(PointerSample, x, 0);
OA_ASSERT_OFFSET(PointerSample, y, 4);
OA_ASSERT_OFFSET(PointerSample, extra, 8);
OA_ASSERT_OFFSET(PointerSample, generation, 12);
OA_ASSERT_OFFSET(PointerSample, kind, 16);
OA_ASSERT_OFFSET(PointerSample, unused, 20);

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

    /// Loads the button body after one discarded number.
    /// Null ends the program. `stream` may be null.
    void (*load_button)(void* context, KingdomsNoFocusButton* button, std::istream* stream){};

    /// Writes the button body. Its result is the result of the button write.
    /// Null ends the program.
    int32_t (*write_button)(void* context, KingdomsNoFocusButton* button, std::ostream& stream){};

    /// Returns the display text for a name, or the name itself on a miss.
    /// A null call ends the program when a name must be replaced.
    const char* (*resolve_text)(void* context, const char* name){};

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

    /// Draws wrapped text. `font` is last.
    /// Null ends the program when a draw is required.
    void (*draw_wrapped)(
        void* context,
        const KingdomsFontHandler* fonts,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        const char* text,
        uint32_t style,
        int32_t font
    ){};

    /// Reports whether `key` is down. The whole value is kept, and only its low
    /// byte is then set to 0 or 1.
    /// Null ends the program.
    uint32_t (*key_down)(void* context, uint32_t key){};

    /// Fills one mouse sample. Nonzero means the sample is used.
    /// Null ends the program.
    int32_t (*mouse_sample)(void* context, PointerSample* sample){};

    /// Copies the next six words into the sample and consumes that queue entry.
    /// Null ends the program when a sample is consumed.
    void (*take_mouse)(void* context, PointerSample* sample){};

    /// Returns a waiting key, or 0. The value is stored even when it is 0.
    /// Null ends the program.
    uint32_t (*pending_key)(void* context){};

    /// Returns the key code that replaces a waiting key once it is taken.
    /// Null ends the program when a key is taken.
    uint32_t (*take_key)(void* context){};

    /// Fills one display sample.
    /// Null ends the program when the display is read.
    void (*display_sample)(void* context, PointerSample* sample){};

    /// Generation the owner reads from the input handler.
    /// The bytes after `KingdomsInputHandler::calls` are unnamed.
    /// Null ends the program when a display sample is compared.
    int32_t (*generation)(void* context, const KingdomsInputHandler& handler){};

    /// Stores a generation the owner writes into the input handler.
    /// Null ends the program when a new display sample is kept.
    void (*set_generation)(void* context, KingdomsInputHandler& handler, int32_t seen){};

    /// Inline image name. The bytes before `KingdomsImageSlot::name` are unnamed.
    /// Null ends the program when a live slot is copied.
    const char* (*image_name)(void* context, const KingdomsImageSlot& slot){};

    /// Caption for the slot's name reference. Null means the caption is missing.
    /// A null call ends the program when a live slot is copied.
    const char* (*image_caption)(void* context, oa_ref32 name){};
};

/// Lists the names in this part that have no body yet.
///
/// @return the text operations waiting for shared toolkit support
[[nodiscard]] std::span<const std::string_view> not_implemented_text_handler() noexcept;

/// Tests a class name against the focus-free button's class.
///
/// @param name class name to test, or null
/// @return true for an exact match
[[nodiscard]] bool no_focus_class_name_is(const char* name);

/// Builds a button that never takes focus.
///
/// The button body is built first, then the calls word is replaced.
///
/// @param[out] button button to build
/// @param hooks button construction
/// @return the same button
[[nodiscard]] KingdomsNoFocusButton* construct(KingdomsNoFocusButton& button, TextHooks& hooks);

/// Loads a button after discarding one integer.
///
/// @param[in,out] button button to load
/// @param[in,out] stream source of the discarded integer and the button body; null is passed on
/// @param hooks button load
/// @return the same button
[[nodiscard]] KingdomsNoFocusButton*
load_from_stream(KingdomsNoFocusButton& button, std::istream* stream, TextHooks& hooks);

/// Writes version 1, a newline, and the button body, and reports a failed flush.
///
/// @param button button to write
/// @param[in,out] stream destination
/// @param hooks button write
/// @return the button write's result
[[nodiscard]] int32_t
write_to_stream(KingdomsNoFocusButton& button, std::ostream& stream, TextHooks& hooks);

/// Reports whether a key is down.
///
/// @param key key to test, including 0
/// @param hooks key query
/// @return the query with its low byte set to 1 when the query was not 0
/// @quirk The other bits of the query are kept.
[[nodiscard]] uint32_t is_key_down(uint32_t key, TextHooks& hooks);

/// Returns the span plus the extra advance of one glyph.
///
/// Font -1 uses the current font. A missing font, a font outside 0 through 11,
/// or a font that is not loaded returns 0. Only the low byte of the character is used.
///
/// @param fonts font handler holding the glyphs and the current selection
/// @param font_index font, or -1 for the current font
/// @param character character; only the low byte is used
/// @return span plus extra advance, or 0
[[nodiscard]] int32_t
glyph_extent(const KingdomsFontHandler& fonts, int32_t font_index, uint32_t character);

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

/// Stores `text` with style 0.
///
/// @param handler handler the slots belong to
/// @param[in,out] slots slots to update
/// @param text text to store; null or empty stores nothing
/// @param hooks name replacement, because style 0 is not direct, and reference adoption
/// @return the slot, or -1
/// @quirk The text handler always uses `intern_string` for its storage operation.
[[nodiscard]] int32_t
apply_with_zero(KingdomsTextHandler& handler, TextSpans slots, const char* text, TextHooks& hooks);

/// Stores `text` under `style`, or adds a reference when that pair is already stored.
///
/// @param handler handler the slots belong to
/// @param[in,out] slots slots to update
/// @param text text to store; null or empty returns -1
/// @param style style stored with the text
/// @param hooks name replacement when `style` does not include direct text
/// @return the slot, or -1 when the text is empty or every slot is live
[[nodiscard]] int32_t intern_string(
    KingdomsTextHandler& handler,
    TextSpans slots,
    const char* text,
    uint32_t style,
    TextHooks& hooks
);

/// Drops one reference. The last reference frees the text and stores an empty string.
///
/// @param[in,out] slots slots to update
/// @param index slot; values outside 0 through 1500-1 do nothing
/// @param hooks release and adoption of the empty block
/// @quirk The style word is left as it was.
void release_string(TextSpans slots, int32_t index, TextHooks& hooks);

/// Adds one reference to a slot that already holds text.
///
/// @param[in,out] slots slots to update
/// @param index slot; values outside 0 through 1500-1 do nothing
/// @note An empty slot (count zero) stays empty.
void retain_string(TextSpans slots, int32_t index);

/// Reads a version, an optional style, and a length-prefixed string, then stores it.
///
/// @param handler handler the slots belong to
/// @param[in,out] slots slots to update
/// @param[in,out] stream source
/// @param hooks name replacement and text storage
/// @return the slot, or -1 for an empty, invalid or incomplete entry or a full table
/// @quirk The text handler always uses `intern_string` for its storage operation.
[[nodiscard]] int32_t
read_string(KingdomsTextHandler& handler, TextSpans slots, std::istream& stream, TextHooks& hooks);

/// Writes a version, the style, and the text, or two zeros when the slot is empty.
///
/// @param slots slots to read
/// @param[in,out] stream destination
/// @param index slot
/// @param hooks name lookup and text resolution
void write_string(const TextSpans& slots, std::ostream& stream, int32_t index, TextHooks& hooks);

/// Measures the text in a live slot.
///
/// @param handler handler whose font the owner resolves
/// @param slots slots to read
/// @param font font, passed after the outputs
/// @param[out] width width in pixels; left unchanged when the slot is empty
/// @param[out] height height in pixels; left unchanged when the slot is empty
/// @param index slot
/// @param hooks measure and font resolution
void measure_id(
    const KingdomsTextHandler& handler,
    const TextSpans& slots,
    int32_t font,
    int32_t* width,
    int32_t* height,
    int32_t index,
    TextHooks& hooks
);

/// Returns one glyph's extent in the table's font handler.
///
/// @param handler handler whose font the owner resolves
/// @param font_index font, or -1 for the current font
/// @param character character; only the low byte is used
/// @param hooks font resolution
/// @return the glyph extent
[[nodiscard]] int32_t glyph_span(
    const KingdomsTextHandler& handler, int32_t font_index, uint32_t character, TextHooks& hooks
);

/// Returns the width of a stored text truncated to `count` characters.
///
/// @param handler handler whose font the owner resolves
/// @param slots slots to read
/// @param font font to measure with
/// @param index slot; an empty or rejected slot returns 0
/// @param count characters kept before the measure
/// @param hooks measure and font resolution
/// @return the measured width, or 0
[[nodiscard]] int32_t copy_string(
    const KingdomsTextHandler& handler,
    const TextSpans& slots,
    int32_t font,
    int32_t index,
    uint32_t count,
    TextHooks& hooks
);

/// Measures `text` truncated to `count` characters and discards the width.
///
/// @param handler handler whose font the owner resolves
/// @param font font to measure with
/// @param text text to measure; null does nothing
/// @param count characters kept before the measure
/// @param hooks measure and font resolution
void copy_chars(
    const KingdomsTextHandler& handler,
    int32_t font,
    const char* text,
    uint32_t count,
    TextHooks& hooks
);

/// Draws `text` in the table's font handler.
///
/// @param handler handler whose font the owner resolves
/// @param font font, passed last
/// @param x left of the rectangle
/// @param y top of the rectangle
/// @param width width of the rectangle
/// @param height height of the rectangle
/// @param text text to draw; null draws nothing
/// @param style draw style
/// @param hooks wrapped draw and font resolution
void draw_text(
    const KingdomsTextHandler& handler,
    int32_t font,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const char* text,
    uint32_t style,
    TextHooks& hooks
);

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

/// Draws the text in a live slot.
///
/// @param handler handler whose font the owner resolves
/// @param slots slots to read
/// @param font font, passed last
/// @param x left of the rectangle
/// @param y top of the rectangle
/// @param width width of the rectangle
/// @param height height of the rectangle
/// @param index slot; an empty or rejected slot draws nothing
/// @param hooks wrapped draw, font resolution, and text resolution
void draw_id(
    const KingdomsTextHandler& handler,
    const TextSpans& slots,
    int32_t font,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    int32_t index,
    TextHooks& hooks
);

/// Copies one stored text and writes its style.
///
/// An empty or rejected slot writes 0 and returns a new empty string.
///
/// @param slots slots to read
/// @param index slot
/// @param[out] style_out style of the slot, or 0 when the slot is empty
/// @param hooks name lookup when the style is not direct, and text resolution
/// @return a new copy of the text; the caller releases it
[[nodiscard]] char* gui_copy_indexed_string(
    const TextSpans& slots, int32_t index, uint32_t* style_out, TextHooks& hooks
);

/// Replaces each live text with a fresh copy of its looked-up characters.
///
/// @param[in,out] slots slots to update
/// @param hooks name lookup when the style is not direct, and text resolution
void gui_replace_text_copies(TextSpans slots, TextHooks& hooks);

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

/// Reads a mouse sample, else a key, else a display sample that is new.
///
/// @param handler input handler; the generation word is read by the owner
/// @param[out] out message; null returns 0 and reads nothing
/// @param hooks mouse, key, display, and generation reads
/// @return the low byte 1 when a message was stored, otherwise 0. The other
/// bits belong to the sample's y, the key, or the generation.
/// @quirk A key result of 0 is still stored before the display is tried.
/// @quirk A display sample that is not new leaves every field except the key.
[[nodiscard]] int32_t
gui_peek_display_message(const KingdomsInputHandler& handler, WindowMessage* out, TextHooks& hooks);

/// Takes a mouse sample, else a key, else a new display sample.
///
/// @param[in,out] handler input handler; the owner updates its generation when a sample is new
/// @param[out] out message; null returns 0 and reads nothing
/// @param hooks mouse, key, display, and generation reads
/// @return the low byte 1 when a message was stored, otherwise 0. The other
/// bits belong to the sample's x, the taken key, or the generation.
/// @quirk A sample that is not new leaves every field except the key.
[[nodiscard]] int32_t
gui_pop_display_message(KingdomsInputHandler& handler, WindowMessage* out, TextHooks& hooks);

/// Returns the width of `source` truncated to `count` characters.
///
/// @param fonts fonts passed to the measure
/// @param font font passed to the measure
/// @param source text to copy; must be terminated
/// @param count characters kept, then a terminator is forced
/// @param hooks measure
/// @return the measured width
/// @quirk The terminator belongs at `count` even for a shorter source. The temporary
/// has room for the source and any zero padding and is released after measurement.
[[nodiscard]] int32_t gui_insert_limited_string(
    const KingdomsFontHandler& fonts,
    int32_t font,
    const char* source,
    uint32_t count,
    TextHooks& hooks
);

} // namespace oa::kingdoms::ui::gui
