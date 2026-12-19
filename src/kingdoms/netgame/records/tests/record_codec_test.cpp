// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Round-trips captured Kingdoms records through the product field codec.
// Every recording under the corpus is walked. Unit-name lists go through the
// product catalogue reader. The type-id width is the bit length of that
// catalogue count. Each plain unit-state body is read with the product
// full-unit reader, then written back with the product writer. Chat lines and
// player-setup blocks are sent again with the product senders. A recorded
// packet whose delta index is sixteen one-bits is applied the same way.

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/netgame/match_records/shaped.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace shared = oa::netgame::match_records;
namespace status = oa::kingdoms::netgame::match_status;
namespace records = oa::kingdoms::netgame::records;
namespace session = oa::kingdoms::sim::core::session;
namespace remote = oa::kingdoms::sim::core::remote;
namespace movement = oa::kingdoms::sim::movement;
namespace orders = oa::kingdoms::sim::orders;
namespace defs_units = oa::kingdoms::data::defs_units;
using oa::kingdoms::KingdomsShot;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsWeaponSlot;
using oa::netgame::WireError;

// Recorded writer case (state case 1): type width 8, tick 5, slot 210, owner base 211.
// Slot minus base is sixteen one-bits, which is also the end of the delta list.
constexpr uint8_t kWrapped[] = {
    0x2c,
    0x0e,
    0x00,
    0x05,
    0x00,
    0x00,
    0x00,
    0xff,
    0xff,
    0x2a,
    0xff,
    0xff,
    0x47,
    0x01,
};
constexpr uint32_t kWrappedWidth = 8;
constexpr uint32_t kWrappedTick = 5;
constexpr uint16_t kWrappedReadType = 0x2a;
constexpr unsigned kUnitState = 0x2c;
constexpr unsigned kUnitNames = 0x2d;
constexpr unsigned kChat = 0x05;
constexpr unsigned kSetup = 0x1e;
static_assert(offsetof(oa::kingdoms::KingdomsPlayerInfo, side) == 0x85);
static_assert(offsetof(oa::kingdoms::KingdomsPlayerInfo, block_after_copied_word) == 0x8a);
constexpr std::size_t kIndexAt = 7;
constexpr std::size_t kPayloadAt = 9;
// Both captured catalogues end at this many names. The width is the bit length of the count.
constexpr uint32_t kCatalogueCount = 33;
constexpr uint8_t kNameSeat = 1;
// The longer recording's chosen unit block. These captures do not carry a window field.
constexpr uint32_t kUnitBlock = 200;
// Athri Cay, the relay match. The product stores 1 + bit_width(tiles - 1).
constexpr int32_t kAthriTiles = 240;
constexpr int32_t kAthriCell = 16;
constexpr const char* kHostRelay = "513a65dedcef72-steve-out.rec.zst";
constexpr const char* kJoinRelay = "513a65dedcef72-second-out.rec.zst";

struct ApplyWorld;

bool same_word(std::string_view left, std::string_view right);

struct FieldLog {
    uint32_t width{};
    uint32_t value{};
};

struct Seen {
    int count[0x2f]{};
    int shaped{};
    int state_plain{};
    int state_delta{};
    int state_short{};
    int equal_payload{};
    int live{};
    int dead{};
    int length_diff{};
    int mismatch_at[48]{};
    int chat_ok{};
    int setup_ok{};
    int product_checked[0x2f]{};
    int fraction_nonzero{};
    int fraction_walked{};
    int shot_early{};
    int weapon_index_dropped{};
    int pause_high{};
    int class_equal{};
    int class_dying{};
    int class_build{};
    int class_speed{};
    int class_both{};
    int class_shape{};
    int class_empty{};
    int class_tail{};
    int class_other{};
    int speed_wrote{};
    int speed_missed{};
    int speed_absent{};
    int delta_filled{};
    int delta_entries{};
    int fly_deltas{};
    int ground_deltas{};
    int delta_stopped{};
    int delta_stop_first{};
    bool have_side{};
    bool have_team{};
    bool side_same{true};
    bool team_same{true};
    uint8_t side0{};
    uint8_t team0{};
    uint32_t tick_lo{UINT32_MAX};
    uint32_t tick_hi{};

    struct Delta {
        uint32_t index{};
        uint32_t type{};
    };

    Delta deltas[8]{};
    int delta_n{};
};

struct ReadLog {
    int delta{};
    int ground{};
    int flyer{};
    int full{};
    int reads{};
    int bits{};
    uint32_t first_width{};
    uint32_t first_value{};
    int dying_bit{-1};
    bool capture{};
    bool fitted{};
    bool plain{};
    KingdomsUnit* unit{};
    uint32_t veteran{};
    uint32_t positions[3]{};
    int position_count{};
    FieldLog fields[32]{};
    int field_count{};
    ApplyWorld* world{};
    Seen* seen{};
};

struct TypeRow {
    int32_t max_velocity{};
    bool motion{};
    bool fly{};
    bool known{};
};

struct ApplyWorld {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game =
        std::make_unique<oa::kingdoms::KingdomsGame>();
    // Slot 1 is the unit under test. Further slots exist so a carried unit in an
    // in-play body is still alive: the reader stops when that slot is empty.
    std::vector<KingdomsUnit> units;
    std::vector<oa::kingdoms::KingdomsUnitDef> defs;
    std::vector<TypeRow> rows;
    bool apply_deltas{};
    movement::Motion motion{};
    oa::kingdoms::sim::core::units::UnitEnv env{};
    oa::kingdoms::KingdomsMatchSettings settings{};
    oa::kingdoms::KingdomsPlayer* sender = &game->players[0];

    explicit ApplyWorld(int32_t def_count = 2, int32_t unit_slots = 2)
        : units(static_cast<std::size_t>(unit_slots)), defs(static_cast<std::size_t>(def_count)) {
        game->unit_def_count = def_count;
        game->type_id_bits = kWrappedWidth;
        sender->occupied = 1;
        sender->units_begin = 1;
        sender->units_end = 1;
        env.game = game.get();
        env.units = units.data();
        env.unit_count = unit_slots;
        env.defs = defs.data();
        env.def_count = def_count;
        settings.unit_modulus = 1;
        if (unit_slots > 2) {
            for (int32_t slot = 2; slot < unit_slots; ++slot)
                units[static_cast<std::size_t>(slot)].flags = OA_KINGDOMS_UNIT_ALIVE;
        }
    }
};

struct CursorSource {
    oa::netgame::BitReader* reader{};
    ReadLog* log{};
};

// Cell of one axis when the footprint is already on the unit. The move keeps
// the cell when this matches, and does not ask the footprint hooks.
int16_t placed_cell(int32_t position, int16_t footprint) {
    const uint32_t scaled = static_cast<uint32_t>(static_cast<int32_t>(footprint)) << 19;
    const uint32_t sum = static_cast<uint32_t>(position) - scaled + 0x80000u;
    return static_cast<int16_t>(static_cast<int32_t>(sum) >> 20);
}

void remember_field(ReadLog& log, uint32_t width, uint32_t value) {
    if (log.field_count < static_cast<int>(std::size(log.fields)))
        log.fields[log.field_count++] = {width, value};
}

remote::BitCursor open_cursor(CursorSource& source) {
    return {
        .stream = &source,
        .single_bit = [](void* raw) {
            auto& source = *static_cast<CursorSource*>(raw);
            const auto bit = oa::netgame::bit_reader_read_bit(source.reader) ? 1 : 0;
            if (source.log->dying_bit < 0)
                source.log->dying_bit = bit;
            remember_field(*source.log, 1, static_cast<uint32_t>(bit));
            ++source.log->bits;
            return static_cast<uint32_t>(bit);
        },
    };
}

uint32_t stream_field(void* context, remote::BitCursor& cursor, int32_t width) {
    auto& source = *static_cast<CursorSource*>(cursor.stream);
    auto& log = *source.log;
    const auto value = oa::netgame::bit_reader_read(source.reader, static_cast<unsigned>(width));
    if (log.reads == 0) {
        log.first_width = static_cast<uint32_t>(width);
        log.first_value = value;
    }
    if (log.capture && log.unit != nullptr) {
        if (log.reads == 0 && value != 0) {
            log.unit->flags |= OA_KINGDOMS_UNIT_ALIVE;
            log.unit->type_index = static_cast<uint16_t>(value);
            log.unit->def = value;
            if (value < log.world->rows.size()) {
                const auto& row = log.world->rows[value];
                log.unit->motion = row.motion ? 1 : 0;
            }
        }
        if (width == 16 && log.position_count < 3)
            log.positions[log.position_count++] = value;
        if (width == 2 && log.position_count == 3) {
            const auto x = static_cast<int32_t>(log.positions[0] << 16);
            const auto z = static_cast<int32_t>(log.positions[2] << 16);
            log.unit->cell[0] = placed_cell(x, 0);
            log.unit->cell[1] = placed_cell(z, 0);
            log.unit->flags = (log.unit->flags & ~3u) | (value & 3u);
        }
        if (width == 4)
            log.veteran = value;
    }
    remember_field(log, static_cast<uint32_t>(width), value);
    ++log.reads;
    (void)context;
    return value;
}

status::UnitStreamHooks wrapped_hooks(ReadLog& log) {
    status::UnitStreamHooks hooks{};
    hooks.context = &log;
    hooks.delta = [](void* context, KingdomsUnit&, oa::netgame::BitReader&) {
        ++static_cast<ReadLog*>(context)->delta;
    };
    hooks.ground = [](void* context, oa::netgame::BitReader&) {
        ++static_cast<ReadLog*>(context)->ground;
    };
    hooks.flyer = [](void* context, oa::netgame::BitReader&) {
        ++static_cast<ReadLog*>(context)->flyer;
    };
    hooks.release_flyer = [](void*) {};
    hooks.move = [](void*, KingdomsUnit&) {};
    hooks.settle = [](void*, KingdomsUnit&) {};
    hooks.full = [](void* context, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
        auto& log = *static_cast<ReadLog*>(context);
        ++log.full;
        CursorSource source{&reader, &log};
        auto cursor = open_cursor(source);
        session::ApplyHooks apply{};
        apply.context = &log;
        apply.read_bits = stream_field;
        apply.read_signed_bits = [](void*, remote::BitCursor& cursor, int32_t width) {
            return static_cast<int32_t>(stream_field(nullptr, cursor, width));
        };
        oa::kingdoms::sim::map::MapWorld map{};
        oa::kingdoms::sim::map::FootprintHooks footprints{};
        const auto flags = unit.flags;
        const auto type = unit.type_index;
        session::sim_apply_full_unit_state(log.world->env, cursor, unit, 4, map, footprints, apply);
        OA_CHECK(unit.flags == flags);
        OA_CHECK(unit.type_index == type);
    };
    return hooks;
}

// Record row 0x2C: the writer emits the unit's slot minus the owner's window
// start, and the reader treats sixteen one-bits as the end of the delta list.
// The product writer uses the seat's units_begin. The product reader stops on
// sixteen one-bits before it checks the window. Both sides match that row.
// A wrapped index happens only when a unit in the sender's window has an owner
// whose window starts above its slot.
void check_wrapped_index() {
    ApplyWorld world;
    ReadLog log{};
    log.world = &world;
    const auto flags = world.units[1].flags;
    const auto type = world.units[1].type_index;
    const auto error = status::net_apply_unit_state(
        world.env, world.sender, kWrapped, world.settings, wrapped_hooks(log)
    );
    OA_CHECK(error == WireError::ok);
    OA_CHECK(log.delta == 0);
    OA_CHECK(log.ground == 0);
    OA_CHECK(log.flyer == 0);
    OA_CHECK(log.full == 1);
    OA_CHECK(world.sender->body_tick == kWrappedTick);
    OA_CHECK(log.reads == 1);
    OA_CHECK(log.first_width == kWrappedWidth);
    OA_CHECK(log.first_value == kWrappedReadType);
    OA_CHECK(log.dying_bit == 1);
    OA_CHECK(world.units[1].flags == flags);
    OA_CHECK(world.units[1].type_index == type);

    oa::kingdoms::KingdomsUnit dying{};
    dying.flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_DYING;
    dying.type_index = kWrappedReadType;
    records::UnitStateHooks writer_hooks{};
    writer_hooks.veteran_level = [](void*, const KingdomsUnit&) { return 0; };
    std::array<uint8_t, 16> packed{};
    oa::netgame::BitWriter writer{};
    oa::netgame::bit_writer_init(&writer, packed.data(), packed.size() / 4);
    movement::UnitLinks links{};
    records::net_write_unit_full_state(writer, *world.game, &dying, links, writer_hooks);
    OA_CHECK(writer.error == WireError::ok);
    OA_CHECK(packed[0] == kWrapped[9]);
    OA_CHECK((packed[1] & 1u) == (kWrapped[10] & 1u));
}

