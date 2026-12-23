// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's side of the key editor. The editor is a screen of the
// OA layer (src/ui/oa-layer/src/key_editor_screen.cpp), and reaches the game
// through the KeyEditorHost filled here: the runtime's bindings, its
// preferences and folders, the mod's stored keys, the system's file dialog,
// and what a check names in their place.

#include "device_state.hpp"
#include "engine_settings_state.hpp"
#include "oa_layer.hpp"

#include "oa/app/game_directory.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/unattended.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/view_rules.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/sim/gameplay_input/order_cursor.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

/// The keyboard shape the system reports. On macOS that is Carbon's layout
/// type. Elsewhere it is a guess from the keys that print.
///
/// @param map the player's keyboard
/// @return ANSI, ISO or JIS
[[nodiscard]] oa::ui::kit::KeyboardShape
keyboard_shape(const oa::ui::key_bindings::KeyboardMap& map);

namespace {

namespace fs = std::filesystem;
namespace keys = oa::ui::key_bindings;
namespace layer = oa::ui::oa_layer;
namespace settings = oa::ui::engine_settings;

/// True when this run must not open a file dialog.
///
/// @param unattended the command line asked for no questions
/// @param headless a check is running
/// @return true for a check, an unattended run, or a driver nobody watches
bool skip_file_dialog(bool unattended, bool headless) {
    if (unattended || headless)
        return true;
    const char* driver = SDL_GetCurrentVideoDriver();
    return driver != nullptr && unattended_environment({}, driver);
}

#if OA_NATIVE_FOLDER_DIALOG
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

/// Asks for one file, the same way the installer pick waits.
///
/// @param window the window the dialog belongs to
/// @param save true for SAVE FILE…
/// @param start the folder the dialog opens in
/// @param title the dialog's title
/// @return the file, a cancel, or why the dialog failed
layer::KeyFilePick
pick_key_file(SDL_Window* window, bool save, const fs::path& start, const std::string& title) {
    layer::KeyFilePick picked;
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
    const std::string location = dialog_location(start);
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
    picked.path = path_from_utf8(wait.path);
    return picked;
}
#endif

/// Returns the runtime a host's context is.
///
/// @param context KeyEditorHost::context
/// @return the runtime
Runtime& runtime_of(void* context) {
    return *static_cast<Runtime*>(context);
}

} // namespace

