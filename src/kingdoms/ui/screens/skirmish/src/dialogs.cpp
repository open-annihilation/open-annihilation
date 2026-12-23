// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog owners for the player list, the map chooser and its read-only view.
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/platform/files.hpp"
#include "window_store.hpp"

#include <algorithm>

namespace oa::kingdoms::ui::screens_skirmish {
namespace {
using gui::panel::find_deep;
namespace profiles = frontend::profiles;
using formats::gui::Kind;
using formats::gui::Widget;

constexpr uint32_t second_press = 2;
constexpr int32_t enter_key = 13;
constexpr int32_t escape_key = 27;
constexpr int32_t backspace_key = 8;
namespace fs = std::filesystem;
using oa::platform::path_from_utf8;
using oa::platform::path_to_utf8;

/// A profile name must be a single visible folder name on every host.
bool valid_name(std::string_view name) {
    return !name.empty() && name.front() != '.' && name.back() != ' ' && name.back() != '.' &&
           name.find_first_of("/\\:*?\"<>|") == std::string_view::npos &&
           std::none_of(name.begin(), name.end(), [](unsigned char c) { return c < ' '; });
}

bool plain_folder(const fs::path& folder) {
    std::error_code error;
    return fs::is_directory(fs::symlink_status(folder, error));
}

/// Never follow a player folder link, including a dangling one.
bool select_folder(const fs::path& folder, std::string_view name) {
    if (!valid_name(name))
        return false;
    if (folder.empty())
        return true;
    std::error_code error;
    fs::create_directories(folder, error);
    if (error || !plain_folder(folder))
        return false;
    const auto profile = folder / path_from_utf8(name);
    return fs::create_directory(profile, error) || plain_folder(profile);
}

/// Set aside the player's directory under a new hidden folder. Its old games
/// remain recoverable and a later player with that name starts fresh.
bool retire_folder(const fs::path& folder, std::string_view name) {
    if (folder.empty())
        return true;
    if (!valid_name(name) || !plain_folder(folder))
        return false;
    const auto source = folder / path_from_utf8(name);
    if (!plain_folder(source))
        return false;
    std::error_code error;
    for (unsigned index = 1;; ++index) {
        const auto target = folder / path_from_utf8(".removed-" + std::to_string(index));
        if (fs::create_directory(target, error)) {
            fs::rename(source, target / source.filename(), error);
            return !error;
        }
        if (error)
            return false;
    }
}

/// Checks the class before binding controls with fields past the window.
bool has(Widget& tree, std::string_view name, Kind kind) {
    auto* hit = find_deep(tree, name);
    return hit && hit->kind == kind;
}

/// Gives a window the position and state of the loaded control.
KingdomsWindow window(const Widget& control) {
    KingdomsWindow result{};
    result.left = control.x;
    result.top = control.y;
    result.width = control.width;
    result.height = control.height;
    result.state_index = control.state;
    result.state_count = control.state_count;
    result.enabled = control.enabled != 0;
    result.hittable = control.hittable != 0;
    return result;
}
} // namespace

struct Dialogs::State {
    const AssetStore* store{};
    data::languages::TranslationTable language{};
    Widget* root{};
    Widget* list{};
    Widget* field{};
    profiles::MapChooser chooser{};
    profiles::MapStorage maps{};
    frontend::PlayerScreen player_dialog{};
    profiles::PlayerProfile profile{};
    KingdomsListBox rows{};
    KingdomsSingleEdit edit{};
    KingdomsButton ok{};
    KingdomsButton cancel{};
    KingdomsButton remove{};
    KingdomsListBox map_list{};
    KingdomsGroupBox row{};
    KingdomsStatic label{};
    KingdomsUi ui{};
    PlayerProfiles& players;
    std::vector<std::string>& names;
    std::string& current;
    std::string prompt{};
    DialogAction action{};

    State(const AssetStore* files, PlayerProfiles& account)
        : store(files), players(account), names(account.names), current(account.current) {}

    ~State() { data::languages::translation_table_free(&language); }

