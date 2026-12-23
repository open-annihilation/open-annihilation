// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The system's file dialog for the key editor's Share and Import.

#include "oa/ui/oa_layer/key_file_dialog.hpp"

#include "oa/app/shell/unattended.hpp"
#include "oa/platform/files.hpp"

#include <SDL3/SDL.h>

#include <atomic>
#include <filesystem>
#include <string>
#include <utility>

#ifndef OA_NATIVE_FOLDER_DIALOG
#error "OA_NATIVE_FOLDER_DIALOG (0 or 1) says whether the build offers the system's file dialog"
#endif

namespace oa::ui::oa_layer {

namespace fs = std::filesystem;

bool key_file_dialog_unanswered(bool unattended, const SDL_Window* window) {
    if (unattended)
        return true;
    const char* asked_by = SDL_GetHint(SDL_HINT_FILE_DIALOG_DRIVER);
    if (asked_by != nullptr && *asked_by != '\0')
        return false;
    if (window == nullptr)
        return true;
    const char* driver = SDL_GetCurrentVideoDriver();
    return driver != nullptr && oa::app::unattended_environment({}, driver);
}

#if OA_NATIVE_FOLDER_DIALOG

namespace {

/// SDL answers inside the call on macOS and from event pumping elsewhere.
struct DialogWait {
    std::atomic<bool> done{false};
    bool failed{false};
    std::string path{};
    std::string error{};
};

void SDLCALL dialog_chosen(void* userdata, const char* const* filelist, int) {
    auto* wait = static_cast<DialogWait*>(userdata);
    if (filelist == nullptr) {
        wait->failed = true;
        const char* reason = SDL_GetError();
        if (reason != nullptr)
            wait->error = reason;
    } else if (filelist[0] != nullptr && filelist[0][0] != '\0') {
        wait->path = filelist[0];
    }
    wait->done.store(true, std::memory_order_release);
}

} // namespace

bool has_key_file_dialog() noexcept {
    return true;
}

KeyFilePick
pick_key_file(SDL_Window* window, bool save, const fs::path& start, const std::string& title) {
    KeyFilePick picked;
    DialogWait wait;
    SDL_DialogFileFilter filters[] = {
        {save ? "Key layout" : "Settings", save ? "oakeys" : "ini"},
        {"All files", "*"},
    };
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0) {
        const char* reason = SDL_GetError();
        if (reason != nullptr)
            picked.error = reason;
        picked.failed = true;
        return picked;
    }
    (void)SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, title.c_str());
    (void)SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, filters);
    (void)SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 2);
    if (window != nullptr)
        (void)SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window);
    (void)SDL_SetBooleanProperty(properties, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, false);
    const std::string location = oa::platform::dialog_location(start);
    if (!location.empty())
        (void)SDL_SetStringProperty(
            properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, location.c_str()
        );
    SDL_ShowFileDialogWithProperties(
        save ? SDL_FILEDIALOG_SAVEFILE : SDL_FILEDIALOG_OPENFILE, dialog_chosen, &wait, properties
    );
    SDL_DestroyProperties(properties);
    while (!wait.done.load(std::memory_order_acquire)) {
        SDL_PumpEvents();
        SDL_Delay(15);
    }
    if (wait.failed) {
        picked.failed = true;
        picked.error = std::move(wait.error);
        return picked;
    }
    if (wait.path.empty()) {
        picked.cancelled = true;
        return picked;
    }
    picked.path = oa::platform::path_from_utf8(wait.path);
    return picked;
}

#else

bool has_key_file_dialog() noexcept {
    return false;
}

KeyFilePick pick_key_file(SDL_Window*, bool, const fs::path&, const std::string&) {
    KeyFilePick picked;
    picked.failed = true;
    return picked;
}

#endif

} // namespace oa::ui::oa_layer
