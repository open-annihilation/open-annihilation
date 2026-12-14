// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's editor: the folder's files, the buffers, saving and the
// syntax check, the colours of Lua and its blocks that fold, and the keys
// (brain_lab_editor.hpp). A save replaces the file as
// oa::platform::replace_file does: a file beside it, renamed over it.

#include "oa/app/brain_lab_editor.hpp"

#include "oa/data/brain_library/library.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace kit = oa::ui::kit;

/// Lua's keywords.
constexpr std::array<std::string_view, 22> kKeywords{
    "and",      "break",  "do",   "else", "elseif", "end",  "false", "for",
    "function", "goto",   "if",   "in",   "local",  "nil",  "not",   "or",
    "repeat",   "return", "then", "true", "until",  "while"
};

/// The names the brain profile gives a script: its own tables and the
/// libraries and functions it keeps.
constexpr std::array<std::string_view, 27> kGlobals{
    "brain",    "me",           "game",         "math",   "string", "table",   "utf8",
    "f32",      "geometry",     "print",        "pairs",  "ipairs", "select",  "type",
    "tostring", "tonumber",     "error",        "assert", "pcall",  "xpcall",  "next",
    "require",  "setmetatable", "getmetatable", "rawget", "rawset", "rawequal"
};

/// The extensions of the files the editor opens as text.
constexpr std::array<std::string_view, 7> kTextExtensions{
    ".lua", ".yaml", ".yml", ".md", ".txt", ".json", ".tdf"
};

/// Tells whether a byte starts or continues a Lua name.
///
/// @param byte the byte
/// @param first true for a name's first byte
/// @return true when it may
[[nodiscard]] bool name_byte(char byte, bool first) noexcept {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_' ||
           (!first && byte >= '0' && byte <= '9');
}

/// Tells whether a byte is a decimal digit.
///
/// @param byte the byte
/// @return true for 0 to 9
[[nodiscard]] bool digit(char byte) noexcept {
    return byte >= '0' && byte <= '9';
}

/// Returns the level of a long bracket opening at a byte: the `=` between
/// `[` and `[`.
///
/// @param line the line
/// @param at the byte, a `[`
/// @return the level, or none when no long bracket opens there
[[nodiscard]] std::optional<std::size_t> long_bracket(std::string_view line, std::size_t at) {
    if (at >= line.size() || line[at] != '[')
        return std::nullopt;
    std::size_t level = 0;
    std::size_t next = at + 1;
    while (next < line.size() && line[next] == '=') {
        ++level;
        ++next;
    }
    if (next >= line.size() || line[next] != '[')
        return std::nullopt;
    return level;
}

/// Finds the end of a long bracket of a level: the byte after its `]=..=]`.
///
/// @param line the line
/// @param from where to look from
/// @param level the bracket's level
/// @return the byte after the closing bracket, or none when the line has none
[[nodiscard]] std::optional<std::size_t>
long_close(std::string_view line, std::size_t from, std::size_t level) {
    std::string close = "]";
    close.append(level, '=');
    close += ']';
    const std::size_t found = line.find(close, from);
    if (found == std::string_view::npos)
        return std::nullopt;
    return found + close.size();
}

/// Adds a piece to a line's pieces, joining it to the last when the colour
/// is the same.
///
/// @param[in,out] spans the pieces
/// @param start its first byte
/// @param length its bytes
/// @param ink its colour
void add_span(std::vector<LuaSpan>& spans, std::size_t start, std::size_t length, LuaInk ink) {
    if (length == 0)
        return;
    if (!spans.empty() && spans.back().ink == ink &&
        spans.back().start + spans.back().length == start) {
        spans.back().length += length;
        return;
    }
    spans.push_back({start, length, ink});
}

/// Returns a path in a folder as UTF-8 with `/` separators.
///
/// @param relative the path relative to the folder
/// @return the text
[[nodiscard]] std::string package_path(const fs::path& relative) {
    std::string text = oa::platform::path_to_utf8(relative);
    std::replace(text.begin(), text.end(), '\\', '/');
    return text;
}

/// Returns a file of a folder by its package path.
///
/// @param folder the folder
/// @param path the path, with `/` separators
/// @return the file
[[nodiscard]] fs::path file_in(const fs::path& folder, std::string_view path) {
    return folder / oa::platform::path_from_utf8(std::string(path));
}

/// Tells whether a text is well-formed UTF-8.
///
/// @param text the text
/// @return true when every character is
[[nodiscard]] bool utf8_text(std::string_view text) noexcept {
    for (std::size_t at = 0; at < text.size();) {
        const auto first = static_cast<unsigned char>(text[at]);
        std::size_t more = 0;
        if (first < 0x80U)
            more = 0;
        else if ((first & 0xE0U) == 0xC0U && first >= 0xC2U)
            more = 1;
        else if ((first & 0xF0U) == 0xE0U)
            more = 2;
        else if ((first & 0xF8U) == 0xF0U && first <= 0xF4U)
            more = 3;
        else
            return false;
        if (text.size() - at <= more)
            return more == 0;
        for (std::size_t next = 1; next <= more; ++next)
            if ((static_cast<unsigned char>(text[at + next]) & 0xC0U) != 0x80U)
                return false;
        at += more + 1;
    }
    return true;
}

} // namespace

