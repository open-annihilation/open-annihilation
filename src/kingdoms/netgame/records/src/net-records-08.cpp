// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/records.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/netgame/match_records/unit_stream.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace oa::kingdoms::netgame::records {
namespace {
namespace match = oa::netgame::match_records;
namespace bytes = oa::base::bytes;
namespace net = oa::netgame;

constexpr match::SeatRules seat_rules{0, 1, 2, 4, UINT32_MAX};
constexpr uint8_t remote_status = 3;
constexpr int32_t network_mission = 3;
constexpr uint8_t name_type = 0x2d;
constexpr uint8_t state_type = 0x2c;
constexpr uint32_t batch_size = 8;
constexpr uint32_t wait_ms = 200;
constexpr std::string_view separators = " \t\r\n";
constexpr size_t prefix = sizeof(UnitRecordHeader);
constexpr size_t checksum_size = sizeof(uint32_t);
constexpr unsigned half_word = 16;
constexpr uint32_t hash_mask = 0xffff0000u;

struct NameSeatAccess {
    static uint32_t id(const KingdomsPlayer& player) noexcept { return player.directplay_id; }

    static uint8_t status(const KingdomsPlayer& player) noexcept { return player.status; }
};

/// Requires a match service at the first use.
template <class T>
T required(T operation, const char* name) {
    if (!operation)
        not_implemented(name);
    return operation;
}

/// Tests the remote seat's participation in catalogue exchange.
bool participates(const UnitNameExchange& e, size_t i) {
    const auto& seat = e.session.game.players[i];
    return seat.occupied && seat.status == remote_status &&
           e.setup[i].role == OA_KINGDOMS_NET_ROLE_NAMES;
}

/// Resolves the seat's one-based catalogue slots.
std::span<const UnitName> catalogue(const UnitNameExchange& e, size_t seat) {
    const auto& slots = e.list.names[seat];
    if (!slots.names_begin)
        return {};
    return e.storage[seat].subspan(slots.names_begin - 1, slots.names_end - slots.names_begin);
}

/// Appends one name, reserving the supplied catalogue on first use.
void append_name(UnitNameList list, std::string_view name) {
    auto& slots = list.slots;
    if (!slots.names_begin) {
        slots.names_begin = 1;
        slots.names_end = 1;
        slots.names_capacity = static_cast<uint32_t>(list.storage.size()) + 1;
    }
    if (slots.names_end >= slots.names_capacity)
        not_implemented("unit name list full");
    auto& key = list.storage[slots.names_end - 1];
    name.copy(key.text, name.size());
    key.text[name.size()] = '\0';
    ++slots.names_end;
}

/// Folds the ASCII letters in a catalogue key.
char lower_letter(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

/// Finds a whole key without changing the spelling retained for checksums.
bool contains(std::span<const UnitName> names, std::string_view key) {
    for (const auto& name : names) {
        const std::string_view text{name.text};
        if (std::equal(text.begin(), text.end(), key.begin(), key.end(), [](char a, char b) {
                return lower_letter(a) == lower_letter(b);
            }))
            return true;
    }
    return false;
}

/// Writes the type and the size of a whole name record.
void name_header(std::span<uint8_t> record) {
    record.front() = name_type;
    bytes::store_le16(
        record.data() + offsetof(UnitRecordHeader, length), static_cast<uint16_t>(record.size())
    );
}

/// Directs a finish marker or checksum using the current delivery mode.
void reply(UnitNameExchange& e, size_t seat, std::span<const uint8_t> record) {
    const auto& hooks = e.session.hooks;
    required(hooks.directed, "net_send_directed")(
        hooks.context, e.list.local_id, e.session.game.players[seat].directplay_id, record
    );
}

/// Visits each nonempty word up to the first terminator.
template <class Visit>
bool visit_names(std::string_view text, Visit visit) {
    while (true) {
        const auto first = text.find_first_not_of(separators);
        if (first == text.npos)
            return true;
        text.remove_prefix(first);
        const auto word = text.substr(0, text.find_first_of(separators));
        if (word.size() >= sizeof(UnitName::text))
            return false;
        visit(word);
        text.remove_prefix(word.size());
    }
}
} // namespace

void net_init_unit_names(UnitNameExchange& e) {
    auto& list = e.list;
    list = {};
    if (e.mission.kind == network_mission) {
        const std::span<const KingdomsPlayer> players{
            e.session.game.players, OA_KINGDOMS_PLAYER_COUNT
        };
        list.local_id = match::first_id_with_status<KingdomsPlayer, NameSeatAccess>(
            players, seat_rules.status_local, seat_rules
        );
        list.local_seat = static_cast<uint32_t>(
            match::seat_index_of<KingdomsPlayer, NameSeatAccess>(players, list.local_id, seat_rules)
        );
        if (list.local_seat == players.size())
            not_implemented("local unit name seat");
    }
    const auto local = list.local_seat;
    required(e.hooks.filter, "net_filter_unit_names")(
        e.hooks.context, {e.storage[local], list.names[local]}
    );
    list.finished[local] = 1;
    list.checksum_ack[local] = 1;
    list.zero = 0;
}

void net_start_unit_names(UnitNameExchange& e) {
    if (!e.active) {
        net_init_unit_names(e);
        e.active = true;
    }
}

void net_stop_unit_names(UnitNameExchange& e) {
    e.list = {};
    e.active = false;
}

const char* net_pending_unit_name_player(const UnitNameExchange& e) {
    if (e.mission.kind == network_mission) {
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& player = e.session.game.players[i];
            if (((player.occupied && player.status == seat_rules.status_local) ||
                 participates(e, i)) &&
                !e.list.finished[i])
                return player.name;
        }
    }
    return nullptr;
}