template <class Record>
bool round_trip(std::span<const uint8_t> record) {
    if (record.empty() || record[0] != Record::type || record.size() > 0xffffu)
        return false;
    const auto length = static_cast<uint16_t>(record.size());
    Record body{};
    const auto visit = [](auto& visitor, auto& fields) { shared::visit_fields(visitor, fields); };
    if (shared::decode_shaped(record.data(), record.size(), Record::type, length, &body, visit) !=
        WireError::ok)
        return false;
    std::vector<uint8_t> out(record.size());
    std::size_t written = 0;
    if (shared::encode_shaped(
            body, Record::type, length, out.data(), out.size(), &written, visit
        ) != WireError::ok)
        return false;
    return written == record.size() && std::memcmp(out.data(), record.data(), record.size()) == 0;
}

void note_tick(Seen& seen, uint32_t tick) {
    if (tick < seen.tick_lo)
        seen.tick_lo = tick;
    if (tick > seen.tick_hi)
        seen.tick_hi = tick;
}

// Index and type only. The coordinate width is the map's, and these captures do not
// carry the map, so the blob is not applied.
void note_delta(std::span<const uint8_t> record, Seen& seen, uint32_t width, bool limit_block) {
    oa::netgame::BitReader reader{};
    oa::netgame::bit_reader_init(&reader, record.data(), record.size());
    (void)oa::netgame::bit_reader_read(&reader, 8);
    (void)oa::netgame::bit_reader_read(&reader, 16);
    (void)oa::netgame::bit_reader_read(&reader, 32);
    const auto index = oa::netgame::bit_reader_read(&reader, 16);
    OA_CHECK(index != 0xffffu);
    if (limit_block)
        OA_CHECK(index < kUnitBlock);
    const auto type = oa::netgame::bit_reader_read(&reader, width);
    OA_CHECK(!oa::netgame::bit_reader_overrun(&reader));
    if (seen.delta_n < static_cast<int>(std::size(seen.deltas))) {
        seen.deltas[seen.delta_n].index = index;
        seen.deltas[seen.delta_n].type = type;
    }
    ++seen.delta_n;
    ++seen.state_delta;
}

// The full-unit reader stores an 8-bit build fraction after health. Count a
// nonzero value when the field widths match the reader. A walk that does not
// match is skipped.
void note_fraction(ReadLog& log) {
    if (log.seen == nullptr || log.field_count < 2)
        return;
    if (log.fields[1].width != 1 || log.fields[1].value != 0)
        return;
    int at = 2;
    auto take = [&](uint32_t width) {
        if (at >= log.field_count || log.fields[at].width != width)
            return false;
        ++at;
        return true;
    };
    if (!take(16) || !take(16) || !take(16))
        return;
    if (!take(8) || !take(8) || !take(8) || !take(8))
        return;
    if (!take(2))
        return;
    if (at >= log.field_count || log.fields[at].width != 1)
        return;
    const bool carrier = log.fields[at].value != 0;
    ++at;
    if (carrier && (!take(15) || !take(8)))
        return;
    if (!take(16))
        return;
    if (at >= log.field_count || log.fields[at].width != 8)
        return;
    ++log.seen->fraction_walked;
    if (log.fields[at].value != 0)
        ++log.seen->fraction_nonzero;
}

struct BodyField {
    uint32_t width{};
    uint32_t value{};
    char kind{};
};

// Walk one full-unit body with the type's real velocity and motion. The walk
// stops on the dying bit, where the writer also stops.
bool walk_body(
    oa::netgame::BitReader& reader,
    uint32_t type_bits,
    const TypeRow& row,
    std::vector<BodyField>& out
) {
    auto take = [&](uint32_t width, char kind) {
        const auto value = oa::netgame::bit_reader_read(&reader, width);
        out.push_back({width, value, kind});
        return value;
    };
    const auto type_id = take(type_bits, 't');
    // An empty slot ends after the type id. The writer does the same.
    if (type_id == 0)
        return !oa::netgame::bit_reader_overrun(&reader);
    const auto dying = take(1, 'd');
    if (oa::netgame::bit_reader_overrun(&reader))
        return false;
    if (dying != 0)
        return true;
    for (int i = 0; i < 3; ++i)
        take(16, 'p');
    for (int i = 0; i < 3; ++i)
        take(8, 'a');
    if (row.max_velocity > 0)
        take(8, 's');
    take(2, 'f');
    const auto carrier = take(1, 'c');
    if (carrier != 0) {
        take(15, 'c');
        take(8, 'c');
    }
    take(16, 'h');
    take(8, 'b');
    take(8, 'y');
    take(4, 'v');
    if (row.motion) {
        for (int i = 0; i < 4; ++i)
            take(32, 'm');
        take(1, 'm');
        take(1, 'm');
    }
    return !oa::netgame::bit_reader_overrun(&reader);
}

void note_speed(
    Seen& seen, const std::vector<BodyField>& capture, const std::vector<BodyField>& written
) {
    const BodyField* left = nullptr;
    const BodyField* right = nullptr;
    for (const auto& field : capture)
        if (field.kind == 's')
            left = &field;
    for (const auto& field : written)
        if (field.kind == 's')
            right = &field;
    if (left == nullptr) {
        ++seen.speed_absent;
        return;
    }
    if (right != nullptr && left->value == right->value)
        ++seen.speed_wrote;
    else
        ++seen.speed_missed;
}

// Equal bytes pass. Anything else is one named cause: the dying tail, a build
// fraction that does not write back, the speed byte that does not survive the
// velocity scale, both of those, a body the definition does not frame, or some
// other field.
void classify_plain(
    Seen& seen,
    std::span<const uint8_t> payload,
    std::span<const uint8_t> written,
    uint32_t type_bits,
    const std::vector<TypeRow>& rows
) {
    if (payload.empty() || written.empty() || type_bits == 0 || type_bits > 16) {
        ++seen.class_other;
        return;
    }
    oa::netgame::BitReader probe{};
    oa::netgame::bit_reader_init(&probe, payload.data(), payload.size());
    const auto type_id = oa::netgame::bit_reader_read(&probe, type_bits);
    if (oa::netgame::bit_reader_overrun(&probe) || type_id >= rows.size() ||
        (type_id != 0 && !rows[type_id].known)) {
        ++seen.class_shape;
        return;
    }
    const auto& row = rows[type_id];
    std::vector<BodyField> captured;
    std::vector<BodyField> backed;
    oa::netgame::BitReader left{};
    oa::netgame::BitReader right{};
    oa::netgame::bit_reader_init(&left, payload.data(), payload.size());
    oa::netgame::bit_reader_init(&right, written.data(), written.size());
    const bool left_ok = walk_body(left, type_bits, row, captured);
    const bool right_ok = walk_body(right, type_bits, row, backed);
    const bool dying = !captured.empty() && captured[1].kind == 'd' && captured[1].value != 0;
    if (!left_ok || !right_ok) {
        ++seen.class_shape;
        return;
    }
    if (dying) {
        const bool prefix = captured.size() == backed.size() &&
                            std::equal(
                                captured.begin(),
                                captured.end(),
                                backed.begin(),
                                [](const BodyField& a, const BodyField& b) {
                                    return a.kind == b.kind && a.value == b.value;
                                }
                            );
        const bool same_size = payload.size() == written.size() &&
                               std::memcmp(payload.data(), written.data(), payload.size()) == 0;
        if (prefix && same_size)
            ++seen.class_equal;
        else if (prefix && payload.size() == written.size())
            ++seen.class_tail;
        else if (prefix && payload.size() > written.size())
            ++seen.class_dying;
        else
            ++seen.class_other;
        return;
    }
    const auto room = payload.size() * 8;
    const auto used = oa::netgame::bit_reader_bits_consumed(&left);
    if (used > room || room - used >= 8) {
        ++seen.class_shape;
        return;
    }
    note_speed(seen, captured, backed);
    const auto same_bytes = payload.size() == written.size() &&
                            std::memcmp(payload.data(), written.data(), payload.size()) == 0;
    if (same_bytes) {
        ++seen.class_equal;
        ++seen.equal_payload;
        return;
    }
    bool build = false;
    bool speed = false;
    bool other = false;
    if (captured.size() != backed.size()) {
        ++seen.class_shape;
        return;
    }
    for (std::size_t i = 0; i < captured.size(); ++i) {
        if (captured[i].kind != backed[i].kind) {
            other = true;
            continue;
        }
        if (captured[i].value == backed[i].value)
            continue;
        if (captured[i].kind == 'b')
            build = true;
        else if (captured[i].kind == 's')
            speed = true;
        else
            other = true;
    }
    if (other) {
        ++seen.class_other;
    } else if (build && speed)
        ++seen.class_both;
    else if (build)
        ++seen.class_build;
    else if (speed)
        ++seen.class_speed;
    else
        ++seen.class_tail;
    if (payload.size() != written.size())
        ++seen.length_diff;
}

