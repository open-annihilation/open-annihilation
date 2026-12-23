// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_movies.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/media/movie_surface.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <string>

namespace oa::kingdoms::ui::screens_movies {
namespace {
namespace video = oa::kingdoms::media::video;
namespace playback = oa::media::movie;
namespace bink = oa::formats::bink;
using present::surface::Frame;
using File = std::unique_ptr<ResourceFile, decltype(&AssetStore::close)>;

// Each screen owns one decoder and one software canvas.
constexpr oa_ref32 decoder_slot = 1;
constexpr oa_ref32 canvas_slot = 1;
constexpr int32_t pixel_bytes = sizeof(uint16_t);
constexpr int32_t max_stride = std::numeric_limits<int32_t>::max() / pixel_bytes;
constexpr uint32_t retry_ms = 1;

/// Names a missing window or audio service before stopping.
auto need(auto service, const char* name) {
    if (!service) {
        std::fprintf(stderr, "Missing movie service: %s\n", name);
        std::abort();
    }
    return service;
}

/// Reads an indexed packet without keeping the whole cinematic in memory.
bool read_packet(void* context, uint64_t offset, std::span<uint8_t> bytes) {
    auto* file = static_cast<ResourceFile*>(context);
    return AssetStore::seek(file, static_cast<uint32_t>(offset)) >= 0 &&
           AssetStore::read(file, bytes) == static_cast<int32_t>(bytes.size());
}

} // namespace

/// Joins the first-time movie in memory only when the complete file is absent.
bool video_play_metagame_movie(const AssetStore& assets, std::vector<uint8_t>& joined) {
    std::array<std::vector<uint8_t>, video::interface_movie_pieces> storage;
    std::array<std::span<const uint8_t>, video::interface_movie_pieces> parts;
    constexpr auto stem = first_time_movie.substr(0, first_time_movie.rfind('.'));
    // Bound the complete in-memory movie by the reader's packet budget.
    constexpr bink::Limits limits{};
    size_t remaining = static_cast<size_t>(limits.max_frame_bytes) * limits.max_frames;
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto path = std::string(stem) + std::to_string(i + 1) + ".bik";
        File piece(assets.open(path, LoosePolicy::prefer_loose), AssetStore::close);
        if (!piece || AssetStore::length(piece.get()) > remaining)
            return false;
        storage[i].resize(AssetStore::length(piece.get()));
        remaining -= storage[i].size();
        constexpr size_t block = 1024;
        auto rest = std::span(storage[i]);
        while (!rest.empty()) {
            const auto batch = rest.first(std::min(rest.size(), block));
            const auto count = AssetStore::read(piece.get(), batch);
            if (count <= 0)
                return false;
            rest = rest.subspan(static_cast<size_t>(count));
        }
        parts[i] = storage[i];
    }
    return bink::join(parts, joined) == bink::Error::none;
}

namespace {
/// Copies a centred BGR picture into the locked software frame. Open has
/// already checked that the entire picture fits between the canvas edges.
void video_blit_bink_frame(
    uint8_t* pixels, int32_t pitch, const bink::Frame& picture, int32_t left, int32_t top
) {
    constexpr size_t channels = 4;
    auto* row = pixels + static_cast<size_t>(top) * pitch;
    for (uint32_t y = 0; y < picture.height; ++y, row += pitch) {
        const auto* source = picture.pixels.data() + y * picture.stride;
        auto* target = reinterpret_cast<uint16_t*>(row) + left;
        for (uint32_t x = 0; x < picture.width; ++x, source += channels)
            target[x] = present::palette::pack_sample(source[2], source[1], source[0]);
    }
}

struct LockedFrame {
    uint8_t* pixels{};
    int32_t pitch{};
};

/// Binds the shared movie loop to one open Bink stream and a locked software frame.
struct Cinema {
    MovieScreens& owner;
    std::string_view path;
    bink::Reader& reader;
    bink::Frame picture{};
    playback::MoviePlayback loop{};
    int32_t number{1};
    bool failed{};

    /// Leaves the display's palette alone for direct colour.
    void apply_palette(playback::MoviePlayback&, const uint8_t*) {}

