// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The resource services an interface draws, sounds and reads keys through, and
// the null-safe calls to the installed set.
//
// The nine services are function-pointer tables, so a game's screens, the
// online client and tests can each install their own.
//
// Coordinates are absolute screen pixels. Resource handles are small
// non-negative integers; `k_no_handle` (-1) means "none".
#pragma once

#include <cstdint>

#include "oa/present/surface.h"

namespace oa::ui::toolkit {

/// The root window manager of a client whose windows this service set serves.
/// The client that has one defines the record; nothing here reads it.
struct Desktop;

using Handle = int32_t;
inline constexpr Handle k_no_handle = -1;

// ---------------------------------------------------------------------------
// Services. Each table is one interface of the GUI services; `self` is
// passed back. The resource managers share load, release, add_ref and get.

// Frame images from GAF (or PCX) files, reference counted.
struct ImageService {
    void* self;
    void (*release)(void* self, Handle image);
    void (*add_ref)(void* self, Handle image);
    // Frames of `sequence` in `file`, or of the sequence at `index` when the
    // name is empty.
    int32_t (*frame_count)(void* self, const char* file, const char* sequence, int32_t index);
    // Frame `frame` of `sequence` ("" = first sequence) in `file`. `key` is
    // stored with the entry (9 = the transparent index).
    Handle (*load)(void* self, const char* file, const char* sequence, int32_t frame, int32_t key);
    void (*size)(void* self, Handle image, int32_t* width, int32_t* height);
    // Draws at (x, y) honouring the frame origin; width/height are ignored.
    void (*draw)(void* self, int32_t x, int32_t y, int32_t width, int32_t height, Handle image);
    // The members below are calls on the image manager itself rather than
    // on its interface. A blank image is `width` x `height` pixels of
    // `fill`, drawn with `key` transparent; its pixels stay editable.
    Handle (*create_blank)(void* self, int32_t width, int32_t height, uint8_t fill, int32_t key);
    Sprite* (*sprite)(void* self, Handle image); // editable pixels, or null
    // Ticks an animation holds the image; 0 for a free handle.
    int32_t (*frame_delay)(void* self, Handle image);
};

// TextService style bits (also the `style` of set_caption/state texts).
namespace text_style {
inline constexpr int32_t left = 0x01; // else centred horizontally
inline constexpr int32_t right = 0x02;
inline constexpr int32_t top = 0x04; // else centred vertically
inline constexpr int32_t bottom = 0x08;
inline constexpr int32_t wrap = 0x10; // break lines wider than the box
} // namespace text_style

// Reference-counted strings drawn with FontService fonts.
struct TextService {
    void* self;
    void (*release)(void* self, Handle text);
    void (*add_ref)(void* self, Handle text);
    Handle (*create)(void* self, const char* text, int32_t style);
    void (*measure)(void* self, Handle font, int32_t* width, int32_t* height, Handle text);
    int32_t (*char_width)(void* self, Handle font, int32_t ch);
    // Width of characters [0, last] (inclusive) of a string.
    int32_t (*prefix_width)(void* self, Handle font, const char* text, int32_t last);
    void (*draw_string)(
        void* self,
        Handle font,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        const char* text,
        int32_t style
    );
    void (*measure_string)(
        void* self, Handle font, int32_t* width, int32_t* height, const char* text
    );
    void (*draw)(
        void* self, Handle font, int32_t x, int32_t y, int32_t width, int32_t height, Handle text
    ); // uses the style stored with the text
    const char* (*get)(void* self, Handle text);
};

// GAF glyph fonts (one frame per character code).
struct FontService {
    void* self;
    Handle (*load)(void* self, const char* name); // file under the font directory
    void (*release)(void* self, Handle font);
    void (*add_ref)(void* self, Handle font);
    int32_t (*line_height)(void* self, Handle font); // -1 = current font
};

struct InputService {
    void* self;
    bool (*is_key_down)(void* self, int32_t key);
};

struct ColorService {
    void* self;
    void (*release)(void* self, Handle color);
    Handle (*create)(void* self, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void (*fill)(void* self, int32_t x, int32_t y, int32_t width, int32_t height, Handle color);
};

// Animated pointer images, each a GAF sequence. The shown cursor is the one
// last set, or the default while none is.
struct CursorService {
    void* self;
    int32_t (*load)(void* self, const char* file, const char* sequence);
    void (*show)(void* self);
    void (*hide)(void* self);
    void (*set)(void* self, int32_t cursor); // -1 falls back to the default
    void (*set_default)(void* self, int32_t cursor);
};

struct SoundService {
    void* self;
    Handle (*load)(void* self, const char* name);
    void (*release)(void* self, Handle sound);
    void (*play)(void* self, Handle sound);
    void (*beep)(void* self);
};

struct DrawService {
    void* self;
    void (*focus_frame)(void* self, int32_t x, int32_t y, int32_t width, int32_t height);
    void (*frame)(void* self, int32_t x, int32_t y, int32_t width, int32_t height);
    void (*caret)(void* self, int32_t x, int32_t y, int32_t visible, int32_t height);
    // Set on construction, then cleared or set by each closing message box
    // from its draw_flag_on_close; nothing reads it.
    uint8_t box_close_flag{1};
};

// The nine service singletons. Any pointer may be null; the wrapper functions
// below then behave as 3.1c does without the service: they return 0, -1 or
// null and draw nothing.
struct Services {
    Desktop* desktop;
    ImageService* images;
    TextService* texts;
    FontService* fonts;
    InputService* input;
    ColorService* colors;
    CursorService* cursors;
    SoundService* sounds;
    DrawService* draw;
};

/// Installs a new service set.
///
/// @param services service tables to use from now on; copied
/// @return the previously installed set
Services services_install(const Services& services);
/// Returns the installed service set.
///
/// @return the installed set; every member is null before the first install
const Services& services();

// Null-safe service calls used by all widget code: with no service (or no
// slot) installed they do nothing and return 0, -1 or "".

/// Drops one reference to an image.
///
/// @param image ImageService handle
void image_release(Handle image);
/// Adds one reference to an image.
///
/// @param image ImageService handle
void image_add_ref(Handle image);
/// Draws an image at (x, y), honouring the frame's origin.
///
/// @param x left edge in screen pixels
/// @param y top edge in screen pixels
/// @param width box width in pixels (the default service ignores it)
/// @param height box height in pixels (the default service ignores it)
/// @param image ImageService handle
void image_draw(int32_t x, int32_t y, int32_t width, int32_t height, Handle image);
/// Creates a reference-counted text.
///
/// @param text string to store
/// @param style text_style bits stored with the text
/// @return the TextService handle, or k_no_handle without a text service
Handle text_create(const char* text, int32_t style);
/// Drops one reference to a text.
///
/// @param text TextService handle
void text_release(Handle text);
/// Returns the string of a text.
///
/// @param text TextService handle
/// @return the string; "" for an unset handle or without a text service
const char* text_get(Handle text);
/// Draws a text inside a box with the style stored with it.
///
/// @param font FontService handle; -1 uses the current font
/// @param x left edge of the box in screen pixels
/// @param y top edge of the box in screen pixels
/// @param width box width in pixels
/// @param height box height in pixels
/// @param text TextService handle
void text_draw(Handle font, int32_t x, int32_t y, int32_t width, int32_t height, Handle text);
/// Draws a string inside a box.
///
/// @param font FontService handle; -1 uses the current font
/// @param x left edge of the box in screen pixels
/// @param y top edge of the box in screen pixels
/// @param width box width in pixels
/// @param height box height in pixels
/// @param text string to draw
/// @param align text_style bits placing the string in the box
void text_draw_string(
    Handle font,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const char* text,
    int32_t align
);
/// Measures the first characters of a string.
///
/// @param font FontService handle; -1 uses the current font
/// @param text string to measure
/// @param last index of the last character measured (inclusive)
/// @return the width in pixels of characters 0..last; 0 without a text
///     service
int32_t text_prefix_width(Handle font, const char* text, int32_t last);
/// Measures a string.
///
/// @param font FontService handle; -1 uses the current font
/// @param text string to measure
/// @param[out] width string width in pixels; untouched without a text service
/// @param[out] height line height in pixels; untouched without a text service
void text_measure_string(Handle font, const char* text, int32_t* width, int32_t* height);
/// Measures one character.
///
/// @param font FontService handle; -1 uses the current font
/// @param ch character code
/// @return the character's advance in pixels; 0 without a text service
int32_t text_char_width(Handle font, int32_t ch);
/// Loads one frame of a GAF sequence as a reference-counted image.
///
/// @param file GAF file path
/// @param sequence sequence name; "" selects the first sequence
/// @param frame frame index within the sequence
/// @param key transparency key stored with the image (9 = the transparent
///     index)
/// @return the ImageService handle, or k_no_handle
Handle image_load(const char* file, const char* sequence, int32_t frame, int32_t key);
/// Reads an image's size.
///
/// @param image ImageService handle
/// @param[out] width image width in pixels; untouched without an image service
/// @param[out] height image height in pixels; untouched without an image
///     service
void image_size(Handle image, int32_t* width, int32_t* height);
/// Creates an image of one colour whose pixels stay editable.
///
/// @param width width in pixels
/// @param height height in pixels
/// @param fill palette index every pixel starts with
/// @param key palette index drawn transparent
/// @return the ImageService handle, or k_no_handle
Handle image_create_blank(int32_t width, int32_t height, uint8_t fill, int32_t key);
/// Makes a drawing surface over an image's pixels.
///
/// @param image ImageService handle
/// @param[out] surface surface set up over the image's pixels; untouched on
///     failure
/// @return false when the image has no editable (raw) pixels
bool image_surface(Handle image, Surface* surface);
/// Loads a glyph font.
///
/// @param name font file name, resolved by the FontService
/// @return the FontService handle, or k_no_handle
Handle font_load(const char* name);
/// Drops one reference to a font.
///
/// @param font FontService handle
void font_release(Handle font);
/// Adds one reference to a font.
///
/// @param font FontService handle
void font_add_ref(Handle font);
/// Returns a font's line height.
///
/// @param font FontService handle; -1 uses the current font
/// @return the line height in pixels; 0 without a font service
int32_t font_line_height(Handle font);
/// Tests whether a key is held.
///
/// @param key key code
/// @return true while held; false without an input service
bool input_key_down(int32_t key);
/// Creates a reference-counted colour.
///
/// @param r red component, 0-255
/// @param g green component, 0-255
/// @param b blue component, 0-255
/// @param a alpha component, 0-255
/// @return the ColorService handle, or k_no_handle
Handle color_create(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
/// Drops one reference to a colour.
///
/// @param color ColorService handle
void color_release(Handle color);
/// Fills a rectangle with a colour.
///
/// @param x left edge in screen pixels
/// @param y top edge in screen pixels
/// @param width width in pixels
/// @param height height in pixels
/// @param color ColorService handle
void color_fill(int32_t x, int32_t y, int32_t width, int32_t height, Handle color);
/// Loads an animated cursor from a GAF sequence.
///
/// @param file GAF file path
/// @param sequence sequence name
/// @return the cursor id, or -1 without a cursor service
int32_t cursor_load(const char* file, const char* sequence);
/// Shows the pointer cursor.
void cursor_show();
/// Hides the pointer cursor.
void cursor_hide();
/// Selects the cursor shown.
///
/// @param cursor cursor id; -1 falls back to the default cursor
void cursor_set(int32_t cursor);
/// Selects the cursor shown while none is set.
///
/// @param cursor cursor id
void cursor_set_default(int32_t cursor);
/// Drops one reference to a sound.
///
/// @param sound SoundService handle
void sound_release(Handle sound);
/// Plays a sound.
///
/// @param sound SoundService handle
void sound_play(Handle sound);
/// Plays the error beep.
void sound_beep();
/// Draws the focus frame around a box.
///
/// @param x left edge in screen pixels
/// @param y top edge in screen pixels
/// @param width width in pixels
/// @param height height in pixels
void draw_focus_frame(int32_t x, int32_t y, int32_t width, int32_t height);
/// Draws a rectangle outline (the dock bar's drop outline).
///
/// @param x left edge in screen pixels
/// @param y top edge in screen pixels
/// @param width width in pixels
/// @param height height in pixels
void draw_frame(int32_t x, int32_t y, int32_t width, int32_t height);
/// Draws a text caret.
///
/// @param x left edge in screen pixels
/// @param y top edge in screen pixels
/// @param visible visibility flag (edit boxes pass 1)
/// @param height caret height in pixels
void draw_caret(int32_t x, int32_t y, int32_t visible, int32_t height);
/// Clears a draw object's box_close_flag.
///
/// @param[out] draw draw object to change
void draw_service_clear_flag(DrawService* draw);
/// Sets a draw object's box_close_flag.
///
/// @param[out] draw draw object to change
void draw_service_set_flag(DrawService* draw);
/// Clears the flag byte of the installed draw service; nothing without one.
void services_clear_draw_flag();
/// Sets the flag byte of the installed draw service; nothing without one.
void services_set_draw_flag();

} // namespace oa::ui::toolkit
