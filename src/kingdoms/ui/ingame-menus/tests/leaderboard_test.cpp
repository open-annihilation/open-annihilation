// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks the leader board's listing and announcement against reference cases.
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace menus = oa::kingdoms::ui::ingame_menus;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/ingame-menus/tests/cases/leaderboard_test.txt"
};

enum AnnounceScoreLeaderBuffer : int8_t {
    announce_score_leader_board,
    announce_score_leader_game,
    announce_score_leader_info,
    announce_score_leader_taken
};

struct AnnounceScoreLeaderCase {
    const char* name{};
    oa::test::Ref this_board{};
    oa::test::Ref board_rows[10]{};
    oa::test::Ref board_leader{};
    uint32_t game_s0_occupied{};
    oa::test::Ref game_s0_info{};
    int32_t game_s0_score{};
    uint32_t game_s0_built{};
    uint16_t game_s0_limit{};
    uint8_t game_s0_status{};
    uint8_t game_s0_index{};
    uint32_t game_s1_occupied{};
    oa::test::Ref game_s1_info{};
    int32_t game_s1_score{};
    uint32_t game_s1_built{};
    uint16_t game_s1_limit{};
    uint8_t game_s1_status{};
    uint8_t game_s1_index{};
    uint32_t game_s2_occupied{};
    oa::test::Ref game_s2_info{};
    int32_t game_s2_score{};
    uint32_t game_s2_built{};
    uint16_t game_s2_limit{};
    uint8_t game_s2_status{};
    uint8_t game_s2_index{};
    uint32_t game_s3_occupied{};
    oa::test::Ref game_s3_info{};
    int32_t game_s3_score{};
    uint32_t game_s3_built{};
    uint16_t game_s3_limit{};
    uint8_t game_s3_status{};
    uint8_t game_s3_index{};
    uint32_t game_s4_occupied{};
    oa::test::Ref game_s4_info{};
    int32_t game_s4_score{};
    uint32_t game_s4_built{};
    uint16_t game_s4_limit{};
    uint8_t game_s4_status{};
    uint8_t game_s4_index{};
    uint32_t game_s5_occupied{};
    oa::test::Ref game_s5_info{};
    int32_t game_s5_score{};
    uint32_t game_s5_built{};
    uint16_t game_s5_limit{};
    uint8_t game_s5_status{};
    uint8_t game_s5_index{};
    uint32_t game_s6_occupied{};
    oa::test::Ref game_s6_info{};
    int32_t game_s6_score{};
    uint32_t game_s6_built{};
    uint16_t game_s6_limit{};
    uint8_t game_s6_status{};
    uint8_t game_s6_index{};
    uint32_t game_s7_occupied{};
    oa::test::Ref game_s7_info{};
    int32_t game_s7_score{};
    uint32_t game_s7_built{};
    uint16_t game_s7_limit{};
    uint8_t game_s7_status{};
    uint8_t game_s7_index{};
    uint32_t game_s8_occupied{};
    oa::test::Ref game_s8_info{};
    int32_t game_s8_score{};
    uint32_t game_s8_built{};
    uint16_t game_s8_limit{};
    uint8_t game_s8_status{};
    uint8_t game_s8_index{};
    uint32_t game_s9_occupied{};
    oa::test::Ref game_s9_info{};
    int32_t game_s9_score{};
    uint32_t game_s9_built{};
    uint16_t game_s9_limit{};
    uint8_t game_s9_status{};
    uint8_t game_s9_index{};
    uint8_t info_i0_flags_hi{};
    uint8_t info_i1_flags_hi{};
    uint8_t info_i2_flags_hi{};
    uint8_t info_i3_flags_hi{};
    uint8_t info_i4_flags_hi{};
    uint8_t info_i5_flags_hi{};
    uint8_t info_i6_flags_hi{};
    uint8_t info_i7_flags_hi{};
    uint8_t info_i8_flags_hi{};
    uint8_t info_i9_flags_hi{};
    oa::test::Ref game_pointer{};
    /// Index into announce_score_leader_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into announce_score_leader_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AnnounceScoreLeaderCalled : uint8_t {
    announce_score_leader_calls_lookup,
    announce_score_leader_calls_format,
    announce_score_leader_calls_chat
};

