// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_trace.hpp"

#include "oa/base/bytes.hpp"
#include "oa/sim/trace/stream.hpp"

#include <algorithm>
#include <cstring>
#include <iomanip>
#include <ostream>

namespace oa::kingdoms::app {
namespace {

namespace trace = oa::sim::trace;
using trace::Section;
constexpr uint32_t report_interval = 100;
constexpr uint32_t player_tag = 0x80000000u;

/// Includes zero words and unused slots. Each advances the fold.
template <class Record>
uint32_t fold(uint32_t value, const Record& record, size_t size = sizeof(Record)) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&record);
    for (size_t i = 0; i < size; i += sizeof(uint32_t))
        value = trace::tick_fold(value, oa::base::bytes::load_le32(bytes + i));
    return value;
}

/// Seat numbers and the credited unit are already one-based. The sample
/// records a unit link as the linked slot plus one. A grid link stored on the
/// unit is the slot itself. A carry link (the carrier, the first carried unit,
/// and the next carried sibling of a unit that is carried) is a reference
/// into the unit array; one that names no slot is recorded as one.
KingdomsUnit unit_image(KingdomsUnit unit, bool has_definitions, oa_ref32 units_begin) {
    const auto slot_link = [](oa_ref32 slot) { return slot == 0 ? 0u : slot + 1u; };
    const auto carry_link = [units_begin](oa_ref32 ref) -> oa_ref32 {
        constexpr uint32_t stride = sizeof(KingdomsUnit);
        if (ref == 0)
            return 0;
        if (ref < units_begin || (ref - units_begin) % stride != 0)
            return 1;
        return (ref - units_begin) / stride + 1u;
    };
    unit.heap_block = unit.heap_block != 0;
    unit.motion = unit.motion != 0;
    for (auto& slot : unit.weapons)
        slot.weapon = slot.weapon != 0;
    unit.node_list = unit.node_list != 0;
    unit.flagged_node_list = unit.flagged_node_list != 0;
    if (unit.sight.selected_seat)
        unit.sight.selected_seat |= player_tag;
    unit.held_altitude = unit.held_altitude != 0;
    const bool carried = unit.carrier != 0;
    unit.carrier = carry_link(unit.carrier);
    unit.chain = carry_link(unit.chain);
    unit.chain_next = carried ? carry_link(unit.chain_next) : slot_link(unit.chain_next);
    // Empty slots hold index zero, the first record in the definition table.
    unit.def = unit.def != 0 || (unit.type_index == 0 && has_definitions);
    if (unit.seat)
        unit.seat |= player_tag;
    unit.script = unit.script != 0;
    unit.script_machine = unit.script_machine != 0;
    unit.callback_list = unit.callback_list != 0;
    return unit;
}

/// Remove wall time and convert the inclusive slot bounds to unit links.
KingdomsPlayer player_image(KingdomsPlayer player) {
    player.clock_delta = 0;
    player.clock_sample = 0;
    std::memset(player.block_after_clock_sample, 0, sizeof(player.block_after_clock_sample));
    player.player_info = player.player_info != 0;
    if (player.units_begin)
        ++player.units_begin;
    if (player.units_end)
        ++player.units_end;
    player.squad_group = player.squad_group != 0;
    player.squads = player.squads != 0;
    player.los_bytes = player.los_bytes != 0;
    player.float_object = player.float_object != 0;
    return player;
}

void normalize_picture(uint8_t (&bytes)[sizeof(KingdomsFeatureCursor)]) {
    KingdomsFeatureCursor cursor{};
    std::memcpy(&cursor, bytes, sizeof(cursor));
    cursor.sequence = cursor.sequence != 0;
    std::memcpy(bytes, &cursor, sizeof(cursor));
}

/// The art reference crosses a word boundary. Rewrite it in the packed
/// copy before reading any words, leaving both neighbouring bytes intact.
KingdomsShot shot_image(KingdomsShot shot) {
    shot.weapon = shot.weapon != 0;
    normalize_picture(shot.weapon_art_state);
    normalize_picture(shot.weapon_shadow_state);
    shot.palette = shot.palette != 0;
    shot.slide_link = shot.slide_link != 0;
    shot.model = shot.model != 0;
    shot.effect = shot.effect != 0;
    shot.object_a = shot.object_a != 0;
    shot.object_b = shot.object_b != 0;
    shot.object_c = shot.object_c != 0;
    return shot;
}

} // namespace

std::optional<MatchDigest> digest_match(const TickSample& sample) {
    MatchDigest made;
    for (const auto& unit : sample.units) {
        made.units = fold(
            made.units, unit_image(unit, sample.game.unit_defs != 0, sample.game.unit_array_begin)
        );
        made.live += unit.type_index != 0;
    }
    for (const auto& seat : sample.game.players) {
        made.players = fold(made.players, player_image(seat));
        made.occupied += seat.occupied != 0;
        const uint32_t pool = seat.float_object;
        if (pool > sample.pools.size())
            return std::nullopt;
        if (pool)
            made.players =
                fold(made.players, sample.pools[pool - 1], offsetof(KingdomsPlayerPool, samples));
    }
    const auto count = std::min(sample.shots.count, sim::combat::ShotPool::capacity);
    for (int32_t slot = 0; slot < count; ++slot) {
        const auto& shot = sample.shots.shots[slot];
        made.shots = fold(made.shots, shot_image(shot));
        made.flying += (shot.flags & OA_KINGDOMS_SHOT_DEAD) == 0;
    }
    made.total = trace::tick_fold(
        trace::tick_fold(trace::tick_fold(0, made.units), made.players), made.shots
    );
    return made;
}

bool write_match_tick(
    const TickSample& sample, uint32_t seed, bool first, std::ostream* stream, std::ostream& report
) {
    const uint32_t tick = sample.game.sim_tick;
    if (!stream && tick % report_interval)
        return true;
    const auto made = digest_match(sample);
    if (!made)
        return false;
    if (tick % report_interval == 0) {
        report << "Tick " << tick << ": state " << std::hex << std::setw(8) << std::setfill('0')
               << made->total << std::dec << std::setfill(' ') << ", units " << made->live
               << ", players " << made->occupied << ", projectiles " << made->flying << '\n';
    }
    if (stream) {
        if (first) {
            uint8_t header[trace::header_size];
            trace::encode_header(header, seed);
            stream->write(reinterpret_cast<const char*>(header), sizeof(header));
        }
        uint8_t bytes[trace::record_size];
        trace::encode_tick_record(
            bytes, {tick, made->live, made->units, made->players, sample.generator}
        );
        stream->write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
        const auto section = [&](Section kind, uint32_t value, uint32_t items) {
            trace::encode_section_record(bytes, tick, kind, {value, items});
            stream->write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
        };
        section(Section::total, made->total, made->live + made->occupied + made->flying);
        section(Section::units, made->units, made->live);
        section(Section::projectiles, made->shots, made->flying);
        section(Section::players, made->players, made->occupied);
        section(Section::random, sample.runtime_seed, 1);
    }
    return report && (!stream || *stream);
}

} // namespace oa::kingdoms::app
