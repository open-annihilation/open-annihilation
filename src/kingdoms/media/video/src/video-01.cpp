// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The movie routines this unit provides. A call names the routine and ends
// the program. Nothing here answers as if the routine had run.

#include "oa/kingdoms/media/video.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::media::video {
namespace {

constexpr std::string_view k_pending[] = {
    "video_blit_bink_frame",
    "video_play_bink",
    "video_upload_bink_frame",
    "video_open_bink_miles",
    "video_present_bink_frame",
    "video_upload_bink_rect",
    "video_play_named_movie",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::media::video
