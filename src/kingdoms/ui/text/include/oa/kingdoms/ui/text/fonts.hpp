// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The font handler: twelve fonts, each with 256 glyphs, and the directory the
// text startup puts in front of a font file name.
#pragma once

#include "oa/base/layout.h"
#include "oa/formats/fnt.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/present/drawing/caption_layout.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::text::modern {
struct Hooks;
}

namespace oa::kingdoms::ui::text::fonts {

/// Directory joined in front of a font file name.
inline constexpr std::string_view font_directory = "Fonts\\";

/// Font file the text startup loads and selects.
inline constexpr std::string_view default_font_file = "Times New Roman (100B).gaf";

/// How many fonts the handler holds at once.
inline constexpr int font_slot_count = 12;

/// How many glyphs one font slot holds.
inline constexpr int glyphs_per_font = 256;

/// One glyph of a loaded font: its box, the extra advance, and the picture.
///
/// `width` and `height` are the frame's size. `extra` is the size of the
/// frame's x origin plus the font's tracking, or its numeral tracking when
/// the frame is a digit. `y_origin` is the size of the frame's y origin.
/// `surface` is the picture id, or -1 when the frame is not loaded.
struct FontGlyph {
    int32_t width = 0;
    int32_t height = 0;
    int32_t extra = 0;
    int32_t y_origin = 0;
    int32_t surface = -1;
};

OA_ASSERT_OFFSET(FontGlyph, width, 0x0);
OA_ASSERT_OFFSET(FontGlyph, height, 0x4);
OA_ASSERT_OFFSET(FontGlyph, extra, 0x8);
OA_ASSERT_OFFSET(FontGlyph, y_origin, 0xc);
OA_ASSERT_OFFSET(FontGlyph, surface, 0x10);
OA_ASSERT_SIZE(FontGlyph, 0x14);

/// One font slot, stored twelve times from byte 8 of the font handler.
///
/// The core record still keeps these bytes in one block after its calls word.
/// This record names that block. The name and the kerning table are
/// references into the host store, not the text itself. `references` is how
/// many users hold the font. The three colour words are the colour the font
/// was loaded for, or -1 when the slot is empty.
struct FontSlot {
    int32_t line_height = 0;
    int32_t extra_spacing = 0;
    int32_t first_code = 0;
    int32_t frame_count = 0;
    oa::kingdoms::oa_ref32 name = 0;
    int32_t references = 0;
    oa::kingdoms::oa_ref32 kerning = 0;
    std::array<FontGlyph, glyphs_per_font> glyphs{};
    int32_t red = -1;
    int32_t green = -1;
    int32_t blue = -1;
};

OA_ASSERT_OFFSET(FontSlot, line_height, 0x0);
OA_ASSERT_OFFSET(FontSlot, extra_spacing, 0x4);
OA_ASSERT_OFFSET(FontSlot, first_code, 0x8);
OA_ASSERT_OFFSET(FontSlot, frame_count, 0xc);
OA_ASSERT_OFFSET(FontSlot, name, 0x10);
OA_ASSERT_OFFSET(FontSlot, references, 0x14);
OA_ASSERT_OFFSET(FontSlot, kerning, 0x18);
OA_ASSERT_OFFSET(FontSlot, glyphs, 0x1c);
OA_ASSERT_OFFSET(FontSlot, red, 0x141c);
OA_ASSERT_OFFSET(FontSlot, green, 0x1420);
OA_ASSERT_OFFSET(FontSlot, blue, 0x1424);
OA_ASSERT_SIZE(FontSlot, 0x1428);

/// Named view of `KingdomsFontHandler` until its block after the calls word is split.
///
/// Byte 0 is the calls word. Byte 4 is the directory reference. Twelve slots
/// of 0x1428 bytes begin at byte 8. The picture-handler reference is at
/// 0xf1e8 and the selected slot is at 0xf1ec.
struct FontHandlerWords {
    oa::kingdoms::oa_ref32 calls = 0;
    oa::kingdoms::oa_ref32 directory = 0;
    std::array<FontSlot, font_slot_count> slots{};
    oa::kingdoms::oa_ref32 pictures = 0;
    int32_t current = -1;
};

OA_ASSERT_OFFSET(FontHandlerWords, calls, 0x0);
OA_ASSERT_OFFSET(FontHandlerWords, directory, 0x4);
OA_ASSERT_OFFSET(FontHandlerWords, slots, 0x8);
OA_ASSERT_OFFSET(FontHandlerWords, pictures, 0xf1e8);
OA_ASSERT_OFFSET(FontHandlerWords, current, 0xf1ec);
OA_ASSERT_SIZE(FontHandlerWords, 0xf1f0);

static_assert(sizeof(FontHandlerWords) == sizeof(oa::kingdoms::KingdomsFontHandler));
static_assert(sizeof(FontHandlerWords) == OA_KINGDOMS_FONT_HANDLER_BYTES);
static_assert(offsetof(FontHandlerWords, slots) + offsetof(FontSlot, first_code) == 0x10);
static_assert(offsetof(FontHandlerWords, slots) + offsetof(FontSlot, references) == 0x1c);
static_assert(offsetof(FontHandlerWords, slots) + offsetof(FontSlot, glyphs) == 0x24);

/// Names the bytes of a font handler.
///
/// @param handler core font handler
/// @return the same bytes, with the slot fields named
inline FontHandlerWords& font_words(oa::kingdoms::KingdomsFontHandler& handler) noexcept {
    return *reinterpret_cast<FontHandlerWords*>(static_cast<void*>(&handler));
}

/// Names the bytes of a font handler.
///
/// @param handler core font handler
/// @return the same bytes, with the slot fields named
inline const FontHandlerWords&
font_words(const oa::kingdoms::KingdomsFontHandler& handler) noexcept {
    return *reinterpret_cast<const FontHandlerWords*>(static_cast<const void*>(&handler));
}

/// Picture calls a font makes while it loads, draws, and drops glyphs.
///
/// The picture handler binds these. An empty pictures pointer means the
/// handler has no pictures yet, and the font skips every picture call. A
/// pointer that is set with a missing call ends the program and names the
/// call. `count_frames` returns how many frames the sequence has; a count
/// above 256 is clamped, and a count of 0 or less stores that count and
/// loads nothing. `load_frame` returns the picture id of one frame.
/// `frame_size` writes the width, then the height. `frame_origin` writes
/// the x origin, then the y origin. `blit` draws one frame at the pen, with
/// the last argument 0. `release_frame` drops one picture id, including -1.
/// `set_colour` and `clear_colour` bracket a load whose colour keeps the
/// high byte clear; the channel argument is 0xff.
///
/// The sequence name starts empty. An empty name selects the picture's first
/// sequence. The count, the load, and the reload each pass their own name.
struct FontPictureHooks {
    void* context = nullptr;
    int32_t (*count_frames)(void* context, const char* path, char* sequence, int32_t index) =
        nullptr;
    int32_t (*load_frame)(void* context, const char* path, char* sequence, int32_t index) = nullptr;
    void (*frame_size)(void* context, int32_t surface, int32_t* width, int32_t* height) = nullptr;
    void (*frame_origin)(void* context, int32_t surface, int32_t* x, int32_t* y) = nullptr;
    void (*blit)(
        void* context,
        int32_t surface,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        int32_t mode
    ) = nullptr;
    void (*release_frame)(void* context, int32_t surface) = nullptr;
    void (*set_colour)(void* context, int32_t channel, int32_t red, int32_t green, int32_t blue) =
        nullptr;
    void (*clear_colour)(void* context, int32_t channel) = nullptr;
};

/// Opens the kerning text that sits beside a font file.
///
/// The owner that opens font files binds this before a font is loaded. A
/// missing call ends the program and names it. A null return means the file
/// did not open. Any other return is the whole file, even when it has no
/// kerning section.
struct FontTableHooks {
    void* context = nullptr;
    const char* (*read_kerning_text)(void* context, const char* directory, const char* file_name) =
        nullptr;
};

/// Reads and writes one font name on a text stream.
///
/// The screen that saves a font name binds these. A missing call ends the
/// program and names it. `read_integer` reads one integer: the first is a
/// kind and is ignored, and the second is how many name bytes follow.
/// `skip_to_name` runs next, with limit 0x7fffffff and delimiter 0x20.
/// `read_name_bytes` then reads exactly that many bytes and does not add a
/// terminator. `write_integer` writes one integer. A held font writes 1, then
/// the name's length, then the name; an empty slot writes 1, then 0.
/// `write_byte` then writes 10. `stream_state` is the stream's state word.
/// Bits 1 and 2 clear means the stream can be flushed. `sync` flushes it and
/// returns -1 when the flush fails. `mark_failed` then runs with that state
/// word with bit 2 set, and with 0. A state that already has bit 1 or bit 2
/// set is left as it is.
struct FontStreamHooks {
    void* context = nullptr;
    int32_t (*read_integer)(void* context) = nullptr;
    void (*skip_to_name)(void* context, int32_t limit, int32_t delimiter) = nullptr;
    void (*read_name_bytes)(void* context, char* bytes, int32_t length) = nullptr;
    void (*write_integer)(void* context, int32_t value) = nullptr;
    void (*write_name)(void* context, const char* name) = nullptr;
    void (*write_byte)(void* context, int32_t byte) = nullptr;
    int32_t (*stream_state)(void* context) = nullptr;
    int32_t (*sync)(void* context) = nullptr;
    void (*mark_failed)(void* context, int32_t state, int32_t which) = nullptr;
};

/// Host text and tables reached through the handler's references.
///
/// A reference of 0 is empty. Any other reference is an index into `texts`
/// or `kerning`. The picture hooks and the table hooks are not words of the
/// handler. The owner of the core record supplies this store.
struct FontHostStore {
    /// One slot's kerning table, and whether its file opened.
    struct KerningHold {
        bool open = false;
        oa::formats::fnt::KerningTable table{};
    };

