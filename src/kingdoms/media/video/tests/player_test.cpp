// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movie lifetime, menu pictures, campaign paths and the shared movie rules.
#include "oa/kingdoms/media/video.hpp"

#include "oa/formats/bink.hpp"
#include "oa/media/movie_surface.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::media::video;
namespace playback = oa::media::movie;

// The four edges, texture limits and checksum of the pixels handed to the display.
struct Picture {
    float left{}, top{}, right{}, bottom{}, u{}, v{};
    uint32_t checksum{};
};

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/media/video/tests/cases/player_test.txt"
};

enum FrameCountBuffer : int8_t { frame_count_player, frame_count_clip };

struct FrameCountCase {
    oa::test::Ref self{};
    oa::test::Ref player_movie{};
    oa::test::Ref player_pixels{};
    int32_t player_surface{};
    uint32_t player_left{};
    int32_t player_top{};
    int32_t player_spare{};
    int32_t player_status{};
    uint32_t clip_width{};
    uint32_t clip_height{};
    uint32_t clip_count{};
    uint32_t clip_frame{};
    uint32_t result{};
};

inline const auto& frame_count_cases = reference_file.cases<FrameCountCase, 3>("frame_count");

enum OpenClipBuffer : int8_t {
    open_clip_player,
    open_clip_clip,
    open_clip_filename,
    open_clip_backend,
    open_clip_methods
};