std::vector<LuaSpan> lua_spans(std::string_view line, LuaCarry& carry) {
    std::vector<LuaSpan> spans;
    std::size_t at = 0;
    // A long string or comment the line before left open goes on here.
    if (carry.open != LuaInk::plain) {
        const std::optional<std::size_t> end = long_close(line, 0, carry.level);
        if (!end) {
            add_span(spans, 0, line.size(), carry.open);
            return spans;
        }
        add_span(spans, 0, *end, carry.open);
        carry = {};
        at = *end;
    }
    // A name after a `.` or a `:` is a field, whatever it is called.
    bool after_dot = false;
    while (at < line.size()) {
        const char byte = line[at];
        const std::size_t start = at;
        if (byte == '-' && at + 1 < line.size() && line[at + 1] == '-') {
            if (const std::optional<std::size_t> level = long_bracket(line, at + 2)) {
                const std::optional<std::size_t> end = long_close(line, at + 4 + *level, *level);
                if (!end) {
                    add_span(spans, start, line.size() - start, LuaInk::comment);
                    carry = {LuaInk::comment, *level};
                    return spans;
                }
                add_span(spans, start, *end - start, LuaInk::comment);
                at = *end;
                continue;
            }
            add_span(spans, start, line.size() - start, LuaInk::comment);
            return spans;
        }
        if (byte == '"' || byte == '\'') {
            ++at;
            while (at < line.size() && line[at] != byte) {
                if (line[at] == '\\' && at + 1 < line.size())
                    ++at;
                ++at;
            }
            at = std::min(at + 1, line.size());
            add_span(spans, start, at - start, LuaInk::string);
            after_dot = false;
            continue;
        }
        if (const std::optional<std::size_t> level = long_bracket(line, at)) {
            const std::optional<std::size_t> end = long_close(line, at + 2 + *level, *level);
            if (!end) {
                add_span(spans, start, line.size() - start, LuaInk::string);
                carry = {LuaInk::string, *level};
                return spans;
            }
            add_span(spans, start, *end - start, LuaInk::string);
            at = *end;
            after_dot = false;
            continue;
        }
        if (digit(byte) || (byte == '.' && at + 1 < line.size() && digit(line[at + 1]))) {
            const bool hex =
                byte == '0' && at + 1 < line.size() && (line[at + 1] == 'x' || line[at + 1] == 'X');
            at += hex ? 2 : 1;
            while (at < line.size()) {
                const char next = line[at];
                const bool exponent =
                    hex ? (next == 'p' || next == 'P') : (next == 'e' || next == 'E');
                if (exponent && at + 1 < line.size() &&
                    (line[at + 1] == '+' || line[at + 1] == '-')) {
                    at += 2;
                    continue;
                }
                if (name_byte(next, false) || next == '.') {
                    ++at;
                    continue;
                }
                break;
            }
            add_span(spans, start, at - start, LuaInk::number);
            after_dot = false;
            continue;
        }
        if (name_byte(byte, true)) {
            while (at < line.size() && name_byte(line[at], false))
                ++at;
            const std::string_view name = line.substr(start, at - start);
            LuaInk ink = LuaInk::plain;
            if (std::find(kKeywords.begin(), kKeywords.end(), name) != kKeywords.end())
                ink = LuaInk::keyword;
            else if (
                !after_dot && std::find(kGlobals.begin(), kGlobals.end(), name) != kGlobals.end()
            )
                ink = LuaInk::global;
            add_span(spans, start, at - start, ink);
            after_dot = false;
            continue;
        }
        // A `..` joins strings; a lone `.` or a `:` starts a field.
        const bool joins = byte == '.' && ((at + 1 < line.size() && line[at + 1] == '.') ||
                                           (at > 0 && line[at - 1] == '.'));
        if (byte != ' ' && byte != '\t')
            after_dot = (byte == '.' && !joins) || byte == ':';
        add_span(spans, start, 1, LuaInk::plain);
        ++at;
    }
    return spans;
}

namespace {

/// A block opened and not yet closed, while lua_folds reads a text.
struct OpenBlock {
    LuaFoldKind kind{}; ///< what it is: never an arm, a comment or a string
    std::size_t line{}; ///< the line it opened on
    bool looped{};      ///< a loop whose `do` has been read
    std::size_t arm{};  ///< an if's open elseif or else line
    bool in_arm{};      ///< an if has an elseif or else open
};

/// Tells whether a block is closed by `end`.
///
/// @param kind the block
/// @return true for a function, an if, a loop and a do block
[[nodiscard]] bool ends_with_end(LuaFoldKind kind) noexcept {
    return kind == LuaFoldKind::function || kind == LuaFoldKind::branch ||
           kind == LuaFoldKind::loop || kind == LuaFoldKind::block;
}

/// Reads a Lua text's blocks for lua_folds.
class FoldReader {
  public:

    /// Reads the lines.
    ///
    /// @param lines the text's lines
    explicit FoldReader(std::span<const std::string> lines) : lines_(lines) {}

    /// Reads the text and returns its blocks that fold, by their first line,
    /// one a line: the one that closes last.
    ///
    /// @return the blocks
    std::vector<LuaFold> read() {
        for (std::size_t line = 0; line < lines_.size(); ++line)
            read_line(line, lines_[line]);
        // By first line; on one line the one that closes last, then the
        // kind's order, so that the one kept does not depend on the sort.
        std::sort(found_.begin(), found_.end(), [](const LuaFold& left, const LuaFold& right) {
            if (left.first != right.first)
                return left.first < right.first;
            if (left.last != right.last)
                return left.last > right.last;
            return left.kind < right.kind;
        });
        found_.erase(
            std::unique(
                found_.begin(),
                found_.end(),
                [](const LuaFold& left, const LuaFold& right) { return left.first == right.first; }
            ),
            found_.end()
        );
        return std::move(found_);
    }

  private:

    /// Keeps a block that spans more than one line.
    ///
    /// @param kind what it is
    /// @param first its first line
    /// @param last the last line it hides
    void keep(LuaFoldKind kind, std::size_t first, std::size_t last) {
        if (last > first)
            found_.push_back({first, last, kind});
    }

    /// Closes an if's open arm before a line: the arm hides up to the line before.
    ///
    /// @param block the if
    /// @param line the line of the next arm or of the `end`
    void close_arm(const OpenBlock& block, std::size_t line) {
        if (block.in_arm && line > 0)
            keep(LuaFoldKind::arm, block.arm, line - 1);
    }

    /// Closes the nearest open block a word closes, dropping the blocks
    /// left open inside it.
    ///
    /// @param closes tells whether a block's kind is closed by the word
    /// @param line the line the word is on
    template <typename Closes>
    void close(Closes closes, std::size_t line) {
        for (std::size_t depth = open_.size(); depth > 0; --depth) {
            const OpenBlock& block = open_[depth - 1];
            if (!closes(block.kind))
                continue;
            if (block.kind == LuaFoldKind::branch)
                close_arm(block, line);
            keep(block.kind, block.line, line);
            open_.resize(depth - 1);
            return;
        }
    }

    /// Acts on a keyword or the name of a block.
    ///
    /// @param name the name
    /// @param line its line
    void take_name(std::string_view name, std::size_t line) {
        if (name == "function") {
            open_.push_back({LuaFoldKind::function, line});
        } else if (name == "if") {
            open_.push_back({LuaFoldKind::branch, line});
        } else if (name == "elseif" || name == "else") {
            if (!open_.empty() && open_.back().kind == LuaFoldKind::branch) {
                close_arm(open_.back(), line);
                open_.back().arm = line;
                open_.back().in_arm = true;
            }
        } else if (name == "for" || name == "while") {
            open_.push_back({LuaFoldKind::loop, line});
        } else if (name == "do") {
            // A loop's `do` belongs to the loop; any other opens a block.
            if (!open_.empty() && open_.back().kind == LuaFoldKind::loop && !open_.back().looped)
                open_.back().looped = true;
            else
                open_.push_back({LuaFoldKind::block, line});
        } else if (name == "repeat") {
            open_.push_back({LuaFoldKind::repeat, line});
        } else if (name == "until") {
            close([](LuaFoldKind kind) { return kind == LuaFoldKind::repeat; }, line);
        } else if (name == "end") {
            close(ends_with_end, line);
        }
    }

