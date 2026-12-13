// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order text and the checks an order makes on a unit.

#include "oa/kingdoms/sim/orders/order_text.hpp"

#include "oa/base/game_math.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::orders {
namespace {

/// Map units in one world unit. A coordinate is multiplied by this, then
/// truncated toward zero.
constexpr double position_units = 65536.0;

/// Ticks in one second of a height or a wait time.
constexpr double time_units = 30.0;

/// A token this long, or longer, is not an order.
constexpr std::size_t order_token_limit = 256;

/// First letter an order token may open with.
constexpr unsigned order_letter_base = 0x41u;

/// How far past that letter the token may still name an order.
constexpr unsigned order_letter_span = 0x36u;

/// Flag bits kept by standing fire mode 2. Bits 17, 18, and 20 are cleared.
constexpr uint32_t standing_keep_mode_two = 0xffe9ffffu;

/// Move 1, fire 2, and unit order 2.
constexpr uint32_t standing_set_mode_two = 0x290000u;

/// Flag bits kept by standing fire mode 1. Bits 16, 17, 18, and 21 are cleared.
constexpr uint32_t standing_keep_mode_one = 0xffd8ffffu;

/// Fire 2 and unit order 1.
constexpr uint32_t standing_set_mode_one = 0x180000u;

/// Clears move, fire, and unit order. Every other flag bit is kept.
constexpr uint32_t standing_keep_mode_other = 0xffc0ffffu;

/// Mode value that selects the second standing fire pattern.
constexpr int32_t standing_mode_two = 2;

/// Mode value that selects the first standing fire pattern.
constexpr int32_t standing_mode_one = 1;

/// Keeps every flag except move and fire, bits 16 through 19.
constexpr uint32_t move_fire_keep = 0xfff0ffffu;

/// Largest standing-order number a line may name. Zero is the smallest.
constexpr int32_t order_value_limit = 2;

/// An order refuses the unit while this flag bit is set.
constexpr uint32_t order_refuses_unit = 0x1000u;

/// A transport refuses the unit while this activity bit is set.
constexpr uint8_t activity_refuses_load = 0x10u;

/// Cleared once an order line has issued a command, unless that command
/// asked not to make the unit selectable.
constexpr uint32_t select_held = 0x20u;

/// Low two bits of a standing-order number.
constexpr uint32_t order_number_bits = 3u;

/// Low two flag bits. They are the occupy kind stored on the unit.
constexpr uint32_t occupy_bits = 3u;

/// Occupy kind a lift requires.
constexpr uint32_t occupy_ready = 1u;

/// Occupy kind a transport will not load.
constexpr uint32_t occupy_blocked = 2u;

/// First byte that is a space besides the space character itself.
constexpr unsigned space_first = 9u;

/// Last byte that is a space besides the space character itself.
constexpr unsigned space_last = 13u;

/// The space character.
constexpr unsigned space_char = ' ';

/// First letter folded when names are compared.
constexpr unsigned fold_first = 'A';

/// Last letter folded when names are compared.
constexpr unsigned fold_last = 'Z';

/// Added to a folded letter.
constexpr unsigned fold_delta = 0x20u;

constexpr uint8_t command_move = 2;
constexpr uint8_t command_attack = 3;
constexpr uint8_t command_unload = 5;
constexpr uint8_t command_guard = 7;
constexpr uint8_t command_patrol = 9;
constexpr uint8_t command_reclaim = 12;

constexpr int32_t weapon_slot_first = 0;
constexpr int32_t weapon_slot_second = 1;
constexpr int32_t weapon_slot_third = 2;

/// Word a mobile build always carries. The parsed count is not this word.
constexpr int32_t mobile_build_carried = 1;

/// Word a self-destruct order carries.
constexpr int32_t self_destruct_carried = 1;

/// Last word of a reclaim that names one point.
constexpr int32_t reclaim_point_mark = 1;

/// Word set when a reclaim names two corners.
constexpr int32_t reclaim_area_mark = 1;

constexpr int32_t carry_kind = -1;
constexpr int32_t carry_extra = 0;
constexpr int32_t carry_mark = 1;

constexpr int32_t seat_status_one = 1;
constexpr int32_t seat_status_two = 2;

[[noreturn]] void missing_call(const char* name) noexcept {
    std::fprintf(stderr, "missing call: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void bad_index(const char* name) noexcept {
    std::fprintf(stderr, "bad index: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// True when `value` is zero, with either sign, or is not a number.
[[nodiscard]] bool zero_sets_c3(float value) noexcept {
    return value == 0.0f || std::isnan(value);
}

[[nodiscard]] bool order_space(unsigned char byte) noexcept {
    return byte == space_char || (byte >= space_first && byte <= space_last);
}

[[nodiscard]] unsigned fold_letter(unsigned char byte) noexcept {
    if (byte >= fold_first && byte <= fold_last)
        return byte + fold_delta;
    return byte;
}

/// Zero when the names match. Callers do not use the sign of a mismatch.
[[nodiscard]] int compare_names(const char* left, const char* right) noexcept {
    for (;;) {
        const unsigned a = fold_letter(static_cast<unsigned char>(*left++));
        const unsigned b = fold_letter(static_cast<unsigned char>(*right++));
        if (a != b)
            return a < b ? -1 : 1;
        if (a == 0)
            return 0;
    }
}

[[nodiscard]] int32_t scale_coord(float value, int32_t mission_scale) noexcept {
    const int32_t truncated =
        oa::base::game_math::truncate_low32(static_cast<double>(value) * position_units);
    return static_cast<int32_t>(
        static_cast<uint32_t>(truncated) * static_cast<uint32_t>(mission_scale)
    );
}

[[nodiscard]] int32_t scale_time(float value) noexcept {
    return oa::base::game_math::truncate_low32(static_cast<double>(value) * time_units);
}

[[nodiscard]] int32_t scale_whole(int32_t value, int32_t mission_scale) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(value) * static_cast<uint32_t>(mission_scale)
    );
}

[[nodiscard]] int32_t signed_high_half(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(value) >> 16));
}

