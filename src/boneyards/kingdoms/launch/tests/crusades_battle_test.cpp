// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle rules a launch reply names, in and out of the Darien Crusades,
// against the game's own reading of the same replies.

#include "oa/boneyards/kingdoms_launch.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {

using oa::boneyards::AnswerFieldKind;
using oa::boneyards::LaunchReport;
using oa::boneyards::ServiceAnswer;
using oa::boneyards::kingdoms_launch::LaunchSetup;
using oa::boneyards::kingdoms_launch::read_launch_setup;
using oa::kingdoms::ui::frontend::FrontendMissionSetup;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/boneyards/kingdoms/launch/tests/cases/crusades_battle_test.txt"
};

enum LaunchKeysBuffer : int8_t {
    launch_keys_desk,
    launch_keys_session,
    launch_keys_area_text,
    launch_keys_host_text,
    launch_keys_game_text,
    launch_keys_map_text,
    launch_keys_mtext
};

struct LaunchKeysCase {
    const char* name{};
    oa::test::Ref area{};
    oa::test::Ref host{};
    oa::test::Ref game{};
    oa::test::Ref map{};
    int32_t code{};
    uint32_t bag{};
    uint8_t desk_kind{};
    uint8_t desk_mark{};
    uint8_t session_joined{};
    uint8_t session_stop{};
    int32_t session_list_open{};
    uint32_t session_list_id{};
    oa::test::Ref desk_ref{};
    oa::test::Ref session_ref{};
    uint32_t copy_slot{};
    uint32_t whole_copy_slot{};
    int32_t from_service{};
    int32_t creator{};
    int32_t ready{};
    int32_t player_limit{};
    int32_t reserved_a{};
    int32_t reserved_b{};
    int32_t lock_options{};
    int32_t max_units{};
    int32_t on_death{};
    int32_t line_of_sight{};
    int32_t cheats{};
    int32_t location{};
    int32_t carried{};
    int32_t watching{};
    int32_t tournament{};
    int32_t kingdom{};
    int32_t team{};
    int32_t marked{};
    int32_t map_revealed{};
    uint8_t game_kind{};
    uint8_t race_ar{};
    uint8_t race_ta{};
    uint8_t race_ve{};
    uint8_t race_zh{};
    uint8_t race_cr{};
    bool copy_slot_written{};
    uint32_t copy_slot_after{};
    bool whole_copy_slot_written{};
    uint32_t whole_copy_slot_after{};
    bool from_service_written{};
    int32_t from_service_after{};
    bool creator_written{};
    int32_t creator_after{};
    bool ready_written{};
    int32_t ready_after{};
    bool player_limit_written{};
    int32_t player_limit_after{};
    bool reserved_a_written{};
    int32_t reserved_a_after{};
    bool reserved_b_written{};
    int32_t reserved_b_after{};
    bool lock_options_written{};
    int32_t lock_options_after{};
    bool max_units_written{};
    int32_t max_units_after{};
    bool on_death_written{};
    int32_t on_death_after{};
    bool line_of_sight_written{};
    int32_t line_of_sight_after{};
    bool cheats_written{};
    int32_t cheats_after{};
    bool location_written{};
    int32_t location_after{};
    bool carried_written{};
    int32_t carried_after{};
    bool watching_written{};
    int32_t watching_after{};
    bool tournament_written{};
    int32_t tournament_after{};
    bool kingdom_written{};
    int32_t kingdom_after{};
    bool team_written{};
    int32_t team_after{};
    bool marked_written{};
    int32_t marked_after{};
    bool map_revealed_written{};
    int32_t map_revealed_after{};
    bool game_kind_written{};
    uint8_t game_kind_after{};
    bool race_ar_written{};
    uint8_t race_ar_after{};
    bool race_ta_written{};
    uint8_t race_ta_after{};
    bool race_ve_written{};
    uint8_t race_ve_after{};
    bool race_zh_written{};
    uint8_t race_zh_after{};
    bool race_cr_written{};
    uint8_t race_cr_after{};
    /// Index into launch_keys_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LaunchKeysCalled : uint8_t {
    launch_keys_calls_read_number,
    launch_keys_calls_read_wide,
    launch_keys_calls_read_text,
    launch_keys_calls_copy_limited,
    launch_keys_calls_copy_whole,
    launch_keys_calls_bind_list,
    launch_keys_calls_bind_leave,
    launch_keys_calls_allocate,
    launch_keys_calls_release,
    launch_keys_calls_expansion,
    launch_keys_calls_leave_game,
    launch_keys_calls_translate,
    launch_keys_calls_show
};

