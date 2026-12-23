// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_trace.hpp"

#include "oa/base/bytes.hpp"
#include "oa/sim/trace/stream.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <sstream>
#include <vector>

namespace {
using namespace oa::kingdoms;

void check_empty_pool() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 1;
    game->unit_defs = 1;
    std::array<KingdomsUnit, 127> units{};
    units.front().seat_byte = 0xff;
    for (uint16_t i = 1; i < units.size(); ++i) {
        units[i].slot_index = i;
        units[i].seat = 1;
        units[i].squad_index = UINT32_MAX;
    }
    sim::combat::ShotPool shots{};
    // Abnar's Terrace before the first occupied slot, including the spare.
    auto check_prefix = [&](size_t count, uint32_t expected) {
        const app::TickSample sample{*game, std::span(units).first(count), {}, shots};
        std::ostringstream bytes, report;
        OA_CHECK(app::write_match_tick(sample, 7, true, &bytes, report));
        const auto data = bytes.str();
        constexpr size_t unit_fold = 7 * sizeof(uint32_t);
        OA_CHECK(data.size() == 160);
        if (data.size() == 160) {
            const auto* raw = reinterpret_cast<const uint8_t*>(data.data());
            OA_CHECK(oa::base::bytes::load_le32(raw + unit_fold) == expected);
        }
    };
    check_prefix(1, 0x394aaf62);
    check_prefix(2, 0x0c8bb1ad);
    check_prefix(units.size(), 0xfb95c2be);
    OA_CHECK(units.front().def == 0 && units.back().def == 0);
}

void check_stream() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 100;
    game->unit_array_begin = 1;
    std::vector<KingdomsUnit> units(1501);
    auto& unit = units[1];
    unit.slot_index = 1;
    unit.type_index = 14;
    unit.heap_block = 92;
    unit.motion = 173;
    for (auto& slot : unit.weapons)
        slot.weapon = 7;
    unit.node_list = 17;
    unit.flagged_node_list = 29;
    unit.pos_x = 38797312;
    unit.sight.selected_seat = 2;
    unit.held_altitude = -52;
    // Carry links name slots 4, 5 and 6 of the unit array.
    unit.carrier = 1 + 4 * sizeof(KingdomsUnit);
    unit.chain = 1 + 5 * sizeof(KingdomsUnit);
    unit.chain_next = 1 + 6 * sizeof(KingdomsUnit);
    unit.def = 14;
    unit.seat = 1;
    unit.script = 81;
    unit.script_machine = 33;
    unit.callback_list = 45;
    unit.credit_unit = 7;
    units.back().slot_index = 1500;

    auto& player = game->players[0];
    player.occupied = 1;
    player.clock_delta = -28;
    player.clock_sample = 139;
    std::memset(player.block_after_clock_sample, 42, sizeof(player.block_after_clock_sample));
    player.player_info = 6;
    player.units_begin = 1;
    player.units_end = 150;
    player.squad_group = 39;
    player.squads = 40;
    player.los_bytes = 3;
    player.float_object = 2;
    game->players[10].occupied = 1;
    std::array<KingdomsPlayerPool, 2> pools{};
    pools[1].level = 3;
    pools[1].cap = 10;
    std::memset(pools[1].samples, 7, sizeof(pools[1].samples));

    sim::combat::ShotPool shots{};
    shots.count = 2;
    auto& shot = shots.shots[0];
    shot.weapon = 76;
    KingdomsFeatureCursor cursor{};
    cursor.sequence = 128;
    std::memcpy(shot.weapon_art_state, &cursor, sizeof(cursor));
    std::memcpy(shot.weapon_shadow_state, &cursor, sizeof(cursor));
    shot.palette = 73;
    shot.target = 8;
    shot.owner = 2;
    shot.hit_unit = 9;
    shot.slide_link = 91;
    shot.model = 0xfedcba98u;
    shot.effect = 88;
    shot.object_a = 32;
    shot.object_b = 43;
    shot.object_c = 94;
    shot.wander_seed = 23;
    shots.shots[1].flags = 2;
    shots.shots[2].weapon = 11;

    const app::TickSample sample{*game, units, pools, shots, 19, 31};
    std::ostringstream bytes, report;
    OA_CHECK(app::write_match_tick(sample, 7, true, &bytes, report));
    // Header, tick, then total, units, projectiles, players and runtime random.
    constexpr uint32_t words[] = {
        0x3154414f, 1,          24, 7, 1,  100, 1, 0x1f0b508c, 0xe019036a, 19, 16, 100,
        0,          0xf060665d, 0,  4, 16, 100, 1, 0x1f0b508c, 0,          1,  16, 100,
        4,          0x31ec31fc, 0,  1, 16, 100, 5, 0xe019036a, 0,          2,  16, 100,
        6,          31,         0,  1
    };
    const auto data = bytes.str();
    OA_CHECK(data.size() == 160);
    if (data.size() == sizeof(words)) {
        const auto* raw = reinterpret_cast<const uint8_t*>(data.data());
        for (const auto word : words) {
            OA_CHECK(oa::base::bytes::load_le32(raw) == word);
            raw += sizeof(word);
        }
    }
    OA_CHECK(unit.def == 14 && player.clock_delta == -28 && shot.model == 0xfedcba98u);
    game->sim_tick = 101;
    OA_CHECK(app::write_match_tick(sample, 7, false, &bytes, report));
    OA_CHECK(bytes.str().size() == 304);
    OA_CHECK(report.str() == "Tick 100: state f060665d, units 1, players 2, projectiles 1\n");
    bytes.setstate(std::ios::badbit);
    OA_CHECK(!app::write_match_tick(sample, 7, false, &bytes, report));
    game->sim_tick = 200;
    OA_CHECK(app::write_match_tick(sample, 7, false, nullptr, report));
    OA_CHECK(report.str().find("Tick 200: state f060665d") != std::string::npos);
    player.float_object = 3;
    OA_CHECK(!app::write_match_tick(sample, 7, false, nullptr, report));
}

