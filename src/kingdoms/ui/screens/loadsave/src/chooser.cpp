// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Installed controls, profile files and input for the saved-game chooser.
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"

#include "oa/base/text.hpp"
#include "oa/data/map_pack/map_name.hpp"
#include "oa/data/saves/save_name.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/persist/match_sections.hpp"
#include "oa/kingdoms/ui/frontend/player_folders.hpp"
#include "oa/kingdoms/ui/gui/button_edit.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_loadsave.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

namespace oa::kingdoms::ui::screens_loadsave {
namespace {
using namespace ingame_menus;
using formats::gui::Kind;
using formats::gui::Widget;
namespace fs = std::filesystem;
namespace ops = gui::toolkit_ops;
constexpr auto codes = gui::toolkit_rules::dispatch_codes();
constexpr auto keys = gui::toolkit_rules::keys();
constexpr int32_t double_click = 2;
constexpr int32_t view_width = 640;
constexpr int32_t view_height = 480;
constexpr size_t name_bytes = 256;
constexpr int32_t wrapped = 0x10;

/// The mounted store holds some maps. Others stay in map packages beside that store.
bool installed_skirmish_map(const AssetStore& assets, std::string map) {
    map.erase(0, map.find_last_of("/\\") + 1);
    const auto dot = map.rfind('.');
    if (dot == std::string::npos ||
        !oa::same_archive_file_name(std::string_view(map).substr(dot), ".ota"))
        map += ".ota";
    // A pack is mounted only when loading. Let the session check its files
    // and name a missing pack instead of reporting a corrupt save here.
    if (oa::data::map_pack::split_pack_map_name(std::string_view(map).substr(0, map.size() - 4)))
        return true;
    if (assets.read_if_present("maps/" + map))
        return true;
    const std::string interior = "kmap/" + map;
    for (const auto& root : assets.loose_roots()) {
        for (const auto& path : kingdoms_map_packages(root)) {
            auto opened = open_hpi_file(path);
            if (opened.ok() && opened.value->lookup(interior))
                return true;
        }
    }
    return false;
}

bool save_leaf(std::string_view leaf) {
    if (leaf.empty() || leaf.front() == '.' || leaf.size() >= name_bytes ||
        leaf.find_first_of("/\\:") != std::string_view::npos)
        return false;
    const auto dot = leaf.rfind('.');
    if (dot == std::string_view::npos)
        return false;
    return oa::base::text::iequals(leaf.substr(dot), ".tak");
}

Widget& child(Widget& parent, std::string_view name) {
    if (Widget* item = gui::panel::find(parent, name))
        return *item;
    throw std::runtime_error("Missing saved-game control " + std::string(name));
}

void caption(Widget& w, const char* value, int32_t style) {
    if (w.state < 0)
        return;
    const auto index = static_cast<size_t>(w.state);
    if (w.texts.size() <= index)
        w.texts.resize(index + 1);
    auto& text = w.texts[index];
    text.text.text = value ? value : "";
    text.text.length = static_cast<int32_t>(text.text.text.size());
    text.alignment = style;
}

struct Entry {
    std::string leaf{};
    fs::file_time_type modified{};
    bool installed{};
};
} // namespace

struct Chooser::State {
    const AssetStore& assets;
    SaveSession session;
    SaveRequest request{};
    fs::path edit_source{};
    std::vector<std::string> row_leaves{};
    Action result{};
    std::string notice{};
    std::vector<Entry> files{};
    std::vector<std::string_view> leaves{};
    Widget root{};
    std::vector<Widget> rows{};
    std::vector<uint16_t> pixels{};
    int32_t width{};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsMatchSettings settings{};
    screens::ScreenMenuState counts{};
    screens::ScreenHooks screen{};
    frontend::DialogHooks dialogs{};
    gui::DesktopRecords desktop{};
    MenuHooks hooks{};
    Menus menus{*game, settings, counts, screen, dialogs, desktop, hooks};
    FileHooks directory{};
    SaveLoadGame* dialog{};
    frontend::TextLock lock{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 21> cursors{};
    data::persist::SavedGame saved{nullptr, nullptr};
    // The desktop owns one panel and its stream, then a group and a label per file.
    // The group area is reclaimed as a unit when the list is cleared.
    std::vector<uint8_t> storage{};
    oa_ref32 used = sizeof(oa_ref32);
    oa_ref32 row_start{}, movement{}, slider_slot{}, temporary{};
    int32_t row_height{};
    int32_t pointer_x = -1, pointer_y = -1; ///< in the screen file's coordinates
    bool editing{};
    /// Set while Up or Down moves the choice, which leaves the name to save under as it is.
    bool stepping{};
    bool closing{};                    ///< set while a key closes the dialog
    std::vector<std::string> sounds{}; ///< the files the buttons name
    std::string source{};

    static State& self(void* p) { return *static_cast<State*>(p); }

    oa_ref32 take(uint32_t size) {
        if (size > storage.size() - used)
            throw std::runtime_error("Saved-game dialog ran out of room.");
        const auto slot = used;
        used += size;
        std::memset(storage.data() + slot, 0, size);
        return slot;
    }

    template <class T>
    T& at(oa_ref32 slot) {
        return *reinterpret_cast<T*>(&storage.at(slot));
    }

    oa_ref32 ref(const void* ptr) const {
        return ptr ? static_cast<oa_ref32>(static_cast<const uint8_t*>(ptr) - storage.data()) : 0;
    }

    oa_ref32 text(std::string_view value) {
        auto slot = take(static_cast<uint32_t>(value.size() + 1));
        std::memcpy(&at<char>(slot), value.data(), value.size());
        return slot;
    }

    gui::ToolkitAccess access() const { return {desktop.store, desktop.hooks, desktop.desktop}; }

    KingdomsListBox& list() { return at<KingdomsListBox>(dialog->list); }

    KingdomsSingleEdit& edit() { return at<KingdomsSingleEdit>(dialog->edit); }

    KingdomsSlider& slider() { return at<KingdomsSlider>(slider_slot); }

    std::string_view name_of(const KingdomsWindow& w) { return &at<char>(w.name); }

    KingdomsWindow& control(const char* name) {
        auto* found = gui::window_named(desktop, dialog->dialog.help.window, name, nullptr);
        if (!found)
            throw std::runtime_error("Missing saved-game control " + std::string(name));
        return *found;
    }

    void scan(bool loading) {
        const auto look = [&](const fs::path& folder, bool installed) {
            const std::vector<Entry> own = files;
            std::error_code ec;
            for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
                const auto leaf = oa::platform::path_to_utf8(it->path().filename());
                if (!save_leaf(leaf) || !fs::is_regular_file(it->symlink_status(ec)) ||
                    std::ranges::any_of(own, [&](const Entry& entry) {
                        return oa::base::text::iequals(
                            std::string_view(entry.leaf), std::string_view(leaf)
                        );
                    }))
                    continue;
                const auto time = it->last_write_time(ec);
                if (!ec)
                    files.push_back({leaf, time, installed});
            }
        };
        look(session.folder, false);
        if (loading && !session.installed.empty())
            look(session.installed, true);
        std::ranges::sort(files, [](const Entry& a, const Entry& b) {
            return a.modified != b.modified ? a.modified > b.modified : a.leaf < b.leaf;
        });
    }

