// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A windowed Brain Lab match's streams: each seat's console lines, samples,
// timeline and marks (brain_lab_streams.hpp).

#include "oa/app/brain_lab_streams.hpp"

#include "oa/app/brain_lab_inspector.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// The brain log's first line, without its newline.
constexpr std::string_view kLogBanner = "brain log 1";

/// The first words of the lines that are orders.
constexpr std::array<std::string_view, 10> kOrderWords{
    "order", "move", "patrol", "attack", "build", "queue", "on", "attack_point", "stance", "assign"
};

/// The first words of the lines that are random draws.
constexpr std::array<std::string_view, 3> kDrawWords{"draw", "own-draw", "resync"};

/// The hooks a brain's opening calls: its fit to the match and its start.
constexpr std::array<std::string_view, 2> kOpeningHooks{"fits", "start"};

/// The bits of a 16.16 value below its whole units.
constexpr int kFixedShift = 16;

/// The `order` lines whose numbers are a unit, a count and a type or a
/// state rather than a unit, a target and a queue flag.
constexpr std::array<std::string_view, 2> kCountedOrders{"requeue", "state"};

/// Returns a line's first word.
///
/// @param line the line
/// @return the text before its first space, or the whole line
std::string_view first_word(std::string_view line) noexcept {
    const std::size_t space = line.find(' ');
    return space == std::string_view::npos ? line : line.substr(0, space);
}

/// Reads a whole number of decimal digits.
///
/// @param text the digits
/// @param most the largest value allowed
/// @param[out] value the number
/// @return false when the text is empty, holds anything but digits or passes `most`
bool read_whole(std::string_view text, uint64_t most, uint64_t& value) noexcept {
    if (text.empty())
        return false;
    uint64_t number = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '9')
            return false;
        number = number * 10 + static_cast<uint64_t>(digit - '0');
        if (number > most)
            return false;
    }
    value = number;
    return true;
}

/// Reads a whole number that may start with a minus sign.
///
/// @param text the digits
/// @param[out] value the number
/// @return false when the text is not a number from -2147483648 to 2147483647
bool read_signed(std::string_view text, int32_t& value) noexcept {
    const bool negative = !text.empty() && text.front() == '-';
    uint64_t number = 0;
    if (!read_whole(negative ? text.substr(1) : text, uint64_t{2147483648}, number))
        return false;
    if (!negative && number > uint64_t{2147483647})
        return false;
    value = negative ? static_cast<int32_t>(-static_cast<int64_t>(number))
                     : static_cast<int32_t>(number);
    return true;
}

/// Takes a line's first word off it.
///
/// @param[in,out] rest the line; what follows the word and its space is left
/// @return the word
std::string_view take_word(std::string_view& rest) noexcept {
    const std::string_view word = first_word(rest);
    rest = word.size() < rest.size() ? rest.substr(word.size() + 1) : std::string_view();
    return word;
}

/// Reads a debug line's colour: `seat`, or `#rrggbb`.
///
/// @param word the word
/// @param[out] shape takes the colour
/// @return false for any other word
bool read_colour(std::string_view word, BrainLabShape& shape) noexcept {
    if (word == "seat") {
        shape.seat_colour = true;
        shape.colour = 0;
        return true;
    }
    if (word.size() != 7 || word.front() != '#')
        return false;
    uint32_t colour = 0;
    for (const char digit : word.substr(1)) {
        uint32_t value = 0;
        if (digit >= '0' && digit <= '9')
            value = static_cast<uint32_t>(digit - '0');
        else if (digit >= 'a' && digit <= 'f')
            value = static_cast<uint32_t>(digit - 'a' + 10);
        else
            return false;
        colour = colour * 16 + value;
    }
    shape.seat_colour = false;
    shape.colour = colour;
    return true;
}

/// Returns a line cut to the longest line kept, on a character's first byte.
///
/// @param text the line
/// @return the line, or its first BrainLabStreams::line_bytes bytes or fewer
std::string_view cut_line(std::string_view text) noexcept {
    if (text.size() <= BrainLabStreams::line_bytes)
        return text;
    std::size_t end = BrainLabStreams::line_bytes;
    // A UTF-8 continuation byte is 10xxxxxx: step back to the character's start.
    while (end > 0 && (static_cast<uint8_t>(text[end]) & 0xc0U) == 0x80U)
        --end;
    return text.substr(0, end);
}