inline const auto& announce_score_leader_cases =
    reference_file.cases<AnnounceScoreLeaderCase, 10>("announce_score_leader");
inline const auto& announce_score_leader_changes =
    reference_file.changes<109>("announce_score_leader");
inline const auto& announce_score_leader_calls =
    reference_file.calls<AnnounceScoreLeaderCalled, 4, 15>("announce_score_leader");

constexpr uint32_t seat_offset = 0x2404;
constexpr uint32_t seat_stride = 0x110;
constexpr uint32_t name_offset = 0x54;

/// The case's seats as the routine reads them, its rows naming a seat's player
/// by the player's offset in the recorded game block.
struct Match {
    KingdomsGame game{};
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_COUNT> info{};
    std::vector<std::string> lookups{};
    std::vector<std::string> lines{};
};

void seat(
    Match& m,
    int i,
    uint32_t occupied,
    int32_t score,
    uint32_t built,
    uint16_t limit,
    uint8_t status,
    uint8_t index,
    uint8_t flags_hi
) {
    auto& p = m.game.players[i];
    p.occupied = occupied;
    p.player_info = static_cast<oa_ref32>(i + 1);
    p.score = static_cast<uint32_t>(score);
    p.units_built = built;
    p.unit_limit = limit;
    p.status = status;
    p.index = index;
    std::snprintf(p.name, sizeof p.name, "Seat%d", i);
    m.info[i].flags_hi = flags_hi;
}

menus::LeaderBoardHooks hooks_for(Match& m) {
    menus::LeaderBoardHooks h{};
    h.context = &m;
    h.player_reference = [](void*, uint8_t s) {
        return static_cast<oa_ref32>(seat_offset + s * seat_stride);
    };
    h.player = [](void* p, oa_ref32 row) -> const KingdomsPlayer& {
        return static_cast<Match*>(p)->game.players[(row - seat_offset) / seat_stride];
    };
    h.info = [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        return static_cast<Match*>(p)->info.at(ref - 1);
    };
    h.lookup = [](void* p, const char* key) -> const char* {
        static_cast<Match*>(p)->lookups.emplace_back(key);
        return "has taken the lead";
    };
    h.announce = [](void* p, const char* line) {
        static_cast<Match*>(p)->lines.emplace_back(line);
    };
    return h;
}

/// The value a 32-bit reference field holds after the case's changes.
uint32_t after(const AnnounceScoreLeaderCase& c, uint32_t offset, uint32_t before) {
    std::array<uint8_t, 4> bytes{};
    std::memcpy(bytes.data(), &before, 4);
    for (uint32_t k = c.first_change; k < c.first_change + c.change_count; ++k) {
        const auto& change = announce_score_leader_changes[k];
        if (change.offset >= offset && change.offset < offset + 4)
            bytes[change.offset - offset] = change.value;
    }
    uint32_t value{};
    std::memcpy(&value, bytes.data(), 4);
    return value;
}

