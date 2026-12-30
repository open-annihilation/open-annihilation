// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Small films of the menu and the load screen, decoded and drawn in memory.
#pragma once

#include "oa/formats/bink.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace oa::kingdoms::media::video {

/// One open film and the picture it decoded last. A film that could not be
/// decoded has no picture and draws nothing.
struct SoftwareClip {
    std::vector<uint8_t> bytes{};
    formats::bink::Reader reader{};
    formats::bink::Frame picture{};
};

/// The clips of one owner. A clip and its storage have the same index, and
/// every handle is that index plus one.
struct SoftwareClips {
    const AssetStore& assets;
    std::span<MovieStorage> storage{};
    std::span<SoftwareClip> clips{};
    /// Packs one colour the way the owner's screen stores it.
    uint16_t (*pack)(uint8_t red, uint8_t green, uint8_t blue) noexcept = nullptr;
    present::surface::Frame* target{}; ///< the screen, set while a clip is drawn
    bool needs_rate{};                 ///< a film without a frame rate is refused

    /// The services of these clips. The pixels in the storage are the surface,
    /// so nothing is locked or uploaded.
    ///
    /// @return the services; this object is their context
    [[nodiscard]] ClipMovieHooks hooks();

  private:

    /// Opens a film into the clip whose storage holds this information.
    ///
    /// @param path the film's file
    /// @param[out] info the film's size and length
    /// @return the clip's handle, or zero when there is no such film
    oa_ref32 open(const char* path, MovieInfo& info);

    /// Copies a clip's pixels onto the screen, cut at its edges.
    ///
    /// @param clip the clip's film and pixels
    /// @param corners the first holds the clip's place
    void draw(const MovieStorage& clip, const MovieQuad& corners) const;
};

} // namespace oa::kingdoms::media::video
