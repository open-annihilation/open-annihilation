// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Synchronous movie input and sound on the game's window.
#pragma once

#include "window.hpp"

#include "oa/audio/sound_output.hpp"
#include "oa/kingdoms/ui/screens_movies.hpp"

#include <deque>
#include <exception>
#include <functional>
#include <span>

namespace oa::kingdoms::app {

/// The window lives longer than its movies. A headless run uses the same
/// player and canvas, without a device or a real-time wait.
struct Cinema {
    class GameSound* sound_device{};
    Window* window{};
    bool muted{};
    oa::audio::OutputStream* music{};
    KingdomsMoviePlayer player{};
    present::surface::Frame canvas{640, 480};
    std::deque<MenuEvent> input{};
    bool quit{};
    std::exception_ptr failure{};
    /// Rebuilds the destination from the mounted files and selects it for input.
    std::function<void(const char*)> open_menu{};
    std::string film{};

    /// Binds the match player to the current window and mounted resources.
    /// @param assets installed game
    [[nodiscard]] ui::screens_movies::MovieScreens screens(const AssetStore& assets);

    /// Starts a chapter soundtrack on the menu clock.
    /// @param picture first picture and its samples
    /// @param path selected movie
    void begin_chapter(const formats::bink::Frame& picture, std::string_view path);
    /// Releases the chapter soundtrack and resumes the menu.
    void end_chapter();
    /// Sends the first soundtrack to the shared sound device.
    /// @param picture the decoded frame and its interleaved samples
    void sound(const formats::bink::Frame& picture);

  private:

    /// Removes one device event. The window pump also services device changes.
    [[nodiscard]] ui::screens_movies::Event poll();

    /// Presents a complete picture, including black on a character skip.
    /// @param frame finished software picture
    void present(const present::surface::Frame& frame);

    MenuEvent event_{};
    std::deque<MenuEvent> pointer_{};
    uint32_t started_{};
    bool playing_{};
    bool audio_started_{};
    std::unique_ptr<oa::audio::OutputStream> stream_{};
};
} // namespace oa::kingdoms::app