struct Words {
    uintptr_t w[8] = {};
};

void issue_named(KingdomsUnit& unit, const char* script, const Words& words) noexcept {
    if (order_text_hooks.find_named_script == nullptr)
        missing_call("find named script");
    const uint8_t id = order_text_hooks.find_named_script(script);
    if (order_text_hooks.issue_order == nullptr)
        missing_call("issue order");
    order_text_hooks.issue_order(
        id,
        1,
        unit,
        words.w[0],
        words.w[1],
        words.w[2],
        words.w[3],
        words.w[4],
        words.w[5],
        words.w[6],
        words.w[7]
    );
}

void issue_chosen(KingdomsUnit& unit, uint8_t script_id, const Words& words) noexcept {
    if (order_text_hooks.issue_order == nullptr)
        missing_call("issue order");
    order_text_hooks.issue_order(
        script_id,
        1,
        unit,
        words.w[0],
        words.w[1],
        words.w[2],
        words.w[3],
        words.w[4],
        words.w[5],
        words.w[6],
        words.w[7]
    );
}

[[nodiscard]] uint8_t choose_script(
    KingdomsUnit& unit, uint8_t command, int32_t other, const OrderPoint* position, int32_t trailing
) noexcept {
    if (order_text_hooks.choose_order_script == nullptr)
        missing_call("choose order script");
    return order_text_hooks.choose_order_script(command, unit, other, position, trailing);
}

[[nodiscard]] uint16_t unit_type_id(const char* name) noexcept {
    if (order_text_hooks.find_unit_type_id == nullptr)
        missing_call("find unit type");
    return order_text_hooks.find_unit_type_id(name);
}

struct Parse {
    KingdomsUnit& unit;
    const KingdomsUnitDef& definition;
    std::span<const int16_t> build_ids;
    std::span<const MissionTypeName> names;
    std::span<const int32_t> name_ids;
    int32_t mission_scale = 0;
    bool issued = false;
    bool suppress_select = false;
};

