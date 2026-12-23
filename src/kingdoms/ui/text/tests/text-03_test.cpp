// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The default font load and the glyph-run forwards.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/kingdoms/core/ui.h"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

// Reference cases, generated: set gkkyznjhnn, 4 cases. Do not edit by hand.
enum DrawGlyphsBuffer : int8_t { draw_glyphs_iface, draw_glyphs_font, draw_glyphs_letters };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawGlyphsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawGlyphsCase {
    const char* name{};
    DrawGlyphsRef ui{};
    int32_t x{};
    int32_t y{};
    DrawGlyphsRef text{};
    int32_t slot{};
    int32_t limit{};
    DrawGlyphsRef iface_font_handler{};
    /// Index into draw_glyphs_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawGlyphsCase draw_glyphs_cases[] = {
    {"origin",
     {draw_glyphs_iface, 0},
     0,
     0,
     {draw_glyphs_letters, 0},
     0,
     0,
     {draw_glyphs_font, 0},
     0,
     1},
    {"current slot",
     {draw_glyphs_iface, 0},
     5,
     310,
     {draw_glyphs_letters, 1},
     -1,
     12,
     {draw_glyphs_font, 0},
     1,
     1},
    {"ordinary",
     {draw_glyphs_iface, 0},
     16,
     32,
     {draw_glyphs_letters, 0},
     3,
     64,
     {draw_glyphs_font, 0},
     2,
     1},
    {"last slot",
     {draw_glyphs_iface, 0},
     -4,
     480,
     {draw_glyphs_letters, 4},
     11,
     1,
     {draw_glyphs_font, 0},
     3,
     1},
};

