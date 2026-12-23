// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Cinematic routes, software pictures, skip keys and the load screen.
#include "oa/kingdoms/ui/screens_movies.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/kingdoms_frame.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
namespace fs = std::filesystem;
namespace video = oa::kingdoms::media::video;
namespace front = oa::kingdoms::ui::frontend;
namespace bink = oa::formats::bink;
using namespace oa::kingdoms::ui::screens_movies;
using oa::kingdoms::KingdomsMoviePlayer;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::present::surface::Frame;

// Reference cases, generated: set myvmzyvjhn, 10 cases. Do not edit by hand.
enum PlaybackBuffer : int8_t {
    playback_player,
    playback_clip,
    playback_match,
    playback_pixels,
    playback_backend,
    playback_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlaybackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlaybackCase {
    const char* name{};
    PlaybackRef self{};
    uint32_t path{};
    PlaybackRef player_movie{};
    PlaybackRef player_pixels{};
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
    PlaybackRef game{};
    uint32_t close_fn{};
    uint32_t poll_fn{};
    uint32_t wait_fn{};
    uint32_t sleep_fn{};
    uint32_t key_text_fn{};
    uint32_t dispatch_fn{};
    int32_t result{};
    /// Index into playback_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into playback_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlaybackCase playback_cases[] = {
    {"one",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     1u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     1,
     0,
     11,
     0,
     13},
    {"natural",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     2u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     1,
     11,
     12,
     13,
     16},
    {"system",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     2u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     2,
     23,
     11,
     29,
     14},
    {"quit",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     2u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     1,
     34,
     11,
     43,
     14},
    {"character",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     2u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     2,
     45,
     12,
     57,
     22},
    {"missing",
     {playback_player, 0},
     55u,
     {-1, 73},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     2u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     0,
     57,
     9,
     79,
     1},
    {"after frame",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     3u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     2,
     66,
     12,
     80,
     23},
    {"after wait",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     3u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     2,
     78,
     11,
     103,
     23},
    {"early character",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     2u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     2,
     89,
     12,
     126,
     23},
    {"dispatch and drain",
     {playback_player, 0},
     55u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     -1,
     -1,
     8u,
     8u,
     2u,
     1u,
     8u,
     8u,
     {playback_match, 0},
     197136u,
     197152u,
     197168u,
     197184u,
     197376u,
     197392u,
     1,
     101,
     12,
     149,
     23},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlaybackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlaybackChange playback_changes[] = {
    {playback_player, 16, 0x10}, {playback_player, 20, 0x00}, {playback_player, 21, 0x00},
    {playback_player, 22, 0x00}, {playback_player, 23, 0x00}, {playback_player, 24, 0x01},
    {playback_player, 25, 0x00}, {playback_player, 26, 0x00}, {playback_player, 27, 0x00},
    {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},  {playback_player, 16, 0x10},
    {playback_player, 20, 0x00}, {playback_player, 21, 0x00}, {playback_player, 22, 0x00},
    {playback_player, 23, 0x00}, {playback_player, 24, 0x01}, {playback_player, 25, 0x00},
    {playback_player, 26, 0x00}, {playback_player, 27, 0x00}, {playback_clip, 20, 0x02},
    {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},  {playback_player, 16, 0x10},
    {playback_player, 20, 0x00}, {playback_player, 21, 0x00}, {playback_player, 22, 0x00},
    {playback_player, 23, 0x00}, {playback_player, 24, 0x02}, {playback_player, 25, 0x00},
    {playback_player, 26, 0x00}, {playback_player, 27, 0x00}, {playback_pixels, 0, 0x00},
    {playback_pixels, 1, 0x00},  {playback_player, 16, 0x10}, {playback_player, 20, 0x00},
    {playback_player, 21, 0x00}, {playback_player, 22, 0x00}, {playback_player, 23, 0x00},
    {playback_player, 24, 0x01}, {playback_player, 25, 0x00}, {playback_player, 26, 0x00},
    {playback_player, 27, 0x00}, {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},
    {playback_player, 16, 0x10}, {playback_player, 20, 0x00}, {playback_player, 21, 0x00},
    {playback_player, 22, 0x00}, {playback_player, 23, 0x00}, {playback_player, 24, 0x02},
    {playback_player, 25, 0x00}, {playback_player, 26, 0x00}, {playback_player, 27, 0x00},
    {playback_clip, 20, 0x02},   {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},
    {playback_player, 0, 0x00},  {playback_player, 20, 0x00}, {playback_player, 21, 0x00},
    {playback_player, 22, 0x00}, {playback_player, 23, 0x00}, {playback_player, 24, 0x01},
    {playback_player, 25, 0x00}, {playback_player, 26, 0x00}, {playback_player, 27, 0x00},
    {playback_player, 16, 0x10}, {playback_player, 20, 0x00}, {playback_player, 21, 0x00},
    {playback_player, 22, 0x00}, {playback_player, 23, 0x00}, {playback_player, 24, 0x02},
    {playback_player, 25, 0x00}, {playback_player, 26, 0x00}, {playback_player, 27, 0x00},
    {playback_clip, 20, 0x02},   {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},
    {playback_player, 16, 0x10}, {playback_player, 20, 0x00}, {playback_player, 21, 0x00},
    {playback_player, 22, 0x00}, {playback_player, 23, 0x00}, {playback_player, 24, 0x02},
    {playback_player, 25, 0x00}, {playback_player, 26, 0x00}, {playback_player, 27, 0x00},
    {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},  {playback_player, 16, 0x10},
    {playback_player, 20, 0x00}, {playback_player, 21, 0x00}, {playback_player, 22, 0x00},
    {playback_player, 23, 0x00}, {playback_player, 24, 0x02}, {playback_player, 25, 0x00},
    {playback_player, 26, 0x00}, {playback_player, 27, 0x00}, {playback_clip, 20, 0x02},
    {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},  {playback_player, 16, 0x10},
    {playback_player, 20, 0x00}, {playback_player, 21, 0x00}, {playback_player, 22, 0x00},
    {playback_player, 23, 0x00}, {playback_player, 24, 0x01}, {playback_player, 25, 0x00},
    {playback_player, 26, 0x00}, {playback_player, 27, 0x00}, {playback_clip, 20, 0x02},
    {playback_pixels, 0, 0x00},  {playback_pixels, 1, 0x00},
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
    playback_calls_wait,
    playback_calls_sleep,
    playback_calls_key_text,
    playback_calls_dispatch,
    playback_calls_pop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlaybackCall {
    PlaybackCalled called{};
    uint8_t argument_count{};
    PlaybackRef arguments[5]{};
    PlaybackRef result{};
};

inline constexpr PlaybackCall playback_calls[] = {
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {playback_calls_wait, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_blit, 1, {{playback_player, 0}}, {-1, 0}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {playback_calls_start, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_enter, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_clear, 4, {{playback_backend, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {playback_calls_leave, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_finish, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_query, 2, {{playback_backend, 0}, {-1, 4}}, {-1, 0}},
    {playback_calls_wait, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_blit, 1, {{playback_player, 0}}, {-1, 0}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {playback_calls_wait, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_blit, 1, {{playback_player, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {playback_calls_start, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_enter, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_clear, 4, {{playback_backend, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {playback_calls_leave, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_finish, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_query, 2, {{playback_backend, 0}, {-1, 4}}, {-1, 0}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {playback_calls_wait, 1, {{playback_clip, 0}}, {-1, 1}},
    {playback_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {playback_calls_start, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_enter, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_clear, 4, {{playback_backend, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {playback_calls_leave, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_finish, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_query, 2, {{playback_backend, 0}, {-1, 4}}, {-1, 0}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {playback_calls_start, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_enter, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_clear, 4, {{playback_backend, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {playback_calls_leave, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_finish, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_query, 2, {{playback_backend, 0}, {-1, 4}}, {-1, 0}},
    {playback_calls_wait, 1, {{playback_clip, 0}}, {-1, 1}},
    {playback_calls_wait, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_blit, 1, {{playback_player, 0}}, {-1, 0}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {playback_calls_open, 2, {{-1, 55}, {-1, 0}}, {playback_clip, 0}},
    {playback_calls_playing, 1, {{-1, 1}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_begin, 1, {{-1, 29}}, {playback_backend, 0}},
    {playback_calls_lock, 2, {{playback_backend, 0}, {playback_player, 16}}, {playback_pixels, 0}},
    {playback_calls_active, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_suspend, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {playback_calls_key_text, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_dispatch, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_poll, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {playback_calls_wait, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_blit, 1, {{playback_player, 0}}, {-1, 0}},
    {playback_calls_close, 1, {{playback_clip, 0}}, {-1, 0}},
    {playback_calls_resume, 1, {{playback_backend, 0}}, {-1, 0}},
    {playback_calls_playing, 1, {{-1, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 1}},
    {playback_calls_pop, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 1}},
    {playback_calls_pop, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_peek, 1, {{-2, 0}}, {-1, 0}},
    {playback_calls_holder, 0, {}, {-1, 29}},
    {playback_calls_end, 1, {{-1, 29}}, {-1, 0}},
};
// End of reference cases myvmzyvjhn.

// Reference cases, generated: set xqygtjkrvn, 1 case. Do not edit by hand.
enum BlitBuffer : int8_t { blit_player, blit_clip, blit_match, blit_backend, blit_methods };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BlitCase {
    BlitRef self{};
    BlitRef player_movie{};
    BlitRef player_pixels{};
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
    BlitRef game{};
    uint32_t decode_fn{};
    uint32_t copy_fn{};
    uint32_t next_fn{};
    /// Index into blit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BlitCase blit_cases[] = {
    {{blit_player, 0}, {blit_clip, 0}, {-1, 77}, 0,       65u, 28, 0, 51, 8u, 8u, 2u, 1u, 13u, 17u,
     {blit_match, 0},  197136u,        197152u,  197168u, 0,   13},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BlitCall {
    BlitCalled called{};
    uint8_t argument_count{};
    BlitRef arguments[7]{};
    BlitRef result{};
};

inline constexpr BlitCall blit_calls[] = {
    {blit_calls_decode, 1, {{blit_clip, 0}}, {-1, 0}},
    {blit_calls_holder, 0, {}, {-1, 29}},
    {blit_calls_begin, 1, {{-1, 29}}, {blit_backend, 0}},
    {blit_calls_enter, 1, {{blit_backend, 0}}, {-1, 0}},
    {blit_calls_start, 1, {{blit_backend, 0}}, {-1, 0}},
    {blit_calls_state, 2, {{blit_backend, 0}, {-1, 4}}, {-1, 0}},
    {blit_calls_state, 2, {{blit_backend, 0}, {-1, 7}}, {-1, 0}},
    {blit_calls_copy,
     7,
     {{blit_clip, 0}, {-1, 65}, {-1, 28}, {-1, 17}, {-1, 2}, {-1, 4}, {-1, 2}},
     {-1, 0}},
    {blit_calls_leave, 1, {{blit_backend, 0}}, {-1, 0}},
    {blit_calls_finish, 1, {{blit_backend, 0}}, {-1, 0}},
    {blit_calls_next, 1, {{blit_clip, 0}}, {-1, 0}},
    {blit_calls_holder, 0, {}, {-1, 29}},
    {blit_calls_end, 1, {{-1, 29}}, {-1, 0}},
};
// End of reference cases xqygtjkrvn.

// Reference cases, generated: set hksgqvvzzj, 1 case. Do not edit by hand.
enum CreditsBuffer : int8_t { credits_panel, credits_match };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreditsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CreditsCase {
    const char* name{};
    CreditsRef self{};
    CreditsRef click{};
    uint8_t panel_won{};
    uint32_t match_player{};
    CreditsRef game{};
    /// Index into credits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CreditsCase credits_cases[] = {
    {"credits", {credits_panel, 0}, {credits_panel, 0}, 0u, 15u, {credits_match, 0}, 0, 8},
};

enum CreditsCalled : uint8_t { credits_calls_button, credits_calls_pause, credits_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreditsCall {
    CreditsCalled called{};
    uint8_t argument_count{};
    CreditsRef arguments[2]{};
    CreditsRef result{};
};

inline constexpr CreditsCall credits_calls[] = {
    {credits_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {credits_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {credits_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {credits_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {credits_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {credits_calls_pause, 2, {{-1, 0}, {-1, 1}}, {-1, 0}},
    {credits_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 2}},
    {credits_calls_pause, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases hksgqvvzzj.

// Reference cases, generated: set mgxyjmprrt, 5 cases. Do not edit by hand.
enum EndingBuffer : int8_t { ending_panel, ending_match, ending_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EndingCase {
    const char* name{};
    EndingRef self{};
    EndingRef click{};
    uint8_t panel_won{};
    uint32_t match_player{};
    EndingRef game{};
    /// Index into ending_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ending_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EndingCase ending_cases[] = {
    {"played", {ending_panel, 0}, {ending_panel, 0}, 1u, 15u, {ending_match, 0}, 0, 1, 0, 7},
    {"skipped", {ending_panel, 0}, {ending_panel, 0}, 1u, 15u, {ending_match, 0}, 1, 1, 7, 5},
    {"missing", {ending_panel, 0}, {ending_panel, 0}, 1u, 15u, {ending_match, 0}, 2, 1, 12, 7},
    {"played_open", {ending_panel, 0}, {ending_panel, 0}, 1u, 15u, {ending_match, 0}, 3, 4, 19, 10},
    {"skipped_open", {ending_panel, 0}, {ending_panel, 0}, 1u, 15u, {ending_match, 0}, 7, 4, 29, 8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EndingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EndingChange ending_changes[] = {
    {ending_panel, 23, 0x01},
    {ending_panel, 23, 0x01},
    {ending_panel, 23, 0x01},
    {ending_panel, 23, 0x01},
    {ending_menu, 0, 0x10},
    {ending_menu, 1, 0xd4},
    {ending_menu, 2, 0x9e},
    {ending_panel, 23, 0x01},
    {ending_menu, 0, 0x10},
    {ending_menu, 1, 0xd4},
    {ending_menu, 2, 0x9e},
};

enum EndingCalled : uint8_t {
    ending_calls_button,
    ending_calls_mode,
    ending_calls_play,
    ending_calls_allocate,
    ending_calls_initialize,
    ending_calls_open,
    ending_calls_choose
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndingCall {
    EndingCalled called{};
    uint8_t argument_count{};
    EndingRef arguments[3]{};
    EndingRef result{};
};

inline constexpr EndingCall ending_calls[] = {
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {ending_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 1}},
    {ending_calls_allocate, 1, {{-1, 153}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {ending_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 2}},
    {ending_calls_allocate, 1, {{-1, 153}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {ending_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 0}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 2}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 1}},
    {ending_calls_allocate, 1, {{-1, 153}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {ending_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 1}},
    {ending_calls_allocate, 1, {{-1, 153}}, {ending_menu, 0}},
    {ending_calls_initialize, 1, {{ending_menu, 0}}, {-1, 0}},
    {ending_calls_open, 3, {{ending_menu, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {ending_calls_choose, 1, {{ending_menu, 0}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {ending_calls_button, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {ending_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {ending_calls_play, 2, {{-1, 15}, {-3, 0}}, {-1, 2}},
    {ending_calls_allocate, 1, {{-1, 153}}, {ending_menu, 0}},
    {ending_calls_initialize, 1, {{ending_menu, 0}}, {-1, 0}},
    {ending_calls_open, 3, {{ending_menu, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {ending_calls_choose, 1, {{ending_menu, 0}}, {-1, 0}},
};
// End of reference cases mgxyjmprrt.

// Reference cases, generated: set mxqqwzngkx, 3 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PiecesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PiecesCase {
    const char* name{};
    /// Index into pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PiecesCase pieces_cases[] = {
    {"pieces", 0, 33},
    {"existing", 33, 2},
    {"split clip", 35, 33},
};

enum PiecesCalled : uint8_t {
    pieces_calls_open,
    pieces_calls_close,
    pieces_calls_read,
    pieces_calls_write
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PiecesCall {
    PiecesCalled called{};
    uint8_t argument_count{};
    PiecesRef arguments[4]{};
    PiecesRef result{};
};

inline constexpr PiecesCall pieces_calls[] = {
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 11}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 1}}, {-1, 1}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 1}, {-1, 11}}, {-1, 1}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 1}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 1}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 2}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 2}}, {-1, 1}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 1}, {-1, 11}}, {-1, 1}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 2}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 2}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 3}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 3}}, {-1, 1}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 1}, {-1, 11}}, {-1, 1}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 3}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 3}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 4}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 4}}, {-1, 1}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 1}, {-1, 11}}, {-1, 1}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 4}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 4}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 5}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 5}}, {-1, 1}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 1}, {-1, 11}}, {-1, 1}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 5}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 5}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 11}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 9}},
    {pieces_calls_close, 1, {{-1, 9}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 11}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 1}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 1}}, {-1, 3}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 3}, {-1, 11}}, {-1, 3}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 1}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 1}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 2}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 2}}, {-1, 10}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 10}, {-1, 11}}, {-1, 10}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 2}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 2}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 3}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 3}}, {-1, 200}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 200}, {-1, 11}}, {-1, 200}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 3}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 3}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 4}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 4}}, {-1, 400}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 400}, {-1, 11}}, {-1, 400}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 4}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 4}}, {-1, 0}},
    {pieces_calls_open, 2, {{-3, 0}, {-3, 0}}, {-1, 5}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 5}}, {-1, 467}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 467}, {-1, 11}}, {-1, 467}},
    {pieces_calls_read, 4, {{-2, 0}, {-1, 1}, {-1, 1024}, {-1, 5}}, {-1, 0}},
    {pieces_calls_write, 4, {{-2, 0}, {-1, 1}, {-1, 0}, {-1, 11}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 5}}, {-1, 0}},
    {pieces_calls_close, 1, {{-1, 11}}, {-1, 0}},
};
// End of reference cases mxqqwzngkx.

