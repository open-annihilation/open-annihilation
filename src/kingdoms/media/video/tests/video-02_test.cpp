// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu clips, mission selection, display shutdown and missing services.

#include "oa/kingdoms/media/video.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace video = oa::kingdoms::media::video;

// Reference cases, generated: set jyvhsgptrp, 4 cases. Do not edit by hand.
enum ClipsBuffer : int8_t { clips_button, clips_text, clips_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClipsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClipsCase {
    const char* name{};
    ClipsRef control{};
    ClipsRef prefix{};
    int32_t button_left{};
    int32_t button_top{};
    /// Index into clips_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClipsCase clips_cases[] = {
    {"Movies\\gui\\girl", {clips_button, 0}, {clips_text, 0}, 17, 29, 0, 6},
    {"Movies\\gui\\knight", {clips_button, 0}, {clips_text, 0}, 17, 29, 6, 6},
    {"Movies\\gui\\machine", {clips_button, 0}, {clips_text, 0}, 17, 29, 12, 6},
    {"Movies\\gui\\snort", {clips_button, 0}, {clips_text, 0}, 17, 29, 18, 6},
};

enum ClipsCalled : uint8_t { clips_calls_open, clips_calls_allocate, clips_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClipsCall {
    ClipsCalled called{};
    uint8_t argument_count{};
    ClipsRef arguments[4]{};
    ClipsRef result{};
};

inline constexpr ClipsCall clips_calls[] = {
    {clips_calls_allocate, 1, {{-1, 33}}, {clips_storage, 0}},
    {clips_calls_open, 4, {{clips_button, 217}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 241}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 265}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 289}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_release, 1, {{clips_storage, 0}}, {-1, 0}},
    {clips_calls_allocate, 1, {{-1, 33}}, {clips_storage, 0}},
    {clips_calls_open, 4, {{clips_button, 217}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 241}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 265}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 289}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_release, 1, {{clips_storage, 0}}, {-1, 0}},
    {clips_calls_allocate, 1, {{-1, 33}}, {clips_storage, 0}},
    {clips_calls_open, 4, {{clips_button, 217}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 241}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 265}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 289}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_release, 1, {{clips_storage, 0}}, {-1, 0}},
    {clips_calls_allocate, 1, {{-1, 33}}, {clips_storage, 0}},
    {clips_calls_open, 4, {{clips_button, 217}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 241}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 265}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_open, 4, {{clips_button, 289}, {clips_storage, 1}, {-1, 17}, {-1, 29}}, {-1, 0}},
    {clips_calls_release, 1, {{clips_storage, 0}}, {-1, 0}},
};
// End of reference cases jyvhsgptrp.