enum DrawGlyphsCalled : uint8_t { draw_glyphs_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawGlyphsCall {
    DrawGlyphsCalled called{};
    uint8_t argument_count{};
    DrawGlyphsRef arguments[6]{};
    DrawGlyphsRef result{};
};

inline constexpr DrawGlyphsCall draw_glyphs_calls[] = {
    {draw_glyphs_calls_draw,
     6,
     {{draw_glyphs_font, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {draw_glyphs_letters, 0}, {-1, 0}},
     {-1, 0}},
    {draw_glyphs_calls_draw,
     6,
     {{draw_glyphs_font, 0},
      {-1, 5},
      {-1, 310},
      {-1, 4294967295},
      {draw_glyphs_letters, 1},
      {-1, 12}},
     {-1, 0}},
    {draw_glyphs_calls_draw,
     6,
     {{draw_glyphs_font, 0}, {-1, 16}, {-1, 32}, {-1, 3}, {draw_glyphs_letters, 0}, {-1, 64}},
     {-1, 0}},
    {draw_glyphs_calls_draw,
     6,
     {{draw_glyphs_font, 0},
      {-1, 4294967292},
      {-1, 480},
      {-1, 11},
      {draw_glyphs_letters, 4},
      {-1, 1}},
     {-1, 0}},
};

// End of reference cases gkkyznjhnn.
// Reference cases, generated: set kwwmvwsxhn, 4 cases. Do not edit by hand.
enum GlyphRunHeightBuffer : int8_t {
    glyph_run_height_iface,
    glyph_run_height_font,
    glyph_run_height_letters
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GlyphRunHeightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GlyphRunHeightCase {
    const char* name{};
    GlyphRunHeightRef ui{};
    int32_t slot{};
    int32_t width{};
    GlyphRunHeightRef text{};
    GlyphRunHeightRef iface_font_handler{};
    int32_t result{};
    /// Index into glyph_run_height_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GlyphRunHeightCase glyph_run_height_cases[] = {
    {"one line",
     {glyph_run_height_iface, 0},
     0,
     80,
     {glyph_run_height_letters, 0},
     {glyph_run_height_font, 0},
     14,
     0,
     1},
    {"wrapped",
     {glyph_run_height_iface, 0},
     2,
     40,
     {glyph_run_height_letters, 2},
     {glyph_run_height_font, 0},
     35,
     1,
     1},
    {"none",
     {glyph_run_height_iface, 0},
     -1,
     0,
     {glyph_run_height_letters, 0},
     {glyph_run_height_font, 0},
     0,
     2,
     1},
    {"tall",
     {glyph_run_height_iface, 0},
     11,
     200,
     {glyph_run_height_letters, 0},
     {glyph_run_height_font, 0},
     2147483647,
     3,
     1},
};

enum GlyphRunHeightCalled : uint8_t { glyph_run_height_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GlyphRunHeightCall {
    GlyphRunHeightCalled called{};
    uint8_t argument_count{};
    GlyphRunHeightRef arguments[4]{};
    GlyphRunHeightRef result{};
};

inline constexpr GlyphRunHeightCall glyph_run_height_calls[] = {
    {glyph_run_height_calls_measure,
     4,
     {{glyph_run_height_font, 0}, {-1, 0}, {-1, 80}, {glyph_run_height_letters, 0}},
     {-1, 14}},
    {glyph_run_height_calls_measure,
     4,
     {{glyph_run_height_font, 0}, {-1, 2}, {-1, 40}, {glyph_run_height_letters, 2}},
     {-1, 35}},
    {glyph_run_height_calls_measure,
     4,
     {{glyph_run_height_font, 0}, {-1, 4294967295}, {-1, 0}, {glyph_run_height_letters, 0}},
     {-1, 0}},
    {glyph_run_height_calls_measure,
     4,
     {{glyph_run_height_font, 0}, {-1, 11}, {-1, 200}, {glyph_run_height_letters, 0}},
     {-1, 2147483647}},
};

// End of reference cases kwwmvwsxhn.
// Reference cases, generated: set xvqqyhwzzz, 4 cases. Do not edit by hand.
enum CopyFontNameBuffer : int8_t {
    copy_font_name_iface,
    copy_font_name_font,
    copy_font_name_copied
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyFontNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyFontNameCase {
    const char* name{};
    CopyFontNameRef ui{};
    int32_t slot{};
    CopyFontNameRef iface_font_handler{};
    CopyFontNameRef result{};
    /// Index into copy_font_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyFontNameCase copy_font_name_cases[] = {
    {"first",
     {copy_font_name_iface, 0},
     0,
     {copy_font_name_font, 0},
     {copy_font_name_copied, 0},
     0,
     1},
    {"current",
     {copy_font_name_iface, 0},
     -1,
     {copy_font_name_font, 0},
     {copy_font_name_copied, 4},
     1,
     1},
    {"last",
     {copy_font_name_iface, 0},
     11,
     {copy_font_name_font, 0},
     {copy_font_name_copied, 0},
     2,
     1},
    {"outside", {copy_font_name_iface, 0}, 12, {copy_font_name_font, 0}, {-1, 0}, 3, 1},
};

enum CopyFontNameCalled : uint8_t { copy_font_name_calls_copy_name };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyFontNameCall {
    CopyFontNameCalled called{};
    uint8_t argument_count{};
    CopyFontNameRef arguments[2]{};
    CopyFontNameRef result{};
};

inline constexpr CopyFontNameCall copy_font_name_calls[] = {
    {copy_font_name_calls_copy_name,
     2,
     {{copy_font_name_font, 0}, {-1, 0}},
     {copy_font_name_copied, 0}},
    {copy_font_name_calls_copy_name,
     2,
     {{copy_font_name_font, 0}, {-1, 4294967295}},
     {copy_font_name_copied, 4}},
    {copy_font_name_calls_copy_name,
     2,
     {{copy_font_name_font, 0}, {-1, 11}},
     {copy_font_name_copied, 0}},
    {copy_font_name_calls_copy_name, 2, {{copy_font_name_font, 0}, {-1, 12}}, {-1, 0}},
};

// End of reference cases xvqqyhwzzz.
// Reference cases, generated: set mvhyryrtvn, 3 cases. Do not edit by hand.
enum ReloadFontsBuffer : int8_t {
    reload_fonts_iface,
    reload_fonts_fire,
    reload_fonts_fire_calls,
    reload_fonts_image,
    reload_fonts_font
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReloadFontsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReloadFontsCase {
    const char* name{};
    ReloadFontsRef ui{};
    int32_t palette{};
    ReloadFontsRef iface_fire_surface{};
    ReloadFontsRef iface_image_handler{};
    ReloadFontsRef iface_font_handler{};
    ReloadFontsRef fire_calls{};
    uint32_t fire_calls_apply{};
    /// Index into reload_fonts_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReloadFontsCase reload_fonts_cases[] = {
    {"zero",
     {reload_fonts_iface, 0},
     0,
     {reload_fonts_fire, 0},
     {reload_fonts_image, 0},
     {reload_fonts_font, 0},
     {reload_fonts_fire_calls, 0},
     12284432u,
     0,
     3},
    {"ordinary",
     {reload_fonts_iface, 0},
     5,
     {reload_fonts_fire, 0},
     {reload_fonts_image, 0},
     {reload_fonts_font, 0},
     {reload_fonts_fire_calls, 0},
     12284432u,
     3,
     3},
    {"negative",
     {reload_fonts_iface, 0},
     -1,
     {reload_fonts_fire, 0},
     {reload_fonts_image, 0},
     {reload_fonts_font, 0},
     {reload_fonts_fire_calls, 0},
     12284432u,
     6,
     3},
};

enum ReloadFontsCalled : uint8_t {
    reload_fonts_calls_apply_palette,
    reload_fonts_calls_reload_images,
    reload_fonts_calls_reload_glyphs
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReloadFontsCall {
    ReloadFontsCalled called{};
    uint8_t argument_count{};
    ReloadFontsRef arguments[2]{};
    ReloadFontsRef result{};
};

inline constexpr ReloadFontsCall reload_fonts_calls[] = {
    {reload_fonts_calls_apply_palette, 2, {{reload_fonts_fire, 0}, {-1, 0}}, {-1, 0}},
    {reload_fonts_calls_reload_images, 1, {{reload_fonts_image, 0}}, {-1, 0}},
    {reload_fonts_calls_reload_glyphs, 1, {{reload_fonts_font, 0}}, {-1, 0}},
    {reload_fonts_calls_apply_palette, 2, {{reload_fonts_fire, 0}, {-1, 5}}, {-1, 0}},
    {reload_fonts_calls_reload_images, 1, {{reload_fonts_image, 0}}, {-1, 0}},
    {reload_fonts_calls_reload_glyphs, 1, {{reload_fonts_font, 0}}, {-1, 0}},
    {reload_fonts_calls_apply_palette, 2, {{reload_fonts_fire, 0}, {-1, 4294967295}}, {-1, 0}},
    {reload_fonts_calls_reload_images, 1, {{reload_fonts_image, 0}}, {-1, 0}},
    {reload_fonts_calls_reload_glyphs, 1, {{reload_fonts_font, 0}}, {-1, 0}},
};

// End of reference cases mvhyryrtvn.
// Reference cases, generated: set zggpzsvhqq, 3 cases. Do not edit by hand.
enum LoadDefaultFontBuffer : int8_t {
    load_default_font_iface,
    load_default_font_block,
    load_default_font_fire,
    load_default_font_fire_calls,
    load_default_font_font,
    load_default_font_font_calls,
    load_default_font_text,
    load_default_font_image,
    load_default_font_cursor,
    load_default_font_cursor_calls
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadDefaultFontRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadDefaultFontCase {
    const char* name{};
    LoadDefaultFontRef ui{};
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
    LoadDefaultFontRef iface_block{};
    LoadDefaultFontRef iface_fire_surface{};
    LoadDefaultFontRef iface_image_handler{};
    LoadDefaultFontRef iface_font_handler{};
    LoadDefaultFontRef iface_text_handler{};
    uint32_t iface_input_handler{};
    LoadDefaultFontRef iface_cursor_handler{};
    uint32_t iface_sound_handler{};
    uint32_t iface_brush_handler{};
    uint32_t iface_graphics_handler{};
    LoadDefaultFontRef fire_calls{};
    uint32_t fire_calls_place{};
    LoadDefaultFontRef font_calls{};
    uint32_t font_calls_load{};
    LoadDefaultFontRef cursor_calls{};
    uint32_t cursor_calls_show{};
    /// Index into load_default_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_default_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadDefaultFontCase load_default_font_cases[] = {
    {"desktop",
     {load_default_font_iface, 0},
     0,
     0,
     640,
     480,
     {load_default_font_block, 0},
     {load_default_font_fire, 0},
     {load_default_font_image, 0},
     {load_default_font_font, 0},
     {load_default_font_text, 0},
     17u,
     {load_default_font_cursor, 0},
     19u,
     23u,
     29u,
     {load_default_font_fire_calls, 0},
     10532112u,
     {load_default_font_font_calls, 0},
     12180752u,
     {load_default_font_cursor_calls, 0},
     16391696u,
     0,
     5,
     0,
     17},
    {"origin slot",
     {load_default_font_iface, 0},
     8,
     16,
     800,
     600,
     {load_default_font_block, 0},
     {load_default_font_fire, 0},
     {load_default_font_image, 0},
     {load_default_font_font, 0},
     {load_default_font_text, 0},
     17u,
     {load_default_font_cursor, 0},
     19u,
     23u,
     29u,
     {load_default_font_fire_calls, 0},
     10532112u,
     {load_default_font_font_calls, 0},
     12180752u,
     {load_default_font_cursor_calls, 0},
     16391696u,
     5,
     6,
     17,
     17},
    {"last slot",
     {load_default_font_iface, 0},
     -1,
     1,
     1,
     0,
     {load_default_font_block, 0},
     {load_default_font_fire, 0},
     {load_default_font_image, 0},
     {load_default_font_font, 0},
     {load_default_font_text, 0},
     17u,
     {load_default_font_cursor, 0},
     19u,
     23u,
     29u,
     {load_default_font_fire_calls, 0},
     10532112u,
     {load_default_font_font_calls, 0},
     12180752u,
     {load_default_font_cursor_calls, 0},
     16391696u,
     11,
     7,
     34,
     17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadDefaultFontChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadDefaultFontChange load_default_font_changes[] = {
    {load_default_font_iface, 8, 0x02},
    {load_default_font_block, 8, 0x80},
    {load_default_font_block, 9, 0x02},
    {load_default_font_block, 12, 0xe0},
    {load_default_font_block, 13, 0x01},
    {load_default_font_block, 0, 0x08},
    {load_default_font_block, 4, 0x10},
    {load_default_font_block, 8, 0x20},
    {load_default_font_block, 9, 0x03},
    {load_default_font_block, 12, 0x58},
    {load_default_font_block, 13, 0x02},
    {load_default_font_iface, 8, 0x0b},
    {load_default_font_block, 0, 0xff},
    {load_default_font_block, 1, 0xff},
    {load_default_font_block, 2, 0xff},
    {load_default_font_block, 3, 0xff},
    {load_default_font_block, 4, 0x01},
    {load_default_font_block, 8, 0x01},
};

enum LoadDefaultFontCalled : uint8_t {
    load_default_font_calls_store_width,
    load_default_font_calls_store_height,
    load_default_font_calls_place_surface,
    load_default_font_calls_set_directory,
    load_default_font_calls_load_font,
    load_default_font_calls_select_slot,
    load_default_font_calls_set_cursor_images,
    load_default_font_calls_show_cursor,
    load_default_font_calls_publish_block,
    load_default_font_calls_publish_image,
    load_default_font_calls_publish_text,
    load_default_font_calls_publish_font,
    load_default_font_calls_publish_input,
    load_default_font_calls_publish_brush,
    load_default_font_calls_publish_cursor,
    load_default_font_calls_publish_sound,
    load_default_font_calls_publish_graphics
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadDefaultFontCall {
    LoadDefaultFontCalled called{};
    uint8_t argument_count{};
    LoadDefaultFontRef arguments[5]{};
    LoadDefaultFontRef result{};
};

inline constexpr LoadDefaultFontCall load_default_font_calls[] = {
    {load_default_font_calls_store_width, 2, {{load_default_font_block, 0}, {-1, 640}}, {-1, 0}},
    {load_default_font_calls_store_height, 2, {{load_default_font_block, 0}, {-1, 480}}, {-1, 0}},
    {load_default_font_calls_place_surface,
     5,
     {{load_default_font_fire, 0}, {-1, 0}, {-1, 0}, {-1, 640}, {-1, 480}},
     {-1, 0}},
    {load_default_font_calls_set_directory, 2, {{load_default_font_font, 0}, {-3, 0}}, {-1, 0}},
    {load_default_font_calls_load_font, 2, {{load_default_font_font, 0}, {-3, 0}}, {-1, 2}},
    {load_default_font_calls_select_slot, 2, {{load_default_font_font, 0}, {-1, 2}}, {-1, 0}},
    {load_default_font_calls_set_cursor_images,
     2,
     {{load_default_font_cursor, 0}, {load_default_font_image, 0}},
     {-1, 0}},
    {load_default_font_calls_show_cursor, 1, {{load_default_font_cursor, 0}}, {-1, 0}},
    {load_default_font_calls_publish_block, 1, {{load_default_font_block, 0}}, {-1, 0}},
    {load_default_font_calls_publish_image, 1, {{load_default_font_image, 0}}, {-1, 0}},
    {load_default_font_calls_publish_text, 1, {{load_default_font_text, 0}}, {-1, 0}},
    {load_default_font_calls_publish_font, 1, {{load_default_font_font, 0}}, {-1, 0}},
    {load_default_font_calls_publish_input, 1, {{-1, 17}}, {-1, 0}},
    {load_default_font_calls_publish_brush, 1, {{-1, 23}}, {-1, 0}},
    {load_default_font_calls_publish_cursor, 1, {{load_default_font_cursor, 0}}, {-1, 0}},
    {load_default_font_calls_publish_sound, 1, {{-1, 19}}, {-1, 0}},
    {load_default_font_calls_publish_graphics, 1, {{-1, 29}}, {-1, 0}},
    {load_default_font_calls_store_width, 2, {{load_default_font_block, 0}, {-1, 800}}, {-1, 0}},
    {load_default_font_calls_store_height, 2, {{load_default_font_block, 0}, {-1, 600}}, {-1, 0}},
    {load_default_font_calls_place_surface,
     5,
     {{load_default_font_fire, 0}, {-1, 8}, {-1, 16}, {-1, 800}, {-1, 600}},
     {-1, 0}},
    {load_default_font_calls_set_directory, 2, {{load_default_font_font, 0}, {-3, 0}}, {-1, 0}},
    {load_default_font_calls_load_font, 2, {{load_default_font_font, 0}, {-3, 0}}, {-1, 0}},
    {load_default_font_calls_select_slot, 2, {{load_default_font_font, 0}, {-1, 0}}, {-1, 0}},
    {load_default_font_calls_set_cursor_images,
     2,
     {{load_default_font_cursor, 0}, {load_default_font_image, 0}},
     {-1, 0}},
    {load_default_font_calls_show_cursor, 1, {{load_default_font_cursor, 0}}, {-1, 0}},
    {load_default_font_calls_publish_block, 1, {{load_default_font_block, 0}}, {-1, 0}},
    {load_default_font_calls_publish_image, 1, {{load_default_font_image, 0}}, {-1, 0}},
    {load_default_font_calls_publish_text, 1, {{load_default_font_text, 0}}, {-1, 0}},
    {load_default_font_calls_publish_font, 1, {{load_default_font_font, 0}}, {-1, 0}},
    {load_default_font_calls_publish_input, 1, {{-1, 17}}, {-1, 0}},
    {load_default_font_calls_publish_brush, 1, {{-1, 23}}, {-1, 0}},
    {load_default_font_calls_publish_cursor, 1, {{load_default_font_cursor, 0}}, {-1, 0}},
    {load_default_font_calls_publish_sound, 1, {{-1, 19}}, {-1, 0}},
    {load_default_font_calls_publish_graphics, 1, {{-1, 29}}, {-1, 0}},
    {load_default_font_calls_store_width, 2, {{load_default_font_block, 0}, {-1, 1}}, {-1, 0}},
    {load_default_font_calls_store_height, 2, {{load_default_font_block, 0}, {-1, 0}}, {-1, 0}},
    {load_default_font_calls_place_surface,
     5,
     {{load_default_font_fire, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {load_default_font_calls_set_directory, 2, {{load_default_font_font, 0}, {-3, 0}}, {-1, 0}},
    {load_default_font_calls_load_font, 2, {{load_default_font_font, 0}, {-3, 0}}, {-1, 11}},
    {load_default_font_calls_select_slot, 2, {{load_default_font_font, 0}, {-1, 11}}, {-1, 0}},
    {load_default_font_calls_set_cursor_images,
     2,
     {{load_default_font_cursor, 0}, {load_default_font_image, 0}},
     {-1, 0}},
    {load_default_font_calls_show_cursor, 1, {{load_default_font_cursor, 0}}, {-1, 0}},
    {load_default_font_calls_publish_block, 1, {{load_default_font_block, 0}}, {-1, 0}},
    {load_default_font_calls_publish_image, 1, {{load_default_font_image, 0}}, {-1, 0}},
    {load_default_font_calls_publish_text, 1, {{load_default_font_text, 0}}, {-1, 0}},
    {load_default_font_calls_publish_font, 1, {{load_default_font_font, 0}}, {-1, 0}},
    {load_default_font_calls_publish_input, 1, {{-1, 17}}, {-1, 0}},
    {load_default_font_calls_publish_brush, 1, {{-1, 23}}, {-1, 0}},
    {load_default_font_calls_publish_cursor, 1, {{load_default_font_cursor, 0}}, {-1, 0}},
    {load_default_font_calls_publish_sound, 1, {{-1, 19}}, {-1, 0}},
    {load_default_font_calls_publish_graphics, 1, {{-1, 29}}, {-1, 0}},
};
// End of reference cases zggpzsvhqq.

constexpr char k_letters[] = "ABCDEFGH";
constexpr char k_copied[] = "FontName";
constexpr int k_word = 0;
constexpr int k_text = 2;
constexpr int k_image = 3;
constexpr int k_no_letters = -4;

struct Arg {
    int kind = k_word;
    uint32_t bits = 0;
    const char* chars = nullptr;
};

struct Seen {
    uint8_t called = 0;
    uint8_t count = 0;
    Arg args[6]{};
};

struct Log {
    Seen seen[24]{};
    int count = 0;
    oa::kingdoms::KingdomsUiBlock* block = nullptr;
    const char* letters = nullptr;
    std::size_t letter_count = 0;
    int32_t answer = 0;
    const char* answer_text = nullptr;
};

/// Opens one logged call.
void begin(Log& log, uint8_t called) {
    OA_CHECK(log.count < static_cast<int>(std::size(log.seen)));
    if (log.count >= static_cast<int>(std::size(log.seen)))
        return;
    log.seen[log.count] = Seen();
    log.seen[log.count].called = called;
}

/// Appends one word. Numbers and handler words share this shape.
void add_word(Log& log, uint32_t bits) {
    auto& call = log.seen[log.count];
    OA_CHECK(call.count < std::size(call.args));
    if (call.count >= std::size(call.args))
        return;
    call.args[call.count].kind = k_word;
    call.args[call.count].bits = bits;
    call.count = static_cast<uint8_t>(call.count + 1);
}

/// Appends a character pointer as an offset into the case's letter buffer.
void add_text(Log& log, const char* text) {
    auto& call = log.seen[log.count];
    OA_CHECK(call.count < std::size(call.args));
    if (call.count >= std::size(call.args))
        return;
    const bool inside = log.letters != nullptr && text != nullptr && text >= log.letters &&
                        text <= log.letters + log.letter_count;
    OA_CHECK(inside);
    call.args[call.count].kind = k_text;
    call.args[call.count].bits = inside ? static_cast<uint32_t>(text - log.letters) : 0xffffffffu;
    call.count = static_cast<uint8_t>(call.count + 1);
}

/// Appends a directory or file name.
void add_image(Log& log, const char* text) {
    auto& call = log.seen[log.count];
    OA_CHECK(call.count < std::size(call.args));
    if (call.count >= std::size(call.args))
        return;
    call.args[call.count].kind = k_image;
    call.args[call.count].chars = text;
    call.count = static_cast<uint8_t>(call.count + 1);
}

/// Closes the call opened by begin.
void finish(Log& log) {
    if (log.count < static_cast<int>(std::size(log.seen)))
        log.count += 1;
}

void on_draw(
    void* context,
    uint32_t font,
    int32_t x,
    int32_t y,
    int32_t slot,
    const char* text,
    int32_t limit
) {
    auto& log = *static_cast<Log*>(context);
    begin(log, draw_glyphs_calls_draw);
    add_word(log, font);
    add_word(log, static_cast<uint32_t>(x));
    add_word(log, static_cast<uint32_t>(y));
    add_word(log, static_cast<uint32_t>(slot));
    add_text(log, text);
    add_word(log, static_cast<uint32_t>(limit));
    finish(log);
}

int32_t on_measure(void* context, uint32_t font, int32_t slot, int32_t width, const char* text) {
    auto& log = *static_cast<Log*>(context);
    begin(log, glyph_run_height_calls_measure);
    add_word(log, font);
    add_word(log, static_cast<uint32_t>(slot));
    add_word(log, static_cast<uint32_t>(width));
    add_text(log, text);
    finish(log);
    return log.answer;
}

const char* on_copy(void* context, uint32_t font, int32_t slot) {
    auto& log = *static_cast<Log*>(context);
    begin(log, copy_font_name_calls_copy_name);
    add_word(log, font);
    add_word(log, static_cast<uint32_t>(slot));
    finish(log);
    return log.answer_text;
}

void on_apply_palette(void* context, uint32_t fire, int32_t palette) {
    auto& log = *static_cast<Log*>(context);
    begin(log, reload_fonts_calls_apply_palette);
    add_word(log, fire);
    add_word(log, static_cast<uint32_t>(palette));
    finish(log);
}

void on_reload_images(void* context, uint32_t image) {
    auto& log = *static_cast<Log*>(context);
    begin(log, reload_fonts_calls_reload_images);
    add_word(log, image);
    finish(log);
}

void on_reload_glyphs(void* context, uint32_t font) {
    auto& log = *static_cast<Log*>(context);
    begin(log, reload_fonts_calls_reload_glyphs);
    add_word(log, font);
    finish(log);
}

void on_store_width(void* context, uint32_t block, int32_t width) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_store_width);
    add_word(log, block);
    add_word(log, static_cast<uint32_t>(width));
    finish(log);
    log.block->leading[2] = width;
}

void on_store_height(void* context, uint32_t block, int32_t height) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_store_height);
    add_word(log, block);
    add_word(log, static_cast<uint32_t>(height));
    finish(log);
    log.block->leading[3] = height;
}

void on_place_surface(
    void* context, uint32_t fire, int32_t left, int32_t top, int32_t width, int32_t height
) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_place_surface);
    add_word(log, fire);
    add_word(log, static_cast<uint32_t>(left));
    add_word(log, static_cast<uint32_t>(top));
    add_word(log, static_cast<uint32_t>(width));
    add_word(log, static_cast<uint32_t>(height));
    finish(log);
}

void on_set_directory(void* context, uint32_t font, const char* directory) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_set_directory);
    add_word(log, font);
    add_image(log, directory);
    finish(log);
}

int32_t on_load_font(void* context, uint32_t font, const char* file) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_load_font);
    add_word(log, font);
    add_image(log, file);
    finish(log);
    return log.answer;
}

void on_select_slot(void* context, uint32_t font, int32_t slot) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_select_slot);
    add_word(log, font);
    add_word(log, static_cast<uint32_t>(slot));
    finish(log);
}

void on_set_cursor_images(void* context, uint32_t cursor, uint32_t image) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_set_cursor_images);
    add_word(log, cursor);
    add_word(log, image);
    finish(log);
}

