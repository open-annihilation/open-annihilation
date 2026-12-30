// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat names, roster reset and the ten saved controller accounts.
#include "oa/kingdoms/netgame/lobby.hpp"

#include "oa/kingdoms/core/net.h"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::lobby;
namespace bank = oa::data::save_bank;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/lobby/tests/cases/roster_test.txt"
};

enum ControllersBuffer : int8_t {
    controllers_game,
    controllers_info,
    controllers_mode,
    controllers_settings,
    controllers_side,
    controllers_label
};

struct ControllersCase {
    const char* name{};
    oa::test::Ref bank{};
    oa::test::Ref game_mission{};
    uint32_t mode_value{};
    uint8_t settings_slot{};
    int32_t settings_controller{};
    uint8_t settings_has_name{};
    uint8_t settings_has_side{};
    uint8_t side_text[16]{};
    uint8_t label_text[20]{};
    oa::test::Ref match_state{};
    oa::test::Ref copy_slot{};
    /// Index into controllers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into controllers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ControllersCalled : uint8_t {
    controllers_calls_open_account,
    controllers_calls_controller,
    controllers_calls_kind,
    controllers_calls_read_text,
    controllers_calls_copy
};

inline const auto& controllers_cases = reference_file.cases<ControllersCase, 6>("controllers");
inline const auto& controllers_changes = reference_file.changes<140>("controllers");
inline const auto& controllers_calls =
    reference_file.calls<ControllersCalled, 3, 108>("controllers");

enum NamedBuffer : int8_t { named_game, named_info, named_mode, named_source };

struct NamedCase {
    const char* name{};
    uint8_t slot{};
    int8_t controller{};
    int8_t side{};
    oa::test::Ref given{};
    uint32_t game_script{};
    oa::test::Ref game_mission{};
    uint32_t mode_value{};
    uint8_t source_text[48]{};
    oa::test::Ref match_state{};
    oa::test::Ref copy_slot{};
    oa::test::Ref profile{};
    /// Index into named_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NamedCalled : uint8_t {
    named_calls_status,
    named_calls_kind,
    named_calls_lookup,
    named_calls_copy
};

inline const auto& named_cases = reference_file.cases<NamedCase, 19>("named");
inline const auto& named_changes = reference_file.changes<720>("named");
inline const auto& named_calls = reference_file.calls<NamedCalled, 3, 71>("named");

enum RosterBuffer : int8_t { roster_game, roster_info, roster_options };

struct RosterCase {
    const char* name{};
    uint8_t options_keep{};
    oa::test::Ref match_state{};
    oa::test::Ref settings{};
    /// Index into roster_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roster_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RosterCalled : uint8_t { roster_calls_status, roster_calls_clear_chat };

inline const auto& roster_cases = reference_file.cases<RosterCase, 2>("roster");
inline const auto& roster_changes = reference_file.changes<560>("roster");
inline const auto& roster_calls = reference_file.calls<RosterCalled, 2, 45>("roster");

enum BattleCensusBuffer : int8_t {
    battle_census_game,
    battle_census_local_seat,
    battle_census_computer_seat
};

struct BattleCensusCase {
    const char* name{};
    uint32_t game_first_taken{};
    uint8_t game_first_status{};
    uint8_t game_first_index{};
    uint32_t game_second_taken{};
    uint8_t game_second_status{};
    uint8_t game_second_index{};
    uint32_t game_last_taken{};
    uint8_t game_last_status{};
    uint8_t game_last_index{};
    uint32_t game_spare_taken{};
    uint8_t game_spare_status{};
    uint8_t game_spare_index{};
    uint16_t game_count{};
    uint8_t local_seat_hi{};
    uint8_t computer_seat_hi{};
    oa::test::Ref match_state{};
    int32_t result{};
    /// Index into battle_census_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& battle_census_cases =
    reference_file.cases<BattleCensusCase, 14>("battle_census");
inline const auto& battle_census_changes = reference_file.changes<26>("battle_census");

struct State {
    KingdomsGame game{};
    KingdomsPlayerInfo info[11]{};

