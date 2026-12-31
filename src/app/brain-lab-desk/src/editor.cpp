// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's editor over a windowed match (brain_lab/editor.hpp). It opens
// on a seat's brain: the folder a folder seat plays from, or, for an
// installed brain, its copy in Brains/Workbench/<id>, which this setup's
// seats of that brain play from from then on, so the installed brain stays
// as it is. The editor opens with the keys left to the match, so Brain
// Lab's own keys (E, R and the rest) still act; a press in its lines gives
// them the keys. While they have them, typing and the editing keys go to
// them, Ctrl+S (Cmd+S) saves and checks the file's syntax, Ctrl+F finds,
// F3 finds again, the fold keys fold and unfold, and Escape gives the keys
// back to the match. The running match goes on with the code it was
// started with.

#include "oa/app/brain_lab_desk.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab/editor.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text_area.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace kit = oa::ui::kit;

constexpr std::string_view kNoBrainSeat = "No seat plays a brain.";
constexpr std::string_view kEditingCopy = "Editing the Workbench copy of {brain}.";
constexpr std::string_view kSaved = "Saved {file}.";
/// A traceback's place that names no one file of the brain's folder.
constexpr std::string_view kNoSuchSource = "{file} at line {line} is not one of this brain's files";

/// Returns one of the interface's words in the language shown.
///
/// @param english the word, in English
/// @return its translation, or the English
std::string lab_word(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
}

/// Returns the sentences the editor's file work says what went wrong in,
/// in the language shown: each of BrainLabFileWords' English sentences
/// looked up.
///
/// @return the sentences
BrainLabFileWords file_words() {
    BrainLabFileWords words;
    for (std::string* sentence :
         {&words.not_folder,
          &words.not_listed,
          &words.not_text,
          &words.not_read,
          &words.too_long,
          &words.not_utf8,
          &words.not_written,
          &words.not_written_why,
          &words.no_compile,
          &words.no_copy,
          &words.not_copied})
        *sentence = lab_word(*sentence);
    return words;
}

/// Returns a text with a mark such as `{file}` replaced by a value.
///
/// @param text the text
/// @param mark the mark
/// @param value what takes its place
/// @return the text with the value in it
std::string filled(std::string text, std::string_view mark, std::string_view value) {
    const std::size_t at = text.find(mark);
    if (at != std::string::npos)
        text.replace(at, mark.size(), value);
    return text;
}

/// Tells whether a key is pressed with the command modifier: Ctrl, or Cmd
/// on a Mac.
///
/// @param modifiers the modifiers held
/// @return true when one is
bool command_held(uint16_t modifiers) noexcept {
    return (modifiers & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
}

/// Returns the editor's key an SDL key is.
///
/// @param sdl_key the key
/// @param modifiers the modifiers held
/// @return the key: passed for a function key, an Alt chord or a command
///     key the editor has no use for, and typed for any other plain key
BrainLabKey key_of(uint32_t sdl_key, uint16_t modifiers) noexcept {
    if (command_held(modifiers)) {
        switch (sdl_key) {
        case SDLK_S:
            return BrainLabKey::save;
        case SDLK_F:
            return BrainLabKey::find;
        case SDLK_V:
            return BrainLabKey::paste;
        case SDLK_HOME:
            return BrainLabKey::text_start;
        case SDLK_END:
            return BrainLabKey::text_end;
        default:
            return BrainLabKey::passed;
        }
    }
    if (sdl_key == SDLK_ESCAPE)
        return BrainLabKey::escape;
    if (sdl_key == SDLK_F3)
        return BrainLabKey::find_again;
    // The other function keys and Alt chords stay the match's.
    if ((sdl_key >= SDLK_F1 && sdl_key <= SDLK_F12) || (modifiers & SDL_KMOD_ALT) != 0)
        return BrainLabKey::passed;
    switch (sdl_key) {
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return BrainLabKey::enter;
    case SDLK_TAB:
        return BrainLabKey::tab;
    case SDLK_BACKSPACE:
        return BrainLabKey::backspace;
    case SDLK_DELETE:
        return BrainLabKey::delete_forward;
    case SDLK_LEFT:
        return BrainLabKey::left;
    case SDLK_RIGHT:
        return BrainLabKey::right;
    case SDLK_UP:
        return BrainLabKey::up;
    case SDLK_DOWN:
        return BrainLabKey::down;
    case SDLK_HOME:
        return BrainLabKey::home;
    case SDLK_END:
        return BrainLabKey::end;
    case SDLK_PAGEUP:
        return BrainLabKey::page_up;
    case SDLK_PAGEDOWN:
        return BrainLabKey::page_down;
    default:
        return BrainLabKey::typed;
    }
}

} // namespace