/// Reads the whole numbers of a line's words, each of which may start with
/// a minus sign.
///
/// @param rest the words, separated by single spaces
/// @param[out] numbers the numbers, in order
/// @return false when a word is not a number from -2147483648 to 2147483647
bool read_numbers(std::string_view rest, std::vector<int32_t>& numbers) {
    numbers.clear();
    while (!rest.empty()) {
        int32_t number = 0;
        if (!read_signed(take_word(rest), number))
            return false;
        numbers.push_back(number);
    }
    return true;
}

/// Returns a unit as an order line's words name it: `#<slot>` and its
/// type's unit name, when the names give one.
///
/// @param slot the unit's slot
/// @param names how units are named
/// @return such as `#12 ARMPW`, or `#12`
std::string unit_words(int32_t slot, const BrainLabNames& names) {
    std::string words = "#" + std::to_string(slot);
    if (names.unit_type != nullptr && slot > 0 && slot <= UINT16_MAX) {
        const std::string type = names.unit_type(names.context, static_cast<uint16_t>(slot));
        if (!type.empty())
            words += " " + type;
    }
    return words;
}

/// Returns a type as an order line's words name it: its unit name, or its
/// number when the names give none.
///
/// @param type the type's index
/// @param names how types are named
/// @return such as `ARMSOLAR`, or `68`
std::string type_words(int32_t type, const BrainLabNames& names) {
    if (names.type_name != nullptr && type > 0 && type <= UINT16_MAX) {
        std::string name = names.type_name(names.context, static_cast<uint16_t>(type));
        if (!name.empty())
            return name;
    }
    return std::to_string(type);
}

/// Returns a place as an order line's words give it: x and z in whole map
/// units.
///
/// @param x across the map, 16.16
/// @param z down the map, 16.16
/// @return such as `2080, 2144`
std::string place_words(int32_t x, int32_t z) {
    // An arithmetic shift rounds toward minus infinity, as the map's cells do.
    return std::to_string(static_cast<int64_t>(x) >> kFixedShift) + ", " +
           std::to_string(static_cast<int64_t>(z) >> kFixedShift);
}

/// Returns ` queued` for a queued order, nothing otherwise: the order's
/// own argument, as a brain writes it.
///
/// @param flag the line's queue flag
/// @return the words
std::string_view queue_words(int32_t flag) {
    return flag != 0 ? std::string_view(" queued") : std::string_view();
}

/// Returns an on and off value as a brain writes it: `true` or `false`.
///
/// @param value the line's value
/// @return the words
std::string_view truth_words(int32_t value) {
    return value != 0 ? std::string_view(": true") : std::string_view(": false");
}

/// Tells whether a `call` line can fold into the one before it: the hook's
/// name, and nothing after it but the tick it was called on.
///
/// @param text the line
/// @param tick the tick it was written on
/// @param[out] hook the hook's name
/// @return true for such a line
bool folding_call(std::string_view text, uint32_t tick, std::string_view& hook) {
    std::string_view rest = text;
    if (take_word(rest) != "call")
        return false;
    hook = take_word(rest);
    if (hook.empty())
        return false;
    return rest.empty() || rest == std::to_string(tick);
}
} // namespace

bool brain_lab_log_heading(std::string_view line, uint32_t& tick, uint8_t& seat) noexcept {
    constexpr std::string_view tick_word = "tick ";
    constexpr std::string_view seat_word = " seat ";
    if (!line.starts_with(tick_word))
        return false;
    std::string_view rest = line.substr(tick_word.size());
    const std::size_t seat_at = rest.find(seat_word);
    if (seat_at == std::string_view::npos)
        return false;
    uint64_t tick_number = 0;
    if (!read_whole(rest.substr(0, seat_at), UINT32_MAX, tick_number))
        return false;
    rest = rest.substr(seat_at + seat_word.size());
    const std::size_t space = rest.find(' ');
    if (space == std::string_view::npos)
        return false;
    uint64_t seat_number = 0;
    if (!read_whole(rest.substr(0, space), UINT8_MAX, seat_number))
        return false;
    const std::string_view who = rest.substr(space + 1);
    if (who != "builtin" && who != "brain")
        return false;
    tick = static_cast<uint32_t>(tick_number);
    seat = static_cast<uint8_t>(seat_number);
    return true;
}

