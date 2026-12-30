// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms cinematics and the progress animation on the load screen.
#pragma once

#include "oa/formats/bink.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/media/video/software_clip.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"

#include <string_view>

namespace oa::kingdoms::ui::screens_movies {

inline constexpr std::string_view logo_movie = "Movies\\logo.bik";
inline constexpr std::string_view first_time_movie = "Boneyards\\Metagame\\FTUIMovie.bik";

/// Input while a full-screen movie owns the display.
enum class Event { idle, other, character, system_key, quit, mouse_press };

/// Window and audio services. Each service is required when used. The
/// playback loop calls them synchronously. They must not throw.
struct MovieHooks {
    void* context{};
    /// Removes one event. The window owner retains any quit request.
    Event (*poll)(void*){};
    /// Sends an ordinary event to its window while the movie owns input.
    void (*dispatch)(void*){};
    /// Starts the movie clock or releases the sound stream after playback.
    void (*playing)(void*, bool active){};
    /// Reports a queued pointer event without consuming it.
    bool (*peek)(void*){};
    /// Discards the queued pointer event at the front.
    void (*pop)(void*){};
    /// Publishes the black canvas before any forced picture.
    void (*clear)(void*, const present::surface::Frame& canvas){};
    /// Returns true while the zero-based picture is early at this movie's frame rate.
    bool (*early)(void*, uint32_t index, const formats::bink::Movie& movie){};
    /// Yields to the window clock for this many milliseconds during an idle poll.
    void (*sleep)(void*, uint32_t milliseconds){};
    /// Presents the centred picture and its sound tracks before the next decode.
    void (*present)(
        void*,
        std::string_view path,
        const present::surface::Frame& canvas,
        const formats::bink::Frame& picture
    ){};
    /// Opens the destination menu on leaving the final campaign panel.
    void (*open_menu)(void*, const char* name){};
    /// Pauses or resumes the menu music.
    void (*pause)(void*, bool paused){};
};

/// Runs a full-screen movie on the software display. The owner supplies a
/// dedicated canvas and the match's player, both kept alive across movies.
struct MovieScreens {
    const AssetStore& assets;
    KingdomsMoviePlayer& player;
    present::surface::Frame& canvas;
    MovieHooks hooks{};

    /// Plays the startup logo, a campaign path or the first-time movie.
    /// @param path installed movie name, including the directory and extension
    /// @return zero on failure, one on completion or quit, two on a skip key
    /// @quirk The last frame is never displayed.
    [[nodiscard]] int32_t video_play_bink(std::string_view path);

    /// Plays Credits from the menu while its music is paused.
    void video_play_menu_movie();

    /// Plays the final campaign victory sequence before returning to the main menu.
    /// @param[in,out] panel result window closed after the movies
    void video_play_end_movie(KingdomsWindow& panel);
};

/// Joins the five numbered files when the complete movie is absent.
/// @param assets mounted game files
/// @param[out] joined validated bytes, unchanged if a piece is missing or invalid
[[nodiscard]] bool
video_play_metagame_movie(const AssetStore& assets, std::vector<uint8_t>& joined);

/// Software animation owned by a load dialog. The dialog fills in the
/// other services and keeps this object as its context until close.
struct LoadMovie {
    const AssetStore& assets;
    present::surface::Frame& canvas;
    bool reuse_picture{true};
    media::video::MovieStorage storage{};
    media::video::SoftwareClip clip{};

    /// The movie services for building, updating and closing the load screen.
    [[nodiscard]] frontend::DialogHooks services();

    /// Selects the one-based frame for the next decode on an open clip.
    /// @param player the load screen's player
    /// @param frame one-based frame selected by loading progress
    void gui_bink_goto_frame(const KingdomsMoviePlayer& player, uint32_t frame);

  private:

    /// The one film, drawn on this screen's canvas.
    ///
    /// @return the clip, to be used at once
    media::video::SoftwareClips clips();
};

} // namespace oa::kingdoms::ui::screens_movies
