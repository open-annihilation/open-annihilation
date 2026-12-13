// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu clips on a side button, the side movie after a mission is chosen, and
// the colour tables released when the display shuts down.

#include "oa/kingdoms/media/video.hpp"

#include "oa/present/display_tables.hpp"

#include <cstdint>
#include <new>
#include <string>

namespace oa::kingdoms::media::video {
namespace {

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

constexpr int open_first = 4;
constexpr int open_limit = 8;
constexpr char clip_suffix[] = ".bik";
constexpr int32_t side_movie_phase = 1;
constexpr uint32_t advance_low_byte = 0xffu;
constexpr uint32_t set_mouse_trails = 93;
constexpr int write_trail_profile = 1;

void release_block(uint8_t* block) noexcept {
    ::operator delete(block);
}

} // namespace

void video_open_bink_slots(MenuClipButton& button, const char* prefix, const MenuClipHooks& hooks) {
    auto* const open_clip = need(hooks.open_clip, "open_clip");
    std::string path;
    for (int index = open_first; index < open_limit; ++index) {
        path.assign(prefix);
        path += std::to_string(index);
        path += clip_suffix;
        open_clip(
            hooks.context, button.clips[index], path.c_str(), button.window.left, button.window.top
        );
    }
}

void video_start_side_movie(
    KingdomsGame& game, int32_t mission_index, uint32_t advance, const SideMovieHooks& hooks
) {
    auto* const select_mission = need(hooks.select_mission, "select_mission");
    auto* const mission_number = need(hooks.mission_number, "mission_number");
    auto* const play_named_movie = need(hooks.play_named_movie, "play_named_movie");
    select_mission(hooks.context, game.mission, mission_index);
    const int32_t loaded = mission_number(hooks.context, game.mission);
    const int32_t step = (advance & advance_low_byte) != 0u ? 1 : 0;
    select_mission(hooks.context, game.mission, loaded + step);
    play_named_movie(hooks.context, side_movie_phase);
}

void video_shutdown_preamble() noexcept {
}

void video_shutdown_display(
    DisplayTables& display, uint32_t trail_count, const ShutdownHooks& hooks
) {
    video_shutdown_preamble();
    need(hooks.release_display, "release_display")(hooks.context);
    need(hooks.release_search, "release_search")(hooks.context, display);
    // Shade before alpha: the flag bits are not walked from low to high.
    // A released slot is left as it was.
    const oa::present::display_tables::OwnedTable<DisplayTables> tables[] = {
        {&DisplayTables::shade, colour_table_shade},
        {&DisplayTables::alpha, colour_table_alpha},
        {&DisplayTables::light, colour_table_light},
        {&DisplayTables::gray, colour_table_gray},
        {&DisplayTables::blue, colour_table_blue},
    };
    constexpr bool clear_released_slot = false;
    oa::present::display_tables::release_owned_tables(
        display, display.colour_flags, tables, clear_released_slot, release_block
    );
    need(hooks.restore_mouse_trails, "restore_mouse_trails")(
        hooks.context, set_mouse_trails, trail_count, nullptr, write_trail_profile
    );
}

} // namespace oa::kingdoms::media::video
