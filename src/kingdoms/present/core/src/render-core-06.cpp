// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF frame playback. The file reader is oa/formats/gif.hpp.
#include "oa/kingdoms/present/core/render_core_06.hpp"

#include "oa/kingdoms/present/core/render_core_19.hpp"

#include "oa/formats/jpeg.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_06() noexcept {
    return {};
}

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

bool imagefile::release(ImageBuffers& buffers, KingdomsStringObject path) {
    constexpr uint8_t private_name = 255;
    if (path.characters) {
        auto bytes = buffers.bytes(path.characters);
        if (bytes.front() == 0 || bytes.front() == private_name)
            buffers.release(path.characters);
        else
            --bytes.front();
    }
    return false;
}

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

void Giffile::destroy(ImageBuffers& buffers, oa_ref32 gif_calls, oa_ref32 file_calls) {
    calls = gif_calls;
    clear(buffers);
    buffers.release(begin);
    begin = end = limit = 0;
    calls = file_calls;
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

void Giffile::clear(ImageBuffers& buffers) {
    index = 0;
    for (uint32_t i = 0; i < count(); ++i)
        buffers.release(frame(buffers, i).samples);
    end = begin;
}

bool Giffile::step_frame(const ImageBuffers& buffers, platform::ClockReading (*read_clock)()) {
    constexpr double milliseconds_per_second = 1000.0;
    constexpr uint32_t milliseconds_per_delay = 10;
    if (count() <= 1)
        return false;
    if (!read_clock) {
        std::fputs("GIF animation needs a clock\n", stderr);
        std::abort();
    }
    const double negative_time = platform::seconds(read_clock()) * -milliseconds_per_second;
    const auto elapsed = 0u - stamp - static_cast<uint32_t>(static_cast<int64_t>(negative_time));
    if (elapsed <= frame(buffers, index).delay * milliseconds_per_delay)
        return false;
    if (++index >= count())
        index = 0;
    const double now = platform::seconds(read_clock()) * milliseconds_per_second;
    stamp = static_cast<uint32_t>(static_cast<int64_t>(now));
    return true;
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