bool brain_lab_debug_shape(std::string_view line, BrainLabShape& shape) {
    std::string_view rest = line;
    if (take_word(rest) != "debug")
        return false;
    const std::string_view kind = take_word(rest);
    BrainLabShape read;
    if (!read_colour(take_word(rest), read))
        return false;
    if (kind == "line") {
        read.kind = BrainLabShapeKind::line;
        if (!read_signed(take_word(rest), read.x) || !read_signed(take_word(rest), read.z) ||
            !read_signed(take_word(rest), read.to_x) || !read_signed(take_word(rest), read.to_z) ||
            !rest.empty())
            return false;
    } else if (kind == "circle") {
        read.kind = BrainLabShapeKind::circle;
        if (!read_signed(take_word(rest), read.x) || !read_signed(take_word(rest), read.z) ||
            !read_signed(take_word(rest), read.radius) || read.radius < 1 || !rest.empty())
            return false;
    } else if (kind == "text") {
        read.kind = BrainLabShapeKind::text;
        if (!read_signed(take_word(rest), read.x) || !read_signed(take_word(rest), read.z) ||
            rest.empty())
            return false;
        read.text = std::string(rest);
    } else if (kind == "mark") {
        read.kind = BrainLabShapeKind::mark;
        uint64_t slot = 0;
        uint64_t generation = 0;
        if (!read_whole(take_word(rest), UINT16_MAX, slot) ||
            !read_whole(take_word(rest), UINT32_MAX, generation))
            return false;
        read.unit = static_cast<uint16_t>(slot);
        read.generation = static_cast<uint32_t>(generation);
        read.text = std::string(rest);
    } else {
        return false;
    }
    shape = std::move(read);
    return true;
}

bool brain_lab_debug_dropped(std::string_view line, uint32_t& dropped) noexcept {
    std::string_view rest = line;
    if (take_word(rest) != "debug" || take_word(rest) != "dropped")
        return false;
    uint64_t count = 0;
    if (!read_whole(rest, UINT32_MAX, count))
        return false;
    dropped = static_cast<uint32_t>(count);
    return true;
}

bool brain_lab_debug_pause(std::string_view line, BrainLabPause& pause) {
    std::string_view rest = line;
    if (take_word(rest) != "debug" || take_word(rest) != "pause" || rest.empty())
        return false;
    // The place is the file, a colon and the line: the first colon whose
    // digits end the line or meet a space, so a message may hold colons.
    for (std::size_t colon = rest.find(':'); colon != std::string_view::npos;
         colon = rest.find(':', colon + 1)) {
        std::size_t end = colon + 1;
        while (end < rest.size() && rest[end] >= '0' && rest[end] <= '9')
            ++end;
        if (end == colon + 1 || colon == 0 || (end < rest.size() && rest[end] != ' '))
            continue;
        uint64_t number = 0;
        if (!read_whole(rest.substr(colon + 1, end - colon - 1), INT32_MAX, number))
            return false;
        BrainLabPause read;
        read.path = std::string(rest.substr(0, colon));
        read.line = static_cast<int32_t>(number);
        if (end < rest.size())
            read.message = std::string(cut_line(rest.substr(end + 1)));
        pause = std::move(read);
        return true;
    }
    return false;
}

bool brain_lab_debug_pauses_dropped(std::string_view line, uint32_t& dropped) noexcept {
    std::string_view rest = line;
    if (take_word(rest) != "debug" || take_word(rest) != "pauses" || take_word(rest) != "dropped")
        return false;
    uint64_t count = 0;
    if (!read_whole(rest, UINT32_MAX, count))
        return false;
    dropped = static_cast<uint32_t>(count);
    return true;
}

bool brain_lab_order_unit(std::string_view line, uint16_t& unit) noexcept {
    const std::string_view word = first_word(line);
    // `order <name> <unit> …` and `refused <name> <unit>` name the unit
    // third; the other order lines second.
    std::size_t words_before = 1;
    if (word == "order" || word == "refused")
        words_before = 2;
    else if (std::find(kOrderWords.begin(), kOrderWords.end(), word) == kOrderWords.end())
        return false;
    std::string_view rest = line;
    for (std::size_t skipped = 0; skipped < words_before; ++skipped) {
        const std::size_t space = rest.find(' ');
        if (space == std::string_view::npos)
            return false;
        rest = rest.substr(space + 1);
    }
    uint64_t slot = 0;
    if (!read_whole(first_word(rest), UINT16_MAX, slot))
        return false;
    unit = static_cast<uint16_t>(slot);
    return true;
}

