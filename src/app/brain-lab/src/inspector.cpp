// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab unit inspector's texts and rows (brain_lab/inspector.hpp).

#include "oa/app/brain_lab/inspector.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// One whole unit of a signed 16.16 value.
constexpr int64_t kFixedOne = 65536;
/// Angle words in a whole turn.
constexpr int64_t kWholeTurn = 65536;
/// Degrees in a whole turn.
constexpr int64_t kTurnDegrees = 360;
/// The state flags one row of the inspector holds.
constexpr std::size_t kFlagsARow = 3;
/// The standing move orders' words, as the brain API's unit:stance takes them.
constexpr std::array<std::string_view, 3> kMoveStances{"hold", "manoeuvre", "roam"};
/// The standing fire orders' words, as the brain API's unit:stance takes them.
constexpr std::array<std::string_view, 3> kFireStances{"hold", "return", "at_will"};
/// The axes' letters, in COB's order.
constexpr std::array<std::string_view, 3> kAxes{"x", "y", "z"};

/// Returns a text with a field such as `{tick}` replaced.
///
/// @param text the text
/// @param field the field, braces included
/// @param value what goes in its place
/// @return the text with the value in it
std::string with_field(std::string text, std::string_view field, std::string_view value) {
    const std::size_t at = text.find(field);
    if (at != std::string::npos)
        text.replace(at, field.size(), value);
    return text;
}

/// Returns an order line's words without the inspected unit's own number
/// and type: `stance #1 ARMCOM: move hold` becomes `stance: move hold`.
///
/// @param text the line's words
/// @param unit the unit
/// @return the words without it; the words as they are where they name it nowhere
std::string without_unit(std::string text, const BrainLabUnit& unit) {
    const std::string number = " #" + std::to_string(unit.id);
    for (const std::string& own : {unit.type.empty() ? number : number + " " + unit.type, number}) {
        const std::size_t at = text.find(own);
        const std::size_t end = at + own.size();
        // The number ends there: #12 is not the start of #120.
        if (at != std::string::npos && (end == text.size() || text[end] < '0' || text[end] > '9')) {
            text.erase(at, own.size());
            return text;
        }
    }
    return text;
}

/// Adds a part's heading, with its count.
///
/// @param[in,out] rows the rows
/// @param section the part
/// @param heading its words
/// @param count how many it holds
void add_heading(
    std::vector<BrainLabRow>& rows,
    BrainLabSection section,
    std::string_view heading,
    std::size_t count
) {
    BrainLabRow row;
    row.tone = BrainLabRowTone::heading;
    row.label = std::string(heading);
    row.section = section;
    row.count = std::to_string(count);
    rows.push_back(std::move(row));
}

/// Returns a point on the map as the inspector shows it.
///
/// @param x world x
/// @param z world z
/// @return such as `1024, 768`
std::string point_text(int32_t x, int32_t z) {
    return std::to_string(x) + ", " + std::to_string(z);
}

/// Returns one of a thread's states as the inspector shows it.
///
/// @param thread the thread
/// @param tick the tick the thread was read at
/// @param words the words
/// @return the state's words
std::string
thread_text(const BrainLabThread& thread, uint32_t tick, const BrainLabInspectorWords& words) {
    const std::string piece =
        thread.piece + " " +
        std::string(thread.axis < kAxes.size() ? kAxes[thread.axis] : std::string_view("?"));
    switch (thread.state) {
    case BrainLabThreadState::running:
        return words.running;
    case BrainLabThreadState::sleeping:
        // A sleep of n ticks left ends as the n-th tick from now steps it.
        return with_field(
            words.sleeping,
            "{tick}",
            std::to_string(static_cast<int64_t>(tick) + std::max(thread.sleep, int32_t{0}))
        );
    case BrainLabThreadState::turning:
        return with_field(words.turning, "{piece}", piece);
    case BrainLabThreadState::moving:
        return with_field(words.moving, "{piece}", piece);
    case BrainLabThreadState::calling:
        return words.calling;
    }
    return words.running;
}

/// Returns a piece's move and turn as the inspector shows them.
///
/// @param piece the piece
/// @param words the words
/// @return such as `0, 3.5, 0 · 0°, 90°, 0°`
std::string piece_text(const BrainLabPiece& piece, const BrainLabInspectorWords& words) {
    std::string text = brain_lab_fixed_text(piece.offset[0]) + ", " +
                       brain_lab_fixed_text(piece.offset[1]) + ", " +
                       brain_lab_fixed_text(piece.offset[2]) + " · ";
    for (std::size_t axis = 0; axis < piece.turn.size(); ++axis) {
        if (axis > 0)
            text += ", ";
        text += std::to_string(brain_lab_degrees(piece.turn[axis])) + "°";
    }
    if (piece.hidden)
        text += " · " + words.hidden;
    return text;
}

