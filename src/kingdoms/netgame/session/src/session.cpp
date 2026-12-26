// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The identity a Kingdoms network session publishes on the shared transport.

#include "oa/kingdoms/netgame/session.hpp"

#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/netgame/transport/dplay/engine.hpp"
#include "oa/netgame/transport/dplay/protocol.hpp"
#include "oa/netgame/transport/session.hpp"

#include <cstring>

namespace oa::kingdoms::netgame::session {
namespace {

static_assert(OA_KINGDOMS_NET_SESSION_NAME_BYTES == oa::netgame::dplay::max_session_chars + 1);
static_assert(session_name_limit == oa::netgame::dplay::max_session_chars);
static_assert(engine_name_mark.size() + player_name_limit <= oa::netgame::dplay::max_name_chars);
static_assert(
    sizeof(uint32_t) * 4 == sizeof(KingdomsPlayerInfo) - offsetof(KingdomsPlayerInfo, version)
);

bool append_text(char* out, std::size_t capacity, std::size_t& used, std::string_view text) {
    if (text.size() > capacity - used)
        return false;
    if (!text.empty())
        std::memcpy(out + used, text.data(), text.size());
    used += text.size();
    return true;
}

bool append_length(char* out, std::size_t capacity, std::size_t& used, std::size_t length) {
    char digits[20];
    std::size_t count = 0;
    auto value = length;
    do {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count != 0) {
        if (!append_text(out, capacity, used, std::string_view(digits + count - 1, 1)))
            return false;
        --count;
    }
    return true;
}

bool append_field(char* out, std::size_t capacity, std::size_t& used, std::string_view text) {
    if (used != 0 && !append_text(out, capacity, used, " "))
        return false;
    return append_length(out, capacity, used, text.size()) &&
           append_text(out, capacity, used, " ") && append_text(out, capacity, used, text);
}

} // namespace

bool fill_wire_rules(oa::netgame::WireRules& rules) noexcept {
    if (!oa::netgame::parse_application_guid(application_guid_text, rules.application_guid.data()))
        return false;
    rules.session_flags = OA_KINGDOMS_NET_DESC_FLAGS;
    rules.max_players = published_player_limit;
    rules.lobby_player_limit = published_player_limit;
    rules.seat_limit = OA_KINGDOMS_PLAYER_COUNT;
    rules.join_version_word = static_cast<uint16_t>(netgame::transport::net_join_version_word());
    rules.join_version_mark = 0;
    rules.user_dwords_fixed = false;
    return true;
}

bool write_session_name(
    char* out,
    std::size_t capacity,
    std::string_view game,
    std::string_view host,
    std::string_view map
) noexcept {
    if (out == nullptr || capacity == 0)
        return false;
    std::size_t used = 0;
    const std::size_t room = capacity - 1;
    if (!append_field(out, room, used, game) ||
        !append_field(out, room, used, host.substr(0, listed_host_limit)) ||
        !append_field(out, room, used, map)) {
        out[0] = '\0';
        return false;
    }
    out[used] = '\0';
    return true;
}

void user_words(const KingdomsPlayerInfo& info, uint32_t out[4]) noexcept {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&info);
    std::memcpy(out, bytes + offsetof(KingdomsPlayerInfo, version), sizeof(uint32_t) * 4);
}

bool publish_advertisement(
    oa::netgame::session::Session& session,
    std::string_view game,
    std::string_view host,
    std::string_view map,
    const KingdomsPlayerInfo& info
) noexcept {
    char name[OA_KINGDOMS_NET_SESSION_NAME_BYTES];
    if (!write_session_name(name, sizeof name, game, host, map))
        return false;
    uint32_t words[4]{};
    user_words(info, words);
    return oa::netgame::session::session_create_game(
        &session, name, "", words[0], words[1], words[2], words[3]
    );
}

bool update_advertisement(
    oa::netgame::session::Session& session,
    std::string_view game,
    std::string_view host,
    std::string_view map,
    const KingdomsPlayerInfo& info
) noexcept {
    char name[OA_KINGDOMS_NET_SESSION_NAME_BYTES];
    if (!write_session_name(name, sizeof name, game, host, map))
        return false;
    user_words(info, session.desc.user);
    return oa::netgame::session::session_update_game_info(&session, name) ==
           oa::netgame::dplay::result::ok;
}

std::string engine_short_name(std::string_view long_name) {
    std::string name(engine_name_mark);
    name.append(long_name);
    return name;
}

bool engine_named(std::string_view short_name, std::string_view long_name) noexcept {
    return short_name.size() == engine_name_mark.size() + long_name.size() &&
           short_name.starts_with(engine_name_mark) &&
           short_name.substr(engine_name_mark.size()) == long_name;
}

bool bind_identity(
    oa::netgame::session::Session& session,
    oa::netgame::dplay::Engine& engine,
    const oa::netgame::session::Backend& backend
) noexcept {
    oa::netgame::WireRules rules{};
    if (!fill_wire_rules(rules))
        return false;
    engine.config.session_name_limit = session_name_limit;
    oa::netgame::session::session_init_multiplay(&session, backend, {});
    oa::netgame::session::session_use_rules(&session, rules);
    return true;
}

} // namespace oa::kingdoms::netgame::session
