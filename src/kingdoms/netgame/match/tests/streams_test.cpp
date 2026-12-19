// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Plays every recorded unit-state record of the original game through the
// receive path a network match runs, and writes each full unit back.
//
// The recordings are the ten captures and the two sent streams of relay game
// 513a65dedcef72, whose units move and fight. Each stream's unit names go
// through the product catalogue reader, and each type is matched to the
// installed unit file of that name, so the speed byte is read and written at
// the unit's own maximum velocity. The map the stream's room chose gives the
// coordinate widths of the movement records between full units.
//
// Every unit-state record goes through net_apply_unit_state. A unit's
// movement record, for a unit this machine does not hold, goes through the
// product reader that skips it, at the map's widths. The full unit after the
// movement records goes through sim_apply_full_unit_state, must end inside
// the record's last byte, and is written again with net_write_unit_full_state.
// The written bits must equal the recorded bits.

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {

namespace records = oa::kingdoms::netgame::records;
namespace status = oa::kingdoms::netgame::match_status;
namespace session = oa::kingdoms::sim::core::session;
namespace remote = oa::kingdoms::sim::core::remote;
namespace movement = oa::kingdoms::sim::movement;
namespace units = oa::kingdoms::data::defs_units;
namespace recording = oa::kingdoms::session::recording;
using oa::kingdoms::KingdomsUnit;
using oa::netgame::WireError;

constexpr uint8_t kSetupType = 0x1e;
constexpr uint8_t kStateType = 0x2c;
constexpr uint8_t kNamesType = 0x2d;
constexpr uint8_t kNameSeat = 1;
constexpr uint32_t kMapNameAt = 1;
// The sender's unit window. The recorded indices stay below 200, the block the
// recorded rooms chose; the walk gives the window room past that.
constexpr uint32_t kWindow = 256;
constexpr uint32_t kExperienceBits = 4;
// Every slot a carrier index of 15 bits can name.
constexpr std::size_t kSlots = std::size_t{1} << 15;
constexpr const char* kScenarios[] = {
    "2026-12-12-two-client-tcp",
    "two-player-aramon",
    "password",
    "chat",
    "team-change",
};
constexpr const char* kRelayStreams[] = {
    "513a65dedcef72-steve-out.rec.zst",
    "513a65dedcef72-second-out.rec.zst",
};

// The counts the recordings hold. The ten captures carry two movement records
// each, a new monarch's first; the relay game's armies carry thousands, and
// its carried units name their carriers.
constexpr int kCaptureStates = 39746;
constexpr int kCaptureMovements = 20;
constexpr int kRelayStates = 33957;
constexpr int kRelayMovements = 4882;
constexpr int kRelayCarried = 121;

struct Totals {
    int states{};
    int applied{};
    int ground{};
    int flyer{};
    int full{};
    int equal{};
    int live{};
    int carried{};
};

struct Stream {
    std::string name;
    std::vector<std::vector<uint8_t>> records;
};

struct World {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game =
        std::make_unique<oa::kingdoms::KingdomsGame>();
    std::vector<KingdomsUnit> slots = std::vector<KingdomsUnit>(kSlots);
    std::vector<oa::kingdoms::KingdomsUnitDef> defs;
    movement::Motion motion{};
    oa::kingdoms::sim::core::units::UnitEnv env{};
    oa::kingdoms::KingdomsMatchSettings settings{};
    remote::MapCoordBits widths{};
};

// One full unit as it is read: the fields the writer needs again.
struct Reading {
    World* world{};
    Totals* totals{};
    KingdomsUnit* unit{};
    int reads{};
    int positions{};
    uint32_t position[3]{};
    uint32_t veteran{};
    int dying{-1};
    bool carried{};
    session::CarryLink link{};
};

std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::string lower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

Stream read_capture(const std::filesystem::path& path) {
    Stream stream{path.parent_path().filename().string() + "/" + path.filename().string(), {}};
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    const auto layout = records::kingdoms_record_layout();
    recording::CaptureCounts counts{};
    recording::Frames frames;
    OA_CHECK(
        recording::read_pcap_records(
            bytes,
            &layout,
            counts,
            [&](std::span<const uint8_t> r) {
                stream.records.emplace_back(r.begin(), r.end());
                return true;
            },
            frames
        )
    );
    return stream;
}

Stream read_relay(const std::filesystem::path& path) {
    Stream stream{path.filename().string(), {}};
    const auto bytes = read_file(path);
    std::vector<uint8_t> blob;
    std::vector<recording::Cgr1Record> timed;
    OA_CHECK(recording::inflate_recording(bytes, blob) && recording::parse_cgr1(blob, timed));
    const auto layout = records::kingdoms_record_layout();
    recording::CaptureCounts counts{};
    recording::Frames frames;
    for (const auto& one : timed)
        (void)recording::split_capture_payload(
            one.payload,
            &layout,
            counts,
            recording::CaptureFraming::relay,
            [&](std::span<const uint8_t> r) {
                stream.records.emplace_back(r.begin(), r.end());
                return true;
            },
            frames
        );
    return stream;
}

/// The stream's unit names, in type order, through the product catalogue reader.
std::vector<std::string> catalogue(const Stream& stream) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->players[0].status = 1;
    game->players[0].directplay_id = 1;
    game->players[0].occupied = 1;
    records::RecordSession delivery{*game};
    delivery.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) {
        return 0u;
    };
    oa::kingdoms::sim::core::units::MissionHeader mission{};
    mission.kind = 3;
    oa::kingdoms::KingdomsNetPlayerSetup setup[OA_KINGDOMS_PLAYER_COUNT]{};
    auto store = std::make_unique<
        std::array<std::array<records::UnitName, 128>, OA_KINGDOMS_PLAYER_COUNT>>();
    records::UnitNameExchange exchange{delivery, mission, std::span(setup).first<10>()};
    exchange.hooks.filter = [](void*, records::UnitNameList) {};
    for (std::size_t seat = 0; seat < store->size(); ++seat)
        exchange.storage[seat] = (*store)[seat];
    for (const auto& record : stream.records)
        if (!record.empty() && record[0] == kNamesType)
            OA_CHECK(records::net_accept_unit_name_list(exchange, record, kNameSeat));
    const auto count = records::net_checksum_unit_names(exchange, kNameSeat) & 0xffffu;
    std::vector<std::string> names;
    for (const auto& name : (*store)[kNameSeat])
        if (name.text[0] != 0)
            names.push_back(
                lower(std::string_view(name.text, strnlen(name.text, sizeof name.text)))
            );
    OA_CHECK(names.size() == count);
    return names;
}