// Reference cases, generated: set yrmvjnjjrj, 12 cases. Do not edit by hand.
enum SideBuffer : int8_t { side_button, side_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SideRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SideCase {
    SideRef control{};
    uint32_t advance{};
    int32_t button_number{};
    uint32_t game_mission{};
    SideRef match{};
    /// Index into side_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into side_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SideCase side_cases[] = {
    {{side_button, 0}, 0u, 7, 4369u, {side_game, 0}, 0, 2, 0, 4},
    {{side_button, 0}, 1u, 7, 4369u, {side_game, 0}, 2, 2, 4, 4},
    {{side_button, 0}, 256u, 7, 4369u, {side_game, 0}, 4, 2, 8, 4},
    {{side_button, 0}, 513u, 7, 4369u, {side_game, 0}, 6, 2, 12, 4},
    {{side_button, 0}, 5u, 7, 4369u, {side_game, 0}, 8, 2, 16, 4},
    {{side_button, 0}, 0u, -1, 4369u, {side_game, 0}, 10, 2, 20, 4},
    {{side_button, 0}, 1u, -1, 4369u, {side_game, 0}, 12, 2, 24, 4},
    {{side_button, 0}, 0u, 0, 4369u, {side_game, 0}, 14, 2, 28, 4},
    {{side_button, 0}, 128u, 5, 4369u, {side_game, 0}, 16, 2, 32, 4},
    {{side_button, 0}, 254u, 5, 4369u, {side_game, 0}, 18, 2, 36, 4},
    {{side_button, 0}, 4294967040u, 5, 4369u, {side_game, 0}, 20, 2, 40, 4},
    {{side_button, 0}, 128u, 5, 4369u, {side_game, 0}, 22, 2, 44, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SideChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SideChange side_changes[] = {
    {side_game, 95708, 0x22}, {side_game, 95709, 0x22}, {side_game, 95708, 0x22},
    {side_game, 95709, 0x22}, {side_game, 95708, 0x22}, {side_game, 95709, 0x22},
    {side_game, 95708, 0x22}, {side_game, 95709, 0x22}, {side_game, 95708, 0x22},
    {side_game, 95709, 0x22}, {side_game, 95708, 0x22}, {side_game, 95709, 0x22},
    {side_game, 95708, 0x22}, {side_game, 95709, 0x22}, {side_game, 95708, 0x22},
    {side_game, 95709, 0x22}, {side_game, 95708, 0x22}, {side_game, 95709, 0x22},
    {side_game, 95708, 0x22}, {side_game, 95709, 0x22}, {side_game, 95708, 0x22},
    {side_game, 95709, 0x22}, {side_game, 95708, 0x22}, {side_game, 95709, 0x22},
};

enum SideCalled : uint8_t { side_calls_select, side_calls_number, side_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SideCall {
    SideCalled called{};
    uint8_t argument_count{};
    SideRef arguments[2]{};
    SideRef result{};
};

inline constexpr SideCall side_calls[] = {
    {side_calls_select, 2, {{-1, 4369}, {-1, 7}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 40}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 40}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 7}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 40}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 41}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 7}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 40}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 40}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 7}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 40}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 41}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 7}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 40}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 41}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 4294967295}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 4294967295}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 4294967295}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 4294967295}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 4294967295}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 0}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 0}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 0}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 5}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 99}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 100}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 5}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 99}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 100}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 5}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 99}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 99}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {side_calls_select, 2, {{-1, 4369}, {-1, 5}}, {-1, 0}},
    {side_calls_number, 1, {{-1, 8738}}, {-1, 2147483647}},
    {side_calls_select, 2, {{-1, 8738}, {-1, 2147483648}}, {-1, 0}},
    {side_calls_play, 1, {{-1, 1}}, {-1, 0}},
};
// End of reference cases yrmvjnjjrj.

// Reference cases, generated: set qzpvtkmpvh, 1 case. Do not edit by hand.
struct PreambleCase {
    const char* name{};
};

inline constexpr PreambleCase preamble_cases[] = {
    {"no effects"},
};
// End of reference cases qzpvtkmpvh.

// Reference cases, generated: set yyhtzgvsrn, 10 cases. Do not edit by hand.
enum ShutdownBuffer : int8_t { shutdown_display, shutdown_settings };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShutdownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShutdownCase {
    ShutdownRef record{};
    uint32_t display_alpha{};
    uint32_t display_shade{};
    uint32_t display_light{};
    uint32_t display_gray{};
    uint32_t display_blue{};
    uint32_t display_flags{};
    uint32_t display_search{};
    uint32_t settings_trails{};
    ShutdownRef settings_object{};
    uint32_t system_parameters{};
    bool system_parameters_written{};
    uint32_t system_parameters_after{};
    /// Index into shutdown_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShutdownCase shutdown_cases[] = {
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     1u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     0,
     5},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     2u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     5,
     5},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     4u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     10,
     5},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     8u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     15,
     5},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     16u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     20,
     5},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     31u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     25,
     9},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     256u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     34,
     4},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     0u,
     106u,
     0u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     38,
     4},
    {{shutdown_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     287u,
     106u,
     3u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     42,
     9},
    {{shutdown_display, 0},
     0u,
     102u,
     103u,
     104u,
     105u,
     31u,
     106u,
     9u,
     {shutdown_settings, 0},
     14634000u,
     false,
     0,
     51,
     9},
};