    /// Keeps the canvas locked between frames.
    void activate(LockedFrame&) {}

    /// Publishes only complete pictures.
    void present(LockedFrame&) {
        if (!failed)
            need(owner.hooks.present, "present")(owner.hooks.context, path, owner.canvas, picture);
    }

    /// Blanks the canvas and shows it.
    static void clear(void* context) {
        auto& show = *static_cast<Cinema*>(context);
        auto& canvas = show.owner.canvas;
        std::fill_n(canvas.pixels(), canvas.pixel_count(), 0);
        need(show.owner.hooks.clear, "clear")(show.owner.hooks.context, canvas);
    }

    /// Tells a character from a system key and leaves quit with the window.
    /// Only the character clears the screen.
    static playback::MovieEvent poll(void* context) {
        auto& show = *static_cast<Cinema*>(context);
        const auto& hooks = show.owner.hooks;
        using Input = playback::MovieEvent;
        switch (need(hooks.poll, "poll")(hooks.context)) {
        case Event::idle:
            return Input::none;
        case Event::character:
            return Input::key_char;
        case Event::system_key:
            return Input::system_key;
        case Event::quit:
            return Input::quit_key;
        default:
            need(hooks.dispatch, "dispatch")(hooks.context);
            return Input::other;
        }
    }

    /// Waits on the movie clock, starting at frame zero.
    static int32_t wait(void* context) {
        auto& show = *static_cast<Cinema*>(context);
        const auto& hooks = show.owner.hooks;
        return need(hooks.early, "early")(
            hooks.context, static_cast<uint32_t>(show.number - 1), show.reader.movie()
        );
    }

    /// Decodes a picture before the shared loop advances its frame number.
    static void decode(void* context, uint8_t* pixels, int32_t pitch, int32_t x, int32_t y) {
        auto& show = *static_cast<Cinema*>(context);
        if (show.reader.decode(static_cast<uint32_t>(show.number - 1), show.picture) !=
            bink::Error::none) {
            show.failed = true;
            show.loop.stopped = 1;
            return;
        }
        video_blit_bink_frame(pixels, pitch, show.picture, x, y);
    }

    /// Stops before decoding the last frame, including on one-frame movies.
    /// A pass that only waited still counts as a chance to draw.
    int32_t run() {
        auto& canvas = owner.canvas;
        LockedFrame frame{reinterpret_cast<uint8_t*>(canvas.pixels()), owner.player.lock_arg};
        auto& decoder = loop.decoder;
        decoder.user = this;
        decoder.wait = wait;
        decoder.decode_frame = decode;
        decoder.next_frame = [](void* p) { ++static_cast<Cinema*>(p)->number; };
        decoder.frame_index = [](void* p) { return static_cast<Cinema*>(p)->number; };
        decoder.frame_count = [](void* p) {
            return static_cast<int32_t>(static_cast<Cinema*>(p)->reader.movie().frame_count);
        };
        decoder.width = [](void* p) {
            return static_cast<int32_t>(static_cast<Cinema*>(p)->reader.movie().width);
        };
        decoder.height = [](void* p) {
            return static_cast<int32_t>(static_cast<Cinema*>(p)->reader.movie().height);
        };
        playback::MovieInput input{this, poll};
        playback::MoviePolicy policy;
        policy.end = playback::PlaybackEnd::until_number_reaches_count;
        policy.canvas_width = canvas.width();
        policy.canvas_height = canvas.height();
        constexpr playback::StopKey keys[] = {
            {.event = playback::MovieEvent::key_char,
             .result = OA_KINGDOMS_MOVIE_INTERRUPTED,
             .returns_now = true,
             .clears_screen = true},
            {.event = playback::MovieEvent::system_key,
             .result = OA_KINGDOMS_MOVIE_INTERRUPTED,
             .returns_now = true},
            {.event = playback::MovieEvent::quit_key,
             .result = OA_KINGDOMS_MOVIE_PLAYED,
             .returns_now = true}
        };
        std::ranges::copy(keys, policy.stop_keys);
        policy.stop_key_count = std::size(keys);
        policy.when_not_due_user = &owner.hooks;
        policy.when_not_due = [](void* context) {
            const auto& hooks = *static_cast<MovieHooks*>(context);
            need(hooks.sleep, "sleep")(hooks.context, retry_ms);
        };
        policy.end_result = OA_KINGDOMS_MOVIE_PLAYED;
        policy.clear_screen_user = this;
        policy.clear_screen = clear;
        std::fill_n(canvas.pixels(), canvas.pixel_count(), 0);
        owner.player.result = playback::play_movie(loop, input, frame, *this, policy);
        return failed ? 0 : owner.player.result;
    }
};
} // namespace

