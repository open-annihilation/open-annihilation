// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's editor over a windowed match (brain_lab_editor.hpp). It opens
// on a seat's brain: the folder a folder seat plays from, or, for an
// installed brain, its copy in Brains/Workbench/<id>, which this setup's
// seats of that brain play from from then on, so the installed brain stays
// as it is. While its lines take the keys, typing and the editing keys go
// to them, Ctrl+S (Cmd+S) saves and checks the file's syntax, Ctrl+F finds,
// F3 finds again and Escape gives the keys back to the match. The running
// match goes on with the code it was started with.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_seats.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/classic.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text_area.hpp"
#include "brain_lab_state.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

namespace kit = oa::ui::kit;

constexpr std::string_view kNoBrainSeat = "No seat plays a brain.";
constexpr std::string_view kEditingCopy = "Editing the Workbench copy of {brain}.";
constexpr std::string_view kSaved = "Saved {file}.";

/// Returns one of the interface's words in the language shown.
///
/// @param english the word, in English
/// @return its translation, or the English
std::string lab_word(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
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

/// Returns the kit's editing key an SDL key is, for a text area.
///
/// @param sdl_key the key
/// @return the key, or none for a key that does not edit
std::optional<kit::Key> editing_key(uint32_t sdl_key) noexcept {
    switch (sdl_key) {
    case SDLK_BACKSPACE:
        return kit::Key::backspace;
    case SDLK_DELETE:
        return kit::Key::delete_forward;
    case SDLK_LEFT:
        return kit::Key::left;
    case SDLK_RIGHT:
        return kit::Key::right;
    case SDLK_UP:
        return kit::Key::up;
    case SDLK_DOWN:
        return kit::Key::down;
    case SDLK_HOME:
        return kit::Key::home;
    case SDLK_END:
        return kit::Key::end;
    case SDLK_PAGEUP:
        return kit::Key::page_up;
    case SDLK_PAGEDOWN:
        return kit::Key::page_down;
    default:
        return std::nullopt;
    }
}

/// Tells whether an SDL key is one of the function keys, which stay the
/// match's while the editor takes the keys.
///
/// @param sdl_key the key
/// @return true for F1 to F12
bool function_key(uint32_t sdl_key) noexcept {
    return sdl_key >= SDLK_F1 && sdl_key <= SDLK_F12;
}

} // namespace

bool Runtime::open_brain_lab_editor(int32_t seat) {
    if (!brain_lab_running())
        return false;
    BrainLabState& state = *brain_lab_;
    const auto count = static_cast<int32_t>(state.setup.seats.size());
    const auto plays_brain = [&](int32_t which) {
        return which >= 0 && which < count &&
               !brain_lab_seat_builtin(state.setup.seats[static_cast<std::size_t>(which)].brain);
    };
    // The seat asked for, else the seat whose view shows, else the first
    // seat a brain plays.
    int32_t chosen = seat;
    if (!plays_brain(chosen))
        chosen = brain_lab_viewed();
    for (int32_t which = 0; which < count && !plays_brain(chosen); ++which)
        chosen = which;
    if (!plays_brain(chosen)) {
        state.run_refusal = lab_word(kNoBrainSeat);
        return false;
    }
    const std::string brain = state.setup.seats[static_cast<std::size_t>(chosen)].brain;
    std::filesystem::path folder;
    std::string note;
    std::string error;
    if (brain_lab_seat_folder(brain)) {
        folder = oa::platform::path_from_utf8(brain);
    } else {
        // An installed brain is edited in its Workbench copy, which this
        // setup's seats of that brain play from from now on.
        bool made = false;
        const std::optional<std::filesystem::path> copy = brain_lab_workbench_copy(
            user_folder() / std::string(brains_folder_name), brain, made, error
        );
        if (!copy) {
            state.run_refusal = error;
            return false;
        }
        folder = *copy;
        // A copy made now holds the code those seats play: its changes
        // offer a reload. A copy that was there may differ from it at once.
        const std::string copied = oa::platform::path_to_utf8(*copy);
        const BrainLabFolderStamp stamp =
            made ? brain_lab_folder_stamp(*copy) : BrainLabFolderStamp{};
        for (std::size_t one = 0; one < state.setup.seats.size(); ++one) {
            if (state.setup.seats[one].brain != brain)
                continue;
            state.setup.seats[one].brain = copied;
            if (one < state.seated_stamps.size())
                state.seated_stamps[one] = stamp;
        }
        note = filled(lab_word(kEditingCopy), "{brain}", brain);
    }
    if (!brain_lab_open_folder(state.editor, folder, error)) {
        state.run_refusal = error;
        return false;
    }
    BrainLabEditor& editor = state.editor;
    editor.shown = true;
    editor.focused = true;
    editor.find_focused = false;
    if (!note.empty())
        editor.status = note;
    state.panels_shown = true;
    state.run_to_focused = false;
    state.run_refusal.clear();
    ++editor.revision;
    return true;
}