std::string map_name(const Stream& stream) {
    for (const auto& record : stream.records) {
        if (record.size() < kMapNameAt + sizeof(oa::kingdoms::KingdomsPlayerInfo) ||
            record[0] != kSetupType || record[kMapNameAt] == 0)
            continue;
        const auto* text = reinterpret_cast<const char*>(record.data() + kMapNameAt);
        return {text, strnlen(text, sizeof(oa::kingdoms::KingdomsPlayerInfo::map_name))};
    }
    return {};
}

/// The coordinate widths the match sets from the map's size in cells.
std::optional<remote::MapCoordBits>
map_widths(const oa::AssetStore& store, const std::string& name) {
    // A map is a loose file or, as most installed maps are, a package of its own.
    auto file = store.read_if_present("maps/" + name + ".tnt");
    if (!file) {
        std::optional<oa::AssetData> description;
        if (!oa::kingdoms::ui::screens_skirmish::read_map_package(
                 store, "kmap/" + name, description, file
            )
                 .empty())
            return std::nullopt;
    }
    if (!file) {
        std::fprintf(stderr, "map %s: no file\n", name.c_str());
        return std::nullopt;
    }
    const auto parsed = oa::formats::tnt::parse(file->bytes, oa::formats::tnt::Accepted::kingdoms);
    if (!parsed.ok() || !parsed.map->kingdoms) {
        std::fprintf(
            stderr,
            "map %s: %s\n",
            name.c_str(),
            parsed.ok() ? "not a Kingdoms map" : parsed.error->message.c_str()
        );
        return std::nullopt;
    }
    const auto bits = [](uint32_t size) {
        return 1 + static_cast<int32_t>(std::bit_width(size - 1));
    };
    return remote::MapCoordBits{
        bits(parsed.map->kingdoms->width), bits(parsed.map->kingdoms->height)
    };
}