    State() {
        for (unsigned i = 0; i < 11; ++i)
            game.players[i].player_info = 11 - i;
        game.mission = 73;
    }
};

/// Applies only the recorded differences, then checks even the unchanged bytes.
template <class Case, class Change, size_t N>
void check_state(
    const State& actual, State& expected, const Case& item, const Change (&changes)[N]
) {
    for (const auto& change : std::span(changes).subspan(item.first_change, item.change_count)) {
        auto bytes = change.buffer == item.match_state.buffer
                         ? std::as_writable_bytes(std::span(&expected.game, 1))
                         : std::as_writable_bytes(std::span(expected.info));
        OA_CHECK(change.buffer == 0 || change.buffer == 1);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = std::byte{change.value};
    }
    OA_CHECK(std::memcmp(&actual.game, &expected.game, sizeof actual.game) == 0);
    OA_CHECK(std::memcmp(actual.info, expected.info, sizeof actual.info) == 0);
}

enum class Action { status, kind, lookup, chat };

struct Event {
    Action action{};
    int64_t object{};
    uint32_t value{};
    std::string text{};
};

struct Fixture {
    State state{};
    std::vector<Event> calls;
    uint32_t mode{};
    std::string local_text;
    bank::Bank saved{};

    ~Fixture() { bank::bank_destroy(&saved); }

    static KingdomsPlayerInfo* resolve(void* context, oa_ref32 ref) {
        OA_CHECK(ref >= 1 && ref <= 11);
        if (ref < 1 || ref > 11)
            return nullptr;
        return &static_cast<Fixture*>(context)->state.info[11 - ref];
    }

    static void set_status(void* context, KingdomsPlayer& seat, int32_t controller) {
        auto& f = *static_cast<Fixture*>(context);
        const auto slot = static_cast<size_t>(&seat - f.state.game.players);
        const auto position = offsetof(KingdomsGame, players) + slot * sizeof seat;
        std::string account;
        if (auto* accounts = f.saved.accounts) {
            OA_CHECK(accounts->open >= 0 && accounts->open < accounts->count);
            if (accounts->open >= 0 && accounts->open < accounts->count)
                account = accounts->items[accounts->open].name;
        }
        f.calls.push_back(
            {Action::status,
             static_cast<int64_t>(position),
             static_cast<uint32_t>(controller),
             account}
        );
        seat.status = static_cast<uint8_t>(controller);
        if (controller != 3) {
            auto* info = resolve(context, seat.player_info);
            if (info) {
                KingdomsNetPlayerSetup setup{};
                std::memcpy(&setup, info, sizeof setup);
                setup.role = seat.status;
                std::memcpy(info, &setup, sizeof setup);
            }
        }
    }

    static uint32_t kind(void* context, oa_ref32 mission) {
        auto& f = *static_cast<Fixture*>(context);
        OA_CHECK(mission == 73);
        f.calls.push_back({Action::kind, 0, f.mode});
        return f.mode;
    }

    static const char* lookup(void* context, const char* key) {
        auto& f = *static_cast<Fixture*>(context);
        int64_t position = 0;
        for (size_t i = 0; i < 16; ++i) {
            if (key == f.state.game.sides[i].name)
                position =
                    static_cast<int64_t>(offsetof(KingdomsGame, sides) + i * sizeof(KingdomsSide));
        }
        f.calls.push_back({Action::lookup, position, 0, key});
        return f.local_text.c_str();
    }

    static void clear_chat(void* context, KingdomsGame& game) {
        auto& f = *static_cast<Fixture*>(context);
        f.calls.push_back({Action::chat});
        game.ring_write = 0;
        game.ring_read = 0;
    }