void on_show_cursor(void* context, uint32_t cursor) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_show_cursor);
    add_word(log, cursor);
    finish(log);
}

void on_publish_block(void* context, uint32_t block) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_block);
    add_word(log, block);
    finish(log);
}

void on_publish_image(void* context, uint32_t image) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_image);
    add_word(log, image);
    finish(log);
}

void on_publish_text(void* context, uint32_t text) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_text);
    add_word(log, text);
    finish(log);
}

void on_publish_font(void* context, uint32_t font) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_font);
    add_word(log, font);
    finish(log);
}

void on_publish_input(void* context, uint32_t input) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_input);
    add_word(log, input);
    finish(log);
}

void on_publish_brush(void* context, uint32_t brush) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_brush);
    add_word(log, brush);
    finish(log);
}

void on_publish_cursor(void* context, uint32_t cursor) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_cursor);
    add_word(log, cursor);
    finish(log);
}

void on_publish_sound(void* context, uint32_t sound) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_sound);
    add_word(log, sound);
    finish(log);
}

void on_publish_graphics(void* context, uint32_t graphics) {
    auto& log = *static_cast<Log*>(context);
    begin(log, load_default_font_calls_publish_graphics);
    add_word(log, graphics);
    finish(log);
}

/// The directory or font file a load call must pass through.
const char* load_literal(uint8_t called) {
    if (called == load_default_font_calls_set_directory)
        return "Fonts\\";
    if (called == load_default_font_calls_load_font)
        return "Times New Roman (100B).gaf";
    return nullptr;
}