/// A unit a factory is building: the factory carries it, and it is the first
/// unit the factory carries. Both links are references into the unit array, and
/// the sample records them as the linked slot plus one. On seed 1 at tick 2001
/// the original records the built unit's carrier as 0x102 and the factory's
/// first carried unit as 0xf4.
void check_unit_links() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 2001;
    game->unit_array_begin = 1;
    constexpr uint32_t stride = sizeof(KingdomsUnit);
    const auto unit_fold = [&](oa_ref32 carrier, oa_ref32 chain) {
        std::vector<KingdomsUnit> units(300);
        units[243].type_index = 3;
        units[243].carrier = carrier;
        units[257].type_index = 9;
        units[257].chain = chain;
        sim::combat::ShotPool shots{};
        const app::TickSample sample{*game, units, {}, shots};
        std::ostringstream bytes, report;
        OA_CHECK(app::write_match_tick(sample, 1, true, &bytes, report));
        const auto data = bytes.str();
        constexpr size_t fold_at = 7 * sizeof(uint32_t);
        return data.size() > fold_at + 4
                   ? oa::base::bytes::load_le32(
                         reinterpret_cast<const uint8_t*>(data.data()) + fold_at
                     )
                   : 0u;
    };
    const auto references = unit_fold(1 + 257 * stride, 1 + 243 * stride);
    std::vector<KingdomsUnit> expected(300);
    expected[243].type_index = 3;
    expected[243].carrier = 0x102;
    expected[257].type_index = 9;
    expected[257].chain = 0xf4;
    uint32_t fold = 0;
    for (const auto& unit : expected) {
        const auto* raw = reinterpret_cast<const uint8_t*>(&unit);
        for (size_t i = 0; i < sizeof(unit); i += sizeof(uint32_t))
            fold = oa::sim::trace::tick_fold(fold, oa::base::bytes::load_le32(raw + i));
    }
    OA_CHECK(references == fold);
    OA_CHECK(references != unit_fold(1 + 256 * stride, 1 + 243 * stride));
    OA_CHECK(references != unit_fold(1 + 257 * stride, 1 + 242 * stride));
}

