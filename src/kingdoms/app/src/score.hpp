// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/audio/music/tracks.hpp"

#include <memory>
#include <string_view>

namespace oa::kingdoms::ui::console {
struct CommandLine;
}

namespace oa::kingdoms::app {

/// Keeps the current Kingdoms playlist and its stream on the effects mixer's music line.
class Score {
  public:

    /// Binds the installed tracks to the shared music device.
    /// @param assets game files for the life of the player
    /// @param[in,out] mixer active mixer, which outlives the player
    Score(const oa::AssetStore& assets, oa::audio::Mixer& mixer);
    /// Stops playback and releases the decoder before the mixer closes.
    ~Score();

    /// Shuffles the interface list without interrupting a playing track.
    void prepare_menu();

    /// Starts the prepared playlist after the logo or a battle.
    void menu();

    /// Changes to the match's shuffled tracks without spending another random draw.
    /// @param shuffled numbered side tracks or named mission tracks
    void battle(const audio::music::MusicPlayer& shuffled);

    /// Opens the numbered track requested by MusicPlay.
    /// @param game battle whose music is playing
    /// @param line player's command and track number
    void play_track(const KingdomsGame& game, const ui::console::CommandLine& line);

    /// Delivers track completion to the active playlist on the game thread.
    void update();

    /// Holds the device across track changes, separately from movie pauses.
    /// @param held true while the game lacks focus
    void hold(bool held);

    /// Pauses the open track or continues it where it stopped.
    /// @param paused true while a movie has the soundtrack
    void pause(bool paused);

    /// Changes the level of the current track and subsequent tracks.
    /// @param level music volume from 0 to 127
    void volume(int32_t level);

    /// Enables music or closes the stream.
    /// @param enabled whether the player wants music
    void enable(bool enabled);

    /// Returns the selected stream's game path.
    /// @return an empty view when no stream is open
    [[nodiscard]] std::string_view track() const noexcept;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::app