using LaunchKeysCall = oa::test::Call<LaunchKeysCalled, 3>;

inline const auto& launch_keys_cases = reference_file.cases<LaunchKeysCase, 23>("launch_keys");
inline const auto& launch_keys_calls =
    reference_file.calls<LaunchKeysCalled, 3, 544>("launch_keys");

/// Every key the reader takes as a signed number.
constexpr const char* kNumbers[] = {
    "5th_race",
    "creator",
    "playerlimit",
    "lockOptions",
    "on_death",
    "deathopt",
    "map_revealed",
    "cheats",
    "location",
    "watching",
    "tournament",
    "team",
    "kingdom",
    "game_type"
};
/// Every key the reader takes as an unsigned number.
constexpr const char* kWideNumbers[] = {"max_units", "los"};
/// Every key the reader takes as a text.
constexpr const char* kTexts[] = {"mission", "map_races_allowed"};

/// What a recorded reply held: one value for all the keys of a kind.
struct Sent {
    std::optional<int32_t> number{};
    std::optional<uint32_t> wide{};
    const char* text{};
    bool iron_plague{true};
};

/// The recorded cases' replies, in their order.
constexpr Sent kSent[] = {
    {},
    {0, 0},
    {1, 250},
    {2, 1},
    {5, 500},
    {6, 0},
    {7, 1000},
    {3, {}},
    {{}, 20},
    {1, 250, nullptr, false},
    {},
    {0, 0},
    {1, 250},
    {2, 1},
    {5, 500},
    {6, 0},
    {7, 1000},
    {3, {}},
    {{}, 20},
    {1, 250, nullptr, false},
    {{}, {}, "HATVTC"},
    {1, 250, "HVTA"},
    {2, 250, "TZHA"},
};
static_assert(std::size(kSent) == oa::test::row_count<decltype(launch_keys_cases)>);

/// Reads a reply with the given fields.
LaunchSetup read(const ServiceAnswer& fields, bool crusades, bool iron_plague = true) {
    LaunchReport launch{};
    launch.game_id = "0c0ffee0d15ea5e0";
    launch.session = "Night War";
    launch.address = "10.66.1.10";
    launch.password = "secret";
    launch.fields = &fields;
    return read_launch_setup(launch, {"oa_host", crusades, iron_plague});
}

/// Adds a signed number to a reply.
void number(ServiceAnswer& reply, const char* key, int32_t value) {
    reply.fields.push_back({key, std::to_string(value), AnswerFieldKind::signed_number});
}

/// Adds an unsigned number to a reply.
void wide(ServiceAnswer& reply, const char* key, uint32_t value) {
    reply.fields.push_back({key, std::to_string(value), AnswerFieldKind::unsigned_number});
}