    const std::string& selected_leaf() {
        return row_leaves.at(static_cast<size_t>(list().selection));
    }

    bool selected_installed() {
        const auto entry = std::ranges::find(files, selected_leaf(), &Entry::leaf);
        return entry != files.end() && entry->installed;
    }

    fs::path selected_path() {
        return (selected_installed() ? session.installed : session.folder) /
               oa::platform::path_from_utf8(selected_leaf());
    }

    /// Gives the file a game is saved in: the file of the save chosen in the list
    /// until its name is edited, else the one the name means. Empty for a name that
    /// cannot be taken. The name is its file's alone: the file holds none.
    fs::path file_for(std::string_view name) {
        if (!edit_source.empty())
            return edit_source;
        if (is_campaign_progress_name(name))
            return {};
        std::vector<std::string_view> own;
        for (const Entry& entry : files)
            own.emplace_back(entry.leaf);
        const auto leaf = oa::data::saves::save_file_name(name, ".tak", own);
        return leaf.empty() ? fs::path{} : session.folder / oa::platform::path_from_utf8(leaf);
    }

    void bind_files() {
        directory.context = this;
        directory.count = [](void* p, const char*) {
            return static_cast<uint32_t>(self(p).files.size());
        };
        directory.list = [](void* p, const char*) -> std::span<const std::string_view> {
            auto& s = self(p);
            s.leaves.clear();
            for (const auto& file : s.files)
                s.leaves.emplace_back(file.leaf);
            return s.leaves;
        };
        directory.capitalise = [](void* p, char* name) {
            // The fill routine has filtered this leaf. Keep its identity before formatting it.
            self(p).row_leaves.emplace_back(name);
            frontend::players::capitalise(name);
        };
        hooks.context = this;
        hooks.choose_save = [](void* p, int32_t mode) {
            auto& s = self(p);
            s.dialog = save_open_saved_games_list(mode, s.menus, s.directory);
            const auto& over = s.session;
            if (s.dialog && over.battle_width != 0)
                frontend::profiles::ui_center_in_play_area(
                    s.dialog->dialog.help.window,
                    {over.battle_width, over.battle_height},
                    s.screen.windows
                );
        };
        hooks.fill_names = [](void* p, SaveLoadGame& d, std::istream& stream) {
            auto& s = self(p);
            s.dialog = &d;
            if (d.edit)
                s.edit().length_limit =
                    static_cast<int32_t>(name_bytes - sizeof("\\.tak") - std::strlen(d.folder));
            fill_saved_game_list(d, stream, s.menus, s.directory);
            ops::list_layout(&s.list(), s.access());
        };
        hooks.filename = [](void* p, oa_ref32 names, int32_t index) -> const char* {
            auto* entry = &self(p).at<char>(names);
            while (index-- > 0)
                entry += std::strlen(entry) + 1;
            return entry;
        };
        hooks.valid_name = [](void* p, const char* text) -> uint8_t {
            auto& s = self(p);
            s.request.path = s.file_for(text);
            return !s.request.path.empty();
        };
        hooks.save_path =
            [](void*, char (&path)[256], const char* dir, const char* name, const char* ext) {
                std::snprintf(path, sizeof path, "%s\\%s.%s", dir, name, ext);
            };
        menus.files.context = this;
        menus.files.read_file = [](void* p, const char*, bank::ByteImage* out) {
            const auto file = self(p).selected_path();
            std::error_code ec;
            if (!fs::is_regular_file(fs::symlink_status(file, ec)))
                return false;
            auto reader = bank::stdio_file_source();
            return reader.read_file(reader.context, oa::platform::path_to_utf8(file).c_str(), out);
        };
        hooks.erase = [](void* p, const char*) {
            auto& s = self(p);
            const auto file = s.selected_path();
            std::error_code ec;
            if (!s.selected_installed() && fs::is_regular_file(fs::symlink_status(file, ec)) &&
                fs::remove(file, ec))
                std::erase_if(s.files, [&](const Entry& e) { return e.leaf == s.selected_leaf(); });
            else
                s.notice = "Could not delete the saved game.";
        };
        hooks.make_folder = [](void* p, const char*) {
            auto& s = self(p);
            std::error_code ec;
            fs::create_directories(s.session.folder, ec);
            if (ec)
                s.notice = "Could not create the saved game folder.";
        };
        // Checking the name has already found its file.
        hooks.write_summary = [](void* p, const char*, const char*, int32_t) {
            auto& s = self(p);
            if (s.notice.empty())
                s.result = Action::save;
        };
    }

