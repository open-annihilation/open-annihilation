// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Player scores, unit state and radar image row order.

#include "oa/kingdoms/data/persist.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms::data::persist;
namespace sb = oa::data::save_bank;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/data/persist/tests/cases/match_sections_test.txt"
};

enum ManaReadBuffer : int8_t {
    mana_read_bank,
    mana_read_table,
    mana_read_account,
    mana_read_blob,
    mana_read_label,
    mana_read_data,
    mana_read_unit
};

struct ManaReadCase {
    oa::test::Ref current{};
    oa::test::Ref unit_ref{};
    oa::test::Ref bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    /// Index into mana_read_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mana_read_cases = reference_file.cases<ManaReadCase, 3>("mana_read");
inline const auto& mana_read_changes = reference_file.changes<8>("mana_read");

enum ManaWriteBuffer : int8_t {
    mana_write_bank,
    mana_write_table,
    mana_write_account,
    mana_write_blob,
    mana_write_label,
    mana_write_data,
    mana_write_unit
};

struct ManaWriteCase {
    oa::test::Ref current{};
    oa::test::Ref unit_ref{};
    oa::test::Ref bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    /// Index into mana_write_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mana_write_cases = reference_file.cases<ManaWriteCase, 2>("mana_write");
inline const auto& mana_write_changes = reference_file.changes<10>("mana_write");

enum MotionReadBuffer : int8_t {
    motion_read_bank,
    motion_read_table,
    motion_read_account,
    motion_read_blob,
    motion_read_label,
    motion_read_data,
    motion_read_unit,
    motion_read_motion
};

struct MotionReadCase {
    oa::test::Ref motion_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    uint8_t motion_state[56]{};
    /// Index into motion_read_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& motion_read_cases = reference_file.cases<MotionReadCase, 3>("motion_read");
inline const auto& motion_read_changes = reference_file.changes<132>("motion_read");

enum MotionWriteBuffer : int8_t {
    motion_write_bank,
    motion_write_table,
    motion_write_account,
    motion_write_blob,
    motion_write_label,
    motion_write_data,
    motion_write_unit,
    motion_write_motion
};

struct MotionWriteCase {
    oa::test::Ref motion_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    uint8_t motion_state[56]{};
    /// Index into motion_write_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& motion_write_cases = reference_file.cases<MotionWriteCase, 2>("motion_write");
inline const auto& motion_write_changes = reference_file.changes<88>("motion_write");

enum OpenGameBuffer : int8_t { open_game_path, open_game_storage };

struct OpenGameCase {
    oa::test::Ref path_ref{};
    oa::test::Ref result{};
    /// Index into open_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenGameCalled : uint8_t {
    open_game_calls_allocate,
    open_game_calls_read,
    open_game_calls_release
};

inline const auto& open_game_cases = reference_file.cases<OpenGameCase, 2>("open_game");
inline const auto& open_game_calls = reference_file.calls<OpenGameCalled, 4, 5>("open_game");

enum StridedBuffer : int8_t {
    strided_bank,
    strided_table,
    strided_account,
    strided_blob,
    strided_label,
    strided_data,
    strided_rows,
    strided_pixels
};

struct StridedCase {
    oa::test::Ref rows_ref{};
    oa::test::Ref bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint32_t rows_width{};
    int32_t rows_height{};
    int32_t rows_stride{};
    oa::test::Ref rows_base{};
    uint8_t pixels_samples[16]{};
    /// Index into strided_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& strided_cases = reference_file.cases<StridedCase, 5>("strided");
inline const auto& strided_changes = reference_file.changes<62>("strided");

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::Motion;

/// Compares the entire unit, motion and selected blob against a case's changed bytes.
template <class Case, class Change, class Invoke>
void check_blob(const Case& c, const Change& changes, Invoke invoke) {
    sb::Bank bank{};
    OA_CHECK(sb::bank_reset(&bank));
    sb::bank_open_account(&bank, "Units");
    const auto* label = reinterpret_cast<const char*>(c.label_text);
    sb::bank_open_blob_name(&bank, label);
    OA_CHECK(sb::bank_blob_write(&bank, c.data_bytes, c.blob_size) == c.blob_size);
    sb::bank_blob_seek(&bank, static_cast<int32_t>(c.blob_position));

    KingdomsUnit unit{};
    Motion motion{};
    if constexpr (requires { c.unit_slot; }) {
        unit.slot_index = c.unit_slot;
        unit.mana_current = std::bit_cast<float>(c.unit_mana);
        if constexpr (requires { c.motion_state; })
            std::memcpy(static_cast<void*>(&motion), c.motion_state, sizeof motion);
        // Leave another blob open so a missing selection is observable.
        sb::bank_open_blob_name(&bank, "Other");
    }

    auto expected_unit = unit;
    auto expected_motion = motion;
    auto expected_bytes = std::to_array(c.data_bytes);
    auto position = c.blob_position;
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case mana_read_blob:
            OA_CHECK(change.offset == 12);
            position = change.value;
            break;
        case mana_read_data:
            expected_bytes[change.offset] = change.value;
            break;
        case mana_read_unit:
            reinterpret_cast<uint8_t*>(&expected_unit)[change.offset] = change.value;
            break;
        case motion_read_motion:
            reinterpret_cast<uint8_t*>(&expected_motion)[change.offset] = change.value;
            break;
        default:
            OA_CHECK(false);
        }
    }
    invoke(bank, unit, motion);
    OA_CHECK(std::memcmp(&expected_unit, &unit, sizeof unit) == 0);
    OA_CHECK(std::memcmp(&expected_motion, &motion, sizeof motion) == 0);
    const auto& account = bank.accounts->items[0];
    OA_CHECK(account.open_blob == 0);
    const auto& blob = account.blobs[0];
    OA_CHECK(std::string_view(blob.name) == label);
    OA_CHECK(blob.size == static_cast<int32_t>(c.blob_size));
    OA_CHECK(blob.position == static_cast<int32_t>(position));
    if (blob.size > 0 && blob.size == static_cast<int32_t>(c.blob_size))
        OA_CHECK(std::memcmp(blob.data, expected_bytes.data(), c.blob_size) == 0);
    sb::bank_destroy(&bank);
}

void check_unit_blobs() {
    for (const auto& c : mana_read_cases)
        check_blob(c, mana_read_changes, [](auto& b, auto& u, Motion&) {
            save_read_unit_acc(b, u);
        });
    for (const auto& c : mana_write_cases)
        check_blob(c, mana_write_changes, [](auto& b, auto& u, Motion&) {
            save_write_unit_acc(b, u);
        });
    for (const auto& c : motion_read_cases)
        check_blob(c, motion_read_changes, [](auto& b, auto& u, Motion& m) {
            save_read_unit_mobility(b, u, m);
        });
    for (const auto& c : motion_write_cases)
        check_blob(c, motion_write_changes, [](auto& b, auto& u, Motion& m) {
            save_write_unit_mobility(b, u, m);
        });
}

void check_image_rows() {
    for (const auto& c : strided_cases)
        check_blob(c, strided_changes, [&](auto& bank, KingdomsUnit&, Motion&) {
            sb::ImageRows image{
                c.rows_width,
                static_cast<uint32_t>(c.rows_height),
                static_cast<uint32_t>(c.rows_stride),
                c.pixels_samples + c.rows_base.offset
            };
            sb::save_write_image_rows(&image, &bank);
        });
}

struct GameFile {
    sb::ByteImage image{};
    std::string opened{};
    int reads{};

