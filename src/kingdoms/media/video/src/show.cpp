// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu clips and the side movie after mission selection.

#include "oa/kingdoms/media/video.hpp"

#include "oa/present/display_tables.hpp"

#include <cstdint>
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

} // namespace

void video_open_bink_slots(MenuClipButton& button, const char* prefix, const MenuClipHooks& hooks) {
    auto& storage = *need(hooks.storage, "open_clip");
    const auto& services = *need(hooks.services, "open_clip");
    std::string path;
    for (int index = open_first; index < open_limit; ++index) {
        path.assign(prefix);
        path += std::to_string(index);
        path += clip_suffix;
        (void)video_open_bink_clip(
            button.clips[index],
            path.c_str(),
            button.window.left,
            button.window.top,
            storage[static_cast<std::size_t>(index)],
            services
        );
    }
}

void video_start_side_movie(
    KingdomsGame& game, const SideMovieButton& button, uint32_t advance, const SideMovieHooks& hooks
) {
    auto* const select_mission = need(hooks.select_mission, "select_mission");
    auto* const mission_number = need(hooks.mission_number, "mission_number");
    const auto& campaign = *need(hooks.campaign, "play_named_movie");
    select_mission(hooks.context, game.mission, button.mission_number);
    const int32_t loaded = mission_number(hooks.context, game.mission);
    const uint32_t step = (advance & advance_low_byte) != 0u ? 1u : 0u;
    const uint32_t next = static_cast<uint32_t>(loaded) + step;
    select_mission(hooks.context, game.mission, static_cast<int32_t>(next));
    video_play_named_movie(game, side_movie_phase, campaign);
}

} // namespace oa::kingdoms::media::video
