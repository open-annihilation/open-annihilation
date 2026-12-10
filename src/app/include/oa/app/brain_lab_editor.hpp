// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's editor: a brain's folder, its files, and the files opened in
// it, each a text area (oa/ui/kit/text_area.hpp) with the text it was read
// or saved with. Saving writes the file whole and checks a Lua file's
// syntax, so the line a mistake is on can be marked. The colours of a Lua
// line come from its words: keywords, names the brain profile gives,
// strings, numbers and comments, a long string or comment going on to the
// lines after it. Nothing here reads the match or draws.
#pragma once

#include "oa/ui/kit/text_area.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// What a piece of a Lua line is, which chooses its colour.
enum class LuaInk : uint8_t {
    plain,   ///< names, operators and spaces
    keyword, ///< a Lua keyword, such as `local`, `function` or `end`
    global,  ///< a name the brain profile gives: `brain`, `me`, `game` and the libraries
    string,  ///< a quoted or long string
    number,  ///< a number
    comment, ///< a comment, short or long
};

/// One piece of a line in one colour.
struct LuaSpan {
    std::size_t start{};  ///< its first byte
    std::size_t length{}; ///< its bytes
    LuaInk ink{};         ///< its colour

    /// Tells whether two pieces are the same.
    ///
    /// @return true when every field is
    bool operator==(const LuaSpan&) const = default;
};

/// What a Lua line leaves open for the line after it: a long string or a
/// long comment and its level, the `=` between its brackets.
struct LuaCarry {
    LuaInk open{LuaInk::plain}; ///< string or comment while one is open; plain otherwise
    std::size_t level{};        ///< the open one's level

    /// Tells whether two carries are the same.
    ///
    /// @return true when both fields are
    bool operator==(const LuaCarry&) const = default;
};

/// Splits a Lua line into pieces of one colour each.
///
/// The pieces cover the line from its start to its end, in order, and two
/// pieces next to each other have different colours. A long string
/// (`[[ ]]`, `[==[ ]==]`) or a long comment (`--[[ ]]`) left open at the
/// line's end is carried to the next line. A quoted string ends at its
/// closing quote or the line's end; an escaped quote does not close it.
///
/// @param line the line, without its line break
/// @param[in,out] carry what the line before left open; what this one leaves
/// @return the pieces
[[nodiscard]] std::vector<LuaSpan> lua_spans(std::string_view line, LuaCarry& carry);

/// The most bytes of a file the editor opens.
inline constexpr uintmax_t brain_lab_editor_file_bytes = uintmax_t{1} << 20;
/// The most files of a folder the editor lists.
inline constexpr std::size_t brain_lab_editor_most_files = 512;

/// Lists the files of a brain's folder the editor shows.
///
/// Regular files at any depth, by their paths in the folder with `/`
/// separators, in byte order. A symbolic link is never followed, and a file
/// or a folder whose name starts with `.` is left out, as the installer's
/// own record is. No more than brain_lab_editor_most_files are listed.
///
/// @param folder the brain's folder
/// @param[out] error a sentence when the folder cannot be listed; empty otherwise
/// @return the files
[[nodiscard]] std::vector<std::string>
brain_lab_folder_files(const std::filesystem::path& folder, std::string& error);

/// Tells whether the editor opens a file of a brain's folder as text: Lua,
/// YAML, Markdown, plain text and JSON files, and files with no extension
/// such as LICENSE. A network and other data are not opened.
///
/// @param path the file's path in the folder
/// @return true when it is text
[[nodiscard]] bool brain_lab_text_file(std::string_view path) noexcept;

/// What saving a file came to.
enum class BrainLabSaved : uint8_t {
    saved,     ///< the file was written, and its syntax is sound or it is not Lua
    mistake,   ///< the file was written, and its Lua does not compile
    unwritten, ///< the file could not be written
};

/// One file opened in the editor.
struct BrainLabBuffer {
    std::string path{};           ///< its path in the folder, with `/` separators
    oa::ui::kit::TextArea area{}; ///< its lines and the caret
    std::string saved{};          ///< the text the file had when it was read or last saved
    /// The line the last save's syntax check marked, from 1; 0 for none.
    int32_t mistake_line{};
    /// What the check said of it, without the file and the line.
    std::string mistake{};
};

/// Tells whether a buffer's text differs from the file's as it was read or saved.
///
/// @param buffer the buffer
/// @return true while it has changes not saved
[[nodiscard]] bool brain_lab_changed(const BrainLabBuffer& buffer);

/// Reads a file of a folder into a buffer.
///
/// @param folder the brain's folder
/// @param path the file's path in it, with `/` separators
/// @param[out] error a sentence when it cannot be read: missing, not text,
///     longer than brain_lab_editor_file_bytes, or not UTF-8
/// @return the buffer, with the caret at its start, or none
[[nodiscard]] std::optional<BrainLabBuffer> brain_lab_read_buffer(
    const std::filesystem::path& folder, std::string_view path, std::string& error
);

/// Writes a buffer's text to its file in a folder, whole, as
/// oa::platform::replace_file does: into a file beside it first, which then
/// takes the file's name. A Lua file's syntax
/// is then checked as a seat would load it, and the buffer keeps the line
/// and the words of a mistake, or none.
///
/// @param folder the brain's folder
/// @param[in,out] buffer the buffer; its saved text and its mistake change
/// @param[out] error a sentence when the file cannot be written
/// @return saved, mistake or unwritten
BrainLabSaved brain_lab_save_buffer(
    const std::filesystem::path& folder, BrainLabBuffer& buffer, std::string& error
);

