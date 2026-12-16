// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "audio_test_support.hpp"
#include "oa/audio/mixer.hpp"
#include "oa/audio/spatial_gain.hpp"
#include "oa/test/check.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

using namespace oa::audio;
using audio_test::require;

namespace {

struct Rig {
    audio_test::FakeSink sink;
    audio_test::FakeMusic music;
    audio_test::FakeTimers timers;
    audio_test::FakeFiles files;
    std::unique_ptr<Mixer> mixer = audio_test::make_mixer(sink, music, timers, files);
};

SampleId make_sample(Rig& rig, uint32_t bytes = 4) {
    std::vector<uint8_t> pcm(bytes, 0x42);
    auto cursor = wave_cursor(pcm.data(), static_cast<uint32_t>(pcm.size()));
    return mixer_create_sample(*rig.mixer, cursor, bytes, PcmFormat{11025, 8, 1});
}

void init_and_device() {
    Rig rig;
    Mixer& m = *rig.mixer;
    require(m.voice_limit == 8 && m.voice_serial == 1 && m.voice_count == 0, "voice defaults");
    require(
        m.voice_rules.repeating_limit == 1 &&
            m.voice_rules.copy_limit == static_cast<int32_t>(sample_buffers) &&
            !m.voice_rules.drop_unless_lower_priority,
        "voice rules"
    );
    require(m.min_distance == 1.0F && m.max_distance == 1.0e20F, "distance defaults");
    require(m.wave_out_count == 2 && m.aux_device == 1, "first cd-audio aux line chosen");
    require(m.saved_wave_out_volume == 0x1234, "low word of the first wave output volume");
    require(m.saved_aux_volume == 0x1000 && m.music_volume == 0x1000, "aux volume low word");
    require(m.stream.timer == no_timer, "no pending stream");

    require(mixer_open_device(m, PcmFormat{11025, 16, 2}), "device opens");
    require(m.primary.sample_rate == 11025 && m.primary.channels == 2, "primary format stored");

    Rig missing;
    missing.sink.open_result = DeviceResult::no_driver;
    require(!mixer_open_device(*missing.mixer, PcmFormat{11025, 16, 2}), "no driver fails");
    require(mixer_no_driver(*missing.mixer), "no driver recorded");

    Rig bad_format;
    bad_format.sink.format_result = DeviceResult::failed;
    require(!mixer_open_device(*bad_format.mixer, PcmFormat{11025, 16, 2}), "format fails");
    require(
        !mixer_no_driver(*bad_format.mixer) && bad_format.sink.closes == 1,
        "other failure tears down without no_driver"
    );
}

void voices() {
    Rig rig;
    Mixer& m = *rig.mixer;
    const SampleId a = make_sample(rig);
    require(a != no_sample, "sample created");
    require(rig.sink.at(m.samples[a - 1].buffers[0]).bytes[0] == 0x42, "sample bytes written");

    std::vector<uint8_t> short_pcm(2);
    auto short_cursor = wave_cursor(short_pcm.data(), 2);
    require(
        mixer_create_sample(m, short_cursor, 4, PcmFormat{11025, 8, 1}) == no_sample,
        "short source rejected"
    );

    // The first play reuses the sample's own idle buffer.
    VoicePosition where{1, 2, 3};
    require(mixer_play_sample(m, a, volume_near, &where), "play");
    const BufferHandle first = m.samples[a - 1].buffers[0];
    require(m.voices[0].buffer == first && m.voices[0].stamp == 2 && m.voice_count == 1, "voice 0");
    require(rig.sink.at(first).volume == volume_near, "volume applied");
    require(rig.sink.at(first).spatial.mode == SpatialMode::disabled, "3D off by default");

    mixer_enable_spatial(m);
    mixer_set_distance_range(m, 5.0F, 50.0F);
    // Busy buffer: duplicates are made for the next three plays.
    for (int i = 0; i < 3; ++i)
        require(mixer_play_sample(m, a, volume_far, &where), "duplicate play");
    require(m.samples[a - 1].buffers[3] != no_buffer, "four buffers exist");
    const auto& dup = rig.sink.at(m.samples[a - 1].buffers[1]);
    require(
        dup.spatial.mode == SpatialMode::normal && dup.spatial.x == 1.0F &&
            dup.spatial.min_distance == 5.0F && dup.spatial.max_distance == 50.0F,
        "3D placement"
    );

    // With four busy buffers the furthest-played one restarts.
    rig.sink.at(m.samples[a - 1].buffers[2]).position = 99;
    rig.sink.at(m.samples[a - 1].buffers[1]).position = 50;
    require(mixer_play_sample(m, a, volume_near, nullptr), "restart play");
    require(rig.sink.at(m.samples[a - 1].buffers[2]).position == 0, "furthest restarted");
    require(m.voice_count == 5, "voice count");

    // Reaching the limit evicts the oldest non-looping voice.
    mixer_set_voice_limit(m, 5);
    const SampleId b = make_sample(rig);
    require(mixer_play_sample(m, b, volume_near, nullptr), "evicting play");
    require(!rig.sink.at(first).playing && m.voice_count == 5, "oldest voice stopped");
    require(m.voices[0].buffer == m.samples[b - 1].buffers[0], "freed slot reused");

    mixer_release_sample(m, b);
    require(m.voices[0].buffer == no_buffer && m.voice_count == 4, "release forgets voices");
    require(mixer_sample(m, b) == nullptr, "sample freed");
}

void looping_and_collect() {
    Rig rig;
    Mixer& m = *rig.mixer;
    const SampleId a = make_sample(rig);
    const SampleId b = make_sample(rig);
    require(mixer_play_looping(m, a, 0), "looping voice");
    require(
        rig.sink.at(m.samples[a - 1].buffers[0]).looping && m.voices[0].repeating == 1,
        "looping marked"
    );
    require(!mixer_play_looping(m, b, 0), "second looping voice refused");

    mixer_set_voice_limit(m, 1);
    require(!mixer_play_sample(m, b, 0, nullptr), "only looping voices cannot be evicted");
    mixer_set_voice_limit(m, 8);

    require(mixer_play_sample(m, b, 0, nullptr), "plain voice");
    rig.sink.at(m.samples[b - 1].buffers[0]).playing = false;
    mixer_collect_finished(m);
    require(m.voices[1].buffer == no_buffer && m.voice_count == 1, "finished voice collected");

    mixer_stop_voices(m);
    require(m.voice_count == 0 && m.voices[0].repeating == 1, "stop keeps looping marks");
}

void transients_and_files() {
    Rig rig;
    Mixer& m = *rig.mixer;
    rig.files.files["sounds/beep.wav"] = audio_test::make_riff(22050, 8, 1, {1, 2, 3, 4});
    VoicePosition where{};
    require(mixer_play_wave_file(m, "sounds/beep.wav", volume_near, &where), "transient play");
    require(m.transients[0] != no_sample && m.voice_count == 1, "transient slot and voice");
    const auto& buffer = rig.sink.at(m.samples[m.transients[0] - 1].buffers[0]);
    require(buffer.format.sample_rate == 22050 && buffer.bytes.size() == 4, "riff data loaded");

    const SampleId loaded = mixer_load_sample(m, "sounds/beep.wav");
    require(loaded != no_sample && m.transients[1] == no_sample, "sample mode");
    require(!mixer_play_wave_file(m, "sounds/missing.wav", 0, nullptr), "missing file");

    const SampleId transient = m.transients[0];
    rig.sink.at(m.samples[transient - 1].buffers[0]).playing = false;
    mixer_collect_finished(m);
    require(
        m.transients[0] == no_sample && mixer_sample(m, transient) == nullptr,
        "finished transient freed"
    );
}

void stream() {
    Rig rig;
    Mixer& m = *rig.mixer;
    // 8-bit mono at 4 Hz: an 8-byte buffer in two 4-byte halves.
    rig.files.files["talk.wav"] = audio_test::make_riff(4, 8, 1, {1, 2, 3, 4, 5, 6});
    require(mixer_schedule_stream(m, "talk.wav", -100, 45), "scheduled");
    require(mixer_stream_busy(m) && rig.timers.timers[0].interval == 45, "pending start");
    rig.timers.fire(m.stream.timer);
    require(m.stream.timer == no_timer && m.stream.buffer != no_buffer, "stream started");
    auto& buffer = rig.sink.at(m.stream.buffer);
    require(buffer.looping && buffer.volume == -100 && m.stream.half_bytes == 4, "stream buffer");
    require(
        std::memcmp(buffer.bytes.data(), "\1\2\3\4", 4) == 0 && m.stream.write_offset == 4,
        "first half filled"
    );

    // Playing the first half: the second half is refilled with the tail.
    buffer.position = 1;
    mixer_update_stream(m);
    const uint8_t second[4] = {5, 6, 0x80, 0x80};
    require(std::memcmp(buffer.bytes.data() + 4, second, 4) == 0, "tail padded with silence");
    require(m.stream.end_offset == 6 && m.stream.write_offset == 0, "end marker recorded");
    mixer_update_stream(m);
    require(m.stream.write_offset == 0, "no refill while the written half is ahead");

    buffer.position = 5;
    mixer_update_stream(m);
    const uint8_t silence[4] = {0x80, 0x80, 0x80, 0x80};
    require(
        std::memcmp(buffer.bytes.data(), silence, 4) == 0 && m.stream.write_offset == 4,
        "silence half written after the end"
    );
    mixer_update_stream(m);
    require(m.stream.buffer != no_buffer, "still playing the tail");

    buffer.position = 1;
    mixer_update_stream(m);
    require(m.stream.buffer == no_buffer && !mixer_stream_busy(m), "stream ends after its data");
}

void volumes() {
    Rig rig;
    Mixer& m = *rig.mixer;
    require(!mixer_set_wave_out_volume(m, 0x12345), "all devices accept");
    require(rig.sink.wave_out_volumes[0] == 0xffffffffU, "clamped and duplicated per channel");
    rig.sink.wave_out_accepts[1] = false;
    require(mixer_set_wave_out_volume(m, -5), "rejection reported");
    require(rig.sink.wave_out_volumes[1] == 0, "negative clamps to zero");

    require(mixer_set_music_volume(m, 0x200, false) && m.music_volume == 0x200, "music stored");
    m.cd.fade_step = -3;
    require(
        mixer_set_music_volume(m, 0x300, false) && m.music_volume == 0x200, "ignored during fade"
    );
    require(
        mixer_set_music_volume(m, 0x100, true) && m.music_volume == 0x200 &&
            rig.music.aux_sets.back() == 0x01000100U,
        "transient level applied, not stored"
    );
    m.cd.fade_step = 0;
    mixer_restore_volumes(m);
    require(
        rig.sink.wave_out_volumes[0] == 0x12341234U && m.music_volume == 0x1000,
        "saved volumes restored"
    );
}

// What start_voice asks of a device, over the same recorder the mixer uses.
struct Direct {
    audio_test::FakeSink recorder{};
    AudioSink table{recorder.sink()};