/// Book of Darien chapter 48 at tick 3038: slot 208 carries slot 238. The
/// original records the carried unit's carrier as 0xd1 and the carrier's
/// first carried unit as 0xef. A unit on the grid records its next unit in
/// the cell as that slot plus one.
void check_carry_links() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 3038;
    game->unit_array_begin = 1;
    std::vector<KingdomsUnit> units(240);
    for (uint16_t i = 0; i < units.size(); ++i)
        units[i].slot_index = i;
    units[208].chain = 1 + 238 * sizeof(KingdomsUnit);
    units[238].carrier = 1 + 208 * sizeof(KingdomsUnit);
    units[100].chain_next = 101;
    units[150].carrier = 2;
    auto expected = units;
    expected[208].chain = 0xef;
    expected[238].carrier = 0xd1;
    expected[100].chain_next = 102;
    expected[150].carrier = 1;
    uint32_t fold = 0;
    for (const auto& unit : expected) {
        const auto* raw = reinterpret_cast<const uint8_t*>(&unit);
        for (size_t i = 0; i < sizeof(unit); i += sizeof(uint32_t))
            fold = oa::sim::trace::tick_fold(fold, oa::base::bytes::load_le32(raw + i));
    }
    sim::combat::ShotPool shots{};
    const app::TickSample sample{*game, units, {}, shots};
    std::ostringstream bytes, report;
    OA_CHECK(app::write_match_tick(sample, 7, true, &bytes, report));
    const auto data = bytes.str();
    constexpr size_t unit_fold = 7 * sizeof(uint32_t);
    OA_CHECK(data.size() == 160);
    if (data.size() == 160) {
        const auto* raw = reinterpret_cast<const uint8_t*>(data.data());
        OA_CHECK(oa::base::bytes::load_le32(raw + unit_fold) == fold);
    }
}

/// A computer's new building keeps the height of the point it was ordered at in
/// its sight record. The comparison with the original once differed in that word
/// alone. Every word of the sight record still counts, that one included.
void check_sight_words() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 41962;
    const auto unit_fold = [&](const KingdomsSight& sight) {
        std::array<KingdomsUnit, 2> units{};
        units[1].type_index = 9;
        units[1].sight = sight;
        sim::combat::ShotPool shots{};
        const app::TickSample sample{*game, units, {}, shots};
        std::ostringstream bytes, report;
        OA_CHECK(app::write_match_tick(sample, 1, true, &bytes, report));
        const auto data = bytes.str();
        constexpr size_t fold_at = 7 * sizeof(uint32_t);
        OA_CHECK(data.size() == 160);
        return data.size() == 160 ? oa::base::bytes::load_le32(
                                        reinterpret_cast<const uint8_t*>(data.data()) + fold_at
                                    )
                                  : 0u;
    };
    KingdomsSight sight{};
    sight.selected_seat = 1;
    const auto kept = unit_fold(sight);
    for (size_t at = 0; at < sizeof(sight); at += sizeof(uint32_t)) {
        std::array<uint8_t, sizeof(sight)> raw{};
        std::memcpy(raw.data(), &sight, sizeof(sight));
        raw[at] ^= 2;
        KingdomsSight changed{};
        std::memcpy(&changed, raw.data(), sizeof(changed));
        OA_CHECK(unit_fold(changed) != kept);
    }
}
} // namespace

int main() {
    check_empty_pool();
    check_stream();
    check_unit_links();
    check_carry_links();
    check_sight_words();
    return oa::test::check_exit_status();
}
