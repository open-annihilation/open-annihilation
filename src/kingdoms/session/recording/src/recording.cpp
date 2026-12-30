// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads a captured Kingdoms game. Each sealed datagram is opened with the
// Kingdoms condenser, split with the Kingdoms record sizes, and sent again.

#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/session/recording.hpp"

#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"

#include "oa/base/threads.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/netgame/match_records/shaped.hpp"
#include "oa/netgame/transport/dplay/engine.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/netgame/transport/presence.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace oa::kingdoms::session::recording {
namespace {

namespace net = oa::netgame;
namespace dplay = oa::netgame::dplay;
namespace shared = oa::netgame::match_records;
namespace transport = oa::kingdoms::netgame::transport;

constexpr char kUnreadable[] = "The recording could not be read.";
constexpr char kIncomplete[] = "The recording is incomplete.";
constexpr char kClosed[] = "The recording has a message that does not open.";
constexpr char kUnknown[] = "The recording has a record this game does not accept.";
constexpr char kTail[] = "The recording has bytes after its last record.";
constexpr char kDatagram[] = "The recording does not send back to the same bytes.";
constexpr int kSenders = 16;
constexpr int kRosterSeats = 10;
/// The most a recorded game may hold: many hours of the largest battles.
constexpr std::size_t kGameFileLimit = std::size_t{512} << 20;

namespace records = oa::kingdoms::netgame::records;
namespace wire = records::wire;
namespace record_type = records::record_type;
namespace defs = oa::kingdoms::data::defs_units;
namespace state = sim::core::session;

constexpr uint8_t kCatalogueSeat = 1;
constexpr unsigned kLevelBits = 4;
constexpr unsigned kCarrierBits = 15;
constexpr auto kFullStart = net::unit_state_header_bytes + sizeof(uint16_t);

/// The installation check_against named, and its lock.
oa::base::threads::Mutex named_lock;
std::optional<std::string> named_folder;

/// Gives the folder of the installation recordings are checked against.
std::optional<std::string> checked_folder() {
    const oa::base::threads::LockGuard guard(named_lock);
    return named_folder ? named_folder : oa::platform::environment_value("OA_KINGDOMS_GAME_DIR");
}

/// Holds the catalogue from the loading messages and one off-map unit for the codec.
/// The catalogue and the writer share a local seat. No message leaves the reader.
struct Rewrite {
    KingdomsGame game{};
    records::RecordSession delivery{game};
    sim::core::units::MissionHeader mission{};
    KingdomsNetPlayerSetup seats[OA_KINGDOMS_PLAYER_COUNT]{};
    records::UnitNameExchange catalogue{delivery, mission, seats};
    std::vector<records::UnitName> names;
    defs::UnitSet balance{defs::UnitSet::standard};
    std::vector<KingdomsUnitDef> definitions;
    std::vector<KingdomsUnit> carriers;
    sim::core::units::UnitEnv world{};
    std::vector<uint8_t> bytes;
    bool started{};
    bool complete{true};

    /// Collects broadcasts in memory and discards catalogue acknowledgements.
    Rewrite() {
        game.players[0].occupied = 1;
        game.players[0].status = 1;
        game.players[0].directplay_id = 1;
        game.send_enable = OA_KINGDOMS_SEND_ENABLE;
        delivery.queued = true;
        delivery.hooks.context = this;
        delivery.hooks.enqueue = [](void* ctx, uint32_t, std::span<const uint8_t> sent) {
            static_cast<Rewrite*>(ctx)->bytes.assign(sent.begin(), sent.end());
            return 1u;
        };
        delivery.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) {
            return 0u;
        };
        catalogue.hooks.filter = [](void*, records::UnitNameList) {};
        world.game = &game;
        // An empty map keeps the unit off the grid. There is no motion clock or footprint.
        world.map.game = &game;
        world.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        world.footprint.retarget_grid_link = [](void*, KingdomsUnit&, uint32_t) {};
        world.footprint.note_motion_tick = [](void*, oa_ref32, uint32_t) {};
    }
};

/// Collects the distinct names in the recording before the first full state.
void note_catalogue(Rewrite& check, std::span<const uint8_t> record) {
    if (check.started || !check.complete)
        return;
    if (record.front() == record_type::player_setup && record.size() == sizeof(wire::PlayerSetup)) {
        wire::PlayerSetup setup{};
        std::memcpy(&setup, record.data(), sizeof setup);
        if (setup.info.host)
            check.balance = (setup.info.flags_hi & OA_KINGDOMS_INFO_HI_CRUSADES)
                                ? defs::UnitSet::crusades
                                : defs::UnitSet::standard;
    }
    if (record.front() != record_type::unit_names)
        return;
    // The checksum has a 16-bit count. Even a one-letter key needs a separator
    // or a terminator. Reserve enough for the entire batch before appending it.
    if (check.names.empty()) {
        check.names.resize(UINT16_MAX);
        check.catalogue.storage[kCatalogueSeat] = check.names;
    }
    const auto end = check.catalogue.list.names[kCatalogueSeat].names_end;
    if (end + record.size() / 2 > check.names.size() ||
        !records::net_accept_unit_name_list(check.catalogue, record, kCatalogueSeat))
        check.complete = false;
}