    /// Recovers the active dialog for synchronous frontend calls.
    static State& owner(void* context) { return *static_cast<State*>(context); }

    /// Both frontend handlers search the open panel by the installed name.
    KingdomsWindow* control(std::string_view name) {
        if (name == list->name.text)
            return &rows.window;
        if (name == "OK")
            return &ok;
        if (name == "Cancel")
            return &cancel;
        if (field) {
            if (name == "Delete")
                return &remove;
            if (name == "PlayerEditName")
                return &edit.window;
        } else {
            if (name == "MapList")
                return &map_list.window;
            if (name == "LineTemplate")
                return &row;
            if (name == "MapView")
                return &label;
        }
        return nullptr;
    }

    /// Binds the named controls the two dialogs share with the frontend.
    profiles::WindowHooks windows() {
        profiles::WindowHooks hooks{};
        hooks.context = this;
        hooks.window = [](void* p, oa_ref32 ref) -> KingdomsWindow& {
            const auto records = window_store(owner(p));
            return *reinterpret_cast<KingdomsWindow*>(records.bytes(p, ref));
        };
        hooks.named = [](void* p, const KingdomsWindow& hit, const char* name) {
            return owner(p).control(name) == &hit;
        };
        hooks.find =
            [](void* p, KingdomsWindow& parent, const char* name, const char*) -> KingdomsWindow* {
            auto& s = owner(p);
            if (&parent == &s.row)
                return std::string_view(name) == "PlayerName" ? &s.label : nullptr;
            return s.control(name);
        };
        hooks.is_type = [](void* p, const KingdomsWindow& item, int32_t type) {
            auto& s = owner(p);
            if (&item == &s.rows.window)
                return type == OA_KINGDOMS_WIDGET_LIST_BOX;
            if (&item == &s.edit.window)
                return type == OA_KINGDOMS_WIDGET_SINGLE_EDIT;
            if (&item == &s.ok)
                return type == OA_KINGDOMS_WIDGET_BUTTON;
            return &item == &s.label && type == OA_KINGDOMS_WIDGET_STATIC;
        };
        hooks.characters = [](void* p, oa_ref32 ref) -> const char* {
            auto& s = owner(p);
            return s.field && ref == s.edit.text.characters ? s.field->edit_text.text.c_str()
                                                            : nullptr;
        };
        hooks.panel = [](void* p, const char*, const char*) {
            return owner(p).root ? &owner(p).player_dialog.window : nullptr;
        };
        hooks.main_menu = [](void* p, const char*, int32_t) {
            owner(p).action = DialogAction::main_menu;
        };
        return hooks;
    }

    /// Updates the row count, selection and OK button after changing the list.
    void refresh_players() {
        rows.item_count = static_cast<int32_t>(names.size());
        rows.selection = names.empty() ? -1 : 0;
        list->item_count = rows.item_count;
        list->selection = rows.selection;
        list->first_row = 0;
    }

    /// Keeps the caret and the text in the display and edit records together.
    void update_text() {
        const auto length = static_cast<int32_t>(field->edit_text.text.size());
        field->edit_text.length = length;
        field->caret = length;
        edit.text.characters = window_reference(*this, &edit.text);
        edit.text.length = static_cast<uint32_t>(length);
        edit.text_length = length;
        edit.caret = length;
        edit.selection_start = length;
        edit.selection_end = length;
        profiles::ui_rename_player(player_dialog.window, player_hooks());
    }

    /// The campaign book supplies its active name even before its first save.
    void remember(std::string_view name) {
        if (valid_name(name) && std::find(names.begin(), names.end(), name) == names.end())
            names.emplace_back(name);
    }

    /// Hidden folders and links never become player choices.
    void read_names() {
        if (!players.folder.empty()) {
            names.clear();
            if (plain_folder(players.folder)) {
                std::error_code error;
                fs::directory_iterator it(players.folder, error);
                for (; !error && it != fs::directory_iterator{}; it.increment(error)) {
                    if (plain_folder(it->path()))
                        remember(path_to_utf8(it->path().filename()));
                }
            }
        }
        remember(current);
        std::sort(names.begin(), names.end());
    }