enum ShutdownCalled : uint8_t {
    shutdown_calls_preamble,
    shutdown_calls_release_display,
    shutdown_calls_release_search,
    shutdown_calls_free_table,
    shutdown_calls_restore_trails
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShutdownCall {
    ShutdownCalled called{};
    uint8_t argument_count{};
    ShutdownRef arguments[4]{};
    ShutdownRef result{};
};

inline constexpr ShutdownCall shutdown_calls[] = {
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 101}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 102}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 103}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 104}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 105}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 102}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 101}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 103}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 104}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 105}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 102}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 101}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 103}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 104}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 105}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 3}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {shutdown_calls_preamble, 0, {}, {-1, 0}},
    {shutdown_calls_release_display, 0, {}, {-1, 0}},
    {shutdown_calls_release_search, 1, {{shutdown_display, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 102}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 0}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 103}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 104}}, {-1, 0}},
    {shutdown_calls_free_table, 1, {{-1, 105}}, {-1, 0}},
    {shutdown_calls_restore_trails, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases yyhtzgvsrn.

struct OpenLog {
    std::array<video::MovieStorage, 8> storage{};
    std::string paths[4]{};
    uint32_t count{};
    uint32_t decoded{};
    uint32_t closed{};
    int depth{};

    static OpenLog& get(void* context) { return *static_cast<OpenLog*>(context); }

    video::ClipMovieHooks services() {
        video::ClipMovieHooks h{};
        h.context = this;
        h.open = [](void* p, const char* path, uint32_t flags, video::MovieInfo& info) {
            auto& log = get(p);
            OA_CHECK(flags == 1048576 && log.count < 4);
            if (log.count >= 4)
                return 0u;
            const auto index = log.count++;
            OA_CHECK(&info == &log.storage[4 + index].movie);
            log.paths[index] = path;
            info = {5, 3, {}, 8, 4};
            return 71u + index;
        };
        h.begin = [](void* p) { ++get(p).depth; };
        h.query = [](void* p, uint32_t selector) {
            OA_CHECK(get(p).depth == 1 && selector == 1);
            return 1u;
        };
        h.decode = [](void* p, oa::kingdoms::oa_ref32 slot, video::MovieInfo& info) {
            auto& log = get(p);
            OA_CHECK(log.depth == 1 && info.frame == 1);
            OA_CHECK(slot == 71 + log.decoded);
            ++log.decoded;
        };
        h.end = [](void* p) { --get(p).depth; };
        h.close = [](void* p, oa::kingdoms::oa_ref32 slot) {
            auto& log = get(p);
            OA_CHECK(slot == 71 + log.closed);
            ++log.closed;
        };
        return h;
    }
};

void check_menu_clips() {
    const char* const paths[][4] = {
        {"Movies\\gui\\girl4.bik",
         "Movies\\gui\\girl5.bik",
         "Movies\\gui\\girl6.bik",
         "Movies\\gui\\girl7.bik"},
        {"Movies\\gui\\knight4.bik",
         "Movies\\gui\\knight5.bik",
         "Movies\\gui\\knight6.bik",
         "Movies\\gui\\knight7.bik"},
        {"Movies\\gui\\machine4.bik",
         "Movies\\gui\\machine5.bik",
         "Movies\\gui\\machine6.bik",
         "Movies\\gui\\machine7.bik"},
        {"Movies\\gui\\snort4.bik",
         "Movies\\gui\\snort5.bik",
         "Movies\\gui\\snort6.bik",
         "Movies\\gui\\snort7.bik"},
    };
    static_assert(std::size(paths) == std::size(clips_cases));
    for (std::size_t i = 0; i < std::size(clips_cases); ++i) {
        const auto& sample = clips_cases[i];
        video::MenuClipButton button{};
        button.window.left = sample.button_left;
        button.window.top = sample.button_top;
        auto expected = button;
        OpenLog log{};
        for (uint32_t j = 0; j < 4; ++j)
            log.storage[4 + j].pixel_slot = 77 + j;
        const auto services = log.services();
        video::video_open_bink_slots(button, sample.name, {&log.storage, &services});
        OA_CHECK(log.count == 4 && log.decoded == 4 && log.depth == 0);
        const auto* base = reinterpret_cast<const unsigned char*>(&button);
        // String storage belongs to the runtime. Only the opens reach the button.
        uint32_t opened = 0;
        for (uint32_t j = 0; j < sample.call_count; ++j) {
            const auto& call = clips_calls[sample.first_call + j];
            if (call.called != clips_calls_open)
                continue;
            OA_CHECK(log.paths[opened] == paths[i][opened]);
            const auto index = 4 + opened;
            const auto& clip = button.clips[index];
            OA_CHECK(
                reinterpret_cast<const unsigned char*>(&clip) == base + call.arguments[0].offset
            );
            expected.clips[index] = {
                71 + opened,
                77 + opened,
                0,
                static_cast<uint32_t>(call.arguments[2].offset),
                static_cast<int32_t>(call.arguments[3].offset),
                -1
            };
            OA_CHECK(log.storage[index].pixels.size() == 15);
            OA_CHECK(log.storage[index].movie.frame == 1);
            OA_CHECK(log.storage[opened].pixels.empty());
            ++opened;
        }
        OA_CHECK(log.count == opened);
        OA_CHECK(std::memcmp(&button, &expected, sizeof button) == 0);
        for (int index = 4; index < 8; ++index) {
            video::video_close_bink_clip(button.clips[index], log.storage[index], services);
            expected.clips[index].bink = 0;
            expected.clips[index].pixels = 0;
            OA_CHECK(log.storage[index].pixels.capacity() == 0);
            OA_CHECK(std::memcmp(&button, &expected, sizeof button) == 0);
        }
        OA_CHECK(log.closed == 4);
    }
}

struct SideLog {
    oa::kingdoms::KingdomsGame& game;
    const SideCase& sample;
    std::string path{};
    int lookups{};
    uint32_t count{};

    const SideCall& next(SideCalled kind) {
        OA_CHECK(count < sample.call_count);
        if (count >= sample.call_count)
            return side_calls[sample.first_call];
        const auto& call = side_calls[sample.first_call + count++];
        OA_CHECK(call.called == kind);
        return call;
    }
};

void select_mission(void* context, oa::kingdoms::oa_ref32 mission, int32_t number) {
    auto& log = *static_cast<SideLog*>(context);
    const auto& call = log.next(side_calls_select);
    OA_CHECK(mission == call.arguments[0].offset);
    OA_CHECK(static_cast<uint32_t>(number) == call.arguments[1].offset);
    log.game.mission = 0x2222u;
}

int32_t mission_number(void* context, oa::kingdoms::oa_ref32 mission) {
    const auto& call = static_cast<SideLog*>(context)->next(side_calls_number);
    OA_CHECK(mission == call.arguments[0].offset);
    return static_cast<int32_t>(call.result.offset);
}

video::CampaignMovieHooks campaign_services(SideLog& log) {
    video::CampaignMovieHooks h{};
    h.context = &log;
    h.mode = [](void* p, oa::kingdoms::oa_ref32 mission) {
        auto& state = *static_cast<SideLog*>(p);
        const auto& call = state.next(side_calls_play);
        OA_CHECK(call.arguments[0].offset == 1);
        OA_CHECK(mission == 0x2222u && state.game.match_phase == 0);
        return 1;
    };
    h.side = [](void*, oa::kingdoms::oa_ref32 mission) -> uint8_t {
        OA_CHECK(mission == 0x2222u);
        return 1;
    };
    h.play = [](void* p, const char* path) {
        auto& state = *static_cast<SideLog*>(p);
        OA_CHECK(state.path.empty() && state.game.match_phase == 0);
        state.path = path;
        return 1;
    };
    h.slot = [](void* p, oa::kingdoms::oa_ref32 mission, int32_t index) -> const char* {
        auto& state = *static_cast<SideLog*>(p);
        OA_CHECK(mission == 0x2222u && index == 7);
        OA_CHECK(state.path == "Movies\\Aramon.bik");
        ++state.lookups;
        return nullptr;
    };
    return h;
}

void check_side_movie() {
    for (const auto& sample : side_cases) {
        video::SideMovieButton button{};
        button.mission_number = sample.button_number;
        OA_CHECK(
            reinterpret_cast<const unsigned char*>(&button.mission_number) ==
            reinterpret_cast<const unsigned char*>(&button) + 0x99
        );
        const auto before = button;
        oa::kingdoms::KingdomsGame game{};
        game.mission = sample.game_mission;
        std::memcpy(game.sides[1].name, "Aramon", 7);
        auto expected = game;
        expected.match_phase = 1;
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = side_changes[sample.first_change + i];
            OA_CHECK(change.buffer == side_game);
            reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        }
        SideLog log{game, sample};
        const auto campaign = campaign_services(log);
        const video::SideMovieHooks hooks{&log, select_mission, mission_number, &campaign};
        video::video_start_side_movie(game, button, sample.advance, hooks);
        OA_CHECK(log.count == sample.call_count);
        OA_CHECK(log.lookups == 1 && log.path == "Movies\\Aramon.bik");
        OA_CHECK(std::memcmp(&button, &before, sizeof button) == 0);
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    }
}

