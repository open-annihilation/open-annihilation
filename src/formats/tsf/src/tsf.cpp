// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Layered pictures for Kingdoms menu backgrounds and icons.

#include "oa/formats/tsf.hpp"

#include "oa/formats/tdf.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

namespace oa::formats::tsf {
namespace {

/// Builds "FrameN" or "LayerN".
///
/// @param prefix "Frame" or "Layer"
/// @param index the number appended
/// @return the name
[[nodiscard]] std::string indexed_name(const char* prefix, uint32_t index) {
    char name[32];
    std::snprintf(name, sizeof name, "%s%u", prefix, index);
    return name;
}

/// Copies a picture name, keeping at most filename_chars characters.
///
/// @param value the field text, or null when the field is missing
/// @return the name
[[nodiscard]] std::string picture_name(const char* value) {
    if (value == nullptr)
        return {};
    const auto length = std::strlen(value);
    const auto kept = length < filename_chars ? length : filename_chars;
    return std::string(value, kept);
}

/// Reads Layer0, Layer1, ... until one is missing.
///
/// @param frame_block the frame's TDF block
/// @param[out] frame receives the layers
/// @param[out] error set when the frame has too many children
/// @return false when the frame is over the layer limit
[[nodiscard]] bool
take_layers(const oa::formats::tdf::Block* frame_block, Frame& frame, Error& error) {
    const auto children = oa::formats::tdf::child_count(frame_block);
    if (children > max_layers) {
        error = {ErrorCode::limit, "TSF frame has more children than the layer limit"};
        return false;
    }
    frame.layers.reserve(children);
    for (uint32_t index = 0; index < children; ++index) {
        const auto name = indexed_name("Layer", index);
        const auto* layer_block = oa::formats::tdf::find_child(frame_block, name.c_str());
        if (layer_block == nullptr)
            break;
        Layer layer;
        layer.anchor_x = oa::formats::tdf::get_int(layer_block, "AnchorX", 0);
        layer.anchor_y = oa::formats::tdf::get_int(layer_block, "AnchorY", 0);
        if (const char* colour = oa::formats::tdf::find_value(layer_block, "XColor"))
            layer.colour_key = oa::formats::tdf::parse_int(colour);
        layer.filename = picture_name(oa::formats::tdf::find_value(layer_block, "Filename"));
        frame.layers.push_back(std::move(layer));
    }
    return true;
}

/// Reads Frame0, Frame1, ... until one is missing.
///
/// @param section the sequence's TDF block
/// @param[out] sequence receives the frames
/// @param[out] error set when a limit is passed
/// @return false when a section or frame is over its limit
[[nodiscard]] bool
take_frames(const oa::formats::tdf::Block* section, Sequence& sequence, Error& error) {
    const auto children = oa::formats::tdf::child_count(section);
    if (children > max_frames) {
        error = {ErrorCode::limit, "TSF section has more children than the frame limit"};
        return false;
    }
    sequence.frames.reserve(children);
    for (uint32_t index = 0; index < children; ++index) {
        const auto name = indexed_name("Frame", index);
        const auto* frame_block = oa::formats::tdf::find_child(section, name.c_str());
        if (frame_block == nullptr)
            break;
        Frame frame;
        frame.delay = oa::formats::tdf::get_int(frame_block, "Delay", 0);
        if (!take_layers(frame_block, frame, error))
            return false;
        sequence.frames.push_back(std::move(frame));
    }
    return true;
}

/// True only when Looping is present and its integer value is 1.
///
/// @param section the sequence's TDF block
/// @return whether the sequence loops
[[nodiscard]] bool looping_of(const oa::formats::tdf::Block* section) noexcept {
    const char* text = oa::formats::tdf::find_value(section, "Looping");
    if (text == nullptr)
        return false;
    return oa::formats::tdf::parse_int(text) == 1;
}

} // namespace

ParseResult parse(std::string_view text) {
    oa::formats::tdf::OwnedDocument document;
    oa::formats::tdf::ParseError failure;
    if (!document.parse(text, &failure)) {
        ParseResult result;
        result.error = Error{ErrorCode::malformed, oa::formats::tdf::describe(failure)};
        return result;
    }

    ParseResult result;
    const auto* root = document.root();
    const auto sections = oa::formats::tdf::child_count(root);
    result.sequences.reserve(sections);
    for (uint32_t index = 0; index < sections; ++index) {
        const auto* section = oa::formats::tdf::child_at(root, index);
        Sequence sequence;
        if (section != nullptr && section->name != nullptr)
            sequence.name = section->name;
        sequence.looping = looping_of(section);
        Error error;
        if (!take_frames(section, sequence, error)) {
            result.sequences.clear();
            result.error = std::move(error);
            return result;
        }
        result.sequences.push_back(std::move(sequence));
    }
    return result;
}

} // namespace oa::formats::tsf