int32_t MovieScreens::video_play_bink(std::string_view path) {
    player.spare = 0;
    player.result = OA_KINGDOMS_MOVIE_PLAYED;
    player.bink = 0;
    File file(assets.open(path, LoosePolicy::prefer_loose), AssetStore::close);
    std::vector<uint8_t> joined;
    bink::Reader reader;
    if (file) {
        if (bink::Reader::open(read_packet, file.get(), AssetStore::length(file.get()), reader) !=
            bink::Error::none)
            return 0;
    } else if (
        path != first_time_movie || !video_play_metagame_movie(assets, joined) ||
        bink::Reader::open(joined, reader) != bink::Error::none
    ) {
        return 0;
    }
    const auto& info = reader.movie();
    if (canvas.width() < static_cast<int32_t>(info.width) ||
        canvas.height() < static_cast<int32_t>(info.height) || canvas.stride() < canvas.width() ||
        canvas.stride() > max_stride || !info.fps_numerator || !info.fps_denominator)
        return 0;

    player.bink = decoder_slot;
    auto playing = need(hooks.playing, "playing");
    playing(hooks.context, true);
    player.locked = canvas_slot;
    player.lock_arg = canvas.stride() * pixel_bytes;
    Cinema show{*this, path, reader};
    const int32_t result = show.run();
    reader = {};
    file.reset();
    player.bink = 0;
    player.locked = 0;
    playing(hooks.context, false);
    while (need(hooks.peek, "peek")(hooks.context))
        need(hooks.pop, "pop")(hooks.context);
    return result;
}

void MovieScreens::video_play_menu_movie() {
    auto pause = need(hooks.pause, "pause");
    pause(hooks.context, true);
    (void)video_play_bink(video::credits_movie);
    pause(hooks.context, false);
}

void MovieScreens::video_play_end_movie(KingdomsWindow& panel) {
    if (video_play_bink(video::victory_movie) != OA_KINGDOMS_MOVIE_INTERRUPTED) {
        (void)video_play_bink(video::credits_movie);
        (void)video_play_bink(video::post_credits_movie);
    }
    need(hooks.open_menu, "open menu")(hooks.context, "MainMenu1.gui");
    panel.close = 1;
}

void LoadMovie::gui_bink_goto_frame(const KingdomsMoviePlayer& player, uint32_t frame) {
    if (player.bink != 0)
        storage.movie.frame = frame;
}

