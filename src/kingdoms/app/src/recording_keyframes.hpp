// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Moments of a Kingdoms recording kept in memory, so a jump back continues
// from the nearest one. The schedule and the memory limit are the shared
// replay reel. This header holds no battle, so the battle header can name it.
#pragma once

#include "oa/session/keyframes/reel.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

/// One watched battle's kept moments.
///
/// `landing` is the tick a catch-up is going to. Zero means the play head is
/// the battle's own tick, which is how a battle watched at its own pace thins.
struct RecordingKeyframes {
    oa::session::keyframes::KeyframeReel reel{};
    std::map<uint32_t, std::vector<uint8_t>> images{};
    std::vector<uint8_t> working{};
    bool refused = false;
    bool noted_failure = false;
    uint32_t landing = 0;

    /// A reel under the computer's memory limit, or the smaller one on iOS.
    RecordingKeyframes();
};

/// The sentence a jump prints once the restored battle has reached its target.
///
/// @param restored the tick the kept moment was saved at
/// @param target the tick the jump was going to
/// @param simulated ticks run after the restore
/// @param milliseconds wall time of the restore and those ticks
/// @return the sentence, with its line ending
[[nodiscard]] std::string
recording_jump_line(uint32_t restored, uint32_t target, uint32_t simulated, int64_t milliseconds);

} // namespace oa::kingdoms::app