bool brain_lab_log_kind(std::string_view line, BrainLabLineKind& kind) noexcept {
    if (line.empty() || line == kLogBanner)
        return false;
    uint32_t tick = 0;
    uint8_t seat = 0;
    if (brain_lab_log_heading(line, tick, seat))
        return false;
    const std::string_view word = first_word(line);
    if (word == "call") {
        kind = BrainLabLineKind::call;
        return true;
    }
    if (word == "refused") {
        kind = BrainLabLineKind::refused;
        return true;
    }
    if (word == "section") {
        kind = BrainLabLineKind::section;
        return true;
    }
    if (word == "debug") {
        kind = BrainLabLineKind::debug;
        return true;
    }
    if (std::find(kOrderWords.begin(), kOrderWords.end(), word) != kOrderWords.end()) {
        kind = BrainLabLineKind::order;
        return true;
    }
    if (std::find(kDrawWords.begin(), kDrawWords.end(), word) != kDrawWords.end()) {
        kind = BrainLabLineKind::draw;
        return true;
    }
    // A line of a newer log that this table does not know is still shown.
    kind = BrainLabLineKind::call;
    return true;
}

void BrainLabStreams::reset(std::size_t seats) {
    seats_ = std::min(seats, brain_lab_stream_seats);
    for (Seat& seat : seat_)
        seat = Seat{};
    marks_.clear();
    unit_orders_.clear();
    turn_ = Turn{};
    next_number_ = 1;
    ticks_a_point_ = 1;
    first_tick_ = 0;
    last_tick_ = 0;
    sampled_ = false;
    pauses_.clear();
    pauses_dropped_ = 0;
    ++revision_;
}

void BrainLabStreams::keep(
    uint8_t seat, uint32_t tick, BrainLabLineKind kind, std::string_view text, bool traceback
) {
    Lines& lines = seat_[seat].lines[static_cast<std::size_t>(kind)];
    // A hook called again, tick after tick, folds into its last line, which
    // moves to the newest place: the console is not filled by one hook.
    std::string_view hook;
    std::string_view last_hook;
    if (kind == BrainLabLineKind::call && !lines.empty() && folding_call(text, tick, hook) &&
        folding_call(lines.back().text, lines.back().tick, last_hook) && hook == last_hook &&
        tick >= lines.back().tick && tick <= lines.back().tick + 1) {
        BrainLabLine folded = std::move(lines.back());
        lines.pop_back();
        if (folded.repeats == 0)
            folded.first_tick = folded.tick;
        ++folded.repeats;
        folded.number = next_number_++;
        folded.tick = tick;
        folded.text = std::string(cut_line(text));
        lines.push_back(std::move(folded));
        ++revision_;
        return;
    }
    if (lines.size() >= lines_per_kind)
        lines.pop_front();
    BrainLabLine line;
    line.number = next_number_++;
    line.tick = tick;
    line.seat = seat;
    line.kind = kind;
    line.traceback = traceback;
    line.text = std::string(cut_line(text));
    // A tab is drawn as a space.
    std::replace(line.text.begin(), line.text.end(), '\t', ' ');
    lines.push_back(std::move(line));
    ++revision_;
}

void BrainLabStreams::mark(BrainLabMark mark) {
    if (marks_.size() >= marks_kept)
        marks_.pop_front();
    marks_.push_back(std::move(mark));
    ++revision_;
}

void BrainLabStreams::end_turn() {
    if (!turn_.open)
        return;
    turn_.open = false;
    Seat& seat = seat_[turn_.seat];
    std::vector<std::string>& sections = turn_.sections;
    std::sort(sections.begin(), sections.end());
    sections.erase(std::unique(sections.begin(), sections.end()), sections.end());
    std::size_t marked = 0;
    for (const std::string& name : sections) {
        if (marked >= section_marks_a_turn)
            break;
        if (std::binary_search(seat.sections.begin(), seat.sections.end(), name))
            continue;
        BrainLabMark entered;
        entered.tick = turn_.tick;
        entered.seat = turn_.seat;
        entered.kind = BrainLabMarkKind::section;
        entered.label = name;
        mark(std::move(entered));
        ++marked;
    }
    seat.sections = std::move(sections);
    turn_.sections = {};
    // A brain's turn draws anew, even when it drew nothing; the built-in
    // player's, after a stop, leaves the stopped brain's last drawing.
    if (turn_.brain) {
        seat.drawing.shapes = std::move(turn_.shapes);
        seat.drawing.tick = turn_.tick;
        seat.drawing.dropped = turn_.dropped;
        seat.drawing.drawn = true;
        ++revision_;
    }
    turn_.shapes = {};
    turn_.dropped = 0;
}

