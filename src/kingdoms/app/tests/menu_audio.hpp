// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/audio/sound_output.hpp"
#include "oa/test/check.hpp"

#include <chrono>
#include <memory>
#include <string>
#include <thread>

namespace {
/// Observe the menu's stream separately from the movie soundtrack.
struct MenuMusic : oa::audio::OutputStream {
    std::string events{};

    /// Reject unsolicited samples on the observation stream.
    bool put(const void*, int32_t) override { return false; }

    /// Complete immediately because the observer has no buffer.
    bool flush() override { return true; }

    /// No submitted bytes await playback.
    int32_t queued_bytes() override { return 0; }

    /// The observer holds no converted audio.
    int32_t available_bytes() override { return 0; }

    /// Discarding an empty buffer needs no work.
    void clear() override {}

    /// Accept the gain without changing sample data.
    bool set_gain(float) override { return true; }

    /// Record when the movie takes over the audio device.
    bool pause() override {
        events += "pause ";
        return true;
    }

    /// Record the return to the menu.
    bool resume() override {
        events += "resume";
        return true;
    }

    /// The test drives the stream on one thread, so no lock is needed.
    void lock() override {}

    /// The caller holds no stream lock.
    void unlock() override {}
};

/// Pull the decoded music separately from the pictures' pushed samples.
struct MovieAudio final : oa::audio::SoundOutput {
    unsigned starts{};
    unsigned stops{};
    unsigned packets{};
    unsigned releases{};
    unsigned resumes{};
    bool available{};
    std::string music{};
    unsigned blocks{};
    unsigned active_music{};
    bool drain{};
    float volume{};

    struct Playlist final : MenuMusic {
        MovieAudio& device;
        oa::audio::StreamFeed feed;
        void* context;
        bool playing{};

        /// Keep the decoder callback and its owner for the first playback request.
        Playlist(MovieAudio& output, oa::audio::StreamFeed read, void* owner)
            : device(output), feed(read), context(owner) {}

        /// Record closure in sequence with the next track opening.
        ~Playlist() override { device.music += "close "; }

        /// Save the gain applied to the menu track.
        bool set_gain(float gain) override {
            device.volume = gain;
            return true;
        }

        /// Count a block of decoded samples delivered by the music player.
        bool put(const void* samples, int32_t size) override {
            OA_CHECK(samples && size > 0);
            ++device.blocks;
            return true;
        }

        /// Keep a stereo sample queued until the test drains the track.
        int32_t queued_bytes() override { return device.drain ? 0 : 8; }

        /// Record suspension for a movie or shutdown.
        bool pause() override {
            OA_CHECK(device.active_music == 1);
            --device.active_music;
            device.music += "pause ";
            return true;
        }

        /// Request the first decoded block on start and retain the stream on resume.
        bool resume() override {
            OA_CHECK(device.active_music == 0);
            ++device.active_music;
            device.music += playing ? "resume " : "play ";
            if (!playing) {
                playing = true;
                const auto before = device.blocks;
                const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                while (before == device.blocks && std::chrono::steady_clock::now() < limit) {
                    feed(context, *this, 4096);
                    std::this_thread::yield();
                }
                OA_CHECK(device.blocks > before);
            }
            return true;
        }
    };

    struct Track final : MenuMusic {
        MovieAudio& device;

        /// Send the movie soundtrack counters to the same output as the music.
        explicit Track(MovieAudio& output) : device(output) {}

        /// Count closure of a movie soundtrack, including a chapter that ends.
        ~Track() override { ++device.releases; }

        /// Count starts of the movie soundtrack.
        bool resume() override {
            ++device.resumes;
            return true;
        }

        /// Count nonempty packets submitted by the movie.
        bool put(const void* samples, int32_t size) override {
            OA_CHECK(samples && size > 0);
            OA_CHECK(device.active_music == 0);
            ++device.packets;
            return true;
        }
    };

    /// Count device starts and simulate the selected device availability.
    bool start(std::string&) override {
        ++starts;
        return available;
    }

    /// Count matching device shutdowns.
    void stop() override { ++stops; }

    /// Report an open device only after a successful start.
    bool started() const override { return starts > stops && available; }

    /// Open a pull stream for stereo menu music or a push stream for movie audio.
    std::unique_ptr<oa::audio::OutputStream> open_stream(
        const oa::audio::StreamFormat& format,
        oa::audio::StreamFeed feed,
        void* context,
        std::string&
    ) override {
        if (feed) {
            if (format.sample == oa::audio::SampleFormat::u8 ||
                format.sample == oa::audio::SampleFormat::s16)
                return std::make_unique<MenuMusic>();
            OA_CHECK(format.sample == oa::audio::SampleFormat::f32);
            OA_CHECK(format.channels == 2 && format.rate == 44100);
            return std::make_unique<Playlist>(*this, feed, context);
        }
        return std::make_unique<Track>(*this);
    }

    /// No platform driver is involved in these checks.
    std::string driver_name() const override { return {}; }

    /// The test device supplies no diagnostic text.
    std::string last_error() const override { return {}; }
};

} // namespace
