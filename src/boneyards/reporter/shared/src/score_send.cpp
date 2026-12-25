// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sends a battle's settings, players and score reports on the shared session
// (score_send.hpp).
#include "oa/boneyards/score_send.hpp"

#include "oa/boneyards/rover_calls.hpp"
#include "oa/boneyards/rover_string.hpp"

#include <cstring>

namespace oa::boneyards::score_send {
namespace {

bool put_field(RoverPropertyBag* bag, const ScoreField& field) {
    if (field.key == nullptr)
        return false;
    if (field.text == nullptr)
        return rover_call_set_field_int(bag, field.key, field.value);
    RoverString text{};
    rover_string_assign(&text, field.text, static_cast<uint32_t>(std::strlen(field.text)));
    const bool stored = rover_call_set_bag_string(bag, field.key, &text);
    rover_string_release(&text, true);
    return stored;
}

/// Hands `send` a property bag with the fields, and frees it.
///
/// @return what `send` returns; false when a field cannot be stored
template <typename Send>
bool send_bag(const char* game_id, std::span<const ScoreField> fields, Send send) {
    if (game_id == nullptr || game_id[0] == '\0')
        return false;
    RoverPropertyBag* bag = rover_call_create_property_bag();
    if (bag == nullptr)
        return false;
    bool sent = true;
    for (const ScoreField& field : fields)
        sent = sent && put_field(bag, field);
    sent = sent && send(bag);
    rover_call_destroy_property_bag(bag);
    return sent;
}

} // namespace

bool send_settings_fields(
    uint32_t area_id, const char* game_id, std::span<const ScoreField> fields
) {
    return send_bag(game_id, fields, [&](RoverPropertyBag* bag) {
        return rover_call_send_game_settings_fields(area_id, game_id, bag);
    });
}

bool send_player_fields(
    uint32_t area_id,
    const char* game_id,
    uint32_t dpid,
    const char* name,
    std::span<const ScoreField> fields
) {
    return send_bag(game_id, fields, [&](RoverPropertyBag* bag) {
        return rover_call_send_player_info_fields(area_id, game_id, dpid, name, bag);
    });
}

bool send_score_fields(
    uint32_t area_id,
    const char* game_id,
    uint32_t dpid,
    bool last,
    const ScoreField* fields,
    int32_t count
) {
    if (fields == nullptr || count < 0)
        return false;
    return send_bag(game_id, {fields, static_cast<std::size_t>(count)}, [&](RoverPropertyBag* bag) {
        return rover_call_send_score_report_props(area_id, game_id, dpid, bag, last);
    });
}

} // namespace oa::boneyards::score_send