void BrainLabStreams::take_log(std::string_view text) {
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const std::string_view line = end == std::string_view::npos ? text : text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        uint32_t tick = 0;
        uint8_t seat = 0;
        if (brain_lab_log_heading(line, tick, seat)) {
            end_turn();
            if (seat >= seats_)
                continue;
            turn_.open = true;
            turn_.seat = seat;
            turn_.tick = tick;
            turn_.brain = line.ends_with(" brain");
            continue;
        }
        BrainLabLineKind kind{};
        if (!turn_.open || !brain_lab_log_kind(line, kind))
            continue;
        Seat& owner = seat_[turn_.seat];
        if (kind == BrainLabLineKind::call) {
            std::string_view rest = line;
            std::ignore = take_word(rest);
            const std::string_view hook = take_word(rest);
            if (std::find(kOpeningHooks.begin(), kOpeningHooks.end(), hook) != kOpeningHooks.end())
                owner.opening = true;
        } else if (kind == BrainLabLineKind::order) {
            ++owner.orders;
        } else if (kind == BrainLabLineKind::refused) {
            if (owner.refused++ == 0) {
                const std::string_view rest = line.substr(first_word(line).size());
                owner.refused_name = std::string(first_word(rest.empty() ? rest : rest.substr(1)));
            }
        } else if (kind == BrainLabLineKind::section) {
            const std::string_view rest = line.substr(first_word(line).size());
            turn_.sections.emplace_back(cut_line(rest.empty() ? rest : rest.substr(1)));
        } else if (kind == BrainLabLineKind::debug) {
            BrainLabShape shape;
            BrainLabPause pause;
            uint32_t dropped = 0;
            if (brain_lab_debug_shape(line, shape)) {
                if (turn_.shapes.size() < shapes_a_turn)
                    turn_.shapes.push_back(std::move(shape));
                else
                    ++turn_.dropped;
            } else if (brain_lab_debug_dropped(line, dropped)) {
                turn_.dropped += dropped;
            } else if (brain_lab_debug_pause(line, pause)) {
                // A pause waits until the app takes it, at the tick's end.
                pause.seat = turn_.seat;
                pause.tick = turn_.tick;
                if (pauses_.size() < pauses_kept)
                    pauses_.push_back(std::move(pause));
                else
                    ++pauses_dropped_;
            } else if (brain_lab_debug_pauses_dropped(line, dropped)) {
                pauses_dropped_ += dropped;
            }
        }
        keep(turn_.seat, turn_.tick, kind, line, false);
        // The log's order lines, and its `refused <order> <unit>`, read as
        // words; the refusals take_refusals gives are the brain API's own.
        if (kind == BrainLabLineKind::order || kind == BrainLabLineKind::refused) {
            BrainLabLine& kept = owner.lines[static_cast<std::size_t>(kind)].back();
            kept.words = brain_lab_order_words(kept.text, names_);
        }
        uint16_t unit = 0;
        if ((kind == BrainLabLineKind::order || kind == BrainLabLineKind::refused) &&
            brain_lab_order_unit(line, unit)) {
            Lines& given = unit_orders_[unit];
            if (given.size() >= unit_orders_kept)
                given.pop_front();
            given.push_back(owner.lines[static_cast<std::size_t>(kind)].back());
        }
    }
    // A turn is handed over whole, so the text's end ends it.
    end_turn();
}

void BrainLabStreams::take_print(uint8_t seat, uint32_t tick, std::string_view line) {
    if (seat >= seats_)
        return;
    keep(seat, tick, BrainLabLineKind::print, line, false);
}

void BrainLabStreams::take_refusals(
    uint8_t seat, uint32_t tick, uint32_t count, std::string_view reasons
) {
    if (seat >= seats_ || count == 0)
        return;
    Seat& owner = seat_[seat];
    if (owner.refused == 0)
        owner.refused_name = std::string(first_word(reasons));
    owner.refused += count;
    keep(seat, tick, BrainLabLineKind::refused, "refused " + std::string(reasons), false);
}

void BrainLabStreams::keep_stop_lines(
    uint8_t seat, uint32_t tick, std::string_view error, std::string_view traceback
) {
    keep(seat, tick, BrainLabLineKind::stop, error, false);
    while (!traceback.empty()) {
        const std::size_t end = traceback.find('\n');
        const std::string_view piece =
            end == std::string_view::npos ? traceback : traceback.substr(0, end);
        traceback = end == std::string_view::npos ? std::string_view() : traceback.substr(end + 1);
        // A traceback line's own indent is dropped: the console indents it.
        const std::size_t text_start = piece.find_first_not_of(" \t");
        if (text_start != std::string_view::npos)
            keep(seat, tick, BrainLabLineKind::stop, piece.substr(text_start), true);
    }
}