void Runtime::close_brain_lab_editor() {
    if (brain_lab_ == nullptr)
        return;
    BrainLabEditor& editor = brain_lab_->editor;
    editor.shown = false;
    editor.focused = false;
    editor.find_focused = false;
    ++editor.revision;
}

bool Runtime::brain_lab_classic_copy(const std::filesystem::path& folder) const {
    const std::filesystem::path brains = user_folder() / std::string(brains_folder_name);
    const std::filesystem::path workbench =
        brains / std::string(oa::data::brain_library::workbench_folder_name);
    if (folder.parent_path().lexically_normal() != workbench.lexically_normal())
        return false;
    // The installed brain the copy was made from is Classic by its files,
    // which the copy's own files may no longer be.
    try {
        std::string error;
        const std::optional<InstalledBrain> installed =
            read_installed_brain(brains, oa::platform::path_to_utf8(folder.filename()), error);
        if (!installed)
            return false;
        std::vector<oa::sim::brains::PackageFile> files;
        files.reserve(installed->files.size());
        for (const auto& [path, bytes] : installed->files)
            files.push_back({path, bytes});
        return oa::sim::brains::package_is_classic(files);
    } catch (const std::exception&) {
        return false;
    }
}

bool Runtime::brain_lab_editor_shown() const noexcept {
    return brain_lab_running() && brain_lab_->editor.shown;
}

bool Runtime::open_brain_lab_file(std::string_view path, int32_t line) {
    if (!brain_lab_editor_shown())
        return false;
    BrainLabEditor& editor = brain_lab_->editor;
    std::string error;
    if (!brain_lab_open_file(editor, path, error)) {
        editor.status = error;
        editor.status_mistake = true;
        ++editor.revision;
        return false;
    }
    BrainLabBuffer* buffer = brain_lab_current(editor);
    if (buffer != nullptr && line > 0) {
        kit::area_place(buffer->area, {static_cast<std::size_t>(line - 1), 0});
        // The line goes near the middle of the lines shown.
        const std::size_t rows = editor.rows;
        buffer->area.top =
            buffer->area.caret.line > rows / 2 ? buffer->area.caret.line - rows / 2 : 0;
        kit::area_show(buffer->area, rows);
    }
    ++editor.revision;
    return true;
}

bool Runtime::open_brain_lab_source(uint8_t seat, std::string_view path, int32_t line) {
    if (!brain_lab_running() || seat >= brain_lab_->setup.seats.size() ||
        brain_lab_seat_builtin(brain_lab_->setup.seats[seat].brain))
        return false;
    if (!open_brain_lab_editor(seat))
        return false;
    BrainLabEditor& editor = brain_lab_->editor;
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
        editor.status = std::string(path) + ":" + std::to_string(line);
        editor.status_mistake = true;
        ++editor.revision;
        return false;
    }
    return open_brain_lab_file(found, line);
}

