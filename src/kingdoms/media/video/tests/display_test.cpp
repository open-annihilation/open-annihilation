// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/media/video.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdlib>
#include <cstring>

namespace {
using namespace oa::kingdoms::media::video;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/media/video/tests/cases/display_test.txt"
};

enum RateBuffer : int8_t { rate_screen };

struct RateCase {
    uint32_t screen_elapsed{};
    uint32_t screen_last{};
    uint32_t screen_frames{};
    uint32_t screen_rate{};
    oa::test::Ref active{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    uint32_t result{};
    /// Index into rate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RateCalled : uint8_t { rate_calls_frequency, rate_calls_counter };

inline const auto& rate_cases = reference_file.cases<RateCase, 2>("rate");
inline const auto& rate_changes = reference_file.changes<10>("rate");
inline const auto& rate_calls = reference_file.calls<RateCalled, 1, 4>("rate");

enum ResetBuffer : int8_t { reset_screen };

struct ResetCase {
    uint32_t screen_scale{};
    oa::test::Ref active{};
    uint32_t count{};
    uint32_t last{};
    uint32_t period0{};
    uint32_t period1{};
    uint32_t period2{};
    uint32_t period3{};
    uint32_t period4{};
    uint32_t period5{};
    uint32_t period6{};
    uint32_t period7{};
    uint32_t period8{};
    uint32_t period9{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint32_t last_after{};
    bool period0_written{};
    uint32_t period0_after{};
    bool period1_written{};
    uint32_t period1_after{};
    bool period2_written{};
    uint32_t period2_after{};
    bool period3_written{};
    uint32_t period3_after{};
    bool period4_written{};
    uint32_t period4_after{};
    bool period5_written{};
    uint32_t period5_after{};
    bool period6_written{};
    uint32_t period6_after{};
    bool period7_written{};
    uint32_t period7_after{};
    bool period8_written{};
    uint32_t period8_after{};
    bool period9_written{};
    uint32_t period9_after{};
    /// Index into reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ResetCalled : uint8_t { reset_calls_frequency, reset_calls_counter };

inline const auto& reset_cases = reference_file.cases<ResetCase, 1>("reset");
inline const auto& reset_calls = reference_file.calls<ResetCalled, 1, 2>("reset");

enum ScaleBuffer : int8_t { scale_screen };

struct ScaleCase {
    uint32_t screen_scale{};
    oa::test::Ref active{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    uint32_t result{};
    /// Index into scale_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScaleCalled : uint8_t { scale_calls_frequency, scale_calls_counter };

inline const auto& scale_cases = reference_file.cases<ScaleCase, 6>("scale");
inline const auto& scale_calls = reference_file.calls<ScaleCalled, 1, 12>("scale");

enum SpeedBuffer : int8_t { speed_screen };

struct SpeedCase {
    uint32_t speed{};
    uint32_t screen_scale{};
    oa::test::Ref active{};
    uint32_t count{};
    uint32_t last{};
    uint32_t period0{};
    uint32_t period1{};
    uint32_t period2{};
    uint32_t period3{};
    uint32_t period4{};
    uint32_t period5{};
    uint32_t period6{};
    uint32_t period7{};
    uint32_t period8{};
    uint32_t period9{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint32_t last_after{};
    bool period0_written{};
    uint32_t period0_after{};
    bool period1_written{};
    uint32_t period1_after{};
    bool period2_written{};
    uint32_t period2_after{};
    bool period3_written{};
    uint32_t period3_after{};
    bool period4_written{};
    uint32_t period4_after{};
    bool period5_written{};
    uint32_t period5_after{};
    bool period6_written{};
    uint32_t period6_after{};
    bool period7_written{};
    uint32_t period7_after{};
    bool period8_written{};
    uint32_t period8_after{};
    bool period9_written{};
    uint32_t period9_after{};
    /// Index into speed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into speed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpeedCalled : uint8_t { speed_calls_frequency, speed_calls_counter };

inline const auto& speed_cases = reference_file.cases<SpeedCase, 2>("speed");
inline const auto& speed_changes = reference_file.changes<8>("speed");
inline const auto& speed_calls = reference_file.calls<SpeedCalled, 1, 4>("speed");

enum WindowBuffer : int8_t { window_screen };

struct WindowCase {
    oa::test::Ref arg_screen{};
    uint32_t screen_elapsed{};
    uint32_t screen_last{};
    uint32_t screen_frames{};
    uint32_t screen_rate{};
    uint32_t frequency_fn{};
    uint32_t counter_fn{};
    /// Index into window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WindowCalled : uint8_t { window_calls_frequency, window_calls_counter };

inline const auto& window_cases = reference_file.cases<WindowCase, 7>("window");
inline const auto& window_changes = reference_file.changes<43>("window");
inline const auto& window_calls = reference_file.calls<WindowCalled, 1, 14>("window");

/// Replays changes over a copy, including unchanged bytes in the comparison.
template <typename Record, typename Sample, typename Change>
void check_bytes(
    const Record& before, const Record& after, const Sample& sample, const Change* changes
) {
    std::array<uint8_t, sizeof(Record)> expected{};
    std::memcpy(expected.data(), &before, sizeof before);
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        OA_CHECK(change.buffer == 0);
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::memcmp(expected.data(), &after, sizeof after) == 0);
}

template <typename Call>
struct ExpectedCalls {
    const Call* next{};
    const Call* end{};

    template <typename Sample>
    ExpectedCalls(const Sample& s, const Call* calls)
        : next(calls + s.first_call), end(next + s.call_count) {}

    const Call& take(int kind) {
        OA_CHECK(next < end);
        if (next >= end)
            std::abort();
        const auto& call = *next++;
        OA_CHECK(call.called == kind);
        return call;
    }

    void done() const { OA_CHECK(next == end); }
};

/// The two counter queries supply one platform time sample.
template <typename Call>
double counter_sample(void* ptr) {
    auto& calls = *static_cast<ExpectedCalls<Call>*>(ptr);
    const auto& frequency = calls.take(0);
    const auto& counter = calls.take(1);
    OA_CHECK(frequency.result.offset == 1 && counter.result.offset == 1);
    return 5121.0 / 4096.0;
}

template <typename Call>
ClockHooks clock_for(ExpectedCalls<Call>& calls) {
    return {&calls, counter_sample<Call>};
}

template <typename Sample>
Display frame_inputs(const Sample& s) {
    Display display{};
    display.state.elapsed_ms = s.screen_elapsed;
    display.state.last_ms = s.screen_last;
    display.state.frames = s.screen_frames;
    display.state.frame_rate = s.screen_rate;
    return display;
}

void frames() {
    for (const auto& s : window_cases) {
        auto display = frame_inputs(s);
        auto before = display;
        ExpectedCalls calls(s, window_calls);
        video_frame_rate_window(display.state, clock_for(calls));
        calls.done();
        check_bytes(before, display, s, window_changes);
    }
    for (const auto& s : rate_cases) {
        auto display = frame_inputs(s);
        auto before = display;
        ExpectedCalls calls(s, rate_calls);
        OA_CHECK(video_frame_rate(display.state, clock_for(calls)) == s.result);
        calls.done();
        check_bytes(before, display, s, rate_changes);
    }
}

template <typename Sample>
Countdowns reset_inputs(const Sample& s) {
    Countdowns timers{};
    timers.count = s.count;
    timers.last = s.last;
    const uint32_t periods[] = {
        s.period0,
        s.period1,
        s.period2,
        s.period3,
        s.period4,
        s.period5,
        s.period6,
        s.period7,
        s.period8,
        s.period9
    };
    for (uint32_t i = 0; i < 10; ++i)
        timers.slots[i] = {
            51 + i, 61 + i, static_cast<int32_t>(periods[i]), static_cast<int32_t>(71 + i)
        };
    return timers;
}

template <typename Sample>
void check_reset(const Sample& s, const Countdowns& timers) {
    OA_CHECK(timers.count == s.count_after);
    OA_CHECK(timers.last == s.last_after);
    const uint32_t periods[] = {
        s.period0_after,
        s.period1_after,
        s.period2_after,
        s.period3_after,
        s.period4_after,
        s.period5_after,
        s.period6_after,
        s.period7_after,
        s.period8_after,
        s.period9_after
    };
    for (uint32_t i = 0; i < 10; ++i) {
        const auto& slot = timers.slots[i];
        OA_CHECK(slot.callback == 51 + i && slot.argument == 61 + i);
        OA_CHECK(static_cast<uint32_t>(slot.period) == periods[i]);
        OA_CHECK(slot.remaining == static_cast<int32_t>(71 + i));
    }
}

void clocks() {
    for (const auto& s : scale_cases) {
        ExpectedCalls calls(s, scale_calls);
        DisplayTables d{};
        d.time_scale = s.screen_scale;
        OA_CHECK(video_scale_display_clock(d, clock_for(calls)) == s.result);
        calls.done();
    }
    for (const auto& s : reset_cases) {
        ExpectedCalls calls(s, reset_calls);
        DisplayTables d{};
        d.time_scale = s.screen_scale;
        auto timers = reset_inputs(s);
        video_reset_countdowns(d, timers, clock_for(calls));
        calls.done();
        check_reset(s, timers);
    }
    for (const auto& s : speed_cases) {
        ExpectedCalls calls(s, speed_calls);
        Display display{};
        std::memset(static_cast<void*>(&display), 0xa5, sizeof display);
        auto before = display;
        auto timers = reset_inputs(s);
        video_set_time_scale(display.state, s.speed, timers, clock_for(calls));
        calls.done();
        check_bytes(before, display, s, speed_changes);
        check_reset(s, timers);
    }
}

} // namespace

int main() {
    frames();
    clocks();
    return oa::test::check_exit_status();
}