void BrainLabStreams::take_stop(
    uint8_t seat, uint32_t tick, std::string_view error, std::string_view traceback, bool lines
) {
    if (seat >= seats_)
        return;
    if (lines)
        keep_stop_lines(seat, tick, error, traceback);
    BrainLabSeatTotals& totals = seat_[seat].totals;
    totals.stopped = true;
    totals.suspended = false;
    totals.stop_tick = tick;
    BrainLabMark stop;
    stop.tick = tick;
    stop.seat = seat;
    stop.kind = BrainLabMarkKind::stop;
    stop.label = std::string(cut_line(error));
    mark(std::move(stop));
}

void BrainLabStreams::take_suspend(
    uint8_t seat, uint32_t tick, std::string_view error, std::string_view traceback
) {
    if (seat >= seats_)
        return;
    keep_stop_lines(seat, tick, error, traceback);
    seat_[seat].totals.suspended = true;
    BrainLabMark suspend;
    suspend.tick = tick;
    suspend.seat = seat;
    suspend.kind = BrainLabMarkKind::suspend;
    suspend.label = std::string(cut_line(error));
    mark(std::move(suspend));
}

void BrainLabStreams::take_continue(uint8_t seat, uint32_t tick, std::string_view line) {
    if (seat >= seats_)
        return;
    keep(seat, tick, BrainLabLineKind::section, line, false);
    seat_[seat].totals.suspended = false;
}

void BrainLabStreams::take_reload(uint8_t seat, uint32_t tick, std::string_view line, bool seated) {
    if (seat >= seats_)
        return;
    keep(seat, tick, BrainLabLineKind::section, line, false);
    // New code seated ends a stop, and a suspend the old code waited in.
    if (seated) {
        seat_[seat].totals.stopped = false;
        seat_[seat].totals.suspended = false;
    }
    BrainLabMark reload;
    reload.tick = tick;
    reload.seat = seat;
    reload.kind = BrainLabMarkKind::reload;
    reload.label = std::string(cut_line(line));
    mark(std::move(reload));
}

void BrainLabStreams::fold_timelines() {
    for (Seat& seat : seat_) {
        std::vector<BrainLabPoint>& points = seat.timeline;
        std::size_t kept = 0;
        for (std::size_t index = 0; index < points.size(); index += 2) {
            BrainLabPoint folded = points[index];
            if (index + 1 < points.size()) {
                const BrainLabPoint& later = points[index + 1];
                folded.last_tick = later.last_tick;
                folded.metal = later.metal;
                folded.energy = later.energy;
                folded.units = later.units;
                folded.instructions = std::max(folded.instructions, later.instructions);
                folded.opening = folded.opening || later.opening;
            }
            points[kept++] = folded;
        }
        points.resize(kept);
        // The last point is whole once it holds the new ticks a point.
        seat.folded = 0;
    }
    ticks_a_point_ *= 2;
}

void BrainLabStreams::take_sample(uint8_t seat, BrainLabSample sample) {
    if (seat >= seats_)
        return;
    Seat& held = seat_[seat];
    sample.orders = held.orders;
    sample.refused = held.refused;
    if (held.refused > 0) {
        BrainLabMark refusal;
        refusal.tick = sample.tick;
        refusal.seat = seat;
        refusal.kind = BrainLabMarkKind::refusal;
        refusal.label = std::move(held.refused_name);
        refusal.count = held.refused;
        mark(std::move(refusal));
    }
    held.orders = 0;
    held.refused = 0;
    held.refused_name.clear();
    BrainLabSeatTotals& totals = held.totals;
    totals.latest = sample;
    totals.sampled = true;
    totals.orders += sample.orders;
    totals.refused += sample.refused;
    // The last window of ticks' instructions, an opening's left out: it is
    // paid for once and would hide what each tick after it costs.
    const bool opening = held.opening;
    held.opening = false;
    held.recent[held.recent_next] = opening ? 0 : sample.instructions;
    held.recent_next = (held.recent_next + 1) % instruction_window;
    totals.recent_instructions = *std::max_element(held.recent.begin(), held.recent.end());

    std::vector<BrainLabPoint>& points = held.timeline;
    if (held.folded > 0 && held.folded < ticks_a_point_ && !points.empty()) {
        BrainLabPoint& last = points.back();
        last.last_tick = sample.tick;
        last.metal = sample.metal;
        last.energy = sample.energy;
        last.units = sample.units;
        last.instructions = std::max(last.instructions, sample.instructions);
        last.opening = last.opening || opening;
        ++held.folded;
    } else {
        if (points.size() >= timeline_points)
            fold_timelines();
        BrainLabPoint point;
        point.first_tick = sample.tick;
        point.last_tick = sample.tick;
        point.metal = sample.metal;
        point.energy = sample.energy;
        point.units = sample.units;
        point.instructions = sample.instructions;
        point.opening = opening;
        points.push_back(point);
        held.folded = 1;
    }
    if (!sampled_) {
        first_tick_ = sample.tick;
        sampled_ = true;
    }
    last_tick_ = std::max(last_tick_, sample.tick);
    ++revision_;
}