void apply_captured_unit(void* context, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
    auto& log = *static_cast<ReadLog*>(context);
    ++log.full;
    const auto slot = unit.slot_index;
    unit = {};
    unit.slot_index = slot;
    log.unit = &unit;
    unit.footprint_x = 0;
    unit.footprint_z = 0;
    log.world->motion = {};
    CursorSource source{&reader, &log};
    auto cursor = open_cursor(source);
    session::ApplyHooks apply{};
    apply.context = &log;
    apply.read_bits = stream_field;
    apply.read_signed_bits = [](void*, remote::BitCursor& cursor, int32_t width) {
        return static_cast<int32_t>(stream_field(nullptr, cursor, width));
    };
    apply.clear_script_word = [](void*, KingdomsUnit&) {};
    // The reader compares the carrier and then asks this hook to store it.
    // The writer emits the 15-bit slot and the piece only when the link is set.
    apply.reparent = [](void* ctx, const session::CarryLink* link, uint32_t) {
        if (link == nullptr)
            return;
        auto& seen_log = *static_cast<ReadLog*>(ctx);
        if (seen_log.unit == nullptr)
            return;
        seen_log.unit->carrier = link->other;
        seen_log.unit->attach_piece = link->piece;
    };
    apply.motion_record = [](void* ctx, KingdomsUnit&) {
        return &static_cast<ReadLog*>(ctx)->world->motion;
    };
    apply.activity.context = &log;
    apply.activity.start_script = [](void*, uint32_t, const char*, int32_t, int32_t) {};
    apply.activity.walk_callbacks = [](void*, KingdomsUnit&, int32_t) {};
    apply.activity.send_notice =
        [](void*, uint32_t, const oa::kingdoms::sim::orders::ActivityNotice&) {};
    // Activity changes ask for a seat. The wire does not name one, and this
    // seat is empty so the notice is not sent.
    apply.activity.player_from_ref = [](void* ctx, uint32_t) {
        return &static_cast<ReadLog*>(ctx)->world->game->players[2];
    };
    oa::kingdoms::sim::map::MapWorld map{};
    oa::kingdoms::sim::map::FootprintHooks footprints{};
    session::sim_apply_full_unit_state(log.world->env, cursor, unit, 4, map, footprints, apply);
    // The reader returns on the dying bit and does not store it. The writer
    // stops only when the unit flag is set, which is what the capture has.
    if (log.dying_bit == 1)
        unit.flags |= OA_KINGDOMS_UNIT_DYING;

    const auto consumed = oa::netgame::bit_reader_bits_consumed(&reader);
    const auto room = reader.size * 8;
    // A dying unit stops after the dying bit. The rest of the body stays on the wire.
    const bool dying = log.dying_bit == 1;
    const bool inside = !oa::netgame::bit_reader_overrun(&reader) && consumed <= room &&
                        (dying || room - consumed < 8);
    log.fitted = inside;
    note_fraction(log);
    if (log.seen == nullptr)
        return;
    if (log.plain && log.first_value == 0 && reader.size >= kPayloadAt) {
        // The writer emits only the type id for a slot that is not alive.
        std::array<uint8_t, 8> packed{};
        oa::netgame::BitWriter empty_writer{};
        oa::netgame::bit_writer_init(&empty_writer, packed.data(), packed.size() / 4);
        records::UnitStateHooks empty_hooks{};
        empty_hooks.veteran_level = [](void*, const KingdomsUnit&) { return 0; };
        movement::UnitLinks empty_links{};
        records::net_write_unit_full_state(
            empty_writer, *log.world->game, &unit, empty_links, empty_hooks
        );
        const auto payload = reader.size - kPayloadAt;
        const auto written = oa::netgame::bit_writer_byte_length(&empty_writer);
        const auto* body = reader.base + kPayloadAt;
        const bool same = empty_writer.error == WireError::ok && written == payload &&
                          std::memcmp(body, packed.data(), payload) == 0;
        if (same)
            ++log.seen->class_equal;
        else
            ++log.seen->class_empty;
        return;
    }
    if (!log.plain) {
        if (inside)
            ++log.seen->delta_filled;
        return;
    }
    if (log.first_value == 0)
        ++log.seen->dead;
    else
        ++log.seen->live;
    if (!inside || reader.size < kPayloadAt) {
        ++log.seen->class_shape;
        return;
    }
    std::array<uint8_t, 64> packed{};
    oa::netgame::BitWriter writer{};
    oa::netgame::bit_writer_init(&writer, packed.data(), packed.size() / 4);
    records::UnitStateHooks writer_hooks{};
    writer_hooks.context = &log;
    writer_hooks.veteran_level = [](void* ctx, const KingdomsUnit&) {
        return static_cast<int32_t>(static_cast<ReadLog*>(ctx)->veteran);
    };
    movement::UnitLinks links{};
    KingdomsUnit carrier{};
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.type_index < log.world->defs.size()) {
        links.definition = &log.world->defs[unit.type_index];
        links.motion = &log.world->motion;
    }
    if (unit.carrier != 0) {
        carrier.flags = OA_KINGDOMS_UNIT_ALIVE;
        carrier.slot_index = static_cast<decltype(carrier.slot_index)>(unit.carrier);
        links.carrier = &carrier;
    }
    records::net_write_unit_full_state(writer, *log.world->game, &unit, links, writer_hooks);
    const auto payload = reader.size - kPayloadAt;
    const auto written = oa::netgame::bit_writer_byte_length(&writer);
    if (writer.error != WireError::ok || written > packed.size()) {
        ++log.seen->class_other;
        return;
    }
    classify_plain(
        *log.seen,
        {reader.base + kPayloadAt, payload},
        {packed.data(), written},
        log.world->game->type_id_bits,
        log.world->rows
    );
}

uint32_t read_stream_bits(void*, void* stream, int32_t count) {
    return oa::netgame::bit_reader_read(
        static_cast<oa::netgame::BitReader*>(stream), static_cast<unsigned>(count)
    );
}

void read_sliding_goal(void*, void* stream, void*) {
    orders::SeekGoal goal{};
    orders::PlacementHooks place{};
    place.read_bits = read_stream_bits;
    orders::seek_goal_unpack_free(goal, stream, place);
}

void read_flyer_delta(oa::netgame::BitReader& reader) {
    movement::RemoteFlyer flyer{};
    movement::NavigatorHooks nav{};
    nav.read_bits = [](void*, void* stream, int32_t count) {
        return static_cast<int32_t>(read_stream_bits(nullptr, stream, count));
    };
    nav.release_goal_link = [](void*, void*) {};
    nav.read_goal_b = read_sliding_goal;
    movement::GoalHooks goals{};
    goals.read_bits = read_stream_bits;
    goals.link_make = [](void*, movement::AirborneLink*, KingdomsUnit*, uint32_t) {};
    goals.link_unlink = [](void*, movement::AirborneLink*) {};
    goals.link_rebind = [](void*, movement::AirborneLink*, KingdomsUnit*) {};
    movement::path_read_remote_vtol(flyer, &reader, nav, goals);
}

void read_ground_delta(oa::netgame::BitReader& reader, const ApplyWorld& world) {
    movement::RemotePath path{};
    const remote::MapCoordBits widths{world.game->map_bits_x, world.game->map_bits_y};
    status::net_read_discarded_unit_delta(path, reader, widths);
}

status::UnitStreamHooks capture_hooks(ReadLog& log) {
    status::UnitStreamHooks hooks{};
    hooks.context = &log;
    hooks.delta = [](void* context, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
        auto& seen_log = *static_cast<ReadLog*>(context);
        ++seen_log.delta;
        const bool fly =
            unit.type_index < seen_log.world->defs.size() &&
            (seen_log.world->defs[unit.type_index].trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
        if (fly)
            read_flyer_delta(reader);
        else
            read_ground_delta(reader, *seen_log.world);
        if (seen_log.seen != nullptr) {
            ++seen_log.seen->delta_entries;
            if (fly)
                ++seen_log.seen->fly_deltas;
            else
                ++seen_log.seen->ground_deltas;
        }
    };
    hooks.ground = [](void* context, oa::netgame::BitReader& reader) {
        auto& seen_log = *static_cast<ReadLog*>(context);
        ++seen_log.ground;
        read_ground_delta(reader, *seen_log.world);
        if (seen_log.seen != nullptr) {
            ++seen_log.seen->delta_entries;
            ++seen_log.seen->ground_deltas;
        }
    };
    hooks.flyer = [](void* context, oa::netgame::BitReader& reader) {
        auto& seen_log = *static_cast<ReadLog*>(context);
        ++seen_log.flyer;
        read_flyer_delta(reader);
        if (seen_log.seen != nullptr) {
            ++seen_log.seen->delta_entries;
            ++seen_log.seen->fly_deltas;
        }
    };
    hooks.release_flyer = [](void*) {};
    hooks.move = [](void*, KingdomsUnit&) {};
    hooks.settle = [](void*, KingdomsUnit&) {};
    hooks.full = apply_captured_unit;
    return hooks;
}

// Readers exercised against captured bytes. 0x24 is named, not repeated here.
bool product_record(unsigned type) {
    switch (type) {
    case 0x02:
    case 0x06:
    case 0x08:
    case 0x09:
    case 0x0b:
    case 0x14:
    case 0x18:
    case 0x1c:
    case 0x1d:
    case 0x20:
    case 0x07:
    case 0x0d:
    case 0x0f:
    case 0x10:
    case 0x11:
    case 0x24:
    case 0x25:
    case 0x26:
    case kUnitNames:
        return true;
    default:
        return false;
    }
}

struct SentMatch {
    const uint8_t* want{};
    std::size_t size{};
    bool match{};
};

/// One local seat and one mirrored peer, reused for every captured send.
struct WireRig {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game =
        std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::KingdomsNetSession network{};
    std::array<oa::kingdoms::KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
    std::array<uint8_t, 512> packet{};
    oa::kingdoms::sim::core::units::UnitEnv world{};
    records::Session session{*game, network, world, info, packet};

    WireRig() {
        world.game = game.get();
        game->send_enable = OA_KINGDOMS_SEND_ENABLE;
        auto& local = game->players[0];
        local.occupied = 1;
        local.status = 1;
        local.index = 0;
        local.directplay_id = 1;
        auto& peer = game->players[1];
        peer.occupied = 1;
        peer.status = 3;
        peer.index = 1;
        peer.directplay_id = 2;
    }
};

WireRig& wire_rig() {
    static WireRig rig;
    return rig;
}

namespace combat = oa::kingdoms::sim::combat;
namespace pool = oa::kingdoms::sim::core::pool;
namespace units = oa::kingdoms::sim::core::units;

/// Bytes a product hook copied out of one captured record.
struct StoredProbe {
    const uint8_t* bytes{};
    std::size_t size{};
    bool once{true};
    bool got_hit{};
    bool got_spawn{};
    bool got_kill{};
    bool got_speed{};
    bool got_carry{};
    bool got_damage{};
    uint8_t hit[9]{};
    uint8_t spawn[31]{};
    uint8_t kill[11]{};
    uint8_t speed{};
    int32_t speed_send{};
    std::array<uint8_t, 64> directed{};
    std::size_t directed_n{};
    std::array<uint8_t, 8> sent{};
    std::size_t sent_n{};
};

StoredProbe*& current_probe() {
    static StoredProbe* probe = nullptr;
    return probe;
}

KingdomsUnit* capture_spawn(units::UnitEnv&, uint8_t, const units::UnitSpawnMessage& message) {
    auto* probe = current_probe();
    if (probe != nullptr) {
        std::memcpy(probe->spawn, &message, sizeof message);
        probe->got_spawn = true;
    }
    return nullptr;
}

void capture_kill(
    units::UnitEnv&, const pool::KillRecord& record, int32_t, const pool::DeathHooks&
) {
    auto* probe = current_probe();
    if (probe != nullptr) {
        std::memcpy(probe->kill, &record, sizeof record);
        probe->got_kill = true;
    }
}

std::size_t one_receive(
    void* context,
    std::span<uint8_t> buffer,
    oa::kingdoms::KingdomsNetSession&,
    records::SessionNotice&
) {
    auto& probe = *static_cast<StoredProbe*>(context);
    if (!probe.once || probe.size > buffer.size())
        return 0;
    probe.once = false;
    std::memcpy(buffer.data(), probe.bytes, probe.size);
    return probe.size;
}

uint32_t
grab_direct(void* context, uint32_t, uint32_t, std::span<const uint8_t> bytes, records::Delivery) {
    auto& probe = *static_cast<StoredProbe*>(context);
    probe.directed_n = std::min(bytes.size(), probe.directed.size());
    std::memcpy(probe.directed.data(), bytes.data(), probe.directed_n);
    return 1;
}

uint32_t grab_enqueue(void* context, uint32_t, std::span<const uint8_t> bytes) {
    auto& probe = *static_cast<StoredProbe*>(context);
    probe.sent_n = std::min(bytes.size(), probe.sent.size());
    std::memcpy(probe.sent.data(), bytes.data(), probe.sent_n);
    return 1;
}

struct PlayerRestore {
    oa::kingdoms::KingdomsGame& game;
    oa::kingdoms::KingdomsPlayer players[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    uint32_t loaded_ack[OA_KINGDOMS_ACK_COUNT]{};
    uint32_t roster_ack[OA_KINGDOMS_ACK_COUNT]{};
    int32_t phase{};
    uint8_t gate{};
    uint16_t pause{};

    explicit PlayerRestore(oa::kingdoms::KingdomsGame& source) : game(source) {
        std::memcpy(players, source.players, sizeof players);
        std::memcpy(loaded_ack, source.loaded_ack, sizeof loaded_ack);
        std::memcpy(roster_ack, source.roster_ack, sizeof roster_ack);
        phase = source.match_phase;
        gate = source.loaded_gate;
        pause = source.pause_bit;
    }

    ~PlayerRestore() {
        std::memcpy(game.players, players, sizeof players);
        std::memcpy(game.loaded_ack, loaded_ack, sizeof loaded_ack);
        std::memcpy(game.roster_ack, roster_ack, sizeof roster_ack);
        game.match_phase = phase;
        game.loaded_gate = gate;
        game.pause_bit = pause;
    }
};

void install_probe(records::Session& session, StoredProbe& probe) {
    auto& hooks = session.hooks;
    hooks.context = &probe;
    hooks.receive = one_receive;
    hooks.broadcast = [](void*, uint32_t, std::span<const uint8_t>, records::Delivery) {
        return 1u;
    };
    hooks.direct = grab_direct;
    hooks.flush = [](void*, int32_t) {};
    hooks.tick = [](void*) { return 0u; };
    hooks.seconds = [](void*) { return 0.0; };
    hooks.groups = [](void*) {};
    hooks.timeout = [](void*) {};
    hooks.spawn_unit = capture_spawn;
    hooks.kill = capture_kill;
    hooks.hit = [](void* context, const combat::HitRecord& hit) {
        auto& probe = *static_cast<StoredProbe*>(context);
        std::memcpy(probe.hit, &hit, sizeof hit);
        probe.got_hit = true;
    };
    hooks.speed = [](void* context, uint8_t value, int32_t send) {
        auto& probe = *static_cast<StoredProbe*>(context);
        probe.got_speed = true;
        probe.speed = value;
        probe.speed_send = send;
    };
    static pool::DeathHooks death{};
    session.death = &death;
}

bool same_word(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        const auto fold = [](char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        };
        if (fold(left[i]) != fold(right[i]))
            return false;
    }
    return true;
}

/// The name reader appends words and skips a repeated spelling. A 4-byte
/// checksum does not append. An empty payload marks the seat finished.
bool check_names(std::span<const uint8_t> record) {
    constexpr std::size_t header = 3;
    constexpr std::size_t name_slots = 256;
    if (record.size() < header || record[0] != kUnitNames)
        return false;
    auto& rig = wire_rig();
    records::RecordSession delivery{*rig.game};
    delivery.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) {
        return 0u;
    };
    units::MissionHeader mission{};
    mission.kind = 3;
    oa::kingdoms::KingdomsNetPlayerSetup setup[OA_KINGDOMS_PLAYER_COUNT]{};
    std::vector<std::array<records::UnitName, name_slots>> store(OA_KINGDOMS_PLAYER_COUNT);
    records::UnitNameExchange exchange{delivery, mission, std::span(setup).first<10>()};
    exchange.hooks.filter = [](void*, records::UnitNameList) {};
    for (std::size_t seat = 0; seat < store.size(); ++seat)
        exchange.storage[seat] = store[seat];
    const auto ok = records::net_accept_unit_name_list(exchange, record, kNameSeat);
    if (!ok)
        return false;
    const auto payload = record.subspan(header);
    const auto& slots = exchange.list.names[kNameSeat];
    const auto stored =
        slots.names_begin == 0 ? 0u : static_cast<std::size_t>(slots.names_end - slots.names_begin);
    if (payload.empty())
        return exchange.list.finished[kNameSeat] == 1 && stored == 0;
    if (payload.size() == 4)
        return stored == 0;
    std::string_view text(reinterpret_cast<const char*>(payload.data()), payload.size());
    const auto end = text.find('\0');
    if (end == text.npos)
        return false;
    text = text.substr(0, end);
    constexpr std::string_view separators = " \t\r\n";
    std::vector<std::string_view> unique;
    while (true) {
        const auto first = text.find_first_not_of(separators);
        if (first == text.npos)
            break;
        text.remove_prefix(first);
        const auto word = text.substr(0, text.find_first_of(separators));
        text.remove_prefix(word.size());
        bool repeated = false;
        for (const auto prior : unique)
            if (same_word(prior, word))
                repeated = true;
        if (!repeated)
            unique.push_back(word);
    }
    if (stored != unique.size() || slots.names_begin == 0)
        return false;
    const auto names = exchange.storage[kNameSeat].subspan(slots.names_begin - 1, stored);
    for (std::size_t i = 0; i < stored; ++i) {
        const std::string_view spelling(names[i].text);
        if (!same_word(spelling, unique[i]))
            return false;
    }
    return true;
}