bool BrainLabDesk::open_editor(int32_t seat) {
    if (!running())
        return false;
    const auto count = static_cast<int32_t>(state_.setup.seats.size());
    const auto plays_brain = [&](int32_t which) {
        return which >= 0 && which < count &&
               !brain_lab_seat_builtin(state_.setup.seats[static_cast<std::size_t>(which)].brain);
    };
    // The seat asked for, else the seat whose view shows, else the first
    // seat a brain plays.
    int32_t chosen = seat;
    if (!plays_brain(chosen))
        chosen = viewed();
    for (int32_t which = 0; which < count && !plays_brain(chosen); ++which)
        chosen = which;
    if (!plays_brain(chosen)) {
        state_.run_refusal = lab_word(kNoBrainSeat);
        return false;
    }
    const std::string brain = state_.setup.seats[static_cast<std::size_t>(chosen)].brain;
    std::filesystem::path folder;
    std::string note;
    std::string error;
    if (brain_lab_seat_folder(brain)) {
        folder = oa::platform::path_from_utf8(brain);
    } else {
        // An installed brain is edited in its Workbench copy, which this
        // setup's seats of that brain play from from now on.
        bool made = false;
        const std::filesystem::path brains = hooks_.brains_folder(hooks_.context);
        // The game may have a new copy made from other files than the
        // folder's. A copy already there is kept, as its own files.
        std::optional<std::vector<std::pair<std::string, std::vector<uint8_t>>>> files;
        if (hooks_.copy_files != nullptr)
            files = hooks_.copy_files(hooks_.context, brain);
        const std::optional<std::filesystem::path> copy = brain_lab_workbench_copy(
            brains, brain, made, error, file_words(), files ? &*files : nullptr
        );
        if (!copy) {
            state_.run_refusal = error;
            return false;
        }
        folder = *copy;
        // A copy made now holds the code those seats play: its changes
        // offer a reload. A copy that was there may differ from it at once.
        const std::string copied = oa::platform::path_to_utf8(*copy);
        const BrainLabFolderStamp stamp =
            made ? brain_lab_folder_stamp(*copy) : BrainLabFolderStamp{};
        for (std::size_t one = 0; one < state_.setup.seats.size(); ++one) {
            if (state_.setup.seats[one].brain != brain)
                continue;
            state_.setup.seats[one].brain = copied;
            if (one < state_.seated_stamps.size())
                state_.seated_stamps[one] = stamp;
        }
        note = filled(lab_word(kEditingCopy), "{brain}", brain);
    }
    state_.editor.words = file_words();
    if (!brain_lab_open_folder(state_.editor, folder, error)) {
        state_.run_refusal = error;
        return false;
    }
    BrainLabEditor& editor = state_.editor;
    editor.shown = true;
    // The keys stay with the match until a press in the lines takes them.
    editor.focused = false;
    editor.find_focused = false;
    if (!note.empty())
        editor.status = note;
    state_.panels_shown = true;
    state_.run_to_focused = false;
    state_.run_refusal.clear();
    ++editor.revision;
    return true;
}

void BrainLabDesk::close_editor() {
    BrainLabEditor& editor = state_.editor;
    editor.shown = false;
    editor.focused = false;
    editor.find_focused = false;
    ++editor.revision;
}

bool BrainLabDesk::editor_shown() const noexcept {
    return running() && state_.editor.shown;
}

bool BrainLabDesk::open_file(std::string_view path, int32_t line) {
    if (!editor_shown())
        return false;
    BrainLabEditor& editor = state_.editor;
    std::string error;
    if (!brain_lab_open_file(editor, path, error)) {
        editor.status = error;
        editor.status_mistake = true;
        ++editor.revision;
        return false;
    }
    BrainLabBuffer* buffer = brain_lab_current(editor);
    if (buffer != nullptr && line > 0) {
        // The line goes near the middle of the lines shown, out of any
        // folded block.
        kit::area_place(buffer->area, {static_cast<std::size_t>(line - 1), 0});
        brain_lab_centre_caret(editor);
    }
    ++editor.revision;
    return true;
}