/// Resolves the recorded type numbers in match order. Only the movement list
/// needs map coordinates. Full states use the catalogue width and absolute positions.
bool resolve_types(Rewrite& check) {
    const auto& slots = check.catalogue.list.names[kCatalogueSeat];
    const auto folder = checked_folder();
    if (!check.complete || !slots.names_begin || !folder || folder->empty())
        return false;
    // Several recordings can share the installed tables, but never their type numbers.
    static thread_local std::string loaded_folder;
    static thread_local defs::UnitSet loaded_balance{};
    static thread_local defs::UnitTable installed;
    if (loaded_folder != *folder || loaded_balance != check.balance) {
        loaded_folder.clear();
        try {
            oa::AssetStore store(oa::platform::path_from_utf8(*folder));
            store.discover(oa::kingdoms_discovery_plan());
            if (!defs::load_installed(store, check.balance, &installed, nullptr, nullptr))
                return false;
        } catch (const std::runtime_error&) {
            return false;
        }
        loaded_folder = *folder;
        loaded_balance = check.balance;
    }
    // Type zero is the empty slot.
    check.definitions.emplace_back();
    for (const auto& key : std::span(check.names).first(slots.names_end - slots.names_begin)) {
        const auto* row = defs::find_by_unitname(&installed, key.text);
        if (!row)
            row = defs::find_by_stem(&installed, key.text);
        if (!row)
            return false;
        check.definitions.push_back(row->def);
    }
    std::sort(
        check.definitions.begin() + 1, check.definitions.end(), [](const auto& a, const auto& b) {
            return oa::formats::tdf::compare_nocase(a.unitname, b.unitname) < 0;
        }
    );
    check.game.type_id_bits = std::bit_width(static_cast<uint32_t>(check.definitions.size()));
    check.world.defs = check.definitions.data();
    check.world.def_count = static_cast<int32_t>(check.definitions.size());
    return true;
}

/// Keeps fields that applying a state to a running match would consume.
struct FullState {
    Rewrite& check;
    net::BitReader reader{};
    KingdomsUnit unit{};
    sim::movement::Motion motion{};
    int32_t level{};
    bool invalid{};
    bool lost_carrier{};
};

/// Places the named type in the rotating slot before the codec updates it.
/// A carried unit needs a live addressable carrier even in a sent-only file.
uint32_t take_field(void* context, sim::core::remote::BitCursor&, int32_t width) {
    auto& full = *static_cast<FullState*>(context);
    auto& check = full.check;
    const bool first = net::bit_reader_bits_consumed(&full.reader) == 0;
    const auto value = net::bit_reader_read(&full.reader, static_cast<unsigned>(width));
    if (first) {
        if (value >= check.definitions.size()) {
            full.invalid = true;
            return 0;
        }
        if (value) {
            full.unit.type_index = static_cast<uint16_t>(value);
            full.unit.def = value;
            full.unit.flags = OA_KINGDOMS_UNIT_ALIVE;
            full.unit.motion = check.definitions[value].bmcode == 1;
        }
    } else if (width == kLevelBits) {
        full.level = static_cast<int32_t>(value);
    } else if (width == kCarrierBits) {
        // A sender names slot zero for a carrier that has died, and the codec stops
        // there. A stand-in carries the unit until the state is sent again.
        full.lost_carrier = value == 0;
        const auto slot = std::max(value, 1u);
        if (check.carriers.size() <= slot) {
            check.carriers.resize(slot + 1);
            check.world.units = check.carriers.data();
            check.world.unit_count = static_cast<int32_t>(check.carriers.size());
        }
        auto& carrier = check.carriers[slot];
        carrier.flags = OA_KINGDOMS_UNIT_ALIVE;
        carrier.slot_index = static_cast<uint16_t>(slot);
        return slot;
    }
    return value;
}

/// Applies a plain state and sends the one-slot rotation through the match writer.
void rewrite_state(Rewrite& check, const Record& record) {
    FullState full{check};
    const auto body = record.bytes.subspan(kFullStart);
    net::bit_reader_init(&full.reader, body.data(), body.size());
    sim::core::remote::BitCursor cursor{};
    cursor.stream = &full;
    cursor.single_bit = [](void* ctx) -> uint32_t {
        auto& state = *static_cast<FullState*>(ctx);
        const bool dying =
            net::bit_reader_bits_consumed(&state.reader) == state.check.game.type_id_bits;
        const bool bit = net::bit_reader_read_bit(&state.reader);
        if (dying && bit)
            state.unit.flags |= OA_KINGDOMS_UNIT_DYING;
        return bit;
    };
    state::ApplyHooks apply{};
    apply.context = &full;
    apply.read_bits = take_field;
    apply.read_signed_bits = [](void* ctx, sim::core::remote::BitCursor&, int32_t width) {
        return static_cast<int32_t>(net::bit_reader_read_signed(
            &static_cast<FullState*>(ctx)->reader, static_cast<unsigned>(width)
        ));
    };
    apply.reparent = [](void* ctx, const state::CarryLink* link, uint32_t) {
        auto& unit = static_cast<FullState*>(ctx)->unit;
        unit.carrier = link->other;
        unit.attach_piece = link->piece;
    };
    apply.motion_record = [](void* ctx, KingdomsUnit&) {
        return &static_cast<FullState*>(ctx)->motion;
    };
    // The recording has no live scripts, callbacks or seat to notify.
    apply.clear_script_word = [](void*, KingdomsUnit&) {};
    apply.activity.context = &check.game;
    apply.activity.player_from_ref = [](void* ctx, oa_ref32) {
        return &static_cast<KingdomsGame*>(ctx)->players[kCatalogueSeat];
    };
    apply.activity.start_script = [](void*, uint32_t, const char*, int32_t, int32_t) {};
    apply.activity.walk_callbacks = [](void*, KingdomsUnit&, int32_t) {};
    auto& world = check.world;
    state::sim_apply_full_unit_state(
        world, cursor, full.unit, kLevelBits, world.map, world.footprint, apply
    );
    if (full.invalid || net::bit_reader_overrun(&full.reader))
        return;
    sim::movement::UnitLinks links{};
    links.definition = &check.definitions[full.unit.type_index];
    links.motion = &full.motion;
    if (full.unit.carrier) {
        auto& carrier = check.carriers[full.unit.carrier];
        if (full.lost_carrier)
            carrier.flags = 0;
        links.carrier = &carrier;
    }
    records::UnitStateHooks hooks{};
    hooks.context = &full;
    hooks.veteran_level = [](void* ctx, const KingdomsUnit&) {
        return static_cast<FullState*>(ctx)->level;
    };
    records::UnitStateCursors cursors{};
    check.game.sim_tick = record.tick;
    records::net_send_unit_state(
        check.delivery,
        cursors,
        check.game.players[0],
        {},
        {&full.unit, &full.unit},
        {&links, 1},
        hooks
    );
}

