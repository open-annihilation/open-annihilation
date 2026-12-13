// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Decodes the sound that sits in front of each Bink f picture. One block is
// a real transform of interleaved channels. The first block is played as it
// stands. Later blocks blend their opening samples with the tail that the
// previous block did not play.

#include "sound.hpp"

#include "oa/base/bytes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace oa::formats::bink {
namespace {

constexpr int kCritical[] = {0,    100,  200,  300,  400,  510,   630,  770,  920,
                             1080, 1270, 1480, 1720, 2000, 2320,  2700, 3150, 3700,
                             4400, 5300, 6400, 7700, 9500, 12000, 15500};
constexpr int kRun[16] = {2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 32, 64};
constexpr float kBandStep = 0.6639999747276306f;
constexpr uint32_t kMaxSoundBytes = 1024 * 1024;
// Set in the high half of a track word when that track wants a transform
// this reader does not play.
constexpr uint32_t kUnplayedTransform = 0x1000U;

struct AudioBits {
    std::span<const uint8_t> data;
    size_t pos = 0;
    uint64_t buf = 0;
    int left = 0;
    bool bad = false;

    uint32_t get(int count) {
        if (bad || count <= 0)
            return 0;
        while (left < count) {
            if (pos >= data.size()) {
                bad = true;
                return 0;
            }
            uint32_t word = 0;
            for (int byte = 0; byte < 4; ++byte) {
                const size_t at = pos + static_cast<size_t>(byte);
                if (at < data.size())
                    word |= static_cast<uint32_t>(data[at]) << (8 * byte);
            }
            pos += 4;
            buf |= static_cast<uint64_t>(word) << left;
            left += 32;
        }
        const uint32_t mask = (uint32_t{1} << count) - 1U;
        const uint32_t value = static_cast<uint32_t>(buf) & mask;
        buf >>= static_cast<uint32_t>(count);
        left -= count;
        return value;
    }

