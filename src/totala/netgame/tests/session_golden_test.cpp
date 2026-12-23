// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bytes a 3.1c client sends when a session starts, pinned against the
// stored hex in tests/golden. A value-initialised WireRules encodes the
// session description, the join block and the whole record table; each must
// match the stored bytes, and those bytes must decode back. A lobby then
// hosts a session, as the game does, and a second machine joins it: the
// advertisement that machine reads, and both players' join blocks, are
// compared with the same stored bytes. The test prints where each stored
// block was taken.

#include "oa/netgame/match/session_lobby.hpp"
#include "oa/netgame/wire_rules.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

using namespace oa::netgame;
namespace match = oa::netgame::match;
namespace mp = oa::ui::frontend_multiplayer;
using Bytes = std::vector<uint8_t>;

namespace {

struct Golden {
    std::string session_source;
    std::string session_hex;
    std::string session_limit_source;
    std::string session_limit_hex;
    std::string join_source;
    std::string join_hex;
    std::string record_source;
    std::string record_hex;
};

/// Reads one stored block file. Lines beginning with '#' are notes.
///
/// @param path File of `key: value` lines.
/// @param[out] out The fields the test pins. Left unchanged on failure.
/// @return True when every field is present.
bool load_golden(const std::filesystem::path& path, Golden* out) {
    std::ifstream in(path);
    if (!in)
        return false;
    Golden loaded;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        const auto split = line.find(": ");
        if (split == std::string::npos)
            return false;
        const std::string key = line.substr(0, split);
        const std::string value = line.substr(split + 2);
        if (key == "session_source")
            loaded.session_source = value;
        else if (key == "session_hex")
            loaded.session_hex = value;
        else if (key == "session_limit_source")
            loaded.session_limit_source = value;
        else if (key == "session_limit_hex")
            loaded.session_limit_hex = value;
        else if (key == "join_source")
            loaded.join_source = value;
        else if (key == "join_hex")
            loaded.join_hex = value;
        else if (key == "record_source")
            loaded.record_source = value;
        else if (key == "record_hex")
            loaded.record_hex = value;
        else
            return false;
    }
    if (loaded.session_source.empty() || loaded.session_hex.empty() ||
        loaded.session_limit_source.empty() || loaded.session_limit_hex.empty() ||
        loaded.join_source.empty() || loaded.join_hex.empty() || loaded.record_source.empty() ||
        loaded.record_hex.empty())
        return false;
    *out = std::move(loaded);
    return true;
}

/// Turns a string of hexadecimal digit pairs into bytes.
///
/// @param hex Digits, two to a byte. Whitespace is ignored.
/// @param[out] out Bytes. Unchanged when a digit is not hex.
/// @return True when every digit pair was hex.
bool from_hex(std::string_view hex, Bytes* out) {
    Bytes bytes;
    int high = -1;
    const auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    };
    for (const char c : hex) {
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t')
            continue;
        const int value = digit(c);
        if (value < 0)
            return false;
        if (high < 0) {
            high = value;
            continue;
        }
        bytes.push_back(static_cast<uint8_t>((high << 4) | value));
        high = -1;
    }
    if (high >= 0)
        return false;
    *out = std::move(bytes);
    return true;
}

/// Reports the first byte at which two ranges differ.
///
/// @param left First range.
/// @param right Second range.
/// @param size Bytes to compare.
/// @param what Name printed when a byte differs.
/// @return True when the ranges are equal.
bool same_bytes(const uint8_t* left, const uint8_t* right, std::size_t size, const char* what) {
    for (std::size_t index = 0; index < size; ++index) {
        if (left[index] != right[index]) {
            std::fprintf(stderr, "%s differs at byte %zu\n", what, index);
            return false;
        }
    }
    return true;
}

/// Writes a record layout as the stored table: four bound bytes, then each
/// slot's length and phase.
///
/// @param layout Layout to write.
/// @return The stored form.
Bytes encode_layout(const RecordLayout& layout) {
    Bytes out;
    out.push_back(layout.first_type);
    out.push_back(layout.last_type);
    out.push_back(layout.self_sized_first);
    out.push_back(layout.self_sized_last);
    for (std::size_t type = 0; type < record_layout_count; ++type) {
        uint8_t length[2];
        store_u16(length, layout.length[type]);
        out.push_back(length[0]);
        out.push_back(length[1]);
        out.push_back(layout.phase[type]);
    }
    return out;
}

