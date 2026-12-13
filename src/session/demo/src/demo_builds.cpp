// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builds read from a recording's own records. The packet layer stamps each
// record on the tick playback would apply it. Nothing here loads a map or
// starts a match.

#include "demo_source.hpp"

#include "oa/session/demo.hpp"
#include "oa/session/demo/builds.hpp"
#include "oa/session/demo/enhanced_sector.hpp"

#include "oa/core/player_setup.h"
#include "oa/core/world.h"
#include "oa/data/enhanced_mode.hpp"
#include "oa/formats/json.hpp"
#include "oa/formats/tad.hpp"
#include "oa/netgame/frame.hpp"
#include "oa/netgame/match/launch.hpp"
#include "oa/netgame/match/net_match.hpp"
#include "oa/netgame/match/packet_layer.hpp"
#include "oa/netgame/records.hpp"
#include "oa/netgame/replication/deltas.hpp"
#include "oa/netgame/unit_state.hpp"
#include "oa/platform/files.hpp"
#include "oa/present/game_text.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace oa::session::demo {
namespace {

namespace tad = formats::tad;
namespace mode = data::enhanced_mode;

constexpr uint32_t wire_unit_slots = 1u << 15;
constexpr uint32_t plain_unit_slots = 65535u;
constexpr std::size_t no_line = std::numeric_limits<std::size_t>::max();

int32_t whole_units(int32_t fixed) noexcept {
    return fixed / 65536;
}

std::string side_word(uint8_t side, bool watcher) {
    if (watcher)
        return "watcher";
    if (side == static_cast<uint8_t>(tad::RecordedSide::arm))
        return "arm";
    if (side == static_cast<uint8_t>(tad::RecordedSide::core))
        return "core";
    return std::to_string(side);
}

// One hour at the recorded pace of 30 ticks a second. A real gap between
// frames is a few hundred ticks, so an hour is far past one. The bound is
// the recording's own ticks, not the recorder's wall clock: a recording
// made faster than real time is still read.
constexpr uint32_t tick_progress_gap = 30u * 60u * 60u;

/// Returns the latest due tick the ticks already reached still allow.
///
/// @param progress the local tick, or the highest due tick already seen
/// @return that tick, or the last tick a 32-bit count can name
uint32_t tick_progress_allows(uint32_t progress) noexcept {
    const uint32_t room = std::numeric_limits<uint32_t>::max() - progress;
    if (tick_progress_gap > room)
        return std::numeric_limits<uint32_t>::max();
    return progress + tick_progress_gap;
}

/// Names a frame due further on than the recording's ticks allow.
///
/// @param offset the packet's file offset
/// @param due_tick the tick the frame is due at
/// @param allowed the latest tick the ticks already reached allow
/// @return the refusal, naming the offset and the tick
std::string tick_refusal(uint64_t offset, uint32_t due_tick, uint32_t allowed) {
    return "frame at offset " + std::to_string(offset) + " is due at tick " +
           std::to_string(due_tick) + ", past tick " + std::to_string(allowed) +
           " which the recording's ticks allow";
}

struct Opened {
    std::vector<uint8_t> head{};
    tad::Demo demo{};
    uint64_t packets_at{};
    std::filesystem::path path{};
    std::shared_ptr<const std::vector<uint8_t>> held{};
    bool ready{};
    std::string refusal{};
    std::string name{};
};

std::string not_a_recording(const std::string& name) {
    if (name.empty())
        return "not a TA recording";
    return "not a TA recording: " + name;
}

Opened open_head(std::unique_ptr<RecordingBytes> source, std::string name) {
    Opened opened;
    opened.name = std::move(name);
    if (source == nullptr) {
        opened.refusal = "cannot open " + opened.name + ": the recording cannot be opened";
        return opened;
    }
    std::vector<uint8_t> first;
    std::size_t at = 0;
    if (std::string why_not = read_bytes_before_packets(*source, first, at); !why_not.empty()) {
        opened.refusal = std::move(why_not);
        return opened;
    }
    if (!demo_recognised(first)) {
        opened.refusal = not_a_recording(opened.name);
        return opened;
    }
    if (at == 0) {
        const auto parsed = tad::parse(first);
        if (!parsed.ok() && parsed.error->code == tad::ErrorCode::truncated) {
            opened.refusal = "the recording's header is cut off at offset " +
                             std::to_string(parsed.error->offset);
            return opened;
        }
        if (!parsed.ok())
            opened.refusal = "demo parse failed at offset " + std::to_string(parsed.error->offset) +
                             ": " + parsed.error->message;
        else
            opened.refusal =
                "demo parse failed at offset 0: the part before the packets does not read";
        return opened;
    }
    opened.head.assign(first.begin(), first.begin() + static_cast<std::ptrdiff_t>(at));
    auto parsed = tad::parse(opened.head);
    if (!parsed.ok()) {
        if (parsed.error->code == tad::ErrorCode::truncated) {
            opened.refusal = "the recording's header is cut off at offset " +
                             std::to_string(parsed.error->offset);
            return opened;
        }
        opened.refusal = "demo parse failed at offset " + std::to_string(parsed.error->offset) +
                         ": " + parsed.error->message;
        return opened;
    }
    opened.demo = std::move(*parsed.demo);
    opened.packets_at = at;
    opened.ready = true;
    return opened;
}

struct Seat {
    uint8_t number{};
    uint8_t slot{};
    uint32_t id{};
    bool watcher{};
    uint32_t pool_base{};
    bool has_range{};
};

struct Slots {
    std::vector<Seat> seats{};
    std::array<uint32_t, sender_count> sender_ids{};
    uint32_t pool_count{};
    uint16_t per_player{};
    bool capacity{};
};

std::string bind_seats(const tad::Demo& demo, Slots& slots) {
    if (demo.players.empty())
        return "demo has no players";
    if (demo.max_units == 0)
        return "demo has no unit limit";
    const SenderBinding bound = recorded_sender_ids(demo);
    if (!bound.refusal.empty())
        return bound.refusal;
    slots.seats.clear();
    slots.sender_ids = bound.ids;
    for (std::size_t index = 0; index < demo.players.size(); ++index) {
        const auto& player = demo.players[index];
        const RecordedPlayer recorded = demo_recorded_player(demo, player);
        Seat seat;
        seat.number = player.number;
        seat.slot = static_cast<uint8_t>(index);
        seat.id = bound.ids[player.number];
        seat.watcher = (recorded.info.options & OA_SETUP_OPTION_WATCHER) != 0;
        slots.seats.push_back(seat);
    }
    bool capacity = false;
    const EnhancedSector enhanced = enhanced_sector(demo);
    if (enhanced.status == EnhancedSectorStatus::unreadable ||
        enhanced.status == EnhancedSectorStatus::unknown_features)
        return "Enhanced Mode rules cannot be read";
    if (enhanced.status == EnhancedSectorStatus::read) {
        const mode::FeatureSet& features = enhanced.choice.features;
        if (!features.empty() && !features.has(mode::Feature::capacity))
            return "Enhanced Mode rules cannot be used";
        capacity = features.has(mode::Feature::capacity);
    }
    slots.capacity = capacity;
    slots.per_player = demo.max_units;
    std::vector<std::size_t> ranked;
    for (std::size_t index = 0; index < slots.seats.size(); ++index)
        if (!capacity || !slots.seats[index].watcher)
            ranked.push_back(index);
    std::stable_sort(ranked.begin(), ranked.end(), [&slots](std::size_t left, std::size_t right) {
        return slots.seats[left].id < slots.seats[right].id;
    });
    const auto participants = static_cast<uint32_t>(capacity ? ranked.size() : OA_PLAYER_COUNT);
    const auto total = static_cast<uint64_t>(slots.per_player) * participants + 1u;
    const uint32_t limit = capacity ? wire_unit_slots : plain_unit_slots;
    if (participants == 0 || total > limit)
        return "demo unit limit does not fit";
    slots.pool_count = static_cast<uint32_t>(total);
    for (std::size_t rank = 0; rank < ranked.size(); ++rank) {
        Seat& seat = slots.seats[ranked[rank]];
        const auto first =
            static_cast<uint32_t>(slots.per_player) * static_cast<uint32_t>(rank) + 1u;
        const auto last = first + slots.per_player - 1u;
        if (last >= slots.pool_count)
            continue;
        seat.pool_base = first;
        seat.has_range = true;
    }
    return {};
}

const Seat* seat_by_id(const Slots& slots, uint32_t id) {
    for (const Seat& seat : slots.seats)
        if (seat.id == id)
            return &seat;
    return nullptr;
}

struct TableJudgement {
    bool mismatch{};
    std::string refusal{};
    bool verdicts{};
    std::vector<uint32_t> hashes{};
};

TableJudgement judge_table(DemoPlayback& playback, std::span<const BuildUnitType> unit_table) {
    receive_recorded_unit_checks(&playback);
    const std::unordered_set<uint32_t> recorded = recorded_unit_hashes(playback);
    TableJudgement judged;
    judged.verdicts = playback.recorded_verdicts != 0;
    judged.hashes.assign(recorded.begin(), recorded.end());
    std::sort(judged.hashes.begin(), judged.hashes.end());
    if (recorded.empty()) {
        judged.refusal = "demo announces no unit definitions";
        return judged;
    }
    std::vector<uint32_t> local;
    if (unit_table.size() > 1) {
        local.reserve(unit_table.size() - 1);
        for (std::size_t index = 1; index < unit_table.size(); ++index)
            local.push_back(unit_table[index].fbi_hash);
    }
    std::vector<std::size_t> extra;
    const UnitTableCheck check = compare_unit_keys(recorded, local, &extra);
    std::vector<std::string> names;
    names.reserve(extra.size());
    for (const std::size_t index : extra) {
        const BuildUnitType& type = unit_table[index + 1];
        names.push_back(type.name.empty() ? std::to_string(index + 1) : type.name);
    }
    if (!check.identical) {
        judged.mismatch = true;
        judged.refusal = demo_unit_table_text(check, names).refusal;
    }
    return judged;
}

struct Slot {
    uint16_t type{};
    uint8_t owner{};
    int32_t x{};
    int32_t z{};
    float build_remaining{};
    uint16_t builder{};
    bool builder_set{};
    bool live{};
    bool arrived{};
    bool occupied{};
    bool unfinished{};
    bool finished_noted{};
    uint16_t prior_type{};
    uint8_t prior_owner{};
    std::size_t line{no_line};
};

struct Board {
    Slots slots{};
    std::vector<Slot> units{};
    std::span<const BuildUnitType> table{};
    std::vector<BuildLine> builds{};
    unsigned def_bits{};
};

netgame::MovementClass movement_of(const Board& board, uint16_t type) {
    if (type == 0 || type >= board.table.size())
        return netgame::MovementClass::none;
    switch (board.table[type].movement) {
    case 1:
        return netgame::MovementClass::ground;
    case 2:
        return netgame::MovementClass::air;
    default:
        return netgame::MovementClass::none;
    }
}

bool moves(const Board& board, uint16_t type) {
    return movement_of(board, type) != netgame::MovementClass::none;
}

/// A feature is removed the tick it is finished, so the export writes no finished line.
bool removed_on_finish(const Board& board, uint16_t type) {
    return type != 0 && type < board.table.size() && board.table[type].feature;
}

std::string type_name(const Board& board, uint16_t type) {
    if (type == 0 || type >= board.table.size() || board.table[type].name.empty())
        return std::to_string(type);
    return board.table[type].name;
}

void open_build(
    Board& board,
    Slot& slot,
    uint32_t tick,
    uint16_t unit,
    const Seat& seat,
    uint16_t type,
    int32_t x,
    int32_t z
) {
    slot.live = true;
    slot.type = type;
    slot.owner = seat.slot;
    slot.x = x;
    slot.z = z;
    slot.build_remaining = 1.f;
    slot.builder = 0;
    slot.builder_set = false;
    slot.arrived = true;
    BuildLine line;
    line.start_tick = tick;
    line.player = seat.slot;
    line.unit = unit;
    line.type = type_name(board, type);
    line.x = whole_units(x);
    line.z = whole_units(z);
    board.builds.push_back(std::move(line));
    slot.line = board.builds.size() - 1;
}

void end_tracked(Slot& slot) {
    slot.line = no_line;
    slot.builder = 0;
    slot.builder_set = false;
    slot.arrived = false;
}

void note_tick(Board& board, uint32_t tick) {
    for (Slot& slot : board.units) {
        const bool live = slot.live && slot.type != 0;
        const bool same = slot.occupied && live && !slot.arrived && slot.prior_type == slot.type &&
                          slot.prior_owner == slot.owner;
        const bool full = live && !(slot.build_remaining > 0.f);
        if (same && slot.unfinished && full && !slot.finished_noted && slot.line != no_line)
            board.builds[slot.line].finish_tick = tick;
        if (!live) {
            slot.occupied = false;
            slot.arrived = false;
            continue;
        }
        const bool fresh = !same;
        slot.occupied = true;
        slot.prior_type = slot.type;
        slot.prior_owner = slot.owner;
        if (fresh) {
            slot.finished_noted = full;
            slot.unfinished = !full;
        } else {
            if (full)
                slot.finished_noted = true;
            slot.unfinished = !full;
        }
        slot.arrived = false;
    }
}

void apply_build_byte(Slot& slot, uint8_t wire) {
    if (netgame::unit_state_build_fraction_differs(wire, slot.build_remaining))
        slot.build_remaining = netgame::unit_state_build_fraction(wire);
}

void place_full(Slot& slot, const netgame::FullUnitRecord& record) {
    if (record.unit_def_index == 0)
        return;
    if (slot.type != record.unit_def_index) {
        end_tracked(slot);
        slot.live = true;
        slot.type = record.unit_def_index;
        slot.build_remaining = 1.f;
    }
    apply_build_byte(slot, record.build_byte);
    if (!record.attached) {
        slot.x = record.position[0];
        slot.z = record.position[2];
    }
}

bool apply_full_record(
    Board& board, const Seat& seat, netgame::BitReader& reader, uint32_t sender_tick
) {
    const int32_t relative =
        netgame::unit_state_full_record_slot(sender_tick, board.slots.per_player);
    if (relative < 0 || static_cast<uint32_t>(relative) >= board.slots.per_player)
        return false;
    const auto unit = seat.pool_base + static_cast<uint32_t>(relative);
    netgame::BitReader record_reader = reader;
    netgame::FullUnitRecord record{};
    if (netgame::read_full_unit_record(&record_reader, board.def_bits, false, &record) !=
        netgame::WireError::ok)
        return false;
    if (record.unit_def_index != 0 && !record.attached && moves(board, record.unit_def_index)) {
        netgame::BitReader ahead = record_reader;
        (void)netgame::bit_reader_read(&ahead, 32);
        if (netgame::bit_reader_overrun(&ahead))
            return false;
        (void)netgame::bit_reader_read(&record_reader, 32);
    }
    reader = record_reader;
    if (unit == 0 || unit >= board.units.size())
        return true;
    place_full(board.units[unit], record);
    return true;
}

bool apply_unit_state(Board& board, const Seat& seat, const uint8_t* bytes, std::size_t size) {
    if (!seat.has_range || size < netgame::unit_state_header_bytes)
        return false;
    if (bytes[0] != static_cast<uint8_t>(netgame::RecordType::unit_state))
        return false;
    const auto length = load_u16(bytes + 1);
    if (length < netgame::unit_state_header_bytes || length > size)
        return false;
    netgame::BitReader reader;
    netgame::bit_reader_init(&reader, bytes, length);
    (void)netgame::bit_reader_read(&reader, 8);
    (void)netgame::bit_reader_read(&reader, 16);
    const auto sender_tick = netgame::bit_reader_read(&reader, 32);
    auto index = static_cast<uint16_t>(
        netgame::bit_reader_read(&reader, netgame::unit_state_unit_index_bits)
    );
    while (index != netgame::unit_state_list_terminator) {
        if (netgame::bit_reader_overrun(&reader))
            return false;
        const auto relative = static_cast<int16_t>(index);
        const auto def = static_cast<uint16_t>(netgame::bit_reader_read(&reader, board.def_bits));
        if (netgame::bit_reader_overrun(&reader))
            return false;
        if (relative < 0 || static_cast<uint32_t>(relative) >= board.slots.per_player)
            return false;
        const auto unit = seat.pool_base + static_cast<uint32_t>(relative);
        const netgame::MovementClass layout = movement_of(board, def);
        if (unit < board.units.size() && board.units[unit].type != def) {
            netgame::BitReader ahead = reader;
            netgame::UnitDelta skipped{};
            if (netgame::read_unit_delta(&ahead, layout, &skipped) != netgame::WireError::ok)
                return false;
            Slot& slot = board.units[unit];
            end_tracked(slot);
            slot.live = def != 0;
            slot.type = def;
            slot.owner = seat.slot;
            slot.build_remaining = 1.f;
        }
        // A building has no delta. Naming one stops the record, as playback does.
        if (layout == netgame::MovementClass::none)
            return false;
        netgame::UnitDelta delta{};
        if (netgame::read_unit_delta(&reader, layout, &delta) != netgame::WireError::ok)
            return false;
        index = static_cast<uint16_t>(
            netgame::bit_reader_read(&reader, netgame::unit_state_unit_index_bits)
        );
    }
    if (netgame::bit_reader_overrun(&reader))
        return false;
    if (!netgame::bit_reader_read_bit(&reader))
        return !netgame::bit_reader_overrun(&reader);
    return apply_full_record(board, seat, reader, sender_tick);
}

void apply_record(
    Board& board, uint32_t from_id, uint32_t tick, const uint8_t* bytes, std::size_t size
) {
    if (bytes == nullptr || size == 0)
        return;
    const Seat* seat = seat_by_id(board.slots, from_id);
    if (seat == nullptr || !seat->has_range)
        return;
    const auto type = bytes[0];
    if (type == static_cast<uint8_t>(netgame::RecordType::unit_created)) {
        netgame::UnitCreatedRecord created{};
        if (netgame::decode_record(bytes, size, &created) != netgame::WireError::ok)
            return;
        if (created.unit_index == 0 || created.unit_index >= board.slots.pool_count)
            return;
        if (created.unit_def_index == 0 || created.unit_def_index >= board.table.size())
            return;
        Slot& slot = board.units[created.unit_index];
        const bool repeats = slot.live && slot.type == created.unit_def_index &&
                             slot.owner == seat->slot && slot.x == created.position[0] &&
                             slot.z == created.position[2];
        if (repeats)
            return;
        open_build(
            board,
            slot,
            tick,
            created.unit_index,
            *seat,
            created.unit_def_index,
            created.position[0],
            created.position[2]
        );
        return;
    }
    if (type == static_cast<uint8_t>(netgame::RecordType::builder_link)) {
        netgame::BuilderLinkRecord link{};
        if (netgame::decode_record(bytes, size, &link) != netgame::WireError::ok)
            return;
        if (link.subject_unit_index == 0 || link.subject_unit_index >= board.units.size())
            return;
        Slot& subject = board.units[link.subject_unit_index];
        if (subject.live && !subject.builder_set && subject.line != no_line) {
            subject.builder = link.source_unit_index;
            subject.builder_set = true;
            board.builds[subject.line].builder = link.source_unit_index;
        }
        const bool source_live =
            link.source_unit_index < board.units.size() && board.units[link.source_unit_index].live;
        if (subject.live && source_live) {
            // A feature is removed as it is finished. The export writes killed
            // that tick and no finished line, so this build stays unfinished.
            if (removed_on_finish(board, subject.type)) {
                subject.live = false;
                subject.type = 0;
                subject.arrived = false;
            } else {
                subject.build_remaining = 0.f;
            }
        }
        return;
    }
    if (type == static_cast<uint8_t>(netgame::RecordType::unit_killed)) {
        netgame::UnitKilledRecord killed{};
        if (netgame::decode_record(bytes, size, &killed) != netgame::WireError::ok)
            return;
        if (killed.unit_index == 0 || killed.unit_index >= board.units.size())
            return;
        Slot& slot = board.units[killed.unit_index];
        slot.live = false;
        slot.type = 0;
        slot.arrived = false;
        return;
    }
    if (type == static_cast<uint8_t>(netgame::RecordType::unit_state))
        (void)apply_unit_state(board, *seat, bytes, size);
}

void fill_header(const tad::Demo& demo, BuildReport& report) {
    report.map = present::decode_game_text(demo.map_name, false);
    report.players.reserve(demo.players.size());
    for (std::size_t index = 0; index < demo.players.size(); ++index) {
        const auto& player = demo.players[index];
        const RecordedPlayer recorded = demo_recorded_player(demo, player);
        const bool watcher = (recorded.info.options & OA_SETUP_OPTION_WATCHER) != 0;
        BuildPlayer line;
        line.slot = static_cast<uint8_t>(index);
        line.side = side_word(recorded.info.side, watcher);
        line.colour = recorded.info.color;
        line.name = present::decode_game_text(player.name, false);
        report.players.push_back(std::move(line));
    }
}

bool adopt_playback(Opened& opened, DemoPlayback& playback, std::string& refusal) {
    playback.file = std::move(opened.head);
    const auto parsed = tad::parse(playback.file);
    if (!parsed.ok()) {
        refusal = "demo parse failed at offset " + std::to_string(parsed.error->offset) + ": " +
                  parsed.error->message;
        return false;
    }
    playback.demo = std::move(*parsed.demo);
    playback.frame_count = std::numeric_limits<std::size_t>::max();
    playback.source = std::make_shared<PlaybackSource>();
    playback.source->uncounted = true;
    playback.source->packets_at = opened.packets_at;
    playback.source->held = std::move(opened.held);
    playback.source->path = std::move(opened.path);
    playback.source->origin = playback.source->held != nullptr ? PlaybackSource::Origin::held_tad
                                                               : PlaybackSource::Origin::file_tad;
    if (const tad::Sector* sector = tad::find_sector(playback.demo, tad::SectorType::limits))
        if (const std::optional<tad::RecordedLimits> limits = tad::decode_limits_sector(*sector))
            playback.limits = *limits;
    return true;
}

BuildReport walk_packets(Opened& opened, std::span<const BuildUnitType> unit_table) {
    BuildReport report;
    DemoPlayback playback;
    if (!adopt_playback(opened, playback, report.refusal))
        return report;
    fill_header(playback.demo, report);
    Board board;
    if (std::string why_not = bind_seats(playback.demo, board.slots); !why_not.empty()) {
        report.refusal = std::move(why_not);
        return report;
    }
    playback.sender_ids = board.slots.sender_ids;
    const TableJudgement judged = judge_table(playback, unit_table);
    if (!judged.refusal.empty()) {
        report.refusal = judged.refusal;
        report.table_mismatch = judged.mismatch;
        return report;
    }
    const auto bits =
        netgame::match::unit_def_id_bits_for_count(static_cast<uint32_t>(unit_table.size()));
    if (bits < 1 || bits > static_cast<int32_t>(netgame::unit_state_max_def_index_bits)) {
        report.refusal = "demo unit table does not fit a unit-state index";
        return report;
    }
    board.table = unit_table;
    board.def_bits = static_cast<unsigned>(bits);
    playback.unit_def_bits = board.def_bits;
    board.units.assign(board.slots.pool_count, {});

    const RouteBatchScan batches = scan_route_batches(playback);
    if (!batches.failure.empty()) {
        report.refusal = batches.failure;
        return report;
    }
    // Playback admits route batches only when the recording holds them, and
    // then takes its unit states from those records. This reader does not
    // apply that path, so a recording that has them is refused rather than
    // given finish ticks playback would not.
    if (recording_has_route_batches(batches.records)) {
        report.refusal = "route batches are not read as builds";
        return report;
    }

    auto layer = std::make_unique<netgame::match::PacketLayer>();
    netgame::match::packet_layer_create(layer.get());
    netgame::match::packet_layer_start(layer.get(), demo_transport(&playback));
    layer->receiver.wide_records = forms_for(playback.limits) == tad::RecordForms::wide;
    // Refused above when the recording holds route batches, so this read never applies them.
    layer->receiver.route_batches = false;

    const auto phase = static_cast<uint8_t>(netgame::match::NetPhase::in_game);
    uint32_t last_due = 0;
    uint32_t furthest_due = 0;
    while (true) {
        ++playback.tick;
        bool ended_pump = false;
        netgame::match::Packet packet{};
        while (netgame::match::packet_layer_receive(
            layer.get(), static_cast<int32_t>(playback.tick), &packet
        )) {
            if (packet.kind != netgame::match::PacketKind::record || packet.data == nullptr ||
                packet.size == 0)
                continue;
            const bool admitted = netgame::match::pump_admits_record(
                packet.data[0], phase, layer->receiver.route_batches
            );
            // A 0x08 start ends the pump: later records of this frame keep their stamps.
            if (admitted && netgame::match::record_ends_pump(packet.data[0])) {
                ended_pump = true;
                break;
            }
            if (!admitted)
                continue;
            apply_record(board, packet.from_id, playback.tick, packet.data, packet.size);
            last_due = std::max(last_due, playback.tick);
        }
        if (playback.source->pending) {
            const DemoFrame& waiting = *playback.source->pending;
            // Past an hour beyond the local tick, or beyond the highest due tick already seen.
            const uint32_t progress = std::max(playback.tick, furthest_due);
            const uint32_t allowed = tick_progress_allows(progress);
            if (waiting.due_tick > allowed) {
                report.refusal =
                    tick_refusal(playback.source->pending_offset, waiting.due_tick, allowed);
                report.builds.clear();
                return report;
            }
            furthest_due = std::max(furthest_due, waiting.due_tick);
        }
        note_tick(board, playback.tick);
        const PacketStop stop =
            playback.source->reader != nullptr ? playback.source->reader->stop() : PacketStop{};
        const std::string& failure = playback.source->failure;
        if (!failure.empty() && stop.fault != PacketFault::cut) {
            report.refusal = failure;
            report.builds.clear();
            return report;
        }
        if (ended_pump)
            continue;
        const bool waiting =
            playback.source->pending.has_value() || !netgame::match::packet_layer_idle(layer.get());
        if (!waiting && static_cast<int32_t>(playback.tick) >
                            static_cast<int32_t>(last_due) + netgame::record_hold_window_ticks)
            break;
    }
    report.builds = std::move(board.builds);
    if (playback.source->reader != nullptr) {
        report.length_ms = playback.source->reader->time_ms();
        const PacketStop stop = playback.source->reader->stop();
        if (stop.fault == PacketFault::cut) {
            report.truncated = true;
            report.truncated_at = stop.offset;
        }
    }
    return report;
}

BuildReport from_opened(Opened opened, std::span<const BuildUnitType> unit_table) {
    BuildReport report;
    if (!opened.ready) {
        report.refusal =
            opened.refusal.empty() ? not_a_recording(opened.name) : std::move(opened.refusal);
        return report;
    }
    return walk_packets(opened, unit_table);
}

Opened open_memory(std::span<const uint8_t> recording) {
    const auto held =
        std::make_shared<const std::vector<uint8_t>>(recording.begin(), recording.end());
    Opened opened = open_head(recording_bytes_from_memory(*held), {});
    opened.held = held;
    return opened;
}

Opened open_path(const std::filesystem::path& path) {
    const std::string name = oa::platform::path_to_utf8(path);
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::status(path, error);
    if (error || status.type() == std::filesystem::file_type::not_found ||
        status.type() == std::filesystem::file_type::none) {
        Opened opened;
        opened.name = name;
        const std::string reason = error ? error.message() : "No such file or directory";
        opened.refusal = "cannot open " + name + ": " + reason;
        return opened;
    }
    if (!std::filesystem::is_regular_file(status)) {
        Opened opened;
        opened.name = name;
        opened.refusal = not_a_recording(name);
        return opened;
    }
    std::unique_ptr<RecordingBytes> bytes;
    if (std::string why_not = recording_bytes_from_file(path, bytes); !why_not.empty()) {
        Opened opened;
        opened.name = name;
        opened.refusal = "cannot open " + name + ": " + why_not;
        return opened;
    }
    Opened opened = open_head(std::move(bytes), name);
    opened.path = path;
    return opened;
}

void append_number(std::string& out, uint64_t value) {
    out += std::to_string(value);
}

void append_signed(std::string& out, int32_t value) {
    out += std::to_string(value);
}

void append_build_fields(std::string& line, const BuildLine& build) {
    line += ",\"start\":";
    append_number(line, build.start_tick);
    line += ",\"finish\":";
    if (build.finish_tick)
        append_number(line, *build.finish_tick);
    else
        line += "null";
    line += ",\"player\":";
    append_number(line, build.player);
    line += ",\"unit\":";
    append_number(line, build.unit);
    line += ",\"builder\":";
    if (build.builder != 0)
        append_number(line, build.builder);
    else
        line += "null";
    line += ",\"type\":";
    formats::json::append_json_string(line, build.type);
    line += ",\"x\":";
    append_signed(line, build.x);
    line += ",\"z\":";
    append_signed(line, build.z);
}

} // namespace

