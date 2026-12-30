// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation sends to the status stream (status.hpp).
#include "status.hpp"

#include "endpoint.hpp"
#include "options.hpp"

#include "oa/core/world.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>

namespace oa::app::automation {
namespace {

/// The watch the status stream's events are compared with.
///
/// @return the one watch
EventWatch& status_watch() noexcept {
    static EventWatch watch;
    return watch;
}

} // namespace

bool status_lines_wanted() noexcept {
    return command_status_lines();
}

bool status_stdout_wanted() noexcept {
    return command_status_stdout();
}

bool status_following() noexcept {
    return command_status_following();
}

void begin_status_lines(std::string_view version) {
    StatusStream& stream = status_stream();
    stream.set_quit(command_quit_after());
    if (command_status_stdout())
        stream.use_captured_output();
    if (const std::optional<std::filesystem::path>& file = command_status_file()) {
        if (!stream.open_file(*file))
            throw std::runtime_error("--status-file could not be opened");
    }
    if (!stream.has_destination())
        return;
    stream.hello(version, process_id());
    announce_screen(status_watch());
}

void finish_refused_status_lines(int code) {
    StatusStream& stream = status_stream();
    stream.note_refused();
    stream.finish(code);
}

int status_exit_code(int played) noexcept {
    return status_stream().resolved_code(played);
}

void status_on_observed(const Observed& now) {
    StatusStream& stream = status_stream();
    stream.advance_frame();
    // A match that is leaving still names its own tick, so the end line's
    // tick matches the results taken while it was there. With no match, the
    // tick is 0.
    int64_t tick = 0;
    if (now.match != nullptr)
        tick = static_cast<int64_t>(now.match->game.tick);
    else if (status_watch().match != nullptr)
        tick = stream.tick();
    stream.set_clock(stream.frame(), tick);
    watch_events(status_watch(), now, stream.hooks());
}

void status_on_loading(const oa::World* match, std::span<const uint8_t> rows) {
    StatusStream& stream = status_stream();
    if (match != nullptr)
        stream.set_clock(stream.frame(), static_cast<int64_t>(match->game.tick));
    watch_loading(status_watch(), match, rows, stream.hooks());
}

void status_on_match_gone() {
    StatusStream& stream = status_stream();
    watch_match_gone(status_watch(), stream.hooks());
}

void status_note_departure(bool connection_lost) {
    status_stream().note_departure(connection_lost);
}

void status_note_score_left() {
    status_stream().note_score_left();
}

bool status_take_quit() noexcept {
    return status_stream().take_quit();
}

bool status_screen_due(std::string_view screen) noexcept {
    return screen_event_due(status_watch(), screen);
}

} // namespace oa::app::automation
