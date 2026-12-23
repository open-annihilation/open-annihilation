// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Whitespace token lines and the named-command table that console input and
// command scripts are dispatched through.

#include "oa/base/text.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace oa::ui::services {

// A token line: up to 20 tokens pointing into the line's own text buffer,
// and their count.
inline constexpr int32_t token_slot_count = 20;
// Token text is copied while fewer than this many bytes of the buffer are used.
inline constexpr std::size_t token_text_limit = 126;

struct TokenLine {
    const char* tokens[token_slot_count]{};
    char text[token_text_limit + 2]{};
    int32_t count{};
};

/// Empties a token line.
///
/// @param[out] line token line whose count is reset to 0
void token_line_clear(TokenLine* line) noexcept;

/// Splits a command into terminated words up to the text limit.
///
/// @param[out] words slots receiving each word's first character
/// @param[out] text storage shared by the words
/// @param begin first character to read
/// @param end exclusive end, or null for a terminated string
/// @return number of slots filled
[[nodiscard]] int32_t split_token_line(
    std::span<const char*> words,
    char (&text)[token_text_limit + 2],
    const char* begin,
    const char* end
) noexcept;

/// Reads a percent argument from a token.
///
/// @param word terminated token
/// @param count number of arguments available
/// @return argument index or -1 for an ordinary word or an invalid index
[[nodiscard]] int32_t token_argument_index(const char* word, int32_t count) noexcept;

/// Splits text into whitespace-separated tokens.
///
/// Tokens are separated by C-locale whitespace; a token starting with '#', or
/// '#' inside a token, ends the line. Tokens past the twentieth are copied but
/// not recorded. When the text buffer fills in the middle of a token, parsing
/// stops there, keeping the truncated token.
///
/// @param[out] line token line that receives the tokens and their text
/// @param begin first character of the text
/// @param end one past the last character, or null for the NUL-terminated length of begin
void token_line_parse(TokenLine* line, const char* begin, const char* end) noexcept;

/// Returns one token of a line.
///
/// @param line parsed token line
/// @param index token index
/// @param fallback value returned when index is outside [0, count)
/// @return the token text, or fallback
[[nodiscard]] const char*
token_line_get(const TokenLine* line, int32_t index, const char* fallback) noexcept;
/// Returns one token parsed as a decimal integer (see parse_int).
///
/// @param line parsed token line
/// @param index token index
/// @param fallback value returned when index is outside [0, count)
/// @return the parsed value, or fallback
[[nodiscard]] int32_t
token_line_get_int(const TokenLine* line, int32_t index, int32_t fallback) noexcept;
/// Returns one token parsed as a decimal floating-point number (see parse_double).
///
/// @param line parsed token line
/// @param index token index
/// @param fallback value returned when index is outside [0, count)
/// @return the parsed value, or fallback widened to double
[[nodiscard]] double
token_line_get_double(const TokenLine* line, int32_t index, float fallback) noexcept;

/// Replaces argument references in a line with the caller's tokens.
///
/// Every token of the form %N becomes token N of arguments when
/// 0 <= N < arguments->count; other %N tokens are left as they are.
///
/// @param[in,out] line token line whose tokens are rewritten
/// @param arguments tokens substituted for %N, or null for none
void token_line_expand_arguments(TokenLine* line, const TokenLine* arguments) noexcept;

/// Parses a decimal integer with leading whitespace and an optional sign.
///
/// @param text NUL-terminated text
/// @return the value; overflow wraps modulo 2^32 and parsing stops at the first non-digit
[[nodiscard]] int32_t parse_int(const char* text) noexcept;
/// Parses a decimal floating-point prefix (sign, digits, fraction, exponent).
///
/// Hexadecimal, inf and nan forms are not accepted.
///
/// @param text NUL-terminated text
/// @return the value, or 0 when no number is present
[[nodiscard]] double parse_double(const char* text) noexcept;

/// Finds the start of a numbered line in a text buffer.
///
/// Both '\\n' and NUL end a line.
///
/// @param text text to scan
/// @param length bytes of text; scanning stops here
/// @param line 0-based line number
/// @return byte offset of the line's first character, or length when the text ends first
[[nodiscard]] std::size_t
text_line_offset(const char* text, std::size_t length, int32_t line) noexcept;

/// Folds one ASCII capital. Every other byte is returned unchanged.
[[nodiscard]] char lower_ascii(char c) noexcept;