    /// Delivers the chosen name or deletion question synchronously.
    profiles::PlayerHooks player_hooks() {
        profiles::PlayerHooks hooks{};
        hooks.context = this;
        hooks.windows = windows();
        hooks.interface.context = this;
        hooks.interface.acquire = [](void* p) -> KingdomsUi& { return owner(p).ui; };
        hooks.interface.release = [](void*) {};
        hooks.item = [](void* p, KingdomsListBox& box, int32_t index) -> KingdomsWindow* {
            if (index < 0 || index >= box.item_count)
                return nullptr;
            auto& s = owner(p);
            s.label.text_begin = static_cast<oa_ref32>(index) + 1;
            return &s.row;
        };
        hooks.label = [](void* p, KingdomsUi&, oa_ref32 slot, int32_t) {
            return owner(p).names.at(slot - 1);
        };
        hooks.set_text = [](void* p, KingdomsSingleEdit&, const char* name) {
            auto& s = owner(p);
            s.field->edit_text.text = name;
            s.update_text();
            s.action = DialogAction::changed;
        };
        hooks.set_state = [](void* p, KingdomsButton& target, int32_t next) {
            if (next >= 0 && next < target.state_count) {
                target.state_index = next;
                find_deep(*owner(p).root, "OK")->state = next;
            }
        };
        hooks.notify = [](void* p, KingdomsWindow&, KingdomsWindow&, const char* name) {
            auto& s = owner(p);
            if (!select_folder(s.players.folder, name)) {
                s.action = DialogAction::changed;
                return;
            }
            s.current = name;
            s.remember(name);
            s.action = DialogAction::accept;
        };
        hooks.detach = [](void*, KingdomsWindow& panel) { panel.parent = 0; };
        hooks.destroy = [](void*, KingdomsWindow& panel, int32_t) { panel.close = 1; };
        hooks.message = [](void* p, const char* key) {
            auto& s = owner(p);
            if (s.store && data::languages::load_translation_table(
                               &s.language, *s.store, oa::kingdoms::ui::language::active_word()
                           ))
                return data::languages::translate(&s.language, key);
            return "Delete %s?";
        };
        hooks.confirm = [](void* p, const char* question, int32_t, profiles::DeleteAction) {
            owner(p).prompt = question;
            owner(p).action = DialogAction::changed;
        };
        return hooks;
    }

    /// Replaces the list contents only after the user confirms deletion.
    DialogAction answer(int32_t code) {
        if (code == enter_key) {
            const auto index = rows.selection;
            if (index < 0 || static_cast<size_t>(index) >= names.size() ||
                !retire_folder(players.folder, names[index])) {
                prompt.clear();
                return DialogAction::changed;
            }
            if (names[index] == current) {
                current.clear();
                profile.name.length = 0;
            }
            names.erase(names.begin() + index);
            field->edit_text.text.clear();
            refresh_players();
            update_text();
        } else if (code != escape_key) {
            return DialogAction::none;
        }
        prompt.clear();
        return DialogAction::changed;
    }

    /// Sends typing and backspace to the GUI's single-line key handler.
    DialogAction type(int32_t code) {
        if ((code < gui::toolkit_rules::first_typed_key && code != backspace_key) ||
            code > gui::toolkit_rules::single_edit_last_typed_key)
            return DialogAction::none;
        gui::DesktopRecords records{};
        records.store = window_store(*this);
        records.hooks.context = this;
        records.hooks.edit_insert_character = [](void* p, oa_ref32, int32_t key) {
            owner(p).field->edit_text.text.push_back(static_cast<char>(key));
        };
        records.hooks.edit_erase_character = [](void* p, oa_ref32, bool) {
            auto& text = owner(p).field->edit_text.text;
            if (!text.empty())
                text.pop_back();
        };
        const gui::WindowMessage message{gui::window_codes().key_down, code};
        if (!gui::gui_dispatch_edit_key(edit, &message, records))
            return DialogAction::none;
        update_text();
        return DialogAction::changed;
    }

