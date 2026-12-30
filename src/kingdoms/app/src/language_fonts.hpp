// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The modern fonts Kingdoms draws a text in that its installed fonts cannot,
// opened once for every screen, with the faces of the language shown.
#pragma once

#include "oa/app/shell/language_packs.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/ui/text/modern_text.hpp"
#include "oa/platform/text_font.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace oa::kingdoms::app {

/// Puts the faces of a language in effect, for the game and for the screens over it.
///
/// @param fonts the faces of its packs
/// @param writing how its texts are drawn
void show_language_fonts(oa::app::LanguageFonts fonts, const ui::text::modern::Language& writing);

/// Returns how the language shown is written.
/// @return the same place for the whole run, which show_language_fonts changes
[[nodiscard]] const ui::text::modern::Language& shown_writing() noexcept;

/// Returns the open fonts with the faces of the language shown.
/// @return the stack; null when this copy of the game has no modern fonts
[[nodiscard]] oa::platform::text_font::FontStack* language_fonts();

/// Puts the faces of the language shown on another stack when they have changed.
///
/// @param[in,out] stack the stack; null notes the change alone
/// @param[in,out] generation the faces the stack holds; empty before it took any
/// @return true when they changed
bool follow_language_fonts(
    oa::platform::text_font::FontStack* stack, std::optional<uint64_t>& generation
);

/// Puts the captions a language draws over the game's pictures in effect.
///
/// @param captions the captions of its packs
void show_language_pictures(oa::data::languages::PictureCaptions captions);

/// Returns a number that changes when the captions do, so that a picture already captioned is
/// read again.
/// @return the captions' generation
[[nodiscard]] uint64_t language_pictures_generation() noexcept;

/// Draws the captions of the language shown over the sequences of a picture file that they name.
///
/// @param file the file's path in the game's data
/// @param[in,out] archive its decoded sequences
/// @param colours 256 entries of 4 bytes, red, green, blue and one unused
void caption_language_pictures(
    std::string_view file, oa::formats::gaf::Archive& archive, std::span<const uint8_t> colours
);

} // namespace oa::kingdoms::app