/// Compares two terminated names for equality, ignoring ASCII capitals.
[[nodiscard]] bool equal_nocase(const char* a, const char* b) noexcept;

/// Orders two terminated names, ignoring ASCII capitals.
///
/// @return negative when `a` sorts first, zero when they match, positive otherwise
[[nodiscard]] int compare_nocase(const char* a, const char* b) noexcept;

using CommandHandler = void (*)(TokenLine* line);

inline constexpr std::size_t command_name_capacity = 48;
inline constexpr std::size_t command_table_capacity = 256;

/// One named command that stores its own name. `Handler` is the function it runs.
///
/// Sorted rows that refer to a name catalogue use `command_insert_sorted` and
/// `command_bind_named` instead.
template <class Handler>
struct GameCommand {
    char name[command_name_capacity]{};
    Handler handler{};
    uint32_t mask{}; // command classes the handler accepts
};

/// A fixed table of named commands for one handler type.
///
/// Lookup walks the entries in registration order and treats capitals as the
/// same letter. A second registration of the same name replaces that entry.
template <class Handler>
struct GameCommandTable {
    GameCommand<Handler> entries[command_table_capacity]{};
    std::size_t count{};
    Handler fallback{};
    uint32_t fallback_mask{};
};

using CommandEntry = GameCommand<CommandHandler>;
using CommandTable = GameCommandTable<CommandHandler>;

// Registration record of the static command lists: {name, handler, mask},
// terminated by a null name.
struct CommandRegistration {
    const char* name{};
    CommandHandler handler;
    uint32_t mask{};
};

/// Both match command lists bind this name under their own command class.
inline constexpr char poster_command[] = "MakePoster";

/// Classes shared by typed commands in both games.
namespace command_class {
inline constexpr uint32_t option = 1;
inline constexpr uint32_t cheat = 2;
inline constexpr uint32_t developer = 4;
} // namespace command_class

/// Prepares the match and registers all three command lists in order.
/// Every list and the developer fallback run even if a registration fails.
///
/// @param options player option commands
/// @param cheats cheat commands
/// @param developers developer commands
/// @param prepare initialises the game's command state
/// @param add registers a list and retains any failures
/// @param finish performs any extra registrations and sets the fallback
template <class List, class Prepare, class Register, class Finish>
void register_match_commands(
    List options, List cheats, List developers, Prepare prepare, Register add, Finish finish
) {
    prepare();
    add(options);
    add(cheats);
    add(developers);
    finish(command_class::developer);
}

/// Finds the first entry whose name matches, ignoring ASCII capitals.
template <class Handler>
[[nodiscard]] const GameCommand<Handler>*
find_command(const GameCommandTable<Handler>* table, const char* name) noexcept {
    for (std::size_t index = 0; index < table->count; ++index) {
        if (equal_nocase(table->entries[index].name, name))
            return &table->entries[index];
    }
    return nullptr;
}

/// First sorted position whose name is not before `word`.
///
/// `name_of` reads the caller's record. Sorted rows keep two entries when the
/// names differ in capitals; lookup still treats those capitals as equal.
template <class Record, class NameOf>
[[nodiscard]] std::size_t
command_lower_bound(const Record* rows, std::size_t count, const char* word, NameOf name_of) {
    std::size_t first = 0;
    std::size_t last = count;
    while (first < last) {
        const std::size_t middle = first + (last - first) / 2;
        if (compare_nocase(name_of(rows[middle]), word) < 0)
            first = middle + 1;
        else
            last = middle;
    }
    return first;
}

/// Inserts `row` in name order, or replaces handler and mask when the name
/// matches including capitals. Returns false when the storage is full.
template <class Record, class NameOf>
bool command_insert_sorted(
    Record* rows, std::size_t& count, std::size_t capacity, const Record& row, NameOf name_of
) {
    const char* key = name_of(row);
    const std::size_t pos = command_lower_bound(rows, count, key, name_of);
    if (pos < count && std::strcmp(name_of(rows[pos]), key) == 0) {
        rows[pos].handler = row.handler;
        rows[pos].mask = row.mask;
        return true;
    }
    if (count == capacity)
        return false;
    for (std::size_t index = count; index > pos; --index)
        rows[index] = rows[index - 1];
    rows[pos] = row;
    ++count;
    return true;
}

