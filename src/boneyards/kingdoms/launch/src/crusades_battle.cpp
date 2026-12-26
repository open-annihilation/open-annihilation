// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle rules a launch reply names (kingdoms_launch.hpp).
#include "oa/boneyards/kingdoms_launch.hpp"

#include <algorithm>
#include <charconv>
#include <string_view>
#include <utility>

namespace oa::boneyards::kingdoms_launch {
namespace {

namespace frontend = oa::kingdoms::ui::frontend;
using oa::kingdoms::oa_ref32;

/// What the reader's calls work on.
struct Reply {
    const TerritoryAnswer* fields{};
    bool iron_plague{};
    LaunchSetup read{};

    /// Finds a field the service sent in the given way.
    ///
    /// @param key the field's name
    /// @param kind how the value was sent
    /// @return the field, or null when the reply has none
    [[nodiscard]] const TerritoryAnswerField* find(const char* key, AnswerFieldKind kind) const {
        if (fields == nullptr)
            return nullptr;
        for (const TerritoryAnswerField& field : fields->fields)
            if (field.key == key)
                return field.kind == kind ? &field : nullptr;
        return nullptr;
    }

    /// Returns the reply behind a call's context.
    static Reply& from(void* context) { return *static_cast<Reply*>(context); }
};

/// Reads a number the service sent in the given way.
///
/// @tparam Number the type the number was sent as
/// @tparam Destination the type that holds the result
/// @param reply the reply
/// @param key the field's name
/// @param kind how the number was sent
/// @param[in,out] value the number; unchanged when the reply has none
/// @return 1 when the reply has the number, else 0
template <typename Number, typename Destination>
uint8_t read_number(const Reply& reply, const char* key, AnswerFieldKind kind, Destination* value) {
    const TerritoryAnswerField* field = reply.find(key, kind);
    if (field == nullptr)
        return 0;
    const std::string_view text = field->value;
    Number number{};
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, number);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        return 0;
    *value = static_cast<Destination>(number);
    return 1;
}

/// Reads the War Room limit and remembers which field supplied it for the launch log.
int32_t read_unit_limit(Reply& reply) {
    constexpr int32_t default_units = 250;
    for (const char* key : {"max_units", "maxunits"}) {
        int32_t units{};
        if (read_number<int32_t>(reply, key, AnswerFieldKind::signed_number, &units)) {
            reply.read.unit_limit_source = std::string(key) + " signed_number";
            return units;
        }
        uint32_t wide{};
        if (read_number<uint32_t>(reply, key, AnswerFieldKind::unsigned_number, &wide)) {
            reply.read.unit_limit_source = std::string(key) + " unsigned_number";
            // An oversized unsigned limit must reach the room's upper bound without wrapping.
            return static_cast<int32_t>(std::min<uint32_t>(wide, INT32_MAX));
        }
    }
    return default_units;
}

/// Returns a text's characters, empty for none.
const char* text_or_empty(const char* text) {
    return text != nullptr ? text : "";
}

} // namespace

LaunchSetup read_launch_setup(const LaunchReport& launch, const LaunchPlayer& player) {
    Reply reply{launch.fields, player.iron_plague, {}};
    frontend::MissionKeyHooks hooks{};
    hooks.context = &reply;
    // The only block asked for is the notice's, whose text is kept instead.
    hooks.store.allocate = [](void*, uint32_t) -> oa_ref32 { return 1; };
    hooks.read_number = [](void* context, oa_ref32, const char* key, int32_t* value) {
        return read_number<int32_t>(
            Reply::from(context), key, AnswerFieldKind::signed_number, value
        );
    };
    hooks.read_wide = [](void* context, oa_ref32, const char* key, int32_t* value) {
        auto& answer = Reply::from(context);
        if (std::string_view(key) == "max_units") {
            *value = read_unit_limit(answer);
            return uint8_t{1};
        }
        return read_number<uint32_t>(answer, key, AnswerFieldKind::unsigned_number, value);
    };
    hooks.read_text = [](void* context, oa_ref32, const char* key, const char** text) -> uint8_t {
        const TerritoryAnswerField* field = Reply::from(context).find(key, AnswerFieldKind::text);
        if (field == nullptr)
            return 0;
        *text = field->value.c_str();
        return 1;
    };
    hooks.expansion_ready = [](void* context) -> uint8_t {
        return Reply::from(context).iron_plague ? 1 : 0;
    };
    hooks.disconnect = [](void* context) { Reply::from(context).read.setup = {}; };
    // The War Room stays open under the notice, so it goes on with its session.
    hooks.notify_session = [](void*, uint32_t, const char*) {};
    // The screens look the notice's key up in the player's language.
    hooks.lookup_line = [](void*, const char* key) { return key; };
    hooks.show_notice =
        [](void* context, oa_ref32, const char* text, int32_t, int32_t, int32_t, int32_t) {
            Reply::from(context).read.notice = text;
        };
    // The War Room's session stays connected while its battle plays, so
    // nothing is handed over to a new connection here.
    hooks.bind_list = [](void*, int32_t, uint32_t) {};
    hooks.bind_leave = [](void*, uint32_t) {};

    frontend::FrontendSession session{};
    session.list_open = 1;
    const std::string_view name = text_or_empty(player.name);
    name.copy(session.player, sizeof session.player - 1);
    frontend::objects::GatheringScreen desk{};
    desk.house_flag = player.crusades ? 1 : 0;
    frontend::ui_read_frontend_mission_keys(
        session,
        &desk,
        reply.read.setup,
        text_or_empty(launch.game_id),
        text_or_empty(launch.session),
        text_or_empty(launch.address),
        text_or_empty(launch.password),
        launch.result,
        0,
        "",
        hooks
    );
    reply.read.launches = desk.ready != 0;
    return std::move(reply.read);
}

} // namespace oa::boneyards::kingdoms_launch