    /// Reads one line, carrying a long comment or string left open.
    ///
    /// @param line the line's number
    /// @param text the line
    void read_line(std::size_t line, std::string_view text) {
        std::size_t at = 0;
        if (long_open_) {
            const std::optional<std::size_t> end = long_close(text, 0, long_level_);
            if (!end)
                return;
            long_open_ = false;
            keep(long_kind_, long_line_, line);
            at = *end;
        }
        while (at < text.size()) {
            const char byte = text[at];
            if (byte == '-' && at + 1 < text.size() && text[at + 1] == '-') {
                const std::optional<std::size_t> level = long_bracket(text, at + 2);
                if (!level)
                    return;
                if (!open_long(LuaFoldKind::comment, line, text, at + 4 + *level, *level, at))
                    return;
                continue;
            }
            if (byte == '"' || byte == '\'') {
                ++at;
                while (at < text.size() && text[at] != byte)
                    at += text[at] == '\\' && at + 1 < text.size() ? 2 : 1;
                ++at;
                continue;
            }
            if (const std::optional<std::size_t> level = long_bracket(text, at)) {
                if (!open_long(LuaFoldKind::string, line, text, at + 2 + *level, *level, at))
                    return;
                continue;
            }
            if (digit(byte)) {
                while (at < text.size() && (name_byte(text[at], false) || text[at] == '.'))
                    ++at;
                continue;
            }
            if (name_byte(byte, true)) {
                const std::size_t start = at;
                while (at < text.size() && name_byte(text[at], false))
                    ++at;
                // A name after a `.` or a `:` is a field, whatever it is called.
                const bool field = start > 0 &&
                                   (text[start - 1] == '.' || text[start - 1] == ':') &&
                                   !(start > 1 && text[start - 2] == '.');
                if (!field)
                    take_name(text.substr(start, at - start), line);
                continue;
            }
            if (byte == '{')
                open_.push_back({LuaFoldKind::table, line});
            else if (byte == '}')
                close([](LuaFoldKind kind) { return kind == LuaFoldKind::table; }, line);
            ++at;
        }
    }

    /// Reads a long comment or string that opens at a byte: past its close
    /// on the same line, or left open for the lines after.
    ///
    /// @param kind a comment or a string
    /// @param line the line
    /// @param text the line's text
    /// @param from the byte after its opening bracket
    /// @param level the bracket's level
    /// @param[in,out] at the byte it opens at; past its close afterwards
    /// @return false when it is left open at the line's end
    bool open_long(
        LuaFoldKind kind,
        std::size_t line,
        std::string_view text,
        std::size_t from,
        std::size_t level,
        std::size_t& at
    ) {
        const std::optional<std::size_t> end = long_close(text, from, level);
        if (end) {
            at = *end;
            return true;
        }
        long_open_ = true;
        long_kind_ = kind;
        long_level_ = level;
        long_line_ = line;
        return false;
    }

    std::span<const std::string> lines_{};        ///< the text's lines
    std::vector<OpenBlock> open_{};               ///< the blocks open, innermost last
    std::vector<LuaFold> found_{};                ///< the blocks that fold
    bool long_open_{};                            ///< a long comment or string is open
    LuaFoldKind long_kind_{LuaFoldKind::comment}; ///< which
    std::size_t long_level_{};                    ///< its bracket's level
    std::size_t long_line_{};                     ///< its first line
};

/// Tells whether a file's path is a Lua file's.
///
/// @param path the path
/// @return true for a `.lua` file
[[nodiscard]] bool lua_path(std::string_view path) noexcept {
    return path.size() > 4 && path.substr(path.size() - 4) == ".lua";
}

/// Finds a buffer's blocks anew, from its text as it is.
///
/// @param[in,out] buffer the buffer
void find_folds(BrainLabBuffer& buffer) {
    if (lua_path(buffer.path))
        buffer.folds = lua_folds(buffer.area.lines);
    else
        buffer.folds.clear();
}

/// Returns the hidden lines' runs of a buffer, ascending and apart: the
/// lines after each folded block's first, to its last.
///
/// @param buffer the buffer
/// @return each run's first and last line
[[nodiscard]] std::vector<std::pair<std::size_t, std::size_t>>
hidden_runs(const BrainLabBuffer& buffer) {
    std::vector<std::pair<std::size_t, std::size_t>> runs;
    for (const std::size_t first : buffer.folded)
        if (const LuaFold* fold = brain_lab_fold_at(buffer, first))
            runs.emplace_back(fold->first + 1, fold->last);
    std::sort(runs.begin(), runs.end());
    std::vector<std::pair<std::size_t, std::size_t>> merged;
    for (const auto& run : runs) {
        if (!merged.empty() && run.first <= merged.back().second + 1)
            merged.back().second = std::max(merged.back().second, run.second);
        else
            merged.push_back(run);
    }
    return merged;
}

} // namespace

std::vector<LuaFold> lua_folds(std::span<const std::string> lines) {
    return FoldReader(lines).read();
}

