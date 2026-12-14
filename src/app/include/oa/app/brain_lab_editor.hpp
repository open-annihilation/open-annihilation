// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's editor: a brain's folder, its files, and the files opened in
// it, each a text area (oa/ui/kit/text_area.hpp) with the text it was read
// or saved with. Saving writes the file whole and checks a Lua file's
// syntax, so the line a mistake is on can be marked. The colours of a Lua
// line come from its words: keywords, names the brain profile gives,
// strings, numbers and comments, a long string or comment going on to the
// lines after it. A Lua file's blocks fold: a function, an if, a loop, a do
// block, a repeat, a table of more than one line, and a long comment or
// string, each shown as its first line while it is folded. The keys the
// editor takes, and whether its text or its find field takes them, are
// here too. Nothing here reads the match or draws.
#pragma once

#include "oa/app/brain_lab_streams.hpp"
#include "oa/ui/kit/text_area.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

/// What a block of Lua lines that folds is.
enum class LuaFoldKind : uint8_t {
    function, ///< `function … end`
    branch,   ///< `if … end`, from the `if`
    arm,      ///< an `elseif` or an `else` of an if, up to the next one or the `end`
    loop,     ///< `for … do … end` or `while … do … end`
    block,    ///< `do … end`
    repeat,   ///< `repeat … until`
    table,    ///< `{ … }`
    comment,  ///< a long comment, `--[[ … ]]`
    string,   ///< a long string, `[[ … ]]`
};

/// A block of Lua lines that folds: shown, while it is folded, as its first
/// line alone.
struct LuaFold {
    std::size_t first{}; ///< the line it opens on, from 0
    /// The last line folding hides, from 0, after `first`. For every kind
    /// but an arm it is the line the block closes on.
    std::size_t last{};
    LuaFoldKind kind{}; ///< what it is

    /// Tells whether two folds are the same.
    ///
    /// @return true when every field is
    bool operator==(const LuaFold&) const = default;
};

/// Finds the blocks of a Lua text that fold.
///
/// The words are read as Lua reads them: strings, comments and long
/// brackets hide what they hold, a loop's `do` belongs to the loop, and a
/// name such as `end_turn` is no keyword. A block that opens and closes on
/// one line does not fold. Where blocks open on one line, the one that
/// closes last folds. A block left open at the text's end, or closed by
/// the wrong word, does not fold; the blocks inside it still do.
///
/// @param lines the text's lines, without their line breaks
/// @return the blocks, by their first line, at most one a line
[[nodiscard]] std::vector<LuaFold> lua_folds(std::span<const std::string> lines);

/// The most bytes of a file the editor opens.
inline constexpr uintmax_t brain_lab_editor_file_bytes = uintmax_t{1} << 20;
/// The most files of a folder the editor lists.
inline constexpr std::size_t brain_lab_editor_most_files = 512;

/// The sentences the editor's file work says what went wrong in, each
/// with its fields: {folder}, {file} (a path in the brain's folder, or a
/// brain's id and a path), {brain} (a brain's id) and {reason}. English
/// here; Brain Lab hands them over in the language shown.
struct BrainLabFileWords {
    std::string not_folder{"{folder} is not a folder"};       ///< a folder that is not one
    std::string not_listed{"{folder} cannot be listed"};      ///< a folder that cannot be listed
    std::string not_text{"{file} is not a text file"};        ///< a file the editor does not open
    std::string not_read{"{file} cannot be read"};            ///< a file that cannot be read
    std::string too_long{"{file} is longer than {size} MiB"}; ///< a file too long to edit
    std::string not_utf8{"{file} is not UTF-8 text"};         ///< a file that is not UTF-8
    std::string not_written{"{file} cannot be written"};      ///< a file that cannot be written
    std::string not_written_why{"{file} cannot be written: {reason}"}; ///< and why
    std::string no_compile{
        "the file does not compile"
    }; ///< Lua that does not compile, no more known
    std::string no_copy{"the Workbench copy of {brain} cannot be made"}; ///< a copy not made
    std::string not_copied{"{file} cannot be copied to the Workbench"};  ///< a file not copied
};

