// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Skipped ground paths, radar callbacks and match reports.
#pragma once

#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/netgame/transport/bitstream.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::match_status {

/// Reads a ground path for a unit the receiver will skip.
///
/// @param[in,out] path scratch path whose unused points and last two words are preserved
/// @param[in,out] reader bit stream advanced through the optional heading, checked for overrun by the owner
/// @param widths bit counts for the two map axes, each at most one stream word
/// @return the same path, with no unit or goal
/// @quirk Repeated points occupy separate slots. Compact coordinates start at the cell corner.
sim::movement::RemotePath& net_read_discarded_unit_delta(
    sim::movement::RemotePath& path,
    oa::netgame::BitReader& reader,
    const sim::core::remote::MapCoordBits& widths
);

/// Operations for the radar's unit walk.
struct RadarHooks {
    void* context{};
    /// Marks a live unit of another seat for drawing unless hidden by its activity. Required.
    void (*add_unit_to_radar)(void*, KingdomsUnit&){};
};

/// Passes one unit visited by a radar sweep to the draw marker.
///
/// @param[in,out] unit candidate whose draw bit the marker can set
/// @param hooks radar owner's draw marker
void net_mark_radar_unit(KingdomsUnit& unit, const RadarHooks& hooks);

inline constexpr size_t report_scores = 9;
inline constexpr size_t report_settings = 22;
inline constexpr size_t setting_text_bytes = 64;
inline constexpr size_t game_id_bytes = 37;

/// Name slots start at one. The last setting has a null name.
inline constexpr const char* report_setting_names[report_settings] = {
    "creator",     "registeredonly",
    "playerlimit", "timelimit",
    "provider",    "session",
    "map",         "player",
    "pfs",         "address",
    "lockOptions", "maxunits",
    "expMonarch",  "fog",
    "cheats",      "location",
    "watching",    "tournament",
    "kingdom",     "usemapscript",
    "maprevealed", nullptr
};

#pragma pack(push, 1)

/// One player's score report, separate from the seat's lobby setup.
struct ReportPlayer {
    oa_ref32 name{};
    uint32_t net_id{};
    uint32_t flags{};
    oa_ref32 side{};
    int32_t ally_count{};
    oa_ref32 allies{};
    uint32_t team{};
    int32_t member_count{};
    oa_ref32 members{};
};

OA_ASSERT_SIZE(ReportPlayer, 36);
OA_ASSERT_OFFSET(ReportPlayer, name, 0);
OA_ASSERT_OFFSET(ReportPlayer, net_id, 4);
OA_ASSERT_OFFSET(ReportPlayer, flags, 8);
OA_ASSERT_OFFSET(ReportPlayer, side, 12);
OA_ASSERT_OFFSET(ReportPlayer, ally_count, 16);
OA_ASSERT_OFFSET(ReportPlayer, allies, 20);
OA_ASSERT_OFFSET(ReportPlayer, team, 24);
OA_ASSERT_OFFSET(ReportPlayer, member_count, 28);
OA_ASSERT_OFFSET(ReportPlayer, members, 32);

/// One scoreboard and its list of score references.
struct ReportBoard {
    int32_t score{};
    int32_t count{};
    oa_ref32 lines{};
};

OA_ASSERT_SIZE(ReportBoard, 12);
OA_ASSERT_OFFSET(ReportBoard, score, 0);
OA_ASSERT_OFFSET(ReportBoard, count, 4);
OA_ASSERT_OFFSET(ReportBoard, lines, 8);

/// One labelled score.
struct ReportScore {
    oa_ref32 label{};
    int32_t value{};
};

OA_ASSERT_SIZE(ReportScore, 8);
OA_ASSERT_OFFSET(ReportScore, label, 0);
OA_ASSERT_OFFSET(ReportScore, value, 4);

/// One option's name slot and references to its text and numeric value.
struct ReportSetting {
    oa_ref32 name{};
    oa_ref32 text{};
    oa_ref32 number{};
};

OA_ASSERT_SIZE(ReportSetting, 12);
OA_ASSERT_OFFSET(ReportSetting, name, 0);
OA_ASSERT_OFFSET(ReportSetting, text, 4);
OA_ASSERT_OFFSET(ReportSetting, number, 8);

/// Launch fields used to identify an online match.
struct ReportLaunch {
    uint8_t before_online[61]{};
    uint8_t online{};
    int32_t countdown{};
    uint8_t before_id{};
    char game_id[game_id_bytes]{};
    uint8_t before_area[69]{};
    uint32_t area{};
};