/// Bytes after a call: listed rows replace the bytes from before, and every other byte stays.
template <typename Change>
void expect_changes(
    const void* before,
    const void* after,
    std::size_t size,
    int8_t buffer,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    const auto* prior = static_cast<const uint8_t*>(before);
    const auto* now = static_cast<const uint8_t*>(after);
    for (uint32_t index = 0; index < count; ++index) {
        const auto& row = changes[first + index];
        if (row.buffer != buffer)
            continue;
        OA_CHECK(row.offset < size);
    }
    for (std::size_t index = 0; index < size; ++index) {
        uint8_t want = prior[index];
        for (uint32_t change = 0; change < count; ++change) {
            const auto& row = changes[first + change];
            if (row.buffer == buffer && row.offset == index)
                want = row.value;
        }
        OA_CHECK(now[index] == want);
    }
}

/// One forwarded argument against the case's reference.
template <typename Ref, typename TokenOf, typename ImageOf>
void expect_argument(
    const Arg& arg,
    const Ref& ref,
    int8_t letters,
    TokenOf token_of,
    ImageOf image_of,
    uint8_t called
) {
    if (ref.buffer == -1) {
        OA_CHECK(arg.kind == k_word);
        OA_CHECK(arg.bits == static_cast<uint32_t>(ref.offset));
        return;
    }
    if (ref.buffer == -3) {
        const char* literal = image_of(called);
        OA_CHECK(arg.kind == k_image);
        OA_CHECK(literal != nullptr);
        OA_CHECK(arg.chars != nullptr);
        if (literal != nullptr && arg.chars != nullptr)
            OA_CHECK(std::strcmp(arg.chars, literal) == 0);
        return;
    }
    OA_CHECK(ref.buffer != -2);
    if (letters >= 0 && ref.buffer == letters) {
        OA_CHECK(arg.kind == k_text);
        OA_CHECK(arg.bits == static_cast<uint32_t>(ref.offset));
        return;
    }
    OA_CHECK(ref.buffer >= 0);
    OA_CHECK(arg.kind == k_word);
    OA_CHECK(arg.bits == token_of(ref.buffer));
    OA_CHECK(ref.offset == 0);
}

