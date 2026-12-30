// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The captions of a language over the pictures of a GAF file, drawn in the
// bundled fonts and the faces of the language packs. Each game names the
// file, the colours its indices stand for and the packs' captions.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/present/picture_captions.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace oa::present {

/// Puts the faces of the language shown on a stack when they have changed since the generation
/// it holds. Returns true when they changed.
using FollowFonts =
    std::function<bool(oa::platform::text_font::FontStack* stack, std::optional<uint64_t>&)>;

/// The fonts captions are drawn in, opened when the first caption asks for them, and the lines
/// drawn so far. One thread at a time uses it.
class CaptionFonts {
  public:

    /// Opens the bundled fonts once, and forgets the lines drawn before the faces changed.
    ///
    /// @param follow puts the language's faces on them
    /// @return false when the bundled fonts do not open
    bool open(const FollowFonts& follow);

    /// Returns what draws a line, keeping each line drawn.
    /// @return the drawing, which uses this object
    [[nodiscard]] CaptionDraw pen();

    /// Tells whether the fonts hold every character of a caption.
    ///
    /// @param text the caption, in UTF-8
    /// @return false for a character no face holds, or while the fonts are not open
    [[nodiscard]] bool draws(std::string_view text) const;

  private:

    bool opened_{};
    std::unique_ptr<oa::platform::text_font::FontStack> fonts_{};
    /// The faces the fonts hold; empty before they take any.
    std::optional<uint64_t> generation_{};
    /// The lines drawn, by text and pixel size; an empty one could not be drawn.
    std::map<std::pair<std::string, int32_t>, std::optional<CaptionLine>> lines_{};
};

/// Finds the keys of a picture's section of pictures.tdf by its picture_name; null for none.
using FindCaption = std::function<const CaptionKeys*(const std::string& name)>;

/// Draws a language's captions over the sequences of a GAF file that its pictures.tdf names.
///
/// @param file the GAF's path, as it was read
/// @param[in,out] archive the decoded sequences
/// @param first_sequence the first of the archive's sequences that came from the file
/// @param palette 256 entries of 4 bytes, red, green, blue and one unused
/// @param find finds a picture's captions
/// @param pen asked for once, when a picture has a caption; an empty answer draws none
void caption_sequences(
    std::string_view file,
    oa::formats::gaf::Archive& archive,
    std::size_t first_sequence,
    std::span<const uint8_t> palette,
    const FindCaption& find,
    const std::function<CaptionDraw()>& pen
);

} // namespace oa::present