struct BitSource {
    oa::netgame::BitReader* reader{};
    Reading* reading{};
};

// The first single bit of a live unit is its dying bit.
remote::BitCursor open_cursor(BitSource& source) {
    return {
        .stream = &source,
        .single_bit = [](void* raw) -> uint32_t {
            auto& source = *static_cast<BitSource*>(raw);
            const uint32_t bit = oa::netgame::bit_reader_read_bit(source.reader) ? 1u : 0u;
            if (source.reading->dying < 0)
                source.reading->dying = static_cast<int>(bit);
            return bit;
        },
    };
}

// A unit this walk does not hold is made alive with the type the record names,
// on the cell its position names, so the reader updates it in place.
uint32_t read_field(void* context, remote::BitCursor& cursor, int32_t width) {
    auto& reading = *static_cast<Reading*>(context);
    const auto value = oa::netgame::bit_reader_read(
        static_cast<BitSource*>(cursor.stream)->reader, static_cast<unsigned>(width)
    );
    auto& unit = *reading.unit;
    if (reading.reads++ == 0 && value != 0) {
        unit.flags |= OA_KINGDOMS_UNIT_ALIVE;
        unit.type_index = static_cast<uint16_t>(value);
        unit.def = value;
        // As a placed unit, a moving type (bmcode 1) carries a motion record.
        const auto& defs = reading.world->defs;
        unit.motion = value < defs.size() && defs[value].bmcode == 1 ? 1u : 0u;
    }
    if (width == 16 && reading.positions < 3)
        reading.position[reading.positions++] = value;
    if (width == 2 && reading.positions == 3) {
        const auto cell = [](uint32_t high) {
            const uint32_t sum = (high << 16) + 0x80000u;
            return static_cast<int16_t>(static_cast<int32_t>(sum) >> 20);
        };
        unit.cell[0] = cell(reading.position[0]);
        unit.cell[1] = cell(reading.position[2]);
        unit.flags = (unit.flags & ~3u) | (value & 3u);
        ++reading.positions;
    }
    if (width == static_cast<int32_t>(kExperienceBits))
        reading.veteran = value;
    return value;
}

bool same_bits(
    std::span<const uint8_t> left,
    std::size_t from,
    std::span<const uint8_t> right,
    std::size_t count
) {
    for (std::size_t i = 0; i < count; ++i) {
        const auto a = (left[(from + i) / 8] >> ((from + i) % 8)) & 1u;
        const auto b = (right[i / 8] >> (i % 8)) & 1u;
        if (a != b)
            return false;
    }
    return true;
}