/// Every call of one case, in order.
template <typename Call, typename TokenOf, typename ImageOf>
void expect_calls(
    const Log& log,
    const Call* calls,
    uint32_t first,
    uint32_t count,
    int8_t letters,
    TokenOf token_of,
    ImageOf image_of
) {
    OA_CHECK(log.count == static_cast<int>(count));
    if (log.count != static_cast<int>(count))
        return;
    for (uint32_t index = 0; index < count; ++index) {
        const auto& expect = calls[first + index];
        const auto& got = log.seen[index];
        OA_CHECK(got.called == static_cast<uint8_t>(expect.called));
        OA_CHECK(got.count == expect.argument_count);
        if (got.count != expect.argument_count)
            continue;
        for (uint8_t argument = 0; argument < got.count; ++argument) {
            expect_argument(
                got.args[argument],
                expect.arguments[argument],
                letters,
                token_of,
                image_of,
                got.called
            );
        }
    }
}

uint32_t token_of_case(uint32_t index, uint32_t base) {
    return base + index * 0x100u;
}

void check_draw() {
    namespace startup = oa::kingdoms::ui::text::startup;
    OA_CHECK(std::size(draw_glyphs_cases) == 4);
    Log log;
    startup::StartupHooks hooks{};
    hooks.context = &log;
    hooks.draw_glyphs = on_draw;
    uint32_t index = 0;
    for (const auto& one : draw_glyphs_cases) {
        const uint32_t font_token = token_of_case(index, 0xa1000001u);
        log = Log();
        log.letters = k_letters;
        log.letter_count = sizeof k_letters - 1;
        oa::kingdoms::KingdomsUi ui{};
        ui.font_handler = font_token;
        const auto before = ui;
        startup::text_draw_glyphs(
            ui, one.x, one.y, k_letters + one.text.offset, one.slot, one.limit, hooks
        );
        OA_CHECK(std::memcmp(&before, &ui, sizeof ui) == 0);
        auto token_of = [&](int8_t buffer) -> uint32_t {
            if (buffer == draw_glyphs_font)
                return font_token;
            return 0;
        };
        auto image_of = [](uint8_t) -> const char* { return nullptr; };
        expect_calls(
            log,
            draw_glyphs_calls,
            one.first_call,
            one.call_count,
            draw_glyphs_letters,
            token_of,
            image_of
        );
        ++index;
    }
}