void check_recorded_replies() {
    for (std::size_t i = 0; i < std::size(launch_keys_cases); ++i) {
        const LaunchKeysCase& c = launch_keys_cases[i];
        const Sent& sent = kSent[i];
        ServiceAnswer reply{};
        if (sent.number)
            for (const char* key : kNumbers)
                number(reply, key, *sent.number);
        if (sent.wide)
            for (const char* key : kWideNumbers)
                wide(reply, key, *sent.wide);
        if (sent.text != nullptr)
            for (const char* key : kTexts)
                reply.fields.push_back({key, sent.text, AnswerFieldKind::text});
        const LaunchSetup got = read(reply, c.desk_kind != 0, sent.iron_plague);
        const FrontendMissionSetup& setup = got.setup;
        // A refused launch leaves the game it was asked for.
        const bool refused = std::ranges::any_of(
            std::span(launch_keys_calls).subspan(c.first_call, c.call_count),
            [](const LaunchKeysCall& call) { return call.called == launch_keys_calls_leave_game; }
        );
        OA_CHECK(got.launches == !refused);
        OA_CHECK(got.notice == (refused ? "NEED_EXPANSION_TO_PLAY" : ""));
        OA_CHECK(setup.from_service == c.from_service_after);
        OA_CHECK(setup.creator == c.creator_after);
        OA_CHECK(setup.ready == c.ready_after);
        OA_CHECK(setup.player_limit == c.player_limit_after);
        OA_CHECK(setup.lock_options == c.lock_options_after);
        // A War Room launch supplies 250 when the reply omits the limit.
        OA_CHECK(setup.max_units == (!refused && !sent.wide ? 250 : c.max_units_after));
        OA_CHECK(setup.on_death == c.on_death_after);
        OA_CHECK(setup.line_of_sight == c.line_of_sight_after);
        OA_CHECK(setup.cheats == c.cheats_after);
        OA_CHECK(setup.location == c.location_after);
        OA_CHECK(setup.watching == c.watching_after);
        OA_CHECK(setup.tournament == c.tournament_after);
        OA_CHECK(setup.kingdom == c.kingdom_after);
        OA_CHECK(setup.team == c.team_after);
        OA_CHECK(setup.marked == c.marked_after);
        OA_CHECK(setup.map_revealed == c.map_revealed_after);
        OA_CHECK(setup.game_kind == c.game_kind_after);
        OA_CHECK(setup.race_ar == c.race_ar_after);
        OA_CHECK(setup.race_ta == c.race_ta_after);
        OA_CHECK(setup.race_ve == c.race_ve_after);
        OA_CHECK(setup.race_zh == c.race_zh_after);
        OA_CHECK(setup.race_cr == c.race_cr_after);
        // Nothing writes this rule when a reply is read.
        OA_CHECK(!c.carried_written || c.carried_after == 0);
        OA_CHECK(setup.carried_after_location == 0);
    }
}

/// A battle for a territory: the rules the service names, and the texts the
/// room and the report take.
void check_a_territory_battle() {
    ServiceAnswer reply{};
    number(reply, "creator", 1);
    number(reply, "game_type", 4);
    wide(reply, "max_units", 250);
    number(reply, "tournament", 1);
    number(reply, "watching", 0);
    number(reply, "lockOptions", 1);
    number(reply, "deathopt", 1);
    number(reply, "on_death", 2);
    number(reply, "kingdom", 3);
    number(reply, "team", 2);
    reply.fields.push_back({"mission", "adamantine gate", AnswerFieldKind::text});
    const LaunchSetup got = read(reply, true);
    const FrontendMissionSetup& setup = got.setup;
    OA_CHECK(got.launches && got.notice.empty());
    OA_CHECK(setup.creator == 1 && setup.lock_options == 1 && setup.tournament == 1);
    OA_CHECK(setup.max_units == 250 && setup.watching == 1 && setup.game_kind == 1);
    // The host's rule for a monarch's death has a key of its own.
    OA_CHECK(setup.on_death == 1);
    OA_CHECK(setup.kingdom == 3 && setup.team == 2);
    OA_CHECK(std::string(setup.mission_name) == "adamantine gate");
    OA_CHECK(std::string(setup.host_text) == "Night War");
    OA_CHECK(std::string(setup.game_name) == "10.66.1.10");
    OA_CHECK(std::string(setup.map_text) == "secret");
    OA_CHECK(std::string(setup.player_name) == "oa_host");
}

/// Only the unit limit accepts either kind of number. A refused battle has no rules.
void check_what_a_reply_lacks() {
    ServiceAnswer reply{};
    number(reply, "max_units", 500);
    wide(reply, "tournament", 1);
    reply.fields.push_back({"lockOptions", "1", AnswerFieldKind::text});
    LaunchSetup got = read(reply, true);
    OA_CHECK(got.launches && got.setup.max_units == 500);
    OA_CHECK(got.setup.tournament == 0 && got.setup.lock_options == 0);

    LaunchReport refused{};
    refused.result = 5;
    got = read_launch_setup(refused, {nullptr, true, true});
    OA_CHECK(!got.launches && got.setup.from_service == 0);
    OA_CHECK(got.notice == "Wrong password for game");
    got = read_launch_setup(LaunchReport{}, {});
    OA_CHECK(got.launches && got.setup.max_units == 250 && got.setup.watching == 2);
}

} // namespace

int main() {
    check_recorded_replies();
    check_a_territory_battle();
    check_what_a_reply_lacks();
    return oa::test::check_exit_status();
}