void read_full(void* context, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
    auto& walk = *static_cast<Reading*>(context);
    auto& world = *walk.world;
    ++walk.totals->full;
    Reading reading{&world, walk.totals, &unit};
    unit = KingdomsUnit{};
    world.motion = {};
    const auto first = oa::netgame::bit_reader_bits_consumed(&reader);
    BitSource source{&reader, &reading};
    auto cursor = open_cursor(source);
    session::ApplyHooks apply{};
    apply.context = &reading;
    apply.read_bits = read_field;
    apply.read_signed_bits = [](void* context, remote::BitCursor& cursor, int32_t width) {
        return static_cast<int32_t>(read_field(context, cursor, width));
    };
    apply.clear_script_word = [](void*, KingdomsUnit&) {};
    apply.reparent = [](void* context, const session::CarryLink* link, uint32_t) {
        auto& reading = *static_cast<Reading*>(context);
        reading.carried = true;
        reading.link = *link;
    };
    apply.motion_record = [](void* context, KingdomsUnit&) {
        return &static_cast<Reading*>(context)->world->motion;
    };
    apply.activity.context = &reading;
    apply.activity.start_script = [](void*, uint32_t, const char*, int32_t, int32_t) {};
    apply.activity.walk_callbacks = [](void*, KingdomsUnit&, int32_t) {};
    apply.activity.player_from_ref = [](void* context, uint32_t) {
        return &static_cast<Reading*>(context)->world->game->players[2];
    };
    oa::kingdoms::sim::map::MapWorld map{};
    oa::kingdoms::sim::map::FootprintHooks footprints{};
    session::sim_apply_full_unit_state(
        world.env, cursor, unit, kExperienceBits, map, footprints, apply
    );
    const auto last = oa::netgame::bit_reader_bits_consumed(&reader);
    const auto room = reader.size * 8;
    const bool inside =
        !oa::netgame::bit_reader_overrun(&reader) && last <= room && room - last < 8;
    OA_CHECK(inside);
    if (!inside)
        return;
    if (unit.flags & OA_KINGDOMS_UNIT_ALIVE)
        ++walk.totals->live;
    if (reading.dying == 1)
        unit.flags |= OA_KINGDOMS_UNIT_DYING;

    KingdomsUnit carrier{};
    movement::UnitLinks links{};
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.type_index < world.defs.size()) {
        links.definition = &world.defs[unit.type_index];
        links.motion = &world.motion;
    }
    if (reading.carried) {
        ++walk.totals->carried;
        carrier.flags = OA_KINGDOMS_UNIT_ALIVE;
        carrier.slot_index = reading.link.other;
        unit.carrier = 1;
        unit.attach_piece = reading.link.piece;
        links.carrier = &carrier;
    }
    records::UnitStateHooks hooks{};
    hooks.context = &reading;
    hooks.veteran_level = [](void* context, const KingdomsUnit&) {
        return static_cast<int32_t>(static_cast<Reading*>(context)->veteran);
    };
    std::array<uint8_t, 64> packed{};
    oa::netgame::BitWriter writer{};
    oa::netgame::bit_writer_init(&writer, packed.data(), packed.size() / 4);
    records::net_write_unit_full_state(writer, *world.game, &unit, links, hooks);
    const auto written = static_cast<std::size_t>(writer.word_index) * 32u + writer.bit_position;
    const bool equal = writer.error == WireError::ok && written == last - first &&
                       same_bits({reader.base, reader.size}, first, packed, written);
    if (equal)
        ++walk.totals->equal;
    else
        std::fprintf(stderr, "full unit of type %u not written back\n", unit.type_index);
}

status::UnitStreamHooks receive_hooks(Reading& walk) {
    status::UnitStreamHooks hooks{};
    hooks.context = &walk;
    hooks.delta = [](void*, KingdomsUnit&, oa::netgame::BitReader&) {
        // No unit of this walk is a live remote unit with a movement record.
        OA_CHECK(false);
    };
    hooks.ground = [](void* context, oa::netgame::BitReader& reader) {
        auto& walk = *static_cast<Reading*>(context);
        ++walk.totals->ground;
        movement::RemotePath scratch{};
        status::net_read_discarded_unit_delta(scratch, reader, walk.world->widths);
    };
    hooks.flyer = [](void* context, oa::netgame::BitReader&) {
        // The recordings hold no flier's movement record; nothing here reads one.
        ++static_cast<Reading*>(context)->totals->flyer;
        OA_CHECK(false);
    };
    hooks.release_flyer = [](void*) {};
    hooks.move = [](void*, KingdomsUnit&) {};
    hooks.settle = [](void*, KingdomsUnit&) {};
    hooks.full = read_full;
    return hooks;
}