    std::vector<std::string> texts{std::string()};
    std::vector<KerningHold> kerning{KerningHold{}};
    FontPictureHooks* pictures = nullptr;
    FontTableHooks* tables = nullptr;
    /// Draws the texts the installed fonts cannot. Null draws every text with those.
    const modern::Hooks* modern = nullptr;

    /// Stores `value` at `ref`, allocating a reference when `ref` is empty.
    ///
    /// @param ref directory or font-name reference
    /// @param value text to keep
    void set_text(oa::kingdoms::oa_ref32& ref, std::string value);

    /// Drops the text at `ref` and sets the reference to empty.
    ///
    /// @param ref directory or font-name reference
    void forget_text(oa::kingdoms::oa_ref32& ref);

    /// Returns the text at `ref`, or an empty string when `ref` is empty.
    ///
    /// @param ref directory or font-name reference
    /// @return the stored text
    [[nodiscard]] const std::string& text(oa::kingdoms::oa_ref32 ref) const;

    /// Returns the text at `ref` as a C string. An empty reference returns "".
    ///
    /// @param ref directory or font-name reference
    /// @return a pointer that stays valid until the text is replaced
    [[nodiscard]] const char* cstr(oa::kingdoms::oa_ref32 ref) const;

    /// Returns the kerning hold for `slot`, allocating one when the slot has none.
    ///
    /// @param slot font slot whose kerning reference is used
    /// @return the hold that reference names
    KerningHold& hold_for(FontSlot& slot);