struct Walk {
    std::unique_ptr<Rewrite> check = std::make_unique<Rewrite>();
    Read* read{};
    Frames* frames{};
    bool (*on_record)(void*, const Record&){};
    void* hook{};
    bool stop{};
    game_file::BroadcastCopies broadcasts{};
    std::optional<uint32_t> sent_tick{};
    bool saw_tick{};
    uint32_t last_tick{};
    uint32_t sender_id[kSenders]{};
    uint32_t sender_tick[kSenders]{};
    int sender_n{};
    uint32_t seat_id[kRosterSeats]{};
    int seat_index[kRosterSeats]{};
    int seat_n{};
};

struct Sent {
    std::vector<uint8_t> bytes;
};

bool same(std::span<const uint8_t> left, std::span<const uint8_t> right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin());
}

/// True when the datagrams differ only in the unused literal after the end marker.
bool clear_tail_difference(std::span<const uint8_t> sent, std::span<const uint8_t> captured) {
    constexpr auto tail = net::condenser_clear_tail_bytes;
    if (sent.size() != captured.size() || sent.size() < tail)
        return false;
    const auto last = sent.size() - 1;
    for (std::size_t i = 0; i < last; ++i) {
        if (sent[i] != captured[i])
            return false;
    }
    return sent[last] == 0 && captured[last] != 0 && sent[last - 1] == 0 && sent[last - 2] == 0;
}

uint32_t
capture_send(void* context, uint32_t, uint32_t, uint32_t, const uint8_t* data, uint32_t size) {
    auto& sent = *static_cast<Sent*>(context);
    sent.bytes.assign(data, data + size);
    return net::transport_result::ok;
}

void fail(Read& read, const char* problem) {
    if (read.problem.empty())
        read.problem = problem;
}

int seat_of(const Walk& walk, uint32_t id) {
    for (int i = 0; i < walk.seat_n; ++i) {
        if (walk.seat_id[i] == id)
            return walk.seat_index[i];
    }
    return -1;
}

uint32_t remembered_tick(const Walk& walk, uint32_t sender) {
    for (int i = 0; i < walk.sender_n; ++i) {
        if (walk.sender_id[i] == sender)
            return walk.sender_tick[i];
    }
    return 0;
}

void remember_tick(Walk& walk, uint32_t sender, uint32_t tick) {
    for (int i = 0; i < walk.sender_n; ++i) {
        if (walk.sender_id[i] == sender) {
            walk.sender_tick[i] = tick;
            return;
        }
    }
    if (walk.sender_n >= kSenders)
        return;
    walk.sender_id[walk.sender_n] = sender;
    walk.sender_tick[walk.sender_n] = tick;
    ++walk.sender_n;
}

void note_roster(Walk& walk, std::span<const uint8_t> record) {
    if (record.size() != 51 || record[0] != record_type::roster)
        return;
    walk.seat_n = 0;
    for (int seat = 0; seat < kRosterSeats; ++seat) {
        const auto id = net::load_u32(record.data() + 1 + static_cast<std::size_t>(seat) * 5);
        if (id == 0)
            continue;
        walk.seat_id[walk.seat_n] = id;
        walk.seat_index[walk.seat_n] = seat;
        ++walk.seat_n;
    }
}

/// Visits a packed number through an aligned local in both directions.
template <class Visitor, class T>
T number(Visitor& visitor, T value) {
    if constexpr (std::is_same_v<T, uint16_t>)
        visitor.u16(value);
    else if constexpr (std::is_same_v<T, int16_t>)
        visitor.i16(value);
    else {
        static_assert(std::is_same_v<T, uint32_t>);
        visitor.u32(value);
    }
    return value;
}