[[nodiscard]] int32_t mission_count(const Parse& parse) noexcept {
    if (parse.names.size() > static_cast<std::size_t>(INT32_MAX))
        bad_index("mission names");
    return static_cast<int32_t>(parse.names.size());
}

void order_standing(Parse& parse, const char* token) noexcept {
    int first = 0;
    int second = 0;
    if (std::sscanf(token + 1, " %d %d", &first, &second) == 2 && first >= 0 &&
        first <= order_value_limit && second >= 0 && second <= order_value_limit) {
        const uint32_t packed = ((static_cast<uint32_t>(second) & order_number_bits) << 2 |
                                 (static_cast<uint32_t>(first) & order_number_bits))
                                << 16;
        parse.unit.flags = packed | (parse.unit.flags & move_fire_keep);
        return;
    }
    int mode = 0;
    if (std::sscanf(token + 1, " %d", &mode) == 1 && mode >= 0 && mode <= order_value_limit)
        set_standing_fire_order(&parse.unit, mode);
}

void order_move(Parse& parse, const char* token) noexcept {
    const bool attack_move = token[1] == 'a' || token[1] == 'A';
    const char* numbers = token + (attack_move ? 2 : 1);
    float x = 0.0f;
    float z = 0.0f;
    if (std::sscanf(numbers, " %f %f", &x, &z) != 2)
        return;
    const OrderPoint pos{
        scale_coord(x, parse.mission_scale), 0, scale_coord(z, parse.mission_scale)
    };
    const uint8_t script = choose_script(parse.unit, command_move, 0, &pos, 0);
    if (script == 0)
        return;
    Words words;
    words.w[1] = reinterpret_cast<uintptr_t>(&pos);
    if (attack_move)
        words.w[3] = static_cast<uintptr_t>(static_cast<intptr_t>(-1));
    issue_chosen(parse.unit, script, words);
    parse.issued = true;
}

void order_unload(Parse& parse, const char* token) noexcept {
    float x = 0.0f;
    float z = 0.0f;
    if (std::sscanf(token + 1, " %f %f", &x, &z) != 2)
        return;
    const OrderPoint pos{
        scale_coord(x, parse.mission_scale), 0, scale_coord(z, parse.mission_scale)
    };
    const uint8_t script = choose_script(parse.unit, command_unload, 0, &pos, 0);
    if (script == 0)
        return;
    Words words;
    words.w[1] = reinterpret_cast<uintptr_t>(&pos);
    issue_chosen(parse.unit, script, words);
    parse.issued = true;
}

void order_guard(Parse& parse, const char* token) noexcept {
    char name[order_token_limit] = {};
    if (std::sscanf(token + 1, " %[a-zA-Z0-9_.]", name) != 1)
        return;
    const int32_t id =
        lookup_mission_type_id(name, parse.names, parse.name_ids, mission_count(parse), 0);
    if (id == 0)
        return;
    const uint8_t script = choose_script(parse.unit, command_guard, id, nullptr, 0);
    if (script == 0)
        return;
    Words words;
    words.w[0] = static_cast<uintptr_t>(id);
    issue_chosen(parse.unit, script, words);
    parse.issued = true;
}

void order_patrol(Parse& parse, const char* token) noexcept {
    float x = 0.0f;
    float z = 0.0f;
    float height = 0.0f;
    if (std::sscanf(token + 1, " %f %f %f", &x, &z, &height) < 2)
        return;
    const OrderPoint pos{
        scale_coord(x, parse.mission_scale), 0, scale_coord(z, parse.mission_scale)
    };
    const uint8_t script = choose_script(parse.unit, command_patrol, 0, &pos, 0);
    if (script == 0)
        return;
    Words words;
    words.w[1] = reinterpret_cast<uintptr_t>(&pos);
    words.w[2] = static_cast<uintptr_t>(scale_time(height));
    issue_chosen(parse.unit, script, words);
    parse.issued = true;
    parse.suppress_select = true;
}

