// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/media/video/software_clip.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace oa::kingdoms::media::video {

namespace bink = formats::bink;

namespace {

SoftwareClips& owner(void* context) {
    return *static_cast<SoftwareClips*>(context);
}

SoftwareClip& clip_of(void* context, oa_ref32 handle) {
    return owner(context).clips[handle - 1];
}

} // namespace

oa_ref32 SoftwareClips::open(const char* path, MovieInfo& info) {
    const auto place = std::ranges::find(storage, &info, [](MovieStorage& s) { return &s.movie; });
    auto file = assets.read_if_present(path, LoosePolicy::prefer_loose);
    if (place == storage.end() || !file)
        return 0;
    const auto index = static_cast<std::size_t>(place - storage.begin());
    SoftwareClip& clip = clips[index];
    clip.bytes = std::move(file->bytes);
    const bool opened = bink::Reader::open(clip.bytes, clip.reader) == bink::Error::none;
    const auto& movie = clip.reader.movie();
    if (!opened || (needs_rate && (movie.fps_numerator == 0 || movie.fps_denominator == 0))) {
        clip = {};
        return 0;
    }
    info.width = movie.width;
    info.height = movie.height;
    info.count = movie.frame_count;
    place->pixel_slot = static_cast<oa_ref32>(index + 1);
    return place->pixel_slot;
}

void SoftwareClips::draw(const MovieStorage& clip, const MovieQuad& corners) const {
    // The film can start outside the screen. Clip both ends before taking a
    // row address, including for a negative origin.
    const auto x = static_cast<int64_t>(corners[0].x);
    const auto y = static_cast<int64_t>(corners[0].y);
    const auto left = std::max<int64_t>(x, 0);
    const auto top = std::max<int64_t>(y, 0);
    const auto right = std::min<int64_t>(x + clip.movie.width, target->width());
    const auto bottom = std::min<int64_t>(y + clip.movie.height, target->height());
    if (left >= right)
        return;
    for (auto row = top; row < bottom; ++row) {
        const auto* first = clip.pixels.data() + (row - y) * clip.movie.width + (left - x);
        std::copy_n(first, right - left, target->pixels() + row * target->stride() + left);
    }
}

ClipMovieHooks SoftwareClips::hooks() {
    ClipMovieHooks h;
    h.context = this;
    h.open = [](void* p, const char* path, uint32_t, MovieInfo& info) {
        return owner(p).open(path, info);
    };
    h.close = [](void* p, oa_ref32 clip) {
        clip_of(p, clip) = {};
        owner(p).storage[clip - 1].movie = {};
    };
    // The owner has already chosen the frame that is due.
    h.wait = [](void*, oa_ref32) -> int32_t { return 0; };
    h.decode = [](void* p, oa_ref32 clip, MovieInfo& info) {
        SoftwareClip& film = clip_of(p, clip);
        if (film.reader.decode(info.frame - 1, film.picture) != bink::Error::none)
            film.picture = {};
    };
    h.copy = [](void* p,
                oa_ref32 clip,
                std::span<uint16_t> pixels,
                uint32_t,
                uint32_t,
                uint32_t,
                uint32_t,
                uint32_t) {
        // Blue, green, red and a spare byte, with no gap between the rows.
        constexpr std::size_t channels = 4;
        const auto& picture = clip_of(p, clip).picture;
        if (picture.pixels.empty())
            return;
        const uint8_t* source = picture.pixels.data();
        for (uint16_t& pixel : pixels) {
            pixel = owner(p).pack(source[2], source[1], source[0]);
            source += channels;
        }
    };
    h.next = [](void*, oa_ref32, MovieInfo& info) { ++info.frame; };
    h.begin = [](void*) {};
    h.end = h.begin;
    h.state = [](void*, uint32_t) {};
    h.query = [](void*, uint32_t which) -> uint32_t {
        constexpr uint32_t width = 7;
        constexpr uint32_t height = 8;
        constexpr bink::Limits limits{};
        return which == width ? limits.max_width : which == height ? limits.max_height : 0;
    };
    h.create =
        [](void* p, uint32_t, uint32_t, uint32_t, std::span<const uint16_t> pixels, uint32_t) {
            const auto& all = owner(p).storage;
            const auto place = std::ranges::find(all, pixels.data(), [](const MovieStorage& s) {
                return s.pixels.data();
            });
            return static_cast<int32_t>(place - all.begin()) + 1;
        };
    h.upload = [](void*, int32_t) {};
    h.draw = [](void* p, int32_t surface, const MovieQuad& corners) {
        const auto clip = static_cast<oa_ref32>(surface);
        if (!clip_of(p, clip).picture.pixels.empty())
            owner(p).draw(owner(p).storage[clip - 1], corners);
    };
    h.release = [](void*, int32_t) {};
    return h;
}

} // namespace oa::kingdoms::media::video
