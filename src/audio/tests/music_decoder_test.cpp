// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The music decoder: the resampler, the stereo mix, every encoding against
// the samples it was made from, damaged files, and with --data every music
// file of the installed game.

#include "oa/audio/music_decoder.hpp"
#include "oa/audio/resampler.hpp"
#include "oa/base/sha256.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <string>
#include <vector>

using namespace oa::audio;

namespace {

[[noreturn]] void fail(const char* file, int line, const char* expression) {
    std::fprintf(stderr, "%s:%d: check failed: %s\n", file, line, expression);
    std::exit(1);
}

#define CHECK(expression)                                                                          \
    do {                                                                                           \
        if (!(expression))                                                                         \
            fail(__FILE__, __LINE__, #expression);                                                 \
    } while (false)

constexpr double tone_amplitude = 0.5 * 32767.0 / 32768.0;
constexpr float half_power = static_cast<float>(std::numbers::sqrt2 / 2.0);

const std::filesystem::path fixtures = OA_AUDIO_TEST_DATA;

// This run's own scratch directory, created on first use.
std::filesystem::path scratch_directory() {
    static const auto directory = oa::test::make_scratch_directory("oa-music-decoder-test");
    return directory;
}

void put_le(std::vector<uint8_t>& bytes, uint32_t value, int count) {
    for (int i = 0; i < count; ++i)
        bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// Writes a RIFF WAVE file of raw sample bytes.
void write_wave(
    const std::filesystem::path& path,
    uint16_t tag,
    uint32_t rate,
    uint16_t channels,
    uint16_t bits,
    const std::vector<uint8_t>& samples
) {
    std::vector<uint8_t> file{'R', 'I', 'F', 'F'};
    put_le(file, static_cast<uint32_t>(36 + 10 + samples.size()), 4);
    file.insert(file.end(), {'W', 'A', 'V', 'E'});
    // An unknown chunk of odd size, padded, comes first.
    file.insert(file.end(), {'n', 'o', 't', 'e'});
    put_le(file, 1, 4);
    file.insert(file.end(), {'x', 0});
    file.insert(file.end(), {'f', 'm', 't', ' '});
    put_le(file, 16, 4);
    put_le(file, tag, 2);
    put_le(file, channels, 2);
    put_le(file, rate, 4);
    put_le(file, rate * channels * bits / 8U, 4);
    put_le(file, channels * bits / 8U, 2);
    put_le(file, bits, 2);
    file.insert(file.end(), {'d', 'a', 't', 'a'});
    put_le(file, static_cast<uint32_t>(samples.size()), 4);
    file.insert(file.end(), samples.begin(), samples.end());
    std::ofstream(path, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
        );
}

// Decodes a whole file.
std::vector<float> decode_all(const std::filesystem::path& path, MusicDecoder& decoder) {
    std::string error;
    if (!decoder.open(path, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        fail(__FILE__, __LINE__, "decoder.open(path, error)");
    }
    std::vector<float> samples;
    while (decoder.decode(samples)) {
    }
    return samples;
}

double tone(double frequency, double frame, double rate) {
    return tone_amplitude * std::sin(2.0 * std::numbers::pi * frequency * frame / rate);
}

// Signal-to-error ratio of one decoded side against its expected samples,
// in decibels, leaving out `edge` frames at each end.
template <typename Expected>
double side_snr(const std::vector<float>& stereo, int side, std::size_t edge, Expected expected) {
    double signal = 0.0;
    double error = 0.0;
    const std::size_t frames = stereo.size() / 2;
    for (std::size_t frame = edge; frame + edge < frames; ++frame) {
        const double want = expected(static_cast<double>(frame));
        const double got = stereo[2 * frame + static_cast<std::size_t>(side)];
        signal += want * want;
        error += (got - want) * (got - want);
    }
    return error == 0.0 ? 999.0 : 10.0 * std::log10(signal / error);
}

void resampler_limits() {
    Resampler resampler;
    CHECK(!resampler.configure(resampler_min_rate - 1, 44100, 2));
    CHECK(!resampler.configure(44100, resampler_max_rate + 1, 2));
    CHECK(!resampler.configure(44100, 48000, 0));
    CHECK(!resampler.configure(44100, 48000, resampler_max_channels + 1));
    CHECK(resampler.configure(44100, 44100, 2) && resampler.passthrough());
    const std::vector<float> input{0.25F, -0.5F, 0.125F, 1.0F};
    std::vector<float> output;
    resampler.process(input, output);
    resampler.finish(output);
    CHECK(output == input);
}

void resampler_lengths_and_chunks() {
    // ceil(frames * out / in) frames, whatever the split of the input.
    const uint32_t rates[][2] = {
        {22050, 44100},
        {48000, 44100},
        {8000, 44100},
        {96000, 44100},
        {44101, 44100},
        {32000, 48000}
    };
    for (const auto& rate : rates) {
        for (const uint32_t frames : {1U, 5U, 999U, 4096U}) {
            std::vector<float> input(frames * 2);
            for (std::size_t i = 0; i < input.size(); ++i)
                input[i] = static_cast<float>(std::sin(0.01 * static_cast<double>(i)));
            Resampler whole;
            CHECK(whole.configure(rate[0], rate[1], 2));
            std::vector<float> once;
            whole.process(input, once);
            whole.finish(once);
            const uint64_t owed = (uint64_t{frames} * rate[1] + rate[0] - 1) / rate[0];
            CHECK(once.size() == owed * 2);
            Resampler pieces;
            CHECK(pieces.configure(rate[0], rate[1], 2));
            std::vector<float> split;
            std::size_t at = 0;
            for (std::size_t step = 1; at < frames; step = step * 3 + 1) {
                const std::size_t take = std::min<std::size_t>(step, frames - at);
                pieces.process(std::span<const float>(input).subspan(at * 2, take * 2), split);
                at += take;
            }
            pieces.finish(split);
            CHECK(split == once);
        }
    }
}

void resampler_quality() {
    // A constant stays constant to the ends, and a tone well inside the band
    // comes out within the error of 16-bit samples.
    Resampler resampler;
    CHECK(resampler.configure(22050, 44100, 1));
    std::vector<float> constant(500, 0.5F);
    std::vector<float> output;
    resampler.process(constant, output);
    resampler.finish(output);
    CHECK(output.size() == 1000);
    for (const float sample : output)
        CHECK(std::fabs(sample - 0.5F) < 1e-4F);

    for (const uint32_t rate : {11025U, 22050U, 32000U, 48000U, 96000U}) {
        std::vector<float> input(rate / 2);
        for (std::size_t i = 0; i < input.size(); ++i)
            input[i] = static_cast<float>(tone(1000.0, static_cast<double>(i), rate));
        CHECK(resampler.configure(rate, 44100, 1));
        output.clear();
        resampler.process(input, output);
        resampler.finish(output);
        double signal = 0.0;
        double error = 0.0;
        for (std::size_t frame = 64; frame + 64 < output.size(); ++frame) {
            const double want = tone(1000.0, static_cast<double>(frame), 44100.0);
            signal += want * want;
            error += (output[frame] - want) * (output[frame] - want);
        }
        CHECK(10.0 * std::log10(signal / error) > 85.0);
    }
}

void wave_formats() {
    const auto directory = scratch_directory();

    // Each depth scales by 2^-(bits-1); 8-bit is unsigned around 128.
    struct Case {
        uint16_t tag;
        uint16_t bits;
        std::vector<uint8_t> bytes; // one stereo frame
        float left;
        float right;
    };

    float quarter = 0.25F;
    uint32_t quarter_bits = 0;
    std::memcpy(&quarter_bits, &quarter, sizeof(quarter_bits));
    std::vector<uint8_t> float_frame;
    put_le(float_frame, quarter_bits, 4);
    put_le(float_frame, 0x80000000U | quarter_bits, 4);
    const Case cases[] = {
        {1, 8, {0xc0, 0x00}, 0.5F, -1.0F},
        {1, 16, {0x00, 0x40, 0x00, 0x80}, 0.5F, -1.0F},
        {1, 24, {0x00, 0x00, 0x40, 0xff, 0xff, 0xff}, 0.5F, -1.0F / 8388608.0F},
        {1, 32, {0x00, 0x00, 0x00, 0xc0, 0x01, 0x00, 0x00, 0x00}, -0.5F, 1.0F / 2147483648.0F},
        {3, 32, float_frame, 0.25F, -0.25F},
    };
    for (const auto& c : cases) {
        const auto path = directory / "format.wav";
        write_wave(path, c.tag, 44100, 2, c.bits, c.bytes);
        MusicDecoder decoder;
        const auto samples = decode_all(path, decoder);
        CHECK(decoder.codec() == MusicCodec::wave);
        CHECK(samples.size() == 2 && samples[0] == c.left && samples[1] == c.right);
    }
}

void wave_channel_mix() {
    const auto directory = scratch_directory();

    // Channel k of an n-channel file holds 0.5 for one frame each: the mix
    // of frame k is the share channel k adds to each side.
    struct Shares {
        float left;
        float right;
    };

    const float r = half_power;
    const std::vector<std::vector<Shares>> expected = {
        {{r, r}},
        {{1, 0}, {0, 1}},
        {{1, 0}, {0, 1}, {0, 0}},
        {{1, 0}, {0, 1}, {r, r}, {0.5F, 0.5F}},
        {{1, 0}, {0, 1}, {r, r}, {r, 0}, {0, r}},
        {{1, 0}, {0, 1}, {r, r}, {0, 0}, {r, 0}, {0, r}},
        {{1, 0}, {0, 1}, {r, r}, {0, 0}, {0.5F, 0.5F}, {r, 0}, {0, r}},
        {{1, 0}, {0, 1}, {r, r}, {0, 0}, {r, 0}, {0, r}, {r, 0}, {0, r}},
    };
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto channels = static_cast<uint16_t>(index + 1);
        std::vector<uint8_t> bytes;
        for (uint16_t frame = 0; frame < channels; ++frame)
            for (uint16_t channel = 0; channel < channels; ++channel)
                put_le(bytes, channel == frame ? 0x4000U : 0U, 2);
        const auto path = directory / "channels.wav";
        write_wave(path, 1, 44100, channels, 16, bytes);
        MusicDecoder decoder;
        const auto samples = decode_all(path, decoder);
        CHECK(decoder.source_channels() == channels);
        CHECK(samples.size() == std::size_t{channels} * 2);
        for (std::size_t frame = 0; frame < channels; ++frame) {
            CHECK(samples[2 * frame] == 0.5F * expected[index][frame].left);
            CHECK(samples[2 * frame + 1] == 0.5F * expected[index][frame].right);
        }
    }
}

void lossless_fixture() {
    // 24-bit FLAC: the samples of the noise it was made from, exactly.
    MusicDecoder decoder;
    const auto samples = decode_all(fixtures / "noise-44100-2-24.flac", decoder);
    CHECK(decoder.codec() == MusicCodec::flac && decoder.source_rate() == 44100);
    CHECK(samples.size() == 2000 * 2);
    uint32_t state = 1;
    for (const float sample : samples) {
        state = state * 1103515245U + 12345U;
        const auto top = static_cast<int32_t>(state & 0xffffff00U);
        CHECK(sample == static_cast<float>(top) / 2147483648.0F);
    }
}

void lossy_fixtures() {
    // MPEG audio, gapless: as many frames as the tone it was made from.
    MusicDecoder decoder;
    auto samples = decode_all(fixtures / "sine-44100-2.mp3", decoder);
    CHECK(decoder.codec() == MusicCodec::mp3);
    CHECK(samples.size() == 11025 * 2);
    CHECK(side_snr(samples, 0, 0, [](double f) { return tone(440, f, 44100); }) > 60.0);
    CHECK(side_snr(samples, 1, 0, [](double f) { return tone(880, f, 44100); }) > 60.0);

    // Mono Ogg Vorbis at 22050 Hz: both sides at 1/sqrt(2), at 44100 Hz.
    samples = decode_all(fixtures / "sine-22050-1.ogg", decoder);
    CHECK(decoder.codec() == MusicCodec::vorbis && decoder.source_rate() == 22050);
    CHECK(samples.size() == 11026 * 2);
    for (const int side : {0, 1})
        CHECK(side_snr(samples, side, 32, [](double f) {
                  return half_power * tone(440, f, 44100);
              }) > 35.0);

    // 5.1 Ogg Vorbis, in its own channel order: left adds front left,
    // centre and back left; the low-frequency channel is left out.
    samples = decode_all(fixtures / "sine-44100-6.ogg", decoder);
    CHECK(decoder.source_channels() == 6 && samples.size() == 11025 * 2);
    CHECK(side_snr(samples, 0, 32, [](double f) {
              return tone(440, f, 44100) +
                     half_power * (tone(880, f, 44100) + tone(1320, f, 44100));
          }) > 30.0);
    CHECK(side_snr(samples, 1, 32, [](double f) {
              return tone(660, f, 44100) +
                     half_power * (tone(880, f, 44100) + tone(1760, f, 44100));
          }) > 30.0);

    // FLAC at 48000 Hz, converted.
    samples = decode_all(fixtures / "sine-48000-2.flac", decoder);
    CHECK(samples.size() == 4410 * 2);
    CHECK(side_snr(samples, 0, 32, [](double f) { return tone(440, f, 44100); }) > 80.0);
    CHECK(side_snr(samples, 1, 32, [](double f) { return tone(880, f, 44100); }) > 80.0);
}

void damaged_files() {
    const auto directory = scratch_directory();
    std::string error;
    MusicDecoder decoder;
    CHECK(!decoder.open(directory / "missing.ogg", error) && !error.empty());
    CHECK(decoder.codec() == MusicCodec::none);
    std::vector<float> samples;
    CHECK(!decoder.decode(samples) && samples.empty());

    // Each fixture cut short at many lengths, and with its bytes flipped,
    // either fails to open or decodes to an end; it never reads out of
    // bounds or loops.
    for (const char* name :
         {"noise-44100-2-24.flac",
          "sine-44100-2.mp3",
          "sine-22050-1.ogg",
          "sine-44100-6.ogg",
          "sine-48000-2.flac"}) {
        std::ifstream in(fixtures / name, std::ios::binary);
        const std::vector<char> whole(
            (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
        );
        uint32_t state = 7;
        for (std::size_t cut = 0; cut < whole.size(); cut += 1 + cut / 3) {
            for (const bool flip : {false, true}) {
                std::vector<char> bytes(
                    whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(cut)
                );
                if (flip)
                    for (std::size_t i = 0; i < bytes.size(); i += 97) {
                        state = state * 1103515245U + 12345U;
                        bytes[i] = static_cast<char>(bytes[i] ^ static_cast<char>(state >> 24));
                    }
                const auto path = directory / "damaged.bin";
                std::ofstream(path, std::ios::binary)
                    .write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                if (!decoder.open(path, error))
                    continue;
                samples.clear();
                std::size_t blocks = 0;
                while (decoder.decode(samples) && blocks < 10000)
                    ++blocks;
                CHECK(blocks < 10000);
            }
        }
    }

    // A chunk longer than any file ends the walk instead of seeking back.
    std::vector<uint8_t> huge{
        'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'j', 'u', 'n', 'k'
    };
    put_le(huge, 0xfffffff0U, 4);
    std::ofstream(directory / "huge.wav", std::ios::binary)
        .write(
            reinterpret_cast<const char*>(huge.data()), static_cast<std::streamsize>(huge.size())
        );
    CHECK(!decoder.open(directory / "huge.wav", error));

    // WAVE files the decoder refuses.
    const std::vector<uint8_t> frame{0, 0, 0, 0};
    write_wave(directory / "adpcm.wav", 2, 44100, 2, 4, frame);
    CHECK(!decoder.open(directory / "adpcm.wav", error));
    CHECK(error.find("0x0002") != std::string::npos);

    // One mono IMA ADPCM block: predictor 0, then nibbles 1 and 0.
    // Step 7, nibble 1 adds 1, nibble 0 adds 0.
    std::vector<uint8_t> ima{'R', 'I', 'F', 'F'};
    const std::vector<uint8_t> block{0x00, 0x00, 0x00, 0x00, 0x01};
    put_le(ima, static_cast<uint32_t>(4 + 8 + 20 + 8 + block.size()), 4);
    ima.insert(ima.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    put_le(ima, 20, 4);
    put_le(ima, wave_format_ima_adpcm, 2);
    put_le(ima, 1, 2);
    put_le(ima, 44100, 4);
    put_le(ima, 44100 / 2, 4);
    put_le(ima, 5, 2); // block align
    put_le(ima, 4, 2);
    put_le(ima, 2, 2);
    put_le(ima, 3, 2); // samples per block, header plus two nibbles
    ima.insert(ima.end(), {'d', 'a', 't', 'a'});
    put_le(ima, static_cast<uint32_t>(block.size()), 4);
    ima.insert(ima.end(), block.begin(), block.end());
    std::ofstream(directory / "ima.wav", std::ios::binary)
        .write(reinterpret_cast<const char*>(ima.data()), static_cast<std::streamsize>(ima.size()));
    int16_t decoded[3]{};
    CHECK(decode_ima_adpcm_block(block, 1, 3, decoded) == 3);
    CHECK(decoded[0] == 0 && decoded[1] == 1 && decoded[2] == 1);
    CHECK(decoder.open(directory / "ima.wav", error));
    CHECK(decoder.source_rate() == 44100 && decoder.source_channels() == 1);
    samples.clear();
    CHECK(decoder.decode(samples));
    CHECK(samples.size() >= 2);
    write_wave(directory / "nine.wav", 1, 44100, 9, 16, std::vector<uint8_t>(18));
    CHECK(!decoder.open(directory / "nine.wav", error));
    write_wave(directory / "slow.wav", 1, resampler_min_rate - 1, 1, 16, frame);
    CHECK(!decoder.open(directory / "slow.wav", error));
}

// Every music file of the installed game decodes to its end.
void installed_music(const std::filesystem::path& game_dir) {
    std::filesystem::path music;
    std::error_code error;
    for (std::filesystem::directory_iterator it(game_dir, error), end; !error && it != end;
         it.increment(error)) {
        std::string name = it->path().filename().string();
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (name == "music" && it->is_directory(error))
            music = it->path();
    }
    if (music.empty())
        oa::test::skip_test("the installed music", "the install has no music folder");
    int files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(music)) {
        if (!entry.is_regular_file())
            continue;
        MusicDecoder decoder;
        const auto samples = decode_all(entry.path(), decoder);
        const double seconds = static_cast<double>(samples.size() / 2) / music_output_rate;
        std::printf(
            "%s: %u Hz, %u channels, %.2f s\n",
            entry.path().filename().string().c_str(),
            decoder.source_rate(),
            decoder.source_channels(),
            seconds
        );
        CHECK(seconds > 10.0);
        ++files;
    }
    CHECK(files > 0);
}

// First ten seconds of each installed music track, as interleaved 16-bit
// samples at the file's own rate. These are the Microsoft IMA ADPCM bytes.
constexpr const char* track_ten_seconds_sha256[] = {
    "fd3562e63249cea25992c0a18def05a6d5c59fca336683591b372abcd8b2ef15",
    "960c478c6e24c0ce48a76c895e5ce67fda24559231155cd13384b7e0a6a41800",
    "1f48e89ccb8887f466c9d668e2f5a2d17c03e22a670b7132bad6e81c9bdcd42a",
    "d65e203c5caaf1f867e1ef4b4c4cbee89eb4c503b465eb5b77f1450b2101e10d",
    "f7ec15783769c628c8a7c524966b61fb654b0dc945bdc0a7d52bc8ee52d77652",
    "40c0b23c06766dca924e8c29201e9abd5d2673c6502b9d52b115290a372b28d9",
    "0762a3bfade2d871d1145f923badfe31af079077fdf080cd730afe04a14de99a",
    "2f839ecfb265a403e3169f34de4aca7e36ac716ca47d5a7fb41ad676d7651191",
    "0085d79b7f7f34e907e18c265e47425f78a0793b9b3271499faef88cc357118c",
    "366ddd75b3a734d12b051fe74e956d659cb43ebd10f40c5887c15ea5c183f061",
    "0e9ac2981cfce48b97d0cbc421e05c21093dd2326ae14d619d1134d5554f839d",
    "a4f40d03a760ec3cf91bc2357ea4d62fbf564dfcd4318cc0d8a8eee339bde35b",
    "76bc5749775731e8cf44f3418f650f333c066ff8b278cf6b50866ac5a2f7f59c",
    "55894e643285321641b55a08a03131030f83caab397524de974a88601ee6ed20",
    "d8f945f3ce56ffb37e272198b40e0b4410eeaaf1d67469968325d449ac188a45",
    "65af10aec64b78d332deb37e85ae606b4321f929a57e86574d5d2bd471d2d3c0",
    "6a55b2d1df8f4c3a04fdf6650fc6dd658bda6c63068e10389337bf27a992871c",
    "f7a045433b465ed1c0d46c9e18e171f10e8bace8fba40a780850b8436b36e98e",
    "f3eca72b1ed3d2f4c837642f7308722d3d0b436014b5e8568d437a4f2bcd30a3",
    "f87edae4eb7818e563e477d56acbb9386f4d626313c370c7b4ccf0c13ba9fcbe",
};

std::string lower_name(std::filesystem::path path) {
    std::string name = path.filename().string();
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return name;
}

// Every music track of the Kingdoms installation: the whole file plays, and
// the first ten seconds match the pinned decode.
void kingdoms_music(const std::filesystem::path& game_dir) {
    std::filesystem::path music;
    std::error_code failure;
    for (std::filesystem::directory_iterator it(game_dir, failure), end; !failure && it != end;
         it.increment(failure)) {
        if (lower_name(it->path()) == "music" && it->is_directory(failure))
            music = it->path();
    }
    if (music.empty())
        oa::test::skip_test("Kingdoms music", "the install has no music folder");
    int files = 0;
    bool seen[20]{};
    for (const auto& entry : std::filesystem::directory_iterator(music)) {
        if (!entry.is_regular_file())
            continue;
        const std::string name = lower_name(entry.path());
        if (name.size() < 9 || name.rfind(".wav") != name.size() - 4)
            continue;
        const int track = std::atoi(name.c_str() + 5);
        CHECK(track >= 1 && track <= 20);
        CHECK(!seen[track - 1]);
        seen[track - 1] = true;

        const auto bytes = [&] {
            std::ifstream in(entry.path(), std::ios::binary);
            return std::vector<uint8_t>(
                (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
            );
        }();
        std::size_t offset = 12;
        const uint8_t* format = nullptr;
        std::size_t format_size = 0;
        std::size_t data_at = 0;
        uint32_t data_size = 0;
        while (offset + 8 <= bytes.size()) {
            const uint32_t chunk = static_cast<uint32_t>(
                bytes[offset + 4] | (bytes[offset + 5] << 8) | (bytes[offset + 6] << 16) |
                (bytes[offset + 7] << 24)
            );
            if (std::memcmp(bytes.data() + offset, "fmt ", 4) == 0) {
                format = bytes.data() + offset + 8;
                format_size = chunk;
            }
            if (std::memcmp(bytes.data() + offset, "data", 4) == 0) {
                data_at = offset + 8;
                data_size = chunk;
                break;
            }
            offset += 8 + chunk + (chunk & 1U);
        }
        CHECK(format != nullptr && format_size >= 20 && data_size > 0);
        const uint16_t tag = static_cast<uint16_t>(format[0] | (format[1] << 8));
        const uint16_t channels = static_cast<uint16_t>(format[2] | (format[3] << 8));
        const uint32_t rate = static_cast<uint32_t>(
            format[4] | (format[5] << 8) | (format[6] << 16) | (format[7] << 24)
        );
        const uint16_t align = static_cast<uint16_t>(format[12] | (format[13] << 8));
        const uint16_t per_block = static_cast<uint16_t>(format[18] | (format[19] << 8));
        CHECK(tag == wave_format_ima_adpcm);
        CHECK(channels == 2 && rate == 22050 && align > 0);
        const uint32_t want = rate * 10 * channels;
        std::vector<int16_t> samples(want);
        std::vector<int16_t> block_samples(static_cast<std::size_t>(per_block) * channels);
        uint32_t filled = 0;
        uint32_t cursor = 0;
        while (filled < want && cursor + align <= data_size &&
               data_at + cursor + align <= bytes.size()) {
            const auto got = decode_ima_adpcm_block(
                std::span<const uint8_t>(bytes.data() + data_at + cursor, align),
                channels,
                per_block,
                block_samples
            );
            CHECK(got > 0);
            const uint32_t copy = std::min(got * channels, want - filled);
            std::copy_n(block_samples.begin(), copy, samples.begin() + filled);
            filled += copy;
            cursor += align;
        }
        CHECK(filled >= want);
        const auto digest = oa::base::sha256::digest_of(
            std::span<const uint8_t>(
                reinterpret_cast<const uint8_t*>(samples.data()), want * sizeof(int16_t)
            )
        );
        const auto text = oa::base::sha256::to_hex(digest);
        const std::string hex(text.begin(), text.end());
        if (hex != track_ten_seconds_sha256[track - 1]) {
            std::fprintf(stderr, "track %d digest %s\n", track, hex.c_str());
            CHECK(hex == track_ten_seconds_sha256[track - 1]);
        }

        MusicDecoder decoder;
        std::string error;
        CHECK(decoder.open(entry.path(), error));
        CHECK(decoder.codec() == MusicCodec::wave);
        CHECK(decoder.source_rate() == 22050 && decoder.source_channels() == 2);
        std::vector<float> block;
        uint64_t frames = 0;
        while (decoder.decode(block)) {
            frames += block.size() / 2;
            block.clear();
        }
        const double seconds = static_cast<double>(frames) / music_output_rate;
        std::printf("%s: %.2f s\n", name.c_str(), seconds);
        CHECK(seconds > 10.0);
        ++files;
    }
    CHECK(files == 20);
    for (bool track : seen)
        CHECK(track);
}

} // namespace

int main(int argc, char** argv) {
    bool kingdoms = false;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--kingdoms") == 0)
            kingdoms = true;
    if (kingdoms) {
        kingdoms_music(oa::test::require_kingdoms_game_directory("Kingdoms music"));
        return 0;
    }
    if (oa::test::game_data_requested(argc, argv)) {
        installed_music(oa::test::require_game_directory("the installed music"));
        return 0;
    }
    resampler_limits();
    resampler_lengths_and_chunks();
    resampler_quality();
    wave_formats();
    wave_channel_mix();
    lossless_fixture();
    lossy_fixtures();
    damaged_files();
    std::filesystem::remove_all(scratch_directory());
    std::puts("music decoder: ok");
    return 0;
}
