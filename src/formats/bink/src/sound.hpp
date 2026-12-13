// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound state for one open movie. The public header only forward-declares
// this, so the sample buffers stay out of the picture API.
#pragma once

#include "oa/formats/bink.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace oa::formats::bink {

struct AudioState {
    struct Track {
        /// Samples per second. Zero when the track declares none.
        uint32_t rate = 0;
        /// 1 or 2. Channels are interleaved in one block.
        uint32_t channels = 1;
        /// Identifier stored with the track. Playback does not use it.
        uint32_t id = 0;
        /// Most decoded bytes the track says one frame may hold. Zero means
        /// the file did not name a cap.
        uint32_t max_decoded = 0;
        /// Samples in one transform, counting every channel.
        int frame_len = 0;
        /// Samples blended with the previous block. They are not played.
        int overlap = 0;
        /// Scale applied when a transform sample becomes a signed 16-bit value.
        float root = 0;
        /// Coefficient index where each band starts, plus a final sentinel
        /// at `frame_len`.
        std::vector<int> bounds;
        /// True until the first block of this track has been decoded.
        bool first = true;
        /// Tail of the previous block, `overlap` samples long.
        std::vector<int16_t> previous;
    };

    std::vector<Track> tracks;
    /// Samples of the frame most recently decoded, for a repeat paint.
    std::vector<Sound> heard;
    std::vector<double> real;
    std::vector<double> imag;
    std::vector<float> coeffs;
    std::vector<int16_t> block;
};

/// Reads the track table that follows the movie flags.
///
/// `bytes` is `count` groups of three little-endian words: the largest
/// decoded size, the rate and flags, then the track id.
///
/// @param bytes the track table
/// @param count how many tracks the header named
/// @param[out] audio the sound state; untouched when the result is not none
/// @param[out] detail a short reason when the result is not none
/// @return none when every track uses the real transform
[[nodiscard]] Error prepare_audio(
    std::span<const uint8_t> bytes, uint32_t count, AudioState& audio, const char*& detail
);

/// Forgets overlap, so the next block is the first block again.
///
/// @param audio the sound state
void reset_audio(AudioState& audio);

/// Decodes one track's packet into interleaved signed 16-bit samples.
///
/// The packet is a byte count of decoded sound, then the compressed blocks.
/// A zero count yields no samples and leaves the overlap unchanged. On
/// failure the track's overlap is left as it was.
///
/// @param audio scratch buffers and the track
/// @param track the track to advance
/// @param payload the size word and the compressed bytes
/// @param[out] samples the played samples; untouched when the result is not none
/// @param[out] detail a short reason when the result is not none
/// @return none when the packet was consumed
[[nodiscard]] Error decode_track(
    AudioState& audio,
    AudioState::Track& track,
    std::span<const uint8_t> payload,
    std::vector<int16_t>& samples,
    const char*& detail
);

} // namespace oa::formats::bink