struct OpenClipCase {
    oa::test::Ref self{};
    oa::test::Ref path{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref player_movie{};
    oa::test::Ref player_pixels{};
    int32_t player_surface{};
    uint32_t player_left{};
    int32_t player_top{};
    int32_t player_spare{};
    int32_t player_status{};
    uint32_t clip_width{};
    uint32_t clip_height{};
    uint32_t clip_count{};
    uint32_t clip_frame{};
    uint32_t decode_fn{};
    int32_t result{};
    /// Index into open_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_clip_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenClipCalled : uint8_t {
    open_clip_calls_open,
    open_clip_calls_allocate,
    open_clip_calls_holder,
    open_clip_calls_begin,
    open_clip_calls_end,
    open_clip_calls_query,
    open_clip_calls_create,
    open_clip_calls_decode
};

inline const auto& open_clip_cases = reference_file.cases<OpenClipCase, 7>("open_clip");
inline const auto& open_clip_changes = reference_file.changes<117>("open_clip");
inline const auto& open_clip_calls = reference_file.calls<OpenClipCalled, 6, 63>("open_clip");

enum CloseClipBuffer : int8_t { close_clip_player, close_clip_backend, close_clip_methods };

struct CloseClipCase {
    oa::test::Ref self{};
    oa::test::Ref player_movie{};
    oa::test::Ref player_pixels{};
    int32_t player_surface{};
    uint32_t player_left{};
    int32_t player_top{};
    int32_t player_spare{};
    int32_t player_status{};
    uint32_t close_fn{};
    /// Index into close_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_clip_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseClipCalled : uint8_t {
    close_clip_calls_holder,
    close_clip_calls_begin,
    close_clip_calls_end,
    close_clip_calls_release,
    close_clip_calls_close,
    close_clip_calls_free
};

inline const auto& close_clip_cases = reference_file.cases<CloseClipCase, 6>("close_clip");
inline const auto& close_clip_changes = reference_file.changes<13>("close_clip");
inline const auto& close_clip_calls = reference_file.calls<CloseClipCalled, 2, 26>("close_clip");

enum PresentBuffer : int8_t {
    present_player,
    present_clip,
    present_picture,
    present_backend,
    present_methods
};

struct PresentCase {
    oa::test::Ref self{};
    oa::test::Ref player_movie{};
    oa::test::Ref player_pixels{};
    int32_t player_surface{};
    uint32_t player_left{};
    int32_t player_top{};
    int32_t player_spare{};
    int32_t player_status{};
    uint32_t clip_width{};
    uint32_t clip_height{};
    uint32_t clip_count{};
    uint32_t clip_frame{};
    uint8_t cache{};
    uint32_t decode_fn{};
    uint32_t copy_fn{};
    uint32_t next_fn{};
    uint32_t wait_fn{};
    /// Index into present_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into present_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PresentCalled : uint8_t {
    present_calls_holder,
    present_calls_begin,
    present_calls_end,
    present_calls_draw,
    present_calls_state,
    present_calls_create,
    present_calls_upload,
    present_calls_release,
    present_calls_decode,
    present_calls_copy,
    present_calls_next,
    present_calls_wait
};

inline const auto& present_cases = reference_file.cases<PresentCase, 6>("present");
inline const auto& present_changes = reference_file.changes<13>("present");
inline const auto& present_calls = reference_file.calls<PresentCalled, 7, 74>("present");

// The last two rows are clips with no surface. The recorded program cut each
// into 128 by 128 tiles itself, and these are the one tile each needed: the
// same rectangle as the whole picture, with the tile's share of the texture.
constexpr Picture present_pictures[] = {
    {13.0f, 7.0f, 18.0f, 10.0f, 1.0f, 1.0f, 0u},
    {-13.0f, -7.0f, 4294967296.0f, 4294967296.0f, 1.0f, 1.0f, 0u},
    {13.0f, 7.0f, 18.0f, 10.0f, 1.0f, 1.0f, 0u},
    {3.0f, 4.0f, 8.0f, 7.0f, 0.0390625f, 0.0234375f, 0u},
    {0.0f, 0.0f, 5.0f, 3.0f, 0.0390625f, 0.0234375f, 0u},
};

enum PhaseBuffer : int8_t { phase_match, phase_mission };

struct PhaseCase {
    int32_t phase{};
    oa::test::Ref match_mission{};
    uint32_t match_audio{};
    uint32_t match_player{};
    int32_t match_phase{};
    uint8_t mission_side{};
    oa::test::Ref game{};
    /// Index into phase_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into phase_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PhaseCalled : uint8_t {
    phase_calls_mode,
    phase_calls_pause,
    phase_calls_play,
    phase_calls_slot
};

using PhaseCall = oa::test::Call<PhaseCalled, 2>;

inline const auto& phase_cases = reference_file.cases<PhaseCase, 10>("phase");
inline const auto& phase_changes = reference_file.changes<9>("phase");
inline const auto& phase_calls = reference_file.calls<PhaseCalled, 2, 25>("phase");

enum BlitBuffer : int8_t { blit_player, blit_clip, blit_match, blit_backend, blit_methods };

struct BlitCase {
    oa::test::Ref self{};
    oa::test::Ref player_movie{};
    oa::test::Ref player_pixels{};
    int32_t player_surface{};
    uint32_t player_left{};
    int32_t player_top{};
    int32_t player_spare{};
    int32_t player_status{};
    uint32_t clip_width{};
    uint32_t clip_height{};
    uint32_t clip_count{};
    uint32_t clip_frame{};
    uint32_t match_width{};
    uint32_t match_height{};
    oa::test::Ref game{};
    uint32_t decode_fn{};
    uint32_t copy_fn{};
    uint32_t next_fn{};
    /// Index into blit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BlitCalled : uint8_t {
    blit_calls_holder,
    blit_calls_begin,
    blit_calls_end,
    blit_calls_start,
    blit_calls_finish,
    blit_calls_enter,
    blit_calls_leave,
    blit_calls_state,
    blit_calls_decode,
    blit_calls_copy,
    blit_calls_next
};

inline const auto& blit_cases = reference_file.cases<BlitCase, 2>("blit");
inline const auto& blit_changes = reference_file.changes<1>("blit");
inline const auto& blit_calls = reference_file.calls<BlitCalled, 7, 25>("blit");

enum PlaybackBuffer : int8_t {
    playback_player,
    playback_clip,
    playback_match,
    playback_pixels,
    playback_backend,
    playback_methods
};

struct PlaybackCase {
    oa::test::Ref self{};
    uint32_t path{};
    oa::test::Ref player_movie{};
    oa::test::Ref player_pixels{};
    int32_t player_surface{};
    uint32_t player_left{};
    int32_t player_top{};
    int32_t player_spare{};
    int32_t player_status{};
    uint32_t clip_width{};
    uint32_t clip_height{};
    uint32_t clip_count{};
    uint32_t clip_frame{};
    uint32_t match_width{};
    uint32_t match_height{};
    oa::test::Ref game{};
    uint32_t close_fn{};
    uint32_t poll_fn{};
    uint32_t wait_fn{};
    int32_t result{};
    /// Index into playback_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into playback_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlaybackCalled : uint8_t {
    playback_calls_open,
    playback_calls_playing,
    playback_calls_peek,
    playback_calls_blit,
    playback_calls_holder,
    playback_calls_begin,
    playback_calls_end,
    playback_calls_lock,
    playback_calls_active,
    playback_calls_resume,
    playback_calls_suspend,
    playback_calls_start,
    playback_calls_finish,
    playback_calls_enter,
    playback_calls_leave,
    playback_calls_clear,
    playback_calls_query,
    playback_calls_close,
    playback_calls_poll,
    playback_calls_wait
};

inline const auto& playback_cases = reference_file.cases<PlaybackCase, 5>("playback");
inline const auto& playback_changes = reference_file.changes<57>("playback");
inline const auto& playback_calls = reference_file.calls<PlaybackCalled, 5, 79>("playback");

struct JoinPiecesCase {
    /// Index into join_pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum JoinPiecesCalled : uint8_t {
    join_pieces_calls_open,
    join_pieces_calls_close,
    join_pieces_calls_read,
    join_pieces_calls_write
};

inline const auto& join_pieces_cases = reference_file.cases<JoinPiecesCase, 1>("join_pieces");
inline const auto& join_pieces_calls = reference_file.calls<JoinPiecesCalled, 4, 33>("join_pieces");

/// Applies just the recorded differences, leaving the rest of the record intact.
template <class Record, class Case, class Change>
Record changed(Record value, const Case& c, const Change* changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span(&value, 1));
    for (const auto& delta : std::span(changes + c.first_change, c.change_count)) {
        if (delta.buffer == buffer) {
            OA_CHECK(delta.offset < bytes.size());
            if (delta.offset < bytes.size())
                bytes[delta.offset] = static_cast<std::byte>(delta.value);
        }
    }
    return value;
}