void order_attack_point(Parse& parse, float x, float z) noexcept {
    const OrderPoint pos{
        scale_coord(x, parse.mission_scale), 0, scale_coord(z, parse.mission_scale)
    };
    const uint8_t script = choose_script(parse.unit, command_attack, 0, &pos, 0);
    if (script == 0)
        return;
    Words words;
    words.w[1] = reinterpret_cast<uintptr_t>(&pos);
    issue_chosen(parse.unit, script, words);
    parse.issued = true;
    parse.suppress_select = true;
}

void order_attack_name(Parse& parse, const char* token) noexcept {
    char name[order_token_limit] = {};
    if (std::sscanf(token + 1, " %[a-zA-Z0-9_.]", name) != 1)
        return;
    const uint16_t type = unit_type_id(name);
    if (type != 0) {
        Words words;
        words.w[2] = type;
        issue_named(parse.unit, "ATTACKUTYPE", words);
        parse.issued = true;
        return;
    }
    const int32_t id =
        lookup_mission_type_id(name, parse.names, parse.name_ids, mission_count(parse), 0);
    if (id == 0)
        return;
    const uint8_t script = choose_script(parse.unit, command_attack, id, nullptr, 0);
    if (script == 0)
        return;
    Words words;
    words.w[0] = static_cast<uintptr_t>(id);
    issue_chosen(parse.unit, script, words);
    parse.issued = true;
}

void order_attack(Parse& parse, const char* token) noexcept {
    float x = 0.0f;
    float z = 0.0f;
    if (std::sscanf(token + 1, " %f %f", &x, &z) == 2)
        order_attack_point(parse, x, z);
    else
        order_attack_name(parse, token);
}

void order_weapon(Parse& parse, const char* token) noexcept {
    int count = mobile_build_carried;
    const unsigned char slot_char = static_cast<unsigned char>(token[2]);
    int slot = weapon_slot_first;
    const char* numbers = nullptr;
    if (slot_char == space_char) {
        slot = weapon_slot_first;
        numbers = token + 2;
    } else if (slot_char == '1') {
        slot = weapon_slot_first;
        numbers = token + 3;
    } else if (slot_char == '2') {
        slot = weapon_slot_second;
        numbers = token + 3;
    } else if (slot_char == '3') {
        slot = weapon_slot_third;
        numbers = token + 3;
    } else {
        return;
    }
    (void)std::sscanf(numbers, " %d", &count);
    Words words;
    words.w[2] = static_cast<uintptr_t>(slot);
    words.w[3] = static_cast<uintptr_t>(count);
    issue_named(parse.unit, "BUILDWEAPON", words);
}

