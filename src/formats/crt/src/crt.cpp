// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/crt.hpp"
#include "oa/base/bytes.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace oa::formats::crt {
namespace {

using base::bytes::load_le16;
using base::bytes::load_le32;

[[nodiscard]] bool fits(std::size_t at, std::size_t count, std::size_t size) noexcept {
    return at <= size && count <= size - at;
}

[[nodiscard]] bool multiply(std::size_t left, std::size_t right, std::size_t& result) noexcept {
    if (left != 0 && right > std::numeric_limits<std::size_t>::max() / left)
        return false;
    result = left * right;
    return true;
}

[[nodiscard]] ParseResult failure(ErrorCode code, std::size_t at, std::string message) {
    return {std::nullopt, Error{code, at, std::move(message)}};
}

[[nodiscard]] std::string
text_field(std::span<const uint8_t> bytes, std::size_t at, std::size_t n) {
    const auto end = std::find(
        bytes.begin() + static_cast<std::ptrdiff_t>(at),
        bytes.begin() + static_cast<std::ptrdiff_t>(at + n),
        uint8_t{0}
    );
    return std::string(bytes.begin() + static_cast<std::ptrdiff_t>(at), end);
}

class Cursor {
  public:

    std::span<const uint8_t> bytes;
    std::size_t at{};

    [[nodiscard]] bool take(std::size_t count, std::size_t& out) const noexcept {
        if (!fits(at, count, bytes.size()))
            return false;
        out = at;
        return true;
    }

    [[nodiscard]] std::optional<ParseResult>
    need(std::size_t count, std::size_t& out, const char* what) {
        if (!take(count, out))
            return failure(ErrorCode::truncated, at, what);
        at += count;
        return {};
    }
};

[[nodiscard]] std::optional<ParseResult> read_clause(Cursor& cursor, Clause& clause) {
    std::size_t at = 0;
    if (auto error = cursor.need(layout::clause_bytes, at, "truncated scenario clause"))
        return *error;
    clause.opcode = load_le32(cursor.bytes.data() + at);
    for (std::size_t slot = 0; slot < layout::argument_slots; ++slot) {
        const auto slot_at = at + sizeof(uint32_t) + slot * layout::argument_bytes;
        std::copy_n(
            cursor.bytes.begin() + static_cast<std::ptrdiff_t>(slot_at),
            static_cast<std::ptrdiff_t>(layout::argument_bytes),
            clause.arguments[slot].begin()
        );
    }
    return {};
}

[[nodiscard]] std::optional<ParseResult> read_clauses(
    Cursor& cursor, std::size_t count, std::vector<Clause>& out, std::size_t& left
) {
    if (count > left)
        return failure(ErrorCode::count_limit, cursor.at, "scenario clause count exceeds limit");
    std::size_t bytes = 0;
    if (!multiply(count, layout::clause_bytes, bytes) ||
        !fits(cursor.at, bytes, cursor.bytes.size()))
        return failure(ErrorCode::truncated, cursor.at, "scenario clauses exceed the file");
    left -= count;
    out.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        if (auto error = read_clause(cursor, out[index]); error)
            return error;
    }
    return {};
}

[[nodiscard]] std::optional<ParseResult> read_tail(Cursor& cursor, Scenario& scenario) {
    if (cursor.at == cursor.bytes.size())
        return {};
    std::size_t at = 0;
    if (auto error = cursor.need(sizeof(uint32_t), at, "truncated scenario player count"))
        return *error;
    const auto player_count = load_le32(cursor.bytes.data() + at);
    if (player_count > limit::players)
        return failure(ErrorCode::count_limit, at, "scenario player count exceeds limit");
    std::size_t player_bytes = 0;
    if (!multiply(player_count, sizeof(uint32_t), player_bytes) ||
        !fits(cursor.at, player_bytes, cursor.bytes.size())) {
        return failure(ErrorCode::truncated, cursor.at, "scenario players exceed the file");
    }
    scenario.players.resize(player_count);
    std::size_t rules_left = limit::rules;
    std::size_t clauses_left = limit::clauses;
    for (std::size_t player_index = 0; player_index < player_count; ++player_index) {
        if (auto error = cursor.need(sizeof(uint32_t), at, "truncated scenario rule count"))
            return *error;
        const auto rule_count = load_le32(cursor.bytes.data() + at);
        if (rule_count > rules_left)
            return failure(ErrorCode::count_limit, at, "scenario rule count exceeds limit");
        std::size_t rule_bytes = 0;
        if (!multiply(rule_count, sizeof(uint32_t) * 2, rule_bytes) ||
            !fits(cursor.at, rule_bytes, cursor.bytes.size())) {
            return failure(ErrorCode::truncated, cursor.at, "scenario rules exceed the file");
        }
        rules_left -= rule_count;
        auto& rules = scenario.players[player_index].rules;
        rules.resize(rule_count);
        for (std::size_t rule_index = 0; rule_index < rule_count; ++rule_index) {
            if (auto error = cursor.need(sizeof(uint32_t) * 2, at, "truncated scenario rule"))
                return *error;
            const auto conditions = static_cast<std::size_t>(load_le32(cursor.bytes.data() + at));
            const auto actions =
                static_cast<std::size_t>(load_le32(cursor.bytes.data() + at + sizeof(uint32_t)));
            if (auto error = read_clauses(
                    cursor, conditions, rules[rule_index].conditions, clauses_left
                );
                error)
                return error;
            if (auto error =
                    read_clauses(cursor, actions, rules[rule_index].actions, clauses_left);
                error)
                return error;
        }
    }
    if (auto error = cursor.need(sizeof(uint32_t), at, "truncated scenario trigger count"))
        return *error;
    const auto trigger_count = load_le32(cursor.bytes.data() + at);
    if (trigger_count > limit::triggers)
        return failure(ErrorCode::count_limit, at, "scenario trigger count exceeds limit");
    std::size_t trigger_bytes = 0;
    if (!multiply(trigger_count, layout::trigger_bytes, trigger_bytes) ||
        !fits(cursor.at, trigger_bytes, cursor.bytes.size())) {
        return failure(ErrorCode::truncated, cursor.at, "scenario triggers exceed the file");
    }
    scenario.triggers.resize(trigger_count);
    for (std::size_t index = 0; index < trigger_count; ++index) {
        if (auto error = cursor.need(layout::trigger_bytes, at, "truncated scenario trigger"))
            return *error;
        auto& trigger = scenario.triggers[index];
        trigger.name = text_field(cursor.bytes, at, layout::unit_name_bytes);
        const auto bounds = at + layout::unit_name_bytes;
        trigger.left = load_le32(cursor.bytes.data() + bounds);
        trigger.top = load_le32(cursor.bytes.data() + bounds + sizeof(uint32_t));
        trigger.right = load_le32(cursor.bytes.data() + bounds + 2 * sizeof(uint32_t));
        trigger.bottom = load_le32(cursor.bytes.data() + bounds + 3 * sizeof(uint32_t));
    }
    return {};
}