struct ShotRig {
    std::vector<KingdomsUnit> units;
    std::array<oa::kingdoms::KingdomsUnitDef, 2> defs{};
    std::array<oa::kingdoms::KingdomsWeapon, 2> weapons{};
    combat::ShotPool pool{};
    combat::ShotEnv env{};

    ShotRig() {
        defs[1].weapon_1 = 1;
        defs[1].weapon_2 = 1;
        defs[1].weapon_3 = 1;
        env.definitions.items = defs.data();
        env.definitions.count = static_cast<int32_t>(defs.size());
        env.weapons.items = weapons.data();
        env.weapons.count = static_cast<int32_t>(weapons.size());
        env.pool = &pool;
        env.calls.on_spawn = [](void*,
                                oa::kingdoms::oa_ref32,
                                KingdomsShot&,
                                KingdomsUnit&,
                                oa::kingdoms::KingdomsWeaponSlot&) {};
    }
};

ShotRig& shot_rig() {
    static ShotRig rig;
    return rig;
}

int seat_for_id(oa::kingdoms::KingdomsGame& game, uint32_t id) {
    if (id == 0 || id == 1 || id == 2)
        return id == 0 ? -1 : static_cast<int>(id - 1);
    auto& seat = game.players[2];
    seat.directplay_id = id;
    seat.occupied = 1;
    seat.status = 3;
    seat.index = 2;
    return 2;
}

bool resend_speed(StoredProbe& probe, uint8_t value) {
    auto& rig = wire_rig();
    records::RecordSession delivery{*rig.game};
    delivery.queued = true;
    delivery.hooks.context = &probe;
    delivery.hooks.flush = [](void*, uint32_t) {};
    delivery.hooks.enqueue = grab_enqueue;
    probe.sent_n = 0;
    oa::kingdoms::sim::core::commands::GameSpeed speed{};
    speed.target = -1;
    records::SpeedHooks hooks{};
    hooks.online_speed_fixed = [](void*) { return false; };
    hooks.mission_kind = [](void*) { return 3; };
    hooks.lookup_text = [](void*, const char*) { return ""; };
    hooks.post_text = [](void*, const char*, uint32_t, uint32_t, uint8_t) {};
    records::net_send_speed(delivery, speed, value, true, hooks);
    return probe.sent_n == 3 && probe.sent[0] == 0x18 && probe.sent[1] == 1 &&
           probe.sent[2] == value;
}

bool resend_pause(StoredProbe& probe, uint8_t low_bit) {
    auto& rig = wire_rig();
    rig.game->pause_bit = low_bit == 0 ? OA_KINGDOMS_PAUSE_BIT : 0;
    records::RecordSession delivery{*rig.game};
    delivery.queued = true;
    delivery.hooks.context = &probe;
    delivery.hooks.flush = [](void*, uint32_t) {};
    delivery.hooks.enqueue = grab_enqueue;
    probe.sent_n = 0;
    records::net_broadcast_pause_toggle(delivery);
    return probe.sent_n == 3 && probe.sent[0] == 0x18 && probe.sent[1] == 0 &&
           probe.sent[2] == low_bit;
}

uint32_t
note_broadcast(void* context, uint32_t, std::span<const uint8_t> bytes, records::Delivery) {
    auto* sent = static_cast<SentMatch*>(context);
    if (bytes.size() == sent->size && std::memcmp(bytes.data(), sent->want, sent->size) == 0)
        sent->match = true;
    return 1;
}

bool resend_aim(std::span<const uint8_t> record) {
    if (record.size() != sizeof(records::wire::AimMessage) || record[0] != 0x0f)
        return false;
    auto& rig = wire_rig();
    KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.seat = 1;
    unit.slot_index = oa::netgame::load_u16(record.data() + 1);
    unit.heading = static_cast<uint16_t>(static_cast<uint16_t>(record[3]) << 8);
    unit.pitch = static_cast<uint16_t>(static_cast<uint16_t>(record[4]) << 8);
    SentMatch sent{record.data(), record.size(), false};
    rig.session.hooks.context = &sent;
    rig.session.hooks.broadcast = note_broadcast;
    records::net_send_aim(rig.session, unit, unit.heading, unit.pitch, record[5]);
    return sent.match;
}

bool resend_fire(std::span<const uint8_t> record) {
    if (record.size() != sizeof(records::wire::FireMessage) || record[0] != 0x10)
        return false;
    auto& rig = wire_rig();
    KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.seat = 1;
    unit.slot_index = oa::netgame::load_u16(record.data() + 1);
    SentMatch sent{record.data(), record.size(), false};
    rig.session.hooks.context = &sent;
    rig.session.hooks.broadcast = note_broadcast;
    records::net_send_fire(rig.session, unit, record[3]);
    return sent.match;
}

void capture_carry(
    const movement::CarryLinks&, const oa::kingdoms::KingdomsCarryRecord& record, uint32_t
) {
    auto* probe = current_probe();
    if (probe == nullptr || probe->size < sizeof record)
        return;
    probe->got_carry = std::memcmp(&record, probe->bytes, sizeof record) == 0;
}

void capture_damage(
    void* context,
    const oa::kingdoms::sim::map::MapPlot*,
    uint16_t x,
    uint16_t z,
    uint16_t amount,
    uint8_t kind
) {
    auto& probe = *static_cast<StoredProbe*>(context);
    if (probe.size < sizeof(records::wire::TileDamage))
        return;
    probe.got_damage = x == oa::netgame::load_u16(probe.bytes + 1) &&
                       z == oa::netgame::load_u16(probe.bytes + 3) &&
                       amount == oa::netgame::load_u16(probe.bytes + 5) && kind == probe.bytes[7];
}

