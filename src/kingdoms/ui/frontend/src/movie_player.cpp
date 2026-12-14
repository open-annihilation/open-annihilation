// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/frontend/movie_player.hpp"

#include <new>

namespace oa::kingdoms::media::video {

oa_ref32 video_alloc_movie_player(
    ImageBuffers& buffers,
    uint32_t audio_driver,
    const ui::frontend::objects::MoviePlayerHooks& sound
) {
    oa_ref32 slot{};
    try {
        slot = buffers.allocate(sizeof(KingdomsMoviePlayer));
    } catch (const std::bad_alloc&) {
        return 0;
    }
    auto* player = new (buffers.bytes(slot).data()) KingdomsMoviePlayer{};
    (void)ui::frontend::objects::ui_init_movie_player(*player, audio_driver, sound);
    return slot;
}

} // namespace oa::kingdoms::media::video