BrainLabSeatTotals BrainLabStreams::totals(uint8_t seat) const noexcept {
    if (seat >= seats_)
        return {};
    return seat_[seat].totals;
}

std::size_t BrainLabStreams::count(BrainLabSeats seats, BrainLabKinds kinds) const noexcept {
    std::size_t total = 0;
    for (std::size_t seat = 0; seat < seats_; ++seat) {
        if ((seats & (1U << seat)) == 0)
            continue;
        for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
            if ((kinds & (1U << kind)) != 0)
                total += seat_[seat].lines[kind].size();
    }
    return total;
}

std::size_t BrainLabStreams::newer_than(
    BrainLabSeats seats, BrainLabKinds kinds, uint64_t number
) const noexcept {
    std::size_t total = 0;
    for (std::size_t seat = 0; seat < seats_; ++seat) {
        if ((seats & (1U << seat)) == 0)
            continue;
        for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind) {
            if ((kinds & (1U << kind)) == 0)
                continue;
            // A stream's numbers rise from its oldest line to its newest.
            const Lines& kept = seat_[seat].lines[kind];
            const auto after = std::upper_bound(
                kept.begin(), kept.end(), number, [](uint64_t wanted, const BrainLabLine& line) {
                    return wanted < line.number;
                }
            );
            total += static_cast<std::size_t>(kept.end() - after);
        }
    }
    return total;
}

std::vector<const BrainLabLine*> BrainLabStreams::lines(
    BrainLabSeats seats, BrainLabKinds kinds, std::size_t skip, std::size_t count
) const {
    // Each chosen stream is read from its newest line back; the newest line
    // of all of them is taken next, until skip + count are taken.
    struct Reader {
        const Lines* lines{};
        std::size_t left{}; ///< lines not yet read, from the oldest
    };

    std::vector<Reader> readers;
    for (std::size_t seat = 0; seat < seats_; ++seat) {
        if ((seats & (1U << seat)) == 0)
            continue;
        for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind) {
            const Lines& kept = seat_[seat].lines[kind];
            if ((kinds & (1U << kind)) != 0 && !kept.empty())
                readers.push_back({&kept, kept.size()});
        }
    }
    std::vector<const BrainLabLine*> newest_first;
    std::size_t skipped = 0;
    while (newest_first.size() < count) {
        Reader* next = nullptr;
        for (Reader& reader : readers) {
            if (reader.left == 0)
                continue;
            if (next == nullptr ||
                (*reader.lines)[reader.left - 1].number > (*next->lines)[next->left - 1].number)
                next = &reader;
        }
        if (next == nullptr)
            break;
        const BrainLabLine& line = (*next->lines)[next->left - 1];
        --next->left;
        if (skipped < skip) {
            ++skipped;
            continue;
        }
        newest_first.push_back(&line);
    }
    std::reverse(newest_first.begin(), newest_first.end());
    return newest_first;
}

const std::deque<BrainLabLine>& BrainLabStreams::unit_orders(uint16_t unit) const noexcept {
    static const Lines none;
    const auto found = unit_orders_.find(unit);
    return found == unit_orders_.end() ? none : found->second;
}

std::vector<uint16_t> BrainLabStreams::ordered_units() const {
    std::vector<uint16_t> units;
    units.reserve(unit_orders_.size());
    for (const auto& entry : unit_orders_)
        units.push_back(entry.first);
    return units;
}

void BrainLabStreams::forget_unit(uint16_t unit) {
    if (unit_orders_.erase(unit) != 0)
        ++revision_;
}

const BrainLabDrawing& BrainLabStreams::drawing(uint8_t seat) const noexcept {
    static const BrainLabDrawing none;
    if (seat >= seats_)
        return none;
    return seat_[seat].drawing;
}

