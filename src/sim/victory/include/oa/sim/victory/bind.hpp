// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Registers victory and defeat conditions from a mission header. The caller
// supplies the condition record, the key table, and the shifts and character
// set its game uses. No game's numbers are fixed here.
#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace oa::sim::victory {

/// What is wrong with a condition's text.
enum class BindError : uint8_t {
    none,                 ///< the conditions are registered
    type_name_too_long,   ///< a unit type name does not fit the name field with its NUL
    group_full,           ///< the condition's group is already full
    missing_unit_type,    ///< the text does not start with a unit type
    missing_comma,        ///< a comma before an integer is missing
    missing_integer,      ///< an integer after a comma is missing
    integer_out_of_range, ///< an integer lies outside the signed 32-bit range
    embedded_nul,         ///< the text holds a NUL
};

/// A unit type and the integers that follow it.
struct ParsedText {
    std::string_view type{};
    std::array<int32_t, 3> values{};
    BindError error{BindError::none};
};

/// A built condition, or why its text was refused.
///
/// @tparam Condition the condition record
template <typename Condition>
struct Made {
    std::optional<Condition> condition{};
    BindError error{BindError::none};
};

/// Tells whether a character may appear in a unit type name.
///
/// @param c character
/// @param letters_only true when only A-Z and a-z count
/// @return true when the character is part of a type name
[[nodiscard]] constexpr bool type_character(char c, bool letters_only) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
        return true;
    if (letters_only)
        return false;
    return (c >= '0' && c <= '9') || c == '_';
}

/// Tells whether a unit type name is ANYTYPE, in any case.
///
/// @param text unit type name
/// @return true for ANYTYPE
[[nodiscard]] inline bool any_type(std::string_view text) {
    constexpr std::string_view any = "anytype";
    if (text.size() != any.size())
        return false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c + 32);
        if (c != any[i])
            return false;
    }
    return true;
}

/// Stores a condition's unit type name.
///
/// @param[in,out] condition condition whose name is set
/// @param text the name
/// @param capacity bytes of the name field, its NUL included
/// @return false, with nothing stored, when the name does not fit
template <typename Condition>
[[nodiscard]] bool
set_type_name(Condition& condition, std::string_view text, std::size_t capacity) {
    if (text.size() >= capacity)
        return false;
    for (std::size_t i = 0; i < text.size(); ++i)
        condition.type_name[i] = text[i];
    condition.type_name[text.size()] = '\0';
    return true;
}

/// Reads condition text: a unit type, then comma-separated integers.
///
/// Each integer reads as scanf's %i does: optional leading space and sign, then
/// octal after a 0, hexadecimal after 0x, else decimal, up to the first other character.
///
/// @param text condition text
/// @param count integers to read, at most 3
/// @param letters_only true when the type name is only A-Z and a-z
/// @return the type and the integers, or why the text was refused
[[nodiscard]] inline ParsedText
parse_condition_text(std::string_view text, std::size_t count, bool letters_only) {
    ParsedText result;
    const auto refuse = [&result](BindError error) {
        result.error = error;
        return result;
    };
    std::size_t at = 0;
    while (at < text.size() && type_character(text[at], letters_only))
        ++at;
    if (at == 0)
        return refuse(BindError::missing_unit_type);
    result.type = text.substr(0, at);
    for (std::size_t i = 0; i < count; ++i) {
        if (at >= text.size() || text[at++] != ',')
            return refuse(BindError::missing_comma);
        while (at < text.size() && (text[at] == ' ' || text[at] == '\t' || text[at] == '\n' ||
                                    text[at] == '\r' || text[at] == '\f' || text[at] == '\v'))
            ++at;
        bool negative = false;
        if (at < text.size() && (text[at] == '-' || text[at] == '+'))
            negative = text[at++] == '-';
        unsigned radix = 10;
        if (at < text.size() && text[at] == '0') {
            radix = 8;
            if (at + 1 < text.size() && (text[at + 1] == 'x' || text[at + 1] == 'X')) {
                radix = 16;
                at += 2;
            }
        }
        const auto begin = at;
        uint64_t value = 0;
        while (at < text.size()) {
            const unsigned char ch = static_cast<unsigned char>(text[at]);
            unsigned digit = ch >= '0' && ch <= '9'   ? ch - '0'
                             : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10
                             : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10
                                                      : 99;
            if (digit >= radix)
                break;
            value = value * radix + digit;
            if (value > (negative ? 0x80000000ULL : 0x7fffffffULL))
                return refuse(BindError::integer_out_of_range);
            ++at;
        }
        if (at == begin)
            return refuse(BindError::missing_integer);
        result.values[i] = std::bit_cast<int32_t>(
            negative ? 0U - static_cast<uint32_t>(value) : static_cast<uint32_t>(value)
        );
    }
    return result;
}