/// Reads a record layout from the stored table.
///
/// @param bytes Stored form.
/// @param[out] layout Layout. Written only on success.
/// @return True when the byte count is the whole table.
bool decode_layout(const Bytes& bytes, RecordLayout* layout) {
    const std::size_t size = 4 + record_layout_count * 3;
    if (bytes.size() != size)
        return false;
    RecordLayout decoded{};
    decoded.first_type = bytes[0];
    decoded.last_type = bytes[1];
    decoded.self_sized_first = bytes[2];
    decoded.self_sized_last = bytes[3];
    std::size_t at = 4;
    for (std::size_t type = 0; type < record_layout_count; ++type) {
        decoded.length[type] = load_u16(bytes.data() + at);
        decoded.phase[type] = bytes[at + 2];
        at += 3;
    }
    *layout = decoded;
    return true;
}

/// Pins the stored session description against the default rules.
///
/// The advertisement's per-game fields stay as stored. The flags, the
/// application identity and the published player limit come from the rules.
///
/// @param stored The 80-byte description.
/// @param rules Default rules.
void pin_session(const Bytes& stored, const WireRules& rules) {
    OA_CHECK(stored.size() == session_desc_bytes);
    SessionDesc decoded{};
    const bool decoded_ok =
        decode_session_desc(stored.data(), stored.size(), &decoded) == WireError::ok;
    OA_CHECK(decoded_ok);
    uint8_t round_trip[session_desc_bytes]{};
    const bool encoded_back =
        encode_session_desc(decoded, round_trip, sizeof round_trip) == WireError::ok;
    OA_CHECK(encoded_back);
    const bool round_trip_matches =
        same_bytes(round_trip, stored.data(), session_desc_bytes, "session round trip");
    OA_CHECK(round_trip_matches);

    const bool guid_matches =
        std::memcmp(decoded.application_guid, rules.application_guid.data(), 16) == 0;
    OA_CHECK(guid_matches);
    const bool flags_match = decoded.flags == rules.session_flags;
    OA_CHECK(flags_match);
    const bool limit_matches = decoded.max_players == rules.lobby_player_limit;
    OA_CHECK(limit_matches);
    const bool seats_match = rules.seat_limit == decoded.max_players;
    OA_CHECK(seats_match);

    SessionDesc ruled = decoded;
    ruled.size = static_cast<uint32_t>(session_desc_bytes);
    ruled.flags = rules.session_flags;
    std::memcpy(
        ruled.application_guid, rules.application_guid.data(), rules.application_guid.size()
    );
    ruled.max_players = rules.lobby_player_limit;
    uint8_t encoded[session_desc_bytes]{};
    const bool encoded_ok = encode_session_desc(ruled, encoded, sizeof encoded) == WireError::ok;
    OA_CHECK(encoded_ok);
    const bool description_matches =
        same_bytes(encoded, stored.data(), session_desc_bytes, "session description");
    OA_CHECK(description_matches);
}

/// Pins the stored join block against the default version words.
///
/// @param stored The 21-byte block.
/// @param rules Default rules.
void pin_join(const Bytes& stored, const WireRules& rules) {
    OA_CHECK(stored.size() == create_player_data_bytes);
    CreatePlayerData block{};
    block.version_low = rules.join_version_word;
    block.version_high = rules.join_version_mark;
    uint8_t encoded[create_player_data_bytes]{};
    const bool encoded_ok =
        encode_create_player_data(block, encoded, sizeof encoded) == WireError::ok;
    OA_CHECK(encoded_ok);
    const bool join_matches =
        same_bytes(encoded, stored.data(), create_player_data_bytes, "join block");
    OA_CHECK(join_matches);

    CreatePlayerData decoded{};
    const bool decoded_ok =
        decode_create_player_data(stored.data(), stored.size(), &decoded) == WireError::ok;
    OA_CHECK(decoded_ok);
    const bool join_word_matches = decoded.version_low == rules.join_version_word &&
                                   decoded.version_high == rules.join_version_mark;
    OA_CHECK(join_word_matches);
    bool tag_empty = true;
    for (const char c : decoded.tag) {
        if (c != '\0')
            tag_empty = false;
    }
    OA_CHECK(tag_empty);
    uint8_t round_trip[create_player_data_bytes]{};
    const bool encoded_back =
        encode_create_player_data(decoded, round_trip, sizeof round_trip) == WireError::ok;
    OA_CHECK(encoded_back);
    const bool round_trip_matches =
        same_bytes(round_trip, stored.data(), create_player_data_bytes, "join round trip");
    OA_CHECK(round_trip_matches);
}

