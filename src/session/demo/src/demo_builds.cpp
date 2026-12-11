// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builds read from a recording's own records. The packet layer stamps each
// record on the tick playback would apply it. Nothing here loads a map or
// starts a match.

#include "demo_source.hpp"

#include "oa/session/demo.hpp"

#include "oa/core/player_setup.h"
#include "oa/core/world.h"
#include "oa/data/enhanced_mode.hpp"
#include "oa/formats/json.hpp"
#include "oa/formats/tad.hpp"
#include "oa/netgame/dplay.hpp"
#include "oa/netgame/frame.hpp"
#include "oa/netgame/match/launch.hpp"
#include "oa/netgame/match/packet_layer.hpp"
#include "oa/netgame/network.hpp"
#include "oa/netgame/records.hpp"
#include "oa/netgame/replication/deltas.hpp"
#include "oa/netgame/unit_state.hpp"
#include "oa/ui/frontend_multiplayer/lobby.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace oa::session::demo {
namespace {

namespace tad = formats::tad;
namespace mode = data::enhanced_mode;

constexpr std::size_t reported_extra_names = 8;
constexpr std::size_t most_head_bytes =
    (2 + tad::limit::sectors + 2 * tad::limit::players + 1) * tad::limit::chunk_bytes;
constexpr uint32_t wire_unit_slots = 1u << 15;
constexpr uint32_t plain_unit_slots = 65535u;
constexpr std::size_t no_line = std::numeric_limits<std::size_t>::max();

uint16_t load_u16(const uint8_t* at) noexcept {
    return static_cast<uint16_t>(at[0] | (at[1] << 8));
}

void put_u32(uint8_t* out, uint32_t value) {
    out[0] = static_cast<uint8_t>(value);
    out[1] = static_cast<uint8_t>(value >> 8);
    out[2] = static_cast<uint8_t>(value >> 16);
    out[3] = static_cast<uint8_t>(value >> 24);
}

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

bool cut_message(std::string_view message) {
    return message.find("chunk runs past end of file") != std::string_view::npos ||
           message.find("missing chunk length") != std::string_view::npos;
}

uint64_t offset_in(std::string_view message) {
    constexpr std::string_view marker = "demo parse failed at offset ";
    if (!message.starts_with(marker))
        return 0;
    uint64_t value = 0;
    for (std::size_t index = marker.size();
         index < message.size() && message[index] >= '0' && message[index] <= '9';
         ++index)
        value = value * 10u + static_cast<uint64_t>(message[index] - '0');
    return value;
}

std::size_t packets_start(std::span<const uint8_t> bytes) {
    namespace layout = tad::layout;
    std::size_t at = 0;
    const auto chunk_at = [&bytes](std::size_t position) -> std::size_t {
        if (bytes.size() - position < layout::chunk_length_bytes)
            return 0;
        const std::size_t length = load_u16(bytes.data() + position);
        if (length < layout::chunk_length_bytes || length > bytes.size() - position)
            return 0;
        return length;
    };
    const std::size_t header = chunk_at(at);
    if (header < layout::chunk_length_bytes + layout::header_fixed_bytes)
        return 0;
    const std::size_t player_count =
        bytes[at + layout::chunk_length_bytes + layout::magic_bytes + 2];
    if (player_count > tad::limit::players)
        return 0;
    at += header;
    const std::size_t counted = chunk_at(at);
    if (counted != layout::chunk_length_bytes + layout::sector_count_bytes)
        return 0;
    const std::size_t sectors = static_cast<std::size_t>(load_u16(bytes.data() + at + 2)) |
                                (static_cast<std::size_t>(load_u16(bytes.data() + at + 4)) << 16);
    if (sectors > tad::limit::sectors)
        return 0;
    at += counted;
    for (std::size_t index = 0; index < sectors + player_count * 2 + 1; ++index) {
        const std::size_t length = chunk_at(at);
        if (length == 0)
            return 0;
        at += length;
    }
    return at;
}

struct Opened {
    std::vector<uint8_t> head{};
    std::vector<uint8_t> prefix{};
    std::unique_ptr<RecordingBytes> bytes{};
    tad::Demo demo{};
    uint64_t packets_at{};
    bool ready{};
    bool truncated{};
    uint64_t truncated_at{};
    std::string refusal{};
};

Opened open_recording(std::unique_ptr<RecordingBytes> source) {
    Opened opened;
    if (source == nullptr) {
        opened.refusal = "the recording cannot be opened";
        return opened;
    }
    opened.bytes = std::move(source);
    std::vector<uint8_t> prefix(most_head_bytes);
    std::size_t filled = 0;
    while (filled < most_head_bytes) {
        std::size_t got = 0;
        if (std::string why_not = opened.bytes->read(std::span(prefix).subspan(filled), got);
            !why_not.empty()) {
            opened.refusal = std::move(why_not);
            return opened;
        }
        if (got == 0)
            break;
        filled += got;
    }
    prefix.resize(filled);
    const std::size_t at = packets_start(prefix);
    if (at == 0) {
        const auto parsed = tad::parse(prefix);
        if (!parsed.ok() && parsed.error->code == tad::ErrorCode::truncated) {
            opened.truncated = true;
            opened.truncated_at = parsed.error->offset;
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
    opened.head.assign(prefix.begin(), prefix.begin() + static_cast<std::ptrdiff_t>(at));
    auto parsed = tad::parse(opened.head);
    if (!parsed.ok()) {
        if (parsed.error->code == tad::ErrorCode::truncated) {
            opened.truncated = true;
            opened.truncated_at = parsed.error->offset;
            return opened;
        }
        opened.refusal = "demo parse failed at offset " + std::to_string(parsed.error->offset) +
                         ": " + parsed.error->message;
        return opened;
    }
    opened.demo = std::move(*parsed.demo);
    opened.packets_at = at;
    opened.prefix = std::move(prefix);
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
    std::array<bool, sender_count> seen{};
    uint32_t highest = 0;
    slots.seats.clear();
    slots.sender_ids.fill(0);
    for (std::size_t index = 0; index < demo.players.size(); ++index) {
        const auto& player = demo.players[index];
        if (player.number == 0 || seen[player.number])
            return "demo player number " + std::to_string(player.number) +
                   " cannot address a transport";
        seen[player.number] = true;
        const RecordedPlayer recorded = demo_recorded_player(demo, player);
        const uint32_t id = recorded.from_status ? recorded.info.player_id : player.number;
        if (id == 0 || id >= netgame::match::no_player_id - 1)
            return "demo player " + std::to_string(player.number) + " has no usable id";
        for (const Seat& other : slots.seats)
            if (other.id == id)
                return "demo players share id " + std::to_string(id);
        Seat seat;
        seat.number = player.number;
        seat.slot = static_cast<uint8_t>(index);
        seat.id = id;
        seat.watcher = (recorded.info.options & OA_SETUP_OPTION_WATCHER) != 0;
        slots.seats.push_back(seat);
        slots.sender_ids[player.number] = id;
        highest = std::max(highest, id);
    }
    (void)highest;
    bool capacity = false;
    if (const tad::Sector* sector = tad::find_sector(demo, tad::SectorType::enhanced_mode)) {
        const std::optional<tad::RecordedEnhancedMode> saved =
            tad::decode_enhanced_mode_sector(*sector);
        if (!saved)
            return "demo playback: Enhanced Mode rules cannot be read";
        const std::optional<mode::FeatureSet> features =
            mode::features_from_sector_bits(saved->feature_bits);
        if (!features)
            return "demo playback: Enhanced Mode rules cannot be read";
        if (!features->empty() && !features->has(mode::Feature::capacity))
            return "demo playback: Enhanced Mode rules cannot be used";
        capacity = features->has(mode::Feature::capacity);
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

struct Keys {
    std::unordered_set<uint32_t> hashes{};
    bool verdicts{};
    std::string refusal{};
};

Keys unit_keys(const tad::Demo& demo) {
    Keys keys;
    auto room = std::make_unique<ui::frontend_multiplayer::Lobby>();
    ui::frontend_multiplayer::unit_sync_create(*room, false);
    int verdicts = 0;
    for (const auto bytes : tad::unit_check_records(demo)) {
        netgame::UnitDefHandshakeRecord record{};
        if (netgame::decode_record(bytes.data(), bytes.size(), &record) != netgame::WireError::ok)
            continue;
        if (record.subtype == static_cast<uint8_t>(netgame::HandshakeSubtype::verdict))
            ++verdicts;
        ui::frontend_multiplayer::unit_sync_receive(*room, bytes, 0);
    }
    if (verdicts != 0) {
        keys.verdicts = true;
        const auto& sync = room->sync;
        for (int32_t index = 0; index < sync.record_count; ++index) {
            const auto& record = sync.records[index];
            if (record.local != 0 && record.remote != 0)
                keys.hashes.insert(record.key);
        }
    } else {
        std::unordered_set<uint32_t> any_key;
        for (const auto bytes : tad::unit_check_records(demo)) {
            netgame::UnitDefHandshakeRecord record{};
            if (netgame::decode_record(bytes.data(), bytes.size(), &record) !=
                netgame::WireError::ok)
                continue;
            any_key.insert(record.key);
            if (record.subtype == static_cast<uint8_t>(netgame::HandshakeSubtype::def_checksum))
                keys.hashes.insert(record.key);
        }
        if (keys.hashes.empty())
            keys.hashes = std::move(any_key);
    }
    if (keys.hashes.empty())
        keys.refusal = "demo announces no unit definitions";
    return keys;
}

std::string
table_sentence(const Keys& recorded, std::span<const BuildUnitType> unit_table, bool& mismatch) {
    mismatch = false;
    const std::span<const BuildUnitType> local =
        unit_table.size() > 1 ? unit_table.subspan(1) : std::span<const BuildUnitType>{};
    std::unordered_set<uint32_t> have;
    have.reserve(local.size());
    for (const BuildUnitType& type : local)
        have.insert(type.fbi_hash);
    uint32_t matched = 0;
    for (const uint32_t key : recorded.hashes)
        if (have.contains(key))
            ++matched;
    const auto recorded_count = static_cast<uint32_t>(recorded.hashes.size());
    const auto missing = recorded_count - matched;
    std::vector<std::size_t> extra;
    for (std::size_t index = 0; index < local.size(); ++index)
        if (!recorded.hashes.contains(local[index].fbi_hash))
            extra.push_back(index);
    const bool identical = missing == 0 && extra.empty() && local.size() == recorded.hashes.size();
    if (identical)
        return {};
    mismatch = true;
    std::string line = "demo playback needs the recording's unit definitions: demo unit table: " +
                       std::to_string(recorded_count) + " recorded, " + std::to_string(matched) +
                       " matched, " + std::to_string(missing) + " missing, " +
                       std::to_string(extra.size()) + " extra here";
    for (std::size_t index = 0; index < extra.size() && index < reported_extra_names; ++index) {
        const BuildUnitType& type = local[extra[index]];
        const std::string name = type.name.empty() ? std::to_string(extra[index] + 1) : type.name;
        line += (index == 0 ? " (" : ", ") + name;
    }
    if (!extra.empty())
        line += extra.size() > reported_extra_names ? ", ...)" : ")";
    return line;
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

struct Stream {
    PacketReader* reader{};
    FrameMaking making{};
    unsigned def_bits{};
    tad::RecordForms forms{tad::RecordForms::narrow};
    PlaybackStats stats{};
    std::array<uint32_t, sender_count> sender_ids{};
    std::vector<uint8_t> scratch{};
    std::optional<std::vector<uint8_t>> pending{};
    uint32_t pending_from{};
    uint32_t pending_due{};
    bool ended{};
    bool truncated{};
    uint64_t truncated_at{};
    std::string refusal{};
    int32_t tick{};
    uint32_t last_due{};
    uint64_t length_ms{};
};

bool take_packet(Stream& stream) {
    if (stream.ended || stream.reader == nullptr)
        return false;
    for (;;) {
        tad::Packet packet{};
        bool ended = false;
        const std::string why_not = stream.reader->next(packet, ended);
        if (!why_not.empty()) {
            if (cut_message(why_not)) {
                stream.truncated = true;
                stream.truncated_at = offset_in(why_not);
                stream.ended = true;
                return false;
            }
            stream.refusal = why_not;
            stream.ended = true;
            return false;
        }
        if (ended) {
            stream.ended = true;
            return false;
        }
        stream.length_ms = packet.time_ms;
        if (stream.sender_ids[packet.sender] == 0) {
            ++stream.stats.unknown_senders;
            continue;
        }
        uint32_t last_tick = 0;
        const auto route_before = stream.stats.route_batch_records;
        const bool built = rebuild_frame(
            packet, stream.def_bits, stream.forms, &stream.scratch, &last_tick, &stream.stats
        );
        if (last_tick != 0)
            stream.making.due_tick = stream.stats.route_batch_records != route_before
                                         ? std::max(stream.making.due_tick, last_tick)
                                         : last_tick;
        if (!built) {
            ++stream.stats.empty_packets;
            continue;
        }
        auto& next = stream.making.sequence[packet.sender];
        put_u32(stream.scratch.data(), static_cast<uint32_t>(next));
        try {
            stream.pending = netgame::network::encode_frame(stream.scratch, false);
        } catch (const std::exception&) {
            ++stream.stats.bad_packets;
            continue;
        }
        stream.pending_from = stream.sender_ids[packet.sender];
        stream.pending_due = stream.making.due_tick;
        stream.last_due = std::max(stream.last_due, stream.making.due_tick);
        next = netgame::next_frame_sequence(next);
        return true;
    }
}

uint32_t
stream_receive(void* context, uint32_t* from, uint32_t* to, uint8_t* buffer, uint32_t* size) {
    auto& stream = *static_cast<Stream*>(context);
    for (;;) {
        if (!stream.pending && !take_packet(stream))
            return netgame::transport_result::no_messages;
        if (stream.pending_due > static_cast<uint32_t>(stream.tick))
            return netgame::transport_result::no_messages;
        const auto& datagram = *stream.pending;
        if (datagram.size() > *size) {
            ++stream.stats.frames_oversized;
            stream.pending.reset();
            continue;
        }
        std::memcpy(buffer, datagram.data(), datagram.size());
        *size = static_cast<uint32_t>(datagram.size());
        *from = stream.pending_from;
        *to = netgame::broadcast_destination_id;
        stream.pending.reset();
        ++stream.stats.frames_delivered;
        return netgame::transport_result::ok;
    }
}

uint32_t stream_send(void*, uint32_t, uint32_t, uint32_t, const uint8_t*, uint32_t) {
    return netgame::transport_result::ok;
}

void fill_header(const tad::Demo& demo, BuildReport& report) {
    report.map = demo.map_name;
    report.players.reserve(demo.players.size());
    for (std::size_t index = 0; index < demo.players.size(); ++index) {
        const auto& player = demo.players[index];
        const RecordedPlayer recorded = demo_recorded_player(demo, player);
        const bool watcher = (recorded.info.options & OA_SETUP_OPTION_WATCHER) != 0;
        BuildPlayer line;
        line.slot = static_cast<uint8_t>(index);
        line.side = side_word(recorded.info.side, watcher);
        line.colour = recorded.info.color;
        line.name = player.name;
        report.players.push_back(std::move(line));
    }
}

tad::RecordForms forms_of(const tad::Demo& demo) {
    if (const tad::Sector* sector = tad::find_sector(demo, tad::SectorType::limits)) {
        if (const std::optional<tad::RecordedLimits> limits = tad::decode_limits_sector(*sector))
            if (limits->weapon_types > tad::recorded_base_weapon_types)
                return tad::RecordForms::wide;
    }
    return tad::RecordForms::narrow;
}

BuildReport walk_packets(Opened& opened, std::span<const BuildUnitType> unit_table) {
    BuildReport report;
    fill_header(opened.demo, report);
    Board board;
    if (std::string why_not = bind_seats(opened.demo, board.slots); !why_not.empty()) {
        report.refusal = std::move(why_not);
        return report;
    }
    const Keys keys = unit_keys(opened.demo);
    if (!keys.refusal.empty()) {
        report.refusal = keys.refusal;
        return report;
    }
    bool mismatch = false;
    std::string sentence = table_sentence(keys, unit_table, mismatch);
    if (mismatch) {
        report.refusal = std::move(sentence);
        report.table_mismatch = true;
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
    board.units.assign(board.slots.pool_count, {});

    PacketReader reader(std::move(opened.bytes));
    reader.start_with(
        opened.packets_at,
        0,
        std::span(opened.prefix).subspan(static_cast<std::size_t>(opened.packets_at))
    );
    Stream stream;
    stream.reader = &reader;
    stream.making.sequence.fill(netgame::first_broadcast_frame_sequence);
    stream.def_bits = board.def_bits;
    stream.forms = forms_of(opened.demo);
    stream.sender_ids = board.slots.sender_ids;
    auto layer = std::make_unique<netgame::match::PacketLayer>();
    netgame::match::packet_layer_create(layer.get());
    const netgame::NetTransport transport{&stream, stream_send, stream_receive};
    netgame::match::packet_layer_start(layer.get(), transport);
    layer->receiver.wide_records = stream.forms == tad::RecordForms::wide;
    layer->receiver.route_batches = true;

    while (true) {
        ++stream.tick;
        netgame::match::Packet packet{};
        while (netgame::match::packet_layer_receive(layer.get(), stream.tick, &packet)) {
            if (packet.kind != netgame::match::PacketKind::record || packet.data == nullptr ||
                packet.size == 0)
                continue;
            std::vector<uint8_t> copy(packet.data, packet.data + packet.size);
            apply_record(
                board, packet.from_id, static_cast<uint32_t>(stream.tick), copy.data(), copy.size()
            );
        }
        note_tick(board, static_cast<uint32_t>(stream.tick));
        if (!stream.refusal.empty()) {
            report.refusal = stream.refusal;
            report.builds.clear();
            return report;
        }
        const bool waiting = stream.pending.has_value() || !stream.ended ||
                             !netgame::match::packet_layer_idle(layer.get());
        if (!waiting && stream.tick > static_cast<int32_t>(stream.last_due) +
                                          static_cast<int32_t>(netgame::record_hold_window_ticks))
            break;
    }
    report.builds = std::move(board.builds);
    report.length_ms = stream.length_ms;
    report.truncated = stream.truncated;
    report.truncated_at = stream.truncated_at;
    return report;
}

BuildReport from_opened(Opened opened, std::span<const BuildUnitType> unit_table) {
    BuildReport report;
    if (!opened.refusal.empty()) {
        report.refusal = std::move(opened.refusal);
        return report;
    }
    if (!opened.ready) {
        report.truncated = opened.truncated;
        report.truncated_at = opened.truncated_at;
        return report;
    }
    return walk_packets(opened, unit_table);
}

void append_number(std::string& out, uint64_t value) {
    out += std::to_string(value);
}

void append_signed(std::string& out, int32_t value) {
    out += std::to_string(value);
}

} // namespace

RecordedUnitKeys demo_recorded_unit_keys(std::span<const uint8_t> recording) {
    Opened opened = open_recording(recording_bytes_from_memory(recording));
    RecordedUnitKeys keys;
    if (!opened.refusal.empty()) {
        keys.refusal = std::move(opened.refusal);
        return keys;
    }
    if (!opened.ready) {
        keys.truncated = opened.truncated;
        keys.truncated_at = opened.truncated_at;
        return keys;
    }
    const Keys read = unit_keys(opened.demo);
    keys.hashes.assign(read.hashes.begin(), read.hashes.end());
    std::sort(keys.hashes.begin(), keys.hashes.end());
    keys.verdicts = read.verdicts;
    keys.refusal = read.refusal;
    return keys;
}

RecordedUnitKeys demo_recorded_unit_keys(const std::filesystem::path& path) {
    std::unique_ptr<RecordingBytes> bytes;
    RecordedUnitKeys keys;
    if (std::string why_not = recording_bytes_from_file(path, bytes); !why_not.empty()) {
        keys.refusal = std::move(why_not);
        return keys;
    }
    Opened opened = open_recording(std::move(bytes));
    if (!opened.refusal.empty()) {
        keys.refusal = std::move(opened.refusal);
        return keys;
    }
    if (!opened.ready) {
        keys.truncated = opened.truncated;
        keys.truncated_at = opened.truncated_at;
        return keys;
    }
    const Keys read = unit_keys(opened.demo);
    keys.hashes.assign(read.hashes.begin(), read.hashes.end());
    std::sort(keys.hashes.begin(), keys.hashes.end());
    keys.verdicts = read.verdicts;
    keys.refusal = read.refusal;
    return keys;
}

BuildReport
demo_list_builds(std::span<const uint8_t> recording, std::span<const BuildUnitType> unit_table) {
    return from_opened(open_recording(recording_bytes_from_memory(recording)), unit_table);
}

BuildReport
demo_list_builds(const std::filesystem::path& path, std::span<const BuildUnitType> unit_table) {
    std::unique_ptr<RecordingBytes> bytes;
    BuildReport report;
    if (std::string why_not = recording_bytes_from_file(path, bytes); !why_not.empty()) {
        report.refusal = std::move(why_not);
        return report;
    }
    return from_opened(open_recording(std::move(bytes)), unit_table);
}

std::string demo_builds_text(const BuildReport& report, bool as_json) {
    if (!report.refusal.empty())
        return {};
    if (as_json) {
        std::string line = "{\"map\":";
        formats::json::append_json_string(line, report.map);
        line += ",\"length_ms\":";
        append_number(line, report.length_ms);
        line += ",\"players\":[";
        for (std::size_t index = 0; index < report.players.size(); ++index) {
            const BuildPlayer& player = report.players[index];
            if (index != 0)
                line += ',';
            line += "{\"slot\":";
            append_number(line, player.slot);
            line += ",\"side\":";
            formats::json::append_json_string(line, player.side);
            line += ",\"colour\":";
            append_number(line, player.colour);
            line += ",\"name\":";
            formats::json::append_json_string(line, player.name);
            line += '}';
        }
        line += "],\"builds\":[";
        for (std::size_t index = 0; index < report.builds.size(); ++index) {
            const BuildLine& build = report.builds[index];
            if (index != 0)
                line += ',';
            line += "{\"start\":";
            append_number(line, build.start_tick);
            line += ",\"finish\":";
            if (build.finish_tick)
                append_number(line, *build.finish_tick);
            else
                line += "null";
            line += ",\"player\":";
            append_number(line, build.player);
            line += ",\"builder\":";
            if (build.builder != 0)
                append_number(line, build.builder);
            else
                line += "null";
            line += ",\"unit\":";
            append_number(line, build.unit);
            line += ",\"type\":";
            formats::json::append_json_string(line, build.type);
            line += ",\"x\":";
            append_signed(line, build.x);
            line += ",\"z\":";
            append_signed(line, build.z);
            line += '}';
        }
        line += "],\"truncated\":";
        if (report.truncated)
            append_number(line, report.truncated_at);
        else
            line += "null";
        line += '}';
        if (report.truncated)
            line += "\ntruncated at offset " + std::to_string(report.truncated_at);
        line += '\n';
        return line;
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
