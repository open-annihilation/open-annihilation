// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/match_status/reports.hpp"

#include "oa/netgame/match_records/report_timer.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::netgame::match_status {
namespace {

constexpr uint32_t chat_route = 8;
constexpr uint32_t report_unavailable = 4;
constexpr uint32_t report_ok = 0;

/// Stops before using a missing match service or an invalid seat.
[[noreturn]] void missing(const char* name) {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::abort();
}

/// Requires a service only on the route that uses it.
template <class T>
T need(T service, const char* name) {
    if (!service)
        missing(name);
    return service;
}

/// Reads a full coordinate or expands a map cell in units of sixteen pixels.
int16_t coordinate(oa::netgame::BitReader& reader, int32_t width) {
    constexpr unsigned full_bits = 16;
    constexpr unsigned cell_shift = 4;
    if (oa::netgame::bit_reader_read_bit(&reader))
        return static_cast<int16_t>(oa::netgame::bit_reader_read(&reader, full_bits));
    const auto cell = oa::netgame::bit_reader_read(&reader, static_cast<unsigned>(width));
    return static_cast<int16_t>(cell << cell_shift);
}

/// Selects the current seat again after any delivery that can change it.
const ReportPlayer& local_report(const KingdomsGame& game, const ReportTables& tables) {
    const auto seat = game.local_seat;
    if (seat >= OA_KINGDOMS_PLAYER_COUNT)
        missing("local report seat");
    return tables.seats[seat].player;
}

} // namespace

sim::movement::RemotePath& net_read_discarded_unit_delta(
    sim::movement::RemotePath& path,
    oa::netgame::BitReader& reader,
    const sim::core::remote::MapCoordBits& widths
) {
    constexpr unsigned speed_bits = 32;
    constexpr unsigned count_bits = 2;
    constexpr unsigned heading_bits = 8;
    sim::movement::Navigator base{};
    sim::movement::path_init_navigator(base, nullptr, {});
    path.kind = sim::movement::navigator_kind_remote_path;
    path.goal = base.goal;
    path.unit = base.unit;
    (void)oa::netgame::bit_reader_read_bit(&reader);
    if (oa::netgame::bit_reader_read_bit(&reader))
        (void)oa::netgame::bit_reader_read(&reader, speed_bits);
    const auto count = static_cast<int32_t>(oa::netgame::bit_reader_read(&reader, count_bits));
    path.count = std::min(count, sim::movement::path_remote_points);
    for (int32_t i = 0; i < path.count; ++i) {
        path.points[i].x = coordinate(reader, widths.horizontal);
        path.points[i].z = coordinate(reader, widths.vertical);
    }
    if (oa::netgame::bit_reader_read_bit(&reader))
        (void)oa::netgame::bit_reader_read(&reader, heading_bits);
    return path;
}

uint32_t net_submit_match_report(
    const ReportTables& tables, int32_t event, uint8_t routes, const ReportHooks& hooks
) {
    if (!oa::netgame::match_records::has_report_destination(tables.active, tables.library_loaded))
        return report_unavailable;
    return need(hooks.submit, "report event")(hooks.context, event, routes);
}

void core_step_countdown_timer(
    ReportLaunch* launch, bool library_loaded, const ReportHooks& hooks
) {
    constexpr int32_t period = 60, interval_event = 99;
    constexpr uint8_t all_routes = 3;
    oa::netgame::match_records::step_report_timer(
        period,
        [&] {
            if (library_loaded)
                need(hooks.interval, "report interval")(hooks.context);
        },
        [&] { return launch && launch->online; },
        [&] { return launch->countdown; },
        [&](int32_t value) { launch->countdown = value; },
        [&] { need(hooks.submit, "report event")(hooks.context, interval_event, all_routes); }
    );
}

uint32_t net_submit_chat_report(
    const KingdomsGame& game, ReportTables& tables, std::string_view line, const ReportHooks& hooks
) {
    const auto sends_chat = [&] { return tables.active != 0 && (tables.sends & chat_route) != 0; };
    if (!sends_chat() && !tables.library_loaded)
        return report_unavailable;
    need(hooks.fill, "build_score_report")(hooks.context, tables, 0, 0);
    if (sends_chat() && need(hooks.online, "online_launch")(hooks.context, tables.launch)) {
        const auto& launch = *need(tables.launch, "match launch");
        char id[game_id_bytes];
        std::memcpy(id, launch.game_id, sizeof id);
        need(hooks.upload, "upload_chat")(
            hooks.context, launch.area, id, local_report(game, tables).net_id, line
        );
    }
    if (!tables.library_loaded)
        return report_ok;
    return need(hooks.library_chat, "library_chat")(
        hooks.context, local_report(game, tables), line
    );
}

} // namespace oa::kingdoms::netgame::match_status
