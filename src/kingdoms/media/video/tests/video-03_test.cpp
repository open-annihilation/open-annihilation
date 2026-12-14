// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/media/video.hpp"
#include "oa/kingdoms/ui/frontend/movie_player.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <new>
#include <string_view>

#ifdef OA_VIDEO_CHECK_FREE
namespace {
void* outstanding_surface{};
}

extern "C" void __real_free(void* data);

extern "C" void __wrap_free(void* data) {
    if (data == outstanding_surface)
        outstanding_surface = nullptr;
    __real_free(data);
}
#endif

namespace {
bool fail_array{};
}

/// Simulates a failed image or player reservation in the owning store.
void* operator new[](std::size_t bytes) {
    if (fail_array) {
        fail_array = false;
        throw std::bad_alloc{};
    }
    if (auto* data = std::malloc(bytes ? bytes : 1))
        return data;
    throw std::bad_alloc{};
}

void operator delete[](void* data) noexcept {
    std::free(data);
}

void operator delete[](void* data, std::size_t) noexcept {
    std::free(data);
}

namespace {
using namespace oa::kingdoms::media::video;
using oa::kingdoms::KingdomsMoviePlayer;
using oa::kingdoms::oa_ref32;

// Reference cases, generated: set hwxrtmwnvm, 2 cases. Do not edit by hand.
enum AllocateBuffer : int8_t { allocate_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllocateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AllocateCase {
    uint32_t game_slot{};
    AllocateRef match{};
    /// Index into allocate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into allocate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AllocateCase allocate_cases[] = {
    {77u, {allocate_game, 0}, 0, 1, 0, 1},
    {77u, {allocate_game, 0}, 1, 1, 1, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AllocateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AllocateChange allocate_changes[] = {
    {allocate_game, 95844, 0x00},
    {allocate_game, 95844, 0x2f},
};

enum AllocateCalled : uint8_t { allocate_calls_reserve, allocate_calls_init };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllocateCall {
    AllocateCalled called{};
    uint8_t argument_count{};
    AllocateRef arguments[1]{};
    AllocateRef result{};
};

inline constexpr AllocateCall allocate_calls[] = {
    {allocate_calls_reserve, 1, {{-1, 28}}, {-1, 0}},
    {allocate_calls_reserve, 1, {{-1, 28}}, {-1, 47}},
    {allocate_calls_init, 1, {{-1, 47}}, {-1, 47}},
};

// End of reference cases hwxrtmwnvm.
// Reference cases, generated: set ykxrzjsksp, 5 cases. Do not edit by hand.
enum CloseMovieBuffer : int8_t { close_movie_movie, close_movie_driver, close_movie_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseMovieRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseMovieCase {
    CloseMovieRef arg_movie{};
    uint32_t movie_bink{};
    uint32_t movie_pixels{};
    uint32_t movie_surface{};
    uint32_t movie_locked{};
    uint32_t movie_pitch{};
    uint32_t movie_spare{};
    uint32_t movie_result{};
    CloseMovieRef driver_ops{};
    uint32_t ops_release{};
    uint32_t close_fn{};
    /// Index into close_movie_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_movie_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseMovieCase close_movie_cases[] = {
    {{close_movie_movie, 0},
     47u,
     34u,
     9u,
     124u,
     88u,
     16u,
     2u,
     {close_movie_ops, 0},
     6005728u,
     6006240u,
     0,
     3,
     0,
     7},
    {{close_movie_movie, 0},
     0u,
     0u,
     0u,
     124u,
     88u,
     16u,
     2u,
     {close_movie_ops, 0},
     6005728u,
     6006240u,
     3,
     0,
     7,
     0},
    {{close_movie_movie, 0},
     47u,
     0u,
     0u,
     124u,
     88u,
     16u,
     2u,
     {close_movie_ops, 0},
     6005728u,
     6006240u,
     3,
     1,
     7,
     1},
    {{close_movie_movie, 0},
     0u,
     34u,
     0u,
     124u,
     88u,
     16u,
     2u,
     {close_movie_ops, 0},
     6005728u,
     6006240u,
     4,
     1,
     8,
     1},
    {{close_movie_movie, 0},
     0u,
     0u,
     9u,
     124u,
     88u,
     16u,
     2u,
     {close_movie_ops, 0},
     6005728u,
     6006240u,
     5,
     1,
     9,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseMovieChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseMovieChange close_movie_changes[] = {
    {close_movie_movie, 0, 0x00},
    {close_movie_movie, 4, 0x00},
    {close_movie_movie, 8, 0x00},
    {close_movie_movie, 0, 0x00},
    {close_movie_movie, 4, 0x00},
    {close_movie_movie, 8, 0x00},
};

enum CloseMovieCalled : uint8_t {
    close_movie_calls_close,
    close_movie_calls_get,
    close_movie_calls_enter,
    close_movie_calls_release,
    close_movie_calls_leave,
    close_movie_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseMovieCall {
    CloseMovieCalled called{};
    uint8_t argument_count{};
    CloseMovieRef arguments[2]{};
    CloseMovieRef result{};
};

inline constexpr CloseMovieCall close_movie_calls[] = {
    {close_movie_calls_close, 1, {{-1, 47}}, {-1, 0}},
    {close_movie_calls_get, 0, {}, {-1, 39}},
    {close_movie_calls_enter, 1, {{-1, 39}}, {close_movie_driver, 0}},
    {close_movie_calls_release, 2, {{close_movie_driver, 0}, {close_movie_movie, 8}}, {-1, 0}},
    {close_movie_calls_get, 0, {}, {-1, 39}},
    {close_movie_calls_leave, 1, {{-1, 39}}, {-1, 0}},
    {close_movie_calls_free, 1, {{-1, 34}}, {-1, 0}},
    {close_movie_calls_close, 1, {{-1, 47}}, {-1, 0}},
    {close_movie_calls_free, 1, {{-1, 34}}, {-1, 0}},
    {close_movie_calls_get, 0, {}, {-1, 39}},
    {close_movie_calls_enter, 1, {{-1, 39}}, {close_movie_driver, 0}},
    {close_movie_calls_release, 2, {{close_movie_driver, 0}, {close_movie_movie, 8}}, {-1, 0}},
    {close_movie_calls_get, 0, {}, {-1, 39}},
    {close_movie_calls_leave, 1, {{-1, 39}}, {-1, 0}},
};

// End of reference cases ykxrzjsksp.
// Reference cases, generated: set pwkwvgtsxw, 2 cases. Do not edit by hand.
enum DestroyBuffer : int8_t { destroy_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyCase {
    uint32_t game_slot{};
    DestroyRef match{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyCase destroy_cases[] = {
    {0u, {destroy_game, 0}, 0, 0},
    {47u, {destroy_game, 0}, 0, 2},
};

enum DestroyCalled : uint8_t { destroy_calls_close, destroy_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyCall {
    DestroyCalled called{};
    uint8_t argument_count{};
    DestroyRef arguments[1]{};
    DestroyRef result{};
};

inline constexpr DestroyCall destroy_calls[] = {
    {destroy_calls_close, 1, {{-1, 47}}, {-1, 0}},
    {destroy_calls_free, 1, {{-1, 47}}, {-1, 0}},
};

// End of reference cases pwkwvgtsxw.
// Reference cases, generated: set whymgyqjty, 6 cases. Do not edit by hand.
enum DrawBuffer : int8_t { draw_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawCase {
    DrawRef arg_screen{};
    uint32_t screen_cursor{};
    uint32_t screen_stop{};
    uint32_t screen_enabled{};
    uint32_t screen_saved[3]{};
    uint32_t screen_alpha{};
    uint32_t screen_old_x{};
    uint32_t screen_old_y{};
    uint32_t screen_buttons{};
    uint32_t self_fn{};
    uint32_t priority_fn{};
    uint32_t swap_fn{};
    uint32_t wait_fn{};
    uint32_t wake_fn{};
    uint32_t sleep_fn{};
    uint32_t owner{};
    uint32_t event{};
    bool owner_written{};
    uint32_t owner_after{};
    /// Index into draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawCase draw_cases[] = {
    {{draw_screen, 0},
     0u,
     9u,
     0u,
     {0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     6004736u,
     6004752u,
     6004768u,
     6004784u,
     6004800u,
     6004816u,
     0u,
     99u,
     false,
     0,
     0,
     1,
     0,
     2},
    {{draw_screen, 0},
     9u,
     0u,
     1u,
     {11u, 22u, 33u},
     63u,
     2u,
     1u,
     109u,
     6004736u,
     6004752u,
     6004768u,
     6004784u,
     6004800u,
     6004816u,
     0u,
     99u,
     false,
     0,
     1,
     4,
     2,
     13},
    {{draw_screen, 0},
     0u,
     0u,
     1u,
     {11u, 22u, 33u},
     63u,
     2u,
     1u,
     109u,
     6004736u,
     6004752u,
     6004768u,
     6004784u,
     6004800u,
     6004816u,
     1297044819u,
     99u,
     false,
     0,
     5,
     0,
     15,
     8},
    {{draw_screen, 0},
     1u,
     0u,
     1u,
     {11u, 22u, 33u},
     63u,
     2u,
     1u,
     109u,
     6004736u,
     6004752u,
     6004768u,
     6004784u,
     6004800u,
     6004816u,
     23u,
     99u,
     true,
     0u,
     5,
     4,
     23,
     15},
    {{draw_screen, 0},
     0u,
     0u,
     1u,
     {11u, 22u, 33u},
     63u,
     2u,
     1u,
     109u,
     6004736u,
     6004752u,
     6004768u,
     6004784u,
     6004800u,
     6004816u,
     0u,
     99u,
     false,
     0,
     9,
     0,
     38,
     10},
    {{draw_screen, 0},
     7u,
     0u,
     1u,
     {11u, 22u, 33u},
     63u,
     2u,
     1u,
     109u,
     6004736u,
     6004752u,
     6004768u,
     6004784u,
     6004800u,
     6004816u,
     1297044819u,
     99u,
     false,
     0,
     9,
     4,
     48,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DrawChange draw_changes[] = {
    {draw_screen, 296, 0x00},
    {draw_screen, 232, 0x01},
    {draw_screen, 236, 0x02},
    {draw_screen, 264, 0x01},
    {draw_screen, 268, 0x02},
    {draw_screen, 232, 0x01},
    {draw_screen, 236, 0x02},
    {draw_screen, 264, 0x01},
    {draw_screen, 268, 0x02},
    {draw_screen, 232, 0x01},
    {draw_screen, 236, 0x02},
    {draw_screen, 264, 0x01},
    {draw_screen, 268, 0x02},
};

enum DrawCalled : uint8_t {
    draw_calls_self,
    draw_calls_priority,
    draw_calls_exchange,
    draw_calls_wait,
    draw_calls_wake,
    draw_calls_sleep,
    draw_calls_draw,
    draw_calls_time,
    draw_calls_convert
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawCall {
    DrawCalled called{};
    uint8_t argument_count{};
    DrawRef arguments[2]{};
    DrawRef result{};
};

inline constexpr DrawCall draw_calls[] = {
    {draw_calls_self, 0, {}, {-1, 19}},
    {draw_calls_priority, 2, {{-1, 19}, {-1, 2}}, {-1, 0}},
    {draw_calls_self, 0, {}, {-1, 19}},
    {draw_calls_priority, 2, {{-1, 19}, {-1, 2}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 4294966296}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 1297044819}}, {-1, 0}},
    {draw_calls_draw, 1, {{draw_screen, 0}}, {-1, 0}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {draw_calls_wake, 1, {{-1, 99}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 1002}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 1005}},
    {draw_calls_sleep, 1, {{-1, 28}}, {-1, 0}},
    {draw_calls_self, 0, {}, {-1, 19}},
    {draw_calls_priority, 2, {{-1, 19}, {-1, 2}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 4294966796}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 1297044819}}, {-1, 1297044819}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 533}},
    {draw_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {draw_calls_self, 0, {}, {-1, 19}},
    {draw_calls_priority, 2, {{-1, 19}, {-1, 2}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 4294967096}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 1297044819}}, {-1, 23}},
    {draw_calls_wait, 2, {{-1, 99}, {-1, 4294967295}}, {-1, 0}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 1297044819}}, {-1, 0}},
    {draw_calls_draw, 1, {{draw_screen, 0}}, {-1, 0}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 1297044819}},
    {draw_calls_wake, 1, {{-1, 99}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 232}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 235}},
    {draw_calls_sleep, 1, {{-1, 4294967294}}, {-1, 0}},
    {draw_calls_self, 0, {}, {-1, 19}},
    {draw_calls_priority, 2, {{-1, 19}, {-1, 2}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 4294967176}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 1297044819}}, {-1, 0}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {draw_calls_wake, 1, {{-1, 99}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 189}},
    {draw_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {draw_calls_self, 0, {}, {-1, 19}},
    {draw_calls_priority, 2, {{-1, 19}, {-1, 2}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 4294967186}},
    {draw_calls_exchange, 2, {{-3, 0}, {-1, 1297044819}}, {-1, 1297044819}},
    {draw_calls_draw, 1, {{draw_screen, 0}}, {-1, 0}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 114}},
    {draw_calls_time, 0, {}, {-1, 0}},
    {draw_calls_convert, 0, {}, {-1, 118}},
    {draw_calls_sleep, 1, {{-1, 25}}, {-1, 0}},
};

// End of reference cases whymgyqjty.
// Reference cases, generated: set yjvkkhkthg, 2 cases. Do not edit by hand.
enum HeightBuffer : int8_t { height_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HeightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HeightCase {
    uint32_t screen_width{};
    uint32_t screen_height{};
    HeightRef active{};
    uint32_t result{};
};

inline constexpr HeightCase height_cases[] = {
    {1920u, 1080u, {height_screen, 0}, 1080u},
    {4294967295u, 0u, {height_screen, 0}, 0u},
};

// End of reference cases yjvkkhkthg.
// Reference cases, generated: set szmmqqjyty, 7 cases. Do not edit by hand.
enum InitBuffer : int8_t { init_screen, init_title };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InitCase {
    InitRef arg_screen{};
    InitRef arg_title{};
    uint32_t screen_width{};
    uint32_t screen_height{};
    uint16_t screen_modes{};
    uint32_t screen_flags{};
    uint32_t screen_pointer[6]{};
    uint32_t screen_first{};
    uint32_t screen_second{};
    uint32_t screen_third{};
    uint32_t screen_elapsed{};
    uint32_t screen_frames{};
    uint32_t screen_rate{};
    uint32_t screen_tail{};
    uint32_t screen_ready{};
    uint32_t screen_shade{};
    uint32_t screen_light{};
    uint32_t screen_alpha{};
    uint32_t screen_gray{};
    uint32_t screen_blue{};
    uint8_t screen_caption[8]{};
    uint8_t title_text[128]{};
    uint32_t memory_fn{};
    uint32_t trails_fn{};
    InitRef active{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    uint32_t result{};
    /// Index into init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InitCase init_cases[] = {
    {{init_screen, 0},
     {init_title, 0},
     960u,
     510u,
     65503u,
     2779054112u,
     {12u, 13u, 14u, 15u, 16u, 17u},
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     {90u, 90u, 90u, 90u, 90u, 90u, 90u, 90u},
     {65u, 66u, 67u, 68u, 69u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6004736u,
     6004752u,
     {-1, 0},
     6006240u,
     6005728u,
     1u,
     0,
     45,
     0,
     13},
    {{init_screen, 0},
     {init_title, 0},
     960u,
     510u,
     64u,
     127u,
     {12u, 13u, 14u, 15u, 16u, 17u},
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     {90u, 90u, 90u, 90u, 90u, 90u, 90u, 90u},
     {65u, 66u, 67u, 68u, 69u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6004736u,
     6004752u,
     {-1, 0},
     6006240u,
     6005728u,
     1u,
     45,
     42,
     13,
     8},
    {{init_screen, 0},
     {init_title, 0},
     960u,
     510u,
     9u,
     98u,
     {12u, 13u, 14u, 15u, 16u, 17u},
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     {90u, 90u, 90u, 90u, 90u, 90u, 90u, 90u},
     {65u, 66u, 67u, 68u, 69u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6004736u,
     6004752u,
     {-1, 0},
     6006240u,
     6005728u,
     1u,
     87,
     44,
     21,
     10},
    {{init_screen, 0},
     {init_title, 0},
     960u,
     510u,
     20u,
     163u,
     {12u, 13u, 14u, 15u, 16u, 17u},
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     {90u, 90u, 90u, 90u, 90u, 90u, 90u, 90u},
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u, 83u,
      84u, 85u, 86u, 87u, 88u, 89u, 90u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u,
      77u, 78u, 79u, 80u, 81u, 82u, 83u, 84u, 85u, 86u, 87u, 88u, 89u, 90u, 65u, 66u, 67u, 68u, 69u,
      70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u, 83u, 84u, 85u, 86u, 87u, 88u,
      89u, 90u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u,
      82u, 83u, 84u, 85u, 86u, 87u, 88u, 89u, 90u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u,
      75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u, 83u, 84u, 85u, 86u, 87u, 0u},
     6004736u,
     6004752u,
     {-1, 0},
     6006240u,
     6005728u,
     1u,
     131,
     164,
     31,
     10},
    {{init_screen, 0},
     {init_title, 0},
     960u,
     510u,
     2u,
     63u,
     {12u, 13u, 14u, 15u, 16u, 17u},
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     {90u, 90u, 90u, 90u, 90u, 90u, 90u, 90u},
     {65u, 66u, 67u, 68u, 69u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6004736u,
     6004752u,
     {-1, 0},
     6006240u,
     6005728u,
     1u,
     295,
     42,
     41,
     9},
    {{init_screen, 0},
     {init_title, 0},
     960u,
     510u,
     1u,
     0u,
     {12u, 13u, 14u, 15u, 16u, 17u},
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     {90u, 90u, 90u, 90u, 90u, 90u, 90u, 90u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6004736u,
     6004752u,
     {-1, 0},
     6006240u,
     6005728u,
     1u,
     337,
     38,
     50,
     9},
    {{init_screen, 0},
     {init_title, 0},
     960u,
     510u,
     31u,
     0u,
     {12u, 13u, 14u, 15u, 16u, 17u},
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     {90u, 90u, 90u, 90u, 90u, 90u, 90u, 90u},
     {65u, 66u, 67u, 68u, 69u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6004736u,
     6004752u,
     {-1, 0},
     6006240u,
     6005728u,
     1u,
     375,
     45,
     59,
     13},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InitChange init_changes[] = {
    {init_screen, 0, 0x00},    {init_screen, 4, 0x00},    {init_screen, 8, 0x00},
    {init_screen, 36, 0x20},   {init_screen, 40, 0x1f},   {init_screen, 44, 0x21},
    {init_screen, 48, 0x22},   {init_screen, 52, 0x23},   {init_screen, 56, 0xc0},
    {init_screen, 57, 0x03},   {init_screen, 60, 0xfe},   {init_screen, 61, 0x01},
    {init_screen, 64, 0x00},   {init_screen, 76, 0x03},   {init_screen, 80, 0x1f},
    {init_screen, 84, 0x1e},   {init_screen, 216, 0x14},  {init_screen, 220, 0x04},
    {init_screen, 232, 0x00},  {init_screen, 236, 0x00},  {init_screen, 240, 0x00},
    {init_screen, 244, 0x00},  {init_screen, 248, 0x00},  {init_screen, 252, 0x00},
    {init_screen, 256, 0x01},  {init_screen, 272, 0x0b},  {init_screen, 276, 0x16},
    {init_screen, 280, 0x21},  {init_screen, 300, 0x00},  {init_screen, 304, 0xe2},
    {init_screen, 305, 0x04},  {init_screen, 308, 0x00},  {init_screen, 312, 0x00},
    {init_screen, 358, 0x41},  {init_screen, 359, 0x42},  {init_screen, 360, 0x43},
    {init_screen, 361, 0x44},  {init_screen, 362, 0x45},  {init_screen, 363, 0x00},
    {init_screen, 1514, 0x15}, {init_screen, 1518, 0xb1}, {init_screen, 1519, 0x68},
    {init_screen, 1520, 0xde}, {init_screen, 1521, 0x3a}, {init_screen, 1522, 0x00},
    {init_screen, 0, 0x00},    {init_screen, 4, 0x00},    {init_screen, 8, 0x00},
    {init_screen, 40, 0x00},   {init_screen, 44, 0x00},   {init_screen, 56, 0xc0},
    {init_screen, 57, 0x03},   {init_screen, 60, 0xfe},   {init_screen, 61, 0x01},
    {init_screen, 64, 0x00},   {init_screen, 76, 0x03},   {init_screen, 80, 0x40},
    {init_screen, 84, 0x1e},   {init_screen, 216, 0x14},  {init_screen, 220, 0x04},
    {init_screen, 232, 0x00},  {init_screen, 236, 0x00},  {init_screen, 240, 0x00},
    {init_screen, 244, 0x00},  {init_screen, 248, 0x00},  {init_screen, 252, 0x00},
    {init_screen, 256, 0x01},  {init_screen, 272, 0x0b},  {init_screen, 276, 0x16},
    {init_screen, 280, 0x21},  {init_screen, 300, 0x00},  {init_screen, 304, 0xe2},
    {init_screen, 305, 0x04},  {init_screen, 308, 0x00},  {init_screen, 312, 0x00},
    {init_screen, 358, 0x41},  {init_screen, 359, 0x42},  {init_screen, 360, 0x43},
    {init_screen, 361, 0x44},  {init_screen, 362, 0x45},  {init_screen, 363, 0x00},
    {init_screen, 1514, 0x15}, {init_screen, 1518, 0xb1}, {init_screen, 1519, 0x68},
    {init_screen, 1520, 0xde}, {init_screen, 1521, 0x3a}, {init_screen, 1522, 0x00},
    {init_screen, 0, 0x00},    {init_screen, 4, 0x00},    {init_screen, 8, 0x00},
    {init_screen, 36, 0x1f},   {init_screen, 40, 0x00},   {init_screen, 44, 0x00},
    {init_screen, 48, 0x20},   {init_screen, 56, 0xc0},   {init_screen, 57, 0x03},
    {init_screen, 60, 0xfe},   {init_screen, 61, 0x01},   {init_screen, 64, 0x00},
    {init_screen, 76, 0x03},   {init_screen, 80, 0x49},   {init_screen, 84, 0x1e},
    {init_screen, 216, 0x14},  {init_screen, 220, 0x04},  {init_screen, 232, 0x00},
    {init_screen, 236, 0x00},  {init_screen, 240, 0x00},  {init_screen, 244, 0x00},
    {init_screen, 248, 0x00},  {init_screen, 252, 0x00},  {init_screen, 256, 0x01},
    {init_screen, 272, 0x0b},  {init_screen, 276, 0x16},  {init_screen, 280, 0x21},
    {init_screen, 300, 0x00},  {init_screen, 304, 0xe2},  {init_screen, 305, 0x04},
    {init_screen, 308, 0x00},  {init_screen, 312, 0x00},  {init_screen, 358, 0x41},
    {init_screen, 359, 0x42},  {init_screen, 360, 0x43},  {init_screen, 361, 0x44},
    {init_screen, 362, 0x45},  {init_screen, 363, 0x00},  {init_screen, 1514, 0x15},
    {init_screen, 1518, 0xb1}, {init_screen, 1519, 0x68}, {init_screen, 1520, 0xde},
    {init_screen, 1521, 0x3a}, {init_screen, 1522, 0x00}, {init_screen, 0, 0x00},
    {init_screen, 4, 0x00},    {init_screen, 8, 0x00},    {init_screen, 40, 0x00},
    {init_screen, 44, 0x1f},   {init_screen, 52, 0x20},   {init_screen, 56, 0xc0},
    {init_screen, 57, 0x03},   {init_screen, 60, 0xfe},   {init_screen, 61, 0x01},
    {init_screen, 64, 0x00},   {init_screen, 76, 0x03},   {init_screen, 80, 0x94},
    {init_screen, 84, 0x1e},   {init_screen, 216, 0x14},  {init_screen, 220, 0x04},
    {init_screen, 232, 0x00},  {init_screen, 236, 0x00},  {init_screen, 240, 0x00},
    {init_screen, 244, 0x00},  {init_screen, 248, 0x00},  {init_screen, 252, 0x00},
    {init_screen, 256, 0x01},  {init_screen, 272, 0x0b},  {init_screen, 276, 0x16},
    {init_screen, 280, 0x21},  {init_screen, 300, 0x00},  {init_screen, 304, 0xe2},
    {init_screen, 305, 0x04},  {init_screen, 308, 0x00},  {init_screen, 312, 0x00},
    {init_screen, 358, 0x41},  {init_screen, 359, 0x42},  {init_screen, 360, 0x43},
    {init_screen, 361, 0x44},  {init_screen, 362, 0x45},  {init_screen, 363, 0x46},
    {init_screen, 364, 0x47},  {init_screen, 365, 0x48},  {init_screen, 366, 0x49},
    {init_screen, 367, 0x4a},  {init_screen, 368, 0x4b},  {init_screen, 369, 0x4c},
    {init_screen, 370, 0x4d},  {init_screen, 371, 0x4e},  {init_screen, 372, 0x4f},
    {init_screen, 373, 0x50},  {init_screen, 374, 0x51},  {init_screen, 375, 0x52},
    {init_screen, 376, 0x53},  {init_screen, 377, 0x54},  {init_screen, 378, 0x55},
    {init_screen, 379, 0x56},  {init_screen, 380, 0x57},  {init_screen, 381, 0x58},
    {init_screen, 382, 0x59},  {init_screen, 383, 0x5a},  {init_screen, 384, 0x41},
    {init_screen, 385, 0x42},  {init_screen, 386, 0x43},  {init_screen, 387, 0x44},
    {init_screen, 388, 0x45},  {init_screen, 389, 0x46},  {init_screen, 390, 0x47},
    {init_screen, 391, 0x48},  {init_screen, 392, 0x49},  {init_screen, 393, 0x4a},
    {init_screen, 394, 0x4b},  {init_screen, 395, 0x4c},  {init_screen, 396, 0x4d},
    {init_screen, 397, 0x4e},  {init_screen, 398, 0x4f},  {init_screen, 399, 0x50},
    {init_screen, 400, 0x51},  {init_screen, 401, 0x52},  {init_screen, 402, 0x53},
    {init_screen, 403, 0x54},  {init_screen, 404, 0x55},  {init_screen, 405, 0x56},
    {init_screen, 406, 0x57},  {init_screen, 407, 0x58},  {init_screen, 408, 0x59},
    {init_screen, 409, 0x5a},  {init_screen, 410, 0x41},  {init_screen, 411, 0x42},
    {init_screen, 412, 0x43},  {init_screen, 413, 0x44},  {init_screen, 414, 0x45},
    {init_screen, 415, 0x46},  {init_screen, 416, 0x47},  {init_screen, 417, 0x48},
    {init_screen, 418, 0x49},  {init_screen, 419, 0x4a},  {init_screen, 420, 0x4b},
    {init_screen, 421, 0x4c},  {init_screen, 422, 0x4d},  {init_screen, 423, 0x4e},
    {init_screen, 424, 0x4f},  {init_screen, 425, 0x50},  {init_screen, 426, 0x51},
    {init_screen, 427, 0x52},  {init_screen, 428, 0x53},  {init_screen, 429, 0x54},
    {init_screen, 430, 0x55},  {init_screen, 431, 0x56},  {init_screen, 432, 0x57},
    {init_screen, 433, 0x58},  {init_screen, 434, 0x59},  {init_screen, 435, 0x5a},
    {init_screen, 436, 0x41},  {init_screen, 437, 0x42},  {init_screen, 438, 0x43},
    {init_screen, 439, 0x44},  {init_screen, 440, 0x45},  {init_screen, 441, 0x46},
    {init_screen, 442, 0x47},  {init_screen, 443, 0x48},  {init_screen, 444, 0x49},
    {init_screen, 445, 0x4a},  {init_screen, 446, 0x4b},  {init_screen, 447, 0x4c},
    {init_screen, 448, 0x4d},  {init_screen, 449, 0x4e},  {init_screen, 450, 0x4f},
    {init_screen, 451, 0x50},  {init_screen, 452, 0x51},  {init_screen, 453, 0x52},
    {init_screen, 454, 0x53},  {init_screen, 455, 0x54},  {init_screen, 456, 0x55},
    {init_screen, 457, 0x56},  {init_screen, 458, 0x57},  {init_screen, 459, 0x58},
    {init_screen, 460, 0x59},  {init_screen, 461, 0x5a},  {init_screen, 462, 0x41},
    {init_screen, 463, 0x42},  {init_screen, 464, 0x43},  {init_screen, 465, 0x44},
    {init_screen, 466, 0x45},  {init_screen, 467, 0x46},  {init_screen, 468, 0x47},
    {init_screen, 469, 0x48},  {init_screen, 470, 0x49},  {init_screen, 471, 0x4a},
    {init_screen, 472, 0x4b},  {init_screen, 473, 0x4c},  {init_screen, 474, 0x4d},
    {init_screen, 475, 0x4e},  {init_screen, 476, 0x4f},  {init_screen, 477, 0x50},
    {init_screen, 478, 0x51},  {init_screen, 479, 0x52},  {init_screen, 480, 0x53},
    {init_screen, 481, 0x54},  {init_screen, 482, 0x55},  {init_screen, 483, 0x56},
    {init_screen, 484, 0x57},  {init_screen, 1514, 0x15}, {init_screen, 1518, 0xb1},
    {init_screen, 1519, 0x68}, {init_screen, 1520, 0xde}, {init_screen, 1521, 0x3a},
    {init_screen, 1522, 0x00}, {init_screen, 0, 0x00},    {init_screen, 4, 0x00},
    {init_screen, 8, 0x00},    {init_screen, 40, 0x1f},   {init_screen, 44, 0x00},
    {init_screen, 56, 0xc0},   {init_screen, 57, 0x03},   {init_screen, 60, 0xfe},
    {init_screen, 61, 0x01},   {init_screen, 64, 0x00},   {init_screen, 76, 0x03},
    {init_screen, 80, 0x02},   {init_screen, 84, 0x1e},   {init_screen, 216, 0x14},
    {init_screen, 220, 0x04},  {init_screen, 232, 0x00},  {init_screen, 236, 0x00},
    {init_screen, 240, 0x00},  {init_screen, 244, 0x00},  {init_screen, 248, 0x00},
    {init_screen, 252, 0x00},  {init_screen, 256, 0x01},  {init_screen, 272, 0x0b},
    {init_screen, 276, 0x16},  {init_screen, 280, 0x21},  {init_screen, 300, 0x00},
    {init_screen, 304, 0xe2},  {init_screen, 305, 0x04},  {init_screen, 308, 0x00},
    {init_screen, 312, 0x00},  {init_screen, 358, 0x41},  {init_screen, 359, 0x42},
    {init_screen, 360, 0x43},  {init_screen, 361, 0x44},  {init_screen, 362, 0x45},
    {init_screen, 363, 0x00},  {init_screen, 1514, 0x15}, {init_screen, 1518, 0xb1},
    {init_screen, 1519, 0x68}, {init_screen, 1520, 0xde}, {init_screen, 1521, 0x3a},
    {init_screen, 1522, 0x00}, {init_screen, 0, 0x00},    {init_screen, 4, 0x00},
    {init_screen, 8, 0x00},    {init_screen, 36, 0x1f},   {init_screen, 40, 0x00},
    {init_screen, 44, 0x00},   {init_screen, 56, 0xc0},   {init_screen, 57, 0x03},
    {init_screen, 60, 0xfe},   {init_screen, 61, 0x01},   {init_screen, 64, 0x00},
    {init_screen, 76, 0x03},   {init_screen, 80, 0x01},   {init_screen, 84, 0x1e},
    {init_screen, 216, 0x14},  {init_screen, 220, 0x04},  {init_screen, 232, 0x00},
    {init_screen, 236, 0x00},  {init_screen, 240, 0x00},  {init_screen, 244, 0x00},
    {init_screen, 248, 0x00},  {init_screen, 252, 0x00},  {init_screen, 256, 0x01},
    {init_screen, 272, 0x0b},  {init_screen, 276, 0x16},  {init_screen, 280, 0x21},
    {init_screen, 300, 0x00},  {init_screen, 304, 0xe2},  {init_screen, 305, 0x04},
    {init_screen, 308, 0x00},  {init_screen, 312, 0x00},  {init_screen, 358, 0x00},
    {init_screen, 1514, 0x15}, {init_screen, 1518, 0xb1}, {init_screen, 1519, 0x68},
    {init_screen, 1520, 0xde}, {init_screen, 1521, 0x3a}, {init_screen, 1522, 0x00},
    {init_screen, 0, 0x00},    {init_screen, 4, 0x00},    {init_screen, 8, 0x00},
    {init_screen, 36, 0x1f},   {init_screen, 40, 0x00},   {init_screen, 44, 0x20},
    {init_screen, 48, 0x21},   {init_screen, 52, 0x22},   {init_screen, 56, 0xc0},
    {init_screen, 57, 0x03},   {init_screen, 60, 0xfe},   {init_screen, 61, 0x01},
    {init_screen, 64, 0x00},   {init_screen, 76, 0x03},   {init_screen, 80, 0x1f},
    {init_screen, 84, 0x1e},   {init_screen, 216, 0x14},  {init_screen, 220, 0x04},
    {init_screen, 232, 0x00},  {init_screen, 236, 0x00},  {init_screen, 240, 0x00},
    {init_screen, 244, 0x00},  {init_screen, 248, 0x00},  {init_screen, 252, 0x00},
    {init_screen, 256, 0x01},  {init_screen, 272, 0x0b},  {init_screen, 276, 0x16},
    {init_screen, 280, 0x21},  {init_screen, 300, 0x00},  {init_screen, 304, 0xe2},
    {init_screen, 305, 0x04},  {init_screen, 308, 0x00},  {init_screen, 312, 0x00},
    {init_screen, 358, 0x41},  {init_screen, 359, 0x42},  {init_screen, 360, 0x43},
    {init_screen, 361, 0x44},  {init_screen, 362, 0x45},  {init_screen, 363, 0x00},
    {init_screen, 1514, 0x15}, {init_screen, 1518, 0xb1}, {init_screen, 1519, 0x68},
    {init_screen, 1520, 0xde}, {init_screen, 1521, 0x3a}, {init_screen, 1522, 0x00},
};

enum InitCalled : uint8_t {
    init_calls_memory,
    init_calls_trails,
    init_calls_frequency,
    init_calls_counter,
    init_calls_keys,
    init_calls_mouse,
    init_calls_search,
    init_calls_table
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitCall {
    InitCalled called{};
    uint8_t argument_count{};
    InitRef arguments[4]{};
    InitRef result{};
};

inline constexpr InitCall init_calls[] = {
    {init_calls_memory, 1, {{-2, 0}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 94}, {-1, 0}, {init_screen, 76}, {-1, 1}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {init_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_keys, 1, {{-1, 30}}, {-1, 0}},
    {init_calls_mouse, 2, {{-1, 20}, {-1, 0}}, {-1, 0}},
    {init_calls_search, 1, {{init_screen, 0}}, {-1, 0}},
    {init_calls_table, 2, {{-3, 0}, {-1, 8192}}, {-1, 31}},
    {init_calls_table, 2, {{-3, 0}, {-1, 65536}}, {-1, 32}},
    {init_calls_table, 2, {{-3, 0}, {-1, 8192}}, {-1, 33}},
    {init_calls_table, 2, {{-3, 0}, {-1, 256}}, {-1, 34}},
    {init_calls_table, 2, {{-3, 0}, {-1, 256}}, {-1, 35}},
    {init_calls_memory, 1, {{-2, 0}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 94}, {-1, 0}, {init_screen, 76}, {-1, 1}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {init_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_keys, 1, {{-1, 30}}, {-1, 0}},
    {init_calls_mouse, 2, {{-1, 20}, {-1, 0}}, {-1, 0}},
    {init_calls_search, 1, {{init_screen, 0}}, {-1, 0}},
    {init_calls_memory, 1, {{-2, 0}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 94}, {-1, 0}, {init_screen, 76}, {-1, 1}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {init_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_keys, 1, {{-1, 30}}, {-1, 0}},
    {init_calls_mouse, 2, {{-1, 20}, {-1, 0}}, {-1, 0}},
    {init_calls_search, 1, {{init_screen, 0}}, {-1, 0}},
    {init_calls_table, 2, {{-3, 0}, {-1, 65536}}, {-1, 31}},
    {init_calls_table, 2, {{-3, 0}, {-1, 256}}, {-1, 32}},
    {init_calls_memory, 1, {{-2, 0}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 94}, {-1, 0}, {init_screen, 76}, {-1, 1}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {init_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_keys, 1, {{-1, 30}}, {-1, 0}},
    {init_calls_mouse, 2, {{-1, 20}, {-1, 0}}, {-1, 0}},
    {init_calls_search, 1, {{init_screen, 0}}, {-1, 0}},
    {init_calls_table, 2, {{-3, 0}, {-1, 8192}}, {-1, 31}},
    {init_calls_table, 2, {{-3, 0}, {-1, 256}}, {-1, 32}},
    {init_calls_memory, 1, {{-2, 0}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 94}, {-1, 0}, {init_screen, 76}, {-1, 1}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {init_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_keys, 1, {{-1, 30}}, {-1, 0}},
    {init_calls_mouse, 2, {{-1, 20}, {-1, 0}}, {-1, 0}},
    {init_calls_search, 1, {{init_screen, 0}}, {-1, 0}},
    {init_calls_table, 2, {{-3, 0}, {-1, 8192}}, {-1, 31}},
    {init_calls_memory, 1, {{-2, 0}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 94}, {-1, 0}, {init_screen, 76}, {-1, 1}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {init_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_keys, 1, {{-1, 30}}, {-1, 0}},
    {init_calls_mouse, 2, {{-1, 20}, {-1, 0}}, {-1, 0}},
    {init_calls_search, 1, {{init_screen, 0}}, {-1, 0}},
    {init_calls_table, 2, {{-3, 0}, {-1, 65536}}, {-1, 31}},
    {init_calls_memory, 1, {{-2, 0}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 94}, {-1, 0}, {init_screen, 76}, {-1, 1}}, {-1, 0}},
    {init_calls_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {init_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {init_calls_keys, 1, {{-1, 30}}, {-1, 0}},
    {init_calls_mouse, 2, {{-1, 20}, {-1, 0}}, {-1, 0}},
    {init_calls_search, 1, {{init_screen, 0}}, {-1, 0}},
    {init_calls_table, 2, {{-3, 0}, {-1, 8192}}, {-1, 0}},
    {init_calls_table, 2, {{-3, 0}, {-1, 65536}}, {-1, 31}},
    {init_calls_table, 2, {{-3, 0}, {-1, 8192}}, {-1, 32}},
    {init_calls_table, 2, {{-3, 0}, {-1, 256}}, {-1, 33}},
    {init_calls_table, 2, {{-3, 0}, {-1, 256}}, {-1, 34}},
};

// End of reference cases szmmqqjyty.
// Reference cases, generated: set rjvjyjxtgn, 1 case. Do not edit by hand.
enum MoveBuffer : int8_t {
    move_screen,
    move_icon,
    move_backing,
    move_capture,
    move_composed,
    move_frame,
    move_ink,
    move_background,
    move_fresh,
    move_mixed
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveCase {
    MoveRef arg_screen{};
    MoveRef screen_picture{};
    uint32_t screen_enabled{};
    uint32_t screen_old_x{};
    uint32_t screen_old_y{};
    MoveRef screen_back{};
    MoveRef screen_capture{};
    MoveRef screen_composed{};
    MoveRef icon_data{};
    uint16_t icon_width{};
    uint16_t icon_height{};
    MoveRef backing_pixels{};
    uint32_t backing_size[3]{};
    MoveRef capture_pixels{};
    uint32_t capture_size[3]{};
    MoveRef composed_pixels{};
    uint32_t composed_size[3]{};
    uint8_t frame_pixels[16]{};
    uint8_t ink_pixel{};
    uint8_t background_pixel{};
    uint8_t fresh_pixel{};
    uint8_t mixed_pixel{};
    uint32_t self_fn{};
    uint32_t priority_fn{};
    uint32_t swap_fn{};
    uint32_t wait_fn{};
    uint32_t wake_fn{};
    uint32_t sleep_fn{};
    uint32_t owner{};
    uint32_t event{};
    bool owner_written{};
    uint32_t owner_after{};
    /// Index into move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveCase move_cases[] = {
    {{move_screen, 0},
     {move_icon, 0},
     1u,
     2u,
     1u,
     {move_backing, 0},
     {move_capture, 0},
     {move_composed, 0},
     {move_ink, 0},
     1u,
     1u,
     {move_background, 0},
     {1u, 1u, 1u},
     {move_fresh, 0},
     {1u, 1u, 1u},
     {move_mixed, 0},
     {1u, 1u, 1u},
     {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u},
     87u,
     55u,
     42u,
     43u,
     6004736u,
     6004752u,
     6004768u,
     6004784u,
     6004800u,
     6004816u,
     0u,
     99u,
     false,
     0,
     0,
     9,
     0,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveChange move_changes[] = {
    {move_screen, 232, 0x01},
    {move_screen, 236, 0x02},
    {move_screen, 264, 0x01},
    {move_screen, 268, 0x02},
    {move_frame, 6, 0x37},
    {move_frame, 9, 0x57},
    {move_background, 0, 0x13},
    {move_fresh, 0, 0x13},
    {move_mixed, 0, 0x57},
};

enum MoveCalled : uint8_t {
    move_calls_self,
    move_calls_priority,
    move_calls_exchange,
    move_calls_wait,
    move_calls_wake,
    move_calls_sleep,
    move_calls_time,
    move_calls_convert,
    move_calls_begin,
    move_calls_position,
    move_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveCall {
    MoveCalled called{};
    uint8_t argument_count{};
    MoveRef arguments[3]{};
    MoveRef result{};
};

inline constexpr MoveCall move_calls[] = {
    {move_calls_self, 0, {}, {-1, 19}},
    {move_calls_priority, 2, {{-1, 19}, {-1, 2}}, {-1, 0}},
    {move_calls_time, 0, {}, {-1, 0}},
    {move_calls_convert, 0, {}, {-1, 4294966296}},
    {move_calls_exchange, 2, {{-3, 0}, {-1, 1297044819}}, {-1, 0}},
    {move_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {move_calls_position, 2, {{move_screen, 232}, {move_screen, 236}}, {-1, 0}},
    {move_calls_finish, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {move_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {move_calls_wake, 1, {{-1, 99}}, {-1, 0}},
    {move_calls_time, 0, {}, {-1, 0}},
    {move_calls_convert, 0, {}, {-1, 1002}},
    {move_calls_time, 0, {}, {-1, 0}},
    {move_calls_convert, 0, {}, {-1, 1005}},
    {move_calls_sleep, 1, {{-1, 28}}, {-1, 0}},
};

// End of reference cases rjvjyjxtgn.
// Reference cases, generated: set nwnsjwmykg, 3 cases. Do not edit by hand.
enum PauseBuffer : int8_t { pause_movie };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PauseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PauseCase {
    PauseRef arg_movie{};
    uint32_t state{};
    uint32_t movie_bink{};
    uint32_t movie_pixels{};
    uint32_t movie_surface{};
    uint32_t movie_locked{};
    uint32_t movie_pitch{};
    uint32_t movie_spare{};
    uint32_t movie_result{};
    uint32_t pause_fn{};
    /// Index into pause_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PauseCase pause_cases[] = {
    {{pause_movie, 0}, 0u, 47u, 0u, 0u, 0u, 0u, 0u, 0u, 6006240u, 0, 1},
    {{pause_movie, 0}, 257u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6006240u, 1, 1},
    {{pause_movie, 0}, 1u, 89u, 0u, 0u, 0u, 0u, 0u, 0u, 6006240u, 2, 1},
};

enum PauseCalled : uint8_t { pause_calls_pause };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PauseCall {
    PauseCalled called{};
    uint8_t argument_count{};
    PauseRef arguments[2]{};
    PauseRef result{};
};

inline constexpr PauseCall pause_calls[] = {
    {pause_calls_pause, 2, {{-1, 47}, {-1, 0}}, {-1, 0}},
    {pause_calls_pause, 2, {{-1, 0}, {-1, 257}}, {-1, 0}},
    {pause_calls_pause, 2, {{-1, 89}, {-1, 1}}, {-1, 0}},
};

// End of reference cases nwnsjwmykg.
// Reference cases, generated: set yjmhqxytwq, 2 cases. Do not edit by hand.
enum RateBuffer : int8_t { rate_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RateCase {
    uint32_t screen_elapsed{};
    uint32_t screen_last{};
    uint32_t screen_frames{};
    uint32_t screen_rate{};
    RateRef active{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    uint32_t result{};
    /// Index into rate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RateCase rate_cases[] = {
    {0u, 250u, 10u, 29u, {rate_screen, 0}, 6006240u, 6005728u, 29u, 0, 5, 0, 2},
    {0u, 249u, 41u, 29u, {rate_screen, 0}, 6006240u, 6005728u, 42u, 5, 5, 2, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RateChange rate_changes[] = {
    {rate_screen, 300, 0xe8},
    {rate_screen, 301, 0x03},
    {rate_screen, 304, 0xe2},
    {rate_screen, 305, 0x04},
    {rate_screen, 308, 0x0b},
    {rate_screen, 300, 0x01},
    {rate_screen, 304, 0xe2},
    {rate_screen, 305, 0x04},
    {rate_screen, 308, 0x00},
    {rate_screen, 312, 0x2a},
};

enum RateCalled : uint8_t { rate_calls_frequency, rate_calls_counter };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RateCall {
    RateCalled called{};
    uint8_t argument_count{};
    RateRef arguments[1]{};
    RateRef result{};
};

inline constexpr RateCall rate_calls[] = {
    {rate_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {rate_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {rate_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {rate_calls_counter, 1, {{-2, 0}}, {-1, 1}},
};

// End of reference cases yjmhqxytwq.
// Reference cases, generated: set thnrqtsjrr, 3 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    uint32_t screen_queue{};
    uint32_t screen_thread{};
    uint32_t screen_saved[3]{};
    ReleaseRef active{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {0u, 1u, {11u, 22u, 33u}, {release_screen, 0}, 0, 0, 0, 0},
    {4u, 0u, {11u, 22u, 33u}, {release_screen, 0}, 0, 1, 0, 4},
    {4u, 1u, {11u, 22u, 33u}, {release_screen, 0}, 1, 2, 4, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseChange release_changes[] = {
    {release_screen, 220, 0x00},
    {release_screen, 220, 0x00},
    {release_screen, 284, 0x00},
};

enum ReleaseCalled : uint8_t { release_calls_wait, release_calls_image, release_calls_queue };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[1]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_image, 1, {{-1, 33}}, {-1, 0}},
    {release_calls_image, 1, {{-1, 22}}, {-1, 0}},
    {release_calls_image, 1, {{-1, 11}}, {-1, 0}},
    {release_calls_queue, 1, {{-1, 4}}, {-1, 0}},
    {release_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {release_calls_image, 1, {{-1, 33}}, {-1, 0}},
    {release_calls_image, 1, {{-1, 22}}, {-1, 0}},
    {release_calls_image, 1, {{-1, 11}}, {-1, 0}},
    {release_calls_queue, 1, {{-1, 4}}, {-1, 0}},
};

// End of reference cases thnrqtsjrr.
// Reference cases, generated: set hnqkgzpnzt, 1 case. Do not edit by hand.
enum ResetBuffer : int8_t { reset_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ResetCase {
    uint32_t screen_scale{};
    ResetRef active{};
    uint32_t count{};
    uint32_t last{};
    uint32_t period0{};
    uint32_t period1{};
    uint32_t period2{};
    uint32_t period3{};
    uint32_t period4{};
    uint32_t period5{};
    uint32_t period6{};
    uint32_t period7{};
    uint32_t period8{};
    uint32_t period9{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint32_t last_after{};
    bool period0_written{};
    uint32_t period0_after{};
    bool period1_written{};
    uint32_t period1_after{};
    bool period2_written{};
    uint32_t period2_after{};
    bool period3_written{};
    uint32_t period3_after{};
    bool period4_written{};
    uint32_t period4_after{};
    bool period5_written{};
    uint32_t period5_after{};
    bool period6_written{};
    uint32_t period6_after{};
    bool period7_written{};
    uint32_t period7_after{};
    bool period8_written{};
    uint32_t period8_after{};
    bool period9_written{};
    uint32_t period9_after{};
    /// Index into reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ResetCase reset_cases[] = {
    {2779096485u, {reset_screen, 0},
     7u,          100u,
     11u,         12u,
     13u,         14u,
     15u,         16u,
     17u,         18u,
     19u,         20u,
     6006240u,    6005728u,
     true,        0u,
     true,        3537031u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     true,        4294967295u,
     0,           2},
};

enum ResetCalled : uint8_t { reset_calls_frequency, reset_calls_counter };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ResetCall {
    ResetCalled called{};
    uint8_t argument_count{};
    ResetRef arguments[1]{};
    ResetRef result{};
};

inline constexpr ResetCall reset_calls[] = {
    {reset_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {reset_calls_counter, 1, {{-2, 0}}, {-1, 1}},
};

// End of reference cases hnqkgzpnzt.
// Reference cases, generated: set hkxnwskhqp, 6 cases. Do not edit by hand.
enum ScaleBuffer : int8_t { scale_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScaleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScaleCase {
    uint32_t screen_scale{};
    ScaleRef active{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    uint32_t result{};
    /// Index into scale_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScaleCase scale_cases[] = {
    {0u, {scale_screen, 0}, 6006240u, 6005728u, 0u, 0, 2},
    {1u, {scale_screen, 0}, 6006240u, 6005728u, 1u, 2, 2},
    {43u, {scale_screen, 0}, 6006240u, 6005728u, 53u, 4, 2},
    {1000u, {scale_screen, 0}, 6006240u, 6005728u, 1250u, 6, 2},
    {4294967295u, {scale_screen, 0}, 6006240u, 6005728u, 4294966u, 8, 2},
    {2147483663u, {scale_screen, 0}, 6006240u, 6005728u, 18u, 10, 2},
};

enum ScaleCalled : uint8_t { scale_calls_frequency, scale_calls_counter };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScaleCall {
    ScaleCalled called{};
    uint8_t argument_count{};
    ScaleRef arguments[1]{};
    ScaleRef result{};
};

inline constexpr ScaleCall scale_calls[] = {
    {scale_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {scale_calls_counter, 1, {{-2, 0}}, {-1, 1}},
};

// End of reference cases hkxnwskhqp.
// Reference cases, generated: set jvgwhqqyyv, 2 cases. Do not edit by hand.
enum SizeBuffer : int8_t { size_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SizeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SizeCase {
    uint32_t width{};
    uint32_t height{};
    SizeRef active{};
    uint32_t result{};
    /// Index into size_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SizeCase size_cases[] = {
    {1920u, 1080u, {size_screen, 0}, 1u, 0, 8},
    {4294967295u, 0u, {size_screen, 0}, 1u, 8, 8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SizeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SizeChange size_changes[] = {
    {size_screen, 56, 0x80},
    {size_screen, 57, 0x07},
    {size_screen, 58, 0x00},
    {size_screen, 59, 0x00},
    {size_screen, 60, 0x38},
    {size_screen, 61, 0x04},
    {size_screen, 62, 0x00},
    {size_screen, 63, 0x00},
    {size_screen, 56, 0xff},
    {size_screen, 57, 0xff},
    {size_screen, 58, 0xff},
    {size_screen, 59, 0xff},
    {size_screen, 60, 0x00},
    {size_screen, 61, 0x00},
    {size_screen, 62, 0x00},
    {size_screen, 63, 0x00},
};

// End of reference cases jvgwhqqyyv.
// Reference cases, generated: set yxvnvrwppx, 2 cases. Do not edit by hand.
enum SpeedBuffer : int8_t { speed_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpeedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpeedCase {
    uint32_t speed{};
    uint32_t screen_scale{};
    SpeedRef active{};
    uint32_t count{};
    uint32_t last{};
    uint32_t period0{};
    uint32_t period1{};
    uint32_t period2{};
    uint32_t period3{};
    uint32_t period4{};
    uint32_t period5{};
    uint32_t period6{};
    uint32_t period7{};
    uint32_t period8{};
    uint32_t period9{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint32_t last_after{};
    bool period0_written{};
    uint32_t period0_after{};
    bool period1_written{};
    uint32_t period1_after{};
    bool period2_written{};
    uint32_t period2_after{};
    bool period3_written{};
    uint32_t period3_after{};
    bool period4_written{};
    uint32_t period4_after{};
    bool period5_written{};
    uint32_t period5_after{};
    bool period6_written{};
    uint32_t period6_after{};
    bool period7_written{};
    uint32_t period7_after{};
    bool period8_written{};
    uint32_t period8_after{};
    bool period9_written{};
    uint32_t period9_after{};
    /// Index into speed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into speed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SpeedCase speed_cases[] = {
    {45u,         2779096485u, {speed_screen, 0},
     7u,          100u,        11u,
     12u,         13u,         14u,
     15u,         16u,         17u,
     18u,         19u,         20u,
     6006240u,    6005728u,    true,
     0u,          true,        56u,
     true,        4294967295u, true,
     4294967295u, true,        4294967295u,
     true,        4294967295u, true,
     4294967295u, true,        4294967295u,
     true,        4294967295u, true,
     4294967295u, true,        4294967295u,
     true,        4294967295u, 0,
     4,           0,           2},
    {0u,          2779096485u, {speed_screen, 0},
     7u,          100u,        11u,
     12u,         13u,         14u,
     15u,         16u,         17u,
     18u,         19u,         20u,
     6006240u,    6005728u,    true,
     0u,          true,        0u,
     true,        4294967295u, true,
     4294967295u, true,        4294967295u,
     true,        4294967295u, true,
     4294967295u, true,        4294967295u,
     true,        4294967295u, true,
     4294967295u, true,        4294967295u,
     true,        4294967295u, 4,
     4,           2,           2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpeedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SpeedChange speed_changes[] = {
    {speed_screen, 72, 0x2d},
    {speed_screen, 73, 0x00},
    {speed_screen, 74, 0x00},
    {speed_screen, 75, 0x00},
    {speed_screen, 72, 0x00},
    {speed_screen, 73, 0x00},
    {speed_screen, 74, 0x00},
    {speed_screen, 75, 0x00},
};

enum SpeedCalled : uint8_t { speed_calls_frequency, speed_calls_counter };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpeedCall {
    SpeedCalled called{};
    uint8_t argument_count{};
    SpeedRef arguments[1]{};
    SpeedRef result{};
};

inline constexpr SpeedCall speed_calls[] = {
    {speed_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {speed_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {speed_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {speed_calls_counter, 1, {{-2, 0}}, {-1, 1}},
};

// End of reference cases yxvnvrwppx.
// Reference cases, generated: set yxtntpgpvh, 2 cases. Do not edit by hand.
enum StartBuffer : int8_t { start_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartCase {
    StartRef arg_screen{};
    uint32_t screen_thread{};
    uint32_t screen_started{};
    uint32_t screen_stop{};
    uint32_t result{};
    /// Index into start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartCase start_cases[] = {
    {{start_screen, 0}, 42u, 7u, 3u, 0u, 0, 2, 0, 1},
    {{start_screen, 0}, 42u, 7u, 3u, 1u, 2, 3, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartChange start_changes[] = {
    {start_screen, 284, 0x00},
    {start_screen, 296, 0x00},
    {start_screen, 284, 0x01},
    {start_screen, 288, 0x01},
    {start_screen, 296, 0x00},
};

enum StartCalled : uint8_t { start_calls_start };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartCall {
    StartCalled called{};
    uint8_t argument_count{};
    StartRef arguments[3]{};
    StartRef result{};
};

inline constexpr StartCall start_calls[] = {
    {start_calls_start, 3, {{-3, 0}, {-1, 32768}, {start_screen, 0}}, {-1, 0}},
    {start_calls_start, 3, {{-3, 0}, {-1, 32768}, {start_screen, 0}}, {-1, 1}},
};

// End of reference cases yxtntpgpvh.
// Reference cases, generated: set wpqykxsnph, 3 cases. Do not edit by hand.
enum StopBuffer : int8_t { stop_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StopRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StopCase {
    StopRef arg_screen{};
    uint32_t screen_thread{};
    uint32_t screen_started{};
    uint32_t screen_stop{};
    uint32_t result{};
    /// Index into stop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StopCase stop_cases[] = {
    {{stop_screen, 0}, 0u, 0u, 8u, 1u, 0, 0, 0, 0},
    {{stop_screen, 0}, 1u, 0u, 0u, 0u, 0, 1, 0, 20},
    {{stop_screen, 0}, 1u, 0u, 8u, 1u, 1, 2, 20, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StopChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StopChange stop_changes[] = {
    {stop_screen, 296, 0x01},
    {stop_screen, 284, 0x00},
    {stop_screen, 296, 0x00},
};

enum StopCalled : uint8_t { stop_calls_wait };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StopCall {
    StopCalled called{};
    uint8_t argument_count{};
    StopRef arguments[1]{};
    StopRef result{};
};

inline constexpr StopCall stop_calls[] = {
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}}, {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
    {stop_calls_wait, 1, {{-1, 100}}, {-1, 0}},
};

// End of reference cases wpqykxsnph.
// Reference cases, generated: set nkrstjvhgn, 2 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TickCase {
    uint32_t count{};
    uint32_t last{};
    uint32_t fn0{};
    uint32_t arg0{};
    uint32_t period0{};
    uint32_t left0{};
    uint32_t fn1{};
    uint32_t arg1{};
    uint32_t period1{};
    uint32_t left1{};
    uint32_t fn2{};
    uint32_t arg2{};
    uint32_t period2{};
    uint32_t left2{};
    uint32_t fn3{};
    uint32_t arg3{};
    uint32_t period3{};
    uint32_t left3{};
    uint32_t fn4{};
    uint32_t arg4{};
    uint32_t period4{};
    uint32_t left4{};
    uint32_t fn5{};
    uint32_t arg5{};
    uint32_t period5{};
    uint32_t left5{};
    uint32_t fn6{};
    uint32_t arg6{};
    uint32_t period6{};
    uint32_t left6{};
    uint32_t fn7{};
    uint32_t arg7{};
    uint32_t period7{};
    uint32_t left7{};
    uint32_t fn8{};
    uint32_t arg8{};
    uint32_t period8{};
    uint32_t left8{};
    uint32_t fn9{};
    uint32_t arg9{};
    uint32_t period9{};
    uint32_t left9{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint32_t last_after{};
    bool fn0_written{};
    uint32_t fn0_after{};
    bool arg0_written{};
    uint32_t arg0_after{};
    bool period0_written{};
    uint32_t period0_after{};
    bool left0_written{};
    uint32_t left0_after{};
    bool fn1_written{};
    uint32_t fn1_after{};
    bool arg1_written{};
    uint32_t arg1_after{};
    bool period1_written{};
    uint32_t period1_after{};
    bool left1_written{};
    uint32_t left1_after{};
    bool fn2_written{};
    uint32_t fn2_after{};
    bool arg2_written{};
    uint32_t arg2_after{};
    bool period2_written{};
    uint32_t period2_after{};
    bool left2_written{};
    uint32_t left2_after{};
    bool fn3_written{};
    uint32_t fn3_after{};
    bool arg3_written{};
    uint32_t arg3_after{};
    bool period3_written{};
    uint32_t period3_after{};
    bool left3_written{};
    uint32_t left3_after{};
    bool fn4_written{};
    uint32_t fn4_after{};
    bool arg4_written{};
    uint32_t arg4_after{};
    bool period4_written{};
    uint32_t period4_after{};
    bool left4_written{};
    uint32_t left4_after{};
    bool fn5_written{};
    uint32_t fn5_after{};
    bool arg5_written{};
    uint32_t arg5_after{};
    bool period5_written{};
    uint32_t period5_after{};
    bool left5_written{};
    uint32_t left5_after{};
    bool fn6_written{};
    uint32_t fn6_after{};
    bool arg6_written{};
    uint32_t arg6_after{};
    bool period6_written{};
    uint32_t period6_after{};
    bool left6_written{};
    uint32_t left6_after{};
    bool fn7_written{};
    uint32_t fn7_after{};
    bool arg7_written{};
    uint32_t arg7_after{};
    bool period7_written{};
    uint32_t period7_after{};
    bool left7_written{};
    uint32_t left7_after{};
    bool fn8_written{};
    uint32_t fn8_after{};
    bool arg8_written{};
    uint32_t arg8_after{};
    bool period8_written{};
    uint32_t period8_after{};
    bool left8_written{};
    uint32_t left8_after{};
    bool fn9_written{};
    uint32_t fn9_after{};
    bool arg9_written{};
    uint32_t arg9_after{};
    bool period9_written{};
    uint32_t period9_after{};
    bool left9_written{};
    uint32_t left9_after{};
    /// Index into tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TickCase tick_cases[] = {
    {7u,       100u,     6006240u,    73u,         0u,       0u,       6006240u, 74u,      5u,
     5u,       6006240u, 75u,         4294967295u, 1u,       6006240u, 76u,      10u,      6u,
     6006240u, 77u,      2147483648u, 10u,         6006240u, 78u,      9u,       7u,       6006240u,
     79u,      1u,       2147483649u, 6006240u,    80u,      22u,      15u,      6006240u, 81u,
     3u,       8u,       6006240u,    82u,         43u,      4u,       false,    0,        true,
     110u,     false,    0,           false,       0,        true,     77u,      true,     77u,
     false,    0,        false,       0,           false,    0,        false,    0,        false,
     0,        false,    0,           false,       0,        false,    0,        false,    0,
     false,    0,        false,       0,           true,     1u,       false,    0,        false,
     0,        false,    0,           false,       0,        false,    0,        false,    0,
     false,    0,        true,        2u,          false,    0,        false,    0,        false,
     0,        true,     2147483644u, false,       0,        false,    0,        false,    0,
     true,     10u,      false,       0,           false,    0,        false,    0,        true,
     3u,       false,    0,           false,       0,        false,    0,        true,     43u,
     0,        5},
    {7u,    4294967294u, 6006240u, 73u, 0u,          0u,          6006240u, 74u,
     5u,    5u,          6006240u, 75u, 4294967295u, 1u,          6006240u, 76u,
     10u,   6u,          6006240u, 77u, 2147483648u, 10u,         6006240u, 78u,
     9u,    7u,          6006240u, 79u, 1u,          2147483649u, 6006240u, 80u,
     22u,   15u,         6006240u, 81u, 3u,          8u,          6006240u, 82u,
     43u,   4u,          false,    0,   true,        9u,          false,    0,
     false, 0,           true,     77u, true,        77u,         false,    0,
     false, 0,           false,    0,   false,       0,           false,    0,
     false, 0,           false,    0,   false,       0,           false,    0,
     false, 0,           false,    0,   true,        1u,          false,    0,
     false, 0,           false,    0,   false,       0,           false,    0,
     false, 0,           false,    0,   true,        2u,          false,    0,
     false, 0,           false,    0,   true,        2147483644u, false,    0,
     false, 0,           false,    0,   true,        10u,         false,    0,
     false, 0,           false,    0,   true,        3u,          false,    0,
     false, 0,           false,    0,   true,        43u,         5,        5},
};

enum TickCalled : uint8_t { tick_calls_clock, tick_calls_expire };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TickCall {
    TickCalled called{};
    uint8_t argument_count{};
    TickRef arguments[1]{};
    TickRef result{};
};

inline constexpr TickCall tick_calls[] = {
    {tick_calls_clock, 0, {}, {-1, 105}},
    {tick_calls_clock, 0, {}, {-1, 110}},
    {tick_calls_expire, 1, {{-1, 73}}, {-1, 0}},
    {tick_calls_expire, 1, {{-1, 74}}, {-1, 0}},
    {tick_calls_expire, 1, {{-1, 82}}, {-1, 0}},
    {tick_calls_clock, 0, {}, {-1, 3}},
    {tick_calls_clock, 0, {}, {-1, 9}},
    {tick_calls_expire, 1, {{-1, 73}}, {-1, 0}},
    {tick_calls_expire, 1, {{-1, 74}}, {-1, 0}},
    {tick_calls_expire, 1, {{-1, 82}}, {-1, 0}},
};

// End of reference cases nkrstjvhgn.
// Reference cases, generated: set ntshjpygpg, 3 cases. Do not edit by hand.
enum ViewBuffer : int8_t { view_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ViewCase {
    ViewRef arg_screen{};
    uint16_t screen_bits{};
    /// Index into view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ViewCase view_cases[] = {
    {{view_screen, 0}, 65535u, 0, 29},
    {{view_screen, 0}, 9635u, 29, 29},
    {{view_screen, 0}, 0u, 58, 28},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ViewChange view_changes[] = {
    {view_screen, 316, 0x00},  {view_screen, 317, 0x00},  {view_screen, 318, 0x00},
    {view_screen, 319, 0x00},  {view_screen, 320, 0x00},  {view_screen, 321, 0x00},
    {view_screen, 322, 0x00},  {view_screen, 323, 0x00},  {view_screen, 324, 0x7f},
    {view_screen, 325, 0x02},  {view_screen, 326, 0x00},  {view_screen, 327, 0x00},
    {view_screen, 328, 0xdf},  {view_screen, 329, 0x01},  {view_screen, 330, 0x00},
    {view_screen, 331, 0x00},  {view_screen, 332, 0x80},  {view_screen, 333, 0x02},
    {view_screen, 334, 0x00},  {view_screen, 335, 0x00},  {view_screen, 336, 0xe0},
    {view_screen, 337, 0x01},  {view_screen, 338, 0x00},  {view_screen, 339, 0x00},
    {view_screen, 340, 0xe0},  {view_screen, 1510, 0x00}, {view_screen, 1511, 0x00},
    {view_screen, 1512, 0x80}, {view_screen, 1513, 0x3f}, {view_screen, 316, 0x00},
    {view_screen, 317, 0x00},  {view_screen, 318, 0x00},  {view_screen, 319, 0x00},
    {view_screen, 320, 0x00},  {view_screen, 321, 0x00},  {view_screen, 322, 0x00},
    {view_screen, 323, 0x00},  {view_screen, 324, 0x7f},  {view_screen, 325, 0x02},
    {view_screen, 326, 0x00},  {view_screen, 327, 0x00},  {view_screen, 328, 0xdf},
    {view_screen, 329, 0x01},  {view_screen, 330, 0x00},  {view_screen, 331, 0x00},
    {view_screen, 332, 0x80},  {view_screen, 333, 0x02},  {view_screen, 334, 0x00},
    {view_screen, 335, 0x00},  {view_screen, 336, 0xe0},  {view_screen, 337, 0x01},
    {view_screen, 338, 0x00},  {view_screen, 339, 0x00},  {view_screen, 340, 0xa0},
    {view_screen, 1510, 0x00}, {view_screen, 1511, 0x00}, {view_screen, 1512, 0x80},
    {view_screen, 1513, 0x3f}, {view_screen, 316, 0x00},  {view_screen, 317, 0x00},
    {view_screen, 318, 0x00},  {view_screen, 319, 0x00},  {view_screen, 320, 0x00},
    {view_screen, 321, 0x00},  {view_screen, 322, 0x00},  {view_screen, 323, 0x00},
    {view_screen, 324, 0x7f},  {view_screen, 325, 0x02},  {view_screen, 326, 0x00},
    {view_screen, 327, 0x00},  {view_screen, 328, 0xdf},  {view_screen, 329, 0x01},
    {view_screen, 330, 0x00},  {view_screen, 331, 0x00},  {view_screen, 332, 0x80},
    {view_screen, 333, 0x02},  {view_screen, 334, 0x00},  {view_screen, 335, 0x00},
    {view_screen, 336, 0xe0},  {view_screen, 337, 0x01},  {view_screen, 338, 0x00},
    {view_screen, 339, 0x00},  {view_screen, 1510, 0x00}, {view_screen, 1511, 0x00},
    {view_screen, 1512, 0x80}, {view_screen, 1513, 0x3f},
};

// End of reference cases ntshjpygpg.
// Reference cases, generated: set svtgxnqwzy, 2 cases. Do not edit by hand.
enum WidthBuffer : int8_t { width_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WidthCase {
    uint32_t screen_width{};
    uint32_t screen_height{};
    WidthRef active{};
    uint32_t result{};
};

inline constexpr WidthCase width_cases[] = {
    {1920u, 1080u, {width_screen, 0}, 1920u},
    {4294967295u, 0u, {width_screen, 0}, 4294967295u},
};

// End of reference cases svtgxnqwzy.
// Reference cases, generated: set ppsmxjmvpz, 7 cases. Do not edit by hand.
enum WindowBuffer : int8_t { window_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowCase {
    WindowRef arg_screen{};
    uint32_t screen_elapsed{};
    uint32_t screen_last{};
    uint32_t screen_frames{};
    uint32_t screen_rate{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    /// Index into window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WindowCase window_cases[] = {
    {{window_screen, 0}, 0u, 250u, 10u, 29u, 6006240u, 6005728u, 0, 5, 0, 2},
    {{window_screen, 0}, 0u, 249u, 41u, 29u, 6006240u, 6005728u, 5, 5, 2, 2},
    {{window_screen, 0}, 900u, 150u, 17u, 29u, 6006240u, 6005728u, 10, 5, 4, 2},
    {{window_screen, 0}, 901u, 150u, 18u, 29u, 6006240u, 6005728u, 15, 4, 6, 2},
    {{window_screen, 0}, 5u, 1300u, 23u, 29u, 6006240u, 6005728u, 19, 7, 8, 2},
    {{window_screen, 0}, 4294967295u, 200u, 4294967295u, 29u, 6006240u, 6005728u, 26, 11, 10, 2},
    {{window_screen, 0}, 2147483647u, 1249u, 27u, 29u, 6006240u, 6005728u, 37, 6, 12, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WindowChange window_changes[] = {
    {window_screen, 300, 0xe8}, {window_screen, 301, 0x03}, {window_screen, 304, 0xe2},
    {window_screen, 305, 0x04}, {window_screen, 308, 0x0b}, {window_screen, 300, 0x01},
    {window_screen, 304, 0xe2}, {window_screen, 305, 0x04}, {window_screen, 308, 0x00},
    {window_screen, 312, 0x2a}, {window_screen, 300, 0xe8}, {window_screen, 304, 0xe2},
    {window_screen, 305, 0x04}, {window_screen, 308, 0x00}, {window_screen, 312, 0x12},
    {window_screen, 300, 0xe8}, {window_screen, 304, 0xe2}, {window_screen, 305, 0x04},
    {window_screen, 308, 0x13}, {window_screen, 300, 0xd3}, {window_screen, 301, 0xff},
    {window_screen, 302, 0xff}, {window_screen, 303, 0xff}, {window_screen, 304, 0xe2},
    {window_screen, 305, 0x04}, {window_screen, 308, 0x18}, {window_screen, 300, 0x31},
    {window_screen, 301, 0x00}, {window_screen, 302, 0x00}, {window_screen, 303, 0x00},
    {window_screen, 304, 0xe2}, {window_screen, 305, 0x04}, {window_screen, 308, 0x00},
    {window_screen, 309, 0x00}, {window_screen, 310, 0x00}, {window_screen, 311, 0x00},
    {window_screen, 312, 0x00}, {window_screen, 300, 0x00}, {window_screen, 301, 0x00},
    {window_screen, 302, 0x00}, {window_screen, 303, 0x80}, {window_screen, 304, 0xe2},
    {window_screen, 308, 0x1c},
};

enum WindowCalled : uint8_t { window_calls_frequency, window_calls_counter };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowCall {
    WindowCalled called{};
    uint8_t argument_count{};
    WindowRef arguments[1]{};
    WindowRef result{};
};

inline constexpr WindowCall window_calls[] = {
    {window_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {window_calls_counter, 1, {{-2, 0}}, {-1, 1}},
};
// End of reference cases ppsmxjmvpz.

/// Replays changes over a copy, including unchanged bytes in the comparison.
template <typename Record, typename Sample, typename Change>
void check_bytes(
    const Record& before, const Record& after, const Sample& sample, const Change* changes
) {
    std::array<uint8_t, sizeof(Record)> expected{};
    std::memcpy(expected.data(), &before, sizeof before);
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        OA_CHECK(change.buffer == 0);
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::memcmp(expected.data(), &after, sizeof after) == 0);
}

template <typename Call>
struct ExpectedCalls {
    const Call* next{};
    const Call* end{};

    template <typename Sample>
    ExpectedCalls(const Sample& s, const Call* calls)
        : next(calls + s.first_call), end(next + s.call_count) {}

    const Call& take(int kind) {
        OA_CHECK(next < end);
        if (next >= end)
            std::abort();
        const auto& call = *next++;
        OA_CHECK(call.called == kind);
        return call;
    }

    void done() const { OA_CHECK(next == end); }
};

/// The two counter queries supply one platform time sample.
template <typename Call>
double counter_sample(void* ptr) {
    auto& calls = *static_cast<ExpectedCalls<Call>*>(ptr);
    const auto& frequency = calls.take(0);
    const auto& counter = calls.take(1);
    OA_CHECK(frequency.result.offset == 1 && counter.result.offset == 1);
    return 5121.0 / 4096.0;
}

template <typename Call>
ClockHooks clock_for(ExpectedCalls<Call>& calls) {
    return {&calls, counter_sample<Call>};
}

void view_and_size() {
    for (const auto& s : view_cases) {
        Display display{};
        std::memset(static_cast<void*>(&display), 0xa5, sizeof display);
        display.state.view_flags = s.screen_bits;
        auto before = display;
        video_reset_view_640x480(display.state);
        check_bytes(before, display, s, view_changes);
    }
    for (std::size_t i = 0; i < std::size(size_cases); ++i) {
        const auto& s = size_cases[i];
        Display display{};
        std::memset(static_cast<void*>(&display), 0xa5, sizeof display);
        auto before = display;
        OA_CHECK(video_store_display_size(display.state, s.width, s.height) == s.result);
        check_bytes(before, display, s, size_changes);
        OA_CHECK(display.state.width == width_cases[i].result);
        OA_CHECK(display.state.height == height_cases[i].result);
    }
}

template <typename Sample>
Display frame_inputs(const Sample& s) {
    Display display{};
    display.state.elapsed_ms = s.screen_elapsed;
    display.state.last_ms = s.screen_last;
    display.state.frames = s.screen_frames;
    display.state.frame_rate = s.screen_rate;
    return display;
}

void frames() {
    for (const auto& s : window_cases) {
        auto display = frame_inputs(s);
        auto before = display;
        ExpectedCalls calls(s, window_calls);
        video_frame_rate_window(display.state, clock_for(calls));
        calls.done();
        check_bytes(before, display, s, window_changes);
    }
    for (const auto& s : rate_cases) {
        auto display = frame_inputs(s);
        auto before = display;
        ExpectedCalls calls(s, rate_calls);
        OA_CHECK(video_frame_rate(display.state, clock_for(calls)) == s.result);
        calls.done();
        check_bytes(before, display, s, rate_changes);
    }
}

template <typename Sample>
Countdowns reset_inputs(const Sample& s) {
    Countdowns timers{};
    timers.count = s.count;
    timers.last = s.last;
    const uint32_t periods[] = {
        s.period0,
        s.period1,
        s.period2,
        s.period3,
        s.period4,
        s.period5,
        s.period6,
        s.period7,
        s.period8,
        s.period9
    };
    for (uint32_t i = 0; i < 10; ++i)
        timers.slots[i] = {
            51 + i, 61 + i, static_cast<int32_t>(periods[i]), static_cast<int32_t>(71 + i)
        };
    return timers;
}

template <typename Sample>
void check_reset(const Sample& s, const Countdowns& timers) {
    OA_CHECK(timers.count == s.count_after);
    OA_CHECK(timers.last == s.last_after);
    const uint32_t periods[] = {
        s.period0_after,
        s.period1_after,
        s.period2_after,
        s.period3_after,
        s.period4_after,
        s.period5_after,
        s.period6_after,
        s.period7_after,
        s.period8_after,
        s.period9_after
    };
    for (uint32_t i = 0; i < 10; ++i) {
        const auto& slot = timers.slots[i];
        OA_CHECK(slot.callback == 51 + i && slot.argument == 61 + i);
        OA_CHECK(static_cast<uint32_t>(slot.period) == periods[i]);
        OA_CHECK(slot.remaining == static_cast<int32_t>(71 + i));
    }
}

void clocks() {
    for (const auto& s : scale_cases) {
        ExpectedCalls calls(s, scale_calls);
        DisplayTables d{};
        d.time_scale = s.screen_scale;
        OA_CHECK(video_scale_display_clock(d, clock_for(calls)) == s.result);
        calls.done();
    }
    for (const auto& s : reset_cases) {
        ExpectedCalls calls(s, reset_calls);
        DisplayTables d{};
        d.time_scale = s.screen_scale;
        auto timers = reset_inputs(s);
        video_reset_countdowns(d, timers, clock_for(calls));
        calls.done();
        check_reset(s, timers);
    }
    for (const auto& s : speed_cases) {
        ExpectedCalls calls(s, speed_calls);
        Display display{};
        std::memset(static_cast<void*>(&display), 0xa5, sizeof display);
        auto before = display;
        auto timers = reset_inputs(s);
        video_set_time_scale(display.state, s.speed, timers, clock_for(calls));
        calls.done();
        check_bytes(before, display, s, speed_changes);
        check_reset(s, timers);
    }
}

struct TickRun {
    ExpectedCalls<TickCall> calls;
    Countdowns timers{};
    const TickCase& sample;
};

double tick_time(void* ptr) {
    auto& run = *static_cast<TickRun*>(ptr);
    const auto& call = run.calls.take(tick_calls_clock);
    return (static_cast<double>(call.result.offset) + 0.25) / 1000.0;
}

void expire(void* ptr, oa_ref32 callback, uint32_t argument) {
    auto& run = *static_cast<TickRun*>(ptr);
    const auto& call = run.calls.take(tick_calls_expire);
    OA_CHECK(callback == run.sample.fn0);
    OA_CHECK(argument == call.arguments[0].offset);
    OA_CHECK(run.timers.last == run.sample.last_after);
    run.timers.slots[0].period = 77;
}

void ticks() {
    for (const auto& s : tick_cases) {
        TickRun run{{s, tick_calls}, {}, s};
        DisplayTables display{};
        display.time_scale = 1000;
        auto& timers = run.timers;
        timers.count = s.count;
        timers.last = s.last;
        const uint32_t periods[] = {
            s.period0,
            s.period1,
            s.period2,
            s.period3,
            s.period4,
            s.period5,
            s.period6,
            s.period7,
            s.period8,
            s.period9
        };
        const uint32_t left[] = {
            s.left0, s.left1, s.left2, s.left3, s.left4, s.left5, s.left6, s.left7, s.left8, s.left9
        };
        const uint32_t args[] = {
            s.arg0, s.arg1, s.arg2, s.arg3, s.arg4, s.arg5, s.arg6, s.arg7, s.arg8, s.arg9
        };
        const oa_ref32 callbacks[] = {
            s.fn0, s.fn1, s.fn2, s.fn3, s.fn4, s.fn5, s.fn6, s.fn7, s.fn8, s.fn9
        };
        for (uint32_t i = 0; i < 10; ++i)
            timers.slots[i] = {
                callbacks[i],
                args[i],
                static_cast<int32_t>(periods[i]),
                static_cast<int32_t>(left[i])
            };
        video_tick_countdowns(display, timers, {&run, tick_time, expire});
        run.calls.done();
        OA_CHECK(timers.count == s.count && timers.last == s.last_after);
        const uint32_t remaining[] = {
            s.left0_written ? s.left0_after : s.left0,
            s.left1_written ? s.left1_after : s.left1,
            s.left2_written ? s.left2_after : s.left2,
            s.left3_written ? s.left3_after : s.left3,
            s.left4_written ? s.left4_after : s.left4,
            s.left5_written ? s.left5_after : s.left5,
            s.left6_written ? s.left6_after : s.left6,
            s.left7_written ? s.left7_after : s.left7,
            s.left8_written ? s.left8_after : s.left8,
            s.left9_written ? s.left9_after : s.left9
        };
        for (uint32_t i = 0; i < 10; ++i) {
            const auto& slot = timers.slots[i];
            OA_CHECK(slot.callback == callbacks[i] && slot.argument == args[i]);
            OA_CHECK(static_cast<uint32_t>(slot.period) == (i == 0 ? s.period0_after : periods[i]));
            OA_CHECK(static_cast<uint32_t>(slot.remaining) == remaining[i]);
        }
    }
}

/// Fills earlier references with live blocks so the next allocation has the requested slot.
void occupy(ImageBuffers& buffers, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i)
        OA_CHECK(buffers.allocate(1) == i + 1);
}

struct Setup {
    ExpectedCalls<InitCall> calls;
    Display* active{};
    Display& display;
    uint32_t initial_flags{};
};

uint32_t memory(void* ptr, uint32_t length) {
    auto& setup = *static_cast<Setup*>(ptr);
    OA_CHECK(setup.active == &setup.display);
    OA_CHECK(length == 32);
    OA_CHECK(setup.calls.take(init_calls_memory).arguments[0].buffer == -2);
    return 987654321;
}

void trails(void* ptr, uint32_t action, uint32_t count, DisplayTables* display, uint32_t profile) {
    auto& setup = *static_cast<Setup*>(ptr);
    const auto& call = setup.calls.take(init_calls_trails);
    OA_CHECK(action == call.arguments[0].offset);
    OA_CHECK(count == call.arguments[1].offset);
    OA_CHECK(profile == call.arguments[3].offset);
    if (call.arguments[2].buffer == init_screen) {
        OA_CHECK(display == &setup.display.state);
        OA_CHECK(call.arguments[2].offset == offsetof(DisplayTables, mouse_trails));
        display->mouse_trails = 3;
    } else
        OA_CHECK(display == nullptr);
}

double setup_time(void* ptr) {
    auto& calls = static_cast<Setup*>(ptr)->calls;
    calls.take(init_calls_frequency);
    calls.take(init_calls_counter);
    return 5121.0 / 4096.0;
}

void keys(void* ptr, DisplayTables& display, uint32_t count) {
    auto& setup = *static_cast<Setup*>(ptr);
    OA_CHECK(&display == &setup.display.state);
    OA_CHECK(count == setup.calls.take(init_calls_keys).arguments[0].offset);
    OA_CHECK(display.colour_flags == (setup.initial_flags & ~32u));
    display.key_capacity = count;
    display.key_read = display.key_write = 0;
}

void mouse(void* ptr, DisplayTables& display, uint32_t count, uint32_t worker) {
    auto& setup = *static_cast<Setup*>(ptr);
    OA_CHECK(&display == &setup.display.state);
    const auto& call = setup.calls.take(init_calls_mouse);
    OA_CHECK(count == call.arguments[0].offset && worker == call.arguments[1].offset);
    display.mouse_capacity = count;
    display.mouse_events = 4;
    display.mouse_read = display.mouse_write = 0;
    display.cursor = 0;
    display.saved_cursor[0] = 11;
    display.saved_cursor[1] = 22;
    display.saved_cursor[2] = 33;
    display.hide_count = 1;
    display.cursor_enabled = display.cursor_started = display.stop_cursor = display.cursor_thread =
        0;
}

void search(void* ptr, DisplayTables& display) {
    auto& setup = *static_cast<Setup*>(ptr);
    OA_CHECK(setup.calls.take(init_calls_search).arguments[0].buffer == init_screen);
    OA_CHECK(&display == &setup.display.state);
    display.mounted_files = 21;
    fail_array = setup.calls.next != setup.calls.end && setup.calls.next->result.offset == 0;
}

void initialize_case(const InitCase& s, std::string_view title) {
    Display display{};
    auto& d = display.state;
    d.view_width = s.screen_width;
    d.view_height = s.screen_height;
    d.view_flags = s.screen_modes;
    d.colour_flags = s.screen_flags;
    std::memcpy(&d.mouse, s.screen_pointer, sizeof s.screen_pointer);
    d.startup_words[0] = s.screen_first;
    d.startup_words[1] = s.screen_second;
    d.startup_words[2] = s.screen_third;
    d.elapsed_ms = s.screen_elapsed;
    d.frames = s.screen_frames;
    d.frame_rate = s.screen_rate;
    display.startup_tail = s.screen_tail;
    d.surface_ready = s.screen_ready;
    d.shade = s.screen_shade;
    d.light = s.screen_light;
    d.alpha = s.screen_alpha;
    d.gray = s.screen_gray;
    d.blue = s.screen_blue;
    std::memcpy(d.caption, s.screen_caption, sizeof s.screen_caption);
    auto before = display;
    Setup setup{{s, init_calls}, nullptr, display, s.screen_flags};
    ImageBuffers buffers;
    occupy(buffers, 30);
    const DisplayHooks hooks{&setup, memory, trails, keys, mouse, search};
    OA_CHECK(
        video_init_display(setup.active, display, title, buffers, {&setup, setup_time}, hooks) ==
        s.result
    );
    OA_CHECK(!fail_array);
    fail_array = false;
    check_bytes(before, display, s, init_changes);
    while (setup.calls.next != setup.calls.end) {
        const auto& call = setup.calls.take(init_calls_table);
        if (call.result.offset) {
            const auto ref = static_cast<oa_ref32>(call.result.offset);
            OA_CHECK(
                buffers.bytes(ref).size() == static_cast<std::size_t>(call.arguments[1].offset)
            );
        }
    }
}

void initialize() {
    for (const auto& s : init_cases) {
        const std::string_view title(reinterpret_cast<const char*>(s.title_text));
        initialize_case(s, title);
        if (title.size() == 127) {
            // A longer engine title must produce the same display as the longest fitting caption.
            std::array<char, 128> longer{};
            std::copy(title.begin(), title.end(), longer.begin());
            longer.back() = 'X';
            initialize_case(s, {longer.data(), longer.size()});
        }
    }
}

namespace render = oa::kingdoms::present::core;

struct Drawing {
    ExpectedCalls<DrawCall> calls;
    DisplayTables& display;
    CursorLock& lock;
    uint32_t samples{};
    render::Picture picture{1, 1};
    render::PictureSurface surfaces[3]{};
    uint8_t pixels[5][16]{};
    uint8_t blend[65536]{};
    bool read_alpha{};
    render::CursorUpdate update{};
};

oa_ref32 current(void* ptr) {
    return static_cast<oa_ref32>(
        static_cast<Drawing*>(ptr)->calls.take(draw_calls_self).result.offset
    );
}

void priority(void* ptr, oa_ref32 thread, int32_t value) {
    const auto& call = static_cast<Drawing*>(ptr)->calls.take(draw_calls_priority);
    OA_CHECK(thread == call.arguments[0].offset && value == call.arguments[1].offset);
}

double draw_time(void* ptr) {
    auto& run = *static_cast<Drawing*>(ptr);
    if (run.calls.next != run.calls.end && run.calls.next->called == draw_calls_exchange) {
        const auto& exchange = run.calls.take(draw_calls_exchange);
        OA_CHECK(
            run.lock.held == exchange.arguments[1].offset &&
            run.lock.owner == exchange.arguments[1].offset
        );
    }
    run.calls.take(draw_calls_time);
    const auto& call = run.calls.take(draw_calls_convert);
    const auto value = static_cast<int32_t>(call.result.offset);
    return ((run.samples++ == 0 ? -value : value) + 0.25) / 1000.0;
}

void wait_event(void* ptr, oa_ref32 event, uint32_t timeout) {
    auto& run = *static_cast<Drawing*>(ptr);
    const auto& exchange = run.calls.take(draw_calls_exchange);
    OA_CHECK(run.lock.held == exchange.arguments[1].offset);
    const auto& call = run.calls.take(draw_calls_wait);
    OA_CHECK(event == call.arguments[0].offset && timeout == call.arguments[1].offset);
    run.lock.owner = 0;
    run.lock.held = 0;
}

void draw_cursor(void* ptr, int32_t& x, int32_t& y) {
    auto& run = *static_cast<Drawing*>(ptr);
    const auto& exchange = run.calls.take(draw_calls_exchange);
    OA_CHECK(run.lock.held == exchange.arguments[1].offset);
    OA_CHECK(run.lock.owner == exchange.arguments[1].offset);
    OA_CHECK(run.calls.take(draw_calls_draw).arguments[0].buffer == draw_screen);
    // The position query stores two coordinates in the display sample.
    const auto& move = move_cases[0];
    const auto* last = move_calls + move.first_call + move.call_count;
    const auto* position =
        std::find_if(move_calls + move.first_call, last, [](const MoveCall& call) {
            return call.called == move_calls_position;
        });
    OA_CHECK(position != last);
    if (position == last)
        return;
    const auto coordinate = [&](MoveRef field) {
        OA_CHECK(field.buffer == move_screen);
        const auto* first = move_changes + move.first_change;
        const auto* end = first + move.change_count;
        const auto* change = std::find_if(first, end, [&](const MoveChange& c) {
            return c.buffer == field.buffer && c.offset == field.offset;
        });
        OA_CHECK(change != end);
        return change == end ? 0 : static_cast<int32_t>(change->value);
    };
    x = coordinate(position->arguments[0]);
    y = coordinate(position->arguments[1]);
}

uint8_t* resolve(void* ptr, oa_ref32 ref) {
    auto& run = *static_cast<Drawing*>(ptr);
    if (ref == 63) {
        run.read_alpha = true;
        return run.blend;
    }
    if (ref == run.display.cursor)
        return reinterpret_cast<uint8_t*>(&run.picture);
    for (uint32_t i = 0; i < 3; ++i)
        if (ref == run.display.saved_cursor[i])
            return reinterpret_cast<uint8_t*>(&run.surfaces[i]);
    if (ref >= 51 && ref <= 55)
        return run.pixels[ref - 51];
    OA_CHECK(false);
    return nullptr;
}

void wake(void* ptr, oa_ref32 event) {
    auto& run = *static_cast<Drawing*>(ptr);
    if (!run.display.cursor)
        run.calls.take(draw_calls_exchange);
    const auto& exchange = run.calls.take(draw_calls_exchange);
    OA_CHECK(run.lock.held == exchange.arguments[1].offset && run.lock.owner == 0);
    OA_CHECK(event == run.calls.take(draw_calls_wake).arguments[0].offset);
}

void sleep_cursor(void* ptr, uint32_t delay) {
    auto& run = *static_cast<Drawing*>(ptr);
    OA_CHECK(delay == run.calls.take(draw_calls_sleep).arguments[0].offset);
    run.display.stop_cursor = 1;
}

void cursor_drawing() {
    for (const auto& s : draw_cases) {
        Display display{};
        display.state.cursor = s.screen_cursor;
        display.state.cursor_enabled = s.screen_enabled;
        display.state.alpha = s.screen_alpha;
        display.state.cursor_x = static_cast<int32_t>(s.screen_old_x);
        display.state.cursor_y = static_cast<int32_t>(s.screen_old_y);
        std::memcpy(display.state.mouse.event_data, &s.screen_buttons, sizeof s.screen_buttons);
        std::memcpy(display.state.saved_cursor, s.screen_saved, sizeof s.screen_saved);
        display.state.stop_cursor = s.screen_stop;
        auto before = display;
        CursorLock lock{};
        lock.event = s.event;
        lock.owner = s.owner;
        lock.held = s.owner;
        Drawing run{{s, draw_calls}, display.state, lock};
        CursorHooks hooks{};
        hooks.context = &run;
        hooks.clock = {&run, draw_time};
        hooks.current = current;
        hooks.priority = priority;
        hooks.wait = wait_event;
        run.picture.data = 51;
        const auto& move = move_cases[0];
        run.pixels[0][0] = move.ink_pixel;
        run.pixels[1][0] = move.background_pixel;
        run.pixels[2][0] = move.fresh_pixel;
        run.pixels[3][0] = move.mixed_pixel;
        std::memcpy(run.pixels[4], move.frame_pixels, sizeof move.frame_pixels);
        uint8_t expected[5][16]{};
        std::memcpy(expected, run.pixels, sizeof expected);
        for (uint32_t i = 0; i < 3; ++i) {
            run.surfaces[i].width = run.surfaces[i].height = run.surfaces[i].pitch = 1;
            run.surfaces[i].pixels = 52 + i;
        }
        run.update.target.width = run.update.target.height = run.update.target.pitch = 4;
        run.update.target.clip = {0, 0, 3, 3};
        run.update.target.pixels = 55;
        hooks.pictures = {&run, resolve};
        hooks.input = {&run, draw_cursor};
        hooks.update = &run.update;
        hooks.signal = wake;
        hooks.sleep = sleep_cursor;
        video_draw_cursor_thread(display.state, lock, hooks);
        run.calls.done();
        if (s.screen_cursor) {
            // Each active worker makes the same move, with different lock and timing inputs.
            auto moved = before;
            for (uint32_t j = 0; j < move.change_count; ++j) {
                const auto& c = move_changes[move.first_change + j];
                switch (c.buffer) {
                case move_screen:
                    reinterpret_cast<uint8_t*>(&moved)[c.offset] = c.value;
                    break;
                case move_frame:
                    expected[4][c.offset] = c.value;
                    break;
                case move_background:
                    expected[1][c.offset] = c.value;
                    break;
                case move_fresh:
                    expected[2][c.offset] = c.value;
                    break;
                case move_mixed:
                    expected[3][c.offset] = c.value;
                    break;
                default:
                    OA_CHECK(false);
                }
            }
            OA_CHECK(std::memcmp(&moved, &display, sizeof display) == 0);
            OA_CHECK(std::memcmp(expected, run.pixels, sizeof expected) == 0);
            OA_CHECK(run.read_alpha);
            OA_CHECK(run.update.first.left == static_cast<int32_t>(s.screen_old_x));
            OA_CHECK(run.update.first.top == static_cast<int32_t>(s.screen_old_y));
        }
        OA_CHECK(lock.owner == (s.owner_written ? s.owner_after : s.owner));
        check_bytes(before, display, s, draw_changes);
    }
}

struct Launch {
    ExpectedCalls<StartCall> calls;
    DisplayTables& display;
    CursorLock& lock;
};

uint32_t launch(
    void* ptr,
    CursorWorker worker,
    uint32_t bytes,
    DisplayTables& display,
    CursorLock& lock,
    const CursorHooks& hooks
) {
    auto& run = *static_cast<Launch*>(ptr);
    const auto& call = run.calls.take(start_calls_start);
    OA_CHECK(worker == video_draw_cursor_thread && call.arguments[0].buffer == -3);
    OA_CHECK(bytes == call.arguments[1].offset);
    OA_CHECK(&display == &run.display && &lock == &run.lock && hooks.context == ptr);
    OA_CHECK(display.stop_cursor == 0);
    return static_cast<uint32_t>(call.result.offset);
}

struct Stop {
    ExpectedCalls<StopCall> calls;
    DisplayTables& display;
    bool acknowledge{};
};

void stop_wait(void* ptr, uint32_t delay) {
    auto& run = *static_cast<Stop*>(ptr);
    OA_CHECK(run.display.stop_cursor == 1);
    OA_CHECK(delay == run.calls.take(stop_calls_wait).arguments[0].offset);
    if (run.acknowledge)
        run.display.stop_cursor = 0;
}

void cursor_lifetime() {
    for (const auto& s : start_cases) {
        Display display{};
        display.state.cursor_thread = s.screen_thread;
        display.state.cursor_started = s.screen_started;
        display.state.stop_cursor = s.screen_stop;
        auto before = display;
        CursorLock lock{};
        Launch run{{s, start_calls}, display.state, lock};
        OA_CHECK(video_start_cursor_thread(display.state, lock, {&run, launch}) == s.result);
        run.calls.done();
        check_bytes(before, display, s, start_changes);
    }
    for (const auto& s : stop_cases) {
        Display display{};
        display.state.cursor_thread = s.screen_thread;
        display.state.cursor_started = s.screen_started;
        display.state.stop_cursor = s.screen_stop;
        auto before = display;
        CursorLock lock{};
        Stop run{{s, stop_calls}, display.state, s.call_count == 1};
        CursorHooks hooks{};
        hooks.context = &run;
        hooks.sleep = stop_wait;
        OA_CHECK(video_stop_cursor_thread(display.state, lock, hooks) == s.result);
        run.calls.done();
        check_bytes(before, display, s, stop_changes);
    }
}

struct Release {
    ExpectedCalls<ReleaseCall> calls;
    DisplayTables& display;
    ImageBuffers& buffers;
};

void release_wait(void* ptr, uint32_t delay) {
    auto& run = *static_cast<Release*>(ptr);
    OA_CHECK(run.display.stop_cursor == 1);
    OA_CHECK(delay == run.calls.take(release_calls_wait).arguments[0].offset);
    run.display.stop_cursor = 0;
}

uint8_t* resolve_image(void* ptr, oa_ref32 image) {
    auto& run = *static_cast<Release*>(ptr);
    OA_CHECK(!run.buffers.bytes(run.display.mouse_events).empty());
    OA_CHECK(image == run.calls.take(release_calls_image).arguments[0].offset);
    auto* data = std::malloc(sizeof(render::PictureSurface));
    auto* surface = new (data) render::PictureSurface{};
    surface->flags = 1;
#ifdef OA_VIDEO_CHECK_FREE
    OA_CHECK(outstanding_surface == nullptr);
    outstanding_surface = surface;
#endif
    return static_cast<uint8_t*>(data);
}

struct Shutdown {
    Release& release;
    const ReleaseCase& sample;
    DisplayTables& settings;
    bool search_done{};
    bool table_done{};
    bool trails_done{};
};

void release_search(void* ptr, DisplayTables& settings) {
    auto& shutdown = *static_cast<Shutdown*>(ptr);
    auto& run = shutdown.release;
    OA_CHECK(!shutdown.search_done);
    OA_CHECK(&settings == &shutdown.settings);
    OA_CHECK(settings.mounted_files == 106);
    OA_CHECK(run.display.stop_cursor == 0);
    if (shutdown.sample.screen_queue) {
        const auto& call = run.calls.take(release_calls_queue);
        OA_CHECK(call.arguments[0].offset == shutdown.sample.screen_queue);
        OA_CHECK(run.buffers.bytes(shutdown.sample.screen_queue).empty());
        OA_CHECK(run.display.mouse_events == 0);
        OA_CHECK(run.display.cursor_thread == 0);
    }
    run.calls.done();
#ifdef OA_VIDEO_CHECK_FREE
    OA_CHECK(outstanding_surface == nullptr);
#endif
    settings.mounted_files = 0;
    shutdown.search_done = true;
}

void release_table(void* ptr, oa_ref32 table) {
    auto& shutdown = *static_cast<Shutdown*>(ptr);
    OA_CHECK(shutdown.search_done && !shutdown.table_done);
    OA_CHECK(table == 101);
    shutdown.table_done = true;
}

void restore_trails(void* ptr, uint32_t action, uint32_t count, void* extra, int profile) {
    auto& shutdown = *static_cast<Shutdown*>(ptr);
    OA_CHECK(shutdown.table_done && !shutdown.trails_done);
    OA_CHECK(action == 93 && count == 9 && !extra && profile == 1);
    shutdown.trails_done = true;
}

void release_display() {
    for (const auto& s : release_cases) {
        Display display{};
        display.state.cursor_thread = s.screen_thread;
        display.state.mouse_events = s.screen_queue;
        std::memcpy(display.state.saved_cursor, s.screen_saved, sizeof s.screen_saved);
        auto before = display;
        ImageBuffers buffers;
        occupy(buffers, 4);
        CursorLock lock{};
        Release run{{s, release_calls}, display.state, buffers};
        CursorHooks hooks{};
        hooks.context = &run;
        hooks.sleep = release_wait;
        hooks.pictures = {&run, resolve_image};
        // Use the first shutdown settings case with each active display.
        DisplayTables settings{};
        settings.mounted_files = 106;
        settings.colour_flags = 1;
        settings.alpha = 101;
        Shutdown shutdown{run, s, settings};
        const DisplayOwner owner{display, buffers, lock, hooks};
        video_shutdown_display(
            settings, 9, {&shutdown, &owner, release_search, release_table, restore_trails}
        );
        OA_CHECK(shutdown.trails_done);
        OA_CHECK(settings.mounted_files == 0 && settings.alpha == 101);
        run.calls.done();
        check_bytes(before, display, s, release_changes);
    }
}

struct Closing {
    ExpectedCalls<CloseMovieCall> calls;
    KingdomsMoviePlayer& player;
    ImageBuffers& buffers;
};

void close_handle(void* ptr, oa_ref32 movie) {
    auto& run = *static_cast<Closing*>(ptr);
    const auto& call = run.calls.take(close_movie_calls_close);
    OA_CHECK(movie == call.arguments[0].offset && run.player.bink == movie);
}

oa_ref32 renderer(void* ptr) {
    auto& run = *static_cast<Closing*>(ptr);
    OA_CHECK(run.player.bink == 0);
    return static_cast<oa_ref32>(run.calls.take(close_movie_calls_get).result.offset);
}

oa_ref32 enter(void* ptr, oa_ref32 owner) {
    auto& run = *static_cast<Closing*>(ptr);
    const auto& call = run.calls.take(close_movie_calls_enter);
    OA_CHECK(owner == call.arguments[0].offset);
    return static_cast<oa_ref32>(call.result.buffer);
}

void release_surface(void* ptr, oa_ref32 driver, KingdomsMoviePlayer& player) {
    auto& run = *static_cast<Closing*>(ptr);
    const auto& call = run.calls.take(close_movie_calls_release);
    OA_CHECK(driver == static_cast<oa_ref32>(call.arguments[0].buffer));
    OA_CHECK(&player == &run.player && player.surface == 9);
    OA_CHECK(call.arguments[1].offset == offsetof(KingdomsMoviePlayer, surface));
}

void leave(void* ptr, oa_ref32 owner) {
    auto& run = *static_cast<Closing*>(ptr);
    OA_CHECK(owner == run.calls.take(close_movie_calls_leave).arguments[0].offset);
    OA_CHECK(run.player.surface == 0);
    if (run.player.pixels)
        OA_CHECK(!run.buffers.bytes(run.player.pixels).empty());
}

void pause_handle(void* ptr, oa_ref32 handle, uint32_t state) {
    const auto& call = static_cast<ExpectedCalls<PauseCall>*>(ptr)->take(pause_calls_pause);
    OA_CHECK(handle == call.arguments[0].offset);
    OA_CHECK(state == call.arguments[1].offset);
}

void playback() {
    for (const auto& s : pause_cases) {
        ExpectedCalls calls(s, pause_calls);
        KingdomsMoviePlayer player{};
        player.bink = s.movie_bink;
        const auto before = player;
        MovieHooks hooks{};
        hooks.context = &calls;
        hooks.pause = pause_handle;
        video_pause_bink(player, s.state, hooks);
        calls.done();
        OA_CHECK(std::memcmp(&before, &player, sizeof player) == 0);
    }
    for (const auto& s : close_movie_cases) {
        ImageBuffers buffers;
        occupy(buffers, 34);
        KingdomsMoviePlayer player{
            s.movie_bink,
            s.movie_pixels,
            static_cast<int32_t>(s.movie_surface),
            s.movie_locked,
            static_cast<int32_t>(s.movie_pitch),
            static_cast<int32_t>(s.movie_spare),
            static_cast<int32_t>(s.movie_result)
        };
        const auto before = player;
        Closing run{{s, close_movie_calls}, player, buffers};
        const MovieHooks hooks{
            &run, close_handle, nullptr, renderer, enter, release_surface, leave
        };
        video_close_bink(player, buffers, hooks);
        if (s.movie_pixels) {
            OA_CHECK(run.calls.take(close_movie_calls_free).arguments[0].offset == s.movie_pixels);
            OA_CHECK(buffers.bytes(s.movie_pixels).empty());
        }
        run.calls.done();
        check_bytes(before, player, s, close_movie_changes);
    }
}

struct Opening {
    ExpectedCalls<AllocateCall> calls;
    ImageBuffers& buffers;
    bool sound{};
};

void set_sound(void* ptr, uintptr_t opener, uint32_t driver) {
    auto& run = *static_cast<Opening*>(ptr);
    OA_CHECK(opener == 32 && driver == 51);
    OA_CHECK(!run.sound);
    const auto& call = run.calls.take(allocate_calls_init);
    const auto slot = static_cast<oa_ref32>(call.arguments[0].offset);
    const auto data = run.buffers.bytes(slot);
    OA_CHECK(data.size() == 28);
    if (data.size() == 28) {
        KingdomsMoviePlayer player{};
        std::memcpy(&player, data.data(), sizeof player);
        OA_CHECK(player.result == -1);
        OA_CHECK(
            !player.bink && !player.surface && !player.pixels && !player.locked && !player.spare
        );
    }
    run.sound = true;
}

struct Destroying {
    ExpectedCalls<DestroyCall> calls;
    ImageBuffers& buffers;
};

void close_player(void* ptr, oa_ref32 movie) {
    auto& run = *static_cast<Destroying*>(ptr);
    const auto& call = run.calls.take(destroy_calls_close);
    OA_CHECK(movie == 77);
    OA_CHECK(!run.buffers.bytes(static_cast<oa_ref32>(call.arguments[0].offset)).empty());
}

void player_lifetime() {
    for (const auto& s : allocate_cases) {
        ImageBuffers buffers;
        occupy(buffers, 46);
        Opening run{{s, allocate_calls}, buffers};
        const auto& alloc = run.calls.take(allocate_calls_reserve);
        fail_array = alloc.result.offset == 0;
        const auto slot = video_alloc_movie_player(buffers, 51, {&run, 32, set_sound});
        OA_CHECK(!fail_array);
        fail_array = false;
        OA_CHECK(slot == alloc.result.offset);
        OA_CHECK(s.change_count == 1);
        OA_CHECK(slot == allocate_changes[s.first_change].value);
        OA_CHECK(run.sound == (slot != 0));
        if (slot) {
            OA_CHECK(
                buffers.bytes(slot).size() == static_cast<std::size_t>(alloc.arguments[0].offset)
            );
            KingdomsMoviePlayer player{};
            std::memcpy(&player, buffers.bytes(slot).data(), sizeof player);
            OA_CHECK(player.result == -1);
        }
        run.calls.done();
    }
    for (const auto& s : destroy_cases) {
        ImageBuffers buffers;
        occupy(buffers, 46);
        const auto slot = buffers.allocate(28);
        auto* player = new (buffers.bytes(slot).data()) KingdomsMoviePlayer{};
        player->bink = 77;
        Destroying run{{s, destroy_calls}, buffers};
        video_free_movie_player(buffers, s.game_slot, {&run, close_player});
        if (s.game_slot) {
            OA_CHECK(run.calls.take(destroy_calls_free).arguments[0].offset == slot);
            OA_CHECK(buffers.bytes(slot).empty());
        } else
            OA_CHECK(!buffers.bytes(slot).empty());
        run.calls.done();
    }
}

} // namespace

int main() {
    view_and_size();
    frames();
    clocks();
    ticks();
    initialize();
    cursor_drawing();
    cursor_lifetime();
    release_display();
    playback();
    player_lifetime();
    return oa::test::check_exit_status();
}