void check_measure() {
    namespace startup = oa::kingdoms::ui::text::startup;
    OA_CHECK(std::size(glyph_run_height_cases) == 4);
    Log log;
    startup::StartupHooks hooks{};
    hooks.context = &log;
    hooks.glyph_run_metric = on_measure;
    uint32_t index = 0;
    for (const auto& one : glyph_run_height_cases) {
        const uint32_t font_token = token_of_case(index, 0xa2000001u);
        log = Log();
        log.letters = k_letters;
        log.letter_count = sizeof k_letters - 1;
        log.answer = one.result;
        oa::kingdoms::KingdomsUi ui{};
        ui.font_handler = font_token;
        const auto before = ui;
        const int32_t got = startup::text_glyph_run_metric(
            ui, one.slot, one.width, k_letters + one.text.offset, hooks
        );
        OA_CHECK(got == one.result);
        OA_CHECK(one.call_count == 1);
        const auto& call = glyph_run_height_calls[one.first_call];
        OA_CHECK(call.result.buffer == -1);
        OA_CHECK(static_cast<int32_t>(static_cast<uint32_t>(call.result.offset)) == one.result);
        OA_CHECK(std::memcmp(&before, &ui, sizeof ui) == 0);
        auto token_of = [&](int8_t buffer) -> uint32_t {
            if (buffer == glyph_run_height_font)
                return font_token;
            return 0;
        };
        auto image_of = [](uint8_t) -> const char* { return nullptr; };
        expect_calls(
            log,
            glyph_run_height_calls,
            one.first_call,
            one.call_count,
            glyph_run_height_letters,
            token_of,
            image_of
        );
        ++index;
    }
}

