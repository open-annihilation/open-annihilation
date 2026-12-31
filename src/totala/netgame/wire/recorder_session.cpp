// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/recorder_session.hpp"

#include "oa/base/text.hpp"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <string_view>

namespace oa::netgame {

void recorder_speed_range(
    const RecorderSession& session, uint8_t slowest, uint8_t fastest, uint8_t* low, uint8_t* high
) noexcept {
    uint8_t lo = slowest;
    uint8_t hi = fastest;
    if (session.options.speed_lock != 0) {
        // The limits travel as signed bytes relative to normal speed.
        const auto within = [slowest, fastest](int32_t v) {
            return static_cast<uint8_t>(v < slowest ? slowest : (v > fastest ? fastest : v));
        };
        lo = within(static_cast<int8_t>(session.options.speed_low) + recorder_speed_lock_offset);
        hi = within(static_cast<int8_t>(session.options.speed_high) + recorder_speed_lock_offset);
        if (hi < lo)
            hi = lo;
    }
    if (low != nullptr)
        *low = lo;
    if (high != nullptr)
        *high = hi;
}

bool recorder_apply_host_command(
    RecorderSession& session, const RecorderCommandLine& line
) noexcept {
    auto& options = session.options;
    const auto before = options;
    switch (line.command) {
    case RecorderCommand::speed_lock: {
        // Limits are typed relative to normal speed and kept within 0..20.
        auto low = line.first;
        auto high = line.second;
        const auto bound = [](int32_t v) {
            const int32_t floor = -static_cast<int32_t>(recorder_speed_lock_offset);
            const int32_t ceiling = recorder_speed_ceiling - recorder_speed_lock_offset;
            return v < floor ? floor : (v > ceiling ? ceiling : v);
        };
        low = bound(low);
        high = bound(high);
        if (high < low)
            high = low;
        options.speed_lock = 1;
        options.speed_low = static_cast<uint8_t>(static_cast<int8_t>(low));
        options.speed_high = static_cast<uint8_t>(static_cast<int8_t>(high));
        break;
    }
    case RecorderCommand::speed_unlock:
        options.speed_lock = 0;
        break;
    case RecorderCommand::autopause:
        options.autopause = 1;
        break;
    case RecorderCommand::commander_warp:
        // Each .cmdwarp turns the warp on or, when it is on, off.
        options.commander_warp = options.commander_warp != 0 ? 0 : 1;
        break;
    case RecorderCommand::f1_off:
        options.f1_off = 1;
        break;
    default:
        return false;
    }
    return std::memcmp(&before, &options, sizeof options) != 0;
}

namespace {

/// One building of the standard base, for both sides.
struct StandardBuilding {
    uint16_t arm_type{};     ///< ARM's unit type index
    uint16_t core_type{};    ///< CORE's unit type index
    int16_t offset_x{};      ///< both sides
    int16_t arm_offset_z{};  ///< ARM's
    int16_t core_offset_z{}; ///< CORE's
    uint16_t health{};       ///< both sides
};

/// The standard base: one row a building, ARM's in entries 1 to 15 and
/// CORE's in 16 to 30.
constexpr StandardBuilding standard_buildings[] = {
    {132, 274, -100, 140, 140, 2500},
    {22, 155, 100, 140, 140, 2500},
    {58, 189, 0, 40, 60, 8000},
    {87, 218, 0, -60, -60, 1000},
    {10, 205, 0, -120, -120, 4000},
    {68, 202, -100, -200, -200, 2500},
    {8, 145, 100, -200, -200, 2800},
    {64, 195, -220, 160, 160, 2000},
    {64, 195, 220, 160, 160, 2000},
    {64, 195, -220, -160, -160, 2000},
    {64, 195, 220, -160, -160, 2000},
    {52, 184, -190, 160, 160, 1700},
    {52, 184, 190, 160, 160, 1700},
    {52, 184, -190, -160, -160, 1700},
    {52, 184, 190, -160, -160, 1700},
};

/// Reads a number as a base file writes it: leading spaces, an optional
/// sign, then decimal digits or '$' and hexadecimal digits, and nothing
/// after them.
///
/// @param text the number's characters
/// @param[out] value the number
/// @return false for anything else, or a number past 32 bits
bool base_number(std::string_view text, int64_t* value) noexcept {
    std::size_t at = 0;
    while (at < text.size() && text[at] == ' ')
        ++at;
    bool negative = false;
    if (at < text.size() && (text[at] == '-' || text[at] == '+')) {
        negative = text[at] == '-';
        ++at;
    }
    int base = 10;
    if (at < text.size() && text[at] == '$') {
        base = 16;
        ++at;
    }
    if (at == text.size())
        return false;
    int64_t result = 0;
    for (; at < text.size(); ++at) {
        const char c = text[at];
        int digit = -1;
        if (c >= '0' && c <= '9')
            digit = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f')
            digit = c - 'a' + 10;
        else if (base == 16 && c >= 'A' && c <= 'F')
            digit = c - 'A' + 10;
        if (digit < 0)
            return false;
        result = result * base + digit;
        if (result > 0xffffffffLL)
            return false;
    }
    *value = negative ? -result : result;
    return true;
}

/// Takes the next field of a building line: the characters before the
/// first separator, dropping them and the separator from the line. Without
/// a separator the field is empty and the line stays.
///
/// @param[in,out] line the rest of the line
/// @param separator ' ' or ';'
/// @return the field
std::string_view base_field(std::string_view& line, char separator) noexcept {
    const auto at = line.find(separator);
    if (at == std::string_view::npos)
        return {};
    const auto field = line.substr(0, at);
    line.remove_prefix(at + 1);
    return field;
}

} // namespace

RecorderBaseRead recorder_read_base(std::string_view text, RecorderBase& base) noexcept {
    bool counted = false;
    while (!text.empty()) {
        const auto end = text.find('\n');
        auto line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (line.empty() || line.front() == ';')
            continue;
        int64_t value = 0;
        if (!counted) {
            if (!base_number(line, &value) || value > INT32_MAX || value < INT32_MIN)
                return RecorderBaseRead::bad_count;
            base.per_side = static_cast<int32_t>(value);
            counted = true;
            continue;
        }
        int64_t entry = 0;
        int64_t type = 0;
        int64_t offset_x = 0;
        int64_t offset_z = 0;
        int64_t health = 0;
        if (!base_number(base_field(line, ' '), &entry) || entry < 0 ||
            entry >= static_cast<int64_t>(recorder_base_entry_count))
            return RecorderBaseRead::bad_entry;
        if (!base_number(base_field(line, ' '), &type) || type < 0 || type > UINT16_MAX)
            return RecorderBaseRead::bad_type;
        if (!base_number(base_field(line, ' '), &offset_x) || offset_x < INT16_MIN ||
            offset_x > INT16_MAX)
            return RecorderBaseRead::bad_offset_x;
        if (!base_number(base_field(line, ' '), &offset_z) || offset_z < INT16_MIN ||
            offset_z > INT16_MAX)
            return RecorderBaseRead::bad_offset_z;
        if (!base_number(base_field(line, ';'), &health) || health < 0 || health > UINT16_MAX)
            return RecorderBaseRead::bad_health;
        auto& slot = base.entries[static_cast<std::size_t>(entry)];
        slot.unit_type = static_cast<uint16_t>(type);
        slot.offset_x = static_cast<int16_t>(offset_x);
        slot.offset_z = static_cast<int16_t>(offset_z);
        slot.health = static_cast<uint16_t>(health);
    }
    return RecorderBaseRead::read;
}

void recorder_standard_base(RecorderBase& base) noexcept {
    constexpr auto per_side = std::size(standard_buildings);
    base.per_side = static_cast<int32_t>(per_side);
    for (std::size_t i = 0; i < per_side; ++i) {
        const auto& building = standard_buildings[i];
        base.entries[1 + i] = {
            building.arm_type, building.offset_x, building.arm_offset_z, building.health
        };
        base.entries[1 + per_side + i] = {
            building.core_type, building.offset_x, building.core_offset_z, building.health
        };
    }
}

const char* recorder_base_read_text(RecorderBaseRead outcome) noexcept {
    switch (outcome) {
    case RecorderBaseRead::bad_count:
        return "Erroneous number of possible buildings";
    case RecorderBaseRead::bad_entry:
        return "Erroneous base file1";
    case RecorderBaseRead::bad_type:
        return "Erroneous base file2";
    case RecorderBaseRead::bad_offset_x:
        return "Erroneous base file3";
    case RecorderBaseRead::bad_offset_z:
        return "Erroneous base file4";
    case RecorderBaseRead::bad_health:
        return "Erroneous base file5";
    case RecorderBaseRead::read:
        break;
    }
    return "";
}

namespace {

/// The private channel's request for the first kind of version report, for the
/// archive's and for everything.
constexpr uint8_t first_version_request = 3;
constexpr uint8_t archive_version_request = 4;
constexpr uint8_t whole_version_request = 7;
/// Connection time between two reports of one kind.
constexpr uint32_t version_report_ticks = 30;

} // namespace

bool version_report_line(
    const RecorderSession& session,
    std::string_view player,
    uint8_t request,
    char* out,
    std::size_t capacity
) noexcept {
    if (out == nullptr || capacity == 0 || request < first_version_request ||
        request > whole_version_request)
        return false;
    const auto& archive = session.archive;
    const bool names_archive = archive.name[0] != '\0';
    char line[160];
    const int name_length = static_cast<int>(std::min<std::size_t>(player.size(), 32));
    if (request == archive_version_request && names_archive)
        std::snprintf(
            line,
            sizeof line,
            "*** %.*s uses %s CRC=%X",
            name_length,
            player.data(),
            archive.name,
            archive.crc
        );
    else if (session.program[0] == '\0')
        return false;
    else if (request == whole_version_request && names_archive)
        std::snprintf(
            line,
            sizeof line,
            "%.*s: %s, %s %X",
            name_length,
            player.data(),
            session.program,
            archive.name,
            archive.crc
        );
    else
        std::snprintf(
            line, sizeof line, "*** %.*s uses %s", name_length, player.data(), session.program
        );
    base::text::copy_terminated(
        std::span<char>(out, capacity),
        std::string_view(line, base::text::whole_characters(line, capacity - 1))
    );
    return true;
}

bool version_report_due(RecorderSession& session, uint8_t request, uint32_t now) noexcept {
    if (request < first_version_request || request > whole_version_request)
        return false;
    auto& last = session.version_report_time[request - first_version_request];
    if (last != 0 && now - (last - 1) < version_report_ticks)
        return false;
    last = now + 1;
    return true;
}

} // namespace oa::netgame