/// Reads and writes a fixed body with the same field visitor and the match's length.
template <class Body, class Visit>
void rewrite_body(Rewrite& check, std::span<const uint8_t> record, Visit visit) {
    const auto type = record.front();
    constexpr auto layout = records::kingdoms_record_layout();
    const auto length = layout.length[type];
    Body body{};
    if (shared::decode_shaped(record.data(), record.size(), type, length, &body, visit) !=
        net::WireError::ok)
        return;
    check.bytes.resize(length);
    if (shared::encode_shaped(body, type, length, check.bytes.data(), length, nullptr, visit) !=
        net::WireError::ok)
        check.bytes.clear();
}

/// Recreates the firing unit for the two records that the session sends directly.
void rewrite_weapon(Rewrite& check, std::span<const uint8_t> record) {
    KingdomsNetSession network{};
    KingdomsPlayerInfo players[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    records::Session session{check.game, network, check.world, players, {}};
    session.hooks.context = &check;
    session.hooks.broadcast =
        [](void* ctx, uint32_t id, std::span<const uint8_t> bytes, records::Delivery) {
            return records::net_broadcast_record(static_cast<Rewrite*>(ctx)->delivery, id, bytes);
        };
    KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.seat = 1;
    if (record.size() == sizeof(wire::AimMessage)) {
        wire::AimMessage aim{};
        std::memcpy(&aim, record.data(), sizeof aim);
        unit.slot_index = net::load_u16(aim.unit);
        records::net_send_aim(session, unit, aim.heading << 8, aim.pitch << 8, aim.slot);
    } else if (record.size() == sizeof(wire::FireMessage)) {
        wire::FireMessage fire{};
        std::memcpy(&fire, record.data(), sizeof fire);
        unit.slot_index = net::load_u16(fire.unit);
        records::net_send_fire(session, unit, fire.slot);
    }
}

/// Writes fixed messages using the pinned fields of the Kingdoms session.
void field_rewrite(Rewrite& check, std::span<const uint8_t> record) {
    const auto visit = [](auto& visitor, auto& fields) { shared::visit_fields(visitor, fields); };
    switch (record.front()) {
    case record_type::carry:
        return rewrite_body<KingdomsCarryRecord>(check, record, [](auto& v, auto& r) {
            v.bytes(r.child);
            v.bytes(r.parent);
            v.i8(r.piece);
            v.u8(r.mode);
        });
    case record_type::hit:
        return rewrite_body<sim::combat::HitRecord>(check, record, [](auto& v, auto& r) {
            r.target = number(v, r.target);
            r.source = number(v, r.source);
            r.amount = number(v, r.amount);
            v.u8(r.direction);
            v.u8(r.kind);
        });
    case record_type::death:
        return rewrite_body<sim::core::pool::KillRecord>(check, record, [](auto& v, auto& r) {
            r.slot = number(v, r.slot);
            r.credit_word = number(v, r.credit_word);
            r.killer_slot = number(v, r.killer_slot);
            v.i8(r.severity);
            v.u8(r.wreck);
        });
    case record_type::projectile:
        return rewrite_body<sim::combat::ProjectileNotice>(check, record, [](auto& v, auto& r) {
            r.x = number(v, r.x);
            r.y = number(v, r.y);
            r.z = number(v, r.z);
            v.u8(r.aim_a);
            v.u8(r.aim_b);
            r.shooter = number(v, r.shooter);
            r.target = number(v, r.target);
            v.u8(r.weapon_index);
        });
    case record_type::feature:
        return rewrite_body<shared::FeatureEvent<record_type::feature>>(check, record, visit);
    case record_type::tile_damage:
        return rewrite_body<wire::TileDamage>(check, record, [](auto& v, auto& r) {
            v.bytes(r.x);
            v.bytes(r.z);
            v.bytes(r.amount);
            v.u8(r.kind);
        });
    case record_type::script:
        return rewrite_body<shared::CobStart<record_type::script>>(check, record, visit);
    case record_type::aim:
    case record_type::fire:
        return rewrite_weapon(check, record);
    case record_type::activity:
        return rewrite_body<sim::orders::ActivityNotice>(check, record, [](auto& v, auto& r) {
            r.slot = number(v, r.slot);
            v.u8(r.activity);
        });
    case record_type::completion:
        return rewrite_body<shared::BuilderLink<record_type::completion>>(check, record, visit);
    case record_type::colour_request:
        return rewrite_body<shared::PlayerValueRequest<record_type::colour_request>>(
            check, record, visit
        );
    case record_type::colour_reply:
        return rewrite_body<shared::PlayerValueReply<record_type::colour_reply>>(
            check, record, visit
        );
    case record_type::speed:
    case record_type::player_status_reply:
        return rewrite_body<wire::PairMessage>(check, record, [](auto& v, auto& r) {
            v.u8(r.first);
            v.u8(r.second);
        });
    case record_type::reject:
        return rewrite_body<shared::Reject<record_type::reject>>(check, record, visit);
    case record_type::disconnect:
        return rewrite_body<shared::DisconnectNotice<record_type::disconnect>>(
            check, record, visit
        );
    case record_type::group_request:
        return rewrite_body<shared::MachineGroupRequest<record_type::group_request>>(
            check, record, visit
        );
    }
}

void note_record(
    Walk& walk,
    std::span<const uint8_t> record,
    uint32_t sequence,
    std::optional<uint32_t> skirmish_tick = {}
) {
    auto& read = *walk.read;
    if (record.empty()) {
        ++read.tails;
        fail(read, kTail);
        return;
    }
    const auto type = record[0];
    if (type >= type_slots) {
        ++read.unknown;
        fail(read, kUnknown);
        return;
    }
    ++read.records;
    ++read.by_type[type];
    note_roster(walk, record);
    Record yielded;
    yielded.delta = walk.frames->delta;
    yielded.direction = walk.frames->direction;
    yielded.sender = walk.frames->sender;
    yielded.target = walk.frames->target;
    yielded.seat = seat_of(walk, walk.frames->sender);
    yielded.sequence = sequence;
    yielded.bytes = record;
    yielded.frame_at = walk.frames->frame_at;
    yielded.frame_size = walk.frames->frame_size;
    if (type == record_type::unit_state && record.size() >= 7) {
        yielded.tick = skirmish_tick.value_or(net::load_u32(record.data() + 3));
        yielded.states_tick = true;
        remember_tick(walk, yielded.sender, yielded.tick);
        if (!walk.saw_tick || yielded.tick > walk.last_tick)
            walk.last_tick = yielded.tick;
        walk.saw_tick = true;
    } else {
        yielded.tick = skirmish_tick.value_or(remembered_tick(walk, yielded.sender));
    }
    auto& check = *walk.check;
    note_catalogue(check, record);
    check.bytes.clear();
    bool owed = owed_reason(type) != nullptr;
    if (type == record_type::unit_state) {
        if (record.size() < kFullStart) {
            owed = false;
        } else if (net::load_u16(record.data() + net::unit_state_header_bytes) == UINT16_MAX) {
            if (!check.started) {
                check.started = true;
                // The installed definitions are the base game's, not a mod's.
                check.complete = read.mod.empty() && resolve_types(check);
            }
            owed = !check.complete;
            if (!owed)
                rewrite_state(check, yielded);
        }
    } else if (!owed) {
        field_rewrite(check, record);
    }
    yielded.rewritten = check.bytes;
    if (owed) {
        ++read.owed;
        ++read.owed_type[type];
    } else if (const auto problem = yielded.rewrite_problem(); !problem.empty()) {
        ++read.mismatches;
        fail(read, problem.c_str());
    } else {
        ++read.rewritten;
        ++read.rewritten_type[type];
    }
    if (walk.on_record != nullptr && !walk.stop && !walk.on_record(walk.hook, yielded))
        walk.stop = true;
}

bool take_datagram(Walk& walk, std::span<const uint8_t> sealed) {
    if (walk.stop)
        return true;
    auto& read = *walk.read;
    std::vector<uint8_t> clear;
    if (!walk.frames->open(sealed, clear)) {
        ++read.open_failures;
        fail(read, kClosed);
        return false;
    }
    std::vector<uint8_t> sent;
    if (!walk.frames->send_again(sealed, clear, sent)) {
        ++read.datagram_failures;
        fail(read, kDatagram);
        return false;
    }
    ++read.datagrams;
    if (sealed[0] == net::condenser_type_stored) {
        ++read.stored;
        if (!same(sent, sealed)) {
            ++read.datagram_failures;
            fail(read, kDatagram);
            return false;
        }
    } else {
        ++read.compressed;
        if (same(sent, sealed))
            ++read.identical;
        else if (clear_tail_difference(sent, sealed))
            ++read.clear_tails;
        else {
            ++read.datagram_failures;
            fail(read, kDatagram);
            return false;
        }
    }
    if (clear.size() < net::frame_header_bytes) {
        ++read.tails;
        fail(read, kTail);
        return false;
    }
    // Two Open Annihilation machines compare their mods in a frame of its own.
    // It is no record of the game.
    if (clear.size() > net::frame_header_bytes &&
        clear[net::frame_header_bytes] == net::presence_record_type)
        return true;
    // Older game files kept each copy sent to a different machine. The
    // first copy has already passed the record checks below.
    if (walk.sent_tick &&
        walk.broadcasts.repeated(*walk.sent_tick, walk.frames->sender, walk.frames->target, clear))
        return true;
    const auto sequence = net::load_u32(clear.data());
    auto ring = std::make_unique<net::PeerRecords>();
    net::UnpackOutcome outcome{};
    const auto error = transport::net_unpack_received_frame(
        *ring, clear, 0, walk.frames->sender, walk.frames->target, false, outcome
    );
    if (error != net::WireError::ok || outcome != net::UnpackOutcome::unpacked) {
        if (error == net::WireError::invalid_type || error == net::WireError::zero_length_record)
            ++read.unknown;
        else
            ++read.tails;
        fail(read, error == net::WireError::invalid_type ? kUnknown : kTail);
        return false;
    }
    std::vector<uint8_t> rebuilt(clear.begin(), clear.begin() + net::frame_header_bytes);
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    while (net::pop_due_record(ring.get(), 0, &data, &length)) {
        if (data == nullptr || length == 0) {
            ++read.tails;
            fail(read, kTail);
            return false;
        }
        const std::span<const uint8_t> record{data, length};
        note_record(walk, record, sequence);
        rebuilt.insert(rebuilt.end(), record.begin(), record.end());
        if (walk.stop)
            return true;
    }
    if (!same(rebuilt, clear)) {
        ++read.tails;
        fail(read, kTail);
        return false;
    }
    return read.problem.empty();
}

bool deliver_sealed(void* hook, std::span<const uint8_t> sealed) {
    return take_datagram(*static_cast<Walk*>(hook), sealed);
}

/// Keeps the name a join message or the host's player list gives a player.
/// The machine's own system player has no name to show.
void note_player(Read& read, const net::dplay::PlayerInfo& player) {
    if (player.flags & net::dplay::player_flag::system_player)
        return;
    const std::string_view name = player.has_long_name ? player.long_name : player.short_name;
    if (!name.empty())
        read.named.push_back({player.id, std::string(name)});
}

void take_session_message(void* hook, std::span<const uint8_t> bytes) {
    auto& walk = *static_cast<Walk*>(hook);
    const auto message = std::make_unique<net::dplay::Message>();
    if (net::dplay::decode_message(bytes.data(), bytes.size(), message.get()) !=
        net::dplay::ParseError::ok)
        return;
    if (message->command == net::dplay::command::create_player)
        note_player(*walk.read, message->player);
    else if (message->command == net::dplay::command::super_enum_players_reply)
        for (const auto& player : std::span(message->roster).first(message->roster_count))
            note_player(*walk.read, player);
}

/// Notes the player a player chunk names. A player without a name has none to show.
void name_player(Read& read, std::span<const uint8_t> payload) {
    if (payload.size() <= sizeof(uint32_t))
        return;
    const auto name = payload.subspan(sizeof(uint32_t));
    read.named.push_back(
        {net::load_u32(payload.data()),
         std::string(reinterpret_cast<const char*>(name.data()), name.size())}
    );
}

/// Reads a recorded game's chunks in order. The last chunk may be cut short: a
/// game that ended in a crash plays as far as its file goes.
void walk_game(Walk& walk, std::span<const uint8_t> view) {
    auto& read = *walk.read;
    auto& frames = *walk.frames;
    game_file::Header header;
    std::size_t at = 0;
    if (const auto* problem = game_file::take_header(view, header, at)) {
        read.problem = problem;
        return;
    }
    read.map = header.map;
    read.game = header.game;
    read.player = header.player;
    read.mod = header.mod;
    frames.base = view.data();
    const auto layout = oa::kingdoms::netgame::records::kingdoms_record_layout();
    CaptureCounts counts;
    const auto ignore = [](std::span<const uint8_t>) { return true; };
    game_file::Chunk chunk;
    uint32_t before = 0;
    auto next = game_file::next_chunk(view, at, chunk);
    for (; next == game_file::Next::chunk && !walk.stop;
         next = game_file::next_chunk(view, at, chunk)) {
        using enum game_file::ChunkKind;
        frames.delta = chunk.ms - before;
        before = chunk.ms;
        const auto payload = chunk.payload;
        const bool relayed_payload = chunk.kind == relayed;
        if (chunk.kind == sent || chunk.kind == received || relayed_payload) {
            walk.sent_tick = chunk.kind == sent ? std::optional{chunk.tick} : std::nullopt;
            frames.direction = relayed_payload ? chunk.direction : chunk.kind == received;
            read.relayed = read.relayed || relayed_payload;
            const auto framing = relayed_payload ? CaptureFraming::relay : CaptureFraming::datagram;
            if (!split_capture_payload(payload, &layout, counts, framing, ignore, frames)) {
                fail(read, kIncomplete);
                return;
            }
        } else if (chunk.kind == skirmish) {
            uint16_t length = 0;
            if (!chunk.direction || chunk.direction > OA_KINGDOMS_PLAYER_COUNT ||
                net::record_wire_length(payload.data(), payload.size(), &length, &layout) !=
                    net::WireError::ok ||
                length != payload.size()) {
                fail(read, kIncomplete);
                return;
            }
            frames.sender = chunk.direction;
            frames.target = 0;
            // The death notice embeds the live room's zero-based player id. Map
            // it like the sender and player list, leaving the no-player id alone.
            if (payload.front() == record_type::death) {
                sim::core::pool::KillRecord kill{};
                if (payload.size() != sizeof kill) {
                    fail(read, kIncomplete);
                    return;
                }
                std::memcpy(&kill, payload.data(), sizeof kill);
                if (kill.credit_word < OA_KINGDOMS_PLAYER_COUNT)
                    kill.credit_word =
                        game_file::skirmish_id(static_cast<uint8_t>(kill.credit_word));
                const auto bytes = std::bit_cast<std::array<uint8_t, sizeof kill>>(kill);
                note_record(walk, bytes, 0, chunk.tick);
            } else {
                note_record(walk, payload, 0, chunk.tick);
            }
        } else if (chunk.kind == mutators) {
            if (!read.mutators.loadout.empty() || payload.size() <= sizeof(uint32_t)) {
                fail(read, kIncomplete);
                return;
            }
            read.mutators.seed = net::load_u32(payload.data());
            const auto text = payload.subspan(sizeof(uint32_t));
            read.mutators.loadout.assign(reinterpret_cast<const char*>(text.data()), text.size());
        } else if (chunk.kind == player) {
            name_player(read, payload);
        } else if (chunk.kind == left && payload.size() >= sizeof(uint32_t)) {
            read.left.push_back({net::load_u32(payload.data()), chunk.tick});
        } else if (chunk.kind == end)
            return;
    }
    if (next == game_file::Next::bad)
        fail(read, kIncomplete);
}

void finish(Walk& walk) {
    auto& read = *walk.read;
    if (!read.problem.empty())
        return;
    if (walk.saw_tick) {
        read.last_tick = walk.last_tick;
        read.length = std::to_string(walk.last_tick) + " ticks";
    } else if (read.records == 1)
        read.length = "1 record";
    else if (read.records > 1)
        read.length = std::to_string(read.records) + " records";
}

} // namespace