struct ShutdownStore {
    const ShutdownCase& sample;
    video::DisplayTables& display;
    video::Display active{};
    // The preamble has no external effects. The first observable call is
    // the display release that follows it.
    uint32_t next_call = 1;

    const ShutdownCall& next(ShutdownCalled service) {
        OA_CHECK(next_call < sample.call_count);
        if (next_call >= sample.call_count)
            return shutdown_calls[sample.first_call];
        const auto& call = shutdown_calls[sample.first_call + next_call++];
        OA_CHECK(call.called == service);
        return call;
    }
};

void acknowledge_stop(void* context, uint32_t delay) {
    auto& store = *static_cast<ShutdownStore*>(context);
    store.next(shutdown_calls_release_display);
    OA_CHECK(delay == 100);
    OA_CHECK(store.active.state.stop_cursor == 1);
    store.active.state.stop_cursor = 0;
    OA_CHECK(store.display.mounted_files == store.sample.display_search);
}

void release_search(void* context, video::DisplayTables& display) {
    auto& store = *static_cast<ShutdownStore*>(context);
    OA_CHECK(store.active.state.cursor_thread == 0);
    OA_CHECK(store.active.state.mouse_events == 0);
    const auto& call = store.next(shutdown_calls_release_search);
    OA_CHECK(call.arguments[0].buffer == store.sample.record.buffer);
    OA_CHECK(call.arguments[0].offset == store.sample.record.offset);
    OA_CHECK(&display == &store.display);
    OA_CHECK(display.mounted_files == store.sample.display_search);
    display.mounted_files = 0;
}

