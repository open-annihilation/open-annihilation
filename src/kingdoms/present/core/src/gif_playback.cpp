// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF frame playback. The file reader is oa/formats/gif.hpp.
#include "oa/kingdoms/present/core/gif_playback.hpp"

#include "oa/kingdoms/present/core/picture_files.hpp"

#include "oa/formats/jpeg.hpp"

#include <cstddef>

namespace oa::kingdoms::present::core {

namespace {
/// Gives the GIF reader the picture store as its block store.
formats::gif::Blocks gif_blocks(ImageBuffers& buffers) noexcept {
    return {
        &buffers,
        [](void* user, std::size_t size) {
            return static_cast<ImageBuffers*>(user)->allocate(size);
        },
        [](void* user, oa_ref32 block) { static_cast<ImageBuffers*>(user)->release(block); },
        [](void* user, oa_ref32 block) { return static_cast<ImageBuffers*>(user)->bytes(block); }
    };
}
} // namespace

Giffile* imagefile::construct(Giffile& file, oa_ref32 gif_calls) noexcept {
    file.index = 0;
    file.allocator = 0;
    file.begin = file.end = file.limit = 0;
    GifLzw& state = file.decoder;
    state.block_end = 0;
    state.first_call = 1;
    state.width = state.minimum = state.next_code = state.limit = 0;
    state.first = state.old = state.clear = state.end = 0;
    state.cursor = state.held = 0;
    state.ended = state.size = 0;
    file.stamp = 0;
    file.calls = gif_calls;
    return &file;
}

uint32_t Giffile::count() const noexcept {
    return formats::gif::frame_count({begin, end, limit});
}

GifFrame Giffile::frame(const ImageBuffers& buffers, uint32_t position) const {
    // The reader only resolves references here; it allocates and releases nothing.
    return formats::gif::frame_at(
        gif_blocks(const_cast<ImageBuffers&>(buffers)), {begin, end, limit}, position
    );
}

bool render_read_gif(Giffile& file, ImageBuffers& buffers, std::istream& input) {
    formats::gif::Frames frames{file.begin, file.end, file.limit};
    const bool read = formats::gif::read_gif(
        file.decoder,
        frames,
        gif_blocks(buffers),
        input,
        &picture_sample,
        formats::jpeg::max_pixel_bytes
    );
    file.begin = frames.begin;
    file.end = frames.end;
    file.limit = frames.limit;
    return read;
}

} // namespace oa::kingdoms::present::core