    bool query_playing(BufferHandle buffer, bool& playing) noexcept {
        playing = false;
        return table.query_playing != nullptr &&
               table.query_playing(table.context, buffer, &playing);
    }

    void read_position(BufferHandle buffer, uint32_t& position_bytes) noexcept {
        if (table.play_position != nullptr)
            table.play_position(table.context, buffer, &position_bytes);
    }

    void rewind(BufferHandle buffer) noexcept {
        if (table.set_play_position != nullptr)
            table.set_play_position(table.context, buffer, 0);
    }

    BufferHandle duplicate(BufferHandle source) noexcept {
        if (table.duplicate_buffer == nullptr)
            return no_buffer;
        return table.duplicate_buffer(table.context, source);
    }

    void stop(BufferHandle buffer) noexcept {
        if (table.stop != nullptr)
            table.stop(table.context, buffer);
    }

    void release(BufferHandle buffer) noexcept {
        if (table.release_buffer != nullptr)
            table.release_buffer(table.context, buffer);
    }

    bool commit(BufferHandle buffer, bool looping, int32_t volume) noexcept {
        if (table.set_play_position == nullptr ||
            !table.set_play_position(table.context, buffer, 0))
            return false;
        if (table.set_volume == nullptr || !table.set_volume(table.context, buffer, volume))
            return false;
        return table.play != nullptr && table.play(table.context, buffer, looping);
    }
};

// Same four fields as Voice, in another order, with padding between them.
struct WideVoice {
    uint8_t lead[8]{};
    int32_t priority{};
    uint8_t mid[8]{};
    BufferHandle buffer{};
    uint8_t gap[8]{};
    int32_t stamp{};
    uint8_t more[8]{};
    int32_t repeating{};
};

// A longer copy array that does not begin where Sample's does.
struct WideSample {
    uint8_t lead[7]{};
    BufferHandle copies[6]{};
    uint8_t tail[3]{};
};

static_assert(sizeof(WideVoice) == 48 && sizeof(Voice) == 16);
static_assert(sizeof(WideSample) != sizeof(Sample));
static_assert(offsetof(Voice, buffer) == 0 && offsetof(WideVoice, buffer) == 20);
static_assert(offsetof(Voice, stamp) == 4 && offsetof(WideVoice, stamp) == 32);
static_assert(offsetof(Voice, repeating) == 8 && offsetof(WideVoice, repeating) == 44);
static_assert(offsetof(Voice, priority) == 12 && offsetof(WideVoice, priority) == 8);
static_assert(offsetof(Sample, buffers) == 4 && offsetof(WideSample, copies) == 8);

struct Heard {
    bool started[5]{};
    int32_t stamp[3]{};
    int32_t priority[3]{};
    int32_t repeating[3]{};
    int duplicates{};
    bool source_playing{};
    bool second_released{};
    int32_t count{};
    int playing{};
    bool slot_is_source[3]{};
};

int count_duplicates(const audio_test::FakeSink& sink) {
    int copies = 0;
    for (const std::string& line : sink.log)
        if (line == "duplicate")
            ++copies;
    return copies;
}

template <class VoiceRec>
void read_voices(
    Heard& heard, const VoiceRec* voices, BufferHandle source, audio_test::FakeSink& sink
) {
    heard.playing = 0;
    for (int i = 0; i < 3; ++i) {
        const BufferHandle buffer = voices[i].buffer;
        heard.stamp[i] = voices[i].stamp;
        heard.priority[i] = voices[i].priority;
        heard.repeating[i] = voices[i].repeating;
        heard.slot_is_source[i] = buffer == source;
        if (buffer != no_buffer && sink.at(buffer).playing)
            ++heard.playing;
    }
}

bool same_heard(const Heard& a, const Heard& b) {
    for (int i = 0; i < 5; ++i)
        if (a.started[i] != b.started[i])
            return false;
    for (int i = 0; i < 3; ++i) {
        if (a.stamp[i] != b.stamp[i] || a.priority[i] != b.priority[i] ||
            a.repeating[i] != b.repeating[i] || a.slot_is_source[i] != b.slot_is_source[i])
            return false;
    }
    return a.duplicates == b.duplicates && a.source_playing == b.source_playing &&
           a.second_released == b.second_released && a.count == b.count && a.playing == b.playing;
}

void require_same_heard(const Heard& got, const Heard& want, const char* message) {
    if (same_heard(got, want))
        return;
    std::fprintf(stderr, "starts");
    for (int i = 0; i < 5; ++i)
        std::fprintf(stderr, " %d", got.started[i] ? 1 : 0);
    std::fprintf(stderr, " stamps");
    for (int i = 0; i < 3; ++i)
        std::fprintf(stderr, " %d", static_cast<int>(got.stamp[i]));
    std::fprintf(
        stderr,
        " pri %d %d %d rep %d %d %d dups %d source %d released %d count %d playing %d\n",
        static_cast<int>(got.priority[0]),
        static_cast<int>(got.priority[1]),
        static_cast<int>(got.priority[2]),
        static_cast<int>(got.repeating[0]),
        static_cast<int>(got.repeating[1]),
        static_cast<int>(got.repeating[2]),
        got.duplicates,
        got.source_playing ? 1 : 0,
        got.second_released ? 1 : 0,
        static_cast<int>(got.count),
        got.playing
    );
    require(false, message);
}

// Five starts of one sound into three voices: once at 5, once at 3, repeating
// at 1, repeating at 9, once at 2. The second voice's buffer is remembered
// after the second start and checked once the fourth start has returned.
template <class VoiceRec, class SampleRec, std::size_t Slots>
Heard play_on_records(
    const VoiceRules& rules,
    VoiceRec* voices,
    std::size_t capacity,
    SampleRec* sample,
    BufferHandle (SampleRec::*copies)[Slots],
    Direct& device,
    BufferHandle source
) {
    int32_t count = 0;
    int32_t serial = 1;
    auto play = [&](bool looping, int32_t priority) {
        return start_voice(
            voices,
            capacity,
            3,
            count,
            serial,
            &VoiceRec::buffer,
            &VoiceRec::stamp,
            &VoiceRec::repeating,
            &VoiceRec::priority,
            copies,
            rules,
            looping,
            priority,
            0,
            [&]() noexcept { return sample; },
            device
        );
    };
    Heard heard{};
    heard.started[0] = play(false, 5);
    heard.started[1] = play(false, 3);
    const BufferHandle second = voices[1].buffer;
    heard.started[2] = play(true, 1);
    heard.started[3] = play(true, 9);
    heard.second_released = second != no_buffer && device.recorder.at(second).released;
    heard.started[4] = play(false, 2);
    heard.count = count;
    heard.duplicates = count_duplicates(device.recorder);
    heard.source_playing = device.recorder.at(source).playing;
    read_voices(heard, voices, source, device.recorder);
    return heard;
}

BufferHandle make_source(Direct& device) {
    require(device.table.create_buffer != nullptr, "the device creates buffers");
    const BufferHandle source = device.table.create_buffer(
        device.table.context, BufferKind::sample, PcmFormat{11025, 8, 1}, 4
    );
    require(source != no_buffer, "source buffer");
    return source;
}

Heard play_on_mixer(const VoiceRules& rules) {
    Rig rig;
    Mixer& mixer = *rig.mixer;
    mixer.voice_rules = rules;
    mixer_set_voice_limit(mixer, 3);
    const SampleId id = make_sample(rig);
    require(id != no_sample, "sequence sample");
    const BufferHandle source = mixer.samples[id - 1].buffers[0];
    auto play = [&](bool looping, int32_t priority) {
        return mixer_play_voice(mixer, id, 0, nullptr, looping, priority);
    };
    Heard heard{};
    heard.started[0] = play(false, 5);
    heard.started[1] = play(false, 3);
    const BufferHandle second = mixer.voices[1].buffer;
    heard.started[2] = play(true, 1);
    heard.started[3] = play(true, 9);
    heard.second_released = second != no_buffer && rig.sink.at(second).released;
    heard.started[4] = play(false, 2);
    heard.count = mixer.voice_count;
    heard.duplicates = count_duplicates(rig.sink);
    heard.source_playing = rig.sink.at(source).playing;
    read_voices(heard, mixer.voices, source, rig.sink);
    return heard;
}

Heard play_voice_records(const VoiceRules& rules) {
    Direct device;
    const BufferHandle source = make_source(device);
    Voice voices[voice_slots]{};
    Sample sample{};
    sample.buffers[0] = source;
    return play_on_records(rules, voices, voice_slots, &sample, &Sample::buffers, device, source);
}

Heard play_wide_records(const VoiceRules& rules, WideSample& sample) {
    Direct device;
    const BufferHandle source = make_source(device);
    sample = WideSample{};
    sample.copies[0] = source;
    WideVoice voices[voice_slots]{};
    return play_on_records(
        rules, voices, voice_slots, &sample, &WideSample::copies, device, source
    );
}

void pin_oldest(const Heard& heard) {
    require(
        heard.started[0] && heard.started[1] && heard.started[2] && !heard.started[3] &&
            heard.started[4],
        "oldest: the fourth repeating start is refused"
    );
    require(heard.stamp[0] == 5 && heard.stamp[1] == 3 && heard.stamp[2] == 4, "oldest stamps");
    require(
        heard.priority[0] == 2 && heard.priority[1] == 3 && heard.priority[2] == 1,
        "oldest priorities"
    );
    require(
        heard.repeating[0] == 0 && heard.repeating[1] == 0 && heard.repeating[2] == 1,
        "oldest repeating"
    );
    require(heard.duplicates == 2, "oldest makes two copies");
    require(heard.source_playing, "oldest replays the source");
    require(!heard.second_released, "oldest does not release the second copy");
    require(heard.count == 3 && heard.playing == 3, "oldest three voices sound");
    require(
        heard.slot_is_source[0] && !heard.slot_is_source[1] && !heard.slot_is_source[2],
        "oldest slot 0 is the source"
    );
}

void pin_lower(const Heard& heard) {
    require(
        heard.started[0] && heard.started[1] && heard.started[2] && heard.started[3] &&
            !heard.started[4],
        "lower: the fifth start is dropped"
    );
    require(heard.stamp[0] == 2 && heard.stamp[1] == 5 && heard.stamp[2] == 4, "lower stamps");
    require(
        heard.priority[0] == 5 && heard.priority[1] == 9 && heard.priority[2] == 1,
        "lower priorities"
    );
    require(
        heard.repeating[0] == 0 && heard.repeating[1] == 1 && heard.repeating[2] == 1,
        "lower repeating"
    );
    require(heard.duplicates == 4, "lower makes a new copy every start");
    require(!heard.source_playing, "lower leaves the source idle");
    require(heard.second_released, "lower releases the quieter copy");
    require(heard.count == 3 && heard.playing == 3, "lower three voices sound");
    require(
        !heard.slot_is_source[0] && !heard.slot_is_source[1] && !heard.slot_is_source[2],
        "lower plays copies, not the source"
    );
}

// A copy limit of six on the wider sound fills indexes 0, then 5, 4, 3, 2, 1.
// The seventh start restarts the copy that has played furthest.
void wider_copy_table() {
    Direct device;
    const BufferHandle source = make_source(device);
    WideSample sample{};
    sample.copies[0] = source;
    WideVoice voices[8]{};
    const VoiceRules rules{1, 6, false};
    int32_t count = 0;
    int32_t serial = 1;
    auto once = [&]() {
        return start_voice(
            voices,
            8,
            8,
            count,
            serial,
            &WideVoice::buffer,
            &WideVoice::stamp,
            &WideVoice::repeating,
            &WideVoice::priority,
            &WideSample::copies,
            rules,
            false,
            0,
            0,
            [&]() noexcept { return &sample; },
            device
        );
    };
    const int filled_at[6] = {-1, 5, 4, 3, 2, 1};
    const char* filled_message[6] = {
        "the first play reuses the source",
        "the second copy fills index 5",
        "the third copy fills index 4",
        "the fourth copy fills index 3",
        "the fifth copy fills index 2",
        "the sixth copy fills index 1",
    };
    for (int step = 0; step < 6; ++step) {
        BufferHandle before[6]{};
        for (int k = 0; k < 6; ++k)
            before[k] = sample.copies[k];
        require(once(), filled_message[step]);
        int filled = -1;
        for (int k = 0; k < 6; ++k)
            if (before[k] == no_buffer && sample.copies[k] != no_buffer)
                filled = k;
        require(filled == filled_at[step], filled_message[step]);
    }
    device.recorder.at(sample.copies[4]).position = 70;
    device.recorder.at(sample.copies[1]).position = 10;
    require(once(), "the seventh play restarts the furthest copy");
    require(device.recorder.at(sample.copies[4]).position == 0, "furthest copy rewound");
    require(count == 7, "seven voices");
    require(sample.copies[5] != no_buffer, "the sixth slot holds a copy");
    require(count_duplicates(device.recorder) == 5, "the seventh play makes no copy");
}

/// A placed sound keeps its own copy until playback ends or its source goes away.
void panned_voices() {
    Rig rig;
    auto& mixer = *rig.mixer;
    mixer.voice_rules = {8, 0, true};
    mixer.sink.set_levels = [](void* context, BufferHandle handle, int32_t volume, int32_t pan) {
        auto& copy = static_cast<audio_test::FakeSink*>(context)->at(handle);
        copy.volume = volume;
        return pan == 32;
    };
    const auto id = make_sample(rig);
    const auto other = make_sample(rig);
    OA_CHECK(mixer_play_voice(mixer, id, 127, nullptr, false, 4, 32));
    OA_CHECK(mixer_play_voice(mixer, id, 64, nullptr, true, 4, 32));
    OA_CHECK(mixer_play_voice(mixer, other, 64, nullptr, false, 4, 32));
    const auto first = mixer.voices[0].buffer;
    const auto second = mixer.voices[1].buffer;
    const auto third = mixer.voices[2].buffer;
    OA_CHECK(rig.sink.at(first).volume == 127 && rig.sink.at(second).volume == 64);
    rig.sink.at(first).playing = false;
    rig.sink.at(second).playing = false;
    mixer_collect_finished(mixer);
    OA_CHECK(mixer.voice_count == 2 && rig.sink.at(first).released);
    OA_CHECK(!rig.sink.at(second).released);
    mixer_release_sample(mixer, id);
    OA_CHECK(mixer.voice_count == 1 && rig.sink.at(second).released);
    OA_CHECK(!rig.sink.at(third).released && rig.sink.at(third).playing);
    mixer_stop_voices(mixer);
    OA_CHECK(mixer.voice_count == 0 && rig.sink.at(third).released);
}

void voice_rules() {
    const VoiceRules oldest{1, 4, false};
    const VoiceRules lower{100, 0, true};
    const Heard oldest_mixer = play_on_mixer(oldest);
    pin_oldest(oldest_mixer);
    require_same_heard(play_voice_records(oldest), oldest_mixer, "voice records match oldest");
    WideSample wide{};
    require_same_heard(play_wide_records(oldest, wide), oldest_mixer, "wider records match oldest");
    require(wide.copies[1] == no_buffer, "index 1 stays empty under a limit of four");
    require(wide.copies[2] != no_buffer && wide.copies[3] != no_buffer, "two copies stored");
    require(
        wide.copies[4] == no_buffer && wide.copies[5] == no_buffer, "a limit of four stores four"
    );

    const Heard lower_mixer = play_on_mixer(lower);
    pin_lower(lower_mixer);
    require_same_heard(play_voice_records(lower), lower_mixer, "voice records match lower");
    WideSample wide_lower{};
    require_same_heard(
        play_wide_records(lower, wide_lower), lower_mixer, "wider records match lower"
    );
    require(wide_lower.copies[1] == no_buffer, "a fresh copy is not stored on the sound");
    wider_copy_table();
}

} // namespace