layer::KeyEditorHost Runtime::key_editor_host() {
    layer::KeyEditorHost host;
    host.context = this;
    host.layer = &oa_layer();
    host.game = game_surface();
    host.engine = engine_services();
    host.resolver = [](void* context) { return runtime_of(context).key_resolver(); };
    host.one_run = [](void* context) {
        const Runtime& runtime = runtime_of(context);
        return runtime.options_.keys_reset || !runtime.options_.keys.empty();
    };
    host.developer_mode = [](void* context) { return runtime_of(context).developer_mode(); };
    host.mod_name = [](void* context) {
        const oa::data::mod_profile::ModProfile* profile = runtime_of(context).mod_profile();
        return profile != nullptr ? profile->name : std::string{};
    };
    host.keys_folder = [](void* context) {
        return runtime_of(context).user_folder_ /
               std::string(oa::data::key_library::keys_folder_name);
    };
    // The line the bindings' own log writes (runtime_key_bindings.cpp).
    host.log = [](void*, std::string_view line) {
        std::cerr << "open-annihilation: keys: " << line << '\n';
    };
    host.keyboard_shape = [](void*, const keys::KeyboardMap& map) { return keyboard_shape(map); };
    host.extra_mouse_buttons = [](void* context) {
        return runtime_of(context).mouse_extra_buttons_;
    };
    host.modifiers_held = [](void*) {
        return static_cast<uint16_t>(device_state::modifiers_held());
    };
    host.save_preferences = [](void* context, bool changed) {
        Runtime& runtime = runtime_of(context);
        if (changed)
            runtime.preferences_dirty_ = true;
        runtime.save_preferences();
    };
    // Left-click is 3.1c's Interface Type, in the preferences and in a match.
    host.set_pointer_scheme = [](void* context, keys::PointerScheme scheme) {
        Runtime& runtime = runtime_of(context);
        const int32_t face = scheme == keys::PointerScheme::left_click
                                 ? oa::sim::gameplay_input::interface_left_click
                                 : oa::sim::gameplay_input::interface_right_click;
        if (runtime.preferences_.interface_type != face) {
            runtime.preferences_.interface_type = face;
            runtime.preferences_dirty_ = true;
        }
        if (runtime.match_ != nullptr)
            runtime.match_->state().game.interface_type = face;
    };
    // The number keys' job is 3.1c's SwitchAlt, a row of Settings.
    host.set_number_keys = [](void* context, bool select_groups) {
        Runtime& runtime = runtime_of(context);
        const settings::EngineSettings opened = runtime.engine_settings();
        settings::EngineSettings chosen = opened;
        chosen.switch_alt = select_groups;
        runtime.apply_engine_settings(chosen);
        return runtime.save_engine_settings(opened, chosen, false);
    };
    host.change_settings = [](void* context, const settings::EngineSettings& chosen) {
        Runtime& runtime = runtime_of(context);
        const settings::EngineSettings before = runtime.engine_settings();
        settings::EngineSettings kept = chosen;
        // The orders scheme is 3.1c's Interface Type, which is not kept here.
        kept.left_click_orders = before.left_click_orders;
        runtime.apply_engine_settings(kept);
        return runtime.save_engine_settings(before, kept, false);
    };
    host.show_layout = [](void* context, std::string_view mod_id, std::string_view for_mod) {
        Runtime& runtime = runtime_of(context);
        settings::Dialog* open = runtime.engine_settings_dialog();
        if (open == nullptr)
            return;
        // The row of the played mod's own layout, which OK would store.
        if (!mod_id.empty() && open->played_mod_id == mod_id) {
            open->key_layout_for_mod = for_mod;
            open->opened.key_layout_for_mod = for_mod;
            open->chosen.key_layout_for_mod = for_mod;
            runtime.engine_settings_state().current.key_layout_for_mod = for_mod;
        }
        runtime.refresh_settings_key_layout_summary(*open);
    };
    host.reload_keys = [](void* context) { runtime_of(context).reload_key_bindings(); };
    host.load_keys = [](void* context,
                        const std::vector<std::string>& toggle,
                        const std::optional<std::vector<std::string>>& hold_to_confirm) {
        runtime_of(context).reload_key_bindings(toggle, hold_to_confirm);
    };
    host.keys_saved = [](void* context) {
        Runtime& runtime = runtime_of(context);
        if (settings::Dialog* open = runtime.engine_settings_dialog())
            runtime.refresh_settings_key_layout_summary(*open);
    };
    host.unattended = [](void* context) {
        const Runtime& runtime = runtime_of(context);
        return skip_file_dialog(runtime.options_.unattended, runtime.options_.check_key_share);
    };
#if OA_NATIVE_FOLDER_DIALOG
    host.pick_file = [](void* context, bool save, const fs::path& start, const std::string& title) {
        return pick_key_file(runtime_of(context).sdl_.window, save, start, title);
    };
#endif
    host.share_path = [](void* context) { return runtime_of(context).key_share_save_path_; };
    // A check records a fixed day, so its files compare.
    host.import_date = [](void* context) {
        const Runtime& runtime = runtime_of(context);
        const bool checked =
            !runtime.key_import_folder_.empty() || runtime.options_.check_key_share;
        return checked ? std::string("2026-10-27") : std::string{};
    };
    host.import_folder = [](void* context) { return runtime_of(context).key_import_folder_; };
    host.game_folder = [](void* context) { return runtime_of(context).played_mod_folder(); };
    host.settings_file = [](void* context) {
        const oa::data::mod_profile::ModProfile* profile = runtime_of(context).mod_profile();
        if (profile != nullptr && !profile->identity.settings_file.empty())
            return profile->identity.settings_file;
        return std::string("totala.ini");
    };
    // The three keys the mod's options dialog used to keep (Ctrl+F2).
    host.stored_keys = [](void* context, std::vector<layer::StoredKey>& stored) {
        Runtime& runtime = runtime_of(context);
        static constexpr std::array<std::string_view, 3> ids{
            "build.snap-override", "build.line", "build.rotate"
        };
        bool any = false;
        for (const std::string_view id : ids) {
            const std::optional<view_rules::ImportedKey> imported =
                view_rules::imported_key(id, [&](std::string_view name) {
                    const std::optional<uint32_t> value =
                        runtime.read_number(view_rules::view_settings_section, name);
                    if (value)
                        any = true;
                    return value;
                });
            if (imported)
                stored.push_back({std::string(id), imported->code, std::string(imported->setting)});
        }
        return any;
    };
    return host;
}

bool Runtime::key_editor_capturing() {
    return layer::key_editor_capturing(oa_layer());
}

void Runtime::key_editor_capture_event(const SDL_Event& event) {
    if (event.type != SDL_EVENT_KEY_UP)
        return;
    const auto scan = static_cast<uint32_t>(event.key.scancode);
    const uint16_t scancode =
        scan > 0 && scan < keys::scancode_limit ? static_cast<uint16_t>(scan) : uint16_t{0};
    layer::key_editor_key_up(
        oa_layer(),
        static_cast<uint32_t>(event.key.key),
        static_cast<uint16_t>(static_cast<uint32_t>(event.key.mod)),
        event.key.repeat,
        scancode
    );
}

bool Runtime::open_key_editor(KeyEditorRequest request) {
    return layer::open_key_editor(
        key_editor_host(), request.over_settings, request.filter, std::move(request.select)
    );
}

bool Runtime::stage_clipboard_text(std::string_view text) {
    const std::string owned(text);
    return SDL_SetClipboardText(owned.c_str());
}

} // namespace oa::app