namespace net = oa::netgame;
namespace dplay = oa::netgame::dplay;
namespace transport = oa::kingdoms::netgame::transport;

struct Frames::Pipe {
    std::unique_ptr<dplay::Engine> engine = std::make_unique<dplay::Engine>();
    net::session::Session session{};
    net::Condenser condenser{};
    net::TrafficStats stats{};
    std::vector<uint8_t> buffer;

    Pipe() {
        session.initialized = true;
        session.backend.engine = engine.get();
    }
};

void check_against(const std::filesystem::path& folder) {
    const oa::base::threads::LockGuard guard(named_lock);
    named_folder = oa::platform::path_to_utf8(folder);
}

std::string Record::rewrite_problem() const {
    const auto [left, right] =
        std::mismatch(bytes.begin(), bytes.end(), rewritten.begin(), rewritten.end());
    if (left == bytes.end() && right == rewritten.end())
        return {};
    char message[128];
    std::snprintf(
        message,
        sizeof message,
        "Record 0x%02x in frame %u differs at byte offset %zu.",
        static_cast<unsigned>(bytes.empty() ? rewritten.front() : bytes.front()),
        static_cast<unsigned>(sequence),
        static_cast<std::size_t>(left - bytes.begin())
    );
    return message;
}

const char* owed_reason(uint8_t type) noexcept {
    switch (type) {
    case record_type::carry:
    case record_type::hit:
    case record_type::death:
    case record_type::projectile:
    case record_type::feature:
    case record_type::tile_damage:
    case record_type::script:
    case record_type::aim:
    case record_type::fire:
    case record_type::activity:
    case record_type::completion:
    case record_type::colour_request:
    case record_type::colour_reply:
    case record_type::speed:
    case record_type::reject:
    case record_type::disconnect:
    case record_type::group_request:
    case record_type::player_status_reply:
        return nullptr;
    case record_type::ping:
        return "the clock message is built from the tick and the clock, which the reader does not "
               "keep";
    case record_type::chat:
        return "no writer emits the captured chat text";
    case record_type::spawn:
        return "the spawn writer uses flags the reader does not store";
    case record_type::loaded:
        return "the loaded-roster writer does not read the ack the reader stores";
    case record_type::roster:
        return "the roster writer builds seats and start marks, not the stored flag bytes";
    case record_type::roster_reply:
        return "the reader stores the ack and drops the id, and nothing emits that ack";
    case record_type::player_setup:
        return "the setup writer sends the current seat block only when its checksum changes";
    case record_type::group_reply:
        return "the group reply is built from a request the reader does not keep";
    case record_type::player_status:
        return "the status writer fills positions from the seat and a request, not the stored "
               "positions";
    case record_type::load_state:
        return "the load writer uses progress and ready hooks, not the stored load state";
    case record_type::unit_state:
        return "movement deltas need navigator state, and plain states need the recorded catalogue "
               "and the definitions of the game without a mod";
    case record_type::unit_names:
        return "the name writer sends the next local batch, and the reader only appends names";
    default:
        break;
    }
    if (type >= 0x02 && type <= 0x2e)
        return "the records module has no writer that emits this record";
    return "the type is not a game record";
}