/// Inserts one command, or replaces the entry with the same name ignoring case.
///
/// @param[in,out] table command table for the game's handler
/// @param name command name, shorter than command_name_capacity
/// @param handler function run when the command is dispatched
/// @param mask command classes the handler accepts
/// @return false when the name is too long or the table is full
template <class Handler, class Callable>
bool command_table_set(
    GameCommandTable<Handler>* table, const char* name, Callable handler, uint32_t mask
) noexcept {
    if (std::strlen(name) >= command_name_capacity)
        return false;
    auto* entry = const_cast<GameCommand<Handler>*>(find_command(table, name));
    if (entry == nullptr) {
        if (table->count >= command_table_capacity)
            return false;
        entry = &table->entries[table->count++];
        oa::base::text::copy_terminated(entry->name, name);
    }
    entry->handler = handler;
    entry->mask = mask;
    return true;
}

/// Registers a null-name-terminated list of commands in order.
///
/// @param[in,out] table command table
/// @param list registrations ending with an entry whose name is null
/// @return false when any entry was refused; the others are still registered
bool command_table_register(CommandTable* table, const CommandRegistration* list) noexcept;
/// Sets the handler run for lines whose first token names no command.
///
/// @param[in,out] table command table
/// @param handler fallback handler
/// @param mask command classes the fallback accepts
void command_table_set_fallback(
    CommandTable* table, CommandHandler handler, uint32_t mask
) noexcept;
/// Removes the fallback handler.
///
/// @param[in,out] table command table
void command_table_clear_fallback(CommandTable* table) noexcept;

/// Writes `body` into the catalogue slot of the sorted row named `name`.
///
/// `name_of` reads a row's name. `index_of` reads its one-based slot number.
/// Capitals in the name do not matter. Returns the row, or null when no row
/// matches or the slot number is outside the catalogue.
template <class Record, class NameOf, class IndexOf, class Handler>
Record* command_bind_named(
    Record* rows,
    std::size_t count,
    NameOf name_of,
    IndexOf index_of,
    Handler* slots,
    std::size_t slot_count,
    const char* name,
    Handler body
) {
    const std::size_t pos = command_lower_bound(rows, count, name, name_of);
    if (pos >= count || compare_nocase(name_of(rows[pos]), name) != 0)
        return nullptr;
    const auto number = index_of(rows[pos]);
    if (number == 0 || static_cast<std::size_t>(number) > slot_count)
        return nullptr;
    slots[static_cast<std::size_t>(number - 1)] = body;
    return &rows[pos];
}

/// One handler the dispatcher may run, and the classes it accepts.
template <class Handler>
struct CommandChoice {
    Handler handler{};
    uint32_t mask{};
};

/// Looks up a line's first word, tests the class mask, and runs one handler.
///
/// `primary` fills the command the word names. `fallback` fills the handler
/// used when that command is missing or its mask does not overlap `allow`.
/// `run` calls the chosen handler and returns false when there is nothing to
/// call. An empty line returns 0. Otherwise the result is the chosen mask,
/// or 0 when nothing ran.
template <class Handler, class Primary, class Fallback, class Run>
uint32_t
command_dispatch_choice(bool empty, uint32_t allow, Primary primary, Fallback fallback, Run run) {
    if (empty)
        return 0;
    CommandChoice<Handler> chosen{};
    bool have = primary(chosen) && (allow & chosen.mask) != 0;
    if (!have)
        have = fallback(chosen) && (allow & chosen.mask) != 0;
    if (!have || !run(chosen))
        return 0;
    return chosen.mask;
}

/// Runs the command named by a line's first token.
///
/// Token 0 is looked up ignoring case. When its mask shares a bit with mask
/// the handler runs; otherwise the fallback runs under the same test.
///
/// @param table command table
/// @param[in,out] line parsed line passed to the handler
/// @param mask command classes the caller allows
/// @return the full mask of the handler that ran, or 0 when nothing ran or the line is empty
uint32_t command_dispatch(const CommandTable* table, TokenLine* line, uint32_t mask) noexcept;

/// Tokenises, expands %N arguments in and dispatches each line of a script.
///
/// @param table command table
/// @param text script text; lines end at '\\n'
/// @param length bytes of text
/// @param arguments tokens substituted for %N, or null for none
/// @param mask command classes the caller allows
/// @return the OR of every line's dispatch result
uint32_t command_run_script(
    const CommandTable* table,
    const char* text,
    int32_t length,
    const TokenLine* arguments,
    uint32_t mask
) noexcept;

} // namespace oa::ui::services