BrainLabSaved Runtime::save_brain_lab_editor() {
    BrainLabEditor& editor = brain_lab_state().editor;
    BrainLabBuffer* buffer = brain_lab_current(editor);
    if (buffer == nullptr)
        return BrainLabSaved::unwritten;
    std::string error;
    const BrainLabSaved saved = brain_lab_save_buffer(editor.folder, *buffer, error);
    // The editor's own save is not a change made in another editor, and it
    // offers its seats a reload at once.
    editor.stamp = brain_lab_folder_stamp(editor.folder);
    watch_brain_lab_folders(true);
    switch (saved) {
    case BrainLabSaved::unwritten:
        editor.status = error;
        editor.status_mistake = true;
        break;
    case BrainLabSaved::mistake: {
        editor.status =
            buffer->path + ":" + std::to_string(buffer->mistake_line) + ": " + buffer->mistake;
        editor.status_mistake = true;
        // The marked line comes into view; the caret stays where it was.
        const std::size_t marked =
            buffer->mistake_line > 0 ? static_cast<std::size_t>(buffer->mistake_line - 1) : 0;
        if (editor.rows > 0 &&
            (marked < buffer->area.top || marked >= buffer->area.top + editor.rows))
            buffer->area.top = marked > editor.rows / 2 ? marked - editor.rows / 2 : 0;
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

bool Runtime::brain_lab_editor_key(uint32_t sdl_key, uint16_t modifiers) {
    if (!brain_lab_editor_shown())
        return false;
    BrainLabEditor& editor = brain_lab_->editor;
    const bool shift = (modifiers & SDL_KMOD_SHIFT) != 0;
    if (editor.find_focused) {
        if (sdl_key == SDLK_ESCAPE) {
            editor.find_focused = false;
        } else if (sdl_key == SDLK_RETURN || sdl_key == SDLK_KP_ENTER || sdl_key == SDLK_F3) {
            std::ignore = brain_lab_find(editor, !shift);
        } else if (sdl_key == SDLK_BACKSPACE) {
            kit::TextField field{editor.find, editor.find.size()};
            std::ignore = kit::edit_text(field, kit::Key::backspace);
            editor.find = std::move(field.text);
        } else if (command_held(modifiers) || function_key(sdl_key)) {
            return false;
        }
        ++editor.revision;
        return true;
    }
    if (!editor.focused)
        return false;
    BrainLabBuffer* buffer = brain_lab_current(editor);
    const std::size_t page = editor.rows > 1 ? editor.rows - 1 : 1;
    if (command_held(modifiers)) {
        if (sdl_key == SDLK_S) {
            std::ignore = save_brain_lab_editor();
        } else if (sdl_key == SDLK_F) {
            editor.focused = false;
            editor.find_focused = true;
        } else if (sdl_key == SDLK_V && buffer != nullptr) {
            char* clipboard = SDL_GetClipboardText();
            const std::string pasted = clipboard != nullptr ? clipboard : "";
            SDL_free(clipboard);
            std::ignore = kit::area_paste(buffer->area, pasted);
        } else if ((sdl_key == SDLK_HOME || sdl_key == SDLK_END) && buffer != nullptr) {
            kit::area_end(buffer->area, sdl_key == SDLK_END);
        } else {
            return false;
        }
    } else if (sdl_key == SDLK_ESCAPE) {
        editor.focused = false;
    } else if (sdl_key == SDLK_F3) {
        std::ignore = brain_lab_find(editor, !shift);
    } else if (function_key(sdl_key) || (modifiers & SDL_KMOD_ALT) != 0) {
        return false;
    } else if (buffer != nullptr) {
        if (sdl_key == SDLK_RETURN || sdl_key == SDLK_KP_ENTER)
            kit::area_break(buffer->area);
        else if (sdl_key == SDLK_TAB)
            kit::area_tab(buffer->area);
        else if (const std::optional<kit::Key> pressed = editing_key(sdl_key))
            std::ignore = kit::area_edit(buffer->area, *pressed, page);
    }
    // Every other key types text, which comes as text.
    if (buffer != nullptr)
        kit::area_show(buffer->area, editor.rows);
    ++editor.revision;
    return true;
}

bool Runtime::brain_lab_editor_text(std::string_view utf8) {
    if (!brain_lab_editor_shown())
        return false;
    BrainLabEditor& editor = brain_lab_->editor;
    if (editor.find_focused) {
        kit::TextField field{editor.find, editor.find.size()};
        if (kit::insert_text(field, utf8))
            editor.find = std::move(field.text);
        ++editor.revision;
        return true;
    }
    if (!editor.focused)
        return false;
    if (BrainLabBuffer* buffer = brain_lab_current(editor)) {
        std::ignore = kit::area_type(buffer->area, utf8);
        kit::area_show(buffer->area, editor.rows);
    }
    ++editor.revision;
    return true;
}

} // namespace oa::app
