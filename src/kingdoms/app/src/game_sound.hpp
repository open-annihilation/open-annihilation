// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/audio/music/tracks.hpp"
#include "oa/kingdoms/audio/sound.hpp"
#include "oa/kingdoms/platform/options.hpp"

#include <memory>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::console {
struct CommandLine;
}

namespace oa::kingdoms::app {

/// Returns the sound file a control's layout names for its press.
/// @param control the control, from a parsed screen
/// @return the file's name, empty for none
[[nodiscard]] std::string press_sound(const formats::gui::Widget& control);

/// One device for all the menus and matches of a session.
class GameSound {
  public:

    /// Starts with a closed gate, also used by silent replays.
    GameSound();
    /// Releases the streams before the output device.
    ~GameSound();
    GameSound(const GameSound&) = delete;
    GameSound& operator=(const GameSound&) = delete;

    /// Opens the effects and music device once the game files are mounted.
    /// @param game opening game with the device window
    /// @param files mounted installation for this session
    /// @param options saved levels and language
    void open(const KingdomsGame& game, const AssetStore& files, const platform::Options& options);

    /// Whether anything can be heard.
    [[nodiscard]] bool is_open() const noexcept { return device_ != nullptr; }

    /// Applies the accepted sound settings to the current device and playlist.
    /// @param options the session's sound and music choices
    void apply(const platform::Options& options);

    /// Chooses the language of the voices loaded from now on.
    /// @param word the interface language, as the installation names it
    void set_language(const std::string& word);

    /// Starts a menu channel, keeping it available across panel changes.
    /// @param file name from the control's sound row
    void button(const char* file);

    /// Plays the sound a screen gives a control for a press.
    /// @param control the pressed control
    void press(const formats::gui::Widget& control);

    /// Loads the localised wave for a new match slot.
    /// @param name bare sound file
    /// @return mixer sample or zero when unavailable
    [[nodiscard]] uint32_t load(const char* name);

    /// Plays a channel or match sample with its requested balance and priority.
    /// @param sample mixer handle
    /// @param level volume from 0 to 127
    /// @param priority priority when all voices are busy
    /// @param pan balance from 0 to 127
    /// @param repeat nonzero to loop
    /// @return one when the voice started
    int32_t play(uint32_t sample, int32_t level, int32_t priority, int32_t pan, uint8_t repeat);

    /// Collects finished copies and delivers music completion on the game thread.
    void update();

    /// Waits, for a second at most, until the started effects have played out.
    void play_out();

    /// Selects the interface playlist when constructing the menu.
    void prepare_menu();

    /// Starts the interface playlist.
    void menu();

    /// Starts the side or mission playlist.
    /// @param tracks match's shuffled list
    void battle(const audio::music::MusicPlayer& tracks);

    /// Opens the numbered track requested by MusicPlay.
    /// @param game battle whose music is playing
    /// @param line player's command and track number
    void play_track(const KingdomsGame& game, const ui::console::CommandLine& line);

    /// Gives the soundtrack to a movie or resumes the playlist.
    /// @param paused true during a movie
    void pause(bool paused);

    /// Holds the current music while another window has the keyboard.
    /// @param focused true when the game has focus again
    void focus(bool focused);

    /// Returns the current music file.
    /// @return empty when there is no active stream
    [[nodiscard]] std::string_view track() const;

    oa::audio::Mixer mixer{};
    audio::sound::SoundGate gate{};
    int32_t speech{1};
    audio::sound::PlaybackState playback{};
    /// Held until the main menu is ready to show the device notice.
    std::string error_title{};
    std::string error_message{};

  private:

    struct Device;
    std::unique_ptr<Device> device_;
};

} // namespace oa::kingdoms::app