/// Lists the files of a brain's folder the editor shows.
///
/// Regular files at any depth, by their paths in the folder with `/`
/// separators, in byte order. A symbolic link is never followed, and a file
/// or a folder whose name starts with `.` is left out, as the installer's
/// own record is. No more than brain_lab_editor_most_files are listed.
///
/// @param folder the brain's folder
/// @param[out] error a sentence when the folder cannot be listed; empty otherwise
/// @param words the sentences, in the language shown
/// @return the files
[[nodiscard]] std::vector<std::string> brain_lab_folder_files(
    const std::filesystem::path& folder,
    std::string& error,
    const BrainLabFileWords& words = BrainLabFileWords{}
);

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
    /// The blocks of a Lua file's text that fold, by their first line;
    /// none for other files.
    std::vector<LuaFold> folds{};
    /// The first lines of the blocks folded, ascending; each is the first
    /// line of one of `folds`.
    std::vector<std::size_t> folded{};
    /// Where the words the last find found start; none since the text or
    /// the find words changed.
    std::optional<oa::ui::kit::AreaPlace> found{};
    std::size_t found_bytes{}; ///< the bytes of the words found
};

/// Tells whether a buffer's text differs from the file's as it was read or saved.
///
/// @param buffer the buffer
/// @return true while it has changes not saved
[[nodiscard]] bool brain_lab_changed(const BrainLabBuffer& buffer);

/// Finds a buffer's blocks again after its text changed, and keeps folded
/// each folded block that is still there: one whose first line kept its
/// place before or after the lines that changed, or, among the lines that
/// changed, a line of the same words nearest the place it had. A block
/// gone, or a line that no longer opens one, unfolds.
///
/// @param[in,out] buffer the buffer, its text already changed
/// @param before its lines before the change
void brain_lab_refold(BrainLabBuffer& buffer, std::span<const std::string> before);

/// Returns the block that opens on a line of a buffer.
///
/// @param buffer the buffer
/// @param line the line, from 0
/// @return the block, or null when none opens there
[[nodiscard]] const LuaFold* brain_lab_fold_at(const BrainLabBuffer& buffer, std::size_t line);

/// Tells whether the block that opens on a line is folded.
///
/// @param buffer the buffer
/// @param line the line, from 0
/// @return true when it is
[[nodiscard]] bool brain_lab_folded(const BrainLabBuffer& buffer, std::size_t line) noexcept;

/// Tells whether a line is hidden inside a folded block.
///
/// @param buffer the buffer
/// @param line the line, from 0
/// @return true when a folded block hides it
[[nodiscard]] bool brain_lab_hidden(const BrainLabBuffer& buffer, std::size_t line) noexcept;

/// Returns the shown line that stands for a line: the line itself while it
/// shows, else the first line of the outermost folded block hiding it.
///
/// @param buffer the buffer
/// @param line the line, from 0
/// @return the shown line
[[nodiscard]] std::size_t brain_lab_shown_line(const BrainLabBuffer& buffer, std::size_t line);

/// Steps from a shown line over a count of shown lines, held to the text's
/// first and last shown lines.
///
/// @param buffer the buffer
/// @param line a shown line, from 0
/// @param count how many shown lines to step
/// @param forward true toward the end
/// @return the shown line reached
[[nodiscard]] std::size_t brain_lab_step_shown(
    const BrainLabBuffer& buffer, std::size_t line, std::size_t count, bool forward
);

/// Returns the lines a buffer shows from its top, in order, folded blocks
/// shown as their first lines.
///
/// @param buffer the buffer; `area.top` is its first shown line
/// @param rows the most lines returned
/// @return the lines, from 0
[[nodiscard]] std::vector<std::size_t>
brain_lab_shown_lines(const BrainLabBuffer& buffer, std::size_t rows);

/// Counts the lines a buffer shows, folded blocks counted as one line.
///
/// @param buffer the buffer
/// @return the shown lines
[[nodiscard]] std::size_t brain_lab_shown_count(const BrainLabBuffer& buffer);

/// Returns a shown line's place among the shown lines, from 0.
///
/// @param buffer the buffer
/// @param line a line, from 0; a hidden one counts as the line that shows for it
/// @return how many shown lines come before it
[[nodiscard]] std::size_t brain_lab_shown_index(const BrainLabBuffer& buffer, std::size_t line);