    void drop_spare_bits() {
        buf = 0;
        left = 0;
    }
};

[[nodiscard]] uint32_t load32(std::span<const uint8_t> bytes, size_t offset) {
    return oa::base::bytes::load_le32(bytes.data() + offset);
}

[[nodiscard]] float read_float(AudioBits& bits) {
    const uint32_t word = bits.get(29);
    const int power = static_cast<int>(word & 31U);
    const int mantissa = static_cast<int>((word >> 5) & 0x7fffffU);
    double value = std::ldexp(static_cast<double>(mantissa), power - 23);
    if ((word & 0x10000000U) != 0)
        value = -value;
    return static_cast<float>(value);
}

[[nodiscard]] float band_scale(int value) {
    const float mid =
        static_cast<float>(static_cast<double>(value) * static_cast<double>(kBandStep));
    const double exponent = static_cast<double>(mid) * static_cast<double>(0.1f);
    return static_cast<float>(std::pow(10.0, exponent));
}

[[nodiscard]] int16_t clamp_sample(double scaled) {
    const long rounded = std::lrint(scaled);
    if (rounded > 32767)
        return 32767;
    if (rounded < -32768)
        return -32768;
    return static_cast<int16_t>(rounded);
}

void inverse_real(
    std::vector<double>& real, std::vector<double>& imag, const float* coeffs, int n
) {
    real.assign(static_cast<size_t>(n), 0.0);
    imag.assign(static_cast<size_t>(n), 0.0);
    real[0] = static_cast<double>(coeffs[0]);
    real[static_cast<size_t>(n / 2)] = static_cast<double>(coeffs[n]);
    for (int bin = 1; bin < n / 2; ++bin) {
        const double even = static_cast<double>(coeffs[2 * bin]);
        const double odd = static_cast<double>(coeffs[2 * bin + 1]);
        real[static_cast<size_t>(bin)] = even;
        imag[static_cast<size_t>(bin)] = -odd;
        real[static_cast<size_t>(n - bin)] = even;
        imag[static_cast<size_t>(n - bin)] = odd;
    }
    for (int index = 1, reversed = 0; index < n; ++index) {
        int bit = n >> 1;
        for (; (reversed & bit) != 0; bit >>= 1)
            reversed ^= bit;
        reversed ^= bit;
        if (index < reversed) {
            std::swap(real[static_cast<size_t>(index)], real[static_cast<size_t>(reversed)]);
            std::swap(imag[static_cast<size_t>(index)], imag[static_cast<size_t>(reversed)]);
        }
    }
    for (int length = 2; length <= n; length <<= 1) {
        const int half = length >> 1;
        const double angle = 6.28318530717958647692 / static_cast<double>(length);
        const double turn_real = std::cos(angle);
        const double turn_imag = std::sin(angle);
        for (int start = 0; start < n; start += length) {
            double twiddle_real = 1.0;
            double twiddle_imag = 0.0;
            for (int step = 0; step < half; ++step) {
                const size_t lo = static_cast<size_t>(start + step);
                const size_t hi = lo + static_cast<size_t>(half);
                const double mixed_real = real[hi] * twiddle_real - imag[hi] * twiddle_imag;
                const double mixed_imag = real[hi] * twiddle_imag + imag[hi] * twiddle_real;
                const double low_real = real[lo];
                const double low_imag = imag[lo];
                real[lo] = low_real + mixed_real;
                imag[lo] = low_imag + mixed_imag;
                real[hi] = low_real - mixed_real;
                imag[hi] = low_imag - mixed_imag;
                const double next_real = twiddle_real * turn_real - twiddle_imag * turn_imag;
                twiddle_imag = twiddle_real * turn_imag + twiddle_imag * turn_real;
                twiddle_real = next_real;
            }
        }
    }
}

[[nodiscard]] uint32_t mix_term(int32_t weight, int16_t sample, int overlap) {
    const int32_t product = weight * static_cast<int32_t>(sample);
    return static_cast<uint32_t>(product) / static_cast<uint32_t>(overlap);
}

void blend_overlap(AudioState::Track& track, std::vector<int16_t>& block) {
    const int overlap = track.overlap;
    if (!track.first) {
        for (int index = 0; index < overlap; ++index) {
            const uint32_t sum =
                mix_term(overlap - index, track.previous[static_cast<size_t>(index)], overlap) +
                mix_term(index, block[static_cast<size_t>(index)], overlap);
            block[static_cast<size_t>(index)] = static_cast<int16_t>(static_cast<uint16_t>(sum));
        }
    }
    const int tail = track.frame_len - overlap;
    for (int index = 0; index < overlap; ++index)
        track.previous[static_cast<size_t>(index)] = block[static_cast<size_t>(tail + index)];
    track.first = false;
}

[[nodiscard]] Error decode_block(
    AudioState& audio, const AudioState::Track& track, AudioBits& bits, const char*& detail
) {
    const int frame_len = track.frame_len;
    audio.coeffs.assign(static_cast<size_t>(frame_len) + 1, 0.f);
    audio.coeffs[0] = read_float(bits);
    const float nyquist = read_float(bits);
    audio.coeffs[1] = 0.f;
    audio.coeffs[static_cast<size_t>(frame_len)] = nyquist;
    if (bits.bad) {
        detail = "sound data ended early";
        return Error::bad_frame;
    }
    const int bands = static_cast<int>(track.bounds.size()) - 1;
    std::vector<float> scales(static_cast<size_t>(bands));
    for (int band = 0; band < bands; ++band) {
        scales[static_cast<size_t>(band)] = band_scale(static_cast<int>(bits.get(8)));
        if (bits.bad) {
            detail = "sound data ended early";
            return Error::bad_frame;
        }
    }
    int cursor = 2;
    int band = 0;
    float scale = scales.empty() ? 0.f : scales[0];
    while (band < bands && track.bounds[static_cast<size_t>(band)] < cursor) {
        scale = scales[static_cast<size_t>(band)];
        ++band;
    }
    while (cursor < frame_len) {
        int end = cursor + 8;
        if (bits.get(1) != 0)
            end = cursor + kRun[bits.get(4)] * 8;
        if (end > frame_len)
            end = frame_len;
        const uint32_t width = bits.get(4);
        if (bits.bad) {
            detail = "sound data ended early";
            return Error::bad_frame;
        }
        if (width == 0) {
            cursor = end;
            while (band < bands && track.bounds[static_cast<size_t>(band)] < cursor) {
                scale = scales[static_cast<size_t>(band)];
                ++band;
            }
            continue;
        }
        while (cursor < end) {
            while (band < bands && track.bounds[static_cast<size_t>(band)] <= cursor) {
                scale = scales[static_cast<size_t>(band)];
                ++band;
            }
            int coeff = static_cast<int>(bits.get(static_cast<int>(width)));
            if (coeff != 0) {
                if (bits.get(1) != 0)
                    coeff = -coeff;
                const float shaped = static_cast<float>(static_cast<float>(coeff) * scale);
                audio.coeffs[static_cast<size_t>(cursor)] = shaped;
            }
            if (bits.bad) {
                detail = "sound data ended early";
                return Error::bad_frame;
            }
            ++cursor;
        }
    }
    inverse_real(audio.real, audio.imag, audio.coeffs.data(), frame_len);
    audio.block.resize(static_cast<size_t>(frame_len));
    const double root = static_cast<double>(track.root);
    for (int index = 0; index < frame_len; ++index) {
        const float stored = static_cast<float>(audio.real[static_cast<size_t>(index)]);
        audio.block[static_cast<size_t>(index)] = clamp_sample(static_cast<double>(stored) * root);
    }
    return Error::none;
}

} // namespace