    /// Delivers the normal map choice notification with both map slots live.
    void choose(const frontend::messages::ControlClick& click) {
        frontend::MapChoiceHooks hooks{};
        hooks.context = this;
        hooks.store.context = this;
        hooks.store.bytes = window_store(*this).bytes;
        hooks.named = [](void* p, const KingdomsWindow& hit, const char* name) -> uint8_t {
            return owner(p).control(name) == &hit;
        };
        hooks.take_map = [](void* p, oa_ref32 name) {
            auto& s = owner(p);
            if (name == s.maps.initial_map_slot) {
                s.maps.selected = s.maps.original;
                s.action = DialogAction::cancel;
            }
        };
        hooks.confirm_map = [](void* p) { owner(p).action = DialogAction::accept; };
        hooks.refresh_maps = [](void* p, profiles::MapChooser*) {
            owner(p).action = DialogAction::changed;
        };
        frontend::choose_map_menu_handle_map_choice(chooser, click, hooks);
        if (chooser.dialog.close && chooser.view_only)
            action = DialogAction::accept;
    }
};

Dialogs::Dialogs(const AssetStore* store, PlayerProfiles& players)
    : state_(std::make_unique<State>(store, players)) {
}

Dialogs::~Dialogs() = default;

bool Dialogs::open_map(Widget& root, bool view_only, std::string_view current) {
    if (!has(root, "MapInfo", Kind::list_box) || !has(root, "MapView", Kind::static_widget) ||
        !has(root, "LineTemplate", Kind::group_box) || !has(root, "OK", Kind::button) ||
        (!view_only &&
         (!has(root, "MapList", Kind::list_box) || !has(root, "Cancel", Kind::button))))
        return false;
    auto& s = *state_;
    s.root = &root;
    s.field = nullptr;
    s.list = find_deep(root, "MapInfo");
    s.prompt.clear();
    s.chooser = {};
    s.maps.selected_slot = window_reference(s, &s.maps.selected);
    s.maps.initial_map_slot = window_reference(s, &s.maps.original);
    profiles::MapHooks hooks{};
    hooks.context = &s;
    hooks.construct = [](void* p,
                         profiles::MapChooser& chooser,
                         uint8_t enabled,
                         uint8_t hittable,
                         uint8_t active) {
        chooser.dialog = window(*State::owner(p).root);
        chooser.dialog.enabled = enabled;
        chooser.dialog.hittable = hittable;
        chooser.dialog.active = active;
    };
    hooks.load = [](void* p, profiles::MapChooser&, const char*) {
        auto& state = State::owner(p);
        state.ok = window(*find_deep(*state.root, "OK"));
        if (!state.chooser.view_only) {
            state.cancel = window(*find_deep(*state.root, "Cancel"));
            state.map_list = {};
            state.map_list.window = window(*find_deep(*state.root, "MapList"));
        }
        state.rows = {};
        state.rows.window = window(*state.list);
        state.row = window(*find_deep(*state.root, "LineTemplate"));
        state.label = window(*find_deep(*state.root, "MapView"));
    };
    hooks.wrap = [](void* p, KingdomsWindow& view) {
        find_deep(*State::owner(p).root, "MapView")->enabled = view.enabled = 1;
    };
    hooks.write_template = [](void* p, std::ostream& output, KingdomsGroupBox& line) {
        output << line.height;
        find_deep(*State::owner(p).root, "LineTemplate")->enabled = 0;
    };
    hooks.clear = [](void* p, KingdomsListBox& list) {
        auto& info = *State::owner(p).list;
        info.first_row = list.first_visible = 0;
        info.item_count = list.item_count = 0;
        info.selection = list.selection = -1;
    };
    hooks.fill = [](void* p, profiles::MapChooser&, profiles::MapStorage& data) {
        auto& state = State::owner(p);
        int32_t height{};
        if (data.lines >> height && height > 0 && state.list->height >= 0)
            state.list->last_row = state.list->height / height - 1;
        if (auto* row = find_deep(*state.root, "MapNameEntryTemplate"))
            row->enabled = 0;
    };
    profiles::ui_open_map_chooser(s.chooser, s.maps, current, view_only, s.windows(), hooks);
    return true;
}

bool Dialogs::open_players(Widget& root, std::string_view current) {
    if (!has(root, "PlayerList", Kind::list_box) ||
        !has(root, "ListNameTemplate", Kind::group_box) ||
        !has(root, "PlayerName", Kind::static_widget) ||
        !has(root, "PlayerEditName", Kind::single_edit) || !has(root, "OK", Kind::button) ||
        !has(root, "Cancel", Kind::button))
        return false;
    auto& s = *state_;
    s.root = &root;
    s.list = find_deep(root, "PlayerList");
    s.field = find_deep(root, "PlayerEditName");
    s.prompt.clear();
    s.player_dialog.window = window(root);
    if (!current.empty())
        s.current = current;
    s.profile.name.length = static_cast<uint32_t>(s.current.size());
    s.read_names();
    s.rows = {};
    s.rows.window = window(*s.list);
    s.row = window(*find_deep(root, "ListNameTemplate"));
    s.label = window(*find_deep(root, "PlayerName"));
    s.ok = window(*find_deep(root, "OK"));
    s.cancel = window(*find_deep(root, "Cancel"));
    if (auto* button = find_deep(root, "Delete"))
        s.remove = window(*button);
    s.edit = {};
    s.edit.window = window(*s.field);
    s.field->edit_text.text.clear();
    find_deep(root, "ListNameTemplate")->enabled = 0;
    s.refresh_players();
    s.update_text();
    return true;
}

void Dialogs::select_map(std::string_view name) {
    if (!state_->chooser.view_only)
        state_->maps.selected = name;
}

DialogAction Dialogs::click(Widget& control, bool double_click) {
    auto& s = *state_;
    if (!s.root || !s.prompt.empty() || find_deep(*s.root, control.name.text) != &control)
        return DialogAction::none;
    auto* source = s.control(control.name.text);
    if (!source)
        return DialogAction::none;
    s.action = DialogAction::none;
    const frontend::messages::ControlClick event{
        double_click ? second_press : static_cast<uint32_t>(gui::activated_code()),
        window_reference(s, source)
    };
    if (s.field) {
        s.rows.selection = s.list->selection;
        profiles::ui_confirm_delete_profile(
            s.player_dialog.window, {event, 0}, s.profile, s.player_hooks()
        );
        if (s.action == DialogAction::changed)
            s.player_dialog.window.close = 0;
        if (s.player_dialog.window.close && s.action == DialogAction::none)
            s.action = DialogAction::cancel;
    } else {
        s.choose(event);
    }
    if (s.action == DialogAction::accept || s.action == DialogAction::main_menu ||
        s.action == DialogAction::cancel)
        s.root = nullptr;
    return s.action;
}

DialogAction Dialogs::key(int32_t code) {
    auto& s = *state_;
    if (!s.root)
        return DialogAction::none;
    if (!s.prompt.empty())
        return s.answer(code);
    if (code == enter_key || code == escape_key) {
        const auto& key_name = code == enter_key ? s.root->enter_key : s.root->escape_key;
        auto* button =
            find_deep(*s.root, key_name.empty() ? (code == enter_key ? "OK" : "Cancel") : key_name);
        if (button)
            return click(*button);
        s.root = nullptr;
        return DialogAction::cancel;
    }
    return s.field ? s.type(code) : DialogAction::none;
}

std::string Dialogs::player() const {
    return state_->current;
}

const std::vector<std::string>& Dialogs::players() const {
    return state_->names;
}

const std::string& Dialogs::map() const {
    return state_->maps.selected;
}

const std::string& Dialogs::question() const {
    return state_->prompt;
}

} // namespace oa::kingdoms::ui::screens_skirmish
