// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/audio/software_mixer.hpp"

namespace oa::test {

/// Drives the shared software mixer from a test in place of the system clock.
class HandMixedOutput final : public oa::audio::SoundOutput {
  public:

    /// Needs no system device.
    /// @return true because the mixer is ready on construction
    bool start(std::string&) override { return true; }

    /// Leaves each stream with its owner until destruction.
    void stop() override {}

    /// Reports the availability of the software mixer.
    /// @return true throughout the lifetime of the output
    bool started() const override { return true; }

    /// Connects the source to the same mixer used by the system output.
    /// @param format representation and rate of the input samples
    /// @param feed optional callback to supply more frames
    /// @param context passed back to the feed
    /// @param error receives a description on failure
    /// @return a paused stream or null on failure
    std::unique_ptr<oa::audio::OutputStream> open_stream(
        const oa::audio::StreamFormat& format,
        oa::audio::StreamFeed feed,
        void* context,
        std::string& error
    ) override {
        return mixer.open_stream(format, feed, context, error);
    }

    /// Identifies how playback advances.
    /// @return the test driver name
    std::string driver_name() const override { return "by hand"; }

    /// Reports device errors separately from stream errors.
    /// @return an empty string because no device is opened
    std::string last_error() const override { return ""; }

    /// Mixes the next frames.
    /// @param frames number of stereo frames
    /// @return interleaved left and right samples
    std::vector<int16_t> mix(uint32_t frames) {
        std::vector<int16_t> out(
            static_cast<std::size_t>(frames) * oa::audio::mixer_output_channels
        );
        mixer.mix(out.data(), frames);
        return out;
    }

    oa::audio::SoftwareMixer mixer{oa::audio::MixerLock{}};
};

} // namespace oa::test