namespace {

/// Returns one of the file work's sentences with a field filled, and a
/// second where it has one.
///
/// @param sentence the sentence
/// @param name the field's name, such as "{file}"
/// @param value what takes its place
/// @param second_name a second field's name, or empty
/// @param second_value what takes its place
/// @return the sentence
std::string worded(
    std::string_view sentence,
    std::string_view name,
    std::string_view value,
    std::string_view second_name = {},
    std::string_view second_value = {}
) {
    std::string text(sentence);
    const auto fill = [&text](std::string_view mark, std::string_view with) {
        const std::size_t at = mark.empty() ? std::string::npos : text.find(mark);
        if (at != std::string::npos)
            text.replace(at, mark.size(), with);
    };
    fill(name, value);
    fill(second_name, second_value);
    return text;
}

/// Lists a folder's files as brain_lab_folder_files does, up to a count.
///
/// @param folder the folder
/// @param most the most files listed
/// @param[out] error a sentence when the folder cannot be listed
/// @param words the sentences
/// @return the files
std::vector<std::string> listed_files(
    const fs::path& folder, std::size_t most, std::string& error, const BrainLabFileWords& words
) {
    error.clear();
    std::vector<std::string> files;
    std::error_code status;
    const std::string shown = oa::platform::path_to_utf8(folder);
    if (!fs::is_directory(folder, status) || status) {
        error = worded(words.not_folder, "{folder}", shown);
        return files;
    }
    try {
        fs::recursive_directory_iterator walk(folder, fs::directory_options::none, status);
        if (status) {
            error = worded(words.not_listed, "{folder}", shown);
            return files;
        }
        for (; walk != fs::recursive_directory_iterator(); walk.increment(status)) {
            if (status) {
                error = worded(words.not_listed, "{folder}", shown);
                break;
            }
            const fs::directory_entry& entry = *walk;
            const std::string name = oa::platform::path_to_utf8(entry.path().filename());
            std::error_code kind_error;
            const fs::file_status kind = fs::symlink_status(entry.path(), kind_error);
            if (kind_error)
                continue;
            if (name.empty() || name.front() == '.') {
                if (fs::is_directory(kind))
                    walk.disable_recursion_pending();
                continue;
            }
            if (fs::is_symlink(kind)) {
                walk.disable_recursion_pending();
                continue;
            }
            if (!fs::is_regular_file(kind))
                continue;
            files.push_back(package_path(fs::relative(entry.path(), folder)));
            if (files.size() >= most)
                break;
        }
    } catch (const std::exception&) {
        error = worded(words.not_listed, "{folder}", shown);
    }
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace

std::vector<std::string>
brain_lab_folder_files(const fs::path& folder, std::string& error, const BrainLabFileWords& words) {
    return listed_files(folder, brain_lab_editor_most_files, error, words);
}

bool brain_lab_text_file(std::string_view path) noexcept {
    const std::size_t slash = path.rfind('/');
    const std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos)
        return !name.empty();
    const std::string_view extension = name.substr(dot);
    return std::any_of(kTextExtensions.begin(), kTextExtensions.end(), [&](std::string_view text) {
        if (text.size() != extension.size())
            return false;
        for (std::size_t index = 0; index < text.size(); ++index) {
            char byte = extension[index];
            if (byte >= 'A' && byte <= 'Z')
                byte = static_cast<char>(byte - 'A' + 'a');
            if (byte != text[index])
                return false;
        }
        return true;
    });
}

bool brain_lab_changed(const BrainLabBuffer& buffer) {
    return kit::area_text(buffer.area) != buffer.saved;
}

std::optional<BrainLabBuffer> brain_lab_read_buffer(
    const fs::path& folder,
    std::string_view path,
    std::string& error,
    const BrainLabFileWords& words
) {
    error.clear();
    if (!brain_lab_text_file(path)) {
        error = worded(words.not_text, "{file}", path);
        return std::nullopt;
    }
    const fs::path file = file_in(folder, path);
    std::error_code status;
    const fs::file_status kind = fs::symlink_status(file, status);
    if (status || !fs::is_regular_file(kind)) {
        error = worded(words.not_read, "{file}", path);
        return std::nullopt;
    }
    const uintmax_t size = fs::file_size(file, status);
    if (status) {
        error = worded(words.not_read, "{file}", path);
        return std::nullopt;
    }
    if (size > brain_lab_editor_file_bytes) {
        error = worded(
            words.too_long,
            "{file}",
            path,
            "{size}",
            std::to_string(brain_lab_editor_file_bytes >> 20)
        );
        return std::nullopt;
    }
    std::ifstream in(file, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!in.good() && !in.eof()) {
        error = worded(words.not_read, "{file}", path);
        return std::nullopt;
    }
    if (!utf8_text(text) || text.find('\0') != std::string::npos) {
        error = worded(words.not_utf8, "{file}", path);
        return std::nullopt;
    }
    BrainLabBuffer buffer;
    buffer.path = std::string(path);
    buffer.area = kit::text_area(text);
    buffer.saved = std::move(text);
    find_folds(buffer);
    return buffer;
}

BrainLabSaved brain_lab_save_buffer(
    const fs::path& folder,
    BrainLabBuffer& buffer,
    std::string& error,
    const BrainLabFileWords& words
) {
    error.clear();
    const std::string text = kit::area_text(buffer.area);
    const std::span<const uint8_t> bytes(
        reinterpret_cast<const uint8_t*>(text.data()), text.size()
    );
    std::string why;
    if (!oa::platform::replace_file(file_in(folder, buffer.path), bytes, &why)) {
        error = why.empty() ? worded(words.not_written, "{file}", buffer.path)
                            : worded(words.not_written_why, "{file}", buffer.path, "{reason}", why);
        return BrainLabSaved::unwritten;
    }
    buffer.saved = text;
    buffer.mistake_line = 0;
    buffer.mistake.clear();
    const std::size_t dot = buffer.path.rfind('.');
    const bool lua = dot != std::string::npos && buffer.path.substr(dot) == ".lua";
    if (lua && !brain_lab_check_lua(buffer.path, text, buffer.mistake_line, buffer.mistake, words))
        return BrainLabSaved::mistake;
    return BrainLabSaved::saved;
}

bool brain_lab_check_lua(
    std::string_view path,
    std::string_view text,
    int32_t& line,
    std::string& mistake,
    const BrainLabFileWords& words
) {
    line = 0;
    mistake.clear();
    oa::data::script_host::ScriptError error;
    const std::span<const uint8_t> bytes(
        reinterpret_cast<const uint8_t*>(text.data()), text.size()
    );
    if (oa::data::script_host::compile_check(bytes, path, error))
        return true;
    line = error.line;
    mistake = error.message.empty() ? words.no_compile : error.message;
    return false;
}

std::optional<BrainLabSource> brain_lab_source_of(std::string_view text) {
    constexpr std::string_view mark = ".lua:";
    const auto path_byte = [](char byte) {
        return name_byte(byte, false) || byte == '/' || byte == '.' || byte == '-';
    };
    for (std::size_t found = text.find(mark); found != std::string_view::npos;
         found = text.find(mark, found + 1)) {
        std::size_t start = found;
        while (start > 0 && path_byte(text[start - 1]))
            --start;
        // Lua shortens a long chunk name with "..." in front.
        while (start < found && (text[start] == '.' || text[start] == '/'))
            ++start;
        std::size_t end = found + mark.size();
        int64_t number = 0;
        std::size_t digits = 0;
        while (end < text.size() && digit(text[end]) && digits < 9) {
            number = number * 10 + (text[end] - '0');
            ++end;
            ++digits;
        }
        if (start == found || digits == 0 || number <= 0)
            continue;
        BrainLabSource source;
        source.path = std::string(text.substr(start, found + 4 - start));
        source.line = static_cast<int32_t>(number);
        return source;
    }
    return std::nullopt;
}

BrainLabFolderStamp brain_lab_folder_stamp(const fs::path& folder) {
    BrainLabFolderStamp stamp;
    std::string error;
    const std::vector<std::string> files = brain_lab_folder_files(folder, error);
    if (!error.empty())
        return stamp;
    for (const std::string& path : files) {
        const fs::path file = file_in(folder, path);
        std::error_code status;
        BrainLabStampedFile stamped;
        stamped.path = path;
        stamped.size = fs::file_size(file, status);
        if (status)
            stamped.size = 0;
        const fs::file_time_type written = fs::last_write_time(file, status);
        stamped.written = status ? 0 : static_cast<int64_t>(written.time_since_epoch().count());
        stamp.push_back(std::move(stamped));
    }
    return stamp;
}

std::optional<fs::path> brain_lab_workbench_copy(
    const fs::path& brains_folder,
    std::string_view id,
    bool& made,
    std::string& error,
    const BrainLabFileWords& words,
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>* package_files
) {
    made = false;
    error.clear();
    const fs::path workbench =
        brains_folder / std::string(oa::data::brain_library::workbench_folder_name);
    const fs::path copy = workbench / oa::platform::path_from_utf8(std::string(id));
    std::error_code status;
    if (fs::is_directory(copy, status))
        return copy;
    const fs::path source = brains_folder / oa::platform::path_from_utf8(std::string(id));
    std::vector<std::string> files;
    if (package_files == nullptr) {
        files = listed_files(source, std::numeric_limits<std::size_t>::max(), error, words);
        if (!error.empty())
            return std::nullopt;
    }
    const fs::path staging = workbench / ("." + std::string(id) + ".copying");
    fs::remove_all(staging, status);
    fs::create_directories(staging, status);
    if (status) {
        error = worded(words.no_copy, "{brain}", id);
        return std::nullopt;
    }
    if (package_files != nullptr) {
        for (const auto& held : *package_files) {
            const fs::path to = file_in(staging, held.first);
            fs::create_directories(to.parent_path(), status);
            if (!status) {
                std::ofstream out(to, std::ios::binary);
                if (out && !held.second.empty()) {
                    out.write(
                        reinterpret_cast<const char*>(held.second.data()),
                        static_cast<std::streamsize>(held.second.size())
                    );
                }
                if (!out)
                    status = std::make_error_code(std::errc::io_error);
            }
            if (status) {
                std::error_code ignored;
                fs::remove_all(staging, ignored);
                error = worded(words.not_copied, "{file}", std::string(id) + "/" + held.first);
                return std::nullopt;
            }
        }
    } else {
        for (const std::string& path : files) {
            const fs::path to = file_in(staging, path);
            fs::create_directories(to.parent_path(), status);
            if (!status)
                fs::copy_file(
                    file_in(source, path), to, fs::copy_options::overwrite_existing, status
                );
            if (status) {
                std::error_code ignored;
                fs::remove_all(staging, ignored);
                error = worded(words.not_copied, "{file}", std::string(id) + "/" + path);
                return std::nullopt;
            }
        }
    }
    fs::rename(staging, copy, status);
    if (status) {
        std::error_code ignored;
        fs::remove_all(staging, ignored);
        error = worded(words.no_copy, "{brain}", id);
        return std::nullopt;
    }
    made = true;
    return copy;
}

BrainLabBuffer* brain_lab_current(BrainLabEditor& editor) noexcept {
    return editor.current < editor.buffers.size() ? &editor.buffers[editor.current] : nullptr;
}

const BrainLabBuffer* brain_lab_current(const BrainLabEditor& editor) noexcept {
    return editor.current < editor.buffers.size() ? &editor.buffers[editor.current] : nullptr;
}

bool brain_lab_open_folder(BrainLabEditor& editor, const fs::path& folder, std::string& error) {
    std::vector<std::string> files = brain_lab_folder_files(folder, error, editor.words);
    if (!error.empty())
        return false;
    if (editor.folder != folder) {
        editor.buffers.clear();
        editor.current = 0;
        editor.files_skip = 0;
    }
    editor.folder = folder;
    editor.id = oa::platform::path_to_utf8(folder.filename());
    editor.files = std::move(files);
    editor.stamp = brain_lab_folder_stamp(folder);
    editor.status.clear();
    editor.status_mistake = false;
    ++editor.revision;
    if (!editor.buffers.empty())
        return true;
    // The first file shown: brain.lua, else the first Lua file.
    std::string first;
    if (std::find(editor.files.begin(), editor.files.end(), "brain.lua") != editor.files.end())
        first = "brain.lua";
    for (const std::string& path : editor.files)
        if (first.empty() && path.size() > 4 && path.substr(path.size() - 4) == ".lua")
            first = path;
    if (!first.empty())
        std::ignore = brain_lab_open_file(editor, first, error);
    error.clear();
    return true;
}

bool brain_lab_open_file(BrainLabEditor& editor, std::string_view path, std::string& error) {
    error.clear();
    for (std::size_t index = 0; index < editor.buffers.size(); ++index) {
        if (editor.buffers[index].path == path) {
            editor.current = index;
            ++editor.revision;
            return true;
        }
    }
    std::optional<BrainLabBuffer> buffer =
        brain_lab_read_buffer(editor.folder, path, error, editor.words);
    if (!buffer)
        return false;
    // A Lua file's mistake shows as soon as it opens.
    if (buffer->path.size() > 4 && buffer->path.substr(buffer->path.size() - 4) == ".lua")
        std::ignore = brain_lab_check_lua(
            buffer->path, buffer->saved, buffer->mistake_line, buffer->mistake, editor.words
        );
    editor.buffers.push_back(std::move(*buffer));
    editor.current = editor.buffers.size() - 1;
    ++editor.revision;
    return true;
}

std::vector<std::string> brain_lab_read_changed(BrainLabEditor& editor) {
    std::vector<std::string> kept;
    for (BrainLabBuffer& buffer : editor.buffers) {
        std::string error;
        std::optional<BrainLabBuffer> fresh =
            brain_lab_read_buffer(editor.folder, buffer.path, error, editor.words);
        if (!fresh || fresh->saved == buffer.saved)
            continue;
        if (brain_lab_changed(buffer)) {
            kept.push_back(buffer.path);
            continue;
        }
        // The caret, the scroll and the folded blocks still there stay as
        // they were, held to the new text.
        const kit::AreaPlace caret = buffer.area.caret;
        const std::size_t top = buffer.area.top;
        const std::vector<std::string> before = std::move(buffer.area.lines);
        buffer.area = std::move(fresh->area);
        buffer.saved = std::move(fresh->saved);
        buffer.found.reset();
        brain_lab_refold(buffer, before);
        kit::area_place(buffer.area, caret);
        std::ignore = brain_lab_reveal(buffer, buffer.area.caret.line);
        buffer.area.top = brain_lab_shown_line(buffer, std::min(top, buffer.area.lines.size() - 1));
        if (buffer.path.size() > 4 && buffer.path.substr(buffer.path.size() - 4) == ".lua")
            std::ignore = brain_lab_check_lua(
                buffer.path, buffer.saved, buffer.mistake_line, buffer.mistake, editor.words
            );
        ++editor.revision;
    }
    return kept;
}

bool brain_lab_find(BrainLabEditor& editor, bool forward) {
    BrainLabBuffer* buffer = brain_lab_current(editor);
    if (buffer == nullptr || editor.find.empty())
        return false;
    kit::AreaPlace from = buffer->area.caret;
    // The next place starts past the caret, so the words under it are passed.
    if (forward)
        ++from.column;
    const std::optional<kit::AreaPlace> found =
        kit::area_find(buffer->area, editor.find, from, forward);
    if (!found) {
        buffer->found.reset();
        ++editor.revision;
        return false;
    }
    // The words found show, marked, out of any folded block.
    kit::area_place(buffer->area, *found);
    buffer->found = *found;
    buffer->found_bytes = editor.find.size();
    std::ignore = brain_lab_reveal(*buffer, found->line);
    brain_lab_show_caret(*buffer, brain_lab_text_rows(editor));
    ++editor.revision;
    return true;
}

void brain_lab_refold(BrainLabBuffer& buffer, std::span<const std::string> before) {
    find_folds(buffer);
    if (buffer.folded.empty())
        return;
    const std::vector<std::string>& after = buffer.area.lines;
    // The lines alike at the start and at the end; between them the change.
    std::size_t same_start = 0;
    while (same_start < before.size() && same_start < after.size() &&
           before[same_start] == after[same_start])
        ++same_start;
    std::size_t same_end = 0;
    while (same_end < before.size() - same_start && same_end < after.size() - same_start &&
           before[before.size() - 1 - same_end] == after[after.size() - 1 - same_end])
        ++same_end;
    const std::size_t changed_before = before.size() - same_start - same_end;
    const std::size_t changed_after = after.size() - same_start - same_end;
    std::vector<std::size_t> kept;
    for (const std::size_t first : buffer.folded) {
        std::optional<std::size_t> moved;
        if (first < same_start) {
            moved = first;
        } else if (first >= before.size() - same_end) {
            moved = first - (before.size() - same_end) + (after.size() - same_end);
        } else {
            // Among the changed lines, the line of the same words nearest
            // its place; a line edited where it was keeps its place.
            std::size_t nearest = 0;
            for (std::size_t line = same_start; line < same_start + changed_after; ++line) {
                const std::size_t distance = line > first ? line - first : first - line;
                if (after[line] == before[first] && (!moved || distance < nearest)) {
                    moved = line;
                    nearest = distance;
                }
            }
            if (!moved && changed_before == changed_after)
                moved = first;
        }
        if (moved && brain_lab_fold_at(buffer, *moved) != nullptr)
            kept.push_back(*moved);
    }
    std::sort(kept.begin(), kept.end());
    kept.erase(std::unique(kept.begin(), kept.end()), kept.end());
    buffer.folded = std::move(kept);
}

const LuaFold* brain_lab_fold_at(const BrainLabBuffer& buffer, std::size_t line) {
    const auto found = std::lower_bound(
        buffer.folds.begin(),
        buffer.folds.end(),
        line,
        [](const LuaFold& fold, std::size_t wanted) { return fold.first < wanted; }
    );
    return found != buffer.folds.end() && found->first == line ? &*found : nullptr;
}

bool brain_lab_folded(const BrainLabBuffer& buffer, std::size_t line) noexcept {
    return std::binary_search(buffer.folded.begin(), buffer.folded.end(), line);
}

bool brain_lab_hidden(const BrainLabBuffer& buffer, std::size_t line) noexcept {
    for (const std::size_t first : buffer.folded) {
        if (first >= line)
            break;
        const LuaFold* fold = brain_lab_fold_at(buffer, first);
        if (fold != nullptr && line <= fold->last)
            return true;
    }
    return false;
}

std::size_t brain_lab_shown_line(const BrainLabBuffer& buffer, std::size_t line) {
    // The outermost folded block hiding the line; its first line may itself
    // be hidden by a block that closes on it, and so on outward.
    for (bool moved = true; moved;) {
        moved = false;
        for (const std::size_t first : buffer.folded) {
            if (first >= line)
                break;
            const LuaFold* fold = brain_lab_fold_at(buffer, first);
            if (fold != nullptr && line <= fold->last) {
                line = first;
                moved = true;
                break;
            }
        }
    }
    return line;
}

std::size_t brain_lab_step_shown(
    const BrainLabBuffer& buffer, std::size_t line, std::size_t count, bool forward
) {
    const std::size_t lines = buffer.area.lines.size();
    if (lines == 0)
        return 0;
    line = brain_lab_shown_line(buffer, std::min(line, lines - 1));
    const std::vector<std::pair<std::size_t, std::size_t>> runs = hidden_runs(buffer);
    for (std::size_t stepped = 0; stepped < count; ++stepped) {
        if (forward) {
            std::size_t next = line + 1;
            for (const auto& run : runs)
                if (next >= run.first && next <= run.second)
                    next = run.second + 1;
            if (next >= lines)
                break;
            line = next;
        } else {
            if (line == 0)
                break;
            line = brain_lab_shown_line(buffer, line - 1);
        }
    }
    return line;
}

std::vector<std::size_t> brain_lab_shown_lines(const BrainLabBuffer& buffer, std::size_t rows) {
    std::vector<std::size_t> shown;
    const std::size_t lines = buffer.area.lines.size();
    if (lines == 0 || rows == 0)
        return shown;
    const std::vector<std::pair<std::size_t, std::size_t>> runs = hidden_runs(buffer);
    std::size_t line = brain_lab_shown_line(buffer, std::min(buffer.area.top, lines - 1));
    while (line < lines && shown.size() < rows) {
        shown.push_back(line);
        ++line;
        for (const auto& run : runs)
            if (line >= run.first && line <= run.second)
                line = run.second + 1;
    }
    return shown;
}

std::size_t brain_lab_shown_count(const BrainLabBuffer& buffer) {
    std::size_t hidden = 0;
    for (const auto& run : hidden_runs(buffer))
        hidden += run.second - run.first + 1;
    const std::size_t lines = buffer.area.lines.size();
    return lines > hidden ? lines - hidden : 0;
}

std::size_t brain_lab_shown_index(const BrainLabBuffer& buffer, std::size_t line) {
    line = brain_lab_shown_line(buffer, line);
    std::size_t hidden = 0;
    for (const auto& run : hidden_runs(buffer)) {
        if (run.first >= line)
            break;
        hidden += std::min(run.second, line - 1) - run.first + 1;
    }
    return line - hidden;
}

bool brain_lab_fold(BrainLabBuffer& buffer, std::size_t line) {
    const LuaFold* innermost = nullptr;
    for (const LuaFold& fold : buffer.folds) {
        if (fold.first > line)
            break;
        if (line <= fold.last && !brain_lab_folded(buffer, fold.first))
            innermost = &fold;
    }
    if (innermost == nullptr)
        return false;
    const std::size_t first = innermost->first;
    buffer.folded.insert(
        std::lower_bound(buffer.folded.begin(), buffer.folded.end(), first), first
    );
    // A caret the fold hides goes to the line that shows for it.
    if (brain_lab_hidden(buffer, buffer.area.caret.line))
        kit::area_place(
            buffer.area,
            {brain_lab_shown_line(buffer, buffer.area.caret.line), buffer.area.caret.column}
        );
    buffer.area.top = brain_lab_shown_line(buffer, buffer.area.top);
    return true;
}

bool brain_lab_unfold(BrainLabBuffer& buffer, std::size_t line) {
    const auto found = std::lower_bound(buffer.folded.begin(), buffer.folded.end(), line);
    if (found == buffer.folded.end() || *found != line)
        return false;
    buffer.folded.erase(found);
    return true;
}

bool brain_lab_unfold_all(BrainLabBuffer& buffer) {
    const bool any = !buffer.folded.empty();
    buffer.folded.clear();
    return any;
}

bool brain_lab_reveal(BrainLabBuffer& buffer, std::size_t line) {
    const std::size_t before = buffer.folded.size();
    std::ignore = std::erase_if(buffer.folded, [&](std::size_t first) {
        const LuaFold* fold = brain_lab_fold_at(buffer, first);
        return fold == nullptr || (first < line && line <= fold->last);
    });
    return buffer.folded.size() != before;
}

void brain_lab_show_caret(BrainLabBuffer& buffer, std::size_t rows) {
    if (rows == 0 || buffer.area.lines.empty())
        return;
    const std::size_t caret = brain_lab_shown_line(buffer, buffer.area.caret.line);
    buffer.area.top = brain_lab_shown_line(buffer, buffer.area.top);
    const std::size_t at = brain_lab_shown_index(buffer, caret);
    const std::size_t top = brain_lab_shown_index(buffer, buffer.area.top);
    if (at < top)
        buffer.area.top = caret;
    else if (at >= top + rows)
        buffer.area.top = brain_lab_step_shown(buffer, caret, rows - 1, false);
}

void brain_lab_centre_line(BrainLabBuffer& buffer, std::size_t line, std::size_t rows) {
    if (buffer.area.lines.empty())
        return;
    line = std::min(line, buffer.area.lines.size() - 1);
    std::ignore = brain_lab_reveal(buffer, line);
    buffer.area.top = brain_lab_step_shown(buffer, line, rows / 2, false);
    brain_lab_scroll_lines(buffer, 0, rows);
}

void brain_lab_scroll_lines(BrainLabBuffer& buffer, int64_t up, std::size_t rows) {
    const std::size_t lines = buffer.area.lines.size();
    if (lines == 0)
        return;
    const auto count = static_cast<std::size_t>(up < 0 ? -up : up);
    buffer.area.top = brain_lab_step_shown(buffer, buffer.area.top, count, up < 0);
    // No further than the last shown line at the bottom.
    const std::size_t last = brain_lab_shown_line(buffer, lines - 1);
    const std::size_t lowest = brain_lab_step_shown(buffer, last, rows > 0 ? rows - 1 : 0, false);
    if (brain_lab_shown_index(buffer, buffer.area.top) > brain_lab_shown_index(buffer, lowest))
        buffer.area.top = lowest;
}

void brain_lab_centre_caret(BrainLabEditor& editor) {
    BrainLabBuffer* buffer = brain_lab_current(editor);
    editor.centre_due = false;
    if (buffer == nullptr)
        return;
    std::ignore = brain_lab_reveal(*buffer, buffer->area.caret.line);
    const std::size_t rows = brain_lab_text_rows(editor);
    if (rows == 0)
        editor.centre_due = true;
    else
        brain_lab_centre_line(*buffer, buffer->area.caret.line, rows);
    ++editor.revision;
}

std::vector<BrainLabListed> brain_lab_listed(const BrainLabEditor& editor) {
    std::vector<BrainLabListed> listed;
    for (std::size_t index = 0; index < editor.errors.size(); ++index) {
        const BrainLabSuspend& error = editor.errors[index];
        listed.push_back(
            {BrainLabListedKind::error, index, error.seat, error.path, error.line, error.message}
        );
        // Each traceback line that names a place: `brain.lua:42: in field 'think'`.
        std::string_view rest = error.traceback;
        while (!rest.empty()) {
            const std::size_t end = rest.find('\n');
            std::string_view piece = end == std::string_view::npos ? rest : rest.substr(0, end);
            rest = end == std::string_view::npos ? std::string_view() : rest.substr(end + 1);
            const std::size_t start = piece.find_first_not_of(" \t");
            if (start == std::string_view::npos)
                continue;
            piece = piece.substr(start);
            const std::optional<BrainLabSource> place = brain_lab_source_of(piece);
            if (!place)
                continue;
            listed.push_back(
                {BrainLabListedKind::traceback,
                 index,
                 error.seat,
                 place->path,
                 place->line,
                 std::string(piece)}
            );
        }
    }
    for (std::size_t index = 0; index < editor.pauses.size(); ++index) {
        const BrainLabPause& pause = editor.pauses[index];
        listed.push_back(
            {BrainLabListedKind::pause, index, pause.seat, pause.path, pause.line, pause.message}
        );
    }
    return listed;
}

std::size_t brain_lab_listed_rows_shown(const BrainLabEditor& editor) {
    if (editor.pauses.empty() && editor.errors.empty())
        return 0;
    const std::size_t most = editor.errors.empty() ? brain_lab_pause_rows : brain_lab_error_rows;
    const std::size_t wanted =
        std::min(brain_lab_listed(editor).size() + (editor.pauses_dropped > 0 ? 1 : 0), most);
    return std::min(wanted, editor.rows / 2);
}

std::size_t brain_lab_text_rows(const BrainLabEditor& editor) {
    return editor.rows - brain_lab_listed_rows_shown(editor);
}

namespace {

/// Takes an edit of a buffer's text: its blocks are found again, the folded
/// ones kept where they still are, the find's mark goes, and a caret the
/// edit left in a folded block unfolds it.
///
/// @param[in,out] buffer the buffer, its text already edited
/// @param before its lines before the edit
void edited(BrainLabBuffer& buffer, std::span<const std::string> before) {
    buffer.found.reset();
    brain_lab_refold(buffer, before);
    std::ignore = brain_lab_reveal(buffer, buffer.area.caret.line);
}

/// Edits a buffer's text, keeping its folds: what `work` does to the area
/// is taken as an edit when the lines changed.
///
/// @param[in,out] buffer the buffer
/// @param work what is done to its area; returns whether it changed
/// @return what `work` returned
template <typename Work>
bool edit(BrainLabBuffer& buffer, Work work) {
    const std::vector<std::string> before = buffer.area.lines;
    const bool changed = work(buffer.area);
    if (buffer.area.lines != before)
        edited(buffer, before);
    else
        std::ignore = brain_lab_reveal(buffer, buffer.area.caret.line);
    return changed;
}

/// Moves the caret up or down by shown lines, keeping the shown column the
/// caret last moved to.
///
/// @param[in,out] buffer the buffer
/// @param count how many shown lines
/// @param down true toward the end
void move_lines(BrainLabBuffer& buffer, std::size_t count, bool down) {
    kit::TextArea& area = buffer.area;
    const std::size_t line =
        brain_lab_step_shown(buffer, brain_lab_shown_line(buffer, area.caret.line), count, down);
    area.caret = {line, kit::column_at(area.lines[line], area.goal)};
}

/// Moves the caret as an arrow, Home, End or a page key does, over each
/// folded block as over one line.
///
/// @param[in,out] buffer the buffer
/// @param key the key
/// @param page the lines a page key moves
void move_caret(BrainLabBuffer& buffer, BrainLabKey key, std::size_t page) {
    kit::TextArea& area = buffer.area;
    const std::string& line = area.lines[area.caret.line];
    switch (key) {
    case BrainLabKey::up:
    case BrainLabKey::down:
        move_lines(buffer, 1, key == BrainLabKey::down);
        return;
    case BrainLabKey::page_up:
    case BrainLabKey::page_down:
        move_lines(buffer, std::max<std::size_t>(page, 1), key == BrainLabKey::page_down);
        return;
    case BrainLabKey::left:
        if (area.caret.column == 0 && area.caret.line > 0) {
            const std::size_t before = brain_lab_step_shown(buffer, area.caret.line, 1, false);
            if (before != area.caret.line)
                kit::area_place(area, {before, area.lines[before].size()});
            return;
        }
        std::ignore = kit::area_edit(area, kit::Key::left, 0);
        return;
    case BrainLabKey::right:
        if (area.caret.column == line.size() && area.caret.line + 1 < area.lines.size()) {
            const std::size_t after = brain_lab_step_shown(buffer, area.caret.line, 1, true);
            if (after != area.caret.line)
                kit::area_place(area, {after, 0});
            return;
        }
        std::ignore = kit::area_edit(area, kit::Key::right, 0);
        return;
    case BrainLabKey::home:
        std::ignore = kit::area_edit(area, kit::Key::home, 0);
        return;
    case BrainLabKey::end:
        std::ignore = kit::area_edit(area, kit::Key::end, 0);
        return;
    default:
        return;
    }
}

/// Folds, unfolds or unfolds every block of the file shown, as a fold key asks.
///
/// @param[in,out] editor the editor
/// @param key fold, unfold or unfold_all
void fold_key(BrainLabEditor& editor, BrainLabKey key) {
    BrainLabBuffer* buffer = brain_lab_current(editor);
    if (buffer == nullptr)
        return;
    const std::size_t line = buffer->area.caret.line;
    if (key == BrainLabKey::fold)
        std::ignore = brain_lab_fold(*buffer, line);
    else if (key == BrainLabKey::unfold)
        std::ignore = brain_lab_unfold(*buffer, line);
    else
        std::ignore = brain_lab_unfold_all(*buffer);
    brain_lab_show_caret(*buffer, brain_lab_text_rows(editor));
    ++editor.revision;
}

/// Hands a key to the find field.
///
/// @param[in,out] editor the editor
/// @param key the key
/// @param shift Shift is held
/// @return what the field made of it
BrainLabKeyAnswer find_field_key(BrainLabEditor& editor, BrainLabKey key, bool shift) {
    switch (key) {
    case BrainLabKey::escape:
        editor.find_focused = false;
        break;
    case BrainLabKey::enter:
    case BrainLabKey::find_again:
        std::ignore = brain_lab_find(editor, !shift);
        break;
    case BrainLabKey::backspace: {
        kit::TextField field{editor.find, editor.find.size()};
        std::ignore = kit::edit_text(field, kit::Key::backspace);
        editor.find = std::move(field.text);
        if (BrainLabBuffer* buffer = brain_lab_current(editor))
            buffer->found.reset();
        break;
    }
    case BrainLabKey::save:
    case BrainLabKey::find:
    case BrainLabKey::paste:
    case BrainLabKey::text_start:
    case BrainLabKey::text_end:
    case BrainLabKey::passed:
        return BrainLabKeyAnswer::passed;
    default:
        break;
    }
    ++editor.revision;
    return BrainLabKeyAnswer::taken;
}

} // namespace

BrainLabKeyAnswer brain_lab_take_key(BrainLabEditor& editor, BrainLabKey key, bool shift) {
    if (!editor.shown)
        return BrainLabKeyAnswer::passed;
    // The fold keys act on the file shown, whichever takes the keys.
    if (key == BrainLabKey::fold || key == BrainLabKey::unfold || key == BrainLabKey::unfold_all) {
        fold_key(editor, key);
        return BrainLabKeyAnswer::taken;
    }
    if (editor.find_focused)
        return find_field_key(editor, key, shift);
    // Neither the text nor the find field takes the keys: Brain Lab's own
    // keys reach the match.
    if (!editor.focused)
        return BrainLabKeyAnswer::passed;
    BrainLabBuffer* buffer = brain_lab_current(editor);
    const std::size_t rows = brain_lab_text_rows(editor);
    const std::size_t page = rows > 1 ? rows - 1 : 1;
    switch (key) {
    case BrainLabKey::passed:
        return BrainLabKeyAnswer::passed;
    case BrainLabKey::save:
        return BrainLabKeyAnswer::save;
    case BrainLabKey::paste:
        return BrainLabKeyAnswer::paste;
    case BrainLabKey::escape:
        editor.focused = false;
        break;
    case BrainLabKey::find:
        editor.focused = false;
        editor.find_focused = true;
        break;
    case BrainLabKey::find_again:
        std::ignore = brain_lab_find(editor, !shift);
        break;
    case BrainLabKey::typed:
        // Its text comes as text, through brain_lab_type.
        break;
    case BrainLabKey::text_start:
    case BrainLabKey::text_end:
        if (buffer != nullptr) {
            kit::area_end(buffer->area, key == BrainLabKey::text_end);
            std::ignore = brain_lab_reveal(*buffer, buffer->area.caret.line);
        }
        break;
    case BrainLabKey::enter:
        if (buffer != nullptr)
            std::ignore = edit(*buffer, [](kit::TextArea& area) {
                kit::area_break(area);
                return true;
            });
        break;
    case BrainLabKey::tab:
        if (buffer != nullptr)
            std::ignore = edit(*buffer, [](kit::TextArea& area) {
                kit::area_tab(area);
                return true;
            });
        break;
    case BrainLabKey::backspace:
    case BrainLabKey::delete_forward:
        if (buffer != nullptr) {
            // A join that would reach into a folded block unfolds it first.
            const kit::AreaPlace caret = buffer->area.caret;
            const bool forward = key == BrainLabKey::delete_forward;
            if (!forward && caret.column == 0 && caret.line > 0)
                std::ignore = brain_lab_reveal(*buffer, caret.line - 1);
            if (forward && caret.column == buffer->area.lines[caret.line].size() &&
                caret.line + 1 < buffer->area.lines.size())
                std::ignore = brain_lab_reveal(*buffer, caret.line + 1);
            std::ignore = edit(*buffer, [&](kit::TextArea& area) {
                return kit::area_edit(
                    area, forward ? kit::Key::delete_forward : kit::Key::backspace, 0
                );
            });
        }
        break;
    default:
        if (buffer != nullptr)
            move_caret(*buffer, key, page);
        break;
    }
    if (buffer != nullptr)
        brain_lab_show_caret(*buffer, rows);
    ++editor.revision;
    return BrainLabKeyAnswer::taken;
}

bool brain_lab_type(BrainLabEditor& editor, std::string_view utf8) {
    if (!editor.shown)
        return false;
    if (editor.find_focused) {
        kit::TextField field{editor.find, editor.find.size()};
        if (kit::insert_text(field, utf8)) {
            editor.find = std::move(field.text);
            if (BrainLabBuffer* buffer = brain_lab_current(editor))
                buffer->found.reset();
        }
        ++editor.revision;
        return true;
    }
    if (!editor.focused)
        return false;
    if (BrainLabBuffer* buffer = brain_lab_current(editor)) {
        std::ignore =
            edit(*buffer, [&](kit::TextArea& area) { return kit::area_type(area, utf8); });
        brain_lab_show_caret(*buffer, brain_lab_text_rows(editor));
    }
    ++editor.revision;
    return true;
}

bool brain_lab_paste(BrainLabEditor& editor, std::string_view utf8) {
    BrainLabBuffer* buffer = brain_lab_current(editor);
    if (buffer == nullptr)
        return false;
    const bool pasted =
        edit(*buffer, [&](kit::TextArea& area) { return kit::area_paste(area, utf8); });
    brain_lab_show_caret(*buffer, brain_lab_text_rows(editor));
    ++editor.revision;
    return pasted;
}

} // namespace oa::app