bool net_unit_names_ready(const UnitNameExchange& e) {
    return !net_pending_unit_name_player(e);
}

const char* net_waiting_unit_name_player(const UnitNameExchange& e) {
    return e.active ? net_pending_unit_name_player(e) : nullptr;
}

uint32_t net_checksum_unit_names(const UnitNameExchange& e, uint8_t seat) {
    const auto names = catalogue(e, seat);
    uint32_t hash = 0;
    for (const auto& name : names)
        hash ^= formats::tdf::buffer_hash(
            reinterpret_cast<const uint8_t*>(name.text),
            static_cast<int32_t>(std::strlen(name.text))
        );
    return ((hash ^ (hash << half_word)) & hash_mask) | static_cast<uint32_t>(names.size());
}

void net_send_unit_name_list(UnitNameExchange& e) {
    if (e.mission.kind != network_mission)
        return;
    bool pending = false;
    auto& list = e.list;
    for (size_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        if (!participates(e, seat))
            continue;
        if (!list.checksum_ack[seat]) {
            pending = true;
        } else {
            std::array<uint8_t, prefix> finish{};
            name_header(finish);
            reply(e, seat, finish);
        }
    }
    if (!pending)
        return;
    const auto names = catalogue(e, list.local_seat);
    if (list.zero >= names.size())
        list.zero = 0;
    uint32_t cursor = list.zero;
    const uint32_t stop = cursor + batch_size;
    // Each terminated key leaves room for its leading space. One zero closes the batch.
    std::array<uint8_t, prefix + batch_size * sizeof(UnitName) + 1> buffer{};
    size_t used = prefix;
    while (cursor < names.size() && cursor < stop) {
        buffer[used++] = ' ';
        const std::string_view key{names[cursor++].text};
        std::memcpy(buffer.data() + used, key.data(), key.size());
        used += key.size();
    }
    auto record = std::span(buffer).first(used + 1);
    name_header(record);
    if (net_broadcast_record(e.session, list.local_id, record))
        list.zero = cursor;
}

void net_match_watcher_names(UnitNameExchange& e, UnitNameList output) {
    while (!net_unit_names_ready(e))
        required(e.hooks.wait, "wait for unit names")(e.hooks.context, wait_ms);
    for (const auto& name : catalogue(e, e.list.local_seat)) {
        bool common = true;
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            if (i != e.list.local_seat && participates(e, i) &&
                !contains(catalogue(e, i), name.text)) {
                common = false;
                break;
            }
        }
        if (common)
            append_name(output, name.text);
    }
}