namespace {
/// A clip's CPU pixels are its surface. No device lock or upload is needed.
video::ClipMovieHooks software_clip(LoadMovie& clip) {
    video::ClipMovieHooks h;
    h.context = &clip;
    h.open = [](void* p, const char* path, uint32_t, video::MovieInfo& info) -> oa_ref32 {
        auto& self = *static_cast<LoadMovie*>(p);
        auto file = self.assets.read_if_present(path, LoosePolicy::prefer_loose);
        if (!file)
            return 0;
        self.bytes = std::move(file->bytes);
        if (bink::Reader::open(self.bytes, self.reader) != bink::Error::none) {
            self.bytes = {};
            return 0;
        }
        info.width = self.reader.movie().width;
        info.height = self.reader.movie().height;
        info.count = self.reader.movie().frame_count;
        return decoder_slot;
    };
    h.close = [](void* p, oa_ref32) {
        auto& self = *static_cast<LoadMovie*>(p);
        self.reader = {};
        self.picture = {};
        self.bytes = std::vector<uint8_t>{};
        self.storage.movie = {};
    };
    h.begin = [](void*) {};
    h.end = [](void*) {};
    h.state = [](void*, uint32_t) {};
    h.query = [](void*, uint32_t which) -> uint32_t {
        constexpr uint32_t width = 7;
        constexpr uint32_t height = 8;
        constexpr bink::Limits limits{};
        return which == width ? limits.max_width : which == height ? limits.max_height : 0;
    };
    h.create = [](void*, uint32_t, uint32_t, uint32_t, std::span<const uint16_t>, uint32_t) {
        return static_cast<int32_t>(canvas_slot);
    };
    h.release = [](void*, int32_t) {};
    h.wait = [](void*, oa_ref32) { return 0; };
    h.decode = [](void* p, oa_ref32, video::MovieInfo& info) {
        auto& self = *static_cast<LoadMovie*>(p);
        if (self.reader.decode(info.frame - 1, self.picture) != bink::Error::none)
            self.picture = {};
    };
    h.copy = [](void* p,
                oa_ref32,
                std::span<uint16_t> pixels,
                uint32_t pitch,
                uint32_t,
                uint32_t,
                uint32_t,
                uint32_t) {
        const auto& picture = static_cast<LoadMovie*>(p)->picture;
        if (!picture.pixels.empty())
            video_blit_bink_frame(
                reinterpret_cast<uint8_t*>(pixels.data()),
                static_cast<int32_t>(pitch),
                picture,
                0,
                0
            );
    };
    h.upload = [](void*, int32_t) {};
    h.draw = [](void* p, int32_t, const video::MovieQuad& quad) {
        auto& self = *static_cast<LoadMovie*>(p);
        auto& canvas = self.canvas;
        const auto& pic = self.picture;
        if (pic.pixels.empty())
            return;
        // The control can start outside the display. Clip both ends before
        // taking a row address, including for a negative control origin.
        const auto x = static_cast<int64_t>(quad[0].x);
        const auto y = static_cast<int64_t>(quad[0].y);
        const auto left = std::max<int64_t>(x, 0);
        const auto top = std::max<int64_t>(y, 0);
        const auto right = std::min<int64_t>(x + pic.width, canvas.width());
        const auto bottom = std::min<int64_t>(y + pic.height, canvas.height());
        if (left >= right)
            return;
        for (auto row = top; row < bottom; ++row) {
            const auto offset = (row - y) * pic.width + (left - x);
            const auto* first = self.storage.pixels.data() + offset;
            std::copy_n(first, right - left, canvas.pixels() + row * canvas.stride() + left);
        }
    };
    h.next = [](void*, oa_ref32, video::MovieInfo& info) { info.frame = info.frame + 1; };
    return h;
}
} // namespace

frontend::DialogHooks LoadMovie::services() {
    frontend::DialogHooks h;
    h.context = this;
    h.reset_movie = [](void*, KingdomsMoviePlayer* player) { *player = {}; };
    h.open_movie = [](
                       void* p, KingdomsMoviePlayer* player, const char* path, int32_t x, int32_t y
                   ) {
        auto& self = *static_cast<LoadMovie*>(p);
        self.storage.pixel_slot = canvas_slot;
        return video::video_open_bink_clip(*player, path, x, y, self.storage, software_clip(self));
    };
    h.movie_length = [](void* p, KingdomsMoviePlayer* player) {
        return static_cast<int32_t>(
            video::video_bink_frame_count(*player, static_cast<LoadMovie*>(p)->storage.movie)
        );
    };
    h.step_movie = [](void* p, KingdomsMoviePlayer* player) {
        auto& self = *static_cast<LoadMovie*>(p);
        video::video_present_bink_frame(
            *player, self.storage, self.reuse_picture, software_clip(self)
        );
    };
    h.show_frame = [](void* p, KingdomsMoviePlayer* player, int32_t frame) {
        static_cast<LoadMovie*>(p)->gui_bink_goto_frame(*player, static_cast<uint32_t>(frame));
    };
    h.close_movie = [](void* p, KingdomsMoviePlayer* player) {
        auto& self = *static_cast<LoadMovie*>(p);
        video::video_close_bink_clip(*player, self.storage, software_clip(self));
    };
    return h;
}

} // namespace oa::kingdoms::ui::screens_movies
