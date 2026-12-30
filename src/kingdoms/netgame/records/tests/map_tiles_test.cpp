// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared bit packing, map changes, record layout and missing match services.

#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/netgame/match_records/shaped.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <span>
#include <type_traits>

namespace {

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/records/tests/cases/map_tiles_test.txt"
};

enum GrowBuffer : int8_t { grow_writer, grow_words, grow_expanded };

struct GrowCase {
    const char* name{};
    oa::test::Ref stream{};
    uint32_t writer_index{};
    uint32_t writer_bit{};
    uint32_t writer_capacity{};
    oa::test::Ref writer_data{};
    uint32_t writer_storage{};
    uint32_t writer_first{};
    uint32_t words_low{};
    uint32_t words_high{};
    /// Index into grow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GrowCalled : uint8_t { grow_calls_allocate, grow_calls_release };

inline const auto& grow_cases = reference_file.cases<GrowCase, 2>("grow");
inline const auto& grow_changes = reference_file.changes<17>("grow");
inline const auto& grow_calls = reference_file.calls<GrowCalled, 1, 3>("grow");

enum PackBuffer : int8_t { pack_writer, pack_words, pack_expanded };

struct PackCase {
    const char* name{};
    oa::test::Ref stream{};
    uint32_t value{};
    uint32_t count{};
    uint32_t writer_index{};
    uint32_t writer_bit{};
    uint32_t writer_capacity{};
    oa::test::Ref writer_data{};
    uint32_t writer_storage{};
    uint32_t writer_first{};
    uint32_t words_low{};
    uint32_t words_high{};
    /// Index into pack_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pack_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PackCalled : uint8_t { pack_calls_allocate, pack_calls_release };

inline const auto& pack_cases = reference_file.cases<PackCase, 12>("pack");
inline const auto& pack_changes = reference_file.changes<107>("pack");
inline const auto& pack_calls = reference_file.calls<PackCalled, 1, 6>("pack");

enum BurnBuffer : int8_t {
    burn_game,
    burn_plots,
    burn_animations,
    burn_definitions,
    burn_mission,
    burn_sprite
};

struct BurnCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    int32_t received{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    uint8_t game_status{};
    uint32_t game_other{};
    uint8_t game_role{};
    uint32_t game_second{};
    oa::test::Ref game_animations{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_definitions{};
    oa::test::Ref game_session{};
    int16_t animations_next{};
    int16_t animations_prev{};
    oa::test::Ref definitions_handle{};
    uint32_t definitions_sequence{};
    uint16_t definitions_spark{};
    uint32_t mission_kind{};
    uint16_t sprite_frames{};
    uint16_t sprite_repeat{};
    uint16_t sprite_duration{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into burn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BurnCalled : uint8_t { burn_calls_broadcast };

inline const auto& burn_cases = reference_file.cases<BurnCase, 4>("burn");
inline const auto& burn_changes = reference_file.changes<73>("burn");
inline const auto& burn_calls = reference_file.calls<BurnCalled, 3, 2>("burn");

enum ReclaimBuffer : int8_t {
    reclaim_game,
    reclaim_plots,
    reclaim_animations,
    reclaim_definitions,
    reclaim_mission,
    reclaim_sprite,
    reclaim_unit,
    reclaim_point
};

struct ReclaimCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref position{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    uint8_t game_status{};
    uint32_t game_other{};
    uint8_t game_role{};
    uint32_t game_second{};
    oa::test::Ref game_animations{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_definitions{};
    oa::test::Ref game_session{};
    int16_t animations_next{};
    int16_t animations_prev{};
    oa::test::Ref definitions_handle{};
    uint32_t definitions_sequence{};
    uint16_t definitions_spark{};
    uint32_t mission_kind{};
    uint16_t sprite_frames{};
    uint16_t sprite_repeat{};
    uint16_t sprite_duration{};
    oa::test::Ref unit_seat{};
    int32_t point_x{};
    int32_t point_z{};
    oa::test::Ref match{};
    uint32_t seed{};
    uint32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into reclaim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reclaim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReclaimCalled : uint8_t { reclaim_calls_broadcast };

inline const auto& reclaim_cases = reference_file.cases<ReclaimCase, 3>("reclaim");
inline const auto& reclaim_changes = reference_file.changes<31>("reclaim");
inline const auto& reclaim_calls = reference_file.calls<ReclaimCalled, 3, 1>("reclaim");

using oa::kingdoms::oa_ref32;
namespace wire = oa::netgame;
namespace features = oa::kingdoms::sim::features;
namespace terrain = oa::kingdoms::sim::map;

template <class T>
void patch(T& buffer, uint32_t offset, uint8_t value) {
    OA_CHECK(offset < sizeof buffer);
    if (offset < sizeof buffer)
        std::memcpy(reinterpret_cast<unsigned char*>(&buffer) + offset, &value, 1);
}

/// Rebuild the changed bytes of the five writer words and the two stores.
/// A full last word is also tried with room already reserved for its successor.
template <class Case, class Changes, class Calls>
void check_writer(const Case& c, const Changes& changes, const Calls& calls) {
    std::array<uint32_t, 5> fields{
        c.writer_index, c.writer_bit, c.writer_capacity, c.writer_storage, c.writer_first
    };
    std::array<std::array<uint8_t, 4>, 5> bytes{};
    for (std::size_t i = 0; i < fields.size(); ++i)
        wire::store_u32(bytes[i].data(), fields[i]);
    std::array<uint8_t, 8> old{};
    wire::store_u32(old.data(), c.words_low);
    wire::store_u32(old.data() + 4, c.words_high);
    std::array<uint8_t, 16> expanded{};
    if constexpr (std::is_same_v<Case, PackCase>)
        expanded.fill(0xa5);
    const bool in_object = c.writer_data.buffer == pack_writer;
    auto initial = expanded;
    if (in_object)
        wire::store_u32(initial.data(), c.writer_first);
    else
        std::copy(old.begin(), old.end(), initial.begin());

    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case pack_writer:
            patch(bytes, change.offset, change.value);
            break;
        case pack_words:
            patch(old, change.offset, change.value);
            break;
        case pack_expanded:
            patch(expanded, change.offset, change.value);
            break;
        default:
            OA_CHECK(false);
        }
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
        fields[i] = wire::load_u32(bytes[i].data());
    const auto [index, bit, capacity, storage, first] = fields;
    const bool grew = c.call_count != 0;
    if (grew) {
        const auto& allocation = calls[c.first_call];
        OA_CHECK(allocation.argument_count == 1);
        if constexpr (std::is_same_v<Case, GrowCase>)
            OA_CHECK(allocation.called == grow_calls_allocate);
        else
            OA_CHECK(allocation.called == pack_calls_allocate);
        OA_CHECK(allocation.arguments[0].buffer == -1 && allocation.arguments[0].offset == 4);
        OA_CHECK(allocation.result.buffer == pack_expanded && allocation.result.offset == 0);
        OA_CHECK(c.call_count == (in_object ? 1u : 2u));
        if (c.call_count == 2) {
            const auto& release = calls[c.first_call + 1];
            OA_CHECK(release.argument_count == 1);
            if constexpr (std::is_same_v<Case, GrowCase>)
                OA_CHECK(release.called == grow_calls_release);
            else
                OA_CHECK(release.called == pack_calls_release);
            OA_CHECK(release.arguments[0].buffer == pack_words && release.arguments[0].offset == 0);
        }
        // The expanded store has the same reference in both sets.
        constexpr uint32_t expanded_ref = 939528704u;
        OA_CHECK(storage == expanded_ref);
        OA_CHECK(capacity == (in_object ? 2u : 4u));
    } else {
        OA_CHECK(storage == c.writer_storage);
        OA_CHECK(capacity == c.writer_capacity);
    }

    auto expected = initial;
    if (in_object)
        wire::store_u32(expected.data(), first);
    else
        std::copy(old.begin(), old.end(), expected.begin());

    // Growth alone starts with a complete word. Write that word again through
    // the shared writer to reach the same boundary with both storage sizes.
    const auto write = [&](auto& store, uint32_t limit) {
        wire::BitWriter writer{};
        if constexpr (std::is_same_v<Case, GrowCase>) {
            wire::bit_writer_attach(&writer, store.data(), limit, c.writer_index - 1, c.writer_bit);
            wire::bit_writer_write(&writer, in_object ? c.writer_first : c.words_high, 32);
        } else {
            wire::bit_writer_attach(&writer, store.data(), limit, c.writer_index, c.writer_bit);
            wire::bit_writer_write(&writer, c.value, c.count);
        }
        OA_CHECK(writer.word_index == index);
        OA_CHECK(writer.bit_position == bit);
        OA_CHECK(writer.capacity_words == limit);
        OA_CHECK(writer.storage == store.data());
        return writer.error;
    };
    auto bounded = initial;
    OA_CHECK(
        write(bounded, c.writer_capacity) ==
        (grew ? wire::WireError::overflow : wire::WireError::ok)
    );
    OA_CHECK(bounded == expected);
    if (grew) {
        auto reserved = initial;
        OA_CHECK(write(reserved, capacity) == wire::WireError::ok);
        OA_CHECK(reserved == expanded);
    }
}

void check_bit_streams() {
    for (const auto& c : grow_cases)
        check_writer(c, grow_changes, grow_calls);
    for (const auto& c : pack_cases)
        check_writer(c, pack_changes, pack_calls);
}

using Packet = std::array<uint8_t, 6>;

struct TileState {
    oa::kingdoms::KingdomsGame game{};
    std::array<terrain::MapPlot, 260 * 4> plots{};
    features::FeatureAnimation animation{};
    oa::kingdoms::KingdomsFeature definition{};

    template <class Case>
    explicit TileState(const Case& c) {
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.feature_index = c.game_active;
        game.feature_slot = c.game_settled;
        game.feature_def_count = c.game_count;
        game.feature_anim = static_cast<oa_ref32>(c.game_animations.buffer);
        game.feature_defs = static_cast<oa_ref32>(c.game_definitions.buffer);
        game.plot_memory = static_cast<oa_ref32>(c.game_plots.buffer);
        game.mission = static_cast<oa_ref32>(c.game_session.buffer);
        game.players[0].occupied = c.game_occupied;
        game.players[0].directplay_id = c.game_sender;
        game.players[0].status = c.game_status;
        game.players[1].occupied = c.game_second;
        game.players[1].directplay_id = c.game_other;
        game.players[1].status = c.game_role;
        definition.seq_name_burn = c.definitions_sequence;
        definition.spark_time = c.definitions_spark;
        animation.next = c.animations_next;
        animation.prev = c.animations_prev;
    }
};

/// Capture the bytes the match would send, including the type byte.
struct Broadcast {
    TileState& state;
    uint32_t kind{};
    oa::formats::gaf::Sequence sprite{};
    std::size_t count{};
    uint32_t sender{};
    Packet packet{};
    std::size_t length{};

    static void send(void* context, uint32_t from, const features::FeatureEvent& event) {
        auto& out = *static_cast<Broadcast*>(context);
        ++out.count;
        out.sender = from;
        namespace records = oa::kingdoms::netgame::records;
        oa::kingdoms::KingdomsNetSession network{};
        oa::kingdoms::sim::core::units::UnitEnv world{&out.state.game};
        std::array<oa::kingdoms::KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
        records::Session session{out.state.game, network, world, info, {}};
        session.hooks.context = context;
        session.hooks.broadcast = [](void* owner,
                                     uint32_t id,
                                     std::span<const uint8_t> bytes,
                                     records::Delivery) -> uint32_t {
            auto& sent = *static_cast<Broadcast*>(owner);
            OA_CHECK(id == sent.sender);
            OA_CHECK(bytes.size() == sent.packet.size());
            sent.length = std::min(bytes.size(), sent.packet.size());
            std::copy_n(bytes.begin(), sent.length, sent.packet.begin());
            return 1;
        };
        OA_CHECK(records::net_send_feature_event(session, from, event) == 1);
    }
};

template <class Case, class Changes, class Calls, class Packets>
void check_tile(const Case& c, const Changes& changes, const Calls& calls, const Packets& packets) {
    TileState state(c);
    auto expected = state;
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case burn_game:
            patch(expected.game, change.offset, change.value);
            break;
        case burn_plots:
            patch(expected.plots, change.offset, change.value);
            break;
        case burn_animations:
            patch(expected.animation, change.offset, change.value);
            break;
        default:
            OA_CHECK(false);
        }
    }

    Broadcast out{state, c.mission_kind};
    out.sprite.frames.resize(c.sprite_frames);
    out.sprite.frames.front().duration = c.sprite_duration;
    out.sprite.repeat_flags = c.sprite_repeat;
    uint32_t seed = c.seed;
    features::FeatureObjects objects{
        state.game, state.plots, {&state.definition, 1}, {&state.animation, 1}
    };
    features::FeatureEvents events{objects, seed};
    events.context = &out;
    events.broadcast = Broadcast::send;
    events.sequence = [](void* context, oa_ref32 handle) -> const oa::formats::gaf::Sequence* {
        auto& capture = *static_cast<Broadcast*>(context);
        OA_CHECK(handle == capture.state.definition.seq_name_burn);
        return &capture.sprite;
    };
    events.session_kind = [](void* context, oa_ref32 mission) {
        auto& capture = *static_cast<Broadcast*>(context);
        OA_CHECK(mission == burn_mission);
        return capture.kind;
    };
    events.player = [](void* context, oa_ref32 seat) -> const oa::kingdoms::KingdomsPlayer* {
        auto& game = static_cast<Broadcast*>(context)->state.game;
        OA_CHECK(
            seat ==
            offsetof(oa::kingdoms::KingdomsGame, players) + sizeof(oa::kingdoms::KingdomsPlayer)
        );
        return &game.players[1];
    };

    if constexpr (std::is_same_v<Case, BurnCase>) {
        features::net_send_map_tile_action(events, c.x, c.z, c.received);
    } else {
        oa::kingdoms::KingdomsUnit unit{};
        unit.seat = static_cast<oa_ref32>(c.unit_seat.offset);
        const terrain::CellPoint point{c.point_x, 0, c.point_z};
        OA_CHECK(features::net_send_map_tile_followup(events, unit, point) == c.result);
    }
    OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(std::memcmp(&state.game, &expected.game, sizeof state.game) == 0);
    OA_CHECK(std::memcmp(&state.plots, &expected.plots, sizeof state.plots) == 0);
    OA_CHECK(std::memcmp(&state.animation, &expected.animation, sizeof state.animation) == 0);
    OA_CHECK(std::memcmp(&state.definition, &expected.definition, sizeof state.definition) == 0);
    OA_CHECK(out.count == c.call_count);
    if (c.call_count) {
        const auto& call = calls[c.first_call];
        if constexpr (std::is_same_v<Case, BurnCase>)
            OA_CHECK(call.called == burn_calls_broadcast);
        else
            OA_CHECK(call.called == reclaim_calls_broadcast);
        OA_CHECK(call.argument_count == 3);
        OA_CHECK(out.sender == call.arguments[0].offset);
        OA_CHECK(call.arguments[1].buffer == -2);
        OA_CHECK(out.length == static_cast<std::size_t>(call.arguments[2].offset));
        OA_CHECK(out.packet == packets[c.first_call]);
    }
}

void check_tiles() {
    // The six bytes of each broadcast, in call order.
    constexpr Packet burns[] = {
        {0x0c, 0x02, 0x02, 0x01, 0x01, 0x00}, {0x0c, 0x02, 0x11, 0x00, 0x03, 0x00}
    };
    constexpr Packet reclaims[] = {{0x0c, 0x03, 0x01, 0x01, 0x03, 0x00}};
    for (const auto& c : burn_cases)
        check_tile(c, burn_changes, burn_calls, burns);
    for (const auto& c : reclaim_cases)
        check_tile(c, reclaim_changes, reclaim_calls, reclaims);
}

constexpr uint16_t k_lengths[] = {
    0, 0, 9, 3, 0,  299, 31,  7,  9, 11, 35, 14, 6,  8, 22, 6, 4, 4,  5, 21, 1, 2, 2, 2,
    3, 6, 5, 9, 51, 5,   157, 10, 6, 10, 5,  17, 26, 3, 3,  5, 6, 15, 2, 0,  3, 3, 4,
};
constexpr uint8_t k_phases[] = {
    0, 0, 3, 3, 0, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 3, 3,
    3, 3, 3, 3, 1, 1, 3, 3, 3, 3, 1, 3, 3, 3, 3, 3, 2, 2, 2, 0, 2, 1, 1,
};

void check_layout() {
    using oa::kingdoms::netgame::records::record_slot_count;
    const auto numbers = oa::kingdoms::netgame::records::kingdoms_record_layout();
    static_assert(std::size(k_lengths) == record_slot_count);
    static_assert(std::size(k_phases) == record_slot_count);
    std::printf(
        "layout first=%u last=%u self=%u..%u\n",
        numbers.first_type,
        numbers.last_type,
        numbers.self_sized_first,
        numbers.self_sized_last
    );
    OA_CHECK(numbers.first_type == 0x02);
    OA_CHECK(numbers.last_type == 0x2e);
    OA_CHECK(numbers.self_sized_first == 0x2c);
    OA_CHECK(numbers.self_sized_last == 0x2e);
    for (std::size_t type = 0; type < record_slot_count; ++type) {
        OA_CHECK(numbers.length[type] == k_lengths[type]);
        OA_CHECK(numbers.phase[type] == k_phases[type]);
    }
    OA_CHECK(numbers.length[0x05] == 299);
    OA_CHECK(numbers.length[0x1e] == 157);
    OA_CHECK(numbers.length[0x2c] == 3 && numbers.length[0x2d] == 3 && numbers.length[0x2e] == 4);
    OA_CHECK(numbers.phase[0x02] == 3 && numbers.phase[0x14] == 1 && numbers.phase[0x2c] == 2);
    OA_CHECK(numbers.phase[0x04] == 0 && numbers.phase[0x2b] == 0);
}

/// Broken session bindings must stop before accessing a seat or a pool.
struct IncompleteSession {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::KingdomsNetSession network{};
    oa::kingdoms::sim::core::units::UnitEnv world{};
    oa::kingdoms::KingdomsPlayerInfo info[11]{};
    uint8_t packet[31]{};
    oa::kingdoms::netgame::records::Session session{game, network, world, info, packet};
};

void missing_owner() {
    IncompleteSession f;
    oa::kingdoms::KingdomsUnit unit{};
    unit.seat = 12;
    net_send_unit_spawn(f.session, unit);
}

/// A valid team record requires guaranteed delivery.
void missing_guarantee() {
    IncompleteSession f;
    f.game.players[9].occupied = 1;
    f.game.players[9].status = 3;
    net_send_directed_byte(f.session, f.game.players[1], 9, 1, {});
}

/// Sending the changed setup requires a direct transport.
void missing_direct() {
    IncompleteSession f;
    f.game.send_enable = 1;
    f.game.players[0].occupied = 1;
    f.game.players[0].status = 1;
    f.info[0].colour = 9;
    f.game.players[9].occupied = 1;
    f.game.players[9].status = 3;
    net_send_player_setup(f.session);
}

/// A unit window past the pool must stop before the first sight update.
/// Chat without any recipients still needs its local services.
template <int Kind>
void missing_chat_service() {
    IncompleteSession f;
    const oa::kingdoms::sim::core::units::MissionHeader mission{Kind};
    if constexpr (Kind >= 0)
        f.world.mission = &mission;
    const uint8_t selected[10]{};
    net_send_selected_chat(f.session, 1, selected, "Hello", 4, nullptr, {});
}

void missing_resource_guarantee() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::KingdomsPlayerInfo info[10]{};
    oa::kingdoms::netgame::records::RecordSession delivery{game};
    oa::kingdoms::netgame::records::StatusSession status{delivery, info};
    net_send_shared_resource(status, 0, 9, 2.0f, 1);
}

void missing_delay() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::KingdomsPlayerInfo info[10]{};
    oa::kingdoms::netgame::records::RecordSession delivery{game};
    oa::kingdoms::netgame::records::StatusSession status{delivery, info};
    status.hooks.delay = nullptr;
    net_send_status_handshake(status);
}

void missing_colour_delivery() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::netgame::records::RecordSession delivery{game};
    net_send_colour(delivery, &game.players[9], 4);
}

} // namespace

int main() {
    check_bit_streams();
    check_tiles();
    check_layout();
    oa::test::expect_not_implemented("net_send_directed_guaranteed", missing_guarantee);
    oa::test::expect_not_implemented("sim_mission_first_dword", missing_chat_service<-1>);
    oa::test::expect_not_implemented("net_submit_chat_report", missing_chat_service<3>);
    oa::test::expect_not_implemented("net_handle_chat", missing_chat_service<2>);
    oa::test::expect_not_implemented("unit seat", missing_owner);
    oa::test::expect_not_implemented("net_send_directed", missing_direct);
    oa::test::expect_not_implemented("net_send_directed_guaranteed", missing_resource_guarantee);
    oa::test::expect_not_implemented("net_send_directed", missing_colour_delivery);
    oa::test::expect_not_implemented("sleep_ms", missing_delay);
    return oa::test::check_exit_status();
}
