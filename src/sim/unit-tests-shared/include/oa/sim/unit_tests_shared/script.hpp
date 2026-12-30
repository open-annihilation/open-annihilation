// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/tdf.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <stdint.h>
#include <string_view>

namespace oa::sim::unit_tests_shared {

/// Finds a placed unit, trying each row's identifier before its unit name.
/// @param created parallel schema and unit tables, including empty slots
/// @param name identifier or type name, ignoring ASCII case
/// @param after previous match, or null to search all rows
/// @param names supplies the two resolved strings for a schema row
/// @return the first matching unit after the starting point, or null
template <class Created, class Unit, class Names>
[[nodiscard]] Unit*
find_script_unit(const Created& created, const char* name, const Unit* after, Names names) {
    for (int32_t i = 0; i < created.count; ++i) {
        Unit* unit = created.units[i];
        if (after != nullptr) {
            if (unit == after)
                after = nullptr;
            continue;
        }
        if (unit == nullptr)
            continue;
        const auto [ident, type] = names(created.schema[i]);
        if ((ident && formats::tdf::compare_nocase(ident, name) == 0) ||
            (type && formats::tdf::compare_nocase(type, name) == 0))
            return unit;
    }
    return nullptr;
}

/// Storage for one command, including its final zero.
inline constexpr size_t token_bytes = 256;

/// Skips ASCII whitespace before a command or a field.
/// @param at remaining text
/// @return the first non-space or the final zero
inline const char* skip_space(const char* at) noexcept {
    while (*at == ' ' || (*at >= '\t' && *at <= '\r'))
        ++at;
    return at;
}

/// Scans a decimal field, consuming an exponent sign even when no digits follow.
/// @param[in,out] remaining unconsumed part of the command
/// @param[out] value coordinate or duration on success
/// @return whether the field contained a digit
[[nodiscard]] bool scan_decimal(std::string_view& remaining, float& value) noexcept;

/// Scans a signed integer modulo two to the power 32.
/// @param[in,out] remaining unconsumed part of the command
/// @param[out] value count or mode on success
/// @return whether the field contained a digit
[[nodiscard]] bool scan_integer(std::string_view& remaining, int32_t& value) noexcept;

/// Scans a name made of letters, digits and dots, optionally including underscores.
/// @param[in,out] remaining unconsumed part of the command
/// @param allow_underscore whether an underscore belongs to the name
/// @return the name, empty when the field is absent
[[nodiscard]] std::string_view
scan_name(std::string_view& remaining, bool allow_underscore) noexcept;

/// Decimal fields in a terminated mission command.
struct DecimalNumbers {
    /// Reads a signed decimal with an optional fraction and exponent.
    /// @param at first non-space in a command token
    /// @param[out] value result rounded to single precision on success
    /// @return the next character, or the starting point on failure
    static const char* number(const char* at, float& value) noexcept;

    /// Reads a signed decimal integer, keeping its low 32 bits.
    /// @param at first non-space in a command token
    /// @param[out] value result on success
    /// @return the next character, or the starting point on failure
    static const char* integer(const char* at, int32_t& value) noexcept;
};

/// Reads consecutive fields. A missing field leaves it and later values unchanged.
template <class Numbers>
struct ArgumentReader {
    const char* at{};
    int32_t read{};
    bool stopped{};

    /// Reads one coordinate or duration.
    /// @param[out] value result on success
    /// @return this reader for the next field
    ArgumentReader& number(float& value) noexcept { return field(value, Numbers::number); }

    /// Reads one whole number.
    /// @param[out] value result on success
    /// @return this reader for the next field
    ArgumentReader& integer(int32_t& value) noexcept { return field(value, Numbers::integer); }

    /// Reads a unit name or identifier.
    /// @param[out] out terminated name on success
    /// @param underscores whether an underscore is part of a name
    /// @return this reader for the next field
    ArgumentReader& name(char (&out)[token_bytes], bool underscores = true) noexcept {
        return field(out, [underscores](const char* begin, char* dest) {
            std::string_view remaining{begin};
            const auto name = scan_name(remaining, underscores);
            if (!name.empty()) {
                const auto size = std::min(name.size(), token_bytes - 1);
                std::memcpy(dest, name.data(), size);
                dest[size] = '\0';
            }
            return remaining.data();
        });
    }

  private:

    /// Advances past a field or stops the scan at the first failure.
    /// @param[out] value destination for this field
    /// @param parse field reader
    /// @return this reader for the next field
    template <class Value, class Parse>
    ArgumentReader& field(Value& value, Parse parse) noexcept {
        if (!stopped) {
            const char* begin = skip_space(at);
            at = parse(begin, value);
            stopped = at == begin;
            if (!stopped)
                ++read;
        }
        return *this;
    }
};

/// Selection effect of one command in the line.
enum class ScriptEffect { none, ordered, explicit_selection };

/// How to handle a command too large for a terminated token.
enum class LongCommand { truncate, skip };

/// Runs the comma-separated commands and restores selection after the last order.
/// @param[in,out] unit unit receiving the commands
/// @param script terminated mission line
/// @param selectable bit cleared while the unit follows its orders
/// @param long_command whether to keep the prefix or skip an oversized command
/// @param command handles a letter and its arguments, returning its selection effect
/// @param make_selectable appends a selection order when the line needs one
template <class Numbers, class Unit, class Command, class Select>
void run_unit_script(
    Unit& unit,
    const char* script,
    uint32_t selectable,
    LongCommand long_command,
    Command command,
    Select make_selectable
) {
    ScriptEffect effect = ScriptEffect::none;
    while (*script != '\0') {
        script = skip_space(script);
        const size_t length = std::strcspn(script, ",");
        if (length != 0 && (length < token_bytes || long_command == LongCommand::truncate)) {
            char token[token_bytes];
            const size_t copied = std::min(length, token_bytes - 1);
            std::memcpy(token, script, copied);
            token[copied] = '\0';
            const auto next = command(unit, token[0], ArgumentReader<Numbers>{token + 1});
            if (next == ScriptEffect::explicit_selection || effect == ScriptEffect::none)
                effect = next;
        }
        script += length;
        if (*script == ',')
            ++script;
    }
    if (effect == ScriptEffect::none)
        return;
    unit.flags &= ~selectable;
    if (effect == ScriptEffect::ordered)
        make_selectable(unit);
}

} // namespace oa::sim::unit_tests_shared