/// Compare what the product reader keeps with the captured bytes. Senders that
/// rebuild a record from later state are checked only where they can emit the
/// same bytes.
bool check_product(std::span<const uint8_t> record, Seen& seen) {
    const auto type = record[0];
    if (type == 0x24)
        return true;
    if (type == 0x0f)
        return resend_aim(record);
    if (type == 0x10)
        return resend_fire(record);
    if (type == kUnitNames)
        return check_names(record);
    const auto expect = records::kingdoms_record_layout().length[type];
    if (expect != 0 && record.size() != expect)
        return false;
    auto& rig = wire_rig();
    PlayerRestore restore(*rig.game);
    StoredProbe probe{};
    probe.bytes = record.data();
    probe.size = record.size();
    install_probe(rig.session, probe);
    auto& game = *rig.game;
    const auto bits = records::kingdoms_record_layout().phase[type];
    game.match_phase = (bits & 2) != 0 ? 3 : 1;
    rig.network.receive_from = 2;
    rig.network.receive_to = 1;
    if (type == 0x14)
        game.loaded_gate = static_cast<uint8_t>(game.loaded_gate | OA_KINGDOMS_LOADED_GATE_BIT);
    if (type == 0x02 && oa::netgame::load_u32(record.data() + 1) != 0) {
        const auto id = oa::netgame::load_u32(record.data() + 1);
        game.players[0].directplay_id = id;
        rig.network.receive_to = id;
        if (game.players[1].directplay_id == id)
            game.players[1].directplay_id = id ^ 0x01000000u;
        rig.network.receive_from = game.players[1].directplay_id;
    }
    if (type == 0x0b) {
        auto& shots = shot_rig();
        shots.pool.count = 0;
        shots.env.game = rig.game.get();
        const auto shooter = oa::netgame::load_u16(record.data() + 9);
        const auto weapon_index = record[0x0d];
        if (shooter != 0 && weapon_index < 3) {
            if (shots.units.size() <= shooter)
                shots.units.resize(static_cast<std::size_t>(shooter) + 1);
            shots.env.units.begin = shots.units.data();
            shots.env.units.end = shots.units.data() + shots.units.size() - 1;
            auto& unit = shots.units[shooter];
            unit = {};
            unit.flags = OA_KINGDOMS_UNIT_ALIVE;
            unit.def = 1;
            for (auto& slot : unit.weapons) {
                slot.weapon = 1;
                slot.flags = 0;
            }
        }
        rig.world.shots = &shots.env;
    }
    if (type == 0x18 && record.size() >= 3 && record[1] == 0)
        game.pause_bit = 0xabc0;
    int roster_slot = -1;
    uint8_t roster_flags[OA_KINGDOMS_PLAYER_COUNT]{};
    bool roster_set[OA_KINGDOMS_PLAYER_COUNT]{};
    if (type == 0x1c && record.size() == sizeof(records::wire::RosterMessage)) {
        // Seat ids come only from the record. A synthetic id can equal a later
        // entry and then be overwritten, so the reader no longer finds it.
        for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
            game.players[seat] = {};
            game.players[seat].index = static_cast<uint8_t>(seat);
        }
        int used = 0;
        for (int entry = 0; entry < OA_KINGDOMS_PLAYER_COUNT; ++entry) {
            const auto id = oa::netgame::load_u32(record.data() + 1 + entry * 5);
            const auto flag = record[static_cast<std::size_t>(1 + entry * 5 + 4)];
            if (id == 0 || id == 0xffffffffu)
                continue;
            int slot = -1;
            for (int seat = 0; seat < used; ++seat) {
                if (game.players[seat].directplay_id == id) {
                    slot = seat;
                    break;
                }
            }
            if (slot < 0) {
                slot = used++;
                game.players[slot].directplay_id = id;
                game.players[slot].occupied = 1;
                game.players[slot].status = slot == 0 ? 1 : 3;
                game.players[slot].index = static_cast<uint8_t>(slot);
            }
            roster_set[slot] = true;
            roster_flags[slot] = flag;
        }
        if (used == 0) {
            game.players[0].occupied = 1;
            game.players[0].status = 1;
            game.players[0].index = 0;
            game.players[0].directplay_id = 1;
        }
        if (used < 2) {
            game.players[1].occupied = 1;
            game.players[1].status = 3;
            game.players[1].index = 1;
            game.players[1].directplay_id = 0x00fffff0u;
        }
        rig.network.receive_to = game.players[0].directplay_id;
        rig.network.receive_from = game.players[1].directplay_id;
    }
    if (type == 0x1d || type == 0x20)
        roster_slot = seat_for_id(game, oa::netgame::load_u32(record.data() + 1));
    if (type == 0x26)
        game.players[1].load_flag = 0x00f0;
    static movement::CarryLinks carry_links{};
    static std::vector<KingdomsUnit> activity_units;
    static orders::IssueOrderHooks activity_hooks{};
    activity_hooks.start_script = [](void*, uint32_t, const char*, int32_t, int32_t) {};
    activity_hooks.walk_callbacks = [](void*, KingdomsUnit&, int32_t) {};
    activity_hooks.send_notice = [](void*, uint32_t, const orders::ActivityNotice&) {};
    activity_hooks.player_from_ref = [](void*, oa::kingdoms::oa_ref32) {
        return &wire_rig().game->players[2];
    };
    KingdomsUnit* activity_unit = nullptr;
    if (type == 0x07) {
        rig.session.links = &carry_links;
        rig.session.hooks.carry = capture_carry;
    }
    if (type == 0x0d)
        rig.session.hooks.damage = capture_damage;
    if (type == 0x11 && record.size() == 4) {
        const auto slot = oa::netgame::load_u16(record.data() + 1);
        if (slot != 0) {
            if (activity_units.size() <= slot)
                activity_units.resize(static_cast<std::size_t>(slot) + 1);
            activity_unit = &activity_units[slot];
            *activity_unit = {};
            activity_unit->flags = OA_KINGDOMS_UNIT_ALIVE;
            activity_unit->slot_index = slot;
            rig.world.units = activity_units.data();
            rig.world.unit_count = static_cast<int32_t>(activity_units.size());
            rig.world.activity = &activity_hooks;
        }
    }
    current_probe() = &probe;
    records::net_dispatch_records(rig.session);
    current_probe() = nullptr;
    rig.world.shots = nullptr;
    rig.world.activity = nullptr;
    rig.session.links = nullptr;
    switch (type) {
    case 0x07:
        return probe.got_carry;
    case 0x0d:
        return probe.got_damage;
    case 0x11:
        if (record.size() != 4)
            return false;
        if (oa::netgame::load_u16(record.data() + 1) == 0)
            return true;
        return activity_unit != nullptr && activity_unit->activity == record[3];
    case 0x02: {
        const auto id = oa::netgame::load_u32(record.data() + 1);
        const auto time = oa::netgame::load_u32(record.data() + 5);
        if (id == 0) {
            return probe.directed_n == record.size() &&
                   oa::netgame::load_u32(probe.directed.data() + 1) == rig.network.receive_from &&
                   std::memcmp(probe.directed.data() + 5, record.data() + 5, 4) == 0;
        }
        const auto delta = static_cast<int32_t>(0u - time);
        return game.players[1].clock_delta == delta;
    }
    case 0x06:
        return probe.got_spawn && std::memcmp(probe.spawn, record.data(), sizeof probe.spawn) == 0;
    case 0x08:
        return probe.got_hit && std::memcmp(probe.hit, record.data(), sizeof probe.hit) == 0;
    case 0x09:
        return probe.got_kill && std::memcmp(probe.kill, record.data(), sizeof probe.kill) == 0;
    case 0x0b: {
        if (record.size() != sizeof(combat::ProjectileNotice))
            return false;
        const auto shooter = oa::netgame::load_u16(record.data() + 9);
        const auto weapon_index = record[0x0d];
        auto& shots = shot_rig();
        if (shooter == 0 || weapon_index >= 3) {
            ++seen.shot_early;
            return shots.pool.count == 0;
        }
        if (shots.pool.count != 1)
            return false;
        const auto x = static_cast<int16_t>(oa::netgame::load_u16(record.data() + 1));
        const auto y = static_cast<int16_t>(oa::netgame::load_u16(record.data() + 3));
        const auto z = static_cast<int16_t>(oa::netgame::load_u16(record.data() + 5));
        const auto& shot = shots.pool.shots[0];
        const auto aim_a = shots.units[shooter].weapons[weapon_index].aim_a;
        const auto aim_b = shots.units[shooter].weapons[weapon_index].aim_b;
        const auto slot_bits =
            static_cast<uint8_t>(shots.units[shooter].weapons[weapon_index].flags & 3u);
        if (slot_bits != weapon_index)
            ++seen.weapon_index_dropped;
        return shot.pos_a == (static_cast<int32_t>(x) << 16) &&
               shot.pos_b == (static_cast<int32_t>(y) << 16) &&
               shot.pos_c == (static_cast<int32_t>(z) << 16) &&
               aim_a == static_cast<uint16_t>(static_cast<uint16_t>(record[7]) << 8) &&
               aim_b == static_cast<uint16_t>(static_cast<uint16_t>(record[8]) << 8);
    }
    case 0x14: {
        if (game.loaded_ack[1] != 1)
            return false;
        for (int seat = 0; seat < OA_KINGDOMS_ACK_COUNT; ++seat)
            if (seat != 1 && game.loaded_ack[seat] != 0)
                return false;
        return true;
    }
    case 0x18: {
        if (record.size() != 3)
            return false;
        if (record[1] == 1)
            return probe.got_speed && probe.speed_send == 0 && probe.speed == record[2] &&
                   resend_speed(probe, record[2]);
        if (record[1] != 0)
            return false;
        const auto want = static_cast<uint8_t>(record[2] & 1u);
        if ((record[2] & ~1u) != 0)
            ++seen.pause_high;
        if (game.pause_bit != static_cast<uint16_t>(0xabc0u | want))
            return false;
        return resend_pause(probe, want);
    }
    case 0x1c:
        for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
            const auto flag = roster_set[seat] ? roster_flags[seat] : 0;
            if (game.players[seat].roster_flag != flag)
                return false;
        }
        return true;
    case 0x1d:
        if (roster_slot < 0) {
            for (int seat = 0; seat < OA_KINGDOMS_ACK_COUNT; ++seat)
                if (game.roster_ack[seat] != 0)
                    return false;
            return true;
        }
        if (game.roster_ack[roster_slot] != 1)
            return false;
        for (int seat = 0; seat < OA_KINGDOMS_ACK_COUNT; ++seat)
            if (seat != roster_slot && game.roster_ack[seat] != 0)
                return false;
        return true;
    case 0x20:
        if (record.size() < 6)
            return false;
        if (roster_slot < 0)
            return game.players[0].group == 0 && game.players[1].group == 0 &&
                   game.players[2].group == 0;
        return game.players[roster_slot].group == record[5];
    case 0x25:
        if (record.size() != 3)
            return false;
        return game.players[0].sync_flag[1] == (record[1] != 0 ? 1 : 0) &&
               game.players[0].sync_ack[1] == (record[1] != 0 && record[2] != 0 ? 1 : 0);
    case 0x26: {
        if (record.size() != 3)
            return false;
        const auto want = static_cast<uint16_t>(
            (0x00f0u & ~OA_KINGDOMS_LOAD_MARK) | (record[2] & OA_KINGDOMS_LOAD_MARK)
        );
        return game.players[1].load_state == record[1] && game.players[1].load_flag == want;
    }
    default:
        return false;
    }
}

uint32_t
note_sent(void* context, uint32_t, uint32_t, std::span<const uint8_t> bytes, records::Delivery) {
    auto* sent = static_cast<SentMatch*>(context);
    if (bytes.size() == sent->size && std::memcmp(bytes.data(), sent->want, sent->size) == 0)
        sent->match = true;
    return 1;
}

// The sender keeps every byte after the terminating zero.
bool resend_chat(std::span<const uint8_t> record) {
    const auto length = records::kingdoms_record_layout().length[kChat];
    if (record.size() != length || record[0] != kChat)
        return false;
    const auto* text = reinterpret_cast<const char*>(record.data() + 1);
    const auto* end = static_cast<const char*>(std::memchr(text, '\0', record.size() - 1));
    if (end == nullptr)
        return false;
    auto& rig = wire_rig();
    std::memcpy(rig.packet.data(), record.data(), record.size());
    SentMatch sent{record.data(), record.size(), false};
    rig.session.hooks.context = &sent;
    rig.session.hooks.direct = note_sent;
    const auto line = std::string_view(text, static_cast<std::size_t>(end - text));
    records::net_send_chat(rig.session, rig.game->players[1], line);
    return sent.match;
}

// The sender emits the stored block when the mirrored peer's checksum is stale.
bool resend_setup(std::span<const uint8_t> record, Seen& seen) {
    const auto length = records::kingdoms_record_layout().length[kSetup];
    if (record.size() != length || record[0] != kSetup ||
        record.size() != sizeof(records::wire::PlayerSetup))
        return false;
    auto& rig = wire_rig();
    rig.info = {};
    std::memcpy(&rig.info[0], record.data() + 1, sizeof rig.info[0]);
    rig.game->players[1].setup_checksums[0] = 0xffffffffu;
    SentMatch sent{record.data(), record.size(), false};
    rig.session.hooks.context = &sent;
    rig.session.hooks.direct = note_sent;
    records::net_send_player_setup(rig.session);
    if (!sent.match)
        return false;
    if (!seen.have_side) {
        seen.side0 = rig.info[0].side;
        seen.have_side = true;
    } else if (rig.info[0].side != seen.side0) {
        seen.side_same = false;
    }
    const auto team = rig.info[0].block_after_copied_word[0];
    if (!seen.have_team) {
        seen.team0 = team;
        seen.have_team = true;
    } else if (team != seen.team0) {
        seen.team_same = false;
    }
    return true;
}

int g_stream_errors = 0;
int g_width_fill[16]{};
int g_width_seen = 0;

