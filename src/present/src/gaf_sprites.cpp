// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/gaf_sprites.hpp"

#include "oa/formats/gaf.hpp"

#include <algorithm>
#include <utility>

namespace oa::present {

namespace {

namespace gaf = formats::gaf;

/// Levels of frame records a sprite takes: a frame and its children.
constexpr size_t sprite_levels = 2;

static_assert(gaf_max_bytes == gaf::limit::input_bytes);
static_assert(gaf_name_size == gaf::layout::sequence_name_bytes);

/// What a parsed file's records need before any of them is made.
struct RecordCounts {
    size_t slots{};
    size_t children{};
    uint32_t furthest_raw_data{}; ///< largest data offset of a raw frame or child
};

uint8_t ascii_lower(char c) noexcept {
    const auto byte = static_cast<uint8_t>(c);
    return byte >= 'A' && byte <= 'Z' ? static_cast<uint8_t>(byte + ('a' - 'A')) : byte;
}

// Case-insensitive match of a NUL-padded name field against `name`.
bool name_matches(const char (&field)[gaf_name_size], const char* name) noexcept {
    for (int32_t i = 0; i < gaf_name_size; ++i) {
        if (ascii_lower(field[i]) != ascii_lower(name[i])) {
            return false;
        }
        if (field[i] == '\0') {
            return true;
        }
    }
    return name[gaf_name_size] == '\0';
}

/// Returns the load status of a file the GAF reader refused.
///
/// @param error why it was refused
/// @return the status of the part the error is about; too_large for a limit,
///     and nested_children for a child with children, a cycle included
GafStatus status_of(const gaf::Error& error) noexcept {
    switch (error.code) {
    case gaf::ErrorCode::input_limit:
    case gaf::ErrorCode::sequence_limit:
    case gaf::ErrorCode::frame_limit:
    case gaf::ErrorCode::pixel_limit:
    case gaf::ErrorCode::side_limit:
        return GafStatus::too_large;
    case gaf::ErrorCode::nesting_limit:
    case gaf::ErrorCode::pointer_cycle:
        return GafStatus::nested_children;
    default:
        break;
    }
    switch (error.part) {
    case gaf::FilePart::sequence:
        return GafStatus::sequence_outside;
    case gaf::FilePart::frame_record:
        return GafStatus::header_outside;
    case gaf::FilePart::layer_table:
        return GafStatus::children_outside;
    case gaf::FilePart::pixels:
        return GafStatus::pixels_outside;
    case gaf::FilePart::rows:
        return GafStatus::malformed_rows;
    case gaf::FilePart::none:
    case gaf::FilePart::file_header:
        break;
    }
    return GafStatus::short_header;
}

/// Counts the slots and children a parsed file fills.
///
/// @param archive parsed file, with at most sprite_levels levels of records
/// @param sources one for each of its frames and layers
/// @return the counts, and what the check over all data offsets needs
RecordCounts
count_records(const gaf::Archive& archive, const std::vector<gaf::FrameSource>& sources) {
    RecordCounts counts;
    auto source = sources.begin();
    const auto count = [&counts, &source](const gaf::Frame& frame) {
        if (frame.layers.empty() && !frame.compressed)
            counts.furthest_raw_data = std::max(counts.furthest_raw_data, source->data_offset);
        ++source;
    };
    for (const gaf::Sequence& sequence : archive.sequences) {
        counts.slots += sequence.frames.size();
        for (const gaf::Frame& frame : sequence.frames) {
            count(frame);
            counts.children += frame.layers.size();
            for (const gaf::Frame& layer : frame.layers)
                count(layer);
        }
    }
    return counts;
}

/// Returns whether two of a file's frames and layers are one record.
///
/// @param sources one for each frame and layer
bool record_reached_twice(const std::vector<gaf::FrameSource>& sources) {
    const auto not_after = [](const gaf::FrameSource& first, const gaf::FrameSource& second) {
        return second.record_offset <= first.record_offset;
    };
    // Most files list their records in order, each after the one before.
    if (std::adjacent_find(sources.begin(), sources.end(), not_after) == sources.end())
        return false;
    std::vector<uint32_t> offsets;
    offsets.reserve(sources.size());
    for (const gaf::FrameSource& source : sources)
        offsets.push_back(source.record_offset);
    std::sort(offsets.begin(), offsets.end());
    return std::adjacent_find(offsets.begin(), offsets.end()) != offsets.end();
}

/// Adds a frame's sprite, then its children's, to the relocated records.
///
/// @param frame parsed frame
/// @param sources one for each sprite of the file, in the order they are added
/// @param[in,out] sprites relocated records, holding the file's bytes, with
///     room reserved for every sprite and child so that none moves
/// @return the frame's sprite
Sprite* fill_sprite(
    const gaf::Frame& frame, const std::vector<gaf::FrameSource>& sources, GafSprites& sprites
) {
    const uint32_t data_offset = sources[sprites.sprites.size()].data_offset;
    Sprite& sprite = sprites.sprites.emplace_back();
    sprite.width = frame.width;
    sprite.height = frame.height;
    sprite.origin_x = frame.origin_x;
    sprite.origin_y = frame.origin_y;
    sprite.key = frame.transparency_index;
    sprite.encoding = frame.format_byte;
    sprite.child_count = frame.layer_count;
    sprite.child_draw_mode = frame.special_render_flag;
    sprite.reserved_after_child_draw_mode = frame.reserved;
    sprite.aux = nullptr;
    if (!frame.layers.empty()) {
        const size_t first_child = sprites.children.size();
        sprites.children.resize(first_child + frame.layers.size());
        sprite.data = &sprites.children[first_child];
        for (size_t i = 0; i < frame.layers.size(); ++i)
            sprites.children[first_child + i] = fill_sprite(frame.layers[i], sources, sprites);
    } else if (data_offset <= sprites.bytes.size()) {
        sprite.data = sprites.bytes.data() + data_offset;
    } else {
        // Only a frame of no pixels may name data past the file.
        sprite.data = nullptr;
    }
    return &sprite;
}

} // namespace

const char* gaf_status_text(GafStatus status) noexcept {
    switch (status) {
    case GafStatus::ok:
        return "ok";
    case GafStatus::too_large:
        return "GAF exceeds a loader limit";
    case GafStatus::short_header:
        return "GAF header or sequence table is truncated";
    case GafStatus::sequence_outside:
        return "GAF sequence record or frame list lies outside the file";
    case GafStatus::header_outside:
        return "GAF frame header lies outside the file";
    case GafStatus::children_outside:
        return "GAF child table lies outside the file";
    case GafStatus::shared_header:
        return "GAF frame header is referenced more than once";
    case GafStatus::nested_children:
        return "GAF child frame has children of its own";
    case GafStatus::pixels_outside:
        return "GAF raw pixels lie outside the file";
    case GafStatus::malformed_rows:
        return "GAF row-RLE stream is truncated or a row does not cover its width";
    }
    return "unknown GAF status";
}

namespace {

/// Relocates a GAF, placing the file's bytes in `sprites` once they have passed
/// every check.
///
/// @param file GAF file bytes
/// @param[out] sprites relocated records; reset first
/// @param keep puts the file's bytes into sprites.bytes
/// @return ok, or the first check that failed
template <class Keep>
GafStatus relocate(std::span<const uint8_t> file, GafSprites& sprites, Keep&& keep) {
    sprites = GafSprites{};
    std::vector<gaf::FrameSource> sources;
    const gaf::ParseResult parsed = gaf::parse(
        file, gaf::PixelData::checked, UINT16_MAX, gaf::Game::totala, sprite_levels, &sources
    );
    if (!parsed.ok())
        return status_of(*parsed.error);
    const gaf::Archive& archive = *parsed.archive;
    const RecordCounts counts = count_records(archive, sources);
    // The reader takes a raw frame of no pixels whatever its data offset.
    if (counts.furthest_raw_data > file.size())
        return GafStatus::pixels_outside;
    if (record_reached_twice(sources))
        return GafStatus::shared_header;

    sprites.version = archive.version;
    sprites.sequence_count = archive.raw_sequence_count;
    sprites.reserved_after_sequence_count = archive.reserved;
    keep(sprites.bytes);
    sprites.sequences.reserve(archive.sequences.size());
    sprites.slots.reserve(counts.slots);
    sprites.sprites.reserve(sources.size());
    sprites.children.reserve(counts.children);
    for (const gaf::Sequence& source : archive.sequences) {
        GafSequence& sequence = sprites.sequences.emplace_back();
        sequence.frame_count = static_cast<uint16_t>(source.frames.size());
        sequence.repeat_flags = source.repeat_flags;
        sequence.reserved_after_repeat_flags = source.reserved;
        std::copy(source.name.begin(), source.name.end(), sequence.name);
        const size_t first_slot = sprites.slots.size();
        for (const gaf::Frame& frame : source.frames) {
            const uint32_t duration = sources[sprites.sprites.size()].duration_word;
            sprites.slots.push_back({fill_sprite(frame, sources, sprites), duration});
        }
        if (!source.frames.empty())
            sequence.frames = &sprites.slots[first_slot];
    }
    return GafStatus::ok;
}

} // namespace

GafStatus relocate_gaf(std::span<const uint8_t> file, GafSprites& gaf) {
    return relocate(file, gaf, [&](std::vector<uint8_t>& bytes) {
        bytes.assign(file.begin(), file.end());
    });
}

GafStatus relocate_gaf(std::vector<uint8_t>&& file, GafSprites& gaf) {
    return relocate(file, gaf, [&](std::vector<uint8_t>& bytes) { bytes = std::move(file); });
}

Sprite* gaf_frame(const GafSequence* sequence, int32_t index) noexcept {
    if (index < 0 || sequence == nullptr || index >= sequence->frame_count) {
        return nullptr;
    }
    return sequence->frames[index].frame;
}

const GafSequence* find_gaf_sequence(const GafSprites& gaf, const char* name) noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    for (const GafSequence& sequence : gaf.sequences) {
        if (name_matches(sequence.name, name)) {
            return &sequence;
        }
    }
    return nullptr;
}

} // namespace oa::present