    /// Forgets the slot's kerning hold and clears its reference.
    ///
    /// @param slot font slot
    void forget_kerning(FontSlot& slot);
};

/// Prepares an empty handler: no font is selected, the directory is empty,
/// every glyph picture is unset, and every colour word is unset.
///
/// @param handler core font handler
/// @param store host text and tables for that handler
void construct_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store);

/// Drops every glyph picture, clears every name and table, and forgets the
/// picture handler. A second call releases nothing more.
///
/// @param handler core font handler
/// @param store host text and tables for that handler
void destroy_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store);

/// Replaces the directory joined in front of a font file name.
///
/// @param handler core font handler
/// @param store host text for the directory reference
/// @param directory new directory; null leaves the old one
void text_set_font_directory(
    oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, const char* directory
);

/// Loads one font's glyphs into a slot and adds one user.
///
/// The picture path is the directory followed by the file name. The kerning
/// file is opened from that directory and name. With no picture handler the
/// name and the table are still stored, and the frame count is left as it was.
///
/// @param handler core font handler
/// @param store host text, tables, and picture hooks
/// @param name font file name
/// @param index slot the glyphs are written into
/// @quirk Frame 0x49, not the character, supplies the line height. A digit
///        frame is an index from 0x30 to 0x39, and it uses numeral tracking.
void text_load_font_glyphs(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    const char* name,
    int32_t index
);

/// Returns the slot whose name and colour match, or loads the font into a free slot.
///
/// A colour whose high byte is set leaves the three channels unmatched
/// (each stored as 0xffff). Otherwise the channels are the colour's red,
/// green, and blue bytes. Matching ignores case. A match adds one user.
/// A new slot is the first whose user count is 0.
///
/// @param handler core font handler
/// @param store host text, tables, and picture hooks
/// @param name font file name
/// @param colour colour key; the high byte selects an opaque key
/// @return the slot, or -1 when `name` is null or every slot is full
/// @quirk An opaque key stores 0xffff in each channel, not the unset value -1,
///        so it does not match a slot that has never been loaded.
[[nodiscard]] int32_t find_font(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    const char* name,
    uint32_t colour
);