void release_table(void* context, oa::kingdoms::oa_ref32 table) {
    auto& store = *static_cast<ShutdownStore*>(context);
    const auto& call = store.next(shutdown_calls_free_table);
    OA_CHECK(store.display.mounted_files == 0);
    OA_CHECK(table == call.arguments[0].offset);
}

void restore_trails(void* context, uint32_t action, uint32_t count, void* extra, int profile) {
    auto& store = *static_cast<ShutdownStore*>(context);
    const auto& call = store.next(shutdown_calls_restore_trails);
    OA_CHECK(action == call.arguments[0].offset);
    OA_CHECK(count == call.arguments[1].offset);
    OA_CHECK(extra == nullptr);
    OA_CHECK(profile == call.arguments[3].offset);
}

void run_shutdown(const ShutdownCase& sample, video::ShutdownHooks hooks, bool with_owner = true) {
    // Consecutive packed displays need not start on a word boundary.
    alignas(uint32_t) video::DisplayTables displays[2]{};
    auto& display = displays[1];
    display.alpha = sample.display_alpha;
    display.shade = sample.display_shade;
    display.light = sample.display_light;
    display.gray = sample.display_gray;
    display.blue = sample.display_blue;
    display.colour_flags = sample.display_flags;
    display.mounted_files = sample.display_search;
    auto expected = display;
    expected.mounted_files = 0;

    ShutdownStore store{sample, display};
    video::ImageBuffers buffers;
    store.active.state.mouse_events = buffers.allocate(16);
    store.active.state.cursor_thread = 1;
    video::CursorLock lock{};
    video::CursorHooks cursor{};
    cursor.context = &store;
    cursor.sleep = acknowledge_stop;
    const video::DisplayOwner owner{store.active, buffers, lock, cursor};
    if (with_owner)
        hooks.owner = &owner;
    hooks.context = &store;
    OA_CHECK(shutdown_calls[sample.first_call].called == shutdown_calls_preamble);
    video::video_shutdown_display(display, sample.settings_trails, hooks);
    OA_CHECK(store.next_call == sample.call_count);
    OA_CHECK(display.colour_flags == sample.display_flags);
    OA_CHECK(display.alpha == sample.display_alpha);
    OA_CHECK(display.shade == sample.display_shade);
    OA_CHECK(display.light == sample.display_light);
    OA_CHECK(display.gray == sample.display_gray);
    OA_CHECK(display.blue == sample.display_blue);
    OA_CHECK(std::memcmp(&display, &expected, sizeof display) == 0);
}