/// Builds a condition that names a unit type and holds nothing else yet.
///
/// @param kind condition kind
/// @param type unit type name
/// @return the condition, or nothing when the name does not fit
template <typename Rules>
[[nodiscard]] std::optional<typename Rules::Condition>
named_type_condition(decltype(Rules::empty_victory) kind, std::string_view type) {
    typename Rules::Condition condition{};
    condition.kind = kind;
    if (!set_type_name(condition, type, Rules::name_capacity))
        return std::nullopt;
    return condition;
}

/// Builds a move-to-radius condition.
///
/// ANYTYPE stores no name. The point's height is the caller's unplaced height.
/// Horizontal coordinates and the radius are shifted by the caller's amounts.
///
/// @param type unit type name, or ANYTYPE
/// @param x point x
/// @param z point z
/// @param radius radius
/// @return the condition, or nothing when the name does not fit
template <typename Rules>
[[nodiscard]] std::optional<typename Rules::Condition>
move_to_radius_condition(std::string_view type, int32_t x, int32_t z, int32_t radius) {
    auto condition = named_type_condition<Rules>(
        Rules::move_unit_to_radius, any_type(type) ? std::string_view{} : type
    );
    if (!condition)
        return std::nullopt;
    condition->point.x = static_cast<int32_t>(static_cast<uint32_t>(x) << Rules::position_shift);
    condition->point.y = Rules::unplaced_height;
    condition->point.z = static_cast<int32_t>(static_cast<uint32_t>(z) << Rules::position_shift);
    condition->radius = static_cast<int32_t>(static_cast<uint32_t>(radius) << Rules::radius_shift);
    return condition;
}

/// Builds a pass-line condition.
///
/// ANYTYPE stores no name. The line is shifted by the caller's amount.
///
/// @param kind the pass-line kind
/// @param type unit type name, or ANYTYPE
/// @param line line position before the shift
/// @return the condition, or nothing for another kind or a name that does not fit
template <typename Rules>
[[nodiscard]] std::optional<typename Rules::Condition>
pass_line_condition(decltype(Rules::empty_victory) kind, std::string_view type, int32_t line) {
    if (kind != Rules::unit_type_passes_x && kind != Rules::unit_type_passes_z)
        return std::nullopt;
    auto condition = named_type_condition<Rules>(kind, any_type(type) ? std::string_view{} : type);
    if (!condition)
        return std::nullopt;
    condition->line = line >> Rules::line_shift;
    return condition;
}

/// Turns a builder's result into a made condition.
///
/// @param condition the builder's condition, or nothing for a name that does not fit
/// @return the condition, or type_name_too_long
template <typename Condition>
[[nodiscard]] Made<Condition> made_from(std::optional<Condition> condition) {
    if (!condition)
        return Made<Condition>{std::nullopt, BindError::type_name_too_long};
    return Made<Condition>{std::move(*condition), BindError::none};
}