// How many movement records reach the terminating index when the discarded
// delta layout is read at this coordinate width. Flyer records use another
// layout, so they stay in the miss count.
void note_width_reach(std::span<const uint8_t> record, uint32_t type_bits, int32_t def_count) {
    ++g_width_seen;
    auto axis = [](oa::netgame::BitReader& reader, int width) {
        if (oa::netgame::bit_reader_read_bit(&reader))
            (void)oa::netgame::bit_reader_read(&reader, 16);
        else
            (void)oa::netgame::bit_reader_read(&reader, static_cast<unsigned>(width));
    };
    for (int bits = 8; bits <= 12; ++bits) {
        oa::netgame::BitReader reader{};
        oa::netgame::bit_reader_init(&reader, record.data(), record.size());
        (void)oa::netgame::bit_reader_read(&reader, 8);
        (void)oa::netgame::bit_reader_read(&reader, 16);
        (void)oa::netgame::bit_reader_read(&reader, 32);
        bool term = false;
        for (int guard = 0; guard < 64; ++guard) {
            if (oa::netgame::bit_reader_overrun(&reader))
                break;
            const auto index = static_cast<int16_t>(oa::netgame::bit_reader_read(&reader, 16));
            if (oa::netgame::bit_reader_overrun(&reader))
                break;
            if (index == -1) {
                term = true;
                break;
            }
            if (index < 0 || static_cast<uint16_t>(index) >= kUnitBlock)
                break;
            const auto type = oa::netgame::bit_reader_read(&reader, type_bits);
            if (oa::netgame::bit_reader_overrun(&reader) || static_cast<int32_t>(type) >= def_count)
                break;
            (void)oa::netgame::bit_reader_read_bit(&reader);
            if (oa::netgame::bit_reader_read_bit(&reader))
                (void)oa::netgame::bit_reader_read(&reader, 32);
            const auto count = std::min(oa::netgame::bit_reader_read(&reader, 2), 3u);
            for (uint32_t point = 0; point < count; ++point) {
                axis(reader, bits);
                axis(reader, bits);
            }
            if (oa::netgame::bit_reader_read_bit(&reader))
                (void)oa::netgame::bit_reader_read(&reader, 8);
            if (oa::netgame::bit_reader_overrun(&reader))
                break;
        }
        if (term)
            ++g_width_fill[bits];
    }
}

void accept_state(
    std::span<const uint8_t> record, Seen& seen, ApplyWorld& world, bool limit_block
) {
    if (record.size() < kIndexAt + 2) {
        ++seen.state_short;
        return;
    }
    note_tick(seen, oa::netgame::load_u32(record.data() + 3));
    const bool terminator = record[kIndexAt] == 0xff && record[kIndexAt + 1] == 0xff;
    if (!terminator && !world.apply_deltas) {
        note_delta(record, seen, world.game->type_id_bits, limit_block);
        return;
    }
    if (terminator)
        ++seen.state_plain;
    else
        ++seen.state_delta;
    ReadLog log{};
    log.world = &world;
    log.seen = &seen;
    log.capture = true;
    log.plain = terminator;
    world.sender->body_tick = 0;
    const auto error = status::net_apply_unit_state(
        world.env, world.sender, record, world.settings, capture_hooks(log)
    );
    if (error != WireError::ok)
        ++g_stream_errors;
    OA_CHECK(error == WireError::ok);
    // A second product read at another width aborts when a misaligned type id
    // has no definition. Count how far the discarded-delta bit layout gets.
    if (!terminator && world.apply_deltas && record.size() >= kIndexAt + 2)
        note_width_reach(record, world.game->type_id_bits, world.game->unit_def_count);
    if (terminator) {
        OA_CHECK(log.delta == 0);
        OA_CHECK(log.ground == 0);
        OA_CHECK(log.flyer == 0);
        OA_CHECK(log.full == 1);
        OA_CHECK(world.sender->body_tick == oa::netgame::load_u32(record.data() + 3));
    } else if (log.full == 0) {
        ++seen.delta_stopped;
        if (log.delta + log.ground + log.flyer == 0)
            ++seen.delta_stop_first;
    }
    if (error == WireError::ok && (terminator || (log.full == 1 && log.fitted)))
        ++seen.product_checked[kUnitState];
}

void accept_record(
    std::span<const uint8_t> record, Seen& seen, ApplyWorld& world, bool strict, bool limit_block
) {
    OA_CHECK(!record.empty());
    if (record.empty())
        return;
    const auto type = record[0];
    OA_CHECK(type < 0x2f);
    if (type >= 0x2f)
        return;
    ++seen.count[type];
    const auto shaped = [&](bool ok) {
        if (!ok)
            std::fprintf(stderr, "shaped %#02x length %zu\n", type, record.size());
        OA_CHECK(ok);
        if (ok)
            ++seen.shaped;
    };
    switch (type) {
    case 12:
        shaped(round_trip<shared::FeatureEvent<12>>(record));
        break;
    case 14:
        shaped(round_trip<shared::CobStart<14>>(record));
        break;
    case 18:
        shaped(round_trip<shared::BuilderLink<18>>(record));
        break;
    case 22:
        shaped(round_trip<shared::PlayerValueRequest<22>>(record));
        break;
    case 23:
        shaped(round_trip<shared::PlayerValueReply<23>>(record));
        break;
    case 25:
        shaped(round_trip<shared::Reject<25>>(record));
        break;
    case 26:
        shaped(round_trip<shared::DisconnectNotice<26>>(record));
        break;
    case 31:
        shaped(round_trip<shared::MachineGroupRequest<31>>(record));
        break;
    case kChat: {
        const auto ok = resend_chat(record);
        OA_CHECK(ok);
        if (ok)
            ++seen.chat_ok;
        break;
    }
    case kSetup: {
        const auto ok = resend_setup(record, seen);
        OA_CHECK(ok);
        if (ok)
            ++seen.setup_ok;
        break;
    }
    case kUnitState:
        accept_state(record, seen, world, limit_block);
        break;
    default:
        if (product_record(type)) {
            const auto ok = check_product(record, seen);
            if (!ok)
                std::fprintf(stderr, "product record %#02x length %zu\n", type, record.size());
            OA_CHECK(ok);
            if (ok)
                ++seen.product_checked[type];
        } else if (strict) {
            std::fprintf(stderr, "unclassified record %#02x length %zu\n", type, record.size());
        }
        break;
    }
}

std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void read_capture(
    const std::filesystem::path& path, Seen& seen, ApplyWorld& world, bool strict, bool limit_block
) {
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    const auto layout = records::kingdoms_record_layout();
    oa::kingdoms::session::recording::CaptureCounts counts{};
    oa::kingdoms::session::recording::Frames frames;
    const auto complete = oa::kingdoms::session::recording::read_pcap_records(
        bytes,
        &layout,
        counts,
        [&](std::span<const uint8_t> record) {
            accept_record(record, seen, world, strict, limit_block);
            return true;
        },
        frames
    );
    OA_CHECK(complete);
    OA_CHECK(counts.rejected == 0);
    OA_CHECK(counts.records > 0);
    std::printf(
        "%s records %d rejected %d\n",
        path.filename().string().c_str(),
        counts.records,
        counts.rejected
    );
}

std::vector<std::string> stored_names(const records::UnitNameExchange& exchange) {
    std::vector<std::string> names;
    const auto& slots = exchange.list.names[kNameSeat];
    if (slots.names_begin == 0)
        return names;
    const auto stored = static_cast<std::size_t>(slots.names_end - slots.names_begin);
    const auto view = exchange.storage[kNameSeat].subspan(slots.names_begin - 1, stored);
    names.reserve(stored);
    for (const auto& name : view)
        names.emplace_back(name.text);
    return names;
}

void add_unique(std::vector<std::string>& into, const std::vector<std::string>& more) {
    for (const auto& name : more) {
        bool found = false;
        for (const auto& have : into)
            if (same_word(have, name))
                found = true;
        if (!found)
            into.push_back(name);
    }
}

uint32_t catalogue_count(
    const std::filesystem::path& path,
    oa::kingdoms::KingdomsGame& game,
    std::vector<std::string>& names
) {
    game.players[0].status = 1;
    game.players[0].directplay_id = 1;
    game.players[0].occupied = 1;
    records::RecordSession session{game};
    session.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) { return 0u; };
    oa::kingdoms::sim::core::units::MissionHeader mission{};
    mission.kind = 3;
    oa::kingdoms::KingdomsNetPlayerSetup setup[OA_KINGDOMS_PLAYER_COUNT]{};
    // The caller supplies one slot per definition. One seat's list in these
    // recordings fits in 256 slots; a full store ends the program.
    constexpr std::size_t name_slots = 256;
    std::vector<std::array<records::UnitName, name_slots>> store(OA_KINGDOMS_PLAYER_COUNT);
    records::UnitNameExchange exchange{session, mission, std::span(setup).first<10>()};
    exchange.hooks.filter = [](void*, records::UnitNameList) {};
    for (std::size_t seat = 0; seat < store.size(); ++seat)
        exchange.storage[seat] = store[seat];
    int accepted = 0;
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    const auto layout = records::kingdoms_record_layout();
    oa::kingdoms::session::recording::CaptureCounts counts{};
    oa::kingdoms::session::recording::Frames frames;
    const auto complete = oa::kingdoms::session::recording::read_pcap_records(
        bytes,
        &layout,
        counts,
        [&](std::span<const uint8_t> record) {
            if (!record.empty() && record[0] == kUnitNames) {
                const auto ok = records::net_accept_unit_name_list(exchange, record, kNameSeat);
                OA_CHECK(ok);
                if (ok)
                    ++accepted;
            }
            return true;
        },
        frames
    );
    OA_CHECK(complete);
    const auto count = records::net_checksum_unit_names(exchange, kNameSeat) & 0xffffu;
    names = stored_names(exchange);
    std::printf(
        "%s names-accepted %d catalogue %u spelled %zu\n",
        path.filename().string().c_str(),
        accepted,
        count,
        names.size()
    );
    std::fflush(stdout);
    OA_CHECK(names.size() == count);
    return count;
}

// Mounts the installation once. Unit files live in the archives, so a store with
// nothing mounted loads an empty table and every captured name misses.
struct InstalledPair {
    const defs_units::UnitTable* standard = nullptr;
    const defs_units::UnitTable* crusades = nullptr;
};

InstalledPair installed_units() {
    struct Tables {
        defs_units::UnitTable standard;
        defs_units::UnitTable crusades;
        int ready = 0;
    };

    static Tables tables;
    if (tables.ready == 0) {
        const auto dir = oa::test::kingdoms_game_directory();
        if (dir.empty()) {
            std::printf("owed OA_KINGDOMS_GAME_DIR: unit max velocity and motion\n");
            (void)oa::test::require_kingdoms_game_directory("unit max velocity and motion");
        }
        oa::AssetStore store(dir);
        store.discover(oa::kingdoms_discovery_plan());
        oa::formats::tdf::ParseError error{};
        const auto standard_ok = defs_units::load_installed(
            store, defs_units::UnitSet::standard, &tables.standard, nullptr, &error
        );
        const auto crusades_ok = defs_units::load_installed(
            store, defs_units::UnitSet::crusades, &tables.crusades, nullptr, &error
        );
        OA_CHECK(standard_ok);
        OA_CHECK(crusades_ok);
        OA_CHECK(tables.standard.units.size() > 1);
        std::printf(
            "installed units standard %zu crusades %zu\n",
            tables.standard.units.size(),
            tables.crusades.units.size()
        );
        std::fflush(stdout);
        tables.ready = standard_ok && crusades_ok && tables.standard.units.size() > 1 ? 1 : -1;
    }
    if (tables.ready < 0)
        return {};
    return {&tables.standard, &tables.crusades};
}