constexpr video::ShutdownHooks shutdown_services{
    nullptr, nullptr, release_search, release_table, restore_trails
};

#ifndef _WIN32
void select_noop(void*, oa::kingdoms::oa_ref32, int32_t) {
}

int32_t number_noop(void*, oa::kingdoms::oa_ref32) {
    return 0;
}

void open_unset() {
    video::MenuClipButton button{};
    video::MenuClipHooks hooks{};
    video::video_open_bink_slots(button, "Movies\\gui\\girl", hooks);
}

void services_unset() {
    video::MenuClipButton button{};
    std::array<video::MovieStorage, 8> storage{};
    video::video_open_bink_slots(button, "Movies\\gui\\girl", {&storage, nullptr});
}

void select_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    video::video_start_side_movie(game, {}, 0u, hooks);
}

void number_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    hooks.select_mission = select_noop;
    video::video_start_side_movie(game, {}, 0u, hooks);
}

void play_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    hooks.select_mission = select_noop;
    hooks.mission_number = number_noop;
    video::video_start_side_movie(game, {}, 1u, hooks);
}

template <auto Service>
void shutdown_unset() {
    auto hooks = shutdown_services;
    hooks.*Service = nullptr;
    run_shutdown(shutdown_cases[0], hooks);
}

void expect_named_end(const char* name, void (*body)()) {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            body();
        _exit(0);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s", name);
    OA_CHECK(std::strstr(text, expected) != nullptr);
}
#endif

} // namespace

int main() {
    check_menu_clips();
    check_side_movie();
    for (const auto& sample : shutdown_cases)
        run_shutdown(sample, shutdown_services);
    for (std::size_t i = 0; i < std::size(preamble_cases); ++i)
        video::video_shutdown_preamble();
#ifndef _WIN32
    expect_named_end("open_clip", open_unset);
    expect_named_end("open_clip", services_unset);
    expect_named_end("select_mission", select_unset);
    expect_named_end("mission_number", number_unset);
    expect_named_end("play_named_movie", play_unset);
    expect_named_end("release_display", [] {
        run_shutdown(shutdown_cases[0], shutdown_services, false);
    });
    expect_named_end("release_search", shutdown_unset<&video::ShutdownHooks::release_search>);
    expect_named_end("release_table", shutdown_unset<&video::ShutdownHooks::release_table>);
    expect_named_end(
        "restore_mouse_trails", shutdown_unset<&video::ShutdownHooks::restore_mouse_trails>
    );
#endif
    return oa::test::check_exit_status();
}
