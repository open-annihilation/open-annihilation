// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bytes a 3.1c client sends when a session starts, pinned against the
// stored hex in tests/golden. A value-initialised WireRules encodes the
// session description, the join block and the whole record table; each must
// match the stored bytes, and those bytes must decode back. The test prints
// where each stored block was taken.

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
using Bytes = std::vector<uint8_t>;

namespace {

struct Golden {
    std::string session_source;
    std::string session_hex;
    std::string join_source;
    std::string join_hex;
    std::string record_source;
    std::string record_hex;
};

/// Reads one stored block file. Lines beginning with '#' are notes.
///
/// @param path File of `key: value` lines.
/// @param[out] out The six fields the test pins. Left unchanged on failure.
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
    if (loaded.session_source.empty() || loaded.session_hex.empty() || loaded.join_source.empty() ||
        loaded.join_hex.empty() || loaded.record_source.empty() || loaded.record_hex.empty())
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
    std::printf("join block: %s\n", golden.join_source.c_str());
    std::printf("record table: %s\n", golden.record_source.c_str());

    Bytes session;
    Bytes join;
    Bytes records;
    const bool session_hex = from_hex(golden.session_hex, &session);
    const bool join_hex = from_hex(golden.join_hex, &join);
    const bool record_hex = from_hex(golden.record_hex, &records);
    OA_CHECK(session_hex);
    OA_CHECK(join_hex);
    OA_CHECK(record_hex);
    if (!session_hex || !join_hex || !record_hex)
        return oa::test::check_exit_status();

    const WireRules rules{};
    pin_session(session, rules);
    pin_join(join, rules);
    pin_records(records, rules);
    if (oa::test::failed_checks() == 0)
        std::printf("net-session-golden passed\n");
    return oa::test::check_exit_status();
}
