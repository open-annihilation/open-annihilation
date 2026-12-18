// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Round-trips captured Kingdoms records through the product field codec.
// Unit-name lists go through the product catalogue reader. The type-id width
// is the bit length of that catalogue count. Each plain unit-state body is
// read with the product full-unit reader, then written back with the product
// writer. A recorded packet whose delta index is sixteen one-bits is applied
// the same way.

#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/netgame/match_records/shaped.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/pcap_records.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <vector>

namespace {

namespace shared = oa::netgame::match_records;
namespace status = oa::kingdoms::netgame::match_status;
namespace records = oa::kingdoms::netgame::records;
namespace session = oa::kingdoms::sim::core::session;
namespace remote = oa::kingdoms::sim::core::remote;
namespace movement = oa::kingdoms::sim::movement;
using oa::kingdoms::KingdomsUnit;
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
constexpr std::size_t kIndexAt = 7;
constexpr std::size_t kPayloadAt = 9;
// Both captured catalogues end at this many names. The width is the bit length of the count.
constexpr uint32_t kCatalogueCount = 33;
constexpr uint8_t kNameSeat = 1;
// The spread scale is one velocity unit. unscale(scale(sample)) is the sample for every byte.
constexpr int32_t kSpreadVelocity = 65536;
// The longer recording's chosen unit block. These captures do not carry a window field.
constexpr uint32_t kUnitBlock = 200;

struct ApplyWorld;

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
    KingdomsUnit* unit{};
    uint32_t veteran{};
    uint32_t positions[3]{};
    int position_count{};
    FieldLog fields[32]{};
    int field_count{};
    ApplyWorld* world{};
    Seen* seen{};
};

struct ApplyWorld {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game =
        std::make_unique<oa::kingdoms::KingdomsGame>();
    std::array<KingdomsUnit, 2> units{};
    std::vector<oa::kingdoms::KingdomsUnitDef> defs;
    movement::Motion motion{};
    oa::kingdoms::sim::core::units::UnitEnv env{};
    oa::kingdoms::KingdomsMatchSettings settings{};
    oa::kingdoms::KingdomsPlayer* sender = &game->players[0];