/// Compares the entire packed record, including any fields left alone.
template <class T>
void same(const T& a, const T& b) {
    OA_CHECK(std::memcmp(&a, &b, sizeof(T)) == 0);
}

/// Maps a buffer in the case to a slot. The first two are the player and
/// movie, whose references can themselves occur in the changed bytes.
uint32_t slot(int buffer) {
    return 939528192u + static_cast<uint32_t>(buffer) * 256u;
}

constexpr uint32_t temporary = 3108684u; // a word on the recorded caller's stack

uint32_t word(auto ref) {
    if (ref.buffer == -2)
        return temporary;
    return (ref.buffer < 0 ? 0 : slot(ref.buffer)) + static_cast<uint32_t>(ref.offset);
}

KingdomsMoviePlayer player_for(const auto& c) {
    return {
        word(c.player_movie),
        word(c.player_pixels),
        c.player_surface,
        c.player_left,
        c.player_top,
        c.player_spare,
        c.player_status
    };
}

MovieInfo info_for(const auto& c) {
    return {c.clip_width, c.clip_height, {}, c.clip_count, c.clip_frame};
}

/// Checks each service request as it happens, supplying only that call's recorded answer.
struct Request {
    std::string_view name{};
    std::vector<uint32_t> args{};
    uint32_t answer{};
};

struct Services {
    std::vector<Request> requests{};
    size_t cursor{};
    KingdomsMoviePlayer player{};
    MovieStorage storage{};
    std::span<const uint16_t> texture{};
    std::vector<uint16_t> uploaded{};
    std::span<const Picture> pictures{};
    std::string path{};
    uint32_t backend{};
    int32_t handle{};
    uint32_t frame_at_decode{};
    uint32_t depth{};