/// Loads `name` with an opaque colour, so the colour channels stay unmatched.
///
/// @param handler core font handler
/// @param store host text, tables, and picture hooks
/// @param name font file name; null loads nothing
/// @return the slot, or -1 when the name is null or every slot is full
[[nodiscard]] int32_t
load_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, const char* name);

/// Drops one user of a slot. The last user clears the name, the table,
/// the frame count, and the colour, releases every glyph picture, and
/// clears the selection when it was this slot.
///
/// @param handler core font handler
/// @param store host text and picture hooks
/// @param index slot; an index outside 0..11, or an empty slot, changes nothing
/// @quirk The line height, the extra spacing, and each glyph's box stay
///        as they were. Only the picture id is cleared.
void release_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, int32_t index);

/// Adds one user of an occupied slot.
///
/// @param handler core font handler
/// @param index slot; an index outside 0..11, or an empty slot, changes nothing
void retain_font(oa::kingdoms::KingdomsFontHandler& handler, int32_t index);

/// Reads a font name from the stream and loads that font.
///
/// The kind integer is read and ignored. A name whose first byte is 0
/// loads nothing.
///
/// @param handler core font handler
/// @param store host text, tables, and picture hooks
/// @param stream stream calls
/// @return the loaded slot, or -1 when the name is empty
[[nodiscard]] int32_t load_from_stream(
    oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, const FontStreamHooks& stream
);

/// Writes one font name, or a zero length, and then a newline.
///
/// @param handler core font handler
/// @param store host text for the slot name
/// @param stream stream calls
/// @param index slot; an index outside 0..11 or an empty slot writes a zero length
void write_font(
    oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    const FontStreamHooks& stream,
    int32_t index
);

/// Returns the line height of one font.
///
/// @param handler core font handler
/// @param index slot, or -1 for the selected font
/// @return the height of glyph I, or 0 when the slot is empty or out of range
[[nodiscard]] int32_t font_height(const oa::kingdoms::KingdomsFontHandler& handler, int32_t index);

/// Draws glyphs of one font from the pen.
///
/// Space, newline, and carriage return are not drawn. Every character,
/// including those three, steps the pen by the glyph's extra advance and
/// its width, then by the pair of that character and the next one. The
/// pen's y is the line height plus the caller's y. Drawing stops at a
/// zero byte or after `count` bytes, whichever comes first. A text the
/// installed fonts cannot spell is drawn in the store's modern fonts.
///
/// @param handler core font handler
/// @param store host text and picture hooks
/// @param x pen x
/// @param y pen y, before the line height is added
/// @param index slot, or -1 for the selected font
/// @param text characters; a zero first byte draws nothing
/// @param count most bytes to draw; 0 or less draws nothing
/// @quirk The first character code subtracted from each byte is only that
///        code's low byte. The pair uses those adjusted bytes, including
///        the pair of the last character and the terminating zero.
void draw_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t x,
    int32_t y,
    int32_t index,
    const char* text,
    int32_t count
);

/// Measures a run in pixels, leaving both outputs alone for an unused or invalid slot.
///
/// @param handler core font handler
/// @param store host tables for that handler
/// @param[out] width sum of advances and pairs between characters, in pixels
/// @param[out] height single line height in pixels, even for empty text
/// @param index slot, or -1 for the selected font
/// @param text zero-terminated run, including any line breaks
void gui_measure_font_text(
    const oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    int32_t& width,
    int32_t& height,
    int32_t index,
    const char* text
);

/// Fits and draws a caption, centring it on each axis without an edge flag.
///
/// @param handler core font handler
/// @param store host tables and picture hooks
/// @param x left edge in pixels
/// @param y top edge in pixels
/// @param width available width in pixels
/// @param height available height in pixels
/// @param text zero-terminated caption, of which the installed font draws at most 767 bytes;
///     the modern fonts draw it whole, smaller where the box is too small for it
/// @param style left (1) before right (2), top (4) before bottom (8), wrap (16)
/// @param index slot, or -1 for the selected font
/// @quirk Fitting includes the final pair and excludes a glyph that reaches the width exactly.
void gui_draw_wrapped_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const char* text,
    int32_t style,
    int32_t index
);

/// Returns a new copy of one occupied slot's file name. The caller frees it.
///
/// An empty slot, and an index outside 0..11, returns a new empty string,
/// never a null pointer.
///
/// @param handler core font handler
/// @param store host text for the slot name
/// @param index slot; -1 is an empty slot, not the selected font
/// @return a copy the caller frees with delete[]
[[nodiscard]] const char* copy_name(
    const oa::kingdoms::KingdomsFontHandler& handler, const FontHostStore& store, int32_t index
);