/// Adds a row.
///
/// @param[in,out] rows the rows
/// @param tone how it is drawn
/// @param label its left words
/// @param value its right words
void add_row(
    std::vector<BrainLabRow>& rows, BrainLabRowTone tone, std::string label, std::string value
) {
    // The part is the last heading's, or the unit's before any.
    const BrainLabSection section = rows.empty() ? BrainLabSection::unit : rows.back().section;
    BrainLabRow row;
    row.tone = tone;
    row.label = std::move(label);
    row.value = std::move(value);
    row.section = section;
    rows.push_back(std::move(row));
}

/// Adds the rows of one order queue under its heading.
///
/// @param[in,out] rows the rows
/// @param section the queue's part
/// @param heading the queue's heading
/// @param queue its orders, head first
/// @param more the queue is longer than the copy
/// @param words the words
void add_queue(
    std::vector<BrainLabRow>& rows,
    BrainLabSection section,
    std::string_view heading,
    const std::vector<BrainLabOrder>& queue,
    bool more,
    const BrainLabInspectorWords& words
) {
    add_heading(rows, section, heading, queue.size());
    if (queue.empty())
        add_row(rows, BrainLabRowTone::quiet, {}, words.none);
    for (std::size_t index = 0; index < queue.size(); ++index)
        add_row(
            rows,
            BrainLabRowTone::field,
            std::to_string(index + 1),
            brain_lab_order_text(queue[index])
        );
    if (more)
        add_row(rows, BrainLabRowTone::quiet, {}, words.more);
}

} // namespace

std::string_view brain_lab_section_word(BrainLabSection section) noexcept {
    switch (section) {
    case BrainLabSection::unit:
        return "unit";
    case BrainLabSection::orders:
        return "orders";
    case BrainLabSection::secondary:
        return "secondary";
    case BrainLabSection::path:
        return "path";
    case BrainLabSection::weapons:
        return "weapons";
    case BrainLabSection::given:
        return "given";
    case BrainLabSection::threads:
        return "threads";
    case BrainLabSection::pieces:
        return "pieces";
    }
    return "unit";
}

std::string brain_lab_stance_text(uint8_t move, uint8_t fire) {
    const std::string moving =
        move < kMoveStances.size() ? std::string(kMoveStances[move]) : std::to_string(move);
    const std::string firing =
        fire < kFireStances.size() ? std::string(kFireStances[fire]) : std::to_string(fire);
    return "move " + moving + " · fire " + firing;
}

std::string brain_lab_order_text(const BrainLabOrder& order) {
    std::string text = order.kind.empty() ? std::string("?") : order.kind;
    if (!order.build.empty()) {
        text += " " + order.build;
        // A factory's order counts the units still to build.
        if (order.remaining > 1)
            text += " (" + std::to_string(order.remaining) + ")";
    }
    if (order.target != 0)
        text += " #" + std::to_string(order.target);
    if (order.x != 0 || order.z != 0)
        text += " " + point_text(order.x, order.z);
    return text;
}

std::string brain_lab_fixed_text(int32_t value) {
    // Tenths, rounded half away from zero.
    const int64_t scaled = static_cast<int64_t>(value) * 10;
    const int64_t tenths =
        (scaled >= 0 ? scaled + kFixedOne / 2 : scaled - kFixedOne / 2) / kFixedOne;
    const int64_t magnitude = tenths < 0 ? -tenths : tenths;
    std::string text = tenths < 0 ? "-" : "";
    text += std::to_string(magnitude / 10);
    if (magnitude % 10 != 0)
        text += "." + std::to_string(magnitude % 10);
    return text;
}

int32_t brain_lab_degrees(uint16_t angle) noexcept {
    return static_cast<int32_t>(
        (static_cast<int64_t>(angle) * kTurnDegrees + kWholeTurn / 2) / kWholeTurn % kTurnDegrees
    );
}