    /// Gives a button's record the sounds its control names. A handle counts them from one,
    /// and zero is no sound.
    void bind_sounds(KingdomsWindow& w, const Widget& item) {
        std::array<int32_t, ops::face::button_count> handles{};
        for (size_t slot = 0; slot < std::min(handles.size(), item.sounds.size()); ++slot) {
            const auto& file = item.sounds[slot].name.text;
            if (file.empty())
                continue;
            sounds.push_back(file);
            handles[slot] = static_cast<int32_t>(sounds.size());
        }
        w.sound_begin = take(sizeof handles);
        w.sound_end = w.sound_cap = w.sound_begin + static_cast<oa_ref32>(sizeof handles);
        std::memcpy(&at<char>(w.sound_begin), handles.data(), sizeof handles);
    }

    void build(KingdomsWindow& w, const Widget& item, oa_ref32 parent) {
        w.name = text(item.name.text);
        w.parent = parent;
        w.calls = static_cast<oa_ref32>(item.kind);
        w.left = item.x;
        w.top = item.y;
        w.width = item.width;
        w.height = item.height;
        w.enabled = w.hittable = 1;
        w.state_count = item.state_count;
        w.state_index = item.state;
        if (item.kind == Kind::button || item.kind == Kind::scroll_button)
            bind_sounds(w, item);
        if (item.kind == Kind::slider) {
            slider_slot = ref(&w);
            slider().maximum =
                item.maximum > 0 ? item.maximum : gui::toolkit_rules::slider_initial_range;
            slider().step = item.step;
            slider().repeat_delay = gui::toolkit_rules::slider_repeat_delay;
        }
        if (item.kind == Kind::single_edit) {
            auto& line = at<KingdomsSingleEdit>(ref(&w));
            line.text.characters = take(name_bytes);
            line.text.capacity = name_bytes;
        }
        if (item.name.text == "RadarView") {
            const auto size = static_cast<uint32_t>(w.state_count) * 4u;
            w.frame_begin = take(size);
            w.frame_end = w.frame_cap = w.frame_begin + size;
            std::memset(&at<char>(w.frame_begin), 0xff, size);
        }
        if (item.children.empty())
            return;
        auto next = w.children_begin =
            take(static_cast<uint32_t>(item.children.size() * sizeof(oa_ref32)));
        for (const auto& part : item.children) {
            const auto size = part.kind == Kind::list_box      ? sizeof(KingdomsListBox)
                              : part.kind == Kind::slider      ? sizeof(KingdomsSlider)
                              : part.kind == Kind::single_edit ? sizeof(KingdomsSingleEdit)
                                                               : sizeof(KingdomsWindow);
            const auto slot = take(static_cast<uint32_t>(size));
            std::memcpy(&at<char>(next), &slot, sizeof slot);
            next += sizeof slot;
            build(at<KingdomsWindow>(slot), part, ref(&w));
        }
        w.children_end = w.children_cap = next;
    }

