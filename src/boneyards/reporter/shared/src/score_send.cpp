// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sends one player's score report on the shared session (score_send.hpp).
#include "oa/boneyards/score_send.hpp"

#include "oa/boneyards/rover_calls.hpp"

namespace oa::boneyards::score_send {

bool send_score_fields(
    uint32_t area_id,
    const char* game_id,
    uint32_t dpid,
    bool last,
    const ScoreField* fields,
    int32_t count
) {
    if (game_id == nullptr || game_id[0] == '\0' || fields == nullptr || count < 0)
        return false;
    RoverPropertyBag* bag = rover_call_create_property_bag();
    if (bag == nullptr)
        return false;
    for (int32_t index = 0; index < count; ++index) {
        if (fields[index].key == nullptr) {
            rover_call_destroy_property_bag(bag);
            return false;
        }
        if (!rover_call_set_field_int(bag, fields[index].key, fields[index].value)) {
            rover_call_destroy_property_bag(bag);
            return false;
        }
    }
    const bool sent = rover_call_send_score_report_props(area_id, game_id, dpid, bag, last);
    rover_call_destroy_property_bag(bag);
    return sent;
}

} // namespace oa::boneyards::score_send