// Reference cases, generated: set htssjwmwqv, 8 cases. Do not edit by hand.
enum LoadingBuffer : int8_t { loading_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadingCase {
    const char* name{};
    LoadingRef self{};
    uint32_t screen_frames{};
    uint32_t result{};
    /// Index into loading_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadingCase loading_cases[] = {
    {"no movie", {loading_screen, 0}, 0u, 1u, 0, 2},
    {"half", {loading_screen, 0}, 10u, 1u, 2, 4},
    {"empty percent", {loading_screen, 0}, 10u, 1u, 6, 4},
    {"past the end", {loading_screen, 0}, 10u, 1u, 10, 4},
    {"installed 41", {loading_screen, 0}, 234u, 1u, 14, 4},
    {"installed 58", {loading_screen, 0}, 234u, 1u, 18, 4},
    {"installed 66", {loading_screen, 0}, 234u, 1u, 22, 4},
    {"installed 75", {loading_screen, 0}, 234u, 1u, 26, 4},
};

enum LoadingCalled : uint8_t {
    loading_calls_step_screen,
    loading_calls_step_movie,
    loading_calls_percent,
    loading_calls_show
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadingCall {
    LoadingCalled called{};
    uint8_t argument_count{};
    LoadingRef arguments[2]{};
    LoadingRef result{};
};

inline constexpr LoadingCall loading_calls[] = {
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_percent, 0, {}, {-1, 50}},
    {loading_calls_show, 2, {{loading_screen, 157}, {-1, 4}}, {-1, 0}},
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_percent, 0, {}, {-1, 0}},
    {loading_calls_show, 2, {{loading_screen, 157}, {-1, 1}}, {-1, 0}},
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_percent, 0, {}, {-1, 250}},
    {loading_calls_show, 2, {{loading_screen, 157}, {-1, 10}}, {-1, 0}},
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_percent, 0, {}, {-1, 41}},
    {loading_calls_show, 2, {{loading_screen, 157}, {-1, 95}}, {-1, 0}},
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_percent, 0, {}, {-1, 58}},
    {loading_calls_show, 2, {{loading_screen, 157}, {-1, 135}}, {-1, 0}},
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_percent, 0, {}, {-1, 66}},
    {loading_calls_show, 2, {{loading_screen, 157}, {-1, 154}}, {-1, 0}},
    {loading_calls_step_screen, 1, {{loading_screen, 0}}, {-1, 0}},
    {loading_calls_step_movie, 1, {{loading_screen, 157}}, {-1, 0}},
    {loading_calls_percent, 0, {}, {-1, 75}},
    {loading_calls_show, 2, {{loading_screen, 157}, {-1, 175}}, {-1, 0}},
};
// End of reference cases htssjwmwqv.