bool BrainLabDesk::open_source(uint8_t seat, std::string_view path, int32_t line) {
    if (!running() || seat >= state_.setup.seats.size() ||
        brain_lab_seat_builtin(state_.setup.seats[seat].brain))
        return false;
    if (!open_editor(seat))
        return false;
    BrainLabEditor& editor = state_.editor;
    // The path as named, else the one file whose path ends with it: Lua
    // shortens a long one from its start.
    std::string found;
    std::size_t endings = 0;
    for (const std::string& file : editor.files) {
        if (file == path) {
            found = file;
            endings = 1;
            break;
        }
        if (file.size() > path.size() &&
            file.compare(file.size() - path.size(), path.size(), path) == 0) {
            found = file;
            ++endings;
        }
    }
    if (endings != 1) {
        editor.status =
            filled(filled(lab_word(kNoSuchSource), "{file}", path), "{line}", std::to_string(line));
        editor.status_mistake = true;
        ++editor.revision;
        return false;
    }
    return open_file(found, line);
}

BrainLabSaved BrainLabDesk::save_editor() {
    BrainLabEditor& editor = state_.editor;
    BrainLabBuffer* buffer = brain_lab_current(editor);
    if (buffer == nullptr)
        return BrainLabSaved::unwritten;
    std::string error;
    const BrainLabSaved saved = brain_lab_save_buffer(editor.folder, *buffer, error, editor.words);
    // The editor's own save is not a change made in another editor, and it
    // offers its seats a reload at once.
    editor.stamp = brain_lab_folder_stamp(editor.folder);
    watch_folders(true);
    switch (saved) {
    case BrainLabSaved::unwritten:
        editor.status = error;
        editor.status_mistake = true;
        break;
    case BrainLabSaved::mistake: {
        editor.status =
            buffer->path + ":" + std::to_string(buffer->mistake_line) + ": " + buffer->mistake;
        editor.status_mistake = true;
        // The marked line comes into view, out of any folded block; the
        // caret stays where it was.
        const std::size_t marked =
            buffer->mistake_line > 0 ? static_cast<std::size_t>(buffer->mistake_line - 1) : 0;
        const std::size_t rows = brain_lab_text_rows(editor);
        const std::size_t top = brain_lab_shown_index(*buffer, buffer->area.top);
        const std::size_t at = brain_lab_shown_index(*buffer, marked);
        if (brain_lab_hidden(*buffer, marked) || at < top || at >= top + rows)
            brain_lab_centre_line(*buffer, marked, rows);
        break;
    }
    case BrainLabSaved::saved:
        editor.status = filled(lab_word(kSaved), "{file}", buffer->path);
        editor.status_mistake = false;
        break;
    }
    ++editor.revision;
    return saved;
}

bool BrainLabDesk::editor_key(uint32_t sdl_key, uint16_t modifiers) {
    if (!editor_shown())
        return false;
    BrainLabEditor& editor = state_.editor;
    // The fold keys are the key registry's, as the player bound them.
    BrainLabKey key = key_of(sdl_key, modifiers);
    if (hooks_.key_means(hooks_.context, "watch.lab-fold", sdl_key, modifiers))
        key = BrainLabKey::fold;
    else if (hooks_.key_means(hooks_.context, "watch.lab-unfold", sdl_key, modifiers))
        key = BrainLabKey::unfold;
    else if (hooks_.key_means(hooks_.context, "watch.lab-unfold-all", sdl_key, modifiers))
        key = BrainLabKey::unfold_all;
    // A fold key while the match has the keys reaches it as its action.
    if ((key == BrainLabKey::fold || key == BrainLabKey::unfold ||
         key == BrainLabKey::unfold_all) &&
        !editor.focused && !editor.find_focused)
        return false;
    const bool shift = (modifiers & SDL_KMOD_SHIFT) != 0;
    switch (brain_lab_take_key(editor, key, shift)) {
    case BrainLabKeyAnswer::passed:
        return false;
    case BrainLabKeyAnswer::taken:
        break;
    case BrainLabKeyAnswer::save:
        std::ignore = save_editor();
        break;
    case BrainLabKeyAnswer::paste: {
        char* clipboard = SDL_GetClipboardText();
        const std::string pasted = clipboard != nullptr ? clipboard : "";
        SDL_free(clipboard);
        std::ignore = brain_lab_paste(editor, pasted);
        break;
    }
    }
    ++editor.revision;
    return true;
}

bool BrainLabDesk::editor_text(std::string_view utf8) {
    if (!editor_shown())
        return false;
    return brain_lab_type(state_.editor, utf8);
}

} // namespace oa::app