    template <class Case, class Call>
    Services(const Case& c, const Call* calls, std::initializer_list<std::string_view> names)
        : player(player_for(c)) {
        for (const auto& call : std::span(calls + c.first_call, c.call_count)) {
            Request r{names.begin()[call.called], {}, word(call.result)};
            for (const auto& a : std::span(call.arguments, call.argument_count))
                r.args.push_back(word(a));
            requests.push_back(r);
        }
    }

    uint32_t take(std::string_view name, std::initializer_list<uint32_t> args = {}) {
        OA_CHECK(cursor < requests.size());
        if (cursor >= requests.size())
            std::exit(oa::test::check_exit_status());
        const auto& r = requests[cursor++];
        OA_CHECK(r.name == name);
        OA_CHECK(std::ranges::equal(r.args, args));
        return r.answer;
    }

    void finish() const {
        OA_CHECK(cursor == requests.size());
        OA_CHECK(depth == 0);
    }

    static Services& get(void* p) { return *static_cast<Services*>(p); }

    /// Passes over recorded requests by name alone.
    void pass(std::initializer_list<std::string_view> names) {
        for (const auto name : names) {
            OA_CHECK(cursor < requests.size() && requests[cursor].name == name);
            if (cursor < requests.size())
                ++cursor;
        }
    }

    void picture(int32_t surface, const MovieQuad& q) {
        // A clip with no surface is drawn whole from its pixels. The recorded
        // program made, filled, drew and released a tile at this point, which
        // is the display's work here.
        const bool whole = surface == 0;
        OA_CHECK(whole == (player.surface == 0));
        if (whole) {
            pass({"holder", "begin", "create", "upload", "draw", "release", "holder", "end"});
            OA_CHECK(uploaded.empty());
        } else {
            take("draw", {backend, static_cast<uint32_t>(surface), temporary});
        }
        OA_CHECK(!pictures.empty());
        if (pictures.empty())
            return;
        const auto& p = pictures.front();
        pictures = pictures.subspan(1);
        OA_CHECK(q.size() == 4);
        const float u = whole ? 1.0f : p.u;
        const float v = whole ? 1.0f : p.v;
        const MovieQuad expected{{
            {p.left, p.top, 0, 1, 4294967295u, 0, 0, 0},
            {p.right, p.top, 0, 1, 4294967295u, 0, u, 0},
            {p.right, p.bottom, 0, 1, 4294967295u, 0, u, v},
            {p.left, p.bottom, 0, 1, 4294967295u, 0, 0, v},
        }};
        same(q, expected);
        if (p.checksum != 0) {
            uint32_t checksum = 0;
            for (uint16_t pixel : uploaded)
                checksum = 31u * checksum + pixel;
            OA_CHECK(checksum == p.checksum);
        } else if (player.surface != 0) {
            OA_CHECK(uploaded.size() == 15);
            for (uint16_t pixel : uploaded)
                OA_CHECK(pixel == 0x5252);
        }
    }