/// Returns the pixel height of `text` after wrapping it to `width`.
///
/// @param handler core font handler
/// @param store host text for the pair table
/// @param index slot whose line height is used; -1 is not the selected font
/// @param width line width in pixels, passed on to the wrap
/// @param text characters the wrap may overwrite with newlines
/// @return the line height when the wrap reports one line; otherwise the
///         extra spacing times one less than the line count, plus the line height
/// @quirk A wrap that reports no line still feeds that formula, so the height
///        can be the line height minus the extra spacing. An index outside
///        0..11 contributes 0 for both heights.
[[nodiscard]] int32_t text_measure_wrapped_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t index,
    int32_t width,
    char* text
);

/// Writes newlines into `text` so each line fits in `width`, and returns the line count.
///
/// A character fits when the running width is still below `width`; an equal
/// width does not fit. A newline that fits starts a new line. A space that
/// fits is the break. A character that does not fit writes a newline over
/// the last break, and the following word is measured again on the next line.
/// An empty text that passes the checks is one line.
///
/// @param handler core font handler
/// @param store host text for the pair table
/// @param width line width in pixels; less than 1 wraps nothing
/// @param text characters; null wraps nothing
/// @param index slot, or -1 for the selected font
/// @return the line count, or 0 when the arguments are unusable or a word
///         has no space to break on
/// @quirk The first character code subtracted from each byte is the whole
///        code, and the pair uses the raw bytes, including the terminating zero.
///        A failed wrap may already have written newlines.
[[nodiscard]] int32_t text_wrap_font_line(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t width,
    char* text,
    int32_t index
);

/// Breaks a text into rows below a width, in the font that draws it.
///
/// The installed font breaks as text_wrap_font_line does, and leaves the text as it is
/// when a word is wider than the row. The modern fonts break at the places the text's
/// script allows, and inside a word that is wider than the row.
///
/// @param handler core font handler
/// @param store host text for the pair table, and the modern fonts
/// @param width row width in pixels; less than 1 breaks nothing
/// @param[in,out] text the text, with a line feed at the end of every row but the last
/// @param index slot, or -1 for the selected font
/// @return the row count, or 0 when the installed font broke nothing
int32_t break_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t width,
    std::string& text,
    int32_t index
);

/// Gives the step from one row of a broken text to the next, in the font that draws it.
///
/// @param handler core font handler
/// @param store the modern fonts
/// @param index slot, or -1 for the selected font
/// @param text the text
/// @return the step in pixels, 0 for an empty slot
[[nodiscard]] int32_t row_spacing(
    const oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    int32_t index,
    std::string text
);

/// Lists a line's characters with the pen after each, in the font that draws the line.
///
/// The installed font measures each character by itself, without the pairs.
///
/// @param handler core font handler
/// @param store host tables, and the modern fonts
/// @param index slot, or -1 for the selected font
/// @param line one line, in the code page or UTF-8
/// @return the characters by their bytes in `line`, in order
[[nodiscard]] std::vector<oa::present::drawing::GlyphEnd> character_ends(
    const oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    int32_t index,
    std::string_view line
);

/// Where a caret stands in a text broken into rows.
struct CaretPlace {
    int32_t row{};    ///< rows above it
    int32_t column{}; ///< pixels from the row's start
};

/// Finds where a caret stands in a text once it is broken into rows.
///
/// @param handler core font handler
/// @param store host tables, and the modern fonts
/// @param width row width in pixels
/// @param text the text, unbroken
/// @param caret bytes of the text before the caret
/// @param index slot
/// @return the caret's row and column
[[nodiscard]] CaretPlace caret_place(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t width,
    std::string_view text,
    std::size_t caret,
    int32_t index
);

/// Selects a font slot. An empty slot, or an index outside 0..11, is not selected.
///
/// @param handler core font handler
/// @param index slot to select
/// @quirk Index -1 does not change the selection.
void text_set_active_font(oa::kingdoms::KingdomsFontHandler& handler, int32_t index);

/// Releases and reloads every held font's glyph pictures.
///
/// Widths, origins, the table, and the frame count stay as they were. Each
/// held font reloads all 256 frames, and a picture id of -1 is released too.
/// No picture handler reloads nothing.
///
/// @param handler core font handler
/// @param store host text and picture hooks
void text_reload_font_glyphs(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store);

/// Names the routines of this unit that have no body yet.
///
/// @return the names; every routine of this unit has a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::text::fonts
