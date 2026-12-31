// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/match/building_frames.hpp"

#include "oa/netgame/socket/overlay_route.hpp"

#include <algorithm>
#include <new>

namespace oa::netgame::match {
namespace {

/// Milliseconds the thread sleeps between looks at the pace; a stop waits at most this long.
constexpr uint32_t look_interval_ms = 20;

} // namespace

BuildingFrames::~BuildingFrames() {
    if (!started_)
        return;
    stop_.store(true);
    base::threads::join_thread(thread_);
}

BuildingProgress
BuildingFrames::report(std::span<const uint8_t, load_progress_rows> rows) noexcept {
    BuildingProgress progress{};
    {
        const base::threads::LockGuard hold(mutex_);
        const Game& game = players_ ? *players_ : game_;
        std::copy(rows.begin(), rows.end(), rows_.begin());
        net_match_read_building_progress(&connection_, game, rows_.data(), progress_);
        if (loading_frame_due(&pace_, net_connection_time(&connection_)))
            net_match_building_frame(&connection_, game, rows_.data());
        progress = progress_;
    }
    if (!reported_) {
        reported_ = true;
        start_apart();
    }
    return progress;
}

void BuildingFrames::run(void* frames) noexcept {
    auto& self = *static_cast<BuildingFrames*>(frames);
    while (!self.stop_.load()) {
        {
            const base::threads::LockGuard hold(self.mutex_);
            if (loading_frame_due(&self.pace_, net_connection_time(&self.connection_))) {
                net_match_building_frame(&self.connection_, *self.players_, self.rows_.data());
                // What just arrived leaves the transport, whose queue would fill
                // during a long step.
                net_match_read_building_progress(
                    &self.connection_, *self.players_, self.rows_.data(), self.progress_
                );
            }
        }
        base::threads::sleep_ms(look_interval_ms);
    }
}

void BuildingFrames::start_apart() noexcept {
    if (connection_.host == nullptr || connection_.pump_other != nullptr)
        return;
    const auto& clock = connection_.host->config.clock;
    if ((connection_.host->engine.desc.flags & dplay::session_flag::keep_alive) == 0 ||
        clock.now_ms != nullptr || clock.advance != nullptr || clock.in_flight != nullptr ||
        sock::overlay_route() != nullptr)
        return;
    players_.reset(new (std::nothrow) Game(game_));
    if (players_ == nullptr)
        return;
    started_ = base::threads::start_thread(thread_, run, this);
    if (!started_)
        players_.reset();
}

} // namespace oa::netgame::match