/// Pins every record slot's length and phase, and the type bounds.
///
/// @param stored The stored table.
/// @param rules Default rules.
void pin_records(const Bytes& stored, const WireRules& rules) {
    const Bytes encoded = encode_layout(rules.records);
    const bool encoded_matches =
        encoded.size() == stored.size() &&
        same_bytes(encoded.data(), stored.data(), stored.size(), "record table");
    OA_CHECK(encoded_matches);
    RecordLayout decoded{};
    const bool decoded_ok = decode_layout(stored, &decoded);
    OA_CHECK(decoded_ok);
    const bool bounds_match = decoded.first_type == rules.records.first_type &&
                              decoded.last_type == rules.records.last_type &&
                              decoded.self_sized_first == rules.records.self_sized_first &&
                              decoded.self_sized_last == rules.records.self_sized_last;
    OA_CHECK(bounds_match);
    bool record_lengths_match = true;
    bool record_phases_match = true;
    for (std::size_t type = 0; type < record_layout_count; ++type) {
        if (decoded.length[type] != rules.records.length[type])
            record_lengths_match = false;
        if (decoded.phase[type] != rules.records.phase[type])
            record_phases_match = false;
    }
    OA_CHECK(record_lengths_match);
    OA_CHECK(record_phases_match);
}

/// Compares a session description with the stored advertisement, apart from
/// the fields a host chooses for that one game.
///
/// The instance identity and the first reserved dword differ every time a
/// session is hosted. Every other byte is the stored advertisement.
///
/// @param published Description a second machine read from the game list.
/// @param stored The stored 80-byte advertisement.
/// @return True when the stable bytes match.
bool published_matches(const SessionDesc& published, const Bytes& stored) {
    uint8_t encoded[session_desc_bytes]{};
    if (encode_session_desc(published, encoded, sizeof encoded) != WireError::ok)
        return false;
    // Instance identity, then the first reserved dword.
    constexpr std::size_t per_game[][2] = {{0x08, 0x18}, {0x38, 0x3c}};
    for (std::size_t index = 0; index < session_desc_bytes; ++index) {
        bool skip = false;
        for (const auto& range : per_game) {
            if (index >= range[0] && index < range[1])
                skip = true;
        }
        if (skip)
            continue;
        if (encoded[index] != stored[index]) {
            std::fprintf(stderr, "published session differs at byte %zu\n", index);
            return false;
        }
    }
    return true;
}

/// Finds an application player, local or remote, on an open engine.
///
/// @param engine Engine whose players are searched.
/// @param local True for the player this machine created; false for one it heard.
/// @return The player, or null when none is seated.
const dplay::EnginePlayer* find_player(const dplay::Engine& engine, bool local) {
    for (const auto& player : engine.players) {
        if (!player.used || player.local != local)
            continue;
        if ((player.info.flags & dplay::player_flag::system_player) != 0)
            continue;
        return &player;
    }
    return nullptr;
}

/// Compares a player's join block with the stored 21 bytes.
///
/// @param info Player record holding the block.
/// @param stored The stored join block.
/// @param what Name printed when a byte differs.
/// @return True when the block is the stored one.
bool join_block_matches(const dplay::PlayerInfo& info, const Bytes& stored, const char* what) {
    if (info.data_size != stored.size()) {
        std::fprintf(stderr, "%s is %u bytes\n", what, static_cast<unsigned>(info.data_size));
        return false;
    }
    return same_bytes(info.data, stored.data(), stored.size(), what);
}

/// Pins the defaults a session is constructed with, and the player limit it
/// stores before a host names one.
///
/// The stored advertisement carries the limit used when a host names none.
/// The limit a session stores until then is a change detector: it was not
/// read off a datagram. `user_dwords_fixed` is read here, not only asserted
/// where the rules are declared.
///
/// @param rules Value-initialised rules.
/// @param stored_flags Flags of the stored advertisement.
/// @param stored_join Stored join block, already decoded.
/// @param session_limit Change-detector player limit.
void pin_session_defaults(
    const WireRules& rules,
    uint32_t stored_flags,
    const CreatePlayerData& stored_join,
    uint32_t session_limit
) {
    const session::Session fresh{};
    const bool fresh_flags = fresh.create_flags == stored_flags;
    const bool fresh_word = fresh.join_version_word == stored_join.version_low;
    const bool fresh_mark = fresh.join_version_mark == stored_join.version_high;
    const bool fresh_limit = fresh.max_players == session_limit;
    const bool fresh_user_dwords = !fresh.user_dwords_fixed;
    const bool rules_limit = rules.max_players == session_limit;
    const bool rules_user_dwords = !rules.user_dwords_fixed;
    OA_CHECK(fresh_flags);
    OA_CHECK(fresh_word);
    OA_CHECK(fresh_mark);
    OA_CHECK(fresh_limit);
    OA_CHECK(fresh_user_dwords);
    OA_CHECK(rules_limit);
    OA_CHECK(rules_user_dwords);
}

