// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/session/demo/clock.hpp"

#include "oa/session/demo.hpp"

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::session::demo {
namespace {

struct Factor {
    uint32_t num = 1;
    uint32_t den = 1;
    uint32_t milli = 1000;
};

Factor factor_of(PlaybackSpeed speed) noexcept {
    switch (speed) {
    case PlaybackSpeed::half:
        return {1, 2, 500};
    case PlaybackSpeed::normal:
        return {1, 1, 1000};
    case PlaybackSpeed::twice:
        return {2, 1, 2000};
    case PlaybackSpeed::quadruple:
        return {4, 1, 4000};
    case PlaybackSpeed::octuple:
        return {8, 1, 8000};
    case PlaybackSpeed::sixteen:
        return {16, 1, 16000};
    }
    return {1, 1, 1000};
}

constexpr PlaybackSpeed kLadder[] = {
    PlaybackSpeed::half,
    PlaybackSpeed::normal,
    PlaybackSpeed::twice,
    PlaybackSpeed::quadruple,
    PlaybackSpeed::octuple,
    PlaybackSpeed::sixteen,
};

int ladder_index(PlaybackSpeed speed) noexcept {
    for (int index = 0; index < static_cast<int>(std::size(kLadder)); ++index)
        if (kLadder[index] == speed)
            return index;
    return 1;
}

} // namespace

uint32_t playback_speed_milli(PlaybackSpeed speed) noexcept {
    return factor_of(speed).milli;
}

PlaybackSpeed step_playback_speed(PlaybackSpeed speed, int delta) noexcept {
    const int last = static_cast<int>(std::size(kLadder)) - 1;
    int index = ladder_index(speed) + delta;
    if (index < 0)
        index = 0;
    if (index > last)
        index = last;
    return kLadder[index];
}

bool playback_speed_thins_sound(PlaybackSpeed speed) noexcept {
    return speed == PlaybackSpeed::octuple || speed == PlaybackSpeed::sixteen;
}

std::string playback_speed_line(
    uint32_t asked_milli, uint32_t reached_milli, bool reached_lower, bool skipping
) {
    if (skipping)
        return "Skip";
    const auto label = [](uint32_t milli) {
        if (milli == 500)
            return std::string("½×");
        return std::to_string((milli + 500) / 1000) + "×";
    };
    const std::string asked = label(asked_milli);
    if (!reached_lower)
        return asked;
    return asked + " · " + label(reached_milli) + " now";
}

uint32_t catch_up_percent(uint32_t origin, uint32_t play_tick, uint32_t target) noexcept {
    if (target <= origin)
        return 100;
    const uint64_t span = static_cast<uint64_t>(target) - origin;
    uint64_t done = 0;
    if (play_tick > origin)
        done = play_tick >= target ? span : static_cast<uint64_t>(play_tick) - origin;
    return static_cast<uint32_t>(done * 100 / span);
}

bool SoundGate::allow(std::string_view name, uint32_t now_ms) {
    for (Heard& heard : heard_) {
        if (heard.name != name)
            continue;
        if (static_cast<uint32_t>(now_ms - heard.at) < 1000)
            return false;
        heard.at = now_ms;
        return true;
    }
    heard_.push_back(Heard{std::string(name), now_ms});
    return true;
}

void SoundGate::clear() noexcept {
    heard_.clear();
}

PlaybackSpeed PlaybackClock::speed() const noexcept {
    return speed_;
}

void PlaybackClock::set_speed(PlaybackSpeed speed) noexcept {
    speed_ = speed;
    asked_milli_ = playback_speed_milli(speed);
}

void PlaybackClock::step_speed(int delta) noexcept {
    set_speed(step_playback_speed(speed_, delta));
}

void PlaybackClock::set_recorded_speed(uint32_t recorded_speed) noexcept {
    if (recorded_speed != 0)
        recorded_speed_ = recorded_speed;
}

void PlaybackClock::pause() noexcept {
    paused_ = true;
}

void PlaybackClock::play() noexcept {
    paused_ = false;
}

bool PlaybackClock::paused() const noexcept {
    return paused_;
}

void PlaybackClock::set_skipping(bool skipping) noexcept {
    skipping_ = skipping;
}

bool PlaybackClock::skipping() const noexcept {
    return skipping_;
}

bool PlaybackClock::thins_sound() const noexcept {
    return skipping_ || playback_speed_thins_sound(speed_);
}

bool PlaybackClock::allows_unit_sound(std::string_view name, uint32_t now_ms) {
    if (!thins_sound())
        return true;
    return sounds_.allow(name, now_ms);
}

FramePlan PlaybackClock::begin_frame(uint32_t elapsed_ms, bool hold) noexcept {
    FramePlan plan;
    last_paced_ = false;
    last_planned_ = 0;
    last_elapsed_ = 0;
    last_raw_elapsed_ = 0;
    const Factor factor = factor_of(speed_);
    plan.asked_milli = factor.milli;
    asked_milli_ = factor.milli;
    if (skipping_) {
        plan.skipping = true;
        plan.asked_milli = 0;
        return plan;
    }
    if (hold || paused_)
        return plan;
    last_raw_elapsed_ = elapsed_ms;
    uint32_t elapsed = elapsed_ms;
    if (elapsed > playback_stall_cap_ms)
        elapsed = playback_stall_cap_ms;
    last_elapsed_ = elapsed;
    constexpr uint64_t kMillion = 1000000;
    // One second at the normal recorded speed owes 30 ticks. The viewer's
    // speed and the recorded speed multiply that, in millionths of a tick.
    const uint64_t owed =
        (uint64_t{elapsed} * 3 * recorded_speed_ * factor.num * 1000) / factor.den;
    fraction_ += owed;
    plan.ticks = static_cast<uint32_t>(fraction_ / kMillion);
    fraction_ %= kMillion;
    plan.draw_last = plan.ticks > 0;
    plan.undrawn = plan.ticks > 0 ? plan.ticks - 1 : 0;
    plan.paced = true;
    last_planned_ = plan.ticks;
    last_paced_ = true;
    return plan;
}

FrameResult PlaybackClock::note_frame(uint32_t ran) noexcept {
    FrameResult result;
    result.asked_milli = asked_milli_;
    result.planned = last_planned_;
    result.ran = ran;
    // A held, paused or skipping frame is not a shortfall, and it leaves the
    // speed the last paced frame reached.
    if (!last_paced_) {
        result.reached_milli = reached_milli_;
        result.reached_lower = reached_lower_;
        last_planned_ = 0;
        return result;
    }
    // A frame that comes late and runs every tick it planned kept its speed:
    // the longer gap planned more ticks. Lower the reading for ticks that did
    // not run, and for time past the cap, which is not played.
    uint64_t reached = asked_milli_;
    if (last_planned_ > 0 && ran < last_planned_)
        reached = reached * ran / last_planned_;
    if (last_raw_elapsed_ > playback_stall_cap_ms && last_elapsed_ > 0)
        reached = reached * last_elapsed_ / last_raw_elapsed_;
    result.reached_milli = static_cast<uint32_t>(reached);
    result.reached_lower = reached < asked_milli_;
    reached_milli_ = result.reached_milli;
    reached_lower_ = result.reached_lower;
    last_paced_ = false;
    last_planned_ = 0;
    return result;
}

void PlaybackClock::note_tick(uint32_t play_tick) noexcept {
    if (play_tick > furthest_)
        furthest_ = play_tick;
}

void PlaybackClock::note_length(uint32_t play_tick) noexcept {
    if (play_tick > length_known_)
        length_known_ = play_tick;
}

uint32_t PlaybackClock::furthest() const noexcept {
    return furthest_;
}

void PlaybackClock::set_catch_up(std::optional<uint32_t> percent) noexcept {
    catch_up_ = percent;
}

void PlaybackClock::set_unavailable(std::string sentence) {
    unavailable_ = std::move(sentence);
}

std::string PlaybackClock::speed_line() const {
    return playback_speed_line(asked_milli_, reached_milli_, reached_lower_, skipping_);
}

PlaybackState PlaybackClock::state(uint32_t play_tick) const {
    PlaybackState result;
    result.tick = play_tick;
    result.length_known = length_known_;
    result.furthest = furthest_;
    result.ready = reel_.ready_spans(furthest_);
    result.catch_up_percent = catch_up_;
    result.asked_milli = skipping_ ? 0 : asked_milli_;
    result.reached_milli = reached_milli_;
    result.reached_lower = reached_lower_;
    result.speed = speed_;
    result.paused = paused_;
    result.skipping = skipping_;
    result.unavailable = unavailable_;
    return result;
}

KeyframeReel& PlaybackClock::reel() noexcept {
    return reel_;
}

const KeyframeReel& PlaybackClock::reel() const noexcept {
    return reel_;
}

} // namespace oa::session::demo