    ClipMovieHooks hooks() {
        ClipMovieHooks h{};
        h.context = this;
        h.select_sound = [](void* p, uintptr_t opener, uint32_t driver) {
            auto& s = get(p);
            OA_CHECK(
                s.player.bink == 0 && s.player.pixels == 0 && s.player.surface == 0 &&
                s.player.spare == -1
            );
            s.take("select", {static_cast<uint32_t>(opener), driver});
        };
        h.open = [](void* p, const char* name, uint32_t flags, MovieInfo& movie) {
            auto& s = get(p);
            s.path = name;
            OA_CHECK(&movie == &s.storage.movie);
            OA_CHECK(
                s.player.spare == -1 && s.player.locked == 4294967277u && s.player.lock_arg == 43
            );
            return s.take("open", {slot(open_clip_filename), flags});
        };
        h.close = [](void* p, oa_ref32 movie) { get(p).take("close", {movie}); };
        h.begin = [](void* p) {
            auto& s = get(p);
            if (s.cursor < s.requests.size() && s.requests[s.cursor].name == "allocate") {
                const uint32_t bytes =
                    static_cast<uint32_t>(s.storage.pixels.size() * sizeof(uint16_t));
                OA_CHECK(s.take("allocate", {bytes}) == s.player.pixels);
            }
            const auto holder = s.take("holder");
            s.backend = s.take("begin", {holder});
            ++s.depth;
        };
        h.end = [](void* p) {
            auto& s = get(p);
            auto holder = s.take("holder");
            s.take("end", {holder});
            --s.depth;
        };
        h.query = [](void* p, uint32_t key) {
            auto& s = get(p);
            return s.take("query", {s.backend, key});
        };
        h.create = [](void* p,
                      uint32_t kind,
                      uint32_t w,
                      uint32_t height,
                      std::span<const uint16_t> pixels,
                      uint32_t flags) {
            auto& s = get(p);
            OA_CHECK(pixels.size() == w * height);
            s.texture = pixels;
            auto id = pixels.data() == s.storage.pixels.data() ? s.player.pixels : temporary;
            s.handle =
                static_cast<int32_t>(s.take("create", {s.backend, kind, w, height, id, flags}));
            return s.handle;
        };
        h.release = [](void* p, int32_t surface) {
            auto& s = get(p);
            OA_CHECK(surface == s.handle);
            if (s.player.surface != 0) {
                OA_CHECK(s.player.bink == 0);
                OA_CHECK((s.player.pixels != 0) == !s.storage.pixels.empty());
            }
            s.take(
                "release",
                {s.backend,
                 s.player.surface != 0
                     ? slot(close_clip_player) +
                           static_cast<uint32_t>(offsetof(KingdomsMoviePlayer, surface))
                     : temporary}
            );
            s.texture = {};
        };
        h.decode = [](void* p, oa_ref32 movie, MovieInfo& info) {
            auto& s = get(p);
            s.frame_at_decode = info.frame;
            s.take("decode", {movie});
        };
        h.wait = [](void* p, oa_ref32 movie) {
            return static_cast<int32_t>(get(p).take("wait", {movie}));
        };
        h.state = [](void* p, uint32_t state) {
            auto& s = get(p);
            s.take("state", {s.backend, state});
        };
        h.copy = [](void* p,
                    oa_ref32 movie,
                    std::span<uint16_t> pixels,
                    uint32_t pitch,
                    uint32_t height,
                    uint32_t x,
                    uint32_t y,
                    uint32_t format) {
            auto& s = get(p);
            OA_CHECK(pixels.data() == s.storage.pixels.data() && pixels.size() == 15);
            s.take("copy", {movie, s.player.pixels, pitch, height, x, y, format});
        };
        h.upload = [](void* p, int32_t surface) {
            auto& s = get(p);
            s.take("upload", {s.backend, static_cast<uint32_t>(surface)});
            s.uploaded.assign(s.texture.begin(), s.texture.end());
        };
        h.draw = [](void* p, int32_t surface, const MovieQuad& q) { get(p).picture(surface, q); };
        h.next = [](void* p, oa_ref32 movie, MovieInfo& info) {
            auto& s = get(p);
            s.take("next", {movie});
            OA_CHECK(s.depth == 1);
            ++info.frame;
        };
        return h;
    }
};

void lifetime() {
    for (const auto& c : frame_count_cases) {
        const auto player = player_for(c);
        OA_CHECK(video_bink_frame_count(player, info_for(c)) == c.result);
        MenuClipButton button{};
        button.clips[7].bink = player.bink;
        OA_CHECK(video_bink_frame_count(button.clips[7], info_for(c)) == c.result);
    }
    for (const auto& c : close_clip_cases) {
        Services s(c, close_clip_calls, {"holder", "begin", "end", "release", "close", "free"});
        s.handle = s.player.surface;
        const auto ref = s.player.pixels;
        if (ref)
            s.storage.pixels.resize(15);
        video_close_bink_clip(s.player, s.storage, s.hooks());
        if (ref && s.storage.pixels.capacity() == 0)
            s.take("free", {ref});
        OA_CHECK(s.storage.pixels.capacity() == 0);
        same(s.player, changed(player_for(c), c, close_clip_changes, close_clip_player));
        s.finish();
    }
}