void check_copy() {
    namespace startup = oa::kingdoms::ui::text::startup;
    OA_CHECK(std::size(copy_font_name_cases) == 4);
    Log log;
    startup::StartupHooks hooks{};
    hooks.context = &log;
    hooks.copy_font_name = on_copy;
    uint32_t index = 0;
    for (const auto& one : copy_font_name_cases) {
        const uint32_t font_token = token_of_case(index, 0xa3000001u);
        const char* expected = nullptr;
        if (one.result.buffer < 0) {
            OA_CHECK(one.result.buffer == -1);
            OA_CHECK(one.result.offset == 0);
        } else {
            OA_CHECK(one.result.buffer == copy_font_name_copied);
            expected = k_copied + one.result.offset;
        }
        log = Log();
        log.answer_text = expected;
        oa::kingdoms::KingdomsUi ui{};
        ui.font_handler = font_token;
        const auto before = ui;
        const char* got = startup::text_copy_font_name(ui, one.slot, hooks);
        OA_CHECK(got == expected);
        OA_CHECK(one.call_count == 1);
        const auto& call = copy_font_name_calls[one.first_call];
        OA_CHECK(call.result.buffer == one.result.buffer);
        OA_CHECK(call.result.offset == one.result.offset);
        OA_CHECK(std::memcmp(&before, &ui, sizeof ui) == 0);
        auto token_of = [&](int8_t buffer) -> uint32_t {
            if (buffer == copy_font_name_font)
                return font_token;
            return 0;
        };
        auto image_of = [](uint8_t) -> const char* { return nullptr; };
        expect_calls(
            log,
            copy_font_name_calls,
            one.first_call,
            one.call_count,
            k_no_letters,
            token_of,
            image_of
        );
        ++index;
    }
}

void check_reload() {
    namespace startup = oa::kingdoms::ui::text::startup;
    OA_CHECK(std::size(reload_fonts_cases) == 3);
    Log log;
    startup::StartupHooks hooks{};
    hooks.context = &log;
    hooks.apply_palette = on_apply_palette;
    hooks.reload_images = on_reload_images;
    hooks.reload_glyphs = on_reload_glyphs;
    uint32_t index = 0;
    for (const auto& one : reload_fonts_cases) {
        const uint32_t fire_token = token_of_case(index, 0xf4000001u);
        const uint32_t image_token = token_of_case(index, 0x14000001u);
        const uint32_t font_token = token_of_case(index, 0xa4000001u);
        log = Log();
        oa::kingdoms::KingdomsUi ui{};
        ui.firesurf = fire_token;
        ui.image_handler = image_token;
        ui.font_handler = font_token;
        const auto before = ui;
        startup::text_reload_fonts(ui, one.palette, hooks);
        OA_CHECK(std::memcmp(&before, &ui, sizeof ui) == 0);
        auto token_of = [&](int8_t buffer) -> uint32_t {
            if (buffer == reload_fonts_fire)
                return fire_token;
            if (buffer == reload_fonts_image)
                return image_token;
            if (buffer == reload_fonts_font)
                return font_token;
            return 0;
        };
        auto image_of = [](uint8_t) -> const char* { return nullptr; };
        expect_calls(
            log,
            reload_fonts_calls,
            one.first_call,
            one.call_count,
            k_no_letters,
            token_of,
            image_of
        );
        ++index;
    }
}

