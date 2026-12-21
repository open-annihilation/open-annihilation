// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sends one player's score report on the shared session. Kingdoms calls
// this with its own record: the fields are that record's, in the order
// the record lists them. Which machine sends, and which seats, is decided
// in oa/netgame/match_records/score_report.hpp, which both games call.
#pragma once

#include <cstdint>

namespace oa::boneyards::score_send {

/// One numbered field of a score report.
struct ScoreField {
    const char* key{};
    int32_t value{};
};

/// Sends one score report whose numbered fields come from `fields`.
///
/// @param area_id planet of the battle
/// @param game_id battle id
/// @param dpid player id in the game session
/// @param last true on the battle's final report
/// @param fields numbered fields, in the record's order
/// @param count how many fields
/// @return false when the session has no table or the report was refused
[[nodiscard]] bool send_score_fields(
    uint32_t area_id,
    const char* game_id,
    uint32_t dpid,
    bool last,
    const ScoreField* fields,
    int32_t count
);

/// Sends one score report read from `record`.
///
/// `Record` provides `dpid`, `field_count`, `field_key` and `field_value`.
/// The fields are the record's own.
///
/// @param area_id planet of the battle
/// @param game_id battle id
/// @param last true on the battle's final report
/// @param record the game's score record
/// @return false when the session has no table or the report was refused
template <typename Record>
[[nodiscard]] bool
send_score_report(uint32_t area_id, const char* game_id, bool last, const Record& record) {
    ScoreField fields[Record::field_count];
    for (int32_t index = 0; index < Record::field_count; ++index) {
        fields[index].key = Record::field_key(index);
        fields[index].value = record.field_value(index);
    }
    return send_score_fields(area_id, game_id, record.dpid, last, fields, Record::field_count);
}

} // namespace oa::boneyards::score_send