void order_build(Parse& parse, const char* token) noexcept {
    if (token[1] == 'w' || token[1] == 'W') {
        order_weapon(parse, token);
        return;
    }
    int count = mobile_build_carried;
    if (parse.unit.motion != 0) {
        char name[order_token_limit] = {};
        float x = 0.0f;
        float z = 0.0f;
        if (std::sscanf(token + 1, " %[a-zA-Z0-9_.] %d %f %f", name, &count, &x, &z) != 4)
            return;
        (void)count;
        const OrderPoint pos{
            scale_coord(x, parse.mission_scale), 0, scale_coord(z, parse.mission_scale)
        };
        const uint16_t type = unit_type_id(name);
        if (type == 0)
            return;
        if (build_list_has_type(parse.definition, parse.build_ids, type) == 0)
            return;
        const bool flyer = (parse.definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
        Words words;
        words.w[1] = reinterpret_cast<uintptr_t>(&pos);
        words.w[2] = type;
        words.w[3] = static_cast<uintptr_t>(mobile_build_carried);
        issue_named(parse.unit, flyer ? "VTOL_MobileBuild" : "MOBILEBUILD", words);
        parse.issued = true;
        return;
    }
    char name[order_token_limit] = {};
    if (std::sscanf(token + 1, " %[a-zA-Z0-9_.] %d", name, &count) < 1)
        return;
    const uint16_t type = unit_type_id(name);
    if (type == 0)
        return;
    Words words;
    words.w[2] = type;
    words.w[3] = static_cast<uintptr_t>(count);
    issue_named(parse.unit, "BUILDINGBUILD", words);
    parse.issued = true;
}

void order_wait(Parse& parse, const char* token) noexcept {
    if (token[1] == 'a' || token[1] == 'A') {
        char name[order_token_limit] = {};
        uintptr_t subject = 0;
        if (std::sscanf(token + 2, " %[a-zA-Z0-9.]", name) == 1) {
            const int32_t id =
                lookup_mission_type_id(name, parse.names, parse.name_ids, mission_count(parse), 0);
            if (id == 0)
                return;
            subject = static_cast<uintptr_t>(id);
        } else {
            subject = reinterpret_cast<uintptr_t>(&parse.unit);
        }
        Words words;
        words.w[0] = subject;
        issue_named(parse.unit, "WAITFORATTACK", words);
        parse.issued = true;
        return;
    }
    float amount = 0.0f;
    int count = 0;
    const int got = std::sscanf(token + 1, " %f %d", &amount, &count);
    if (got == 1)
        count = 0;
    else if (got != 2)
        return;
    else
        count = scale_whole(count, parse.mission_scale);
    Words words;
    words.w[2] = static_cast<uintptr_t>(scale_time(amount));
    words.w[3] = static_cast<uintptr_t>(count);
    issue_named(parse.unit, "WAIT", words);
    parse.issued = true;
}

void order_self_destruct(Parse& parse) noexcept {
    Words words;
    words.w[2] = static_cast<uintptr_t>(self_destruct_carried);
    issue_named(parse.unit, "SELFDESTRUCTFG", words);
    parse.issued = true;
    parse.suppress_select = true;
}

void order_make_selectable(Parse& parse) noexcept {
    issue_named(parse.unit, "MAKESELECTABLE", Words{});
    parse.issued = true;
    parse.suppress_select = true;
}

void order_carry(Parse& parse, const char* token) noexcept {
    char name[order_token_limit] = {};
    if (std::sscanf(token + 1, " %[a-zA-Z0-9_.]", name) != 1)
        return;
    const int32_t id =
        lookup_mission_type_id(name, parse.names, parse.name_ids, mission_count(parse), 0);
    if (id == 0)
        return;
    if (order_text_hooks.send_carry_link == nullptr)
        missing_call("send carry link");
    order_text_hooks.send_carry_link(parse.unit, id, carry_kind, carry_extra, carry_mark);
}

void order_level(Parse& parse, const char* token) noexcept {
    float level = 0.0f;
    if (std::sscanf(token + 1, " %f", &level) != 1)
        return;
    parse.unit.level_override = level;
}

void order_reclaim(Parse& parse, const char* token) noexcept {
    float a = 0.0f;
    float b = 0.0f;
    float c = 0.0f;
    float d = 0.0f;
    const int got = std::sscanf(token + 1, " %f %f %f %f", &a, &b, &c, &d);
    if (got == 2) {
        const OrderPoint pos{
            scale_coord(a, parse.mission_scale), 0, scale_coord(b, parse.mission_scale)
        };
        const uint8_t script =
            choose_script(parse.unit, command_reclaim, 0, &pos, reclaim_point_mark);
        if (script == 0)
            return;
        Words words;
        words.w[1] = reinterpret_cast<uintptr_t>(&pos);
        issue_chosen(parse.unit, script, words);
        parse.issued = true;
        return;
    }
    if (got != 4)
        return;
    const OrderPoint first{
        scale_coord(a, parse.mission_scale), 0, scale_coord(b, parse.mission_scale)
    };
    const OrderPoint second{
        scale_coord(c, parse.mission_scale), 0, scale_coord(d, parse.mission_scale)
    };
    const uint8_t script = choose_script(parse.unit, command_reclaim, 0, nullptr, 0);
    if (script == 0)
        return;
    Words words;
    words.w[5] = static_cast<uintptr_t>(reclaim_area_mark);
    words.w[6] = reinterpret_cast<uintptr_t>(&first);
    words.w[7] = reinterpret_cast<uintptr_t>(&second);
    issue_chosen(parse.unit, script, words);
    parse.issued = true;
}

void order_cloak(Parse& parse) noexcept {
    if (!(parse.definition.cloak_cost > 0.0f))
        return;
    parse.unit.flags |= OA_KINGDOMS_UNIT_CLOAKED;
}

void dispatch_token(Parse& parse, const char* token) noexcept {
    const unsigned first = static_cast<unsigned char>(token[0]);
    if (first - order_letter_base > order_letter_span)
        return;
    switch (first) {
    case 'A':
    case 'a':
        order_attack(parse, token);
        break;
    case 'B':
    case 'b':
        order_build(parse, token);
        break;
    case 'C':
    case 'c':
        order_cloak(parse);
        break;
    case 'D':
    case 'd':
        order_self_destruct(parse);
        break;
    case 'G':
    case 'g':
        order_guard(parse, token);
        break;
    case 'I':
    case 'i':
        order_carry(parse, token);
        break;
    case 'M':
    case 'm':
        order_move(parse, token);
        break;
    case 'O':
    case 'o':
        order_standing(parse, token);
        break;
    case 'P':
    case 'p':
        order_patrol(parse, token);
        break;
    case 'R':
    case 'r':
        order_reclaim(parse, token);
        break;
    case 'S':
    case 's':
        order_make_selectable(parse);
        break;
    case 'U':
    case 'u':
        order_unload(parse, token);
        break;
    case 'V':
    case 'v':
        order_level(parse, token);
        break;
    case 'W':
    case 'w':
        order_wait(parse, token);
        break;
    default:
        break;
    }
}

void finish_line(Parse& parse) noexcept {
    if (!parse.issued)
        return;
    parse.unit.flags &= ~select_held;
    if (parse.suppress_select)
        return;
    issue_named(parse.unit, "MAKESELECTABLE", Words{});
}

[[nodiscard]] bool seat_in_play(const KingdomsPlayer& seat) noexcept {
    return seat.occupied != 0 && (seat.status == seat_status_one || seat.status == seat_status_two);
}

[[nodiscard]] int32_t target_rise(const KingdomsUnit& target, const KingdomsUnitDef& def) noexcept {
    return signed_high_half(def.extent_or_model) + signed_high_half(target.pos_y);
}

} // namespace

