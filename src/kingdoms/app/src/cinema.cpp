// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "cinema.hpp"
#include "game_sound.hpp"

#include "oa/platform/system.hpp"

namespace oa::kingdoms::app {
namespace movies = ui::screens_movies;

movies::Event Cinema::poll() {
    using movies::Event;
    if (input.empty() && window) {
        std::vector<MenuEvent> events;
        if (!window->pump(0, events))
            quit = true;
        input.insert(input.end(), events.begin(), events.end());
    }
    if (quit || failure)
        return Event::quit;
    if (input.empty())
        return Event::idle;
    event_ = input.front();
    input.pop_front();
    if (event_.kind == MenuEvent::Kind::key) {
        if (event_.system)
            return Event::system_key;
        // A layout can supply a Unicode character. Navigation and function
        // keys have codes outside the Unicode range.
        constexpr int32_t last_character = 0x10ffff;
        const bool surrogate = event_.key >= 0xd800 && event_.key <= 0xdfff;
        if (event_.key > 0 && event_.key <= last_character && !surrogate)
            return Event::character;
    }
    return Event::other;
}

void Cinema::present(const present::surface::Frame& frame) {
    if (window && playing_)
        window->present(frame, true, nullptr);
}

void Cinema::begin_chapter(const formats::bink::Frame& picture, std::string_view path) {
    film = path;
    if (music)
        music->pause();
    sound(picture);
}

void Cinema::end_chapter() {
    if (audio_started_) {
        stream_.reset();
        if (!sound_device)
            oa::audio::sound_output().stop();
        audio_started_ = false;
    }
    if (music)
        music->resume();
}

void Cinema::sound(const formats::bink::Frame& picture) {
    if (muted || !window || picture.sound.empty())
        return;
    const auto& track = picture.sound.front();
    if (track.samples.empty())
        return;
    if (!audio_started_) {
        auto& output = oa::audio::sound_output();
        std::string problem;
        // A movie in an active session borrows its output for the video stream.
        audio_started_ = sound_device ? sound_device->mixer.device_open : output.start(problem);
        if (!audio_started_)
            return;
        const oa::audio::StreamFormat format{
            oa::audio::SampleFormat::s16, static_cast<uint8_t>(track.channels), track.rate
        };
        stream_ = output.open_stream(format, nullptr, nullptr, problem);
        if (stream_ && !stream_->resume())
            stream_.reset();
    }
    if (stream_) {
        const auto bytes = std::span(track.samples).size_bytes();
        if (!stream_->put(track.samples.data(), static_cast<int32_t>(bytes)))
            stream_.reset();
    }
}

movies::MovieScreens Cinema::screens(const AssetStore& assets) {
    film.clear();
    movies::MovieHooks h;
    h.context = this;
    h.playing = [](void* p, bool active) {
        auto& self = *static_cast<Cinema*>(p);
        self.playing_ = active;
        if (active) {
            self.started_ = oa::platform::tick_ms();
        } else if (self.audio_started_) {
            self.stream_.reset();
            if (!self.sound_device)
                oa::audio::sound_output().stop();
            self.audio_started_ = false;
        }
    };
    h.poll = [](void* p) {
        auto& self = *static_cast<Cinema*>(p);
        try {
            return self.poll();
        } catch (...) {
            self.failure = std::current_exception();
            return movies::Event::quit;
        }
    };
    h.dispatch = [](void* p) {
        auto& self = *static_cast<Cinema*>(p);
        const auto kind = self.event_.kind;
        if (kind == MenuEvent::Kind::move || kind == MenuEvent::Kind::press ||
            kind == MenuEvent::Kind::release)
            self.pointer_.push_back(self.event_);
    };
    h.peek = [](void* p) { return !static_cast<Cinema*>(p)->pointer_.empty(); };
    h.pop = [](void* p) { static_cast<Cinema*>(p)->pointer_.pop_front(); };
    h.early = [](void* p, uint32_t index, const formats::bink::Movie& movie) {
        const auto& self = *static_cast<Cinema*>(p);
        constexpr uint64_t milliseconds = 1000;
        const uint64_t elapsed = oa::platform::tick_ms() - self.started_;
        return self.window &&
               elapsed * movie.fps_numerator < milliseconds * index * movie.fps_denominator;
    };
    h.sleep = [](void*, uint32_t ms) { oa::platform::sleep_ms(ms); };
    h.clear = [](void* p, const present::surface::Frame& frame) {
        auto& self = *static_cast<Cinema*>(p);
        try {
            self.present(frame);
        } catch (...) {
            self.failure = std::current_exception();
        }
    };
    h.present = [](void* p,
                   std::string_view path,
                   const present::surface::Frame& frame,
                   const formats::bink::Frame& picture) {
        auto& self = *static_cast<Cinema*>(p);
        try {
            self.film = path;
            self.sound(picture);
            self.present(frame);
        } catch (...) {
            self.failure = std::current_exception();
        }
    };
    h.pause = [](void* p, bool paused) {
        auto& cinema = *static_cast<Cinema*>(p);
        if (cinema.sound_device)
            cinema.sound_device->pause(paused);
        if (auto* music = cinema.music) {
            if (paused)
                music->pause();
            else
                music->resume();
        }
    };
    h.open_menu = [](void* p, const char* name) { static_cast<Cinema*>(p)->open_menu(name); };
    return {assets, player, canvas, h};
}

} // namespace oa::kingdoms::app