std::string brain_lab_order_words(std::string_view line, const BrainLabNames& names) {
    std::string_view rest = line;
    const std::string_view word = take_word(rest);
    std::vector<int32_t> numbers;
    if (word == "refused") {
        // `refused <order> <unit>`: the order the engine would not give.
        const std::string_view order = take_word(rest);
        if (order.empty() || !read_numbers(rest, numbers) || numbers.size() != 1)
            return {};
        return "refused " + std::string(order) + " " + unit_words(numbers[0], names);
    }
    if (word == "order") {
        // `order <name> <unit> …`: a point order (x y z queue), a target
        // order (target queue), a counted one (type or state, count), cloak
        // (on) or the unit alone.
        const std::string_view name = take_word(rest);
        if (name.empty() || !read_numbers(rest, numbers) || numbers.empty())
            return {};
        std::string words = std::string(name) + " " + unit_words(numbers[0], names);
        const bool counted =
            std::find(kCountedOrders.begin(), kCountedOrders.end(), name) != kCountedOrders.end();
        if (numbers.size() == 5)
            return words + " @ " + place_words(numbers[1], numbers[3]) +
                   std::string(queue_words(numbers[4]));
        if (numbers.size() == 3 && name == "requeue")
            return words + ": " + type_words(numbers[1], names) + " x" + std::to_string(numbers[2]);
        if (numbers.size() == 3 && counted)
            return words + ": " + std::to_string(numbers[1]) + " " + std::to_string(numbers[2]);
        if (numbers.size() == 3)
            return words + " -> " + unit_words(numbers[1], names) +
                   std::string(queue_words(numbers[2]));
        if (numbers.size() == 2)
            return words + std::string(truth_words(numbers[1]));
        if (numbers.size() == 1)
            return words;
        return {};
    }
    if (!read_numbers(rest, numbers) || numbers.empty())
        return {};
    const std::string unit = unit_words(numbers[0], names);
    if ((word == "move" || word == "patrol") && numbers.size() == 5)
        return std::string(word) + " " + unit + " -> " + place_words(numbers[1], numbers[3]) +
               std::string(queue_words(numbers[4]));
    if (word == "attack" && numbers.size() == 2)
        return "attack " + unit + " -> " + unit_words(numbers[1], names);
    if (word == "attack_point" && numbers.size() == 4)
        return "attack_point " + unit + " @ " + place_words(numbers[1], numbers[3]);
    if (word == "build" && numbers.size() == 5)
        return "build " + unit + ": " + type_words(numbers[1], names) + " @ " +
               place_words(numbers[2], numbers[4]);
    if (word == "queue" && numbers.size() == 3)
        return "queue " + unit + ": " + type_words(numbers[1], names) + " x" +
               std::to_string(numbers[2]);
    if (word == "on" && numbers.size() == 2)
        return "on " + unit + std::string(truth_words(numbers[1]));
    if (word == "stance" && numbers.size() == 3 && numbers[1] >= 0 && numbers[1] <= UINT8_MAX &&
        numbers[2] >= 0 && numbers[2] <= UINT8_MAX)
        return "stance " + unit + ": " +
               brain_lab_stance_text(
                   static_cast<uint8_t>(numbers[1]), static_cast<uint8_t>(numbers[2])
               );
    if (word == "assign" && numbers.size() == 2)
        return "assign " + unit + ": squad " + std::to_string(numbers[1]);
    return {};
}

std::string brain_lab_shown_text(const BrainLabLine& line) {
    if (!line.words.empty())
        return line.words;
    if (line.kind != BrainLabLineKind::call || line.repeats == 0)
        return line.text;
    // `call <hook>`, the count of calls, and the first and last ticks.
    std::string_view rest = line.text;
    std::ignore = take_word(rest);
    const std::string_view hook = take_word(rest);
    return "call " + std::string(hook) + " x" + std::to_string(line.repeats + 1) + " (" +
           std::to_string(line.first_tick) + "-" + std::to_string(line.tick) + ")";
}

std::vector<BrainLabPause> BrainLabStreams::take_pauses(uint32_t& dropped) {
    dropped = std::exchange(pauses_dropped_, 0);
    return std::exchange(pauses_, {});
}

const std::vector<BrainLabPoint>& BrainLabStreams::timeline(uint8_t seat) const noexcept {
    static const std::vector<BrainLabPoint> none;
    if (seat >= seats_)
        return none;
    return seat_[seat].timeline;
}

} // namespace oa::app