// Two machines share one clock. DirectPlay's search runs on it: a pump that
// finds nothing to read moves the clock on, and waits for real only while
// bytes one machine sent are not yet read.
uint32_t g_now_ms = 0;
int64_t g_in_flight = 0;

/// Returns the shared simulated clock, in milliseconds.
uint32_t hosted_now_ms(void*) {
    return g_now_ms;
}

/// Returns the clock both machines read, so a search does not wait on the wall clock.
sock::HostClock shared_clock() {
    sock::HostClock clock;
    clock.now_ms = hosted_now_ms;
    clock.advance = [](void*, uint32_t milliseconds) { g_now_ms += milliseconds; };
    clock.in_flight = &g_in_flight;
    return clock;
}

/// One machine on the loopback. Destroying it closes the sockets.
struct Machine {
    match::NetConnection connection{};
    mp::LobbyNet net{};

    Machine() = default;
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;

    ~Machine() { match::net_connection_destroy(&connection); }
};

Machine* g_machines[2]{};

/// Services the machine that is not waiting, so a reply can be written.
///
/// @param context The machine that is waiting.
/// @param wait_ms How long that machine was asked to wait.
void pump_others(void* context, uint32_t wait_ms) {
    for (auto* machine : g_machines) {
        if (machine != nullptr && machine != context && machine->connection.opened)
            sock::host_pump(machine->connection.host, wait_ms / 2);
    }
}

/// Opens one machine on the loopback, ready to host or to search.
///
/// @param[in,out] machine Machine to open; its sockets stay open until it is destroyed.
/// @param seed Seed of the machine's session identity.
/// @return False when the connection cannot be created or opened.
bool open_machine(Machine& machine, uint32_t seed) {
    match::SessionLobbyConfig config{};
    const uint8_t loopback[4] = {127, 0, 0, 1};
    std::memcpy(config.host.bind_ip, loopback, 4);
    std::memcpy(config.host.enum_target, loopback, 4);
    config.host.stream_port_first = 0;
    config.host.datagram_port_first = 0;
    config.host.enum_port = 0;
    config.host.seed = seed;
    config.host.clock = shared_clock();
    if (!match::net_connection_create(&machine.connection, config))
        return false;
    machine.connection.pump_context = &machine;
    machine.connection.pump_other = pump_others;
    machine.net = match::session_lobby_net(&machine.connection);
    mp::Provider provider{};
    provider.kind = mp::ProviderKind::tcpip;
    return machine.net.open(machine.net.context, &provider, "127.0.0.1");
}