void opening() {
    for (const auto& c : open_clip_cases) {
        Services s(
            c,
            open_clip_calls,
            {"open", "allocate", "holder", "begin", "end", "query", "create", "decode"}
        );
        s.storage.movie = info_for(c);
        s.storage.pixel_slot = 77;
        const auto result =
            video_open_bink_clip(s.player, "Menu.bik", c.x, c.y, s.storage, s.hooks());
        OA_CHECK(s.path == "Menu.bik");
        OA_CHECK(result == c.result);
        same(s.player, changed(player_for(c), c, open_clip_changes, open_clip_player));
        const auto expected = changed(info_for(c), c, open_clip_changes, open_clip_clip);
        same(s.storage.movie, expected);
        if (c.result)
            OA_CHECK(s.frame_at_decode == expected.frame);
        else
            OA_CHECK(s.storage.pixels.empty());
        s.finish();
    }
}

void presentation(auto make_clip) {
    std::span<const Picture> pictures = present_pictures;
    for (const auto& c : present_cases) {
        Services s(
            c,
            present_calls,
            {"holder",
             "begin",
             "end",
             "draw",
             "state",
             "create",
             "upload",
             "release",
             "decode",
             "copy",
             "next",
             "wait"}
        );
        s.storage.movie = info_for(c);
        s.storage.pixel_slot = s.player.pixels;
        s.storage.pixels.resize(15, 0x5252);
        if (s.player.surface != 0) {
            s.texture = s.storage.pixels;
        } else {
            // Consecutive byte pairs give every source pixel a distinct value.
            uint16_t word_pair = c.cache == 0 ? 0x0201 : 0x2221;
            for (auto& pixel : s.storage.pixels) {
                pixel = word_pair;
                word_pair += 0x0202;
            }
        }
        const auto before = s.storage.pixels;
        s.pictures = pictures;
        auto clip = make_clip(s.player);
        video_present_bink_frame(clip, s.storage, c.cache, s.hooks());
        pictures = s.pictures;
        OA_CHECK(s.storage.pixels == before);
        same(clip, make_clip(changed(player_for(c), c, present_changes, present_player)));
        same(s.storage.movie, changed(info_for(c), c, present_changes, present_clip));
        s.finish();
    }
    OA_CHECK(pictures.empty());
}

struct Campaign {
    const PhaseCase& sample;
    std::span<const PhaseCall> calls{};
    std::vector<std::string> paths{};
    KingdomsGame game{};

    static Campaign& get(void* p) { return *static_cast<Campaign*>(p); }

    int32_t take(PhaseCalled fn, uint32_t object, uint32_t value = 0) {
        OA_CHECK(game.match_phase == sample.match_phase);
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return 0;
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == fn);
        OA_CHECK(word(call.arguments[0]) == object);
        if (call.argument_count == 2)
            OA_CHECK(word(call.arguments[1]) == value);
        return static_cast<int32_t>(word(call.result));
    }

    CampaignMovieHooks hooks() {
        CampaignMovieHooks h{};
        h.context = this;
        h.mode = [](void* p, oa_ref32 m) { return get(p).take(phase_calls_mode, m); };
        h.pause = [](void* p, oa_ref32 sound, int32_t pause) {
            get(p).take(phase_calls_pause, sound, static_cast<uint32_t>(pause));
        };
        h.side = [](void* p, oa_ref32 mission) {
            auto& s = get(p);
            OA_CHECK(mission == word(s.sample.match_mission));
            return s.sample.mission_side;
        };
        h.slot = [](void* p, oa_ref32 m, int32_t index) -> const char* {
            return get(p).take(phase_calls_slot, m, static_cast<uint32_t>(index)) ? "Extra.bik"
                                                                                  : nullptr;
        };
        h.play = [](void* p, const char* path) {
            auto& s = get(p);
            s.paths.emplace_back(path);
            return s.take(
                phase_calls_play,
                s.sample.match_player,
                s.paths.size() == 1 ? temporary : slot(phase_mission) + 2052
            );
        };
        return h;
    }
};