OrderTextHooks order_text_hooks{};

int32_t lookup_mission_type_id(
    const char* name,
    std::span<const MissionTypeName> rows,
    std::span<const int32_t> ids,
    int32_t count,
    int32_t start_id
) noexcept {
    int32_t begin = 0;
    if (start_id != 0) {
        if (ids.empty())
            bad_index("mission ids");
        if (ids[0] == start_id) {
            begin = 1;
        } else {
            int32_t index = 1;
            bool found = false;
            while (index < count) {
                const int32_t at = index;
                ++index;
                if (at < 0 || static_cast<std::size_t>(at) >= ids.size())
                    bad_index("mission ids");
                if (ids[static_cast<std::size_t>(at)] == start_id) {
                    found = true;
                    break;
                }
            }
            if (!found)
                return 0;
            begin = index;
        }
    }
    if (name == nullptr)
        return 0;
    for (int32_t index = begin; index < count; ++index) {
        if (index < 0 || static_cast<std::size_t>(index) >= rows.size())
            bad_index("mission names");
        if (static_cast<std::size_t>(index) >= ids.size())
            bad_index("mission ids");
        const MissionTypeName& row = rows[static_cast<std::size_t>(index)];
        const int32_t id = ids[static_cast<std::size_t>(index)];
        if (row.alternate != nullptr && compare_names(row.alternate, name) == 0 && id != 0)
            return id;
        if (row.primary != nullptr && compare_names(row.primary, name) == 0 && id != 0)
            return id;
    }
    return 0;
}