/// Hosts through the lobby with no named player limit and reads the
/// advertisement and both join blocks back.
///
/// The user bytes are the stored advertisement's own, handed to the lobby as
/// the battle room hands its user bytes over. A host that fixes its user
/// dwords publishes those instead, and the comparison fails.
///
/// @param session_bytes Stored advertisement.
/// @param join_bytes Stored join block.
/// @param session_limit Change-detector player limit, stored before a host names one.
void pin_hosted(const Bytes& session_bytes, const Bytes& join_bytes, uint32_t session_limit) {
    g_now_ms = 0;
    g_in_flight = 0;
    Machine host;
    Machine client;
    g_machines[0] = &host;
    g_machines[1] = &client;
    const bool host_open = open_machine(host, 0x51);
    const bool client_open = open_machine(client, 0x77);
    OA_CHECK(host_open);
    OA_CHECK(client_open);
    if (!host_open || !client_open) {
        g_machines[0] = nullptr;
        g_machines[1] = nullptr;
        return;
    }

    const auto& opened = host.connection.session;
    SessionDesc stored{};
    CreatePlayerData stored_join{};
    const bool stored_ok =
        decode_session_desc(session_bytes.data(), session_bytes.size(), &stored) == WireError::ok;
    const bool join_ok =
        decode_create_player_data(join_bytes.data(), join_bytes.size(), &stored_join) ==
        WireError::ok;
    OA_CHECK(stored_ok);
    OA_CHECK(join_ok);
    if (!stored_ok || !join_ok) {
        g_machines[0] = nullptr;
        g_machines[1] = nullptr;
        return;
    }
    const bool opened_limit = opened.max_players == session_limit;
    const bool opened_flags = opened.create_flags == stored.flags;
    const bool opened_mark_matches = opened.join_version_mark == stored_join.version_high;
    const bool opened_user_dwords = !opened.user_dwords_fixed;
    OA_CHECK(opened_limit);
    OA_CHECK(opened_flags);
    OA_CHECK(opened_mark_matches);
    OA_CHECK(opened_user_dwords);

    uint8_t user[16]{};
    for (std::size_t index = 0; index < 4; ++index)
        store_u32(user + 4 * index, stored.user[index]);
    mp::HostRequest request{};
    request.game_name = "Hosted";
    request.nickname = "hoster";
    request.password = "";
    request.max_players = 0;
    request.user = user;
    uint32_t host_id = 0;
    const bool hosted = host.net.host(host.net.context, &request, &host_id) == mp::LobbyResult::ok;
    OA_CHECK(hosted);
    if (!hosted) {
        g_machines[0] = nullptr;
        g_machines[1] = nullptr;
        return;
    }

    const auto* host_player = find_player(host.connection.host->engine, true);
    const bool host_player_found = host_player != nullptr;
    OA_CHECK(host_player_found);
    if (host_player_found) {
        const bool host_block =
            join_block_matches(host_player->info, join_bytes, "host join block");
        OA_CHECK(host_block);
    }

    client.connection.host->engine.config.enum_port = host.connection.host->enum_port_bound;
    mp::SessionEntry listed[mp::kMaxSessions]{};
    const auto found = client.net.enumerate(client.net.context, listed, mp::kMaxSessions);
    const bool one_session = found == 1 && client.connection.host->engine.session_count == 1;
    OA_CHECK(one_session);
    if (one_session) {
        const bool advertisement =
            published_matches(client.connection.host->engine.sessions[0].desc, session_bytes);
        OA_CHECK(advertisement);
    }

    mp::JoinRequest joining{};
    joining.session = &listed[0];
    joining.nickname = "joiner";
    joining.password = "";
    uint32_t client_id = 0;
    const bool joined = one_session && client.net.join(client.net.context, &joining, &client_id) ==
                                           mp::LobbyResult::ok;
    OA_CHECK(joined);
    if (joined) {
        const auto* remote = find_player(host.connection.host->engine, false);
        const bool remote_found = remote != nullptr;
        OA_CHECK(remote_found);
        if (remote_found) {
            const bool remote_block = join_block_matches(remote->info, join_bytes, "join request");
            OA_CHECK(remote_block);
        }
    }

    g_machines[0] = nullptr;
    g_machines[1] = nullptr;
}

} // namespace

int main() {
    const std::filesystem::path path =
        std::filesystem::path(OA_SESSION_GOLDEN_DIR) / "session.yaml";
    Golden golden;
    const bool loaded = load_golden(path, &golden);
    OA_CHECK(loaded);
    if (!loaded) {
        std::fprintf(stderr, "session golden could not be read\n");
        return oa::test::check_exit_status();
    }
    std::printf("session description: %s\n", golden.session_source.c_str());
    std::printf("session limit: %s\n", golden.session_limit_source.c_str());
    std::printf("join block: %s\n", golden.join_source.c_str());
    std::printf("record table: %s\n", golden.record_source.c_str());

    Bytes session;
    Bytes join;
    Bytes records;
    Bytes session_limit_bytes;
    const bool session_hex = from_hex(golden.session_hex, &session);
    const bool join_hex = from_hex(golden.join_hex, &join);
    const bool record_hex = from_hex(golden.record_hex, &records);
    const bool limit_hex = from_hex(golden.session_limit_hex, &session_limit_bytes);
    OA_CHECK(session_hex);
    OA_CHECK(join_hex);
    OA_CHECK(record_hex);
    OA_CHECK(limit_hex && session_limit_bytes.size() == 4);
    if (!session_hex || !join_hex || !record_hex || !limit_hex || session_limit_bytes.size() != 4)
        return oa::test::check_exit_status();

    const WireRules rules{};
    pin_session(session, rules);
    pin_join(join, rules);
    pin_records(records, rules);

    SessionDesc stored_session{};
    CreatePlayerData stored_join{};
    const bool session_decoded =
        decode_session_desc(session.data(), session.size(), &stored_session) == WireError::ok;
    const bool join_decoded =
        decode_create_player_data(join.data(), join.size(), &stored_join) == WireError::ok;
    OA_CHECK(session_decoded);
    OA_CHECK(join_decoded);
    if (session_decoded && join_decoded) {
        const uint32_t session_limit = load_u32(session_limit_bytes.data());
        pin_session_defaults(rules, stored_session.flags, stored_join, session_limit);
        pin_hosted(session, join, session_limit);
    }
    if (oa::test::failed_checks() == 0)
        std::printf("net-session-golden passed\n");
    return oa::test::check_exit_status();
}