void check_cases() {
    // The recording places the game block at one address in every case; a row
    // or the leader is that address plus the player's offset.
    int64_t placed = -1;
    const auto offset_of = [&](uint32_t value) -> int64_t {
        return value == 0 ? 0 : int64_t{value} - placed;
    };
    for (const auto& c : announce_score_leader_cases) {
        Match m;

        const struct {
            uint32_t occupied;
            int32_t score;
            uint32_t built;
            uint16_t limit;
            uint8_t status, index, flags_hi;
        } seats[] = {
            {c.game_s0_occupied,
             c.game_s0_score,
             c.game_s0_built,
             c.game_s0_limit,
             c.game_s0_status,
             c.game_s0_index,
             c.info_i0_flags_hi},
            {c.game_s1_occupied,
             c.game_s1_score,
             c.game_s1_built,
             c.game_s1_limit,
             c.game_s1_status,
             c.game_s1_index,
             c.info_i1_flags_hi},
            {c.game_s2_occupied,
             c.game_s2_score,
             c.game_s2_built,
             c.game_s2_limit,
             c.game_s2_status,
             c.game_s2_index,
             c.info_i2_flags_hi},
            {c.game_s3_occupied,
             c.game_s3_score,
             c.game_s3_built,
             c.game_s3_limit,
             c.game_s3_status,
             c.game_s3_index,
             c.info_i3_flags_hi},
            {c.game_s4_occupied,
             c.game_s4_score,
             c.game_s4_built,
             c.game_s4_limit,
             c.game_s4_status,
             c.game_s4_index,
             c.info_i4_flags_hi},
            {c.game_s5_occupied,
             c.game_s5_score,
             c.game_s5_built,
             c.game_s5_limit,
             c.game_s5_status,
             c.game_s5_index,
             c.info_i5_flags_hi},
            {c.game_s6_occupied,
             c.game_s6_score,
             c.game_s6_built,
             c.game_s6_limit,
             c.game_s6_status,
             c.game_s6_index,
             c.info_i6_flags_hi},
            {c.game_s7_occupied,
             c.game_s7_score,
             c.game_s7_built,
             c.game_s7_limit,
             c.game_s7_status,
             c.game_s7_index,
             c.info_i7_flags_hi},
            {c.game_s8_occupied,
             c.game_s8_score,
             c.game_s8_built,
             c.game_s8_limit,
             c.game_s8_status,
             c.game_s8_index,
             c.info_i8_flags_hi},
            {c.game_s9_occupied,
             c.game_s9_score,
             c.game_s9_built,
             c.game_s9_limit,
             c.game_s9_status,
             c.game_s9_index,
             c.info_i9_flags_hi},
        };

        for (int i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& s = seats[i];
            seat(m, i, s.occupied, s.score, s.built, s.limit, s.status, s.index, s.flags_hi);
        }
        menus::LeaderBoard board{};
        board.leader = c.board_leader.buffer == announce_score_leader_game
                           ? static_cast<oa_ref32>(c.board_leader.offset)
                           : 0;
        const auto leader_before = static_cast<uint32_t>(board.leader);
        menus::ui_announce_score_leader(board, m.game, hooks_for(m));

        // Rows: every recorded row is the game block's address plus the row the routine listed.
        for (int k = 0; k < 10; ++k) {
            const auto recorded = after(c, 4 + 4 * k, 0);
            if (recorded != 0 && board.rows[k] != 0 && placed < 0)
                placed = int64_t{recorded} - board.rows[k];
            OA_CHECK(offset_of(recorded) == board.rows[k]);
        }
        // The leader's bytes before the call were the recording's address of that player.
        const auto leader_input =
            leader_before ? static_cast<uint32_t>(placed + leader_before) : 0u;
        OA_CHECK(offset_of(after(c, 0x2c, leader_input)) == board.leader);

        // Calls: a lookup of the announcement, then the line with the new leader's name.
        const auto* calls = &announce_score_leader_calls[c.first_call];
        OA_CHECK(m.lines.size() * 3 == c.call_count);
        OA_CHECK(m.lookups.size() * 3 == c.call_count);
        if (c.call_count == 3) {
            OA_CHECK(calls[0].called == announce_score_leader_calls_lookup);
            OA_CHECK(m.lookups.front() == "HAS_TAKEN_THE_LEAD");
            OA_CHECK(calls[1].called == announce_score_leader_calls_format);
            const auto name = calls[1].arguments[2];
            OA_CHECK(name.buffer == announce_score_leader_game);
            const auto seat_index = (name.offset - seat_offset - name_offset) / seat_stride;
            OA_CHECK(name.offset == board.rows[0] + name_offset);
            OA_CHECK(
                m.lines.front() == "Seat" + std::to_string(seat_index) + " has taken the lead"
            );
            OA_CHECK(calls[2].called == announce_score_leader_calls_chat);
            OA_CHECK(calls[2].arguments[1].offset == 2 && calls[2].arguments[2].offset == 0);
            OA_CHECK(calls[2].arguments[3].offset == 10);
        }
    }
    OA_CHECK(placed > 0);
}
} // namespace

int main() {
    check_cases();
    return oa::test::check_exit_status();
}