    void bind_rows() {
        hooks.write_row = [](void* p, std::ostream& out, KingdomsWindow& pattern) {
            auto& s = self(p);
            auto& row = child(child(s.root, "GameList"), s.name_of(pattern));
            if (row.height <= 0)
                throw std::runtime_error("Empty saved-game row.");
            s.row_height = row.height;
            for (auto& token : formats::gui::tokens({{row}}))
                out << token << ' ';
        };
        hooks.read_row = [](void* p, std::istream& in) -> KingdomsWindow& {
            auto& s = self(p);
            const std::string data{std::istreambuf_iterator<char>(in), {}};
            auto doc = formats::gui::parse(data);
            if (!doc.ok() || doc.value->roots.size() != 1)
                throw std::runtime_error("Cannot read saved-game row.");
            s.rows.push_back(std::move(doc.value->roots.front()));
            auto& group = s.at<KingdomsWindow>(s.take(sizeof(KingdomsWindow)));
            s.build(group, s.rows.back(), s.dialog->list);
            return group;
        };
        screen.set_caption = [](void* p, KingdomsWindow& w, const char* label, int32_t style) {
            auto& s = self(p);
            const auto name = s.name_of(w);
            // A save names its map or mission by file, which the interface wording
            // turns into the title a player knows. The player's own names stay.
            const char* shown = name == "Map" ? language::wording(nullptr, label) : label;
            caption(child(name == "FileName" ? s.rows.back() : s.root, name), shown, style);
        };
        screen.prepare_list = [](void* p, KingdomsListBox& box) {
            auto& s = self(p);
            s.rows.clear();
            s.row_leaves.clear();
            s.edit_source.clear();
            s.clear_preview();
            if (!s.row_start)
                s.row_start = s.used;
            s.used = s.row_start;
            box.item_count = box.selection = box.first_visible = box.last_visible = 0;
            auto& w = box.window;
            const auto size = static_cast<uint32_t>((s.files.size() + 1) * sizeof(oa_ref32));
            w.children_begin = s.take(size);
            w.children_cap = w.children_begin + size;
            std::memcpy(&s.at<char>(w.children_begin), &s.slider_slot, sizeof(oa_ref32));
            w.children_end = w.children_begin + sizeof(oa_ref32);
        };
        screen.place_row = [](void* p, KingdomsListBox& box, KingdomsWindow& row) {
            auto& s = self(p);
            const auto slot = s.ref(&row);
            std::memcpy(&s.at<char>(box.window.children_end), &slot, sizeof slot);
            box.window.children_end += sizeof slot;
            ++box.item_count;
        };
        menus.selection.context = this;
        menus.selection.layout_slider = [](void* p, KingdomsListBox& box) {
            ops::list_layout(&box, self(p).access());
        };
        menus.selection.notice_selection = [](void* p, KingdomsListBox& box) {
            auto& s = self(p);
            if (box.item_count)
                gui::activate_button(s.desktop, box.window);
        };
        menus.selection.choose = [](void* p, KingdomsListBox& box, int32_t index) {
            ops::list_box_select(&box, index, self(p).access());
        };
        menus.brushes.set_highlight = [](void*, KingdomsListBox& box, gui::ListColour colour) {
            box.selected_brush = static_cast<int32_t>(
                (uint32_t{colour.red} << 16) | (uint32_t{colour.green} << 8) | colour.blue
            );
        };
        menus.brushes.set_focused_highlight = menus.brushes.set_highlight;
    }