    static bool read(void* context, const char* path, sb::ByteImage* image) {
        auto& file = *static_cast<GameFile*>(context);
        file.opened = path;
        ++file.reads;
        return sb::byte_image_assign(image, file.image.data, file.image.size);
    }
};

void check_open_game() {
    sb::Bank saved{};
    OA_CHECK(sb::bank_reset(&saved));
    sb::bank_open_account(&saved, "Summary");
    sb::bank_set_int(&saved, "Game Time", 17);
    sb::bank_open_account(&saved, "Units");
    sb::bank_set_int(&saved, "Version", 44);
    for (const auto& c : open_game_cases) {
        const auto calls = std::span(open_game_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(calls[0].called == open_game_calls_allocate);
        OA_CHECK(calls[1].called == open_game_calls_read);
        OA_CHECK(calls[1].arguments[1].buffer == c.path_ref.buffer);
        OA_CHECK(calls[1].arguments[3].offset == 0);
        GameFile file{};
        const char* description = calls[1].result.offset ? "Kingdoms Saved Game v1" : "Other";
        OA_CHECK(sb::bank_write_image(&saved, description, true, &file.image, bank_layout));
        const sb::FileSource files{&file, GameFile::read};
        auto game = save_open_kingdoms_saved_game("Test.sav", files);
        OA_CHECK(file.opened == "Test.sav" && file.reads == 1);
        OA_CHECK(bool(game) == (c.result.buffer == open_game_storage));
        if (game) {
            OA_CHECK(calls.size() == 2);
            OA_CHECK(sb::bank_open_account(game.get(), "Summary"));
            OA_CHECK(sb::bank_get_int(game.get(), "Game Time", 0) == 17);
            OA_CHECK(sb::bank_open_account(game.get(), "Units"));
            OA_CHECK(sb::bank_get_int(game.get(), "Version", 0) == 44);
        } else {
            OA_CHECK(calls.size() == 3 && calls.back().called == open_game_calls_release);
        }
        sb::byte_image_free(&file.image);
        OA_CHECK(!save_open_kingdoms_saved_game("Empty.sav", files));
    }
    sb::bank_destroy(&saved);
}

enum ScoreLoadBuffer : int8_t {
    score_load_game,
    score_load_info,
    score_load_pool,
    score_load_bank,
    score_load_payload,
    score_load_side
};

struct ScoreLoadCase {
    oa::test::Ref store{};
    oa::test::Ref game_first_info{};
    oa::test::Ref game_first_pool{};
    oa::test::Ref game_info{};
    oa::test::Ref game_pool{};
    uint8_t game_status{};
    uint8_t game_absent{};
    uint8_t game_watcher{};
    uint8_t game_custom{};
    uint8_t game_human{};
    int32_t game_sides{};
    uint8_t game_side[6]{};
    uint8_t game_name[5]{};
    uint32_t game_clock[8]{};
    uint8_t game_allied[11]{};
    uint32_t game_update{};
    uint32_t game_outcome{};
    uint16_t game_kills{};
    uint16_t game_losses{};
    uint32_t game_score{};
    uint8_t info_side{};
    uint8_t info_colour{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_gate{};
    /// Bit pattern.
    uint64_t pool_total{};
    /// Bit pattern.
    uint64_t pool_wasted{};
    oa::test::Ref bank_table{};
    oa::test::Ref bank_accounts{};
    oa::test::Ref bank_fields{};
    oa::test::Ref bank_blobs{};
    uint32_t bank_size{};
    oa::test::Ref bank_data{};
    uint32_t bank_kind0{};
    /// Bit pattern.
    uint64_t bank_real0{};
    uint32_t bank_kind1{};
    /// Bit pattern.
    uint64_t bank_real1{};
    uint32_t bank_kind2{};
    /// Bit pattern.
    uint64_t bank_real2{};
    uint32_t bank_kind3{};
    /// Bit pattern.
    uint64_t bank_real3{};
    uint32_t payload_clock[8]{};
    uint8_t payload_allied[11]{};
    uint8_t side_name[6]{};
    oa::test::Ref match{};
    /// Index into score_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into score_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScoreLoadCalled : uint8_t {
    score_load_calls_account,
    score_load_calls_blob,
    score_load_calls_kind,
    score_load_calls_integer,
    score_load_calls_text,
    score_load_calls_real_index,
    score_load_calls_length,
    score_load_calls_team
};

inline const auto& score_load_cases = reference_file.cases<ScoreLoadCase, 6>("score_load");
inline const auto& score_load_changes = reference_file.changes<264>("score_load");
inline const auto& score_load_calls = reference_file.calls<ScoreLoadCalled, 3, 178>("score_load");

enum ScoreSaveBuffer : int8_t {
    score_save_game,
    score_save_info,
    score_save_pool,
    score_save_bank
};

struct ScoreSaveCase {
    oa::test::Ref store{};
    oa::test::Ref game_first_info{};
    oa::test::Ref game_first_pool{};
    oa::test::Ref game_info{};
    oa::test::Ref game_pool{};
    uint8_t game_status{};
    uint8_t game_absent{};
    uint8_t game_watcher{};
    uint8_t game_custom{};
    uint8_t game_human{};
    int32_t game_sides{};
    uint8_t game_side[6]{};
    uint8_t game_name[5]{};
    uint32_t game_clock[8]{};
    uint8_t game_allied[11]{};
    uint32_t game_update{};
    uint32_t game_outcome{};
    uint16_t game_kills{};
    uint16_t game_losses{};
    uint32_t game_score{};
    uint8_t info_side{};
    uint8_t info_colour{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_gate{};
    /// Bit pattern.
    uint64_t pool_total{};
    /// Bit pattern.
    uint64_t pool_wasted{};
    oa::test::Ref match{};
    /// Index into score_save_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScoreSaveCalled : uint8_t {
    score_save_calls_account,
    score_save_calls_blob,
    score_save_calls_kind,
    score_save_calls_integer,
    score_save_calls_text,
    score_save_calls_real,
    score_save_calls_write,
    score_save_calls_team
};

inline const auto& score_save_cases = reference_file.cases<ScoreSaveCase, 4>("score_save");
inline const auto& score_save_calls = reference_file.calls<ScoreSaveCalled, 4, 95>("score_save");

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsPlayerPool;

struct ScoreState {
    KingdomsGame game{};
    KingdomsPlayerInfo info{};
    KingdomsPlayerPool pool{};
    int32_t kind{};
    int kind_calls{};
    int team_calls{};
    uint8_t team{};
    const KingdomsPlayer* team_player{};

    PlayerScoreHooks hooks() {
        return {
            this,
            [](void* context, uint32_t ref) -> KingdomsPlayerInfo& {
                OA_CHECK(ref == 1);
                return static_cast<ScoreState*>(context)->info;
            },
            [](void* context, uint32_t ref) -> KingdomsPlayerPool& {
                OA_CHECK(ref == 2);
                return static_cast<ScoreState*>(context)->pool;
            },
            [](void* context, uint32_t mission) {
                OA_CHECK(mission == 0);
                auto& state = *static_cast<ScoreState*>(context);
                ++state.kind_calls;
                return state.kind;
            },
            [](void* context, KingdomsPlayer& player, uint8_t team) {
                auto& state = *static_cast<ScoreState*>(context);
                ++state.team_calls;
                state.team = team;
                state.team_player = &player;
            },
            [](void* context, const KingdomsPlayer& player) {
                auto& state = *static_cast<ScoreState*>(context);
                ++state.team_calls;
                state.team_player = &player;
                return state.team;
            },
        };
    }

    template <class Case>
    void prepare(const Case& data) {
        game.players[0].status = data.game_absent;
        game.players[0].player_info = data.game_first_info.buffer == -1 ? 0 : 1;
        game.players[0].float_object = data.game_first_pool.buffer == -1 ? 0 : 2;
        game.players[10].status = data.game_watcher;
        game.send_enable = data.game_custom;
        game.local_seat = data.game_human;
        game.side_count = data.game_sides;
        std::memcpy(game.sides[1].name, data.game_side, sizeof data.game_side);
        std::memcpy(
            reinterpret_cast<uint8_t*>(&game) + offsetof(KingdomsGame, last_clock),
            data.game_clock,
            sizeof data.game_clock
        );
        auto& player = game.players[9];
        player.player_info = static_cast<uint32_t>(data.game_info.buffer);
        player.float_object = static_cast<uint32_t>(data.game_pool.buffer);
        player.status = data.game_status;
        std::memcpy(player.name, data.game_name, sizeof data.game_name);
        std::memcpy(player.allied, data.game_allied, sizeof data.game_allied);
        player.schedule_tick = data.game_update;
        player.win_lose_tick = data.game_outcome;
        player.kills = data.game_kills;
        player.losses = data.game_losses;
        player.score = data.game_score;
        info.side = data.info_side;
        info.colour = data.info_colour;
        pool.level = std::bit_cast<float>(data.pool_level);
        pool.cap = std::bit_cast<float>(data.pool_cap);
        pool.gate = std::bit_cast<float>(data.pool_gate);
        pool.total = std::bit_cast<double>(data.pool_total);
        pool.wasted = std::bit_cast<double>(data.pool_wasted);
    }
};

constexpr const char* score_reals[] = {
    "Mogrium", "MogriumSpecialLimit", "MogriumProduced", "MogriumWasted"
};

void test_score_load() {
    constexpr const char* accounts[] = {
        "Players",
        "Player0",
        "Player1",
        "Player2",
        "Player3",
        "Player4",
        "Player5",
        "Player6",
        "Player7",
        "Player8",
        "Player9"
    };
    constexpr const char* fields[] = {
        "Human Player",
        "Custom Scoring",
        "Kills",
        "Losses",
        "Score",
        "UpdateTime",
        "WinLoseTime",
        "Logo",
        "Team"
    };
    for (const auto& data : score_load_cases) {
        ScoreState state{};
        state.prepare(data);
        auto expected = state;
        uint8_t* buffers[] = {
            reinterpret_cast<uint8_t*>(&expected.game),
            reinterpret_cast<uint8_t*>(&expected.info),
            reinterpret_cast<uint8_t*>(&expected.pool)
        };
        for (auto change :
             std::span(score_load_changes).subspan(data.first_change, data.change_count))
            buffers[change.buffer][change.offset] = change.value;

        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        int field = 0;
        int real = 0;
        size_t account = 0;
        int team_calls = 0;
        int kind_calls = 0;
        int64_t team = 0;
        const uint64_t reals[] = {
            data.bank_real0, data.bank_real1, data.bank_real2, data.bank_real3
        };
        for (const auto& call :
             std::span(score_load_calls).subspan(data.first_call, data.call_count)) {
            const int64_t value = call.result.offset;
            switch (call.called) {
            case score_load_calls_account:
                OA_CHECK(account < std::size(accounts));
                if (value != 0 && account < std::size(accounts))
                    sb::bank_open_account(&bank, accounts[account]);
                ++account;
                break;
            case score_load_calls_integer:
                if (call.arguments[2].offset != value)
                    OA_CHECK(sb::bank_set_int(&bank, fields[field], static_cast<int32_t>(value)));
                ++field;
                break;
            case score_load_calls_blob:
                sb::bank_open_blob_name(&bank, account == 1 ? "GameTime" : "Alliances");
                if (account == 1)
                    sb::bank_blob_write(&bank, data.payload_clock, sizeof data.payload_clock);
                sb::bank_blob_seek(&bank, 0);
                break;
            case score_load_calls_text:
                if (call.result.buffer == score_load_side) {
                    char side[7]{};
                    std::memcpy(side, data.side_name, sizeof data.side_name);
                    OA_CHECK(sb::bank_set_text(&bank, "Side", side));
                }
                break;
            case score_load_calls_real_index:
                if (value < 4)
                    OA_CHECK(
                        sb::bank_set_real(
                            &bank, score_reals[real], std::bit_cast<double>(reals[value])
                        )
                    );
                ++real;
                break;
            case score_load_calls_length: {
                uint8_t row[12]{};
                std::memcpy(row, data.payload_allied, sizeof data.payload_allied);
                sb::bank_blob_write(&bank, row, static_cast<uint32_t>(value));
                sb::bank_blob_seek(&bank, 0);
                break;
            }
            case score_load_calls_kind:
                state.kind = static_cast<int32_t>(value);
                ++kind_calls;
                break;
            case score_load_calls_team:
                ++team_calls;
                team = call.arguments[2].offset;
                break;
            }
        }
        OA_CHECK(account == std::size(accounts));
        save_read_player_scores(state.game, bank, state.hooks());
        // The second alliance rows are rebuilt on load (test_returned_alliances).
        for (size_t seat = 0; seat < std::size(state.game.players); ++seat)
            std::memcpy(
                expected.game.players[seat].block_after_allied,
                state.game.players[seat].block_after_allied,
                sizeof state.game.players[seat].block_after_allied
            );
        OA_CHECK(std::memcmp(&state.game, &expected.game, sizeof state.game) == 0);
        OA_CHECK(std::memcmp(&state.info, &expected.info, sizeof state.info) == 0);
        OA_CHECK(std::memcmp(&state.pool, &expected.pool, sizeof state.pool) == 0);
        OA_CHECK(state.kind_calls == kind_calls);
        OA_CHECK(state.team_calls == team_calls);
        OA_CHECK(state.team == team);
        if (team_calls)
            OA_CHECK(state.team_player == &state.game.players[9]);
        OA_CHECK(bank.accounts->count == 11);
        OA_CHECK(bank.accounts->open == 1);
        // Only Players and the last seat existed before the read.
        if (bank.accounts->count == 11) {
            for (size_t i = 2; i < std::size(accounts); ++i)
                OA_CHECK(std::strcmp(bank.accounts->items[i].name, accounts[i - 1]) == 0);
        }
        sb::bank_destroy(&bank);
    }
}

/// Checks the optional recipient mask independently in both directions.
void test_mana_recipients() {
    ScoreState state{};
    auto& player = state.game.players[0];
    player.status = 1;
    player.player_info = 1;
    player.float_object = 2;
    player.share_with[1] = player.share_with[9] = 1;
    sb::Bank bank{};
    OA_CHECK(sb::bank_reset(&bank));
    save_write_player_scores(state.game, bank, state.hooks());
    OA_CHECK(sb::bank_open_account(&bank, "Player0"));
    OA_CHECK(sb::bank_get_int(&bank, "AutoShareMana", 0) == 514);
    OA_CHECK(sb::bank_set_int(&bank, "AutoShareMana", 4));
    save_read_player_scores(state.game, bank, state.hooks());
    for (size_t seat = 0; seat < std::size(player.share_with); ++seat)
        OA_CHECK(player.share_with[seat] == (seat == 2));
    player.share_with[2] = 0;
    save_write_player_scores(state.game, bank, state.hooks());
    OA_CHECK(sb::bank_open_account(&bank, "Player0"));
    OA_CHECK(sb::bank_get_int(&bank, "AutoShareMana", 0) == 0);
    sb::bank_destroy(&bank);
}

/// Checks that a match without teams marks each seat's returned alliances on
/// load, so a one-way alliance does not count and one with a computer does.
void test_returned_alliances() {
    ScoreState state{};
    state.kind = 1;
    auto& game = state.game;
    for (uint8_t seat = 0; seat < 3; ++seat) {
        game.players[seat].status = seat == 1 ? 2 : 1;
        game.players[seat].index = seat;
        game.players[seat].player_info = 1;
        game.players[seat].float_object = 2;
    }
    // Reading opens the missing seats' accounts, so each round trip has a bank of its own.
    const auto round_trip = [&] {
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        save_write_player_scores(game, bank, state.hooks());
        save_read_player_scores(game, bank, state.hooks());
        sb::bank_destroy(&bank);
    };
    game.players[0].allied[1] = 1;
    game.players[0].allied[2] = 1;
    round_trip();
    OA_CHECK(oa::kingdoms::seat_counts_ally(game.players[0], 1));
    OA_CHECK(!oa::kingdoms::seat_counts_ally(game.players[0], 2));
    OA_CHECK(!oa::kingdoms::seat_counts_ally(game.players[2], 0));
    game.players[2].allied[0] = 1;
    round_trip();
    OA_CHECK(oa::kingdoms::seat_counts_ally(game.players[0], 2));
    OA_CHECK(oa::kingdoms::seat_counts_ally(game.players[2], 0));
}

void test_score_save() {
    constexpr const char* players[] = {"Player9", "Player9", "Player9", "Player0"};
    static_assert(std::size(players) == oa::test::row_count<decltype(score_save_cases)>);
    size_t index = 0;
    constexpr const char* integers[] = {
        "Human Player",
        "Custom Scoring",
        "Kills",
        "Losses",
        "Score",
        "UpdateTime",
        "WinLoseTime",
        "Controller",
        "Logo",
        "Team"
    };
    for (const auto& data : score_save_cases) {
        ScoreState state{};
        state.prepare(data);
        const auto calls = std::span(score_save_calls).subspan(data.first_call, data.call_count);
        int kind_calls = 0;
        int team_calls = 0;
        for (const auto& call : calls) {
            if (call.called == score_save_calls_kind) {
                ++kind_calls;
                state.kind = static_cast<int32_t>(call.result.offset);
            } else if (call.called == score_save_calls_team) {
                ++team_calls;
                state.team = static_cast<uint8_t>(call.result.offset);
            }
        }
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        const auto before = state.game;
        save_write_player_scores(state.game, bank, state.hooks());
        OA_CHECK(std::memcmp(&state.game, &before, sizeof before) == 0);
        OA_CHECK(state.kind_calls == kind_calls);
        OA_CHECK(state.team_calls == team_calls);
        OA_CHECK(bank.accounts->count == 2);
        int account = -1;
        int field = 0;
        int integer = 0;
        int real = 0;
        const char* player_account = players[index++];
        const auto* bytes = reinterpret_cast<const uint8_t*>(&before);
        for (const auto& call : calls) {
            if (call.called == score_save_calls_account) {
                ++account;
                field = 0;
            }
            if (account >= bank.accounts->count)
                break;
            const auto& saved = bank.accounts->items[account];
            switch (call.called) {
            case score_save_calls_account:
                OA_CHECK(std::strcmp(saved.name, account == 0 ? "Players" : player_account) == 0);
                OA_CHECK(saved.blob_count == 1);
                break;
            case score_save_calls_team:
                OA_CHECK(
                    reinterpret_cast<const uint8_t*>(state.team_player) ==
                    reinterpret_cast<const uint8_t*>(&state.game) + call.arguments[1].offset
                );
                break;
            case score_save_calls_blob:
                if (saved.blob_count)
                    OA_CHECK(
                        std::strcmp(saved.blobs[0].name, account == 0 ? "GameTime" : "Alliances") ==
                        0
                    );
                break;
            case score_save_calls_write:
                if (saved.blob_count) {
                    const auto& blob = saved.blobs[0];
                    OA_CHECK(blob.size == call.arguments[2].offset);
                    OA_CHECK(blob.position == call.result.offset);
                    if (blob.size == call.arguments[2].offset)
                        OA_CHECK(
                            std::memcmp(
                                blob.data,
                                bytes + call.arguments[1].offset,
                                static_cast<size_t>(blob.size)
                            ) == 0
                        );
                }
                break;
            case score_save_calls_integer:
            case score_save_calls_real:
            case score_save_calls_text: {
                OA_CHECK(field < saved.field_count);
                if (field >= saved.field_count)
                    break;
                const auto& target = saved.fields[field++];
                if (call.called == score_save_calls_integer) {
                    OA_CHECK(std::strcmp(target.name, integers[integer++]) == 0);
                    OA_CHECK(target.type == sb::BankFieldType::integer);
                    OA_CHECK(static_cast<uint32_t>(target.integer) == call.arguments[2].offset);
                } else if (call.called == score_save_calls_real) {
                    OA_CHECK(std::strcmp(target.name, score_reals[real++]) == 0);
                    OA_CHECK(target.type == sb::BankFieldType::real);
                    const auto bits = std::bit_cast<uint64_t>(target.real);
                    OA_CHECK(static_cast<uint32_t>(bits) == call.arguments[2].offset);
                    OA_CHECK(static_cast<uint32_t>(bits >> 32) == call.arguments[3].offset);
                } else {
                    const auto* text =
                        reinterpret_cast<const char*>(bytes + call.arguments[2].offset);
                    OA_CHECK(
                        std::strcmp(
                            target.name, text == before.players[9].name ? "Name" : "Side"
                        ) == 0
                    );
                    OA_CHECK(target.type == sb::BankFieldType::text);
                    OA_CHECK(target.text && std::strcmp(target.text, text) == 0);
                }
                break;
            }
            case score_save_calls_kind:
                break;
            }
        }
        if (bank.accounts->count == 2)
            OA_CHECK(field == bank.accounts->items[1].field_count);
        sb::bank_destroy(&bank);
    }
}

void check_owner_bounds() {
    oa::test::expect_abort([] {
        ScoreState state{};
        state.game.players[0].status = 2;
        state.game.players[0].player_info = 1;
        state.game.players[0].float_object = 2;
        state.info.side = 16;
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        save_write_player_scores(state.game, bank, state.hooks());
        sb::bank_destroy(&bank);
    });
    oa::test::expect_abort([] {
        KingdomsGame game{};
        game.unit_array_begin = 1;
        game.unit_array_end = 313;
        KingdomsUnit unit{};
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        save_write_units(bank, game, {&unit, 1}, {});
        sb::bank_destroy(&bank);
    });
}

namespace unit_cases {

using namespace oa::kingdoms;
namespace squads = oa::kingdoms::sim::ai::squads;

enum ReadUnitsBuffer : int8_t { read_units_account };

struct ReadUnitsCase {
    const char* name{};
    oa::test::Ref bank{};
    /// Index into read_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadUnitsCalled : uint8_t {
    read_units_calls_open,
    read_units_calls_field,
    read_units_calls_blob,
    read_units_calls_seek,
    read_units_calls_read,
    read_units_calls_resolve
};

inline const auto& read_units_cases = reference_file.cases<ReadUnitsCase, 7>("read_units");
inline const auto& read_units_calls = reference_file.calls<ReadUnitsCalled, 3, 43>("read_units");

enum WriteUnitsBuffer : int8_t {
    write_units_account,
    write_units_game,
    write_units_slots,
    write_units_queue,
    write_units_kind,
    write_units_model,
    write_units_script,
    write_units_motion,
    write_units_player,
    write_units_shortname
};

struct WriteUnitsCase {
    const char* name{};
    oa::test::Ref bank{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint16_t slots_slot{};
    uint32_t slots_flags{};
    int8_t slots_tracks{};
    uint32_t slots_tail{};
    oa::test::Ref slots_carrier{};
    oa::test::Ref slots_credit{};
    oa::test::Ref slots_defn{};
    oa::test::Ref slots_script{};
    oa::test::Ref slots_model{};
    oa::test::Ref slots_seat{};
    int32_t slots_squad{};
    oa::test::Ref slots_orders{};
    oa::test::Ref slots_repeat{};
    oa::test::Ref slots_motion{};
    oa::test::Ref slots_follow_def{};
    oa::test::Ref slots_follow_script{};
    oa::test::Ref slots_follow_seat{};
    oa::test::Ref queue_next{};
    uint8_t model_silhouette{};
    oa::test::Ref match{};
    /// Index into write_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteUnitsCalled : uint8_t {
    write_units_calls_open,
    write_units_calls_named,
    write_units_calls_script,
    write_units_calls_order,
    write_units_calls_motion,
    write_units_calls_mana,
    write_units_calls_value,
    write_units_calls_formation,
    write_units_calls_numbered,
    write_units_calls_write,
    write_units_calls_field
};

using WriteUnitsCall = oa::test::Call<WriteUnitsCalled, 4>;

inline const auto& write_units_cases = reference_file.cases<WriteUnitsCase, 7>("write_units");
inline const auto& write_units_calls =
    reference_file.calls<WriteUnitsCalled, 4, 105>("write_units");

/// Script, order, movement and mana names in call order across the unit saves.
constexpr std::string_view written_names[] = {
    "Script0",
    "uabcdacc",
    "Script0",
    "uabcdm0000",
    "uabcdm0001",
    "uabcdm0002",
    "uabcdmob",
    "uabcdacc",
    "Script0",
    "uabcdacc",
    "Script0",
    "uabcdacc",
    "Script1",
    "u002bacc",
    "Script0",
    "uabcdacc"
};

/// The complete byte sequences supplied to the numbered blob writes, in call order.
constexpr uint8_t written_units[][235] = {
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0x07, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00,
     0x05, 0x00, 0x06, 0x00, 0x07, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0xf5, 0x7f, 0xfc, 0x0f, 0x4e, 0x00, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x2b, 0x00, 0x2b,
     0x00, 0xfe, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x03, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x01, 0x00, 0x00, 0x00, 0x02,
     0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x06,
     0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0xa5, 0x6a, 0x68, 0x05, 0xbf, 0x01, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x03, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x01, 0x00, 0x00, 0x00, 0x02,
     0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x06,
     0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0x15, 0x00, 0x00, 0x00, 0x43, 0x00, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0x05, 0x00, 0x00, 0x00, 0x43, 0x00, 0x00, 0x00},
    {0x41, 0x00, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x2b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x03, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x01, 0x00, 0x00, 0x00, 0x02,
     0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x06,
     0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0x15, 0x00, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00},
};

/// Runs the recorded account, header and blob inputs through the shared bank.
void check_reads() {
    for (const auto& c : read_units_cases) {
        const auto calls = std::span(read_units_calls).subspan(c.first_call, c.call_count);
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        std::vector<uint16_t> expected;
        int32_t blob_id = -1;
        int32_t stored = 0;
        size_t field = 0;
        for (const auto& call : calls) {
            switch (call.called) {
            case read_units_calls_open:
                if (call.result.offset)
                    sb::bank_open_account(&bank, "Units");
                break;
            case read_units_calls_field:
                if (call.result.offset != call.arguments[2].offset)
                    sb::bank_set_int(
                        &bank,
                        field ? "Number of Units" : "Version",
                        static_cast<int32_t>(call.result.offset)
                    );
                ++field;
                break;
            case read_units_calls_blob:
                if (call.result.offset) {
                    blob_id = static_cast<int32_t>(call.arguments[1].offset);
                    sb::bank_open_blob_id(&bank, blob_id);
                    ++stored;
                }
                break;
            case read_units_calls_seek:
                sb::bank_blob_seek(&bank, static_cast<int32_t>(call.arguments[1].offset));
                break;
            case read_units_calls_read: {
                SavedUnit entry{};
                entry.slot[0] = 0xc2;
                entry.slot[1] = 0xab;
                entry.order_count[0] = 0x34;
                entry.order_count[1] = 0x12;
                const auto count = static_cast<uint32_t>(call.result.offset);
                OA_CHECK(sb::bank_blob_write(&bank, &entry, count) == count);
                break;
            }
            case read_units_calls_resolve:
                expected.push_back(static_cast<uint16_t>(call.arguments[0].offset));
                break;
            }
        }

        // A valid record behind the wrong version must never be visited.
        if (field == 1) {
            sb::bank_set_int(&bank, "Number of Units", 1);
            sb::bank_open_blob_id(&bank, 0);
            SavedUnit entry{};
            sb::bank_blob_write(&bank, &entry, sizeof entry);
            sb::bank_open_account(&bank, "Units");
            blob_id = 0;
            stored = 1;
        }

        struct Restores {
            sb::Bank* bank{};
            std::vector<uint16_t> slots{};
        } restores{&bank};

        UnitSaveHooks hooks{};
        hooks.context = &restores;
        hooks.restore = [](void* context, uint16_t slot, sb::Bank& current) -> KingdomsUnit* {
            auto& seen = *static_cast<Restores*>(context);
            OA_CHECK(&current == seen.bank);
            seen.slots.push_back(slot);
            return nullptr;
        };
        save_read_units(bank, hooks);
        OA_CHECK(restores.slots == expected);
        OA_CHECK(bank.accounts->count == 1);
        if (bank.accounts->count == 1) {
            const auto& account = bank.accounts->items[0];
            OA_CHECK(std::string_view(account.name) == "Units");
            // A number without a record is passed over and gets none.
            OA_CHECK(account.blob_count == stored);
            OA_CHECK(
                field == 1
                    ? account.open_blob == -1
                    : (account.open_blob >= 0 ? account.blobs[account.open_blob].id == blob_id
                                              : blob_id == -1)
            );
            for (int32_t i = 0; i < account.blob_count; ++i)
                OA_CHECK(account.blobs[i].position == account.blobs[i].size);
        }
        sb::bank_destroy(&bank);
    }
}

/// A count far above the stored records restores those records and adds none.
void check_forged_count() {
    for (const int32_t count : {4, 1 << 20, INT32_MAX}) {
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        sb::bank_open_account(&bank, "Units");
        sb::bank_set_int(&bank, "Version", 44);
        sb::bank_set_int(&bank, "Number of Units", count);
        for (const int32_t id : {3, 0, -1}) {
            sb::bank_open_blob_id(&bank, id);
            SavedUnit entry{};
            entry.slot[0] = static_cast<uint8_t>(id + 7);
            OA_CHECK(sb::bank_blob_write(&bank, &entry, sizeof entry) == sizeof entry);
        }
        std::vector<uint16_t> slots;
        UnitSaveHooks hooks{};
        hooks.context = &slots;
        hooks.restore = [](void* context, uint16_t slot, sb::Bank&) -> KingdomsUnit* {
            static_cast<std::vector<uint16_t>*>(context)->push_back(slot);
            return nullptr;
        };
        save_read_units(bank, hooks);
        OA_CHECK(slots == std::vector<uint16_t>({7, 10}));
        OA_CHECK(bank.accounts->items[0].blob_count == 3);
        sb::bank_destroy(&bank);
    }
}

/// Maps each recorded buffer to a separate nonzero group of references.
oa_ref32 token(oa::test::Ref ref) {
    if (ref.buffer < 0)
        return 0;
    return static_cast<oa_ref32>((ref.buffer + 1) * 4096 + ref.offset);
}

/// Supplies the two unit definitions, model, units, order links and squad values.
struct UnitFixture {
    std::span<const WriteUnitsCall> calls{};
    sb::Bank bank{};
    std::array<KingdomsUnit, 3> units{};
    std::array<sim::orders::KingdomsOrder, 3> orders{};
    KingdomsUnitDef type{};
    KingdomsUnitDef short_type{};
    KingdomsModelObject model{};
    KingdomsPlayer player{};
    squads::SquadTable table{};
    size_t order_index{};
    size_t writes{};
    std::span<const std::string_view> names{};

    /// Checks the next name before another write can reuse its buffer.
    void check_name(const char* name) {
        OA_CHECK(name && !names.empty());
        if (!name || names.empty())
            return;
        const std::string actual = name;
        OA_CHECK(actual == names.front());
        names = names.subspan(1);
    }

    /// Consumes one call, checking its position relative to the surrounding writes.
    const WriteUnitsCall& next(WriteUnitsCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return write_units_calls[0];
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    /// Checks the currently open blob.
    const sb::BankBlob& current() const {
        const auto& account = bank.accounts->items[bank.accounts->open];
        OA_CHECK(account.open_blob >= 0);
        if (account.open_blob < 0)
            std::abort();
        return account.blobs[account.open_blob];
    }

    /// Verifies the full record and its numbered destination.
    void finish_unit() {
        if (calls.empty() || calls.front().called != write_units_calls_numbered)
            return;
        const auto& numbered = next(write_units_calls_numbered);
        const int32_t i =
            sb::bank_find_blob_id(&bank, static_cast<int32_t>(numbered.arguments[1].offset), false);
        OA_CHECK(i >= 0);
        if (i < 0)
            return;
        const auto& blob = bank.accounts->items[bank.accounts->open].blobs[i];
        const auto& write = next(write_units_calls_write);
        OA_CHECK(blob.size == write.arguments[2].offset);
        OA_CHECK(blob.position == write.result.offset);
        OA_CHECK(writes < std::size(written_units));
        if (blob.size == 235 && writes < std::size(written_units))
            OA_CHECK(std::memcmp(blob.data, written_units[writes], 235) == 0);
        ++writes;
    }
};

/// Opens a script in the same account as the previous unit.
void write_script(void* context, oa_ref32 script, sb::Bank& bank) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(&bank == &f.bank);
    f.finish_unit();
    f.next(write_units_calls_named);
    OA_CHECK(f.current().named);
    f.check_name(f.current().name);
    OA_CHECK(script == token(f.next(write_units_calls_script).arguments[0]));
    f.order_index = 0;
}

/// Writes three orders in the primary and repeat queues without resetting the index.
oa_ref32 write_order(
    void* context, oa_ref32 order, const KingdomsUnit& unit, sb::Bank& bank, const char* name
) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(&bank == &f.bank);
    const auto& call = f.next(write_units_calls_order);
    OA_CHECK(order == token(call.arguments[0]));
    OA_CHECK(&unit == &f.units[1]);
    f.check_name(name);
    const auto index = f.order_index++;
    OA_CHECK(index < f.orders.size());
    if (index >= f.orders.size())
        return 0;
    return f.orders[index].next;
}

/// Resolves a motion to its owner's storage.
void write_mobility(void* context, sb::Bank& bank, const KingdomsUnit& unit) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(&bank == &f.bank);
    OA_CHECK(unit.motion == token(f.next(write_units_calls_motion).arguments[0]));
    sim::movement::Motion motion{};
    save_write_unit_mobility(bank, unit, motion);
    OA_CHECK(f.current().named);
    f.check_name(f.current().name);
}

/// Finds the type after mana has been written.
const KingdomsUnitDef& definition(void* context, oa_ref32 ref) {
    auto& f = *static_cast<UnitFixture*>(context);
    const auto& call = f.next(write_units_calls_mana);
    const auto index = static_cast<size_t>(call.arguments[1].offset / 312);
    OA_CHECK(index < f.units.size() && f.units[index].def == ref);
    OA_CHECK(f.current().named);
    f.check_name(f.current().name);
    OA_CHECK(f.current().size == 4);
    return index == 1 ? f.type : f.short_type;
}

/// Follows a nonzero reference to a live or vacant slot.
const KingdomsUnit& linked_unit(void* context, oa_ref32 ref, SavedLink) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(ref == token({write_units_slots, 0}) || ref == token({write_units_slots, 624}));
    return f.units[ref == token({write_units_slots, 0}) ? 0 : 2];
}

/// Checks the eight ordered lookups against the owning seat's squad.
int32_t squad_value(void* context, oa_ref32 seat, int32_t squad, int32_t slot) {
    auto& f = *static_cast<UnitFixture*>(context);
    const auto& call = f.next(write_units_calls_value);
    OA_CHECK(seat == token(call.arguments[0]));
    OA_CHECK(squad == call.arguments[1].offset);
    OA_CHECK(slot == call.arguments[2].offset);
    const int32_t value = squads::sim_squad_dword(&f.player, squad, slot, f.table);
    OA_CHECK(value == call.result.offset);
    return value;
}

/// Reads the squad formation after the eight values.
int32_t formation(void* context, oa_ref32 seat, int32_t squad) {
    auto& f = *static_cast<UnitFixture*>(context);
    const auto& call = f.next(write_units_calls_formation);
    OA_CHECK(seat == token(call.arguments[0]));
    OA_CHECK(squad == call.arguments[1].offset);
    const int32_t value = squads::sim_squad_field(&f.player, squad, f.table);
    OA_CHECK(value == call.result.offset);
    return value;
}

/// Returns the selected model's silhouette state.
const KingdomsModelObject& model(void* context, oa_ref32 ref) {
    OA_CHECK(ref == token({write_units_model, 0}));
    return static_cast<UnitFixture*>(context)->model;
}

/// Reads the slot word kept by the unit owner.
uint32_t reload_state(void* context, const KingdomsWeaponSlot& slot) {
    auto& f = *static_cast<UnitFixture*>(context);
    constexpr uint32_t values[] = {0x50403020, 0x91827364, 0x22334405};
    for (size_t i = 0; i < std::size(values); ++i) {
        if (&slot == &f.units[1].weapons[i])
            return values[i];
        if (&slot == &f.units[2].weapons[i])
            return 0;
    }
    OA_CHECK(false);
    return 0;
}

/// Prepares all fields of an occupied slot and its two possible links.
void set_units(UnitFixture& f, const WriteUnitsCase& c) {
    std::memcpy(f.type.unitname, "Bison", 6);
    std::memcpy(f.short_type.unitname, "A", 2);
    f.orders[0].next = token(c.queue_next);
    f.model.silhouette = c.model_silhouette;
    f.units[0].slot_index = 66;
    auto& follow = f.units[2];
    follow.flags = 0x01000000;
    follow.slot_index = 43;
    follow.def = token(c.slots_follow_def);
    follow.script = token(c.slots_follow_script);
    follow.seat = token(c.slots_follow_seat);
    auto& u = f.units[1];
    u.slot_index = c.slots_slot;
    u.flags = c.slots_flags;
    u.track_count = c.slots_tracks;
    u.flag_tail = c.slots_tail;
    u.carrier = token(c.slots_carrier);
    u.credit_unit = token(c.slots_credit);
    u.def = token(c.slots_defn);
    u.script = token(c.slots_script);
    u.script_machine = token(c.slots_model);
    u.seat = token(c.slots_seat);
    u.squad_index = static_cast<uint32_t>(c.slots_squad);
    u.node_list = token(c.slots_orders);
    u.flagged_node_list = token(c.slots_repeat);
    u.motion = token(c.slots_motion);
    u.weapons[0] = {0, {}, 0x2211, 0x4433, 0x6655, 0xff};
    u.weapons[1] = {0, {}, 0x12, 0x34, 0x56, 0xf9};
    u.weapons[2] = {0, {}, 0x77, 0x88, 0x99, 0xfa};
    u.pos_x = static_cast<int32_t>(0xf0e0d0c0u);
    u.pos_y = static_cast<int32_t>(0xd1c1b1a1u);
    u.pos_z = 0x632903ef;
    u.cell[0] = -87;
    u.cell[1] = -41;
    u.footprint_x = 170;
    u.footprint_z = 187;
    u.bank = 0xcc;
    u.heading = 0xdd;
    u.pitch = 0xee;
    u.callback_cleared = 0x40302010;
    u.dirty_bits = 0x80706050;
    u.trigger_bits = 0xc0b0a090;
    u.attack_scale = 1.25f;
    u.armor_scale = 7.5f;
    u.experience = static_cast<int32_t>(0xefbeaddeu);
    u.level_override = 3.5f;
    u.credit_seat = 5;
    u.seat_byte = 4;
    u.kill_count = 0x5678;
    u.build_remaining = 2.5f;
    u.health = 0x7fea;
    u.credit_state = 0x74;
    u.place_mark_a = 0x26;
    u.place_mark_b = 0x24;
    u.attach_piece = -2;
    u.attach_extra = 0x18;
    u.activity = 0x82;
    u.activity_gate = -1;
    u.step_code = 0x40;
    for (uint16_t i = 0; i < 7; ++i)
        u.track_unit[i] = static_cast<uint16_t>(i + 1);
    u.saved_cell_x = 0xff7a;
    u.saved_cell_z = 0x19a;
    u.stage = 0x12;
    u.speed_limit = static_cast<int32_t>(0x9a785634u);
    u.script_bits = 0xf5;
    f.player.squads = 1;
    f.table[3].formation = u.motion ? 3 : 2;
    for (int32_t i = 0; i < 8; ++i)
        f.table[3].values[i] = i + 1;
}

/// Checks the complete blob writes and the calls surrounding each one.
void check_writes() {
    std::span<const std::string_view> names = written_names;
    size_t writes = 0;
    for (const auto& c : write_units_cases) {
        UnitFixture f{};
        f.writes = writes;
        f.names = names;
        f.calls = std::span(write_units_calls).subspan(c.first_call, c.call_count);
        set_units(f, c);
        KingdomsGame game{};
        game.unit_array_begin = token(c.game_begin);
        game.unit_array_end = token(c.game_end);
        OA_CHECK(sb::bank_reset(&f.bank));
        sb::bank_open_account(&f.bank, "Units");
        sb::bank_open_account(&f.bank, "Other");
        f.next(write_units_calls_open);
        const UnitSaveHooks hooks{
            &f,
            nullptr,
            write_script,
            write_order,
            write_mobility,
            definition,
            linked_unit,
            squad_value,
            formation,
            model,
            reload_state
        };
        const auto start = static_cast<size_t>(c.game_begin.offset / 312);
        save_write_units(f.bank, game, std::span(f.units).subspan(start), hooks);
        OA_CHECK(f.bank.accounts->open == 0);
        f.finish_unit();
        const auto& account = f.bank.accounts->items[0];
        if (f.calls.empty()) {
            OA_CHECK(account.field_count == 0);
            OA_CHECK(account.blob_count == 0);
        } else {
            OA_CHECK(account.field_count == 2);
            for (const char* field : {"Number of Units", "Version"}) {
                const auto& call = f.next(write_units_calls_field);
                OA_CHECK(sb::bank_get_int(&f.bank, field, -1) == call.arguments[2].offset);
            }
            if (account.field_count == 2) {
                OA_CHECK(std::string_view(account.fields[0].name) == "Number of Units");
                OA_CHECK(std::string_view(account.fields[1].name) == "Version");
            }
        }
        OA_CHECK(f.calls.empty());
        writes = f.writes;
        names = f.names;
        sb::bank_destroy(&f.bank);
    }
    OA_CHECK(writes == std::size(written_units));
    OA_CHECK(names.empty());
}

} // namespace unit_cases

/// Each number of the player accounts is tested alone, at both ends of its range and outside.
void check_saved_players_fit() {
    struct Case {
        const char* account{};
        const char* field{};
        int32_t value{};
        bool fits{};
    };

    constexpr Case cases[] = {
        {"Players", "Human Player", 0, true},
        {"Players", "Human Player", 9, true},
        {"Players", "Human Player", 10, false},
        {"Players", "Human Player", -1, false},
        {"Players", "Human Player", 259, false},
        {"Player0", "Logo", 9, true},
        {"Player0", "Logo", 10, false},
        {"Player9", "Logo", -1, false},
        {"Player9", "Logo", 256, false},
        {"Player0", "Team", 4, true},
        {"Player0", "Team", 5, false},
        {"Player9", "Team", -1, false},
        {"Player9", "Team", 256, false},
    };
    for (const auto& entry : cases) {
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        OA_CHECK(!saved_players_fit(bank));
        sb::bank_open_account(&bank, "Players");
        OA_CHECK(!saved_players_fit(bank));
        sb::bank_set_int(&bank, "Human Player", 2);
        OA_CHECK(saved_players_fit(bank));
        sb::bank_open_account(&bank, entry.account);
        sb::bank_set_int(&bank, entry.field, entry.value);
        const int32_t accounts = bank.accounts->count;
        const bool fits = saved_players_fit(bank);
        if (fits != entry.fits)
            std::printf("%s %s %d: %d\n", entry.account, entry.field, entry.value, fits);
        OA_CHECK(fits == entry.fits);
        OA_CHECK(bank.accounts->count == accounts);
        sb::bank_destroy(&bank);
    }
}

} // namespace

int main() {
    check_open_game();
    check_image_rows();
    check_unit_blobs();
    test_score_load();
    test_score_save();
    test_mana_recipients();
    test_returned_alliances();
    check_owner_bounds();
    unit_cases::check_reads();
    unit_cases::check_forged_count();
    unit_cases::check_writes();
    check_saved_players_fit();
    return oa::test::check_exit_status();
}