OA_ASSERT_SIZE(ReportLaunch, 177);
OA_ASSERT_OFFSET(ReportLaunch, before_online, 0);
OA_ASSERT_OFFSET(ReportLaunch, online, 61);
OA_ASSERT_OFFSET(ReportLaunch, countdown, 62);
OA_ASSERT_OFFSET(ReportLaunch, before_id, 66);
OA_ASSERT_OFFSET(ReportLaunch, game_id, 67);
OA_ASSERT_OFFSET(ReportLaunch, before_area, 104);
OA_ASSERT_OFFSET(ReportLaunch, area, 173);

#pragma pack(pop)

/// Six blocks per seat. Each relationship list can name every seat once.
struct ReportSeat {
    ReportPlayer player{};
    oa_ref32 allies[OA_KINGDOMS_PLAYER_COUNT]{};
    oa_ref32 members[OA_KINGDOMS_PLAYER_COUNT]{};
    ReportBoard board{};
    oa_ref32 lines[report_scores]{};
    ReportScore scores[report_scores]{};
};

/// The ten match seats, their settings and the current delivery routes.
/// The owner supplies the three permanent references before reserving the blocks.
struct ReportTables {
    oa_ref32 number_base{};
    oa_ref32 directory_base{};
    oa_ref32 map_name{};
    int32_t numbers[report_settings]{};
    oa_ref32 directory[report_settings]{};
    oa_ref32 setting_list{};
    uint32_t setting_count{};
    oa_ref32 player_list{};
    oa_ref32 board_list{};
    oa_ref32 score_list{};
    oa_ref32 settings_base{};
    oa_ref32 text_base{};
    oa_ref32 players[OA_KINGDOMS_PLAYER_COUNT]{};
    oa_ref32 boards[OA_KINGDOMS_PLAYER_COUNT]{};
    oa_ref32 scores[OA_KINGDOMS_PLAYER_COUNT]{};
    ReportSetting settings[report_settings]{};
    char text[report_settings][setting_text_bytes]{};
    ReportSeat seats[OA_KINGDOMS_PLAYER_COUNT]{};
    uint32_t active{};
    uint32_t sends{};
    bool library_loaded{};
    const ReportLaunch* launch{};
};

/// Match storage and delivery services. Every operation reached is required.
struct ReportHooks {
    void* context{};
    /// Registers the supplied storage by name and returns its full byte reference or zero on failure.
    oa_ref32 (*reserve)(void*, std::string_view, std::span<std::byte>){};
    /// Stops delivery, closes the library and releases the registered blocks on failure.
    void (*shutdown)(void*, ReportTables&){};
    /// Refreshes players and scores for the full and final options. Returns the player count.
    int32_t (*fill)(void*, ReportTables&, uint8_t full, uint8_t final_report){};
    /// Returns the launch's online byte, or zero with no launch.
    uint8_t (*online)(void*, const ReportLaunch*){};
    /// Submits the area, copied game identifier, player id and chat. The status byte is ignored.
    uint8_t (*upload)(void*, uint32_t, const char*, uint32_t, std::string_view){};
    /// Sends the refreshed local report and line to the library. Returns its full status.
    uint32_t (*library_chat)(void*, const ReportPlayer&, std::string_view){};
    /// Steps the timer in the loaded reporting library.
    void (*interval)(void*){};
    /// Delivers an event to the selected routes.
    uint32_t (*submit)(void*, int32_t event, uint8_t routes){};
};

/// Submits an event only when this launch has a score destination.
/// @param tables active destinations and library state
/// @param event match event number
/// @param routes destination mask
/// @param hooks online reporting services
/// @return the report result, or four for a direct game with neither service
uint32_t net_submit_match_report(
    const ReportTables& tables, int32_t event, uint8_t routes, const ReportHooks& hooks
);

/// Advances the library timer and an online match's reporting interval.
/// @param[in,out] launch launch data, null for a direct start
/// @param library_loaded whether a reporting library is active
/// @param hooks timer and event destinations
void core_step_countdown_timer(ReportLaunch* launch, bool library_loaded, const ReportHooks& hooks);

/// Reserves and links the settings, player and scoreboard blocks in seat order.
///
/// @param[in,out] tables fixed storage and permanent references for this match
/// @param hooks storage owner and failure cleanup
/// @return zero on success or one after shutdown on a failed reservation
/// @quirk Only the score list is set on each board. The total and count wait for the first update.
uint32_t net_alloc_report_tables(ReportTables& tables, const ReportHooks& hooks);

/// Refreshes the report and submits a line to the active chat destinations.
///
/// @param game match whose current local seat selects the report at each send
/// @param[in,out] tables player reports, online launch and delivery routes
/// @param line chat text for the match
/// @param hooks report builder and delivery services
/// @return four if unavailable, otherwise the library status or zero without a library
uint32_t net_submit_chat_report(
    const KingdomsGame& game, ReportTables& tables, std::string_view line, const ReportHooks& hooks
);

} // namespace oa::kingdoms::netgame::match_status