void sim_parse_order_text(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    std::span<const int16_t> build_ids,
    const char* text,
    std::span<const MissionTypeName> names,
    std::span<const int32_t> name_ids,
    int32_t mission_scale
) noexcept {
    if (text == nullptr || text[0] == '\0')
        return;
    Parse parse{unit, definition, build_ids, names, name_ids, mission_scale, false, false};
    const char* cursor = text;
    for (;;) {
        while (order_space(static_cast<unsigned char>(*cursor)))
            ++cursor;
        std::size_t length = 0;
        while (cursor[length] != '\0' && cursor[length] != ',')
            ++length;
        const bool too_long = length >= order_token_limit;
        char token[order_token_limit] = {};
        if (!too_long) {
            std::memcpy(token, cursor, length);
            token[length] = '\0';
        }
        cursor += length;
        if (*cursor == ',')
            ++cursor;
        if (!too_long)
            dispatch_token(parse, token);
        if (*cursor == '\0')
            break;
    }
    finish_line(parse);
}

int32_t build_list_has_type(
    const KingdomsUnitDef& definition, std::span<const int16_t> build_ids, int32_t type_id
) noexcept {
    const int32_t count = static_cast<int32_t>(definition.build_list_a);
    if (count <= 0)
        return 0;
    const uint16_t want = static_cast<uint16_t>(type_id);
    for (int32_t index = 0; index < count; ++index) {
        if (index < 0 || static_cast<std::size_t>(index) >= build_ids.size())
            bad_index("build list");
        if (static_cast<uint16_t>(build_ids[static_cast<std::size_t>(index)]) == want)
            return 1;
    }
    return 0;
}

void set_standing_fire_order(KingdomsUnit* unit, int32_t mode) noexcept {
    if (unit == nullptr)
        return;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if (mode == standing_mode_two)
        unit->flags = (unit->flags & standing_keep_mode_two) | standing_set_mode_two;
    else if (mode == standing_mode_one)
        unit->flags = (unit->flags & standing_keep_mode_one) | standing_set_mode_one;
    else
        unit->flags &= standing_keep_mode_other;
}

void notify_unit_callbacks(UnitCallbackNode* head, int32_t code) noexcept {
    for (UnitCallbackNode* node = head; node != nullptr; node = node->next) {
        if (node->target == nullptr)
            continue;
        if (order_text_hooks.notify_unit_callback == nullptr)
            missing_call("unit callback");
        order_text_hooks.notify_unit_callback(node->target, code);
    }
}