Frames::Frames() : pipe_(std::make_unique<Pipe>()) {
}

Frames::~Frames() = default;

bool Frames::open(std::span<const uint8_t> sealed, std::vector<uint8_t>& clear) {
    if (sealed.size() > dplay::receive_queue_bytes)
        return false;
    auto& engine = *pipe_->engine;
    engine.queue_head = 0;
    engine.queue_count = 1;
    engine.bytes_start = 0;
    engine.bytes_end = static_cast<uint32_t>(sealed.size());
    engine.queue[0] = {1, 19, 0, static_cast<uint32_t>(sealed.size())};
    std::copy(sealed.begin(), sealed.end(), engine.queue_bytes);
    net::condenser_init(&pipe_->condenser);
    pipe_->buffer.resize(std::max(sealed.size(), net::condenser_decoded_bytes));
    uint32_t size = static_cast<uint32_t>(pipe_->buffer.size());
    auto status = transport::net_decode_condenser_frame(
        pipe_->condenser, pipe_->session, pipe_->stats, pipe_->buffer.data(), size
    );
    if (status == net::transport_result::buffer_too_small && size > pipe_->buffer.size() &&
        size <= (1u << 20)) {
        pipe_->buffer.resize(size);
        size = static_cast<uint32_t>(pipe_->buffer.size());
        status = transport::net_decode_condenser_frame(
            pipe_->condenser, pipe_->session, pipe_->stats, pipe_->buffer.data(), size
        );
    }
    if (status != net::transport_result::ok || size == 0 || size > pipe_->buffer.size())
        return false;
    clear.assign(pipe_->buffer.begin(), pipe_->buffer.begin() + size);
    return true;
}