    RosterHooks hooks() { return {this, resolve, set_status, kind, lookup, clear_chat}; }
};

void check_battle_census() {
    for (const auto& c : battle_census_cases) {
        Fixture f;
        auto& game = f.state.game;
        game.player_count = c.game_count;
        auto place =
            [&](size_t slot, uint32_t occupied, uint8_t status, uint8_t index, oa_ref32 reference) {
                auto& seat = game.players[slot];
                seat.occupied = occupied;
                seat.status = status;
                seat.index = index;
                seat.player_info = reference;
            };
        const auto local = game.players[0].player_info;
        const auto computer = game.players[1].player_info;
        place(0, c.game_first_taken, c.game_first_status, c.game_first_index, local);
        place(1, c.game_second_taken, c.game_second_status, c.game_second_index, computer);
        place(
            OA_KINGDOMS_PLAYER_COUNT - 1,
            c.game_last_taken,
            c.game_last_status,
            c.game_last_index,
            computer
        );
        place(
            OA_KINGDOMS_PLAYER_COUNT,
            c.game_spare_taken,
            c.game_spare_status,
            c.game_spare_index,
            computer
        );
        f.state.info[0].flags_hi = c.local_seat_hi;
        f.state.info[1].flags_hi = c.computer_seat_hi;
        State expected = f.state;
        OA_CHECK(net_count_battle_players(game, f.hooks()) == c.result);
        check_state(f.state, expected, c, battle_census_changes);
    }
}

void check_named_seats() {
    for (const auto& item : named_cases) {
        Fixture f;
        auto& game = f.state.game;
        auto& seat = game.players[item.slot];
        if (item.slot >= 9) {
            const auto ref = seat.player_info;
            std::memset(&seat, 0xa5, sizeof seat);
            seat.player_info = ref;
        } else {
            std::memset(seat.name, 0xa5, sizeof seat.name);
        }
        std::memset(f.state.info, 0xa5, sizeof f.state.info);
        auto& info = f.state.info[item.slot];
        info.side = 5;
        info.session_flags = 0xff;
        game.mission_script = item.game_script;
        std::memcpy(game.sides[item.side < 0 ? 5 : item.side].name, "Faction", 8);
        f.mode = item.mode_value;
        const char* source = reinterpret_cast<const char*>(item.source_text);
        f.local_text = source;
        State expected = f.state;
        net_init_named_seat(
            game,
            item.slot,
            item.controller,
            item.side,
            item.given.buffer == named_source ? source : nullptr,
            item.profile.buffer == named_source ? source : nullptr,
            f.hooks()
        );
        check_state(f.state, expected, item, named_changes);
        size_t next = 0;
        for (const auto& call : std::span(named_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == named_calls_copy) {
                OA_CHECK(
                    call.arguments[0].offset ==
                    static_cast<int64_t>(
                        offsetof(KingdomsGame, players) + item.slot * sizeof seat +
                        offsetof(KingdomsPlayer, name)
                    )
                );
                OA_CHECK(call.arguments[1].buffer == named_source);
                OA_CHECK(call.arguments[2].offset == 16);
                continue;
            }
            OA_CHECK(next < f.calls.size());
            if (next >= f.calls.size())
                break;
            const Event& event = f.calls[next++];
            if (call.called == named_calls_kind) {
                OA_CHECK(event.action == Action::kind && event.value == call.result.offset);
            } else if (call.called == named_calls_status) {
                OA_CHECK(
                    event.action == Action::status && event.object == call.arguments[0].offset
                );
                OA_CHECK(event.value == call.arguments[1].offset);
            } else {
                OA_CHECK(
                    event.action == Action::lookup && event.object == call.arguments[0].offset
                );
                OA_CHECK(
                    event.text == (call.arguments[0].buffer == named_game ? "Faction" : "Player")
                );
            }
        }
        OA_CHECK(next == f.calls.size());
    }
}

void check_reset() {
    for (const auto& item : roster_cases) {
        Fixture f;
        auto& game = f.state.game;
        game.ring_write = game.ring_read = 0x5555;
        game.local_seat = game.periodic_seat = 0x55;
        RosterAssignments assignments{};
        assignments.before_seats[55] = assignments.after_seats[0] = 0x55;
        std::memset(assignments.seats, 0x55, sizeof assignments.seats);
        std::memcpy(game.block_after_input_block, &assignments, sizeof assignments);
        for (auto& seat : game.players) {
            seat.occupied = 0x55;
            seat.float_object = 0x55000000;
        }
        for (auto& info : f.state.info) {
            std::memset(&info, 0x55, 1);
            info.flags_hi = 0x55;
        }
        State expected = f.state;
        net_reset_player_roster(game, item.options_keep, f.hooks());
        check_state(f.state, expected, item, roster_changes);
        OA_CHECK(f.calls.size() == item.call_count);
        for (size_t i = 0; i < item.call_count && i < f.calls.size(); ++i) {
            const auto& call = roster_calls[item.first_call + i];
            const auto& event = f.calls[i];
            if (call.called == roster_calls_status) {
                OA_CHECK(event.action == Action::status);
                OA_CHECK(
                    event.object == call.arguments[0].offset &&
                    event.value == call.arguments[1].offset
                );
            } else {
                OA_CHECK(event.action == Action::chat);
            }
        }
    }
}

void check_controllers() {
    for (const auto& item : controllers_cases) {
        Fixture f;
        f.mode = item.mode_value;
        auto& game = f.state.game;
        for (auto& seat : game.players)
            seat.status = 0x77;
        auto& computer = game.players[item.settings_slot];
        std::memset(computer.name, 0x55, sizeof computer.name);
        std::memset(f.state.info, 0x55, sizeof f.state.info);
        OA_CHECK(bank::bank_reset(&f.saved));
        const auto calls = std::span(controllers_calls).subspan(item.first_call, item.call_count);
        int account = -1;
        for (const auto& call : calls) {
            if (call.called == controllers_calls_open_account) {
                ++account;
                if (call.result.offset) {
                    const auto key = "Player" + std::to_string(account);
                    OA_CHECK(!bank::bank_open_account(&f.saved, key.c_str()));
                }
            } else if (call.called == controllers_calls_controller) {
                if (call.result.offset != 0)
                    OA_CHECK(
                        bank::bank_set_int(
                            &f.saved, "Controller", static_cast<int32_t>(call.result.offset)
                        )
                    );
                if (account == item.settings_slot) {
                    if (item.settings_has_name)
                        OA_CHECK(
                            bank::bank_set_text(
                                &f.saved, "Name", reinterpret_cast<const char*>(item.label_text)
                            )
                        );
                    if (item.settings_has_side)
                        OA_CHECK(
                            bank::bank_set_text(
                                &f.saved, "Side", reinterpret_cast<const char*>(item.side_text)
                            )
                        );
                }
            }
        }
        State expected = f.state;
        net_load_seat_controllers(game, f.saved, f.hooks());
        check_state(f.state, expected, item, controllers_changes);
        OA_CHECK(f.saved.accounts->count == 10);
        size_t next = 0;
        account = -1;
        for (const auto& call : calls) {
            if (call.called == controllers_calls_copy || call.called == controllers_calls_read_text)
                continue;
            if (call.called == controllers_calls_open_account) {
                ++account;
                if (call.result.offset)
                    continue;
            }
            OA_CHECK(next < f.calls.size());
            if (next >= f.calls.size())
                break;
            const auto& event = f.calls[next++];
            if (call.called == controllers_calls_kind) {
                OA_CHECK(event.action == Action::kind && event.value == call.result.offset);
            } else {
                OA_CHECK(event.action == Action::status && event.value == call.result.offset);
                OA_CHECK(event.text == "Player" + std::to_string(account));
            }
        }
        OA_CHECK(next == f.calls.size());
    }
}

void check_invalid_inputs() {
    constexpr const char* diagnostics[] = {
        "set_status",
        "info_for",
        "sim_mission_first_dword",
        "lookup_sorted_string",
        "clear_chat",
        "info_for",
        "seat index",
        "side name"
    };
    for (size_t failure = 0; failure < std::size(diagnostics); ++failure) {
        oa::test::expect_not_implemented(diagnostics[failure], [&] {
            Fixture f;
            f.mode = 1;
            auto hooks = f.hooks();
            switch (failure) {
            case 0:
                hooks.set_status = nullptr;
                break;
            case 1:
                hooks.info_for = nullptr;
                break;
            case 2:
                hooks.mission_kind = nullptr;
                break;
            case 3:
                hooks.lookup = nullptr;
                break;
            case 4:
                hooks.clear_chat = nullptr;
                net_reset_player_roster(f.state.game, 0, hooks);
                break;
            case 5:
                hooks.info_for = [](void*, oa_ref32) -> KingdomsPlayerInfo* { return nullptr; };
                break;
            }
            net_init_named_seat(
                f.state.game,
                failure == 6 ? 11 : 0,
                2,
                failure == 7 ? 16 : 0,
                nullptr,
                nullptr,
                hooks
            );
        });
    }
}

} // namespace

int main() {
    check_battle_census();
    check_named_seats();
    check_reset();
    check_controllers();
    check_invalid_inputs();
    return oa::test::check_exit_status();
}