int32_t carrier_may_lift(
    const KingdomsUnit& carrier,
    const KingdomsUnitDef& carrier_def,
    const KingdomsPlayer& carrier_seat,
    const KingdomsUnit* target,
    const KingdomsUnitDef* target_def,
    const KingdomsPlayer* target_seat,
    uint8_t sea_level
) noexcept {
    if (target == nullptr || target == &carrier)
        return 0;
    if (target_def == nullptr)
        bad_index("unit definition");
    if (target_seat == nullptr)
        bad_index("seat");
    if ((target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    if ((target->flags & order_refuses_unit) != 0)
        return 0;
    if (!zero_sets_c3(target->build_remaining))
        return 0;
    if ((carrier_def.capability_flags & OA_KINGDOMS_CAP_BUILDER) == 0)
        return 0;
    const uint32_t health = static_cast<uint32_t>(static_cast<int32_t>(target->health));
    if (health == target_def->max_damage)
        return 0;
    if ((target->flags & occupy_bits) != occupy_ready)
        return 0;
    if (target_seat->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        return 0;
    if (carrier_seat.allied[target_seat->index] == 0)
        return 0;
    const bool water = (carrier_def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    const bool amphibious = (carrier_def.trait_flags & OA_KINGDOMS_TRAIT_AMPHIBIOUS) != 0;
    const int32_t rise = target_rise(*target, *target_def);
    if (water && !amphibious) {
        if (rise < static_cast<int32_t>(sea_level))
            return 0;
    }
    if (!water) {
        const int32_t floor =
            static_cast<int32_t>(sea_level) - static_cast<int32_t>(carrier_def.max_water_depth);
        if (rise < floor)
            return 0;
    }
    return 1;
}

int32_t unfinished_build_target(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const KingdomsUnit* target,
    const KingdomsPlayer* target_seat,
    std::span<const int16_t> build_ids
) noexcept {
    if (target == nullptr || target == &unit)
        return 0;
    if ((target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    if ((target->flags & order_refuses_unit) != 0)
        return 0;
    if (zero_sets_c3(target->build_remaining))
        return 0;
    if (target_seat != &seat)
        return 0;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
        return 0;
    if (unit.motion == 0)
        return 0;
    if ((definition.capability_flags & OA_KINGDOMS_CAP_BUILDER_LIMITED) != 0 &&
        build_list_has_type(definition, build_ids, target->type_index) == 0) {
        return 0;
    }
    return 1;
}

int32_t carried_cargo_size(
    const KingdomsUnit& carrier,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions
) noexcept {
    uint32_t sum = 0;
    uint32_t link = carrier.chain;
    while (link != 0) {
        if (link >= units.size())
            bad_index("carried units");
        const KingdomsUnit& child = units[link];
        if (child.carrier == static_cast<uint32_t>(carrier.slot_index)) {
            if (child.def >= definitions.size())
                bad_index("unit definitions");
            sum += definitions[child.def].transported_size;
        }
        link = child.chain_next;
    }
    return static_cast<int32_t>(sum);
}

int32_t transport_can_load(
    const KingdomsUnit& transport,
    const KingdomsUnitDef& transport_def,
    const KingdomsPlayer& transport_seat,
    const KingdomsUnit* cargo,
    const KingdomsUnitDef* cargo_def,
    const KingdomsPlayer* cargo_seat,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    uint8_t sea_level
) noexcept {
    if ((transport.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    if ((transport.flags & order_refuses_unit) != 0)
        return 0;
    if (!zero_sets_c3(transport.build_remaining))
        return 0;
    if ((transport.activity & activity_refuses_load) != 0)
        return 0;
    if (cargo == nullptr || cargo == &transport)
        return 0;
    if (cargo_def == nullptr)
        bad_index("unit definition");
    if (cargo_seat == nullptr)
        bad_index("seat");
    if ((cargo->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    if ((cargo->flags & order_refuses_unit) != 0)
        return 0;
    if (!zero_sets_c3(cargo->build_remaining))
        return 0;
    if ((cargo->activity & activity_refuses_load) != 0)
        return 0;
    if (!seat_in_play(transport_seat) || !seat_in_play(*cargo_seat))
        return 0;
    if (cargo_seat != &transport_seat)
        return 0;
    if ((cargo_def->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
        return 0;
    if ((cargo_def->capability_flags & OA_KINGDOMS_CAP_CANT_TRANSPORT) != 0)
        return 0;
    if ((transport_def.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) == 0)
        return 0;
    if (cargo->motion == 0)
        return 0;
    if ((cargo->flags & occupy_bits) == occupy_blocked)
        return 0;
    if (cargo_def->transported_size > transport_def.transport_size)
        return 0;
    if ((transport_def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0 &&
        cargo_def->min_water_depth >= 0) {
        return 0;
    }
    const uint32_t height =
        static_cast<uint32_t>(cargo_def->extent_or_model) + static_cast<uint32_t>(cargo->pos_y);
    const int32_t sea = static_cast<int32_t>(static_cast<uint32_t>(sea_level) << 16);
    if (static_cast<int32_t>(height) <= sea)
        return 0;
    if (!zero_sets_c3(cargo->build_remaining))
        return 0;
    if (order_text_hooks.count_carried_children == nullptr)
        missing_call("count carried children");
    const int32_t carried = order_text_hooks.count_carried_children(transport);
    if (carried >= static_cast<int32_t>(transport_def.transport_capacity))
        return 0;
    const uint32_t used = static_cast<uint32_t>(carried_cargo_size(transport, units, definitions));
    const uint32_t sum = used + cargo_def->transported_size;
    const int32_t room = static_cast<int32_t>(transport_def.transport_size_capacity);
    return static_cast<int32_t>(sum) <= room ? 1 : 0;
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::order_text_not_implemented.empty());
