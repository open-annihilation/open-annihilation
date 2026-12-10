// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's editor: the folder's files, the buffers, saving and the
// syntax check, and the colours of Lua (brain_lab_editor.hpp). A save
// replaces the file as oa::platform::replace_file does: a file beside it,
// renamed over it.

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

/// Lists a folder's files as brain_lab_folder_files does, up to a count.
///
/// @param folder the folder
/// @param most the most files listed
/// @param[out] error a sentence when the folder cannot be listed
/// @return the files
std::vector<std::string>
listed_files(const fs::path& folder, std::size_t most, std::string& error) {
    error.clear();
    std::vector<std::string> files;
    std::error_code status;
    if (!fs::is_directory(folder, status) || status) {
        error = oa::platform::path_to_utf8(folder) + " is not a folder";
        return files;
    }
    try {
        fs::recursive_directory_iterator walk(folder, fs::directory_options::none, status);
        if (status) {
            error = oa::platform::path_to_utf8(folder) + " cannot be listed";
            return files;
        }
        for (; walk != fs::recursive_directory_iterator(); walk.increment(status)) {
            if (status) {
                error = oa::platform::path_to_utf8(folder) + " cannot be listed";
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
        error = oa::platform::path_to_utf8(folder) + " cannot be listed";
    }
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace

std::vector<std::string> brain_lab_folder_files(const fs::path& folder, std::string& error) {
    return listed_files(folder, brain_lab_editor_most_files, error);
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

std::optional<BrainLabBuffer>
brain_lab_read_buffer(const fs::path& folder, std::string_view path, std::string& error) {
    error.clear();
    if (!brain_lab_text_file(path)) {
        error = std::string(path) + " is not a text file";
        return std::nullopt;
    }
    const fs::path file = file_in(folder, path);
    std::error_code status;
    const fs::file_status kind = fs::symlink_status(file, status);
    if (status || !fs::is_regular_file(kind)) {
        error = std::string(path) + " cannot be read";
        return std::nullopt;
    }
    const uintmax_t size = fs::file_size(file, status);
    if (status) {
        error = std::string(path) + " cannot be read";
        return std::nullopt;
    }
    if (size > brain_lab_editor_file_bytes) {
        error = std::string(path) + " is longer than 1 MiB";
        return std::nullopt;
    }
    std::ifstream in(file, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!in.good() && !in.eof()) {
        error = std::string(path) + " cannot be read";
        return std::nullopt;
    }
    if (!utf8_text(text) || text.find('\0') != std::string::npos) {
        error = std::string(path) + " is not UTF-8 text";
        return std::nullopt;
    }
    BrainLabBuffer buffer;
    buffer.path = std::string(path);
    buffer.area = kit::text_area(text);
    buffer.saved = std::move(text);
    return buffer;
}

BrainLabSaved
brain_lab_save_buffer(const fs::path& folder, BrainLabBuffer& buffer, std::string& error) {
    error.clear();
    const std::string text = kit::area_text(buffer.area);
    const std::span<const uint8_t> bytes(
        reinterpret_cast<const uint8_t*>(text.data()), text.size()
    );
    std::string why;
    if (!oa::platform::replace_file(file_in(folder, buffer.path), bytes, &why)) {
        error = buffer.path + " cannot be written" + (why.empty() ? std::string() : ": " + why);
        return BrainLabSaved::unwritten;
    }
    buffer.saved = text;
    buffer.mistake_line = 0;
    buffer.mistake.clear();
    const std::size_t dot = buffer.path.rfind('.');
    const bool lua = dot != std::string::npos && buffer.path.substr(dot) == ".lua";
    if (lua && !brain_lab_check_lua(buffer.path, text, buffer.mistake_line, buffer.mistake))
        return BrainLabSaved::mistake;
    return BrainLabSaved::saved;
}

bool brain_lab_check_lua(
    std::string_view path, std::string_view text, int32_t& line, std::string& mistake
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
    mistake = error.message.empty() ? std::string("the file does not compile") : error.message;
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
    const fs::path& brains_folder, std::string_view id, bool& made, std::string& error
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
    const std::vector<std::string> files =
        listed_files(source, std::numeric_limits<std::size_t>::max(), error);
    if (!error.empty())
        return std::nullopt;
    const fs::path staging = workbench / ("." + std::string(id) + ".copying");
    fs::remove_all(staging, status);
    fs::create_directories(staging, status);
    if (status) {
        error = "the Workbench copy of " + std::string(id) + " cannot be made";
        return std::nullopt;
    }
    for (const std::string& path : files) {
        const fs::path to = file_in(staging, path);
        fs::create_directories(to.parent_path(), status);
        if (!status)
            fs::copy_file(file_in(source, path), to, fs::copy_options::overwrite_existing, status);
        if (status) {
            std::error_code ignored;
            fs::remove_all(staging, ignored);
            error = std::string(id) + "/" + path + " cannot be copied to the Workbench";
            return std::nullopt;
        }
    }
    fs::rename(staging, copy, status);
    if (status) {
        std::error_code ignored;
        fs::remove_all(staging, ignored);
        error = "the Workbench copy of " + std::string(id) + " cannot be made";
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
    std::vector<std::string> files = brain_lab_folder_files(folder, error);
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
    std::optional<BrainLabBuffer> buffer = brain_lab_read_buffer(editor.folder, path, error);
    if (!buffer)
        return false;
    // A Lua file's mistake shows as soon as it opens.
    if (buffer->path.size() > 4 && buffer->path.substr(buffer->path.size() - 4) == ".lua")
        std::ignore =
            brain_lab_check_lua(buffer->path, buffer->saved, buffer->mistake_line, buffer->mistake);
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
            brain_lab_read_buffer(editor.folder, buffer.path, error);
        if (!fresh || fresh->saved == buffer.saved)
            continue;
        if (brain_lab_changed(buffer)) {
            kept.push_back(buffer.path);
            continue;
        }
        // The caret and the scroll stay where they were, held to the new text.
        const kit::AreaPlace caret = buffer.area.caret;
        const std::size_t top = buffer.area.top;
        buffer.area = std::move(fresh->area);
        buffer.saved = std::move(fresh->saved);
        kit::area_place(buffer.area, caret);
        buffer.area.top = std::min(top, buffer.area.lines.size() - 1);
        if (buffer.path.size() > 4 && buffer.path.substr(buffer.path.size() - 4) == ".lua")
            std::ignore =
                brain_lab_check_lua(buffer.path, buffer.saved, buffer.mistake_line, buffer.mistake);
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
    if (!found)
        return false;
    kit::area_place(buffer->area, *found);
    ++editor.revision;
    return true;
}

} // namespace oa::app
