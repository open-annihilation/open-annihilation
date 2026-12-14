// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/ui/frontend/objects.hpp"

namespace oa::kingdoms::media::video {

/// Creates and initializes the match's movie player.
/// @param[in,out] buffers storage for the player and its pixels
/// @param audio_driver resolved match audio driver
/// @param sound frontend sound services
/// @return reference to store in the match, zero on allocation failure
[[nodiscard]] oa_ref32 video_alloc_movie_player(
    ImageBuffers& buffers,
    uint32_t audio_driver,
    const ui::frontend::objects::MoviePlayerHooks& sound
);

} // namespace oa::kingdoms::media::video