/// Builds the condition a header key registers.
///
/// @param kind condition kind
/// @param text the key's text, or null for a kind that reads an integer
/// @param number the key's integer, for a timer or a pass line of any unit
/// @param[in,out] previous optional shared coordinate for a circle and the following lines
/// @return the condition, or the error in its text
template <typename Rules>
[[nodiscard]] Made<typename Rules::Condition> make_condition(
    decltype(Rules::empty_victory) kind,
    const std::string_view* text,
    int32_t number,
    std::optional<int32_t>* previous = nullptr
) {
    using Condition = typename Rules::Condition;
    const std::string_view source = text != nullptr ? *text : std::string_view{};
    if (kind == Rules::build_unit_type || kind == Rules::kill_all_of_type ||
        kind == Rules::all_units_killed_of_type || kind == Rules::capture_unit_type)
        return made_from(named_type_condition<Rules>(kind, source));
    if (kind == Rules::kill_unit_type || kind == Rules::unit_type_killed) {
        const ParsedText parsed = parse_condition_text(source, 1, Rules::letters_only);
        if (parsed.error != BindError::none)
            return Made<Condition>{std::nullopt, parsed.error};
        auto condition = named_type_condition<Rules>(kind, parsed.type);
        if (condition)
            condition->kills_left = parsed.values[0];
        return made_from(std::move(condition));
    }
    if (kind == Rules::move_unit_to_radius) {
        const ParsedText parsed = parse_condition_text(source, 3, Rules::letters_only);
        if (parsed.error != BindError::none)
            return Made<Condition>{std::nullopt, parsed.error};
        if (previous)
            *previous = parsed.values[0];
        return made_from(
            move_to_radius_condition<Rules>(
                parsed.type, parsed.values[0], parsed.values[1], parsed.values[2]
            )
        );
    }
    if (kind == Rules::unit_type_passes_x || kind == Rules::unit_type_passes_z) {
        const ParsedText parsed = parse_condition_text(source, 1, Rules::letters_only);
        if (previous && previous->has_value() &&
            (parsed.error == BindError::missing_comma ||
             parsed.error == BindError::missing_integer))
            return made_from(pass_line_condition<Rules>(kind, parsed.type, **previous));
        if (parsed.error != BindError::none)
            return Made<Condition>{std::nullopt, parsed.error};
        if (previous)
            *previous = parsed.values[0];
        return made_from(pass_line_condition<Rules>(kind, parsed.type, parsed.values[0]));
    }
    Condition condition{};
    condition.kind = kind;
    if (kind == Rules::victory_timer || kind == Rules::death_timer)
        condition.deadline = static_cast<uint32_t>(number) * Rules::ticks_per_second;
    else if (kind == Rules::any_unit_passes_x || kind == Rules::any_unit_passes_z)
        condition.line = number >> Rules::line_shift;
    return Made<Condition>{condition, BindError::none};
}

/// Adds a condition to the end of a group.
///
/// @param[in,out] controller controller being filled
/// @param condition condition to add
/// @param group the condition's group
/// @param victory_group the group stored in the victory array
/// @return group_full, with nothing added, when the group is full
template <typename Controller, typename Condition, typename Group>
[[nodiscard]] BindError
append_condition(Controller& controller, Condition condition, Group group, Group victory_group) {
    const bool victory = group == victory_group;
    auto& count = victory ? controller.victory_count : controller.defeat_count;
    auto& array = victory ? controller.victory : controller.defeat;
    if (count < 0 || count >= static_cast<int32_t>(array.size()))
        return BindError::group_full;
    array[static_cast<std::size_t>(count)] = std::move(condition);
    ++count;
    return BindError::none;
}

/// Adds a made condition to its group.
///
/// @param[in,out] controller controller being filled
/// @param made the condition, or the error in its text
/// @param group the condition's group
/// @param victory_group the group stored in the victory array
/// @return the text's error, group_full, or none
template <typename Controller, typename Condition, typename Group>
[[nodiscard]] BindError
append_made(Controller& controller, Made<Condition> made, Group group, Group victory_group) {
    if (!made.condition)
        return made.error;
    return append_condition(controller, std::move(*made.condition), group, victory_group);
}