// The product's type ids are the captured names, sorted by unit name the way the match table
// is, plus the empty slot. Max velocity and motion come from the installed definition.
bool load_type_rows(const std::vector<std::string>& names, ApplyWorld& world) {
    const auto tables = installed_units();
    if (tables.standard == nullptr)
        return false;

    struct Resolved {
        const defs_units::LoadedUnit* unit = nullptr;
    };

    std::vector<Resolved> resolved;
    resolved.reserve(names.size());
    int missing = 0;
    for (const auto& name : names) {
        const auto* found = defs_units::find_by_unitname(tables.standard, name.c_str());
        if (found == nullptr)
            found = defs_units::find_by_unitname(tables.crusades, name.c_str());
        if (found == nullptr)
            found = defs_units::find_by_stem(tables.standard, name.c_str());
        if (found == nullptr)
            found = defs_units::find_by_stem(tables.crusades, name.c_str());
        if (found == nullptr) {
            std::printf("owed unit definition %s\n", name.c_str());
            ++missing;
            continue;
        }
        resolved.push_back(Resolved{found});
    }
    std::printf("type table names %zu missing %d\n", names.size(), missing);
    std::fflush(stdout);
    OA_CHECK(missing == 0);
    if (missing != 0)
        return false;
    std::sort(resolved.begin(), resolved.end(), [](const Resolved& left, const Resolved& right) {
        return oa::formats::tdf::compare_nocase(left.unit->def.unitname, right.unit->def.unitname) <
               0;
    });
    world.defs.assign(resolved.size() + 1, {});
    world.rows.assign(resolved.size() + 1, {});
    for (std::size_t i = 0; i < resolved.size(); ++i) {
        auto& def = world.defs[i + 1];
        def = resolved[i].unit->def;
        def.special_flags =
            static_cast<uint32_t>(def.special_flags | OA_KINGDOMS_SPECIAL_NO_VETERAN);
        auto& row = world.rows[i + 1];
        row.max_velocity = def.max_velocity;
        row.motion = def.bmcode == 1;
        row.fly = (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
        row.known = true;
    }
    world.game->unit_def_count = static_cast<int32_t>(world.defs.size());
    world.game->type_id_bits =
        static_cast<uint32_t>(std::bit_width(static_cast<uint32_t>(world.defs.size())));
    world.env.defs = world.defs.data();
    world.env.def_count = world.game->unit_def_count;
    world.env.game = world.game.get();
    std::printf(
        "type table names %zu plus empty slot %zu type-id bits %u\n",
        resolved.size(),
        world.defs.size(),
        world.game->type_id_bits
    );
    return true;
}

// Tiles and pixels are Athri Cay. The product's signed width for 240 tiles is
// 1+bit_width(tiles-1) = 9. The relay bytes reach the terminating index only
// when the discarded delta layout is read at 10 bits, so that is the width
// the reader is given.
constexpr int32_t kDerivedMapBits = 9;
constexpr int32_t kCaptureMapBits = 10;

void set_athri_map(oa::kingdoms::KingdomsGame& game) {
    game.map_tiles_x = kAthriTiles;
    game.map_tiles_y = kAthriTiles;
    game.map_bits_x = kCaptureMapBits;
    game.map_bits_y = kCaptureMapBits;
    game.map_pixels_x = kAthriTiles * kAthriCell;
    game.map_pixels_y = kAthriTiles * kAthriCell;
}

void add_seen(Seen& total, const Seen& part) {
    for (int type = 0; type < 0x2f; ++type)
        total.count[type] += part.count[type];
    total.shaped += part.shaped;
    total.state_plain += part.state_plain;
    total.state_delta += part.state_delta;
    total.state_short += part.state_short;
    total.equal_payload += part.equal_payload;
    total.live += part.live;
    total.dead += part.dead;
    total.length_diff += part.length_diff;
    total.chat_ok += part.chat_ok;
    total.setup_ok += part.setup_ok;
    total.fraction_nonzero += part.fraction_nonzero;
    total.fraction_walked += part.fraction_walked;
    total.shot_early += part.shot_early;
    total.weapon_index_dropped += part.weapon_index_dropped;
    total.pause_high += part.pause_high;
    total.class_equal += part.class_equal;
    total.class_dying += part.class_dying;
    total.class_build += part.class_build;
    total.class_speed += part.class_speed;
    total.class_both += part.class_both;
    total.class_shape += part.class_shape;
    total.class_empty += part.class_empty;
    total.class_tail += part.class_tail;
    total.class_other += part.class_other;
    total.speed_wrote += part.speed_wrote;
    total.speed_missed += part.speed_missed;
    total.speed_absent += part.speed_absent;
    total.delta_filled += part.delta_filled;
    total.delta_entries += part.delta_entries;
    total.fly_deltas += part.fly_deltas;
    total.ground_deltas += part.ground_deltas;
    total.delta_stopped += part.delta_stopped;
    total.delta_stop_first += part.delta_stop_first;
    for (int type = 0; type < 0x2f; ++type)
        total.product_checked[type] += part.product_checked[type];
    for (std::size_t i = 0; i < std::size(total.mismatch_at); ++i)
        total.mismatch_at[i] += part.mismatch_at[i];
}

void report_counts(const char* name, const Seen& seen) {
    std::printf("%s", name);
    for (int type = 0x02; type <= 0x2e; ++type)
        std::printf(" %02x:%d", type, seen.count[type]);
    std::printf("\n");
    if (seen.tick_hi != 0)
        std::printf("%s ticks %u..%u\n", name, seen.tick_lo, seen.tick_hi);
    for (int i = 0; i < seen.delta_n && i < static_cast<int>(std::size(seen.deltas)); ++i)
        std::printf("%s delta index %u type %u\n", name, seen.deltas[i].index, seen.deltas[i].type);
}

int accounted(const Seen& seen) {
    return seen.class_equal + seen.class_dying + seen.class_build + seen.class_speed +
           seen.class_both + seen.class_shape + seen.class_empty + seen.class_tail +
           seen.class_other;
}

void report_gaps(const Seen& seen) {
    std::printf(
        "finding speed-scale: each full-unit body is read once with that type's max velocity "
        "from the game directory. The reader stores sample * max_velocity >> 16 and the writer "
        "divides by 65536. Speed byte absent %d, writes back %d, does not write back %d.\n",
        seen.speed_absent,
        seen.speed_wrote,
        seen.speed_missed
    );
    std::printf(
        "finding build-fraction: the reader stores the 8-bit fraction after health as "
        "byte * 1/255 in build_remaining, and the writer emits 1 - trunc(fraction * -254), "
        "the same byte. Does not write back: build-only %d, build-and-speed %d. "
        "Nonzero walked %d of %d.\n",
        seen.class_build,
        seen.class_both,
        seen.fraction_nonzero,
        seen.fraction_walked
    );
    std::printf(
        "finding 0x2c classes: plain %d equal %d dying %d build %d speed %d both %d "
        "empty %d shape %d tail %d other %d length-diff %d delta-stop %d first-index %d\n",
        seen.state_plain,
        seen.class_equal,
        seen.class_dying,
        seen.class_build,
        seen.class_speed,
        seen.class_both,
        seen.class_empty,
        seen.class_shape,
        seen.class_tail,
        seen.class_other,
        seen.length_diff,
        seen.delta_stopped,
        seen.delta_stop_first
    );
    if (seen.delta_entries > 0 || seen.delta_filled > 0 || seen.delta_stopped > 0) {
        std::printf(
            "finding map-width: Athri Cay is %d by %d tiles. The product stores "
            "1+bit_width(tiles-1) = %d. The relay bytes reach the terminating index at %d "
            "bits on %d of %d records, and at %d bits on %d. The derived width does not match "
            "the capture. The product reader used %d. Entries %d (ground %d, flyer %d), "
            "filled %d, stopped %d.\n",
            kAthriTiles,
            kAthriTiles,
            kDerivedMapBits,
            kDerivedMapBits,
            g_width_fill[kDerivedMapBits],
            g_width_seen,
            kCaptureMapBits,
            g_width_fill[kCaptureMapBits],
            kCaptureMapBits,
            seen.delta_entries,
            seen.ground_deltas,
            seen.fly_deltas,
            seen.delta_filled,
            seen.delta_stopped
        );
        std::printf(
            "finding 0x2c moving: kingdoms-netgame-match-capture leaves these owed as "
            "in-play unit updates that carry movement. This walk read %d relay records "
            "that carry movement. %d filled their record at map width %d.\n",
            seen.state_delta,
            seen.delta_filled,
            kCaptureMapBits
        );
    }
    std::printf(
        "finding projectile-slot: the reader stores position << 16 and aim << 8, and does not "
        "keep weapon_index on the slot. dropped %d early %d\n",
        seen.weapon_index_dropped,
        seen.shot_early
    );
    std::printf(
        "finding 0x24: kingdoms-netgame-match-capture round-trips every placement "
        "through net_handle_player_status and net_send_player_status. counted %d\n",
        seen.count[0x24]
    );
    std::printf(
        "finding 0x25: kingdoms-netgame-match-capture resends every placement reply byte for "
        "byte. send_reply copies the captured sync byte and net_handle_player_status emits the "
        "directed 0x25. counted %d\n",
        seen.count[0x25]
    );
    std::printf(
        "speed byte: %d bodies have no speed byte because max velocity is 0. "
        "%d speed bytes write back. %d do not, because the stored limit does not survive "
        "the writer's division by that type's max velocity.\n",
        seen.speed_absent,
        seen.speed_wrote,
        seen.speed_missed
    );
    std::printf(
        "build fraction: the reader stores byte * 1/255 and the writer emits the same byte, "
        "so a nonzero fraction writes back. One that does not is the build class above.\n"
    );
    std::printf(
        "motion words and two flag bits: present only when the loaded definition has motion. "
        "The reader stored them and the writer emitted them. A body that does not frame is "
        "the shape class above.\n"
    );
    std::printf("product-checked");
    for (int type = 0x02; type <= 0x2d; ++type)
        if (seen.count[type] != 0 || seen.product_checked[type] != 0)
            std::printf(" %02x:%d/%d", type, seen.product_checked[type], seen.count[type]);
    std::printf(" pause-high %d\n", seen.pause_high);
    std::printf("not byte-identical, and why:\n");
    std::printf(
        "02 net_send_ping builds the clock message from the tick hook and the clock, "
        "which the ping reader does not fill.\n"
    );
    std::printf(
        "06 net_send_unit_spawn writes flag_bits from session.spawn_flags. "
        "The reader calls spawn_unit and does not store that word.\n"
    );
    std::printf(
        "14 net_send_loaded_and_roster emits one byte per local seat. "
        "The reader sets loaded_ack and the writer does not read it.\n"
    );
    std::printf(
        "1c send_roster builds the roster from seat ids and start marks. "
        "apply_roster stores roster_flag and those flags are not the emitted bytes.\n"
    );
    std::printf(
        "1d apply_roster builds the roster ack. The reader stores roster_ack as 1 "
        "and drops the id. Nothing re-emits an ack from that array.\n"
    );
    std::printf(
        "20 assign_group builds the group reply from a group request. The reader "
        "stores player.group and does not keep a request. The lobby seat_ready "
        "byte is not this record.\n"
    );
    std::printf(
        "24 net_send_player_status fills positions from the seat plus the request "
        "argument. The reader stores positions and not the request, then replies "
        "with a pair record.\n"
    );
    std::printf(
        "26 net_broadcast_load_state builds the record from the progress and ready "
        "hooks, not from the load_state the reader stores.\n"
    );
    std::printf(
        "2d net_send_unit_name_list broadcasts the next local batch. The filter "
        "fills that catalogue, and no captured record fills the filter. The reader "
        "appends onto the sending seat and replies with a checksum.\n"
    );
}

void report_seen(const Seen& seen) {
    report_counts("counts", seen);
    std::printf(
        "shaped %d unit-state-plain %d unit-state-delta %d unit-state-short %d\n",
        seen.shaped,
        seen.state_plain,
        seen.state_delta,
        seen.state_short
    );
    std::printf(
        "full-unit compared %d equal %d live %d dead %d length-diff %d chat %d setup %d\n",
        seen.state_plain,
        seen.equal_payload,
        seen.live,
        seen.dead,
        seen.length_diff,
        seen.chat_ok,
        seen.setup_ok
    );
    std::printf("mismatch-bytes");
    for (std::size_t i = 0; i < std::size(seen.mismatch_at); ++i)
        if (seen.mismatch_at[i] != 0)
            std::printf(" %zu:%d", i, seen.mismatch_at[i]);
    std::printf("\n");
    std::printf(
        "host/joiner figures are a different, longer recording "
        "(host ticks through 16986). n above is this walk, split by file.\n"
    );
    report_gaps(seen);
}

void note_file(const std::filesystem::path& path, const Seen& seen) {
    OA_CHECK(accounted(seen) == seen.state_plain);
    OA_CHECK(seen.class_other == 0);
    OA_CHECK(seen.state_short == 0);
    OA_CHECK(seen.state_plain > 0);
    OA_CHECK(seen.shaped > 0);
    OA_CHECK(seen.chat_ok == seen.count[kChat]);
    OA_CHECK(seen.setup_ok == seen.count[kSetup]);
    const auto folder = path.parent_path().filename().string();
    const bool host = path.filename() == "host.pcap";
    if (host && (folder == "chat" || folder == "team-change")) {
        OA_CHECK(seen.have_side);
        OA_CHECK(!seen.side_same);
    }
    if (host && folder == "team-change") {
        OA_CHECK(seen.have_team);
        OA_CHECK(!seen.team_same);
    }
    if (host && folder == "chat")
        OA_CHECK(seen.count[kChat] > 0);
    std::printf(
        "%s/%s catalogue-walk side-changed %d team-changed %d\n",
        folder.c_str(),
        path.filename().string().c_str(),
        seen.have_side && !seen.side_same,
        seen.have_team && !seen.team_same
    );
}

void check_captures() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "kingdoms record codec", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(corpus)) {
        if (entry.is_regular_file() && entry.path().extension() == ".pcap")
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    OA_CHECK(files.size() >= 10);
    if (oa::test::failed_checks() != 0)
        return;
    ApplyWorld world(64, 64);
    Seen seen{};
    bool saw_historical = false;
    std::size_t index = 0;
    while (index < files.size()) {
        const auto dir = files[index].parent_path();
        std::vector<std::filesystem::path> group;
        while (index < files.size() && files[index].parent_path() == dir)
            group.push_back(files[index++]);
        std::vector<uint32_t> catalogues;
        std::vector<std::string> merged;
        catalogues.reserve(group.size());
        for (const auto& path : group) {
            std::vector<std::string> names;
            catalogues.push_back(catalogue_count(path, *world.game, names));
            add_unique(merged, names);
        }
        for (std::size_t i = 1; i < catalogues.size(); ++i)
            OA_CHECK(catalogues[i] == catalogues[0]);
        const bool historical = dir.filename() == "2026-12-12-two-client-tcp";
        if (historical) {
            saw_historical = true;
            OA_CHECK(catalogues[0] == kCatalogueCount);
        }
        if (oa::test::failed_checks() != 0)
            return;
        if (!load_type_rows(merged, world))
            return;
        OA_CHECK(world.game->type_id_bits >= 1 && world.game->type_id_bits <= 16);
        std::printf(
            "%s type-id bits %u from %zu names plus the empty slot (seat list %u)\n",
            dir.filename().string().c_str(),
            world.game->type_id_bits,
            merged.size(),
            catalogues[0]
        );
        for (const auto& path : group) {
            Seen part{};
            read_capture(path, part, world, true, true);
            if (part.state_delta > 0) {
                const auto label =
                    path.parent_path().filename().string() + "/" + path.filename().string();
                std::printf(
                    "owed %s: in-play unit updates that carry movement (%d); "
                    "the recording does not name its map size\n",
                    label.c_str(),
                    part.state_delta
                );
            }
            note_file(path, part);
            if (historical) {
                OA_CHECK(part.count[kUnitState] > 0);
                OA_CHECK(part.state_delta > 0);
            }
            report_counts(path.filename().string().c_str(), part);
            add_seen(seen, part);
        }
    }
    OA_CHECK(saw_historical);
    OA_CHECK(seen.shaped > 0);
    OA_CHECK(seen.count[kChat] > 0);
    OA_CHECK(seen.setup_ok > 0);
    constexpr unsigned kRigChecked[] = {0x02, 0x06, 0x14, 0x1c, 0x1d, 0x20, 0x24, 0x26, 0x2d};
    for (const auto type : kRigChecked) {
        OA_CHECK(seen.count[type] > 0);
        OA_CHECK(seen.product_checked[type] == seen.count[type]);
    }
    report_seen(seen);
}