/// Folds the innermost block holding a line that is not folded yet. A
/// caret the fold hides goes to the block's first line.
///
/// @param[in,out] buffer the buffer
/// @param line the line, from 0
/// @return true when a block folded
bool brain_lab_fold(BrainLabBuffer& buffer, std::size_t line);

/// Unfolds the folded block that opens on a line.
///
/// @param[in,out] buffer the buffer
/// @param line the line, from 0
/// @return true when a block unfolded
bool brain_lab_unfold(BrainLabBuffer& buffer, std::size_t line);

/// Unfolds every block of a buffer.
///
/// @param[in,out] buffer the buffer
/// @return true when one was folded
bool brain_lab_unfold_all(BrainLabBuffer& buffer);

/// Unfolds every folded block that hides a line, so that it shows.
///
/// @param[in,out] buffer the buffer
/// @param line the line, from 0
/// @return true when a block unfolded
bool brain_lab_reveal(BrainLabBuffer& buffer, std::size_t line);

/// Scrolls a buffer so that the caret's line is among the lines shown,
/// counting a folded block as one line.
///
/// @param[in,out] buffer the buffer; its `area.top` changes
/// @param rows how many lines show; 0 leaves it
void brain_lab_show_caret(BrainLabBuffer& buffer, std::size_t rows);

/// Puts a line near the middle of the lines shown, unfolding what hides it.
///
/// @param[in,out] buffer the buffer
/// @param line the line, from 0
/// @param rows how many lines show
void brain_lab_centre_line(BrainLabBuffer& buffer, std::size_t line, std::size_t rows);

/// Scrolls a buffer's lines by shown lines, no further than its first line
/// at the top and its last shown line at the bottom.
///
/// @param[in,out] buffer the buffer; its `area.top` changes
/// @param up how many shown lines toward the start; negative toward the end
/// @param rows how many lines show
void brain_lab_scroll_lines(BrainLabBuffer& buffer, int64_t up, std::size_t rows);