/// Checks a Lua file's syntax as a seat would load it, running nothing.
///
/// @param path the file's path in its folder, as a traceback names it
/// @param text its text
/// @param[out] line the line of the first mistake, from 1, or 0
/// @param[out] mistake what is wrong, without the file and the line
/// @return true when it compiles
bool brain_lab_check_lua(
    std::string_view path, std::string_view text, int32_t& line, std::string& mistake
);

/// A place in a brain's files that a traceback line names: a file and a
/// line, as in `lua/build.lua:42: in function 'place'`.
struct BrainLabSource {
    std::string path{}; ///< the file's path in the package, with `/` separators
    int32_t line{};     ///< the line, from 1
};

/// Finds the source place a console line names, if any: a package path that
/// ends in `.lua`, a colon and a line number.
///
/// @param text the console line
/// @return the place, or none
[[nodiscard]] std::optional<BrainLabSource> brain_lab_source_of(std::string_view text);

/// One file's size and time of writing, which tell whether it changed.
struct BrainLabStampedFile {
    std::string path{}; ///< its path in the folder
    uintmax_t size{};   ///< its bytes
    int64_t written{};  ///< its time of writing, in the file system's own count

    /// Tells whether two are the same.
    ///
    /// @return true when every field is
    bool operator==(const BrainLabStampedFile&) const = default;
};

/// What a brain's folder held at one look: each file brain_lab_folder_files
/// lists, with its size and its time of writing. Two looks that differ
/// tell that something in the folder changed in between.
using BrainLabFolderStamp = std::vector<BrainLabStampedFile>;

/// Looks at a brain's folder.
///
/// @param folder the brain's folder
/// @return each file with its size and time of writing; empty for a folder
///     that cannot be listed
[[nodiscard]] BrainLabFolderStamp brain_lab_folder_stamp(const std::filesystem::path& folder);

/// Copies an installed brain into the Workbench folder, so that it can be
/// edited while the installed brain, its Library entry and Classic's
/// fingerprint stay as they are.
///
/// Every file brain_lab_folder_files would list of `brains_folder / id`,
/// with no cap on their number, is copied to `brains_folder / Workbench /
/// id`; the installer's record and the other `.` files are not. The copy is
/// made in a folder beside it, which then takes its name. A copy already
/// there is kept as it is, with the changes made to it.
///
/// @param brains_folder the folder of installed brains
/// @param id the brain's id, its folder's name
/// @param[out] made true when the copy was made now
/// @param[out] error a sentence when there is no copy
/// @return the copy's folder, or none
[[nodiscard]] std::optional<std::filesystem::path> brain_lab_workbench_copy(
    const std::filesystem::path& brains_folder, std::string_view id, bool& made, std::string& error
);

/// Brain Lab's editor: one brain's folder and the files opened in it.
struct BrainLabEditor {
    bool shown{};                          ///< the editor shows
    std::filesystem::path folder{};        ///< the brain's folder
    std::string id{};                      ///< the brain's id: the folder's name
    std::vector<std::string> files{};      ///< the folder's files
    std::vector<BrainLabBuffer> buffers{}; ///< the files opened, in the order opened
    std::size_t current{};                 ///< the buffer shown, when there is one
    std::size_t files_skip{};              ///< the file list's rows scrolled out above its top
    std::string find{};                    ///< the words the find field holds
    bool focused{};                        ///< the text takes the keys
    bool find_focused{};                   ///< the find field takes the keys
    std::string status{};        ///< the status line: the last save, a mistake or a change
    bool status_mistake{};       ///< the status tells of a mistake
    BrainLabFolderStamp stamp{}; ///< the folder as the editor last looked at it
    /// The lines the panel shows: what the page keys move and the scroll
    /// keeps the caret among.
    std::size_t rows{};
    uint64_t revision{}; ///< changes whenever what the editor shows does
};

/// Returns the buffer the editor shows.
///
/// @param editor the editor
/// @return the buffer, or null while none is open
[[nodiscard]] BrainLabBuffer* brain_lab_current(BrainLabEditor& editor) noexcept;

/// Returns the buffer the editor shows.
///
/// @param editor the editor
/// @return the buffer, or null while none is open
[[nodiscard]] const BrainLabBuffer* brain_lab_current(const BrainLabEditor& editor) noexcept;

/// Opens a brain's folder in the editor, listing its files and showing its
/// first Lua file: `brain.lua` when it has one. Buffers of another folder
/// are let go; the same folder keeps its buffers.
///
/// @param[in,out] editor the editor
/// @param folder the brain's folder
/// @param[out] error a sentence when the folder cannot be listed
/// @return true when the folder is open
bool brain_lab_open_folder(
    BrainLabEditor& editor, const std::filesystem::path& folder, std::string& error
);

/// Shows a file of the editor's folder, reading it the first time.
///
/// @param[in,out] editor the editor
/// @param path the file's path in the folder
/// @param[out] error a sentence when it cannot be read
/// @return true when it shows
bool brain_lab_open_file(BrainLabEditor& editor, std::string_view path, std::string& error);

/// Reads again each buffer that has no changes of its own and whose file
/// changed: a change made in another editor. A buffer with changes of its
/// own keeps them.
///
/// @param[in,out] editor the editor
/// @return the paths of the buffers whose file changed while they had
///     changes of their own
std::vector<std::string> brain_lab_read_changed(BrainLabEditor& editor);

/// Finds the editor's find words in the shown buffer from the caret, and
/// puts the caret on them.
///
/// @param[in,out] editor the editor
/// @param forward true for the next place, false for the one before
/// @return true when the words were found
bool brain_lab_find(BrainLabEditor& editor, bool forward);

} // namespace oa::app