RecordedUnitKeys demo_recorded_unit_keys(const std::filesystem::path& path) {
    RecordedUnitKeys keys;
    Opened opened = open_path(path);
    if (!opened.ready) {
        keys.refusal =
            opened.refusal.empty() ? not_a_recording(opened.name) : std::move(opened.refusal);
        return keys;
    }
    DemoPlayback playback;
    if (!adopt_playback(opened, playback, keys.refusal))
        return keys;
    const TableJudgement judged = judge_table(playback, {});
    keys.hashes = std::move(judged.hashes);
    keys.verdicts = judged.verdicts;
    if (!judged.mismatch)
        keys.refusal = judged.refusal;
    return keys;
}

BuildReport
demo_list_builds(std::span<const uint8_t> recording, std::span<const BuildUnitType> unit_table) {
    return from_opened(open_memory(recording), unit_table);
}

BuildReport
demo_list_builds(const std::filesystem::path& path, std::span<const BuildUnitType> unit_table) {
    return from_opened(open_path(path), unit_table);
}

std::string demo_builds_text(const BuildReport& report, bool as_json) {
    if (!report.refusal.empty())
        return {};
    if (as_json) {
        std::string text = "{\"kind\":\"header\",\"map\":";
        formats::json::append_json_string(text, report.map);
        text += ",\"length_ms\":";
        append_number(text, report.length_ms);
        text += ",\"players\":[";
        for (std::size_t index = 0; index < report.players.size(); ++index) {
            const BuildPlayer& player = report.players[index];
            if (index != 0)
                text += ',';
            text += "{\"slot\":";
            append_number(text, player.slot);
            text += ",\"side\":";
            formats::json::append_json_string(text, player.side);
            text += ",\"colour\":";
            append_number(text, player.colour);
            text += ",\"name\":";
            formats::json::append_json_string(text, player.name);
            text += '}';
        }
        text += "]}\n";
        for (const BuildLine& build : report.builds) {
            text += "{\"kind\":\"build\"";
            append_build_fields(text, build);
            text += "}\n";
        }
        if (report.truncated) {
            text += "{\"kind\":\"truncated\",\"offset\":";
            append_number(text, report.truncated_at);
            text += "}\n";
        }
        return text;
    }
    const bool header = !report.map.empty() || !report.players.empty() || report.length_ms != 0 ||
                        !report.builds.empty();
    std::string text;
    if (header) {
        text += "map ";
        text += report.map;
        text += "\nlength ";
        append_number(text, report.length_ms);
        text += " ms\n";
        for (const BuildPlayer& player : report.players) {
            text += "player ";
            append_number(text, player.slot);
            text += ' ';
            text += player.side;
            text += ' ';
            append_number(text, player.colour);
            text += ' ';
            text += player.name;
            text += '\n';
        }
        for (const BuildLine& build : report.builds) {
            text += "start ";
            append_number(text, build.start_tick);
            text += " finish ";
            if (build.finish_tick)
                append_number(text, *build.finish_tick);
            else
                text += '-';
            text += " player ";
            append_number(text, build.player);
            text += " unit ";
            append_number(text, build.unit);
            text += " builder ";
            if (build.builder != 0)
                append_number(text, build.builder);
            else
                text += '-';
            text += " type ";
            text += build.type;
            text += " x ";
            append_signed(text, build.x);
            text += " z ";
            append_signed(text, build.z);
            text += '\n';
        }
    }
    if (report.truncated)
        text += "truncated at offset " + std::to_string(report.truncated_at) + "\n";
    return text;
}

} // namespace oa::session::demo
