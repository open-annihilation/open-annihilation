// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Machine group allocation and repeated machine numbers in the battle room.
#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

namespace {
namespace lobby = oa::kingdoms::netgame::lobby;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/lobby/tests/cases/groups_test.txt"
};

enum FreeGroupBuffer : int8_t { free_group_game };

struct FreeGroupCase {
    const char* name{};
    uint32_t game_shared{};
    uint32_t game_used0{};
    uint32_t game_group0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_used1{};
    uint32_t game_group1{};
    uint8_t game_status1{};
    uint8_t game_index1{};
    uint32_t game_used2{};
    uint32_t game_group2{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint32_t game_used3{};
    uint32_t game_group3{};
    uint8_t game_status3{};
    uint8_t game_index3{};
    uint32_t game_used4{};
    uint32_t game_group4{};
    uint8_t game_status4{};
    uint8_t game_index4{};
    uint32_t game_used5{};
    uint32_t game_group5{};
    uint8_t game_status5{};
    uint8_t game_index5{};
    uint32_t game_used6{};
    uint32_t game_group6{};
    uint8_t game_status6{};
    uint8_t game_index6{};
    uint32_t game_used7{};
    uint32_t game_group7{};
    uint8_t game_status7{};
    uint8_t game_index7{};
    uint32_t game_used8{};
    uint32_t game_group8{};
    uint8_t game_status8{};
    uint8_t game_index8{};
    uint32_t game_used9{};
    uint32_t game_group9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& free_group_cases = reference_file.cases<FreeGroupCase, 13>("free_group");

enum SharedGroupsBuffer : int8_t { shared_groups_game };

struct SharedGroupsCase {
    const char* name{};
    uint32_t game_shared{};
    uint32_t game_used0{};
    uint32_t game_group0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_used1{};
    uint32_t game_group1{};
    uint8_t game_status1{};
    uint8_t game_index1{};
    uint32_t game_used2{};
    uint32_t game_group2{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint32_t game_used3{};
    uint32_t game_group3{};
    uint8_t game_status3{};
    uint8_t game_index3{};
    uint32_t game_used4{};
    uint32_t game_group4{};
    uint8_t game_status4{};
    uint8_t game_index4{};
    uint32_t game_used5{};
    uint32_t game_group5{};
    uint8_t game_status5{};
    uint8_t game_index5{};
    uint32_t game_used6{};
    uint32_t game_group6{};
    uint8_t game_status6{};
    uint8_t game_index6{};
    uint32_t game_used7{};
    uint32_t game_group7{};
    uint8_t game_status7{};
    uint8_t game_index7{};
    uint32_t game_used8{};
    uint32_t game_group8{};
    uint8_t game_status8{};
    uint8_t game_index8{};
    uint32_t game_used9{};
    uint32_t game_group9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    oa::test::Ref match{};
    /// Index into shared_groups_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& shared_groups_cases =
    reference_file.cases<SharedGroupsCase, 13>("shared_groups");
inline const auto& shared_groups_changes = reference_file.changes<52>("shared_groups");

template <class Case>
auto room(const Case& row) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->shared_machines = row.game_shared;
    const auto set = [&](int i, uint32_t used, uint32_t group, uint8_t status, uint8_t index) {
        auto& p = game->players[i];
        p.occupied = used;
        p.group = group;
        p.status = status;
        p.index = index;
    };
    set(0, row.game_used0, row.game_group0, row.game_status0, row.game_index0);
    set(1, row.game_used1, row.game_group1, row.game_status1, row.game_index1);
    set(2, row.game_used2, row.game_group2, row.game_status2, row.game_index2);
    set(3, row.game_used3, row.game_group3, row.game_status3, row.game_index3);
    set(4, row.game_used4, row.game_group4, row.game_status4, row.game_index4);
    set(5, row.game_used5, row.game_group5, row.game_status5, row.game_index5);
    set(6, row.game_used6, row.game_group6, row.game_status6, row.game_index6);
    set(7, row.game_used7, row.game_group7, row.game_status7, row.game_index7);
    set(8, row.game_used8, row.game_group8, row.game_status8, row.game_index8);
    set(9, row.game_used9, row.game_group9, row.game_status9, row.game_index9);
    return game;
}
} // namespace

int main() {
    for (const auto& row : free_group_cases) {
        const auto game = room(row);
        OA_CHECK(lobby::net_free_machine_group(*game) == row.result);
    }
    for (const auto& row : shared_groups_cases) {
        auto game = room(row);
        auto expected = room(row);
        auto bytes = std::as_writable_bytes(std::span(expected.get(), 1));
        for (const auto& change :
             std::span(shared_groups_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == shared_groups_game);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
        lobby::net_note_shared_machines(*game);
        OA_CHECK(std::memcmp(expected.get(), game.get(), sizeof *game) == 0);
    }
    return oa::test::check_exit_status();
}