void play(
    const Stream& stream,
    const units::UnitTable& installed,
    const oa::AssetStore& store,
    Totals& totals
) {
    const auto names = catalogue(stream);
    const auto map = map_name(stream);
    const auto widths = map_widths(store, map);
    OA_CHECK(!names.empty());
    OA_CHECK(widths.has_value());
    if (names.empty() || !widths)
        return;
    World world;
    world.widths = *widths;
    world.defs.resize(names.size() + 1);
    for (std::size_t type = 1; type <= names.size(); ++type) {
        const auto* found = static_cast<const units::LoadedUnit*>(nullptr);
        for (const auto& row : installed.units)
            if (lower(row.stem) == names[type - 1])
                found = &row;
        OA_CHECK(found != nullptr);
        if (found == nullptr)
            return;
        world.defs[type] = found->def;
    }
    auto& game = *world.game;
    game.unit_def_count = static_cast<int32_t>(world.defs.size());
    game.type_id_bits = static_cast<uint32_t>(std::bit_width(names.size()));
    auto& sender = game.players[0];
    sender.occupied = 1;
    sender.units_begin = 1;
    sender.units_end = kWindow;
    world.env.game = &game;
    world.env.units = world.slots.data();
    world.env.unit_count = static_cast<int32_t>(world.slots.size());
    world.env.defs = world.defs.data();
    world.env.def_count = static_cast<int32_t>(world.defs.size());
    world.settings.unit_modulus = 1;

    Totals part{};
    Reading walk{&world, &part};
    for (const auto& record : stream.records) {
        if (record.empty() || record[0] != kStateType)
            continue;
        ++part.states;
        // Every other slot holds a live unit, so a carrier the record names is alive.
        for (auto& unit : world.slots) {
            unit = {};
            unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        }
        world.slots[sender.units_begin] = {};
        const auto error = status::net_apply_unit_state(
            world.env, &sender, record, world.settings, receive_hooks(walk)
        );
        OA_CHECK(error == WireError::ok);
        if (error == WireError::ok)
            ++part.applied;
    }
    std::printf(
        "%s map \"%s\" widths %d %d names %zu type bits %u: unit states %d applied %d, "
        "movement records %d, full units %d live %d carried %d written back %d\n",
        stream.name.c_str(),
        map.c_str(),
        widths->horizontal,
        widths->vertical,
        names.size(),
        game.type_id_bits,
        part.states,
        part.applied,
        part.ground,
        part.full,
        part.live,
        part.carried,
        part.equal
    );
    OA_CHECK(part.applied == part.states);
    OA_CHECK(part.equal == part.full);
    totals.states += part.states;
    totals.applied += part.applied;
    totals.ground += part.ground;
    totals.flyer += part.flyer;
    totals.full += part.full;
    totals.equal += part.equal;
    totals.live += part.live;
    totals.carried += part.carried;
}

std::filesystem::path find(const std::filesystem::path& root, const char* name) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root))
        if (entry.is_regular_file() && entry.path().filename() == name)
            return entry.path();
    return {};
}

} // namespace

int main() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "kingdoms match streams", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("kingdoms match streams"));
    store.discover(oa::kingdoms_discovery_plan());
    units::UnitTable installed;
    OA_CHECK(units::load_installed(store, units::UnitSet::standard, &installed, nullptr, nullptr));

    Totals captures{};
    for (const char* scenario : kScenarios)
        for (const char* role : {"host.pcap", "join.pcap"})
            play(read_capture(corpus / "captures" / scenario / role), installed, store, captures);
    Totals relay{};
    for (const char* name : kRelayStreams) {
        const auto path = find(corpus, name);
        OA_CHECK(!path.empty());
        if (!path.empty())
            play(read_relay(path), installed, store, relay);
    }
    std::printf(
        "captures: unit states %d, movement records %d, full units %d written back %d\n",
        captures.states,
        captures.ground,
        captures.full,
        captures.equal
    );
    std::printf(
        "relay: unit states %d, movement records %d, full units %d live %d written back %d\n",
        relay.states,
        relay.ground,
        relay.full,
        relay.live,
        relay.equal
    );
    OA_CHECK(captures.states == kCaptureStates);
    OA_CHECK(captures.ground == kCaptureMovements);
    OA_CHECK(relay.states == kRelayStates);
    OA_CHECK(relay.ground == kRelayMovements);
    OA_CHECK(relay.carried == kRelayCarried);
    OA_CHECK(captures.flyer == 0 && relay.flyer == 0);
    return oa::test::check_exit_status();
}