bool Frames::send_again(
    std::span<const uint8_t> sealed, std::span<const uint8_t> clear, std::vector<uint8_t>& sent
) {
    if (clear.size() + net::condenser_header_bytes > net::condenser_stage_bytes)
        return false;
    Sent holder;
    const net::NetTransport wire{&holder, capture_send, nullptr};
    net::condenser_init(&pipe_->condenser);
    pipe_->stats = {};
    const bool stored = sealed[0] == net::condenser_type_stored;
    if (!transport::net_log_send_size(
            pipe_->condenser, wire, pipe_->stats, 1, 19, clear, stored ? 1u : 0u, true, false, 0
        ))
        return false;
    sent = std::move(holder.bytes);
    return true;
}

Read walk_recording(
    const std::filesystem::path& path, void* hook, bool (*on_record)(void*, const Record&)
) {
    Read read;
    std::ifstream in(path, std::ios::binary);
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (!in || error) {
        read.problem = kUnreadable;
        return read;
    }
    if (size > kGameFileLimit) {
        read.problem = kRecordingTooLarge;
        read.past_limit = {.size = size, .limit = kGameFileLimit};
        return read;
    }
    std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in), {});
    const bool own = game_file::recognised(bytes);
    if (!own && bytes.size() > kRecordingExpandLimit) {
        read.problem = kRecordingTooLarge;
        read.past_limit = {.size = bytes.size(), .limit = kRecordingExpandLimit};
        return read;
    }
    std::vector<uint8_t> opened;
    std::span<const uint8_t> view = bytes;
    if (zstd_frame(bytes)) {
        if (!inflate_recording(bytes, opened)) {
            read.kind = Kind::relay;
            read.past_limit = frame_past_limit(bytes, opened);
            read.problem = read.past_limit.limit != 0 ? kRecordingTooLarge : kUnreadable;
            return read;
        }
        view = opened;
    }
    Frames frames;
    Walk walk;
    walk.read = &read;
    walk.frames = &frames;
    walk.on_record = on_record;
    walk.hook = hook;
    frames.deliver = deliver_sealed;
    frames.hook = &walk;
    frames.session_message = take_session_message;
    const auto layout = oa::kingdoms::netgame::records::kingdoms_record_layout();
    CaptureCounts counts;
    const auto ignore = [](std::span<const uint8_t>) { return true; };
    if (own) {
        read.kind = Kind::game;
        walk_game(walk, view);
    } else if (view.size() >= 4 && std::memcmp(view.data(), "CGR1", 4) == 0) {
        read.kind = Kind::relay;
        read.sent_only = true;
        read.relayed = true;
        std::vector<Cgr1Record> payloads;
        Cgr1Header header;
        if (!parse_cgr1(view, payloads, &header)) {
            read.problem = kIncomplete;
            return read;
        }
        read.player = header.player;
        read.game = header.game;
        frames.base = view.data();
        for (const auto& payload : payloads) {
            if (walk.stop)
                break;
            frames.delta = payload.delta;
            frames.direction = payload.direction;
            if (!split_capture_payload(
                    payload.payload, &layout, counts, CaptureFraming::relay, ignore, frames
                )) {
                if (read.problem.empty())
                    read.problem = kIncomplete;
                break;
            }
        }
    }
    finish(walk);
    return read;
}