std::vector<BrainLabRow> brain_lab_inspector_rows(
    const BrainLabUnit& unit,
    std::string_view owner,
    const std::deque<BrainLabLine>& given,
    const BrainLabInspectorWords& words
) {
    std::vector<BrainLabRow> rows;
    if (unit.gone)
        add_row(
            rows,
            BrainLabRowTone::gone,
            with_field(words.gone, "{tick}", std::to_string(unit.gone_tick)),
            {}
        );
    add_row(rows, BrainLabRowTone::field, words.owner, std::string(owner));
    add_row(
        rows,
        BrainLabRowTone::field,
        words.health,
        std::to_string(unit.health) + "/" + std::to_string(unit.max_health)
    );
    if (unit.built < 100)
        add_row(rows, BrainLabRowTone::field, words.built, std::to_string(unit.built) + "%");
    add_row(
        rows,
        BrainLabRowTone::field,
        words.position,
        std::to_string(unit.position[0]) + ", " + std::to_string(unit.position[1]) + ", " +
            std::to_string(unit.position[2]) + " · " +
            std::to_string(brain_lab_degrees(unit.heading)) + "°"
    );
    add_row(
        rows,
        BrainLabRowTone::field,
        words.stance,
        brain_lab_stance_text(unit.move_stance, unit.fire_stance)
    );
    for (const BrainLabFact& fact : unit.facts)
        add_row(rows, BrainLabRowTone::field, fact.label, fact.value);
    // The flags, a few words a row.
    if (unit.flags.empty())
        add_row(rows, BrainLabRowTone::quiet, words.flags, words.none);
    for (std::size_t first = 0; first < unit.flags.size(); first += kFlagsARow) {
        std::string value;
        for (std::size_t index = first; index < std::min(first + kFlagsARow, unit.flags.size());
             ++index) {
            if (!value.empty())
                value += ", ";
            value += unit.flags[index];
        }
        add_row(
            rows, BrainLabRowTone::field, first == 0 ? words.flags : std::string(), std::move(value)
        );
    }

    add_queue(
        rows,
        BrainLabSection::orders,
        words.orders,
        unit.orders.primary,
        unit.orders.primary_truncated,
        words
    );
    if (!unit.orders.secondary.empty())
        add_queue(
            rows,
            BrainLabSection::secondary,
            words.secondary,
            unit.orders.secondary,
            unit.orders.secondary_truncated,
            words
        );

    add_heading(rows, BrainLabSection::path, words.path, unit.path.size());
    if (unit.searching)
        add_row(rows, BrainLabRowTone::quiet, {}, words.searching);
    else if (unit.path.empty())
        add_row(rows, BrainLabRowTone::quiet, {}, words.none);
    for (std::size_t index = 0; index < unit.path.size(); ++index)
        add_row(
            rows,
            BrainLabRowTone::field,
            std::to_string(index + 1),
            point_text(unit.path[index][0], unit.path[index][1])
        );

    const auto weapons = static_cast<std::size_t>(
        std::count_if(unit.weapons.begin(), unit.weapons.end(), [](const BrainLabWeapon& weapon) {
            return !weapon.name.empty();
        })
    );
    add_heading(rows, BrainLabSection::weapons, words.weapons, weapons);
    bool armed = false;
    for (const BrainLabWeapon& weapon : unit.weapons) {
        if (weapon.name.empty())
            continue;
        armed = true;
        add_row(rows, BrainLabRowTone::field, weapon.name, {});
        add_row(
            rows,
            BrainLabRowTone::field,
            words.reload,
            std::to_string(weapon.reload) + "/" + std::to_string(weapon.reload_time)
        );
        if (weapon.target_unit != 0)
            add_row(
                rows, BrainLabRowTone::field, words.target, "#" + std::to_string(weapon.target_unit)
            );
        else if (weapon.ground)
            add_row(
                rows,
                BrainLabRowTone::field,
                words.target,
                point_text(weapon.ground_x, weapon.ground_z)
            );
        else
            add_row(rows, BrainLabRowTone::quiet, words.target, words.none);
        if (weapon.stockpile > 0)
            add_row(
                rows, BrainLabRowTone::field, words.stockpile, std::to_string(weapon.stockpile)
            );
    }
    if (!armed)
        add_row(rows, BrainLabRowTone::quiet, {}, words.none);

    // The orders its seat gave it, newest first, without the unit's own
    // number and type, which its title shows.
    add_heading(rows, BrainLabSection::given, words.brain_orders, given.size());
    if (given.empty())
        add_row(rows, BrainLabRowTone::quiet, {}, words.none);
    for (auto line = given.rbegin(); line != given.rend(); ++line)
        add_row(
            rows,
            line->kind == BrainLabLineKind::refused ? BrainLabRowTone::refused
                                                    : BrainLabRowTone::field,
            std::to_string(line->tick),
            without_unit(brain_lab_shown_text(*line), unit)
        );

    add_heading(rows, BrainLabSection::threads, words.threads, unit.threads.size());
    if (!unit.scripted)
        add_row(rows, BrainLabRowTone::quiet, {}, words.no_script);
    else if (unit.threads.empty())
        add_row(rows, BrainLabRowTone::quiet, {}, words.none);
    for (const BrainLabThread& thread : unit.threads)
        add_row(rows, BrainLabRowTone::field, thread.script, thread_text(thread, unit.tick, words));

    add_heading(rows, BrainLabSection::pieces, words.pieces, unit.pieces.size());
    if (unit.pieces.empty())
        add_row(rows, BrainLabRowTone::quiet, {}, words.none);
    for (const BrainLabPiece& piece : unit.pieces)
        add_row(rows, BrainLabRowTone::field, piece.name, piece_text(piece, words));
    return rows;
}

} // namespace oa::app