// Reference cases, generated: set tygtkqwqmv, 3 cases. Do not edit by hand.
enum SeekBuffer : int8_t { seek_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeekCase {
    SeekRef self{};
    uint32_t frame{};
    uint32_t player_handle{};
    uint32_t seek_fn{};
    /// Index into seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SeekCase seek_cases[] = {
    {{seek_player, 0}, 3u, 0u, 197136u, 0, 0},
    {{seek_player, 0}, 9u, 7u, 197136u, 0, 1},
    {{seek_player, 0}, 1u, 1u, 197136u, 1, 1},
};

enum SeekCalled : uint8_t { seek_calls_go };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeekCall {
    SeekCalled called{};
    uint8_t argument_count{};
    SeekRef arguments[3]{};
    SeekRef result{};
};

inline constexpr SeekCall seek_calls[] = {
    {seek_calls_go, 3, {{-1, 7}, {-1, 9}, {-1, 0}}, {-1, 0}},
    {seek_calls_go, 3, {{-1, 1}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases tygtkqwqmv.

/// Makes a silent, solid-colour clip with a chosen number of pictures.
std::vector<uint8_t> clip(uint32_t count) {
    constexpr uint32_t packet = 512;
    const uint32_t first = 44 + 4 * (count + 1);
    std::vector<uint8_t> bytes(first + count * packet);
    const uint32_t header[] = {
        0x664b4942, static_cast<uint32_t>(bytes.size() - 8), count, packet, count, 8, 8, 15, 1, 0, 0
    };
    for (size_t i = 0; i < std::size(header); ++i)
        oa::base::bytes::store_le32(bytes.data() + 4 * i, header[i]);
    for (uint32_t i = 0; i <= count; ++i)
        oa::base::bytes::store_le32(bytes.data() + 44 + 4 * i, first + i * packet);
    return bytes;
}

void save(const fs::path& path, std::span<const uint8_t> bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    file.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(file.good());
}

struct Window {
    KingdomsMoviePlayer player{};
    Frame frame{8, 8};
    std::vector<Event> events{};
    size_t polls{};
    int early_count{};
    std::vector<uint32_t> waits{};
    std::vector<uint32_t> delays{};
    std::vector<std::string> shown{};
    std::vector<uint32_t> pictures{};
    std::vector<PlaybackCalled> actions{};
    bool has_sound{};
    std::vector<bool> playing{};
    int queued{};
    Frame visible{8, 8};
    bool menu_available{};
    unsigned menu_requests{};
    std::string destination{};
    std::vector<uint16_t> displayed{};
    std::vector<uint32_t> watched{}; ///< picture indexes whose canvas is summed
    std::vector<uint32_t> sums{};    ///< one sum per watched picture, as shown

    /// Sums every sample of the canvas, row by row.
    static uint32_t sum(const Frame& canvas) {
        uint32_t hash = 2166136261u;
        for (int32_t y = 0; y < canvas.height(); ++y)
            for (int32_t x = 0; x < canvas.width(); ++x)
                hash = (hash ^ canvas.pixels()[y * canvas.stride() + x]) * 16777619u;
        return hash;
    }

    MovieHooks hooks() {
        MovieHooks result;
        result.context = this;
        result.playing = [](void* context, bool active) {
            auto& self = *static_cast<Window*>(context);
            OA_CHECK(self.player.bink == (active ? 1u : 0u));
            OA_CHECK(self.player.locked == 0);
            self.actions.push_back(playback_calls_playing);
            self.playing.push_back(active);
        };
        result.peek = [](void* context) {
            auto& self = *static_cast<Window*>(context);
            self.actions.push_back(playback_calls_peek);
            return self.queued != 0;
        };
        result.pop = [](void* context) {
            auto& self = *static_cast<Window*>(context);
            self.actions.push_back(playback_calls_pop);
            --self.queued;
        };
        result.dispatch = [](void* context) {
            static_cast<Window*>(context)->actions.push_back(playback_calls_dispatch);
        };
        result.clear = [](void* context, const Frame& canvas) {
            auto& self = *static_cast<Window*>(context);
            self.actions.push_back(playback_calls_clear);
            self.visible = canvas;
            OA_CHECK(
                std::all_of(
                    self.visible.pixels(),
                    self.visible.pixels() + self.visible.pixel_count(),
                    [](uint16_t pixel) { return pixel == 0; }
                )
            );
            self.displayed.push_back(self.visible.pixels()[0]);
        };
        result.open_menu = [](void* context, const char* name) {
            auto& self = *static_cast<Window*>(context);
            ++self.menu_requests;
            if (self.menu_available)
                self.destination = name;
        };
        result.poll = [](void* context) {
            auto& self = *static_cast<Window*>(context);
            self.actions.push_back(playback_calls_poll);
            OA_CHECK(self.player.bink == 1 && self.player.locked == 1);
            const auto index = self.polls++;
            return index < self.events.size() ? self.events[index] : Event::idle;
        };
        result.early = [](void* context, uint32_t index, const bink::Movie& movie) {
            auto& self = *static_cast<Window*>(context);
            OA_CHECK(index < movie.frame_count);
            self.actions.push_back(playback_calls_wait);
            self.waits.push_back(index);
            return self.early_count-- > 0;
        };
        result.sleep = [](void* context, uint32_t ms) {
            auto& self = *static_cast<Window*>(context);
            self.actions.push_back(playback_calls_sleep);
            self.delays.push_back(ms);
        };
        result.present = [](void* context,
                            std::string_view path,
                            const Frame& canvas,
                            const bink::Frame& picture) {
            auto& self = *static_cast<Window*>(context);
            self.actions.push_back(playback_calls_blit);
            self.visible = canvas;
            self.displayed.push_back(self.visible.pixels()[0]);
            self.shown.emplace_back(path);
            self.pictures.push_back(picture.index);
            self.has_sound |= !picture.sound.empty();
            OA_CHECK(&canvas == &self.frame);
            if (std::ranges::find(self.watched, picture.index) != self.watched.end())
                self.sums.push_back(sum(canvas));
            const int left = (canvas.width() - static_cast<int>(picture.width)) / 2;
            const int top = (canvas.height() - static_cast<int>(picture.height)) / 2;
            for (uint32_t y = 0; y < picture.height; ++y) {
                const auto* source = picture.pixels.data() + y * picture.stride;
                const auto* row =
                    canvas.pixels() + (top + static_cast<int>(y)) * canvas.stride() + left;
                for (uint32_t x = 0; x < picture.width; ++x, source += 4) {
                    const auto expected =
                        (source[2] >> 3) * 1024 + (source[1] >> 3) * 32 + (source[0] >> 3);
                    if (row[x] != expected) {
                        OA_CHECK(row[x] == expected);
                        return;
                    }
                }
            }
        };
        result.pause = [](void* context, bool paused) {
            static_cast<Window*>(context)->shown.emplace_back(paused ? "pause" : "resume");
        };
        return result;
    }
};

void playback(const fs::path& root) {
    for (const auto& c : playback_cases) {
        Window w;
        const std::string_view name = c.name;
        if (name == "dispatch and drain") {
            w.events = {Event::other};
            w.queued = 2;
        }
        if (name == "quit")
            w.events = {Event::quit};
        if (name == "character" || name == "early character")
            w.events = {Event::character};
        if (name == "system")
            w.events = {Event::system_key};
        if (name == "after frame" || name == "after wait")
            w.events = {Event::idle, Event::character};
        if (name == "after wait" || name == "early character")
            w.early_count = 1;
        const auto path = root / "Movies" / "logo.bik";
        if (name != "missing")
            save(path, clip(c.clip_count));
        else
            fs::remove(path);
        oa::AssetStore assets(root);
        w.player.bink = static_cast<uint32_t>(c.player_movie.offset);
        w.player.spare = c.player_spare;
        w.player.result = c.player_status;
        w.frame.pixels()[0] = 0xaaaa;
        w.visible = w.frame;
        auto expected = w.player;
        MovieScreens screens{assets, w.player, w.frame, w.hooks()};
        OA_CHECK(screens.video_play_bink(logo_movie) == c.result);
        uint32_t next = c.clip_frame;
        for (const auto& change :
             std::span(playback_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == playback_player)
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
            else if (change.buffer == playback_clip)
                next = change.value;
            else
                OA_CHECK(change.buffer == playback_pixels && change.value == 0);
        }
        OA_CHECK(std::memcmp(&expected, &w.player, sizeof expected) == 0);
        OA_CHECK(w.pictures.size() + 1 == next);
        std::vector<PlaybackCalled> actions;
        std::vector<uint32_t> delays;
        std::vector<bool> playing;
        std::vector<uint16_t> displayed;
        for (const auto& call : std::span(playback_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case playback_calls_playing:
                playing.push_back(call.arguments[0].offset != 0);
                break;
            case playback_calls_sleep:
                delays.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                break;
            case playback_calls_clear:
                displayed.push_back(0);
                break;
            case playback_calls_blit:
                displayed.push_back(608);
                break;
            case playback_calls_poll:
            case playback_calls_wait:
            case playback_calls_dispatch:
            case playback_calls_peek:
            case playback_calls_pop:
                break;
            default:
                // File and device internals have no separate software window event.
                continue;
            }
            actions.push_back(call.called);
        }
        OA_CHECK(w.actions == actions);
        OA_CHECK(w.playing == playing);
        OA_CHECK(w.queued == 0);
        OA_CHECK(w.delays == delays);
        OA_CHECK(w.displayed == displayed);
        OA_CHECK(w.visible.pixels()[0] == (displayed.empty() ? 0xaaaa : displayed.back()));
        if (name == "missing")
            OA_CHECK(w.frame.pixels()[0] == 0xaaaa);
        else if (w.shown.empty() || name == "after frame")
            OA_CHECK(w.frame.pixels()[0] == 0);
        else
            OA_CHECK(w.frame.pixels()[0] == 608);
    }
}

void placement(const fs::path& root) {
    for (const auto& c : blit_cases) {
        save(root / "Movies" / "logo.bik", clip(c.clip_count));
        oa::AssetStore assets(root);
        Window w;
        w.frame = Frame(
            static_cast<int32_t>(c.match_width),
            static_cast<int32_t>(c.match_height),
            c.player_top / 2
        );
        w.events = {Event::other, Event::idle};
        w.early_count = 1;
        MovieScreens screens{assets, w.player, w.frame, w.hooks()};
        OA_CHECK(screens.video_play_bink(logo_movie) == 1);
        OA_CHECK(w.shown == std::vector<std::string>{"Movies\\logo.bik"});
        OA_CHECK(w.polls == 3);
        OA_CHECK((w.waits == std::vector<uint32_t>{0, 0}));
        for (const auto& call : std::span(blit_calls).subspan(c.first_call, c.call_count)) {
            if (call.called != blit_calls_copy)
                continue;
            OA_CHECK(w.player.lock_arg == call.arguments[2].offset);
            const auto x0 = call.arguments[4].offset;
            const auto y0 = call.arguments[5].offset;
            for (int y = 0; y < w.frame.height(); ++y)
                for (int x = 0; x < w.frame.stride(); ++x) {
                    const bool inside =
                        x >= x0 && x < x0 + c.clip_width && y >= y0 && y < y0 + c.clip_height;
                    OA_CHECK(w.frame.pixels()[y * w.frame.stride() + x] == (inside ? 608 : 0));
                }
        }
    }
}

void waiting_and_failure(const fs::path& root) {
    const auto file = root / "Movies" / "logo.bik";
    save(file, clip(4));
    oa::AssetStore assets(root);
    Window w;
    MovieScreens screens{assets, w.player, w.frame, w.hooks()};
    w.early_count = 1;
    w.events = {Event::idle, Event::character};
    OA_CHECK(screens.video_play_bink(logo_movie) == 2);
    OA_CHECK(w.shown.empty());
    OA_CHECK(w.waits == std::vector<uint32_t>{0});
    w.events.clear();
    OA_CHECK(screens.video_play_bink(logo_movie) == 1);
    OA_CHECK((w.pictures == std::vector<uint32_t>{0, 1, 2}));
    w.frame = Frame(7, 8);
    OA_CHECK(screens.video_play_bink(logo_movie) == 0);
    w.frame = Frame(8, 7);
    OA_CHECK(screens.video_play_bink(logo_movie) == 0);
    w.frame = Frame(8, 8, 7);
    OA_CHECK(screens.video_play_bink(logo_movie) == 0);
    w.frame = Frame(8, 8);
    for (const auto offset : {28, 32}) {
        auto invalid_rate = clip(2);
        oa::base::bytes::store_le32(invalid_rate.data() + offset, 0);
        save(file, invalid_rate);
        OA_CHECK(screens.video_play_bink(logo_movie) == 0);
    }
    // Keep the full index, but truncate the first of several packets.
    auto broken = clip(4);
    broken.resize(64);
    w.polls = 0;
    w.waits.clear();
    save(file, broken);
    OA_CHECK(screens.video_play_bink(logo_movie) == 0);
    OA_CHECK(w.player.bink == 0 && w.player.locked == 0);
    OA_CHECK(w.shown.size() == 3);
    OA_CHECK(w.polls == 1 && w.waits == std::vector<uint32_t>{0});
    broken.resize(3);
    save(file, broken);
    OA_CHECK(screens.video_play_bink(logo_movie) == 0);
}

#if defined(__unix__) || defined(__APPLE__)
void missing_menu_service(const fs::path& root) {
    const auto child = fork();
    OA_CHECK(child >= 0);
    if (child == 0) {
        std::signal(SIGABRT, [](int code) { _exit(code); });
        oa::AssetStore assets(root);
        Window w;
        MovieScreens screens{assets, w.player, w.frame};
        screens.video_play_menu_movie();
        _exit(0);
    }
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SIGABRT);
    }
}
#endif

void menu_and_ending(const fs::path& root) {
    const auto folder = root / "Movies";
    save(folder / "Credits.bik", clip(2));
    save(folder / "PostTakCredits.bik", clip(2));
    for (const auto& c : credits_cases) {
        oa::AssetStore assets(root);
        Window w;
        w.events = {Event::character};
        MovieScreens screens{assets, w.player, w.frame, w.hooks()};
        screens.video_play_menu_movie();
        std::vector<std::string> expected;
        for (const auto& call : std::span(credits_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == credits_calls_pause)
                expected.emplace_back(call.arguments[1].offset ? "pause" : "resume");
            if (call.called == credits_calls_play) {
                expected.emplace_back("Movies\\Credits.bik");
                OA_CHECK(w.player.result == call.result.offset);
            }
        }
        OA_CHECK(w.shown == expected);
    }
    for (const auto& c : ending_cases) {
        const std::string_view name = c.name;
        if (name == "missing")
            fs::remove(folder / "Victory.bik");
        else
            save(folder / "Victory.bik", clip(2));
        oa::AssetStore assets(root);
        Window w;
        const auto calls = std::span(ending_calls).subspan(c.first_call, c.call_count);
        const auto allocation = std::find_if(calls.begin(), calls.end(), [](const auto& call) {
            return call.called == ending_calls_allocate;
        });
        OA_CHECK(allocation != calls.end());
        if (allocation == calls.end())
            continue;
        w.menu_available = allocation->result.buffer == ending_menu;
        if (!name.starts_with("played"))
            w.events = {Event::character};
        MovieScreens screens{assets, w.player, w.frame, w.hooks()};
        KingdomsWindow panel{};
        screens.video_play_end_movie(panel);
        const char* paths[] = {
            "Movies\\Victory.bik", "Movies\\Credits.bik", "Movies\\PostTakCredits.bik"
        };
        size_t index = 0;
        std::vector<std::string> expected;
        std::string destination;
        for (const auto& call : calls) {
            if (call.called == ending_calls_open) {
                OA_CHECK(call.arguments[0].buffer == ending_menu && call.arguments[2].offset == 1);
                destination = "MainMenu1.gui";
            }
            if (call.called == ending_calls_play) {
                if (call.result.offset != 0)
                    expected.emplace_back(paths[index]);
                ++index;
            }
        }
        OA_CHECK(w.shown == expected);
        OA_CHECK(w.menu_requests == 1);
        OA_CHECK(w.destination == destination);
        OA_CHECK(ending_changes[c.first_change].buffer == ending_panel);
        OA_CHECK(panel.close == ending_changes[c.first_change].value);
    }
}

void first_time(const fs::path& root) {
    const auto folder = root / "Boneyards" / "Metagame";
    const auto whole = folder / "FTUIMovie.bik";
    for (const auto& c : pieces_cases) {
        fs::remove(whole);
        const auto calls = std::span(pieces_calls).subspan(c.first_call, c.call_count);
        const bool existing = calls.front().result.offset != 0;
        const bool tiny = std::string_view(c.name) == "pieces";
        auto bytes = tiny ? std::vector<uint8_t>(5, 'x') : clip(2);
        if (existing) {
            save(whole, clip(3));
        } else {
            size_t offset = 0;
            for (const auto& call : calls) {
                if (call.called != pieces_calls_read || !call.result.offset)
                    continue;
                const auto count = static_cast<size_t>(call.result.offset);
                const auto i = call.arguments[3].offset;
                save(
                    folder / ("FTUIMovie" + std::to_string(i) + ".bik"),
                    std::span(bytes).subspan(offset, count)
                );
                offset += count;
            }
            OA_CHECK(offset == bytes.size());
        }
        oa::AssetStore assets(root);
        Window w;
        MovieScreens screens{assets, w.player, w.frame, w.hooks()};
        if (!existing) {
            std::vector<uint8_t> joined;
            OA_CHECK(video_play_metagame_movie(assets, joined) == !tiny);
            if (!tiny)
                OA_CHECK(joined == bytes);
        }
        OA_CHECK(screens.video_play_bink(first_time_movie) == (tiny ? 0 : 1));
        OA_CHECK(w.shown.size() == (existing ? 2u : tiny ? 0u : 1u));
        OA_CHECK(fs::exists(whole) == existing);
        if (!tiny && !existing) {
            const auto split = w.displayed;
            save(whole, bytes);
            oa::AssetStore complete(root);
            MovieScreens full{complete, w.player, w.frame, w.hooks()};
            w.displayed.clear();
            OA_CHECK(full.video_play_bink(first_time_movie) == 1);
            OA_CHECK(w.displayed == split);
            save(whole, clip(3));
            w.pictures.clear();
            OA_CHECK(full.video_play_bink(first_time_movie) == 1);
            OA_CHECK((w.pictures == std::vector<uint32_t>{0, 1}));

            // Folder packs remember the file sizes at mount. Shorten a
            // piece afterwards so a read reaches EOF before that size.
            oa::PackLayerSpec pack;
            pack.location = folder;
            pack.label = "cinematics";
            for (int i = 1; i <= 5; ++i) {
                const auto part = "FTUIMovie" + std::to_string(i) + ".bik";
                pack.files.push_back({"Boneyards/Metagame/" + part, part});
            }
            fs::create_directories(root / "empty");
            oa::AssetStore packed(root / "empty");
            OA_CHECK(packed.mount_pack_layer(pack));
            std::vector<uint8_t> joined;
            OA_CHECK(video_play_metagame_movie(packed, joined));
            OA_CHECK(joined == bytes);
            fs::resize_file(folder / "FTUIMovie3.bik", 1);
            OA_CHECK(!video_play_metagame_movie(packed, joined));
            OA_CHECK(joined == bytes);
        }
    }
    fs::remove(whole);
    fs::remove(folder / "FTUIMovie3.bik");
    oa::AssetStore assets(root);
    Window w;
    MovieScreens screens{assets, w.player, w.frame, w.hooks()};
    OA_CHECK(screens.video_play_bink(first_time_movie) == 0);
    OA_CHECK(!fs::exists(whole));
}

using oa::kingdoms::oa_ref32;

// Reference cases, generated: set pnsgnwnyqv, 4 cases. Do not edit by hand.
enum MissionBuffer : int8_t { mission_match, mission_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionCase {
    const char* name{};
    int32_t phase{};
    MissionRef match_mission{};
    uint32_t match_audio{};
    uint32_t match_player{};
    int32_t match_phase{};
    uint8_t mission_side{};
    MissionRef game{};
    /// Index into mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MissionCase mission_cases[] = {
    {"both", 1, {mission_mission, 0}, 0u, 15u, 0, 1u, {mission_match, 0}, 0, 1, 0, 4},
    {"interrupted", 1, {mission_mission, 0}, 0u, 15u, 0, 1u, {mission_match, 0}, 1, 1, 4, 3},
    {"absent", 1, {mission_mission, 0}, 0u, 15u, 0, 1u, {mission_match, 0}, 2, 1, 7, 4},
    {"stream", 1, {mission_mission, 0}, 41u, 15u, 0, 1u, {mission_match, 0}, 3, 1, 11, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MissionChange mission_changes[] = {
    {mission_match, 106380, 0x01},
    {mission_match, 106380, 0x01},
    {mission_match, 106380, 0x01},
    {mission_match, 106380, 0x01},
};

enum MissionCalled : uint8_t {
    mission_calls_mode,
    mission_calls_pause,
    mission_calls_play,
    mission_calls_slot
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissionCall {
    MissionCalled called{};
    uint8_t argument_count{};
    MissionRef arguments[2]{};
    MissionRef result{};
};

inline constexpr MissionCall mission_calls[] = {
    {mission_calls_mode, 1, {{mission_mission, 0}}, {-1, 1}},
    {mission_calls_play, 2, {{-1, 15}, {-2, 0}}, {-1, 1}},
    {mission_calls_slot, 2, {{mission_mission, 0}, {-1, 7}}, {mission_mission, 2052}},
    {mission_calls_play, 2, {{-1, 15}, {mission_mission, 2052}}, {-1, 1}},
    {mission_calls_mode, 1, {{mission_mission, 0}}, {-1, 1}},
    {mission_calls_play, 2, {{-1, 15}, {-2, 0}}, {-1, 2}},
    {mission_calls_slot, 2, {{mission_mission, 0}, {-1, 7}}, {mission_mission, 2052}},
    {mission_calls_mode, 1, {{mission_mission, 0}}, {-1, 1}},
    {mission_calls_play, 2, {{-1, 15}, {-2, 0}}, {-1, 0}},
    {mission_calls_slot, 2, {{mission_mission, 0}, {-1, 7}}, {mission_mission, 2052}},
    {mission_calls_play, 2, {{-1, 15}, {mission_mission, 2052}}, {-1, 1}},
    {mission_calls_mode, 1, {{mission_mission, 0}}, {-1, 1}},
    {mission_calls_pause, 2, {{-1, 41}, {-1, 1}}, {-1, 0}},
    {mission_calls_play, 2, {{-1, 15}, {-2, 0}}, {-1, 1}},
    {mission_calls_slot, 2, {{mission_mission, 0}, {-1, 7}}, {mission_mission, 2052}},
    {mission_calls_play, 2, {{-1, 15}, {mission_mission, 2052}}, {-1, 1}},
};
// End of reference cases pnsgnwnyqv.

/// Drives the Book of Darien launch through the campaign's own movie selection.
void mission(const oa::AssetStore& assets, const MissionCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    constexpr char side_name[] = "Aramon";
    static_assert(sizeof side_name <= sizeof game->sides[0].name);
    std::memcpy(game->sides[c.mission_side].name, side_name, sizeof side_name);
    oa::kingdoms::sim::scenario::mission_state::Mission selected{};
    selected.header.kind = 1;
    selected.seats[0].side = static_cast<int8_t>(c.mission_side);
    constexpr char extra[] = "Movies\\TakMission01_mt.bik";
    static_assert(sizeof extra <= sizeof selected.strings[7]);
    std::memcpy(selected.strings[7], extra, sizeof extra);
    game->match_phase = c.match_phase;
    game->mission_object = c.match_audio;
    Window w;
    w.frame = Frame(640, 480);
    if (std::string_view(c.name) == "interrupted")
        w.events = {Event::character};
    MovieScreens screens{assets, w.player, w.frame, w.hooks()};

    struct Observed {
        MovieScreens& screens;
        const oa::kingdoms::sim::scenario::mission_state::Mission& mission;
        std::vector<MissionCalled> calls{};
        std::vector<int32_t> results{};
        std::vector<std::string> paths{};
        int32_t slot{};
    } campaign{screens, selected};

    video::CampaignMovieHooks hooks;
    hooks.context = &campaign;
    hooks.mode = [](void* context, oa_ref32) {
        auto& owner = *static_cast<Observed*>(context);
        owner.calls.push_back(mission_calls_mode);
        return owner.mission.header.kind;
    };
    hooks.pause = [](void* context, oa_ref32, int32_t paused) {
        auto& owner = *static_cast<Observed*>(context);
        owner.calls.push_back(mission_calls_pause);
        const auto& services = owner.screens.hooks;
        services.pause(services.context, paused != 0);
    };
    hooks.side = [](void* context, oa_ref32) {
        auto& owner = *static_cast<Observed*>(context);
        return static_cast<uint8_t>(owner.mission.seats[0].side);
    };
    hooks.slot = [](void* context, oa_ref32, int32_t index) {
        auto& owner = *static_cast<Observed*>(context);
        owner.calls.push_back(mission_calls_slot);
        owner.slot = index;
        return oa::kingdoms::sim::scenario::mission_units::sim_mission_string(owner.mission, index);
    };
    hooks.play = [](void* context, const char* path) {
        auto& owner = *static_cast<Observed*>(context);
        owner.calls.push_back(mission_calls_play);
        owner.paths.emplace_back(path);
        const auto result = owner.screens.video_play_bink(path);
        owner.results.push_back(result);
        return result;
    };
    video::video_play_named_movie(*game, c.phase, hooks);
    OA_CHECK(game->match_phase == mission_changes[c.first_change].value);
    video::video_play_named_movie(*game, c.phase, hooks);
    std::vector<MissionCalled> expected;
    std::vector<int32_t> results;
    std::vector<std::string> paths;
    std::vector<std::string> shown;
    for (const auto& call : std::span(mission_calls).subspan(c.first_call, c.call_count)) {
        expected.push_back(call.called);
        if (call.called == mission_calls_pause)
            shown.emplace_back(call.arguments[1].offset ? "pause" : "resume");
        if (call.called == mission_calls_slot)
            OA_CHECK(campaign.slot == call.arguments[1].offset);
        if (call.called == mission_calls_play) {
            results.push_back(static_cast<int32_t>(call.result.offset));
            paths.emplace_back(
                call.arguments[1].buffer == mission_mission ? "Movies\\TakMission01_mt.bik"
                                                            : "Movies\\Aramon.bik"
            );
        }
    }
    OA_CHECK(campaign.calls == expected);
    OA_CHECK(campaign.paths == paths);
    OA_CHECK(campaign.results == results);
    if (std::string_view(c.name) == "absent")
        paths.erase(paths.begin());
    shown.insert(shown.end(), paths.begin(), paths.end());
    // Each installed movie displays many pictures of the same film.
    w.shown.erase(std::unique(w.shown.begin(), w.shown.end()), w.shown.end());
    OA_CHECK(w.shown == shown);
}

void campaign_start(const fs::path& root) {
    const auto folder = root / "Movies";
    save(folder / "TakMission01_mt.bik", clip(2));
    for (const auto& c : mission_cases) {
        if (std::string_view(c.name) == "absent")
            fs::remove(folder / "Aramon.bik");
        else
            save(folder / "Aramon.bik", clip(2));
        mission(oa::AssetStore(root), c);
    }
}

// Reference cases, generated: set ysrgngvhrr, 2 cases. Do not edit by hand.
enum RefreshBuffer : int8_t {
    refresh_player,
    refresh_clip,
    refresh_picture,
    refresh_backend,
    refresh_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RefreshRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RefreshCase {
    const char* name{};
    RefreshRef self{};
    RefreshRef player_movie{};
    RefreshRef player_pixels{};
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
    /// Index into refresh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refresh_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RefreshCase refresh_cases[] = {
    {"cached",
     {refresh_player, 0},
     {refresh_clip, 0},
     {refresh_picture, 0},
     61,
     13u,
     19,
     4,
     51,
     8u,
     8u,
     8u,
     4u,
     1u,
     197136u,
     197152u,
     197168u,
     197184u,
     0,
     1,
     0,
     11},
    {"refresh",
     {refresh_player, 0},
     {refresh_clip, 0},
     {refresh_picture, 0},
     61,
     13u,
     19,
     4,
     51,
     8u,
     8u,
     8u,
     4u,
     0u,
     197136u,
     197152u,
     197168u,
     197184u,
     1,
     1,
     11,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RefreshChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RefreshChange refresh_changes[] = {
    {refresh_clip, 20, 0x05},
    {refresh_clip, 20, 0x05},
};

enum RefreshCalled : uint8_t {
    refresh_calls_holder,
    refresh_calls_begin,
    refresh_calls_end,
    refresh_calls_draw,
    refresh_calls_state,
    refresh_calls_create,
    refresh_calls_upload,
    refresh_calls_release,
    refresh_calls_decode,
    refresh_calls_copy,
    refresh_calls_next,
    refresh_calls_wait
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RefreshCall {
    RefreshCalled called{};
    uint8_t argument_count{};
    RefreshRef arguments[7]{};
    RefreshRef result{};
};

inline constexpr RefreshCall refresh_calls[] = {
    {refresh_calls_wait, 1, {{refresh_clip, 0}}, {-1, 0}},
    {refresh_calls_holder, 0, {}, {-1, 29}},
    {refresh_calls_begin, 1, {{-1, 29}}, {refresh_backend, 0}},
    {refresh_calls_state, 2, {{refresh_backend, 0}, {-1, 4}}, {-1, 0}},
    {refresh_calls_state, 2, {{refresh_backend, 0}, {-1, 7}}, {-1, 0}},
    {refresh_calls_copy,
     7,
     {{refresh_clip, 0}, {refresh_picture, 0}, {-1, 16}, {-1, 8}, {-1, 0}, {-1, 0}, {-1, 2}},
     {-1, 0}},
    {refresh_calls_upload, 2, {{refresh_backend, 0}, {-1, 61}}, {-1, 0}},
    {refresh_calls_draw, 3, {{refresh_backend, 0}, {-1, 61}, {-2, 0}}, {-1, 0}},
    {refresh_calls_next, 1, {{refresh_clip, 0}}, {-1, 0}},
    {refresh_calls_holder, 0, {}, {-1, 29}},
    {refresh_calls_end, 1, {{-1, 29}}, {-1, 0}},
    {refresh_calls_wait, 1, {{refresh_clip, 0}}, {-1, 0}},
    {refresh_calls_decode, 1, {{refresh_clip, 0}}, {-1, 0}},
    {refresh_calls_holder, 0, {}, {-1, 29}},
    {refresh_calls_begin, 1, {{-1, 29}}, {refresh_backend, 0}},
    {refresh_calls_state, 2, {{refresh_backend, 0}, {-1, 4}}, {-1, 0}},
    {refresh_calls_state, 2, {{refresh_backend, 0}, {-1, 7}}, {-1, 0}},
    {refresh_calls_copy,
     7,
     {{refresh_clip, 0}, {refresh_picture, 0}, {-1, 16}, {-1, 8}, {-1, 0}, {-1, 0}, {-1, 2}},
     {-1, 0}},
    {refresh_calls_upload, 2, {{refresh_backend, 0}, {-1, 61}}, {-1, 0}},
    {refresh_calls_draw, 3, {{refresh_backend, 0}, {-1, 61}, {-2, 0}}, {-1, 0}},
    {refresh_calls_next, 1, {{refresh_clip, 0}}, {-1, 0}},
    {refresh_calls_holder, 0, {}, {-1, 29}},
    {refresh_calls_end, 1, {{-1, 29}}, {-1, 0}},
};
// End of reference cases ysrgngvhrr.

struct Loading : LoadMovie {
    int32_t progress{};
    int steps{};
    bool hidden{};
    bool closed{};
    KingdomsWindow control{};
    front::TextLock text{};

    static Loading& owner(void* p) { return *static_cast<Loading*>(static_cast<LoadMovie*>(p)); }

    front::DialogHooks dialog(int32_t x, int32_t y) {
        control.left = x;
        control.top = y;
        auto h = services();
        h.open_screen = [](void*, void*, const char* path, int32_t flag) {
            OA_CHECK(std::string_view(path) == "LoadScreen.gui" && flag == 1);
        };
        h.find_widget = [](void* p, void*, const char* name, const char*) {
            return std::string_view(name) == "AnimatedControl" ? &owner(p).control : nullptr;
        };
        h.text_object = [](void* p) { return &owner(p).text; };
        h.bind_text = [](void*, front::TextLock* text_lock) { return text_lock; };
        h.seal_text = [](void*, front::TextLock*) {};
        h.pop_text = [](void*, front::TextLock*) {};
        h.hide_cursor = [](void* p) { owner(p).hidden = true; };
        h.show_cursor = [](void* p) { owner(p).hidden = false; };
        h.finish_load_setup = [](void*, int32_t value) { OA_CHECK(value == 0); };
        h.release_buttons = [](void* p, front::LoadScreen*) { owner(p).closed = true; };
        h.step_screen = [](void* p, front::LoadScreen*) { ++owner(p).steps; };
        h.load_percent = [](void* p) { return owner(p).progress; };
        return h;
    }
};

void load_screen(const fs::path& root) {
    Frame canvas(640, 480);
    const auto path = root / "Movies" / "Gui" / "Loadscreen.bik";
    oa::AssetStore assets(root);
    for (const auto& c : seek_cases) {
        KingdomsMoviePlayer player{};
        player.bink = c.player_handle;
        LoadMovie animation{assets, canvas};
        animation.storage.movie.frame = 6;
        animation.gui_bink_goto_frame(player, c.frame);
        OA_CHECK(
            animation.storage.movie.frame ==
            (c.call_count ? seek_calls[c.first_call].arguments[1].offset : 6)
        );
    }
    for (const auto& c : refresh_cases) {
        save(path, clip(c.clip_count));
        Loading owner{{assets, canvas, c.cache != 0}};
        const auto h = owner.dialog(static_cast<int32_t>(c.player_left), c.player_top);
        front::LoadScreen screen{};
        OA_CHECK(front::ui_build_load_screen(screen, h) == &screen);
        OA_CHECK(screen.movie.bink != 0);
        owner.gui_bink_goto_frame(screen.movie, c.clip_frame);
        OA_CHECK(owner.reader.decode(c.clip_frame - 1, owner.picture) == bink::Error::none);
        screen.movie.spare = c.player_spare;
        // A cached draw retains the current image even if its bytes have changed.
        owner.picture.pixels[0] = 255;
        h.step_movie(h.context, &screen.movie);
        const auto calls = std::span(refresh_calls).subspan(c.first_call, c.call_count);
        const bool decoded = std::ranges::any_of(calls, [](const auto& call) {
            return call.called == refresh_calls_decode;
        });
        OA_CHECK(canvas.pixels()[19 * canvas.stride() + 13] == (decoded ? 608 : 639));
        OA_CHECK(owner.storage.movie.frame == refresh_changes[c.first_change].value);
        front::ui_close_load_screen(screen, h);
    }
    // Clip the eight-pixel picture at each edge, preserving the row padding.
    save(path, clip(2));
    for (const int origin : {-9, -4, 4, 8, 10}) {
        Frame small(8, 8, 12);
        oa::AssetStore current(root);
        Loading owner{{current, small}};
        const auto h = owner.dialog(origin, origin);
        front::LoadScreen screen{};
        OA_CHECK(front::ui_build_load_screen(screen, h) == &screen);
        OA_CHECK(front::ui_present_load_movie_frame(screen, h) == 1);
        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 12; ++col) {
                const bool visible = (origin == -4 && row < 4 && col < 4) ||
                                     (origin == 4 && row >= 4 && col >= 4 && col < 8);
                OA_CHECK(small.pixels()[row * small.stride() + col] == (visible ? 608 : 0));
            }
        }
        front::ui_close_load_screen(screen, h);
    }
    for (const auto& c : loading_cases) {
        fs::remove(path);
        if (c.screen_frames)
            save(path, clip(c.screen_frames));
        oa::AssetStore current(root);
        Loading owner{{current, canvas}};
        const auto h = owner.dialog(13, 19);
        front::LoadScreen screen{};
        OA_CHECK(front::ui_build_load_screen(screen, h) == &screen);
        OA_CHECK(owner.hidden);
        OA_CHECK(screen.movie_frames == static_cast<int32_t>(c.screen_frames));
        int64_t next = 0;
        for (const auto& call : std::span(loading_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == loading_calls_percent)
                owner.progress = static_cast<int32_t>(call.result.offset);
            if (call.called == loading_calls_show)
                next = call.arguments[1].offset;
        }
        canvas.fill(0);
        OA_CHECK(front::ui_present_load_movie_frame(screen, h) == 1);
        OA_CHECK(owner.steps == 1);
        OA_CHECK(owner.storage.movie.frame == next);
        for (int y = 0; y < 30; ++y)
            for (int x = 0; x < 24; ++x) {
                const bool inside = x >= 13 && x < 21 && y >= 19 && y < 27;
                OA_CHECK(canvas.pixels()[y * canvas.stride() + x] == (next && inside ? 608 : 0));
            }
        if (next) {
            OA_CHECK(front::ui_present_load_movie_frame(screen, h) == 1);
            OA_CHECK(owner.picture.index + 1 == next);
        }
        front::ui_close_load_screen(screen, h);
        OA_CHECK(!owner.hidden && owner.closed);
        OA_CHECK(screen.movie.bink == 0 && screen.movie.surface == 0 && screen.movie.pixels == 0);
        OA_CHECK(
            owner.storage.pixels.empty() && owner.bytes.empty() && owner.picture.pixels.empty()
        );
    }
}

/// A film of the installation, its length from the file's header, and the
/// canvas at three pictures.
struct WholeFilm {
    std::string_view path{};
    uint32_t frames{};
    uint32_t pictures[3]{};
    uint32_t sums[3]{};
};

constexpr const char* film_points[] = {"a quarter in", "middle", "last shown"};

// The frame counts are the files' own. A film never shows its last frame, so
// the last picture shown is the one before it. The sums are of the canvas
// the window was handed for that picture.
constexpr WholeFilm whole_films[] = {
    {video::intro_movie, 1593, {398, 796, 1591}, {534943952u, 2512147939u, 3053477317u}},
    {"Movies\\Aramon.bik", 105, {26, 52, 103}, {3365747801u, 4125362837u, 171514309u}},
};

/// Plays the intro and a campaign's side movie to the end with no key pressed.
void whole_films_play_to_the_end(const oa::AssetStore& assets) {
    for (const auto& film : whole_films) {
        Window w;
        w.frame = Frame(640, 480);
        w.watched.assign(std::begin(film.pictures), std::end(film.pictures));
        MovieScreens screens{assets, w.player, w.frame, w.hooks()};
        const int32_t result = screens.video_play_bink(film.path);
        std::printf(
            "%.*s: result %d, %zu of %u frames shown\n",
            static_cast<int>(film.path.size()),
            film.path.data(),
            result,
            w.pictures.size(),
            film.frames
        );
        OA_CHECK(result == OA_KINGDOMS_MOVIE_PLAYED);
        OA_CHECK(w.player.result == OA_KINGDOMS_MOVIE_PLAYED);
        OA_CHECK(w.pictures.size() + 1 == film.frames);
        for (size_t i = 0; i < w.pictures.size(); ++i)
            OA_CHECK(w.pictures[i] == i);
        // Nothing cleared the screen, and the player was released.
        OA_CHECK(std::ranges::count(w.actions, playback_calls_clear) == 0);
        OA_CHECK(w.playing == (std::vector<bool>{true, false}));
        OA_CHECK(w.player.bink == 0 && w.player.locked == 0);
        OA_CHECK(w.sums.size() == std::size(film.sums));
        for (size_t i = 0; i < w.sums.size() && i < std::size(film.sums); ++i) {
            std::printf(
                "  %s picture %u: canvas sum %u\n", film_points[i], film.pictures[i], w.sums[i]
            );
            OA_CHECK(w.sums[i] == film.sums[i]);
        }
    }
}

void installed(const fs::path& directory) {
    oa::AssetStore assets(oa::test::require_kingdoms_game_directory("Kingdoms cinematics"));
    assets.discover(oa::kingdoms_discovery_plan());
    Window w;
    w.frame = Frame(640, 480);
    MovieScreens screens{assets, w.player, w.frame, w.hooks()};

    struct Film {
        const char* id;
        std::string_view path;
    };

    const Film films[] = {
        {"x_logo_movie", logo_movie},
        {"x_credits_movie", video::credits_movie},
        {"x_mission_movie", "Movies\\Aramon.bik"},
        {"x_victory_movie", video::victory_movie},
        {"x_post_credits_movie", video::post_credits_movie},
        {"x_ftui_movie", first_time_movie}
    };
    for (const auto& film : films) {
        const size_t frames = directory.empty() ? 2 : 61;
        w.events.assign(frames, Event::idle);
        w.events.push_back(Event::system_key);
        w.polls = 0;
        w.pictures.clear();
        OA_CHECK(screens.video_play_bink(film.path) == 2);
        OA_CHECK(w.pictures.size() == frames);
        if (w.pictures.empty())
            continue;
        for (size_t i = 0; i < w.pictures.size(); ++i)
            OA_CHECK(w.pictures[i] == i);
        OA_CHECK(w.shown.back() == film.path);
        oa::test::capture_kingdoms_frame(
            directory, film.id, w.shown.back(), w.pictures.back(), w.visible
        );
    }
    OA_CHECK(w.has_sound);
    whole_films_play_to_the_end(assets);
    mission(assets, mission_cases[0]);
    mission(assets, mission_cases[1]);
    // Exercise the installed decoder over the same four updates as the app.
    Loading owner{{assets, w.frame}};
    const auto hooks = owner.dialog(168, 46);
    front::LoadScreen screen{};
    OA_CHECK(front::ui_build_load_screen(screen, hooks) == &screen);
    OA_CHECK(screen.movie_frames == 234);
    int64_t requested = 1;
    for (const auto& load : loading_cases) {
        if (load.screen_frames != 234)
            continue;
        const int64_t current = requested;
        for (const auto& call :
             std::span(loading_calls).subspan(load.first_call, load.call_count)) {
            if (call.called == loading_calls_percent)
                owner.progress = static_cast<int32_t>(call.result.offset);
            if (call.called == loading_calls_show)
                requested = call.arguments[1].offset;
        }
        OA_CHECK(front::ui_present_load_movie_frame(screen, hooks) == 1);
        OA_CHECK(owner.picture.index + 1 == current);
        OA_CHECK(owner.storage.movie.frame == requested);
    }
    front::ui_close_load_screen(screen, hooks);
    OA_CHECK(owner.closed && !owner.hidden && owner.storage.pixels.empty());
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed(
            argc == 4 && std::string_view(argv[2]) == "--capture" ? fs::path(argv[3]) : fs::path{}
        );
    else {
        const auto root = oa::test::make_scratch_directory("kingdoms-movies");
        playback(root);
        placement(root);
        waiting_and_failure(root);
        campaign_start(root);
        menu_and_ending(root);
#if defined(__unix__) || defined(__APPLE__)
        missing_menu_service(root);
#endif
        first_time(root);
        load_screen(root);
        fs::remove_all(root);
    }
    return oa::test::check_exit_status();
}