Read read_file(const std::filesystem::path& path) {
    return walk_recording(path, nullptr, nullptr);
}

bool summarise_game(const std::filesystem::path& path, Summary& summary) {
    // The header and the players come first; the end chunk comes last.
    constexpr std::size_t front_bytes = std::size_t{64} << 10;
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return false;
    const auto size = static_cast<std::size_t>(in.tellg());
    std::vector<uint8_t> front(std::min(size, front_bytes));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(front.data()), static_cast<std::streamsize>(front.size()));
    if (!in || !game_file::recognised(front))
        return false;
    game_file::Header header;
    std::size_t at = 0;
    if (const auto* problem = game_file::take_header(front, header, at)) {
        summary.refusal = problem;
        return true;
    }
    Read read;
    read.kind = Kind::game;
    read.player = header.player;
    game_file::Chunk chunk;
    while (game_file::next_chunk(front, at, chunk) == game_file::Next::chunk) {
        summary.relayed = summary.relayed || chunk.kind == game_file::ChunkKind::relayed;
        summary.skirmish = summary.skirmish || chunk.kind == game_file::ChunkKind::skirmish;
        if (chunk.kind == game_file::ChunkKind::player)
            name_player(read, chunk.payload);
    }
    // The header alone is longer than the end chunk.
    std::vector<uint8_t> last(game_file::chunk_header_bytes);
    in.seekg(static_cast<std::streamoff>(size - last.size()));
    in.read(reinterpret_cast<char*>(last.data()), static_cast<std::streamsize>(last.size()));
    std::size_t end_at = 0;
    if (in && game_file::next_chunk(last, end_at, chunk) == game_file::Next::chunk &&
        chunk.kind == game_file::ChunkKind::end) {
        read.length = std::to_string(chunk.tick) + " ticks";
        summary.end_tick = chunk.tick;
    }
    describe_recording(read, summary.players, summary.length, summary.refusal);
    summary.map = header.map;
    summary.game = header.game;
    summary.player = header.player;
    summary.mod = header.mod;
    summary.started_ms = header.started_ms;
    return true;
}

} // namespace oa::kingdoms::session::recording