[[nodiscard]] std::optional<ParseResult> read_units(Cursor& cursor, Scenario& scenario) {
    std::size_t at = 0;
    if (auto error = cursor.need(sizeof(uint32_t), at, "truncated scenario unit count"))
        return *error;
    const auto unit_count = static_cast<int32_t>(load_le32(cursor.bytes.data() + at));
    // A negative count reads no units. The reader does not treat those bits as
    // a huge unsigned length.
    if (unit_count < 0)
        return {};
    if (static_cast<uint32_t>(unit_count) > limit::units)
        return failure(ErrorCode::count_limit, at, "scenario unit count exceeds limit");
    const auto unit_records = static_cast<std::size_t>(unit_count);
    std::size_t unit_bytes = 0;
    if (!multiply(unit_records, layout::unit_record_bytes, unit_bytes) ||
        !fits(cursor.at, unit_bytes, cursor.bytes.size())) {
        return failure(ErrorCode::truncated, cursor.at, "scenario units exceed the file");
    }
    scenario.units.resize(unit_records);
    for (std::size_t index = 0; index < unit_records; ++index) {
        if (auto error = cursor.need(layout::unit_record_bytes, at, "truncated scenario unit"))
            return *error;
        auto& unit = scenario.units[index];
        unit.type_name = text_field(cursor.bytes, at, layout::unit_name_bytes);
        unit.instance_name =
            text_field(cursor.bytes, at + layout::unit_name_bytes, layout::unit_name_bytes);
        unit.cell_x =
            static_cast<int16_t>(load_le16(cursor.bytes.data() + at + layout::unit_cell_x));
        unit.cell_z =
            static_cast<int16_t>(load_le16(cursor.bytes.data() + at + layout::unit_cell_z));
        for (std::size_t field = 0; field < layout::unit_fields; ++field) {
            unit.fields[field] = load_le32(
                cursor.bytes.data() + at + layout::unit_cell_x + field * sizeof(uint32_t)
            );
        }
    }
    return {};
}

} // namespace

ParseResult parse(std::span<const uint8_t> bytes) {
    if (bytes.size() > limit::input_bytes)
        return failure(ErrorCode::input_limit, 0, "scenario input exceeds 64 MiB limit");
    Cursor cursor{bytes, 0};
    std::size_t at = 0;
    if (auto error = cursor.need(sizeof(uint32_t), at, "truncated scenario signature"))
        return *error;
    if (load_le32(bytes.data() + at) != layout::signature)
        return failure(ErrorCode::bad_signature, at, "scenario signature is not 1.0");
    if (auto error = cursor.need(sizeof(uint32_t), at, "truncated scenario header"))
        return *error;
    Scenario scenario;
    scenario.leading_count = load_le32(bytes.data() + at);
    const auto name_count = static_cast<int32_t>(scenario.leading_count);
    // A count of zero or less reads no name records.
    if (name_count > 0) {
        if (static_cast<uint32_t>(name_count) > limit::names) {
            return failure(ErrorCode::count_limit, at, "scenario name count exceeds limit");
        }
        const auto name_records = static_cast<std::size_t>(name_count);
        std::size_t name_bytes = 0;
        if (!multiply(name_records, layout::name_record_bytes, name_bytes) ||
            !fits(cursor.at, name_bytes, bytes.size())) {
            return failure(ErrorCode::truncated, cursor.at, "scenario names exceed the file");
        }
        scenario.names.resize(name_records);
        for (std::size_t index = 0; index < scenario.names.size(); ++index) {
            if (auto error = cursor.need(layout::name_record_bytes, at, "truncated scenario name"))
                return *error;
            auto& name = scenario.names[index];
            name.name = text_field(bytes, at, layout::name_text_bytes);
            for (std::size_t word = 0; word < layout::name_words; ++word) {
                name.words[word] = load_le32(
                    bytes.data() + at + layout::name_text_bytes + word * sizeof(uint32_t)
                );
            }
        }
    }
    if (auto error = read_units(cursor, scenario))
        return *error;
    // Bytes after the units are rules and triggers when they fit. A tail that
    // does not fit is left unread: the reader stops after the unit list, so
    // leftover bytes never fail the parse.
    if (auto error = read_tail(cursor, scenario)) {
        scenario.players.clear();
        scenario.triggers.clear();
        (void)error;
    }
    return {std::move(scenario), std::nullopt};
}

} // namespace oa::formats::crt