void mark_relay_owed(const char* name, bool join) {
    if (join) {
        std::printf(
            "owed %s: speed records 0x18, placement replies 0x25, in-play unit updates 0x2c\n", name
        );
    } else {
        std::printf("owed %s: placement replies 0x25, in-play unit updates 0x2c\n", name);
    }
    std::printf(
        "owed %s: weapon hits 0x08, deaths 0x09, projectiles 0x0b, carry 0x07, tile damage 0x0d, "
        "aim 0x0f, fire 0x10, activity 0x11\n",
        name
    );
}

std::filesystem::path find_named(const std::filesystem::path& root, const char* name) {
    std::error_code error;
    if (!std::filesystem::exists(root, error))
        return {};
    std::filesystem::recursive_directory_iterator it(root, error);
    const std::filesystem::recursive_directory_iterator end;
    for (; !error && it != end; it.increment(error)) {
        if (it->is_regular_file(error) && it->path().filename() == name)
            return it->path();
    }
    return {};
}

uint32_t catalogue_records(
    const std::vector<std::vector<uint8_t>>& records,
    oa::kingdoms::KingdomsGame& game,
    std::vector<std::string>& names
) {
    game.players[0].status = 1;
    game.players[0].directplay_id = 1;
    game.players[0].occupied = 1;
    records::RecordSession session{game};
    session.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) { return 0u; };
    units::MissionHeader mission{};
    mission.kind = 3;
    oa::kingdoms::KingdomsNetPlayerSetup setup[OA_KINGDOMS_PLAYER_COUNT]{};
    constexpr std::size_t name_slots = 256;
    std::vector<std::array<records::UnitName, name_slots>> store(OA_KINGDOMS_PLAYER_COUNT);
    records::UnitNameExchange exchange{session, mission, std::span(setup).first<10>()};
    exchange.hooks.filter = [](void*, records::UnitNameList) {};
    for (std::size_t seat = 0; seat < store.size(); ++seat)
        exchange.storage[seat] = store[seat];
    for (const auto& record : records) {
        if (!record.empty() && record[0] == kUnitNames) {
            const auto ok = records::net_accept_unit_name_list(exchange, record, kNameSeat);
            OA_CHECK(ok);
        }
    }
    const auto count = records::net_checksum_unit_names(exchange, kNameSeat) & 0xffffu;
    names = stored_names(exchange);
    OA_CHECK(names.size() == count);
    return count;
}

bool load_relay_records(
    const std::filesystem::path& path, std::vector<std::vector<uint8_t>>& records
) {
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    std::vector<uint8_t> inflated;
    OA_CHECK(oa::kingdoms::session::recording::inflate_recording(bytes, inflated));
    std::vector<oa::kingdoms::session::recording::Cgr1Record> timed;
    OA_CHECK(oa::kingdoms::session::recording::parse_cgr1(inflated, timed));
    if (oa::test::failed_checks() != 0)
        return false;
    const auto layout = records::kingdoms_record_layout();
    oa::kingdoms::session::recording::CaptureCounts counts{};
    oa::kingdoms::session::recording::Frames frames;
    for (const auto& item : timed) {
        const auto split = oa::kingdoms::session::recording::split_capture_payload(
            item.payload,
            &layout,
            counts,
            oa::kingdoms::session::recording::CaptureFraming::relay,
            [&](std::span<const uint8_t> record) {
                records.emplace_back(record.begin(), record.end());
                return true;
            },
            frames
        );
        if (!split)
            std::fprintf(stderr, "relay payload failed in %s\n", path.filename().string().c_str());
        OA_CHECK(split);
    }
    OA_CHECK(counts.records > 0);
    return oa::test::failed_checks() == 0;
}

void check_relay() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    const auto host = corpus.empty() ? std::filesystem::path{} : find_named(corpus, kHostRelay);
    const auto join = corpus.empty() ? std::filesystem::path{} : find_named(corpus, kJoinRelay);
    if (host.empty())
        mark_relay_owed(kHostRelay, false);
    if (join.empty())
        mark_relay_owed(kJoinRelay, true);
    if (host.empty() || join.empty())
        return;
    // A carrier word is 15 bits. The slot has to be alive or the reader returns
    // before the rest of the body.
    ApplyWorld world(8, 1 << 15);
    for (auto& unit : world.units)
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;

    struct Stream {
        std::filesystem::path path;
        std::vector<std::vector<uint8_t>> records;
        std::vector<std::string> names;
        uint32_t catalogue{};
    };

    Stream streams[2]{};
    streams[0].path = host;
    streams[1].path = join;
    std::vector<std::string> merged;
    for (auto& stream : streams) {
        if (!load_relay_records(stream.path, stream.records))
            return;
        stream.catalogue = catalogue_records(stream.records, *world.game, stream.names);
        add_unique(merged, stream.names);
        std::printf(
            "%s relay-records %zu catalogue %u\n",
            stream.path.filename().string().c_str(),
            stream.records.size(),
            stream.catalogue
        );
    }
    if (!load_type_rows(merged, world))
        return;
    const auto slots = world.defs.size();
    std::printf(
        "finding catalogue: host names %u, joiner names %u, sorted union %zu. "
        "The product table is that union plus the empty slot, %zu entries. "
        "Type-id width is bit_width of the table, %u.\n",
        streams[0].catalogue,
        streams[1].catalogue,
        merged.size(),
        slots,
        world.game->type_id_bits
    );
    world.sender->units_begin = 1;
    world.sender->units_end = kUnitBlock;
    world.settings.unit_modulus = static_cast<int32_t>(kUnitBlock);
    world.apply_deltas = true;
    set_athri_map(*world.game);
    const auto derived =
        1 + static_cast<int32_t>(std::bit_width(static_cast<uint32_t>(kAthriTiles - 1)));
    OA_CHECK(derived == kDerivedMapBits);
    OA_CHECK(world.game->map_bits_x == kCaptureMapBits);
    OA_CHECK(world.game->map_bits_y == kCaptureMapBits);
    Seen relay{};
    for (const auto& stream : streams) {
        Seen part{};
        for (const auto& record : stream.records)
            accept_record(record, part, world, false, false);
        OA_CHECK(part.state_short == 0);
        OA_CHECK(part.state_plain + part.state_delta == part.count[kUnitState]);
        report_counts(stream.path.filename().string().c_str(), part);
        add_seen(relay, part);
    }
    constexpr unsigned kRelayChecked[] = {
        0x07, 0x08, 0x09, 0x0b, 0x0d, 0x0f, 0x10, 0x11, 0x18, 0x25, kUnitState
    };
    for (const auto type : kRelayChecked) {
        OA_CHECK(relay.count[type] > 0);
        if (type != kUnitState)
            OA_CHECK(relay.product_checked[type] == relay.count[type]);
    }
    OA_CHECK(accounted(relay) == relay.state_plain);
    OA_CHECK(relay.class_other == 0);
    OA_CHECK(relay.class_shape == 0);
    // The 137 bodies with a nonzero build fraction write back byte for byte.
    OA_CHECK(relay.class_equal == 29983);
    OA_CHECK(relay.class_build == 0);
    OA_CHECK(relay.class_tail == 0);
    OA_CHECK(relay.class_dying == 0);
    OA_CHECK(relay.class_speed == 0);
    OA_CHECK(relay.class_both == 0);
    OA_CHECK(relay.class_empty == 0);
    OA_CHECK(relay.speed_absent == 495);
    OA_CHECK(relay.speed_wrote == 608);
    OA_CHECK(relay.speed_missed == 0);
    OA_CHECK(relay.delta_stopped == 0);
    OA_CHECK(relay.delta_stop_first == 0);
    OA_CHECK(relay.delta_filled == relay.state_delta);
    OA_CHECK(relay.state_delta == 3974);
    OA_CHECK(relay.product_checked[kUnitState] == relay.count[kUnitState]);
    OA_CHECK(g_stream_errors == 0);
    OA_CHECK(g_width_seen == 3974);
    OA_CHECK(g_width_fill[kDerivedMapBits] == 683);
    OA_CHECK(g_width_fill[kCaptureMapBits] == 3974);
    OA_CHECK(relay.count[0x07] == 104);
    OA_CHECK(relay.count[0x0d] == 4);
    OA_CHECK(relay.count[0x0f] == 1203);
    OA_CHECK(relay.count[0x10] == 503);
    OA_CHECK(relay.count[0x11] == 135);
    std::printf("relay ");
    report_seen(relay);
    std::fprintf(
        stderr,
        "finding catalogue: host names %u, joiner names %u, sorted union %zu, "
        "table %zu, type-id bits %u\n",
        streams[0].catalogue,
        streams[1].catalogue,
        merged.size(),
        slots,
        world.game->type_id_bits
    );
}

} // namespace

int main() {
    check_wrapped_index();
    if (oa::test::failed_checks() != 0)
        return oa::test::check_exit_status();
    check_captures();
    check_relay();
    return oa::test::check_exit_status();
}