void campaign() {
    for (const auto& c : phase_cases) {
        Campaign s{c, std::span(phase_calls + c.first_call, c.call_count)};
        s.game.mission = word(c.match_mission);
        s.game.mission_object = c.match_audio;
        s.game.match_phase = c.match_phase;
        std::memcpy(s.game.sides[1].name, "Aramon", 7);
        std::memcpy(s.game.sides[3].name, "Taros", 6);
        std::memcpy(s.game.sides[15].name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ12345", 32);
        const auto expected = changed(s.game, c, phase_changes, phase_match);
        video_play_named_movie(s.game, c.phase, s.hooks());
        same(s.game, expected);
        OA_CHECK(s.calls.empty());
        if (!s.paths.empty() && c.mission_side == 15)
            OA_CHECK(s.paths[0] == "Movies\\ABCDEFGHIJKLMNOPQRSTUVWXYZ12345.bik");
        else if (!s.paths.empty())
            OA_CHECK(
                s.paths[0] == (c.mission_side == 3 ? "Movies\\Taros.bik" : "Movies\\Aramon.bik")
            );
        if (s.paths.size() > 1)
            OA_CHECK(s.paths[1] == "Extra.bik");
    }
}

struct Frame {
    uint8_t* pixels{};
    int32_t pitch{};
};

struct Screen {
    MovieInfo info{};
    playback::MovieEvent event{};
    int32_t x{}, y{}, pitch{};
    int polls{}, waits{}, decoded{}, shown{}, advanced{}, clears{};

    static Screen& get(void* p) { return *static_cast<Screen*>(p); }

    void apply_palette(playback::MoviePlayback&, const uint8_t*) { OA_CHECK(false); }

    void activate(Frame&) { OA_CHECK(decoded == shown); }

    void present(Frame&) {
        OA_CHECK(decoded == shown + 1);
        ++shown;
    }

    playback::MoviePlayback movie() {
        playback::MoviePlayback m{};
        auto& d = m.decoder;
        d.user = this;
        d.width = [](void* p) { return static_cast<int32_t>(get(p).info.width); };
        d.height = [](void* p) { return static_cast<int32_t>(get(p).info.height); };
        d.frame_index = [](void* p) { return static_cast<int32_t>(get(p).info.frame); };
        d.frame_count = [](void* p) { return static_cast<int32_t>(get(p).info.count); };
        d.wait = [](void* p) {
            ++get(p).waits;
            return 0;
        };
        d.decode_frame = [](void* p, uint8_t* pixels, int32_t pitch, int32_t x, int32_t y) {
            auto& s = get(p);
            OA_CHECK(pixels != nullptr);
            s.x = x;
            s.y = y;
            s.pitch = pitch;
            ++s.decoded;
        };
        d.next_frame = [](void* p) {
            auto& s = get(p);
            OA_CHECK(s.shown == s.advanced + 1);
            ++s.info.frame;
            ++s.advanced;
        };
        return m;
    }
};

void shared_frame() {
    for (const auto& c : blit_cases) {
        Screen screen{info_for(c)};
        auto m = screen.movie();
        m.stopped = c.player_spare;
        playback::MoviePolicy policy{};
        policy.canvas_width = static_cast<int32_t>(c.match_width);
        policy.canvas_height = static_cast<int32_t>(c.match_height);
        std::vector<uint16_t> pixels(c.match_width * c.match_height);
        Frame frame{reinterpret_cast<uint8_t*>(pixels.data()), c.player_top};
        playback::render_movie_frame(m, {}, frame, screen, policy);
        const auto expected = changed(player_for(c), c, blit_changes, blit_player);
        OA_CHECK(m.stopped == expected.spare);
        int decoded = 0, shown = 0, advanced = 0;
        for (const auto& call : std::span(blit_calls + c.first_call, c.call_count)) {
            if (call.called == blit_calls_decode)
                ++decoded;
            if (call.called == blit_calls_next)
                ++advanced;
            if (call.called == blit_calls_copy) {
                ++shown;
                OA_CHECK(screen.pitch == call.arguments[2].offset);
                OA_CHECK(policy.canvas_height == call.arguments[3].offset);
                OA_CHECK(screen.x == call.arguments[4].offset);
                OA_CHECK(screen.y == call.arguments[5].offset);
            }
        }
        OA_CHECK(screen.decoded == decoded && screen.shown == shown && screen.advanced == advanced);
    }
}

void shared_loop() {
    using Event = playback::MovieEvent;
    // No input (one frame, two frames), system key, quit, character.
    constexpr Event events[] = {
        Event::none, Event::none, Event::system_key, Event::quit_key, Event::key_char
    };
    static_assert(std::size(events) == oa::test::row_count<decltype(playback_cases)>);
    size_t index = 0;
    for (const auto& c : playback_cases) {
        Screen screen{info_for(c), events[index++]};
        auto m = screen.movie();
        playback::MoviePolicy policy{};
        policy.end = playback::PlaybackEnd::until_number_reaches_count;
        policy.stop_keys[0] = {Event::key_char, 2, 0, 1, 0, 1};
        policy.stop_keys[1] = {Event::system_key, 2, 0, 1, 0};
        policy.stop_keys[2] = {Event::quit_key, 1, 0, 1, 0};
        policy.stop_key_count = 3;
        policy.end_result = 1;
        policy.clear_screen_user = &screen;
        policy.clear_screen = [](void* p) {
            auto& s = Screen::get(p);
            // The screen is cleared before the last picture is decoded.
            OA_CHECK(s.decoded == 0);
            ++s.clears;
        };
        playback::MovieInput input{};
        input.user = &screen;
        input.poll = [](void* p) {
            auto& s = Screen::get(p);
            ++s.polls;
            return s.event;
        };
        uint16_t pixel{};
        const auto player = changed(player_for(c), c, playback_changes, playback_player);
        Frame frame{reinterpret_cast<uint8_t*>(&pixel), player.lock_arg};
        const int32_t result = playback::play_movie(m, input, frame, screen, policy);
        int polls = 0, draws = 0, waits = 0, clears = 0;
        for (const auto& call : std::span(playback_calls + c.first_call, c.call_count)) {
            if (call.called == playback_calls_open)
                OA_CHECK(policy.open_flags == call.arguments[1].offset);
            if (call.called == playback_calls_poll)
                ++polls;
            if (call.called == playback_calls_blit)
                ++draws;
            if (call.called == playback_calls_wait)
                ++waits;
            if (call.called == playback_calls_clear)
                ++clears;
        }
        OA_CHECK(screen.polls == polls);
        OA_CHECK(player.result == c.result);
        const auto expected = changed(info_for(c), c, playback_changes, playback_clip);
        // An early character clears the screen, then waits for and draws one picture.
        if (screen.event == Event::key_char)
            OA_CHECK(clears == 1 && waits == 1 && draws == 1 && expected.frame == 2);
        OA_CHECK(screen.clears == clears);
        OA_CHECK(screen.waits == waits && screen.shown == draws);
        same(screen.info, expected);
        OA_CHECK(result == c.result);
    }
}

void shared_join() {
    namespace bink = oa::formats::bink;
    for (const auto& c : join_pieces_cases) {
        std::vector<uint8_t> output;
        std::vector<std::span<const uint8_t>> pieces;
        constexpr uint8_t piece[] = {'x'};
        size_t written = 0;
        for (const auto& call : std::span(join_pieces_calls + c.first_call, c.call_count)) {
            if (call.called == join_pieces_calls_read && call.result.offset != 0) {
                OA_CHECK(call.result.offset == 1);
                pieces.emplace_back(piece);
            }
            if (call.called == join_pieces_calls_write) {
                OA_CHECK(call.result.offset == call.arguments[2].offset);
                written += static_cast<size_t>(call.result.offset);
            }
        }
        // The file join wrote all five short pieces. The reader validates the header first.
        OA_CHECK(pieces.size() == 5 && written == 5);
        OA_CHECK(bink::join(pieces, output) == bink::Error::not_bink);
        OA_CHECK(output.empty());
    }
}
} // namespace

int main() {
    lifetime();
    opening();
    presentation([](KingdomsMoviePlayer player) { return player; });
    presentation([](KingdomsMoviePlayer p) {
        return MenuClip{p.bink, p.pixels, p.surface, p.locked, p.lock_arg, p.spare};
    });
    campaign();
    shared_frame();
    shared_loop();
    shared_join();
    return oa::test::check_exit_status();
}