/// Reads a file of a folder into a buffer.
///
/// @param folder the brain's folder
/// @param path the file's path in it, with `/` separators
/// @param[out] error a sentence when it cannot be read: missing, not text,
///     longer than brain_lab_editor_file_bytes, or not UTF-8
/// @param words the sentences, in the language shown
/// @return the buffer, with the caret at its start, or none
[[nodiscard]] std::optional<BrainLabBuffer> brain_lab_read_buffer(
    const std::filesystem::path& folder,
    std::string_view path,
    std::string& error,
    const BrainLabFileWords& words = BrainLabFileWords{}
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
/// @param words the sentences, in the language shown
/// @return saved, mistake or unwritten
BrainLabSaved brain_lab_save_buffer(
    const std::filesystem::path& folder,
    BrainLabBuffer& buffer,
    std::string& error,
    const BrainLabFileWords& words = BrainLabFileWords{}
);

/// Checks a Lua file's syntax as a seat would load it, running nothing.
///
/// @param path the file's path in its folder, as a traceback names it
/// @param text its text
/// @param[out] line the line of the first mistake, from 1, or 0
/// @param[out] mistake what is wrong, without the file and the line
/// @param words the sentences, in the language shown
/// @return true when it compiles
bool brain_lab_check_lua(
    std::string_view path,
    std::string_view text,
    int32_t& line,
    std::string& mistake,
    const BrainLabFileWords& words = BrainLabFileWords{}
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
/// id`; the installer's record and the other `.` files are not. When
/// `package_files` is set, those files are written instead, which is how a
/// new copy of an installed classic whose files are not this build's is
/// made from the Classic that travels with the game. The copy is made in
/// a folder beside it, which then takes its name. A copy already there is
/// kept as it is, with the changes made to it.
///
/// @param brains_folder the folder of installed brains
/// @param id the brain's id, its folder's name
/// @param[out] made true when the copy was made now
/// @param[out] error a sentence when there is no copy
/// @param words the sentences, in the language shown
/// @param package_files the files to write, or null to copy the folder
/// @return the copy's folder, or none
[[nodiscard]] std::optional<std::filesystem::path> brain_lab_workbench_copy(
    const std::filesystem::path& brains_folder,
    std::string_view id,
    bool& made,
    std::string& error,
    const BrainLabFileWords& words = BrainLabFileWords{},
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>* package_files = nullptr
);

/// Brain Lab's editor: one brain's folder and the files opened in it.
struct BrainLabEditor {
    /// The sentences its file work says what went wrong in, in the language shown.
    BrainLabFileWords words{};
    bool shown{};                          ///< the editor shows
    std::filesystem::path folder{};        ///< the brain's folder
    std::string id{};                      ///< the brain's id: the folder's name
    std::vector<std::string> files{};      ///< the folder's files
    std::vector<BrainLabBuffer> buffers{}; ///< the files opened, in the order opened
    std::size_t current{};                 ///< the buffer shown, when there is one
    std::size_t files_skip{};              ///< the file list's rows scrolled out above its top
    std::string find{};                    ///< the words the find field holds
    /// The text takes the keys: a press in it gives them, Escape gives them
    /// back to the match. While neither the text nor the find field takes
    /// them, Brain Lab's own keys reach the match.
    bool focused{};
    bool find_focused{};         ///< the find field takes the keys
    std::string status{};        ///< the status line: the last save, a mistake or a change
    bool status_mistake{};       ///< the status tells of a mistake
    BrainLabFolderStamp stamp{}; ///< the folder as the editor last looked at it
    /// The rows the panel has for the text: the errors and pauses listed
    /// over it take some (brain_lab_text_rows), and the page keys move and
    /// the scroll keeps the caret among the rest.
    std::size_t rows{};
    /// The brain.debug.pause calls that stopped the match last, listed over
    /// the text until the match moves on.
    std::vector<BrainLabPause> pauses{};
    uint32_t pauses_dropped{}; ///< the calls of those turns left out of `pauses`
    /// The errors that suspended seats' brains (Stop on errors), listed over
    /// the text with their tracebacks until a choice is made for each seat.
    std::vector<BrainLabSuspend> errors{};
    /// The error the choices act on: its index in `errors`.
    std::size_t error_chosen{};
    /// The caret's line goes to the middle of the lines once the panel has
    /// laid them out (brain_lab_centre_caret).
    bool centre_due{};
    uint64_t revision{}; ///< changes whenever what the editor shows does
};

/// The most rows the pauses take over the editor's text; with more pauses,
/// the last says how many more there are.
inline constexpr std::size_t brain_lab_pause_rows = 4;
/// The most rows the list over the editor's text takes while it holds an
/// error, whose traceback takes rows of its own.
inline constexpr std::size_t brain_lab_error_rows = 8;

/// What a row listed over the editor's text is.
enum class BrainLabListedKind : uint8_t {
    error,     ///< an error that suspended a seat's brain (BrainLabEditor::errors)
    traceback, ///< a line of that error's traceback that names a place
    pause,     ///< a brain.debug.pause call (BrainLabEditor::pauses)
};

/// One row listed over the editor's text.
struct BrainLabListed {
    BrainLabListedKind kind{}; ///< what it is
    std::size_t index{};       ///< its error's or its pause's index in its list
    uint8_t seat{};            ///< the engine player index
    /// The file the row names, as the package names it; `?` or empty when
    /// it names none.
    std::string path{};
    int32_t line{};     ///< the line it names, from 1; 0 for none
    std::string text{}; ///< an error's or a pause's message, or the traceback line

    /// Tells whether two are the same.
    ///
    /// @return true when every field is
    bool operator==(const BrainLabListed&) const = default;
};

/// Returns the rows listed over the editor's text: each error, followed by
/// the lines of its traceback that name a place in a Lua file, then each
/// pause.
///
/// @param editor the editor
/// @return the rows, top to bottom
[[nodiscard]] std::vector<BrainLabListed> brain_lab_listed(const BrainLabEditor& editor);

/// Returns the rows the list takes over the editor's text: one a listed
/// row, and one more when pauses were left out, up to brain_lab_pause_rows,
/// or brain_lab_error_rows while it holds an error, and never more than half
/// the rows.
///
/// @param editor the editor
/// @return the rows
[[nodiscard]] std::size_t brain_lab_listed_rows_shown(const BrainLabEditor& editor);

/// Returns the rows the editor's text shows: its rows less the list's.
///
/// @param editor the editor
/// @return the rows
[[nodiscard]] std::size_t brain_lab_text_rows(const BrainLabEditor& editor);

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

/// Finds the editor's find words in the shown buffer from the caret, puts
/// the caret on them and marks them, unfolds the blocks that hide them and
/// scrolls them into view.
///
/// @param[in,out] editor the editor
/// @param forward true for the next place, false for the one before
/// @return true when the words were found
bool brain_lab_find(BrainLabEditor& editor, bool forward);

/// Puts the caret's line of the file shown near the middle of the lines,
/// unfolding what hides it. While the panel has not laid the lines out
/// (no rows yet), it is done once the panel has (`centre_due`).
///
/// @param[in,out] editor the editor
void brain_lab_centre_caret(BrainLabEditor& editor);

/// A key handed to the editor, as the app reads it from the keyboard.
enum class BrainLabKey : uint8_t {
    typed,          ///< a plain key, whose text comes as text
    escape,         ///< Escape
    enter,          ///< Enter
    tab,            ///< Tab
    backspace,      ///< Backspace
    delete_forward, ///< Delete
    left,           ///< the left arrow
    right,          ///< the right arrow
    up,             ///< the up arrow
    down,           ///< the down arrow
    home,           ///< Home
    end,            ///< End
    page_up,        ///< Page Up
    page_down,      ///< Page Down
    text_start,     ///< Ctrl+Home (Cmd+Home on a Mac)
    text_end,       ///< Ctrl+End
    save,           ///< Ctrl+S
    find,           ///< Ctrl+F
    find_again,     ///< F3; with Shift, backward
    paste,          ///< Ctrl+V
    fold,           ///< the key that folds the block at the caret (watch.lab-fold)
    unfold,         ///< the key that unfolds it (watch.lab-unfold)
    unfold_all,     ///< the key that unfolds every block (watch.lab-unfold-all)
    passed,         ///< a function key, an Alt chord or another command key
};

/// What the editor made of a key.
enum class BrainLabKeyAnswer : uint8_t {
    passed, ///< the key is not the editor's: it goes on to the match
    taken,  ///< the editor took it
    save,   ///< the editor took it: the app saves the file shown
    paste,  ///< the editor took it: the app pastes its clipboard (brain_lab_paste)
};

/// Hands a key to the editor.
///
/// While neither its text nor its find field takes the keys, every key
/// passes, so that Brain Lab's own keys (E, R and the rest) reach the
/// match; the fold keys still act on the file shown. While the text takes
/// the keys, the editing keys edit it, Enter keeps the indent, Tab types
/// spaces, Ctrl+F gives the keys to the find field, F3 finds again,
/// Escape gives the keys back, the fold keys fold and unfold, and a plain
/// key is taken (its text comes through brain_lab_type). The arrows and
/// the page keys step over a folded block as over one line; an edit that
/// would reach into a folded block, or leaves the caret in one, unfolds
/// it. While the find field takes the keys, Enter and F3 find, Backspace
/// takes a character back, and Escape gives the keys back. Function keys,
/// Alt chords and command keys the editor has no use for pass.
///
/// @param[in,out] editor the editor
/// @param key the key
/// @param shift Shift is held
/// @return what the editor made of it
BrainLabKeyAnswer brain_lab_take_key(BrainLabEditor& editor, BrainLabKey key, bool shift);

/// Takes typed text into the text or the find field, whichever takes the
/// keys.
///
/// @param[in,out] editor the editor
/// @param utf8 the typed text
/// @return true when one of them takes the keys
bool brain_lab_type(BrainLabEditor& editor, std::string_view utf8);

/// Pastes text at the caret of the file shown: its line breaks break the
/// line, and each tab is spaces.
///
/// @param[in,out] editor the editor
/// @param utf8 the pasted text
/// @return true when the text was pasted
bool brain_lab_paste(BrainLabEditor& editor, std::string_view utf8);

} // namespace oa::app