/// Checks that a voice is placed only while 3D sound is on (spatial_enabled
/// nonzero) and the caller gives a position, and that the spatial gain keeps
/// full level within the minimum distance, falls off as min/d, holds from the
/// maximum distance and fades the far channel with the bearing's sine.
void placement() {
    const VoicePosition where{300, 0, 400};
    require(voice_spatial(0, 464.0F, 4096.0F, &where).mode == SpatialMode::disabled, "3D off");
    require(
        voice_spatial(1, 464.0F, 4096.0F, nullptr).mode == SpatialMode::disabled, "no position"
    );
    const Spatial placed = voice_spatial(1, 464.0F, 4096.0F, &where);
    require(
        placed.mode == SpatialMode::normal && placed.x == 300.0F && placed.y == 0.0F &&
            placed.z == 400.0F && placed.min_distance == 464.0F && placed.max_distance == 4096.0F,
        "placed at the position within the range"
    );

    const StereoGain off = spatial_stereo_gain(Spatial{});
    require(off.left == 1.0F && off.right == 1.0F, "unplaced voice at full level");
    // 500 away, 3/5 to the right, inside the minimum distance.
    const StereoGain near = spatial_stereo_gain(voice_spatial(1, 600.0F, 4096.0F, &where));
    require(near.right == 1.0F && std::fabs(near.left - 0.4F) < 1e-6F, "near voice panned right");
    // Twice the minimum distance straight ahead: half level on both sides.
    const VoicePosition ahead{0, 0, 1000};
    const StereoGain far = spatial_stereo_gain(voice_spatial(1, 500.0F, 4096.0F, &ahead));
    require(far.left == 0.5F && far.right == 0.5F, "rolloff min/d");
    // Beyond the maximum distance the level holds at min/max.
    const VoicePosition behind{-8000, 0, 0};
    const StereoGain held = spatial_stereo_gain(voice_spatial(1, 500.0F, 2000.0F, &behind));
    require(held.right == 0.0F && held.left == 0.25F, "held at the maximum distance");
}

int main() {
    init_and_device();
    placement();
    voices();
    looping_and_collect();
    transients_and_files();
    stream();
    volumes();
    voice_rules();
    panned_voices();
    return oa::test::check_exit_status();
}