/// Tells whether a kind reads its text from the header.
///
/// @param kind condition kind
/// @return true for a kind whose key holds condition text
template <typename Rules, typename Kind>
[[nodiscard]] constexpr bool reads_text(Kind kind) {
    return kind == Rules::build_unit_type || kind == Rules::capture_unit_type ||
           kind == Rules::kill_all_of_type || kind == Rules::kill_unit_type ||
           kind == Rules::move_unit_to_radius || kind == Rules::unit_type_passes_x ||
           kind == Rules::unit_type_passes_z || kind == Rules::all_units_killed_of_type ||
           kind == Rules::unit_type_killed;
}

/// Registers every condition the header names.
///
/// A malformed key stops the registration when the caller asks it to, and the
/// controller is left unregistered. Otherwise that key is skipped. An empty
/// group receives its default only when the caller asks for that group. The
/// victory choice is the caller's each time, because a campaign may want the
/// defeat default with no victory default.
///
/// @param[in,out] controller controller to fill; registration_complete is set at the end
/// @param host reads integer and text keys
/// @param keys the condition table
/// @param count keys in the table
/// @param install_empty_victory true to add the victory default when none was read
/// @param install_empty_defeat true to add the defeat default when none was read
/// @param reuse_line true when a missing line number retains the previous coordinate
/// @return none, or the first error that stopped the registration
template <typename Rules, typename Controller, typename Host, typename Key>
[[nodiscard]] BindError register_conditions(
    Controller& controller,
    Host& host,
    const Key* keys,
    std::size_t count,
    bool install_empty_victory,
    bool install_empty_defeat,
    bool reuse_line = false
) {
    std::optional<int32_t> previous;
    controller.registration_complete = false;
    for (std::size_t i = 0; i < count; ++i) {
        const Key& key = keys[i];
        const auto kind = key.kind;
        BindError error = BindError::none;
        if (reads_text<Rules>(kind)) {
            auto held = host.text(key.key);
            if (held) {
                std::string_view view{*held};
                if (view.size() > 255)
                    view = view.substr(0, 255);
                if (view.find('\0') != std::string_view::npos)
                    error = BindError::embedded_nul;
                else
                    error = append_made(
                        controller,
                        make_condition<Rules>(kind, &view, 0, reuse_line ? &previous : nullptr),
                        key.group,
                        Rules::victory
                    );
            }
        } else if (kind == Rules::victory_timer || kind == Rules::death_timer) {
            const auto value = host.integer(key.key, 0);
            if (value > 0)
                error = append_made(
                    controller,
                    make_condition<Rules>(kind, nullptr, value),
                    key.group,
                    Rules::victory
                );
        } else if (kind == Rules::any_unit_passes_x || kind == Rules::any_unit_passes_z) {
            const auto value = host.integer(key.key, -1);
            if (value >= 0)
                error = append_made(
                    controller,
                    make_condition<Rules>(kind, nullptr, value),
                    key.group,
                    Rules::victory
                );
        } else if (host.integer(key.key, 0) != 0) {
            error = append_made(
                controller, make_condition<Rules>(kind, nullptr, 0), key.group, Rules::victory
            );
        }
        if (error != BindError::none) {
            if (error != BindError::group_full && !Rules::stop_on_bad_text)
                continue;
            return error;
        }
    }
    if (install_empty_victory && controller.victory_count == 0)
        (void)append_made(
            controller,
            make_condition<Rules>(Rules::empty_victory, nullptr, 0),
            Rules::victory,
            Rules::victory
        );
    if (install_empty_defeat && controller.defeat_count == 0)
        (void)append_made(
            controller,
            make_condition<Rules>(Rules::empty_defeat, nullptr, 0),
            Rules::defeat,
            Rules::victory
        );
    controller.registration_complete = true;
    return BindError::none;
}

} // namespace oa::sim::victory
