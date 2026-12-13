// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Layered pictures for Kingdoms menu backgrounds and icons. A file is TDF
// text: one section per sequence, FrameN children, and LayerN children that
// name a picture file.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::formats::tsf {

/// Frames one section may contain. A section with more children is refused.
inline constexpr uint32_t max_frames = 4096;
/// Layers one frame may contain. A frame with more children is refused.
inline constexpr uint32_t max_layers = 256;
/// Characters kept of a layer's picture name.
inline constexpr std::size_t filename_chars = 254;
/// Colour key a layer uses when it does not name one.
inline constexpr int32_t default_colour_key = 246;

/// One picture drawn in a frame.
struct Layer {
    int32_t anchor_x = 0;
    int32_t anchor_y = 0;
    /// Palette index treated as transparent. 246 when the layer omits it.
    int32_t colour_key = default_colour_key;
    /// Picture file named by the layer, at most filename_chars characters.
    std::string filename;
};

/// One moment of a sequence.
struct Frame {
    int32_t delay = 0;
    std::vector<Layer> layers;
};

/// One named run of frames.
struct Sequence {
    std::string name;
    /// True only when the section's Looping value is 1.
    bool looping = false;
    std::vector<Frame> frames;
};

enum class ErrorCode {
    none,
    /// The text is not a TDF document.
    malformed,
    /// A section or a frame has more children than the limit.
    limit,
};

struct Error {
    ErrorCode code = ErrorCode::none;
    std::string message;
};

struct ParseResult {
    std::vector<Sequence> sequences;
    std::optional<Error> error;

    /// Returns whether the text was a picture list.
    [[nodiscard]] bool ok() const noexcept { return !error.has_value(); }
};

/// Reads a picture list from TDF text.
///
/// Top-level sections are sequences, in file order. Each sequence takes
/// Frame0, Frame1, and so on while the child exists and the index is below
/// the section's child count; a missing FrameN stops the run. Each frame
/// takes LayerN the same way. Looping is true only when its value is 1.
/// Delay, AnchorX and AnchorY default to 0. XColor defaults to
/// default_colour_key. A picture name longer than filename_chars is cut.
/// Strings are copied out of the text.
///
/// @param text TDF text; the length is kept, so a NUL inside it is part of
///     the text
/// @return the sequences, or malformed when the text is not TDF, or limit
///     when a section or frame has more children than the limit
[[nodiscard]] ParseResult parse(std::string_view text);

} // namespace oa::formats::tsf