    void bind_screen() {
        screen.context = this;
        screen.construct_dialog = [](void*, KingdomsWindow& w) { w = {}; };
        screen.create_brush = [](void* p, int32_t, int32_t, int32_t, int32_t alpha) {
            auto& s = self(p);
            const auto brush = s.take(1);
            s.at<uint8_t>(brush) = static_cast<uint8_t>(alpha);
            return brush;
        };
        screen.file_size = [](void* p, const char* path) {
            auto& s = self(p);
            const auto file = s.assets.read(path);
            s.source.assign(reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size());
            return static_cast<uint32_t>(s.source.size());
        };
        screen.take_bytes = desktop.store.allocate;
        screen.read_file = [](void* p, const char*, oa_ref32 slot, uint32_t offset, uint32_t size) {
            auto& s = self(p);
            s.source.copy(&s.at<char>(slot), size, offset);
        };
        screen.make_stream = [](void* p, uint32_t size) {
            auto& s = self(p);
            s.temporary = 0;
            return s.take(size);
        };
        screen.open_stream =
            [](void* p, oa_ref32, oa_ref32 bytes, uint32_t size, int32_t, int32_t) {
                auto& s = self(p);
                auto doc = formats::gui::parse({&s.at<char>(bytes), size});
                if (!doc.ok() || doc.value->roots.size() != 1)
                    throw std::runtime_error("Cannot read saved-game dialog.");
                s.root = std::move(doc.value->roots.front());
                gui::panel::word_captions(s.root, [](const char* id) {
                    return language::wording(nullptr, id);
                });
            };
        screen.finish_stream = [](void* p, oa_ref32) { self(p).source.clear(); };
        screen.destroy_stream = [](void*, oa_ref32, int32_t) {};
        screen.release_bytes = desktop.store.release;
        screen.prepare_load = [](void*, oa_ref32, int32_t* scratch) { *scratch = 0; };
        screen.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) {
            auto& s = self(p);
            s.build(w, s.root, 0);
        };
        screen.find_child =
            [](void* p, KingdomsWindow* w, const char* name, const char* kind) -> KingdomsWindow* {
            // The panel already owns its help label. Only command targets need a lookup.
            return kind ? nullptr : gui::window_named(self(p).desktop, *w, name, kind);
        };
        screen.deliver_click = [](void* p, KingdomsWindow& w, uint32_t code, int32_t x, int32_t y) {
            self(p).button(w, {static_cast<int32_t>(code), 0, x, y, 0});
        };
        screen.handle_command = [](void*, KingdomsWindow&, const screens::KeyPress&) { return 0; };
        screen.set_active = [](void*, KingdomsWindow& w, oa_ref32) { w.active = 1; };
        screen.view_size = [](void*) {
            return frontend::profiles::ViewSize{view_width, view_height};
        };
        screen.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
            w.left = x;
            w.top = y;
        };
        screen.parent_enabled = [](void*, const KingdomsWindow& w) { return w.enabled; };
        // The menu draws and processes input on one thread. Its cursor belongs to the app.
        screen.text_lock = [](void* p) { return self(p).desktop.desktop; };
        screen.text_acquire = [](void*, oa_ref32) {};
        screen.text_release = [](void*, oa_ref32) {};
        screen.help_caption = [](void* p, oa_ref32, oa_ref32, int32_t*) {
            return self(p).root.help.text.text.c_str();
        };
        screen.reserve_text = [](void* p, KingdomsStringObject& line, uint32_t size, int32_t) {
            line.characters = self(p).take(size + 1);
            line.capacity = size + 1;
            return true;
        };
        screen.text_of = [](void* p, const KingdomsStringObject& line) {
            return &self(p).at<char>(line.characters);
        };
        screen.release_caption = [](void*, const char*) {};
        screen.clear_caption = [](void*, KingdomsWindow& w, int32_t) { w.help_text = -1; };
        screen.cursors = [](void* p) -> std::span<const oa_ref32> { return self(p).cursors; };
        screen.cursor.context = this;
        screen.cursor.interface.context = this;
        screen.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return self(p).ui; };
        screen.cursor.interface.release = [](void*) {};
        screen.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return self(p).draw; };
        screen.cursor.release = [](void*) {};
        screen.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        screen.cursor.cursor = [](void*, KingdomsUi&) { return 0; };
        screen.cursor.select = [](void*, oa_ref32) {};
        screen.apply_cursor = [](void*, oa_ref32) {};
        screen.lookup = [](void*, const char* key) { return key; };
        menus.ui = &ui;
        menus.images.context = this;
        menus.images.store_pixels = [](void* p, oa_ref32, uint32_t w, uint32_t h, oa_ref32 bytes) {
            auto& s = self(p);
            s.width = static_cast<int32_t>(w);
            s.pixels.resize(static_cast<size_t>(w) * h);
            std::memcpy(s.pixels.data(), &s.at<char>(bytes), s.pixels.size() * sizeof(uint16_t));
            return 0;
        };
        menus.images.claim = [](void*, oa_ref32, int32_t surface, uint32_t) { return surface; };
        desktop.hooks.add_image = [](void*, int32_t) {};
        desktop.hooks.release_image = [](void*, int32_t) {};
    }

    void bind_load() {
        dialogs.context = this;
        dialogs.mission_kind = [](void* p, uint32_t) {
            return static_cast<int32_t>(self(p).session.mode);
        };
        dialogs.prepare_campaign = [](void* p) { self(p).request.campaign.clear(); };
        dialogs.set_campaign = [](void* p, uint32_t, const char* name) {
            self(p).request.campaign = name;
        };
        dialogs.mission_ready = [](void* p, uint32_t) {
            auto& s = self(p);
            return static_cast<int32_t>(
                s.assets.read_if_present("camps/" + s.request.campaign, LoosePolicy::prefer_loose)
                    .has_value()
            );
        };
        // The session owner switches books after accepting the request.
        dialogs.count_campaign_files = [](void*) -> uint8_t { return 0; };
        dialogs.prepare_box = [](void*, frontend::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        dialogs.fill_box =
            [](void* p, frontend::KingdomsMesgBox*, const char* key, int32_t, void (*)(int32_t)) {
                auto& s = self(p);
                s.notice = key;
                // A refused name is typed anew after the box, wherever the keys went before it.
                s.editing = s.dialog && !s.dialog->loading;
            };
        dialogs.text_object = [](void* p) { return &self(p).lock; };
        dialogs.bind_text = [](void*, frontend::TextLock* value) { return value; };
        dialogs.pop_text = [](void*, frontend::TextLock*) {};
        dialogs.read_saved_name = [](void* p, void*) {
            auto& s = self(p);
            return s.selected_leaf().c_str();
        };
        dialogs.compose_saved_name = [](void*, void*, const char* name) { return name; };
        dialogs.load_script = [](void* p, const char* path) {
            auto& s = self(p);
            s.request.path = s.selected_path();
            s.saved = data::persist::save_open_kingdoms_saved_game(path, s.menus.files);
            return static_cast<uint32_t>(s.saved != nullptr);
        };
        dialogs.release_script = [](void* p, uint32_t) { self(p).saved.reset(); };
        dialogs.open_section = [](void* p, uint32_t, const char* name) {
            return static_cast<int32_t>(bank::bank_open_account(self(p).saved.get(), name));
        };
        dialogs.has_iron_plague = [](void* p) -> uint8_t {
            return static_cast<uint8_t>(
                self(p).assets.read_if_present("camps/the iron plague.tdf").has_value()
            );
        };
        dialogs.read_number = [](void* p, uint32_t, const char* key, int32_t value) {
            return bank::bank_get_int(self(p).saved.get(), key, value);
        };
        dialogs.read_text = [](void* p, uint32_t, const char* key, int32_t) {
            return bank::bank_get_text(self(p).saved.get(), key, nullptr);
        };
        dialogs.has_key = [](void* p, uint32_t, const char* key) {
            return static_cast<int32_t>(bank::bank_has_field(self(p).saved.get(), key));
        };
        dialogs.mission_exists = [](void* p, uint32_t, const char* name) {
            auto& state = self(p);
            if (state.session.mode == SaveMode::campaign && state.session.chapter)
                return static_cast<int32_t>(state.session.chapter(state.request.campaign, name));
            return static_cast<int32_t>(installed_skirmish_map(state.assets, name ? name : ""));
        };
        dialogs.apply_max_units = [](void* p, int32_t limit) { self(p).request.max_units = limit; };
        dialogs.find_window = [](void*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        dialogs.close_battle_window = [](void*) {};
        dialogs.report_load = [](void* p, int32_t ok) {
            self(p).result = ok ? Action::load : Action::corrupt;
        };
        dialogs.abandon_load = [](void* p) { self(p).request.path.clear(); };
        dialogs.strings.context = this;
        dialogs.strings.allocate = desktop.store.allocate;
        dialogs.strings.bytes = desktop.store.bytes;
        dialogs.lookup = screen.lookup;
        dialogs.open_screen = [](void* p, void*, const char*, int32_t) {
            self(p).result = Action::corrupt;
        };
        dialogs.choose_skirmish = [](void*, frontend::FrontMenu*) {};
    }

    void bind_edit() {
        hooks.set_name = [](void* p, KingdomsSingleEdit& line, const char* name) {
            auto& s = self(p);
            if (s.stepping)
                return;
            s.edit_source = s.selected_path();
            gui::set_edit_line(line, s.shortened_name(name), s.desktop.store);
        };
    }

    /// Tells how much room a text leaves in the name's control.
    ///
    /// @param text the text, in the control's font
    /// @return the pixels left between the insets, negative when it is too wide
    int32_t name_room(const std::string& text) {
        return gui::panel::line_room(child(root, "GameName"), text, session.text_width);
    }

    /// Cuts a saved game's name at its end until the control shows all of it with room to spare.
    std::string shortened_name(std::string name) {
        return gui::panel::shortened_line(
            child(root, "GameName"), std::move(name), session.text_width
        );
    }

    void clear_preview() {
        pixels.clear();
        for (auto name : {"Side", "Map", "GameTime"})
            caption(child(root, name), "", 0);
    }

    void notify(oa_ref32 parent, const gui::WindowNotify& note) {
        if (parent == slider_slot) {
            ops::slider_on_notify(&slider(), &note, access());
            return;
        }
        if (parent == dialog->list && note.source == slider_slot) {
            ops::list_on_notify(&list(), &note, access());
            return;
        }
        if (parent != ref(dialog))
            return;
        if (note.source == dialog->list)
            clear_preview();
        ui_commit_save_name(*dialog, {static_cast<uint32_t>(note.code), note.source}, menus);
        if (dialog->dialog.help.window.close && result == Action::none)
            result = Action::cancel;
    }

    void button(KingdomsWindow& w, const gui::WindowMessage& event) {
        const bool scroll_button = w.calls == static_cast<oa_ref32>(Kind::scroll_button);
        if (event.code == codes.left_down || event.code == codes.left_double) {
            if (scroll_button)
                ops::scroll_button_left_down(&w, gui::toolkit_rules::controls, access());
            else
                (void)gui::press_button(desktop, w);
        } else if (event.code == codes.left_up) {
            if (scroll_button)
                (void)gui::sbutton_handle_release(&w, &event, access());
            else
                (void)gui::release_button(desktop, w, event);
        } else if (event.code == codes.mouse_move) {
            if (scroll_button) {
                auto& move = at<gui::WindowMessage>(movement);
                move = event;
                (void)gui::sbutton_track_pointer(&w, &move, access());
            } else
                (void)gui::track_button(desktop, w, &event);
        }
    }

    void input(gui::WindowMessage event, gui::LineModifiers held) {
        if (event.code == codes.key_down) {
            if (event.key == keys.enter || event.key == keys.escape) {
                screens::KeyPress press{};
                press.key = event.key;
                // Enter has a game to load or a name to check before the dialog closes.
                closing = event.key == keys.escape;
                (void)screens::activate_help_key(dialog->dialog.help, &press, counts, screen);
                closing = false;
            } else if (event.key == keys.tab) {
                // The name and the list are the only two controls that take the keys, so
                // Tab and Shift+Tab both go to the other one. Loading has no name.
                editing = !editing && !dialog->loading;
            } else if (editing && gui::edits_line(event.key)) {
                std::function<bool(const std::string&)> fits;
                if (session.text_width)
                    fits = [this](const std::string& text) { return name_room(text) >= 0; };
                if (gui::edit_line_key(edit(), event, desktop.store, held, fits))
                    edit_source.clear();
            } else if (
                // While the name has the keys, the list takes none of them.
                !editing &&
                (event.key == keys.up || event.key == keys.down || event.key == keys.home ||
                 event.key == keys.end || event.key == keys.page_up || event.key == keys.page_down)
            ) {
                stepping = event.key == keys.up || event.key == keys.down;
                (void)gui::list_box_on_key(list(), &event, menus.selection, desktop);
                stepping = false;
            }
            return;
        }
        // Input is in the view. The installed child rectangles stay in file coordinates.
        const auto& panel_window = dialog->dialog.help.window;
        event.x -= panel_window.left - root.x;
        event.y -= panel_window.top - root.y;
        pointer_x = event.x;
        pointer_y = event.y;
        if (auto* captured = gui::desktop_captured(desktop)) {
            if (captured != &slider().window)
                button(*captured, event);
            else if (event.code == codes.left_up)
                ops::slider_left_up(&slider(), access());
            else if (event.code == codes.mouse_move)
                ops::slider_mouse_move(&slider(), &event, access());
            return;
        }
        if (event.code != codes.left_down && event.code != codes.left_double)
            return;
        auto& box = list();
        auto& bar = slider();
        const auto hit = [&](KingdomsWindow& w) {
            return gui::window_contains(desktop, w, event.x, event.y);
        };
        if (bar.window.enabled && hit(bar.window)) {
            for (auto name : {"incbutton", "decbutton", "sbutton"}) {
                auto& part = control(name);
                if (hit(part)) {
                    button(part, event);
                    return;
                }
            }
            ops::slider_left_down(&bar, &event, access());
            return;
        }
        if (hit(box.window) && !hit(bar.window)) {
            // The name keeps the keys: letters typed after the press go on in it.
            const auto index = box.first_visible + (event.y - box.window.top) / row_height;
            if (index < box.first_visible || index > box.last_visible || index >= box.item_count)
                return;
            if (box.selection != index)
                ops::list_box_select(&box, index, access());
            if (event.code == codes.left_double)
                access().deliver_notify(
                    &dialog->dialog.help.window, &box.window, double_click, 0, &event
                );
            return;
        }
        for (const auto& item : root.children) {
            auto& w = control(item.name.text.c_str());
            if (!hit(w))
                continue;
            if (item.kind == Kind::button)
                button(w, event);
            if (item.kind == Kind::single_edit)
                editing = true;
            return;
        }
    }

    /// Repeats the part of the list's bar that a held button keeps pressed.
    ///
    /// @return whether the list has moved
    bool pulse() {
        auto* held = gui::desktop_captured(desktop);
        if (!held)
            return false;
        const auto first = list().first_visible;
        if (held == &slider().window)
            ops::slider_pulse(&slider(), access());
        else if (
            (held == &control("incbutton") || held == &control("decbutton")) &&
            held->state_index == ops::face::pressed
        )
            ops::window_notify_parent(held, gui::toolkit_rules::activated_code, 0, access());
        return list().first_visible != first;
    }

    State(const AssetStore& store, SaveSession saves, std::string_view button_name)
        : assets(store), session(std::move(saves)) {
        if (button_name != "LoadGame" && button_name != "SaveGame")
            throw std::invalid_argument("Unknown saved-game action.");
        if (session.folder.empty() || !session.accept)
            throw std::invalid_argument(
                "A saved-game dialog needs a profile and request receiver."
            );
        request.mode = session.mode;
        menus.profile = menus.campaign = session.player.c_str();
        scan(button_name == "LoadGame");
        constexpr size_t panel_bytes = 1024 * 1024;
        constexpr size_t row_bytes = 1024;
        if (files.size() > (UINT32_MAX - panel_bytes) / row_bytes)
            throw std::runtime_error("Too many saved games.");
        storage.resize(panel_bytes + files.size() * row_bytes);
        auto& arena = desktop.store;
        arena.context = this;
        arena.bytes = [](void* p, oa_ref32 slot) { return &self(p).at<uint8_t>(slot); };
        arena.allocate = [](void* p, uint32_t size) {
            auto& s = self(p);
            s.temporary = s.take(size);
            return s.temporary;
        };
        // Radar pixels are the last allocation until the preview takes its copy.
        // The panel and its rows are retained until the next list or dialog.
        arena.release = [](void* p, oa_ref32 slot) {
            auto& s = self(p);
            if (slot && slot == s.temporary) {
                s.used = slot;
                s.temporary = 0;
            }
        };
        arena.reference_of = [](void* p, const void* ptr) { return self(p).ref(ptr); };
        arena.name_text = [](void* p, oa_ref32 slot) { return &self(p).at<char>(slot); };
        desktop.desktop = take(sizeof(KingdomsUiBlock));
        movement = take(sizeof(gui::WindowMessage));
        auto& h = desktop.hooks;
        h.context = this;
        h.is_class = [](void* p, oa_ref32 slot, const char* kind) {
            const auto type = static_cast<Kind>(self(p).at<KingdomsWindow>(slot).calls);
            const std::string_view name(kind);
            return (type == Kind::static_widget && name == "Static") ||
                   (type == Kind::list_box && name == "ListBox") ||
                   (type == Kind::slider && name == "Slider") ||
                   (type == Kind::group_box && name == "GroupBox") ||
                   (type == Kind::single_edit && name == "SingleEdit");
        };
        h.contains = [](void* p, oa_ref32 slot, int32_t x, int32_t y) {
            auto& s = self(p);
            return gui::window_contains(s.desktop, s.at<KingdomsWindow>(slot), x, y);
        };
        h.play_sound = [](void* p, int32_t handle) {
            const auto& s = self(p);
            if (handle > 0 && s.session.sound)
                s.session.sound(s.sounds.at(static_cast<size_t>(handle) - 1), s.closing);
        };
        h.notify = [](void* p, oa_ref32 parent, const gui::WindowNotify* note) {
            self(p).notify(parent, *note);
        };
        h.track_pressed = [](void* p, oa_ref32 slot) {
            return self(p).at<KingdomsWindow>(slot).state_index == ops::face::pressed;
        };
        bind_files();
        bind_screen();
        bind_rows();
        bind_edit();
        bind_load();
        BattleMenu pause{};
        const auto sender = take(sizeof(KingdomsWindow));
        at<KingdomsWindow>(sender).name = text(button_name);
        ui_bind_pause_menu(pause, {1, sender}, menus);
        if (!dialog || dialog->dialog.help.window.close)
            result = Action::cancel;
        else
            editing = !dialog->loading;
    }

    Widget panel() {
        Widget shown = root;
        shown.children.clear();
        if (!dialog)
            return shown;
        const std::string help(gui::panel::help_at(root.children, pointer_x, pointer_y));
        for (auto item : root.children) {
            auto& w = control(item.name.text.c_str());
            if (item.kind == Kind::list_box) {
                auto& box = list();
                auto toolkit = access();
                for (int32_t i = 0; i < box.item_count; ++i) {
                    auto* row = toolkit.child_at(&box.window, i + 1);
                    if (!row->enabled)
                        continue;
                    auto& group = rows.at(static_cast<size_t>(i));
                    auto label = child(group, "FileName");
                    label.y = row->top;
                    label.active = i == box.selection;
                    if (label.active) {
                        // The shade spans the row. Its caption has an inset on each side.
                        auto& selected = shown.children.emplace_back(group);
                        selected.children.clear();
                        selected.y = row->top;
                        selected.active = 1;
                        selected.hittable = 0;
                    }
                    shown.children.push_back(std::move(label));
                }
                const auto& bar = child(item, "slider");
                Widget track = bar;
                track.children.clear();
                track.state = slider().window.state_index;
                shown.children.push_back(std::move(track));
                for (auto part : bar.children) {
                    auto& button_record = control(part.name.text.c_str());
                    part.kind = Kind::button;
                    part.y = button_record.top;
                    part.state = button_record.state_index;
                    shown.children.push_back(std::move(part));
                }
                continue;
            }
            if (item.kind == Kind::single_edit) {
                const auto& line = edit();
                caption(item, &at<char>(line.text.characters), 0);
                item.edit_text = item.texts[static_cast<size_t>(item.state)].text;
                item.active = editing;
                item.caret = line.caret;
                item.selection_start = line.selection_start;
                item.selection_end = line.selection_end;
            }
            if (item.kind == Kind::button)
                item.state = w.state_index;
            if (item.name.text == "HelpText")
                caption(item, language::wording(nullptr, help.c_str()), wrapped);
            shown.children.push_back(std::move(item));
        }
        const auto& window = dialog->dialog.help.window;
        shown.x = window.left;
        shown.y = window.top;
        for (auto& item : shown.children) {
            item.x += shown.x - root.x;
            item.y += shown.y - root.y;
        }
        return shown;
    }
};

Chooser::Chooser(const AssetStore& assets, SaveSession session, std::string_view button)
    : state_(std::make_unique<State>(assets, std::move(session), button)) {
}

Chooser::~Chooser() = default;

void Chooser::input(const gui::WindowMessage& event, gui::LineModifiers held) {
    if (state_->result != Action::none)
        return;
    state_->notice.clear();
    state_->input(event, held);
    if (state_->result == Action::load || state_->result == Action::save) {
        state_->request.loading = state_->result == Action::load;
        state_->session.accept(state_->request);
    }
}

bool Chooser::covers(int32_t x, int32_t y) const {
    if (!state_->dialog)
        return false;
    const auto& window = state_->dialog->dialog.help.window;
    Widget shown;
    shown.x = window.left;
    shown.y = window.top;
    shown.width = window.width;
    shown.height = window.height;
    return gui::panel::stands_at(shown, x, y);
}

bool Chooser::pulse(uint32_t count) {
    bool moved = false;
    for (; count != 0 && state_->result == Action::none; --count)
        moved = state_->pulse() || moved;
    return moved;
}

Widget Chooser::panel() const {
    return state_->panel();
}

Chooser::Action Chooser::action() const {
    return state_->result;
}

std::string Chooser::take_notice() {
    return std::exchange(state_->notice, {});
}

std::span<const uint16_t> Chooser::radar() const {
    if (state_->pixels.empty())
        return {};
    auto& view = state_->at<KingdomsWindow>(state_->dialog->radar);
    if (state_->access().image_at(view, view.state_index) != 0)
        return {};
    return state_->pixels;
}

int32_t Chooser::radar_width() const {
    return state_->width;
}

} // namespace oa::kingdoms::ui::screens_loadsave