    explicit ApplyWorld(int32_t def_count = 2) : defs(static_cast<std::size_t>(def_count)) {
        game->unit_def_count = def_count;
        game->type_id_bits = kWrappedWidth;
        sender->occupied = 1;
        sender->units_begin = 1;
        sender->units_end = 1;
        env.game = game.get();
        env.units = units.data();
        env.unit_count = static_cast<int32_t>(units.size());
        env.defs = defs.data();
        env.def_count = def_count;
        settings.unit_modulus = 1;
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

// Index and type only. The coordinate width is not known, so the blob is not applied.
void note_delta(std::span<const uint8_t> record, Seen& seen, uint32_t width) {
    oa::netgame::BitReader reader{};
    oa::netgame::bit_reader_init(&reader, record.data(), record.size());
    (void)oa::netgame::bit_reader_read(&reader, 8);
    (void)oa::netgame::bit_reader_read(&reader, 16);
    (void)oa::netgame::bit_reader_read(&reader, 32);
    const auto index = oa::netgame::bit_reader_read(&reader, 16);
    OA_CHECK(index != 0xffffu);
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

void apply_captured_unit(void* context, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
    auto& log = *static_cast<ReadLog*>(context);
    ++log.full;
    log.unit = &unit;
    unit.motion = 1;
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
    apply.reparent = [](void*, const session::CarryLink*, uint32_t) {};
    apply.motion_record = [](void* ctx, KingdomsUnit&) {
        return &static_cast<ReadLog*>(ctx)->world->motion;
    };
    apply.activity.start_script = [](void*, uint32_t, const char*, int32_t, int32_t) {};
    apply.activity.walk_callbacks = [](void*, KingdomsUnit&, int32_t) {};
    apply.activity.player_from_ref = [](void* ctx, uint32_t) {
        return &static_cast<ReadLog*>(ctx)->world->game->players[2];
    };
    oa::kingdoms::sim::map::MapWorld map{};
    oa::kingdoms::sim::map::FootprintHooks footprints{};
    session::sim_apply_full_unit_state(log.world->env, cursor, unit, 4, map, footprints, apply);

    const auto consumed = oa::netgame::bit_reader_bits_consumed(&reader);
    const auto room = reader.size * 8;
    const bool inside =
        !oa::netgame::bit_reader_overrun(&reader) && consumed <= room && room - consumed < 8;
    if (!inside) {
        std::fprintf(
            stderr,
            "unit-state outside last byte consumed %zu room %zu fields %d\n",
            consumed,
            room,
            log.field_count
        );
    }
    OA_CHECK(inside);
    if (!inside || log.seen == nullptr || reader.size < kPayloadAt)
        return;

    std::array<uint8_t, 64> packed{};
    oa::netgame::BitWriter writer{};
    oa::netgame::bit_writer_init(&writer, packed.data(), packed.size() / 4);
    records::UnitStateHooks writer_hooks{};
    writer_hooks.context = &log;
    writer_hooks.veteran_level = [](void* ctx, const KingdomsUnit&) {
        return static_cast<int32_t>(static_cast<ReadLog*>(ctx)->veteran);
    };
    movement::UnitLinks links{};
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.type_index < log.world->defs.size()) {
        links.definition = &log.world->defs[unit.type_index];
        links.motion = &log.world->motion;
    }
    records::net_write_unit_full_state(writer, *log.world->game, &unit, links, writer_hooks);
    const auto payload = reader.size - kPayloadAt;
    const auto written = oa::netgame::bit_writer_byte_length(&writer);
    const bool same = writer.error == WireError::ok && written == payload &&
                      std::memcmp(packed.data(), reader.base + kPayloadAt, payload) == 0;
    if (same)
        ++log.seen->equal_payload;
    else {
        if (written != payload)
            ++log.seen->length_diff;
        const auto n = payload < written ? payload : written;
        for (std::size_t i = 0; i < n && i < std::size(log.seen->mismatch_at); ++i)
            if (packed[i] != reader.base[kPayloadAt + i])
                ++log.seen->mismatch_at[i];
    }
    if (log.first_value == 0)
        ++log.seen->dead;
    else
        ++log.seen->live;
}

status::UnitStreamHooks capture_hooks(ReadLog& log) {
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
    hooks.full = apply_captured_unit;
    return hooks;
}

void accept_state(std::span<const uint8_t> record, Seen& seen, ApplyWorld& world) {
    if (record.size() < kIndexAt + 2) {
        ++seen.state_short;
        return;
    }
    note_tick(seen, oa::netgame::load_u32(record.data() + 3));
    const bool terminator = record[kIndexAt] == 0xff && record[kIndexAt + 1] == 0xff;
    if (!terminator) {
        note_delta(record, seen, world.game->type_id_bits);
        return;
    }
    ReadLog log{};
    log.world = &world;
    log.seen = &seen;
    log.capture = true;
    world.units[1] = {};
    world.sender->body_tick = 0;
    const auto error = status::net_apply_unit_state(
        world.env, world.sender, record, world.settings, capture_hooks(log)
    );
    OA_CHECK(error == WireError::ok);
    OA_CHECK(log.delta == 0);
    OA_CHECK(log.ground == 0);
    OA_CHECK(log.flyer == 0);
    OA_CHECK(log.full == 1);
    OA_CHECK(world.sender->body_tick == oa::netgame::load_u32(record.data() + 3));
    ++seen.state_plain;
}

void accept_record(std::span<const uint8_t> record, Seen& seen, ApplyWorld& world) {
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
    case kUnitState:
        accept_state(record, seen, world);
        break;
    default:
        break;
    }
}

std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void read_capture(const std::filesystem::path& path, Seen& seen, ApplyWorld& world) {
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    const auto layout = records::kingdoms_record_layout();
    oa::test::CaptureCounts counts{};
    const auto complete =
        oa::test::read_pcap_records(bytes, &layout, counts, [&](std::span<const uint8_t> record) {
            accept_record(record, seen, world);
            return true;
        });
    OA_CHECK(complete);
    std::printf(
        "%s records %d rejected %d\n",
        path.filename().string().c_str(),
        counts.records,
        counts.rejected
    );
}

uint32_t catalogue_count(const std::filesystem::path& path, oa::kingdoms::KingdomsGame& game) {
    game.players[0].status = 1;
    game.players[0].directplay_id = 1;
    game.players[0].occupied = 1;
    records::RecordSession session{game};
    session.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) { return 0u; };
    oa::kingdoms::sim::core::units::MissionHeader mission{};
    mission.kind = 3;
    oa::kingdoms::KingdomsNetPlayerSetup setup[OA_KINGDOMS_PLAYER_COUNT]{};
    std::array<std::array<records::UnitName, 64>, OA_KINGDOMS_PLAYER_COUNT> store{};
    records::UnitNameExchange exchange{session, mission, std::span(setup).first<10>()};
    exchange.hooks.filter = [](void*, records::UnitNameList) {};
    for (std::size_t seat = 0; seat < store.size(); ++seat)
        exchange.storage[seat] = store[seat];
    int accepted = 0;
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    const auto layout = records::kingdoms_record_layout();
    oa::test::CaptureCounts counts{};
    const auto complete =
        oa::test::read_pcap_records(bytes, &layout, counts, [&](std::span<const uint8_t> record) {
            if (!record.empty() && record[0] == kUnitNames) {
                const auto ok = records::net_accept_unit_name_list(exchange, record, kNameSeat);
                OA_CHECK(ok);
                if (ok)
                    ++accepted;
            }
            return true;
        });
    OA_CHECK(complete);
    const auto count = records::net_checksum_unit_names(exchange, kNameSeat) & 0xffffu;
    std::printf(
        "%s names-accepted %d catalogue %u\n", path.filename().string().c_str(), accepted, count
    );
    return count;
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

void report_gaps() {
    std::printf(
        "speed byte: read from the bits after the angles on every live body; "
        "max velocity %d writes that byte back. Game-dir definitions were not loaded.\n",
        kSpreadVelocity
    );
    std::printf(
        "build fraction: the reader discards the byte and leaves build_remaining at 0, "
        "so the writer emits 0. A nonzero fraction cannot be written back. "
        "Where the payload compared equal, the captured byte was 0.\n"
    );
    std::printf(
        "motion words and two flag bits: the reader stored them and the writer emitted "
        "them unchanged. Their meaning is unknown.\n"
    );
    std::printf(
        "delta coordinates: the width is not known, so the blob was not applied and "
        "was not written back.\n"
    );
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
        "1e the reader copies the body into session.info, then calls the groups hook. "
        "net_send_player_setup emits it only for a seat simulated here, with send "
        "enabled, to a mirrored peer whose checksum is stale, then always exchanges "
        "machine groups. That exchange is not this record.\n"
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
        "full-unit compared %d equal %d live %d dead %d length-diff %d\n",
        seen.state_plain,
        seen.equal_payload,
        seen.live,
        seen.dead,
        seen.length_diff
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
    report_gaps();
}

void check_captures() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "kingdoms record codec", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    const auto dir = corpus / "captures" / "2026-12-12-two-client-tcp";
    ApplyWorld world(64);
    for (auto& def : world.defs) {
        def.max_velocity = kSpreadVelocity;
        def.special_flags = OA_KINGDOMS_SPECIAL_NO_VETERAN;
    }
    const auto host_names = catalogue_count(dir / "host.pcap", *world.game);
    const auto join_names = catalogue_count(dir / "join.pcap", *world.game);
    OA_CHECK(host_names == join_names);
    OA_CHECK(host_names == kCatalogueCount);
    if (oa::test::failed_checks() != 0)
        return;
    const auto width = static_cast<uint32_t>(std::bit_width(host_names));
    OA_CHECK(width >= 1 && width <= 16);
    world.game->type_id_bits = width;
    std::printf("type-id bits %u from catalogue count %u\n", width, host_names);

    Seen host{};
    Seen join{};
    read_capture(dir / "host.pcap", host, world);
    read_capture(dir / "join.pcap", join, world);
    report_counts("host", host);
    report_counts("join", join);
    Seen seen{};
    add_seen(seen, host);
    add_seen(seen, join);
    OA_CHECK(seen.shaped > 0);
    OA_CHECK(seen.count[kUnitState] > 0);
    OA_CHECK(seen.state_plain > 0);
    OA_CHECK(seen.state_delta > 0);
    OA_CHECK(seen.state_short == 0);
    report_seen(seen);
}

} // namespace

int main() {
    check_wrapped_index();
    if (oa::test::failed_checks() != 0)
        return oa::test::check_exit_status();
    check_captures();
    return oa::test::check_exit_status();
}