Error prepare_audio(
    std::span<const uint8_t> bytes, uint32_t count, AudioState& audio, const char*& detail
) {
    if (count == 0) {
        audio.tracks.clear();
        audio.heard.clear();
        return Error::none;
    }
    const size_t need = static_cast<size_t>(count) * 12;
    if (bytes.size() < need) {
        detail = "sound track table is truncated";
        return Error::truncated;
    }
    AudioState prepared;
    prepared.tracks.resize(count);
    for (uint32_t track = 0; track < count; ++track) {
        AudioState::Track& out = prepared.tracks[track];
        out.max_decoded = load32(bytes, static_cast<size_t>(track) * 4);
        const uint32_t packed = load32(bytes, static_cast<size_t>(count + track) * 4);
        out.id = load32(bytes, static_cast<size_t>(count * 2 + track) * 4);
        const uint32_t flags = packed >> 16;
        if ((flags & kUnplayedTransform) != 0) {
            detail = "sound uses a transform this reader does not play";
            return Error::unsupported;
        }
        out.rate = packed & 0xffffU;
        out.channels = ((packed >> 29) & 1U) + 1U;
        int length = 512;
        if (out.rate >= 44100)
            length = 2048;
        else if (out.rate >= 22050)
            length = 1024;
        out.frame_len = length * static_cast<int>(out.channels);
        out.overlap = out.frame_len >> 4;
        out.root = 1.f / std::sqrt(static_cast<float>(out.frame_len));
        out.previous.assign(static_cast<size_t>(out.overlap), 0);
        const int half = out.frame_len / 2;
        const int nyquist =
            static_cast<int>((static_cast<uint32_t>(out.rate) * out.channels + 1U) >> 1);
        out.bounds.clear();
        for (const int critical : kCritical) {
            if (critical >= nyquist)
                break;
            out.bounds.push_back(2 * ((critical * half) / nyquist));
        }
        out.bounds.push_back(out.frame_len);
        out.first = true;
    }
    audio.tracks.swap(prepared.tracks);
    audio.heard.clear();
    return Error::none;
}

void reset_audio(AudioState& audio) {
    for (AudioState::Track& track : audio.tracks) {
        track.first = true;
        std::fill(track.previous.begin(), track.previous.end(), int16_t{0});
    }
    audio.heard.clear();
}

Error decode_track(
    AudioState& audio,
    AudioState::Track& track,
    std::span<const uint8_t> payload,
    std::vector<int16_t>& samples,
    const char*& detail
) {
    // A frame may carry no sound bytes. That is silence, and the overlap
    // from the previous block stays where it is.
    if (payload.empty()) {
        samples.clear();
        return Error::none;
    }
    if (payload.size() < 4) {
        detail = "sound packet is truncated";
        return Error::truncated;
    }
    const uint32_t out_bytes = load32(payload, 0);
    if (out_bytes == 0) {
        samples.clear();
        return Error::none;
    }
    if ((out_bytes & 1U) != 0 || out_bytes > kMaxSoundBytes) {
        detail = "sound packet is larger than its track";
        return Error::bad_frame;
    }
    if (track.max_decoded != 0 && out_bytes > track.max_decoded) {
        detail = "sound packet is larger than its track";
        return Error::bad_frame;
    }
    if (track.rate == 0 || track.frame_len <= track.overlap) {
        detail = "sound track has no sample rate";
        return Error::bad_frame;
    }
    const bool was_first = track.first;
    std::vector<int16_t> saved_tail = track.previous;
    AudioBits bits;
    bits.data = payload.subspan(4);
    const int block_samples = track.frame_len - track.overlap;
    const uint32_t block_bytes = static_cast<uint32_t>(block_samples) * 2U;
    std::vector<int16_t> decoded;
    decoded.reserve(out_bytes / 2);
    uint32_t produced = 0;
    while (produced < out_bytes) {
        const size_t cursor = bits.pos;
        const Error error = decode_block(audio, track, bits, detail);
        if (error != Error::none) {
            track.first = was_first;
            track.previous.swap(saved_tail);
            return error;
        }
        bits.drop_spare_bits();
        if (bits.pos == cursor) {
            track.first = was_first;
            track.previous.swap(saved_tail);
            detail = "sound data ended early";
            return Error::bad_frame;
        }
        blend_overlap(track, audio.block);
        uint32_t take = block_bytes;
        if (take > out_bytes - produced)
            take = out_bytes - produced;
        const size_t count = take / 2;
        decoded.insert(
            decoded.end(),
            audio.block.begin(),
            audio.block.begin() + static_cast<std::ptrdiff_t>(count)
        );
        produced += take;
    }
    samples.swap(decoded);
    return Error::none;
}

} // namespace oa::formats::bink
