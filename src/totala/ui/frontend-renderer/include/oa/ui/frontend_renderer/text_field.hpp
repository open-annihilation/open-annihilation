// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The fields of a panel that names no picture of its own: the frame round a
// list or a text field, a text field with its text and its cursor, and the
// GUI text and skins they are drawn with.

#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/kit/artless.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::ui::frontend_renderer {

/// Finds a GUI art sequence by name, without regard to case.
///
/// @param archive the archive
/// @param name the sequence's name
/// @return the sequence, or null when the archive has none of that name
[[nodiscard]] const formats::gaf::Sequence*
gui_sequence(const formats::gaf::Archive& archive, std::string_view name);

/// Lays a skin's tiles over a rectangle of an RGB image, in the order the tiles are drawn.
///
/// Fewer than two frames draws the first at the rectangle's top-left. Two or
/// more are tiled from the skin's first frame, the far column and row ending
/// flush with the rectangle. Frame origins are not applied, and a pixel a
/// frame does not cover keeps what is there.
///
/// @param[in,out] rgb the image, three bytes a pixel
/// @param image_width the image's width
/// @param image_height the image's height
/// @param skin the skin, with its frames
/// @param origin_x the rectangle's left column
/// @param origin_y the rectangle's top row
/// @param width the rectangle's width
/// @param height the rectangle's height
/// @param palette the palette the frames' indices select from
/// @return false when a frame the skin needs cannot be drawn
bool draw_skin(
    std::span<uint8_t> rgb,
    uint32_t image_width,
    uint32_t image_height,
    const formats::gaf::Sequence& skin,
    int32_t origin_x,
    int32_t origin_y,
    int32_t width,
    int32_t height,
    const PaletteBytes& palette
);

/// Draws the frame of a list, or of a text field, with its black inside: the
/// common GUI art's list-box tiles, grown three pixels past the rectangle on
/// every side.
///
/// @param[in,out] rgb the image, three bytes a pixel
/// @param image_width the image's width
/// @param image_height the image's height
/// @param art the archive holding the common GUI art; one without the tiles
///        draws nothing
/// @param rect the list's or field's rectangle on the image
/// @param palette the palette the tiles' indices select from
void draw_field_frame(
    std::span<uint8_t> rgb,
    uint32_t image_width,
    uint32_t image_height,
    const formats::gaf::Archive& art,
    const SourceRect& rect,
    const PaletteBytes& palette
);

/// Returns a palette entry as a screen's light table shows it at a level.
///
/// @param screen the screen's resources
/// @param entry the palette entry
/// @param level light level, 1..31; 0 leaves the entry as it is
/// @return the lit entry; `entry` without a whole light table
[[nodiscard]] uint8_t
lit_entry(const ScreenResources& screen, uint8_t entry, uint8_t level) noexcept;

/// Draws text in a font, clipped to a box, in the screen's palette.
///
/// The text keeps the game's own fonts whatever the Language settings say,
/// the battle room's chat entry included, as do the screens' lists and
/// buttons: a character the font lacks is drawn in the modern fonts, in the
/// font's own colour, as with them off.
///
/// @param[in,out] surface image drawn on
/// @param screen the screen's resources
/// @param font font the text is drawn in
/// @param text text drawn
/// @param box the box, in pixels
/// @param light_level light-table level the text is drawn at, 1..31; 0 draws it unlit
void draw_box_text(
    Surface& surface,
    const ScreenResources& screen,
    const formats::fnt::Font& font,
    std::string_view text,
    const SourceRect& box,
    uint8_t light_level = 0
);

/// The light level the focused field of a menu, a dialog or a room draws its text at.
inline constexpr uint8_t menu_field_light = 30;

/// The light level a line typed over a battle is drawn at. In the game's own
/// fonts and light table levels 15 to 17 look the same, as 3.1c's does.
inline constexpr uint8_t battle_field_light = 16;

/// A text field as it stands: what it holds and whether it has the keyboard.
struct TextFieldState {
    SourceRect rect{};               ///< where it lies on the image
    std::string_view text{};         ///< the text typed, up to the cursor
    std::string_view composition{};  ///< the input method's, after the text; focused field only
    std::string_view after{};        ///< the text after the cursor; focused field only
    bool focused{};                  ///< its text is lit and its cursor shows
    uint8_t light{menu_field_light}; ///< the light level of its text while it is focused
    std::array<uint8_t, 3> cursor{}; ///< the cursor's colour
};

/// Draws a text field's text and cursor as 3.1c draws them, over its frame or its black inside.
///
/// The text starts at the field's left edge, three rows below its top. The
/// focused field's is lit, and a bar one pixel wide and a row taller than the
/// font stands after it, before the text that follows the cursor. The bar does
/// not blink, and stays inside the field when the text is longer than the field.
///
/// @param[in,out] surface image drawn on
/// @param screen the screen's resources
/// @param field the field
void draw_text_field(Surface& surface, const ScreenResources& screen, const TextFieldState& field);

/// The palette entry a text field's cursor is drawn in, as it stands.
inline constexpr std::size_t text_cursor_entry = 9;

} // namespace oa::ui::frontend_renderer