bool net_handle_unit_name_list(
    UnitNameExchange& e, uint8_t seat, std::span<const uint8_t> payload
) {
    if (seat >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    auto& list = e.list;
    if (payload.empty()) {
        list.finished[seat] = 1;
    } else if (payload.size() == checksum_size) {
        if (!list.checksum_ack[seat] &&
            bytes::load_le32(payload.data()) ==
                net_checksum_unit_names(e, static_cast<uint8_t>(list.local_seat)))
            list.checksum_ack[seat] = 1;
    } else {
        const std::string_view text{reinterpret_cast<const char*>(payload.data()), payload.size()};
        const auto end = text.find('\0');
        if (end == text.npos || !visit_names(text.substr(0, end), [](std::string_view) {}))
            return false;
        visit_names(text.substr(0, end), [&](std::string_view word) {
            if (!contains(catalogue(e, seat), word))
                append_name({e.storage[seat], list.names[seat]}, word);
        });
        std::array<uint8_t, prefix + checksum_size> record{};
        name_header(record);
        bytes::store_le32(record.data() + prefix, net_checksum_unit_names(e, seat));
        reply(e, seat, record);
    }
    return true;
}

bool net_accept_unit_name_list(UnitNameExchange& e, std::span<const uint8_t> record, uint8_t seat) {
    if (seat >= OA_KINGDOMS_PLAYER_COUNT || record.size() < prefix || record.front() != name_type ||
        bytes::load_le16(record.data() + offsetof(UnitRecordHeader, length)) != record.size())
        return false;
    net_start_unit_names(e);
    return net_handle_unit_name_list(e, seat, record.subspan(prefix));
}

namespace {
constexpr unsigned octet = 8, short_bits = 16, word_bits = 32;
constexpr unsigned layer_bits = 2, carrier_bits = 15, level_bits = 4;
constexpr uint16_t on_road = 0x0800, in_water = 0x1000;
constexpr double fixed_scale = 65536.0;
constexpr double build_scale = -254.0;
constexpr uint32_t candidate_period = 6;
constexpr size_t delta_threshold = 96;
constexpr uint16_t end_deltas = UINT16_MAX;

/// Encodes the speed limit relative to maximum velocity, in the unit spread scale.
int32_t speed_code(int32_t limit, int32_t maximum) {
    const double speed = static_cast<double>(limit) / fixed_scale;
    const double top = static_cast<double>(maximum) / fixed_scale;
    return sim::core::units::unscale_spread(
        base::game_math::truncate_low32((speed / top) * fixed_scale)
    );
}

/// Reserves zero for completed construction and unordered values.
uint32_t build_code(float remaining) {
    if (!(remaining > 0 || remaining < 0))
        return 0;
    return 1u - static_cast<uint32_t>(base::game_math::truncate_low32(remaining * build_scale));
}

/// Finds the next occupied unit, wrapping after the last slot of the inclusive window.
bool advance_candidate(sim::map::UnitWindow units, int32_t& cursor) {
    const int32_t start = cursor;
    do {
        cursor = units.begin + cursor < units.end ? cursor + 1 : 0;
        if (units.begin[cursor].flags & OA_KINGDOMS_UNIT_ALIVE)
            return true;
    } while (cursor != start);
    return false;
}
} // namespace

void net_write_unit_full_state(
    net::BitWriter& writer,
    const KingdomsGame& game,
    const KingdomsUnit* unit,
    const sim::movement::UnitLinks& links,
    const UnitStateHooks& hooks
) {
    if (!unit || !(unit->flags & OA_KINGDOMS_UNIT_ALIVE)) {
        net::bit_writer_write(&writer, 0, game.type_id_bits);
        return;
    }
    net::bit_writer_write(&writer, unit->type_index, game.type_id_bits);
    const bool dying = (unit->flags & OA_KINGDOMS_UNIT_DYING) != 0;
    net::bit_writer_write_bit(&writer, dying);
    if (dying)
        return;
    net::bit_writer_write(&writer, unit->pos_x >> short_bits, short_bits);
    net::bit_writer_write(&writer, unit->pos_y >> short_bits, short_bits);
    net::bit_writer_write(&writer, unit->pos_z >> short_bits, short_bits);
    net::bit_writer_write(&writer, unit->heading >> octet, octet);
    net::bit_writer_write(&writer, unit->pitch >> octet, octet);
    net::bit_writer_write(&writer, unit->bank >> octet, octet);
    const auto maximum = required(links.definition, "unit definition")->max_velocity;
    if (maximum > 0)
        net::bit_writer_write(&writer, speed_code(unit->speed_limit, maximum), octet);
    net::bit_writer_write(&writer, unit->flags, layer_bits);
    net::bit_writer_write_bit(&writer, unit->carrier != 0);
    if (unit->carrier) {
        const auto& carrier = *required(links.carrier, "unit carrier");
        net::bit_writer_write(
            &writer, (carrier.flags & OA_KINGDOMS_UNIT_ALIVE) ? carrier.slot_index : 0, carrier_bits
        );
        net::bit_writer_write(&writer, unit->attach_piece, octet);
    }
    net::bit_writer_write(&writer, unit->health, short_bits);
    net::bit_writer_write(&writer, build_code(unit->build_remaining), octet);
    net::bit_writer_write(&writer, unit->activity, octet);
    const auto level = required(hooks.veteran_level, "veteran_level")(hooks.context, *unit);
    net::bit_writer_write(&writer, level, level_bits);
    if (!unit->motion)
        return;
    const auto& motion = *required(links.motion, "unit motion");
    net::bit_writer_write(&writer, motion.speed, word_bits);
    net::bit_writer_write(&writer, motion.along, word_bits);
    net::bit_writer_write(&writer, motion.cross, word_bits);
    net::bit_writer_write(&writer, motion.lateral, word_bits);
    net::bit_writer_write_bit(&writer, (motion.flags & on_road) != 0);
    net::bit_writer_write_bit(&writer, (motion.flags & in_water) != 0);
}

void net_send_unit_state(
    RecordSession& session,
    UnitStateCursors& cursors,
    KingdomsPlayer& player,
    const KingdomsMatchSettings& settings,
    sim::map::UnitWindow units,
    std::span<const sim::movement::UnitLinks> links,
    const UnitStateHooks& hooks
) {
    auto& game = session.game;
    std::array<uint8_t, net::unit_state_writer_words * net::bit_stream_word_bytes> buffer{};
    net::BitWriter writer{};
    net::bit_writer_init(&writer, buffer.data(), net::unit_state_writer_words);
    net::bit_writer_write(&writer, state_type, octet);
    net::bit_writer_write(&writer, 0, short_bits);
    net::bit_writer_write(&writer, game.sim_tick, word_bits);
    player.body_tick = game.sim_tick;
    auto& cursor = cursors.next[player.index];
    if (cursor < 0 || cursor > units.end - units.begin)
        cursor = 0;
    for (uint32_t i = 0; i < (player.unit_limit + candidate_period - 1) / candidate_period; ++i) {
        const auto& unit = units.begin[cursor];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.motion) {
            const auto& link = links[cursor];
            const auto& motion = *required(link.motion, "unit motion");
            if (required(hooks.changed, "navigator changed")(hooks.context, motion.navigator)) {
                // The seat's window starts at its first global slot.
                const auto base_slot = required(link.seat, "unit owner")->units_begin;
                net::bit_writer_write(&writer, unit.slot_index - base_slot, short_bits);
                net::bit_writer_write(&writer, unit.type_index, game.type_id_bits);
                required(hooks.write_delta, "write navigator delta")(
                    hooks.context, motion.navigator, writer
                );
                if (net::bit_writer_byte_length(&writer) >= delta_threshold)
                    break;
            }
        }
        if (!advance_candidate(units, cursor))
            break;
    }
    net::bit_writer_write(&writer, end_deltas, short_bits);
    const int32_t index = net::match_records::rotation_slot(game.sim_tick, settings.unit_modulus);
    net_write_unit_full_state(writer, game, units.begin + index, links[index], hooks);
    const auto length = net::bit_writer_byte_length(&writer);
    constexpr auto length_index = offsetof(UnitRecordHeader, length);
    net::bit_writer_patch_byte(&writer, length_index, static_cast<uint8_t>(length));
    net::bit_writer_patch_byte(&writer, length_index + 1, static_cast<uint8_t>(length >> octet));
    if (writer.error != net::WireError::ok)
        not_implemented("unit state buffer full");
    net_broadcast_record(session, player.directplay_id, std::span(buffer).first(length));
}

} // namespace oa::kingdoms::netgame::records