void check_load() {
    namespace startup = oa::kingdoms::ui::text::startup;
    OA_CHECK(std::size(load_default_font_cases) == 3);
    OA_CHECK(std::size(load_default_font_calls) == 51);
    Log log;
    startup::StartupHooks hooks{};
    hooks.context = &log;
    hooks.store_width = on_store_width;
    hooks.store_height = on_store_height;
    hooks.place_surface = on_place_surface;
    hooks.set_directory = on_set_directory;
    hooks.load_font = on_load_font;
    hooks.select_slot = on_select_slot;
    hooks.set_cursor_images = on_set_cursor_images;
    hooks.show_cursor = on_show_cursor;
    hooks.publish_block = on_publish_block;
    hooks.publish_image = on_publish_image;
    hooks.publish_text = on_publish_text;
    hooks.publish_font = on_publish_font;
    hooks.publish_input = on_publish_input;
    hooks.publish_brush = on_publish_brush;
    hooks.publish_cursor = on_publish_cursor;
    hooks.publish_sound = on_publish_sound;
    hooks.publish_graphics = on_publish_graphics;
    static oa::kingdoms::KingdomsImageHandler image;
    static const oa::kingdoms::KingdomsImageHandler zeros{};
    uint32_t index = 0;
    for (const auto& one : load_default_font_cases) {
        const uint32_t block_token = token_of_case(index, 0xb1000001u);
        const uint32_t fire_token = token_of_case(index, 0xf1000001u);
        const uint32_t font_token = token_of_case(index, 0xa5000001u);
        const uint32_t image_token = token_of_case(index, 0x15000001u);
        const uint32_t text_token = token_of_case(index, 0x71000001u);
        const uint32_t cursor_token = token_of_case(index, 0xc1000001u);
        int32_t answer = 0;
        bool found_load = false;
        for (uint32_t call_index = 0; call_index < one.call_count; ++call_index) {
            const auto& call = load_default_font_calls[one.first_call + call_index];
            if (call.called != load_default_font_calls_load_font)
                continue;
            OA_CHECK(call.result.buffer == -1);
            answer = static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
            found_load = true;
        }
        OA_CHECK(found_load);
        for (uint32_t change = 0; change < one.change_count; ++change) {
            const auto buffer = load_default_font_changes[one.first_change + change].buffer;
            OA_CHECK(buffer == load_default_font_iface || buffer == load_default_font_block);
        }
        log = Log();
        log.block = nullptr;
        log.answer = answer;
        oa::kingdoms::KingdomsUi ui{};
        oa::kingdoms::KingdomsUiBlock block{};
        std::memset(&image, 0, sizeof image);
        ui.block = block_token;
        ui.firesurf = fire_token;
        ui.image_handler = image_token;
        ui.font_handler = font_token;
        ui.text_handler = text_token;
        ui.input_handler = one.iface_input_handler;
        ui.cursor_handler = cursor_token;
        ui.sound_handler = one.iface_sound_handler;
        ui.brush_handler = one.iface_brush_handler;
        ui.graphics_handler = one.iface_graphics_handler;
        log.block = &block;
        const auto ui_before = ui;
        const auto block_before = block;
        int32_t loaded = 0;
        uint32_t font_surface = 0xffffffffu;
        uint32_t text_font = 0xffffffffu;
        startup::text_load_bold_times_from_fonts(
            ui,
            block,
            image,
            loaded,
            font_surface,
            text_font,
            hooks,
            one.left,
            one.top,
            one.width,
            one.height
        );
        std::memcpy(ui.block_before_handlers, &loaded, sizeof loaded);
        expect_changes(
            &ui_before,
            &ui,
            sizeof ui,
            load_default_font_iface,
            load_default_font_changes,
            one.first_change,
            one.change_count
        );
        expect_changes(
            &block_before,
            &block,
            sizeof block,
            load_default_font_block,
            load_default_font_changes,
            one.first_change,
            one.change_count
        );
        OA_CHECK(font_surface == fire_token);
        OA_CHECK(text_font == font_token);
        uint32_t tail_bits = 0;
        const auto tail_at = offsetof(oa::kingdoms::KingdomsImageHandler, tail);
        std::memcpy(
            &tail_bits, reinterpret_cast<const uint8_t*>(&image) + tail_at, sizeof tail_bits
        );
        OA_CHECK(tail_bits == fire_token);
        std::memset(reinterpret_cast<uint8_t*>(&image) + tail_at, 0, sizeof tail_bits);
        OA_CHECK(std::memcmp(&image, &zeros, sizeof image) == 0);
        auto token_of = [&](int8_t buffer) -> uint32_t {
            if (buffer == load_default_font_block)
                return block_token;
            if (buffer == load_default_font_fire)
                return fire_token;
            if (buffer == load_default_font_font)
                return font_token;
            if (buffer == load_default_font_image)
                return image_token;
            if (buffer == load_default_font_text)
                return text_token;
            if (buffer == load_default_font_cursor)
                return cursor_token;
            return 0;
        };
        expect_calls(
            log,
            load_default_font_calls,
            one.first_call,
            one.call_count,
            k_no_letters,
            token_of,
            load_literal
        );
        ++index;
    }
}

} // namespace

void check_startup() {
    OA_CHECK(oa::kingdoms::ui::text::startup::not_implemented_routines().empty());
    check_draw();
    check_measure();
    check_copy();
    check_reload();
    check_load();
}
