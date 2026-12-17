// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle desktop and screen services shared by the menu tests.
#pragma once

#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace oa::kingdoms::ui::ingame_menus {
using namespace std::string_view_literals;

struct Caption {
    KingdomsWindow* target{};
    std::string text{};
    int32_t style{};
};

/// A small desktop. Control references and the vectors of children live in the same store.
struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsMatchSettings rules{};
    KingdomsPlayerInfo player{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    screens::ScreenMenuState counts{};
    screens::ScreenHooks s{};
    frontend::DialogHooks dialogs{};
    gui::DesktopRecords desk{};
    MenuHooks hooks{};
    Menus menus{*game, rules, counts, s, dialogs, desk, hooks};
    BattleMenu menu{};
    frontend::GameInformation info{};
    frontend::InformationPage page{};
    frontend::OptionsRoot live{};
    frontend::OptionsHooks options{};
    frontend::messages::InterfaceSettings interface{};
    frontend::messages::MusicSettings music{};
    frontend::TextLock text_lock{};
    SaveLoadGame save{};
    LeaderBoard leaders{};
    oa_ref32 leader_widget = 25;
    oa_ref32 widget_stream{};
    oa_ref32 first_name{};
    oa_ref32 guide_child{}, detached_page{};
    int held_cursors{};
    bool empty_stem{};
    bool omit_numbers{};
    uint32_t radar_bytes = 20;
    uint8_t radar_width = 2;
    KingdomsListBox list{};
    KingdomsSingleEdit edit{};
    KingdomsWindow pattern{}, side{}, map{}, clock{}, radar{}, button{}, guide{}, brief{},
        settings{}, row{}, left{}, right{}, control{};
    std::array<int32_t, 2> frames{-1, -1};
    std::map<oa_ref32, void*> records{};
    std::map<oa_ref32, std::string> names{};
    std::map<oa_ref32, std::string> classes{};
    std::map<oa_ref32, std::vector<uint8_t>> blocks{};
    std::array<oa_ref32, 21> cursors{};
    std::vector<oa_ref32> selected_cursors{};
    std::vector<uint32_t> sizes{}, released{};
    std::vector<std::array<int32_t, 4>> holds{};
    std::vector<std::string> paths{}, events{}, reads{};
    std::vector<Caption> captions{};
    std::vector<gui::ListColour> colours{};
    std::vector<uint8_t> pixels{}, file{};
    std::vector<int32_t> added{}, dropped{};
    std::vector<std::streamoff> positions{};
    std::string proposed{}, message{}, saved{}, erased{}, copied{}, folder{}, checked{};
    char scratch[32]{};
    uint32_t next_vector = 1000;
    oa_ref32 next_block = 300;
    uint32_t fail_size{};
    oa_ref32 hold_block = 94, query_result = 94;
    int32_t kind = 3;
    oa_ref32 briefing = 1;
    int locks{}, moves{}, opened{}, filled{}, bound{}, shown{}, resumed{}, cancelled{},
        list_queries{};
    int32_t chooser = -1;
    bool found = true, correct = true, button_present = true, load_ok = true;

    /// Recovers the desktop associated with a callback.
    /// @param p callback context
    /// @return the owning fixture
    static Fixture& get(void* p) { return *static_cast<Fixture*>(p); }

    /// Registers a three-state control in the desktop store.
    /// @param ref control reference
    /// @param[out] w control record
    /// @param name installed name
    /// @param type window class
    void widget(oa_ref32 ref, KingdomsWindow& w, const char* name, const char* type) {
        records[ref] = &w;
        names[ref] = name;
        classes[ref] = type;
        w.name = ref;
        w.state_index = 2;
        w.state_count = 3;
    }

    /// Builds a vector of child references in desktop memory.
    /// @param[in,out] parent window whose child list is replaced
    /// @param entries child references in drawing order
    void children(KingdomsWindow& parent, std::initializer_list<oa_ref32> entries) {
        parent.children_begin = next_vector;
        for (auto ref : entries) {
            auto& bytes = blocks[next_vector];
            bytes.resize(4);
            std::memcpy(bytes.data(), &ref, 4);
            records[next_vector] = bytes.data();
            next_vector += 4;
        }
        parent.children_end = next_vector;
        parent.children_cap = next_vector;
    }

    /// Attaches the controls needed by the last screen requested.
    /// @param[in,out] w screen root
    void load(KingdomsWindow& w) {
        const auto path = paths.back();
        if (path == "guis\\F2MenuMultiPlayer.gui" && button_present)
            children(w, {22});
        if (path == "guis\\GameInformation.gui")
            children(w, {18, 19, 20});
        if (path == "guis\\GameSettings.gui")
            children(w, {10, 11});
        if (path == "guis\\SaveGame.gui" || path == "guis\\LoadGame.gui")
            children(w, {10, 11, 12, 13, 14, 15, 16});
    }

    /// Reserves a block visible to desktop callbacks.
    /// @param size bytes requested
    /// @return a reference or zero for a failed request
    oa_ref32 allocate(uint32_t size) {
        sizes.push_back(size);
        if (size == fail_size)
            return 0;
        const auto id = size == 8 || size == 4       ? hold_block
                        : size == 153 || size == 297 ? 123u
                                                     : next_block++;
        auto& block = blocks[id];
        block.resize(size);
        records[id] = block.data();
        return id;
    }

    /// Reads a typed record from the desktop.
    /// @tparam T type stored at the reference
    /// @param ref desktop reference
    /// @return the stored record
    template <class T>
    T& object(oa_ref32 ref) {
        return *static_cast<T*>(records.at(ref));
    }

    /// Binds the game, player, screen methods and desktop store.
    Fixture() {
        game->mission = 37;
        menus.ui = &ui;
        menus.banner_calls = 41;
        menus.f2_calls = 42;
        menus.settings_calls = 43;
        menus.diplomacy_calls = 44;
        menus.exit_calls = 45;
        menus.save_calls = 46;
        dialogs.info_calls = 47;
        dialogs.multiplayer_calls = 48;
        dialogs.reject_calls = 49;
        widget(10, pattern, "SettingTemplate", "GroupBox");
        widget(11, list.window, "SettingsListbox", "ListBox");
        widget(12, side, "Side", "Static");
        widget(13, map, "Map", "Static");
        widget(14, clock, "GameTime", "Static");
        widget(15, radar, "RadarView", "Static");
        widget(16, edit.window, "GameName", "SingleEdit");
        widget(17, button, "", "Button");
        widget(18, guide, "PanelPlacementGuide", "GroupBox");
        widget(19, brief, "Briefing", "RadioButton");
        widget(20, settings, "GameSettings", "RadioButton");
        widget(21, menu.dialog.help.window, "F2Menu", "F2Menu");
        widget(22, control, "Control", "Button");
        widget(23, left, "Attribute", "Static");
        widget(24, right, "Setting", "Static");
        widget(25, row, "row", "GroupBox");
        records[26] = &player;
        records[27] = &page;
        records[28] = &interface;
        records[29] = &music;
        records[30] = &frames[0];
        records[34] = &frames[1];
        records[35] = &info;
        records[36] = const_cast<char*>("Old.tak\0Harbor.tak");
        children(row, {23, 24});
        children(info.window, {18, 19, 20});
        records[40] = &guide_child;
        guide.children_begin = 40;
        guide.children_end = 40;
        guide.children_cap = 44;
        guide.width = 500;
        guide.height = 400;
        radar.frame_begin = 30;
        radar.frame_end = 38;
        radar.state_count = 2;
        save.list = 11;
        save.side = 12;
        save.map = 13;
        save.time = 14;
        save.radar = 15;
        save.edit = 16;
        save.names = 36;
        std::memcpy(save.folder, "SavedGames", sizeof "SavedGames");
        desk.store.context = this;
        desk.store.bytes = [](void* p, oa_ref32 ref) {
            return static_cast<uint8_t*>(get(p).records.at(ref));
        };
        desk.store.reference_of = [](void* p, const void* address) -> oa_ref32 {
            for (auto [id, ptr] : get(p).records)
                if (address == ptr)
                    return id;
            OA_CHECK(false);
            return 0;
        };
        desk.store.name_text = [](void* p, oa_ref32 id) { return get(p).names.at(id).data(); };
        desk.store.allocate = [](void* p, uint32_t size) { return get(p).allocate(size); };
        desk.store.release = [](void* p, oa_ref32 id) {
            if (id == get(p).save.names)
                OA_CHECK(get(p).save.dialog.help.window.calls == get(p).menus.save_calls);
            get(p).released.push_back(id);
            get(p).events.push_back("free");
        };
        desk.hooks.context = this;
        desk.hooks.desktop_remove = [](void* p, oa_ref32 ref) { get(p).detached_page = ref; };
        desk.hooks.is_class = [](void* p, oa_ref32 ref, const char* name) {
            auto& f = get(p);
            return f.classes.at(ref) == name && (ref != 21 || f.correct);
        };
        desk.hooks.add_image = [](void* p, int32_t image) { get(p).added.push_back(image); };
        desk.hooks.release_image = [](void* p, int32_t image) { get(p).dropped.push_back(image); };
        s.context = this;
        s.file_size = [](void* p, const char* path) {
            get(p).paths.emplace_back(path);
            return 1u;
        };
        s.take_bytes = [](void* p, uint32_t size) {
            if (size == 4) {
                ++get(p).held_cursors;
                return 0u;
            }
            return 88u;
        };
        s.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
        s.make_stream = [](void*, uint32_t) { return 73u; };
        s.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        s.finish_stream = [](void* p, oa_ref32 stream) {
            OA_CHECK(stream == 73);
            get(p).events.push_back("finish");
        };
        s.destroy_stream = [](void*, oa_ref32, int32_t) {};
        s.release_bytes = [](void*, oa_ref32) {};
        s.build_widget = [](void* p, oa_ref32 stream, oa_ref32& slot) {
            auto& f = get(p);
            OA_CHECK(slot == 0);
            f.widget_stream = stream;
            f.events.push_back("widget");
            if (f.leader_widget)
                slot = f.leader_widget;
        };
        s.construct_static = [](void* p, KingdomsWindow&) { get(p).events.push_back("static"); };
        s.prepare_load = [](void* p, oa_ref32 stream, int32_t*) {
            OA_CHECK(stream == 73);
            get(p).events.push_back("prepare");
        };
        s.load_static = [](void* p, KingdomsWindow& w, oa_ref32 stream) {
            OA_CHECK(w.calls == get(p).menus.banner_calls && stream == 73);
            get(p).events.push_back("load");
        };
        s.construct_dialog = [](void* p, KingdomsWindow&) { get(p).events.push_back("construct"); };
        s.construct_panel = s.construct_dialog;
        s.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) { return 7u; };
        s.release_brush = [](void*, oa_ref32) {};
        s.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) { get(p).load(w); };
        s.load_panel = s.load_dialog;
        s.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        s.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        s.view_size = [](void*) { return frontend::profiles::ViewSize{800, 600}; };
        s.windows.context = this;
        s.windows.move = [](void* p, KingdomsWindow& w, int32_t x, int32_t y) {
            ++get(p).moves;
            w.left = x;
            w.top = y;
        };
        s.parent_enabled = [](void*, const KingdomsWindow& w) { return w.enabled; };
        s.text_lock = [](void*) { return 5u; };
        s.text_acquire = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 5);
            ++get(p).locks;
            get(p).events.push_back("enter");
        };
        s.text_release = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 5);
            --get(p).locks;
            get(p).events.push_back("leave");
        };
        s.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) { return ""; };
        s.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return true; };
        s.text_of = [](void* p, const KingdomsStringObject&) { return get(p).scratch; };
        s.release_caption = [](void*, const char*) {};
        s.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        s.release_text = [](void*, KingdomsStringObject&) {};
        s.release_dialog = [](void* p, KingdomsWindow&) { get(p).events.push_back("destroy"); };
        s.query_desktop = [](void* p, oa_ref32 ref, int32_t a, int32_t b, int32_t c, int32_t d) {
            auto& f = get(p);
            OA_CHECK(ref == f.hold_block);
            f.holds.push_back({a, b, c, d});
            return f.query_result;
        };
        s.release_desktop = [](void* p, oa_ref32 ref) {
            auto& f = get(p);
            f.released.push_back(ref);
            if (ref == f.menu.held)
                OA_CHECK(f.menu.dialog.help.window.calls == f.menus.f2_calls && !f.menus.f2_open);
            f.events.push_back("detach");
        };
        s.show_cursor = [](void* p) { ++get(p).shown; };
        cursors[19] = 119;
        cursors[20] = 120;
        s.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        s.cursor.context = this;
        s.cursor.interface.context = this;
        s.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).ui; };
        s.cursor.interface.release = [](void*) {};
        s.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
        s.cursor.release = [](void*) {};
        s.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        s.cursor.cursor = [](void*, KingdomsUi&) { return 13; };
        s.cursor.select = [](void* p, oa_ref32 ref) { get(p).selected_cursors.push_back(ref); };
        s.apply_cursor = [](void*, oa_ref32) {};
        s.lookup = [](void*, const char* key) { return key; };
        s.set_caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            get(p).captions.push_back({&w, text ? text : "", style});
            get(p).events.push_back("caption");
        };
        s.prepare_list = [](void*, KingdomsListBox& l) {
            l.item_count = 0;
            l.selection = -1;
        };
        s.place_row = [](void* p, KingdomsListBox& l, KingdomsWindow& w) {
            OA_CHECK(&w == &get(p).row);
            ++l.item_count;
        };
        menus.selection.layout_slider = [](void*, KingdomsListBox&) {};
        menus.selection.notice_selection = [](void*, KingdomsListBox&) {};
        dialogs.context = this;
        dialogs.mission_kind = [](void* p, uint32_t mission) {
            OA_CHECK(mission == 37);
            return get(p).kind;
        };
        dialogs.find_window = [](void* p, const char* name, const char* type) -> KingdomsWindow* {
            if (name != "F2Menu"sv)
                return nullptr;
            auto& f = get(p);
            OA_CHECK(type == "Dialog"sv && f.locks == 1);
            f.events.push_back("find");
            return f.found ? &f.menu.dialog.help.window : nullptr;
        };
        dialogs.open_briefing =
            [](void* p, screens::HelpPrefix* target, frontend::GameInformation* owner) {
                auto& f = get(p);
                OA_CHECK(f.records.at(123) == target && f.records.at(300) == owner);
                ++f.bound;
                return 123u;
            };
        hooks.context = this;
        hooks.resume = [](void* p) { ++get(p).resumed; };
        hooks.choose_save = [](void* p, int32_t choice) { get(p).chooser = choice; };
        hooks.cancel_command = [](void* p, KingdomsGame& game) {
            OA_CHECK(&game == get(p).game.get());
            ++get(p).cancelled;
        };
        hooks.briefing = [](void* p, oa_ref32 mission) {
            OA_CHECK(mission == 37);
            return get(p).briefing;
        };
        hooks.map_name = [](void*, oa_ref32 mission) {
            OA_CHECK(mission == 37);
            return "Forest";
        };
        hooks.alliances = [](void* p, Diplomacy& d) {
            OA_CHECK(d.dialog.help.window.calls == 44);
            ++get(p).bound;
        };
        hooks.watchers = [](void* p, ControlDialog& d) {
            OA_CHECK(
                d.dialog.help.window.calls == get(p).dialogs.multiplayer_calls &&
                get(p).menus.control_open == 1
            );
            ++get(p).bound;
        };
        hooks.write_row = [](void* p, std::ostream& out, KingdomsWindow& w) {
            OA_CHECK(&w == &get(p).pattern && !w.close);
            out << "row";
        };
        hooks.read_row = [](void* p, std::istream& in) -> KingdomsWindow& {
            auto& f = get(p);
            f.positions.push_back(in.rdbuf()->pubseekoff(0, std::ios::cur, std::ios::in));
            if (!in.fail()) {
                std::string text;
                in >> text;
                OA_CHECK(text == "row");
            }
            return f.row;
        };
        bind_options();
        bind_saves();
    }

    /// Binds the option pages and their editable settings.
    void bind_options() {
        menus.options = &live;
        menus.option_hooks = &options;
        live.interface_options = 28;
        live.music = 29;
        music.enabled = 6;
        options.store.context = this;
        options.store.allocate = [](void*, uint32_t) { return 27u; };
        options.store.bytes = desk.store.bytes;
        options.open_options_file =
            [](frontend::OptionsDialog&, const char* file, int32_t, int32_t, int32_t) {
                OA_CHECK(file == "Options.gui"sv);
            };
        options.prepare_edited = [](frontend::OptionsRoot&) {};
        options.copy_options = [](frontend::OptionsRoot& to, const frontend::OptionsRoot& from) {
            to = from;
        };
        options.make_interface_page = [](oa_ref32 ref,
                                         int32_t,
                                         frontend::OptionsDialog&,
                                         frontend::messages::InterfaceSettings&) { return ref; };
        options.refresh_page = [](KingdomsWindow&) {};
        options.find_child = [](KingdomsWindow&, const char*, const char*) { return 22u; };
    }

    /// Binds the file and save-list services to the in-memory bank.
    void bind_saves() {
        menus.files.context = this;
        menus.files.read_file = [](void* p, const char* path, bank::ByteImage* out) {
            auto& f = get(p);
            f.reads.emplace_back(path);
            f.events.push_back("read");
            return !f.file.empty() && bank::byte_image_assign(
                                          out, f.file.data(), static_cast<uint32_t>(f.file.size())
                                      );
        };
        menus.brushes.context = this;
        menus.brushes.set_highlight = [](void* p, KingdomsListBox& list, gui::ListColour colour) {
            OA_CHECK(&list == &get(p).list);
            get(p).colours.push_back(colour);
            list.selected_brush = 31;
        };
        menus.brushes.set_focused_highlight =
            [](void* p, KingdomsListBox& list, gui::ListColour colour) {
                OA_CHECK(list.selected_brush == 31);
                get(p).colours.push_back(colour);
                list.row_brush = 32;
            };
        menus.images.context = this;
        menus.images.store_pixels =
            [](void* p, oa_ref32, uint32_t width, uint32_t height, oa_ref32 pixels) {
                auto& f = get(p);
                OA_CHECK(width == 2 && height == 3 && f.locks == 1);
                f.pixels = f.blocks.at(pixels);
                return 78;
            };
        menus.images.claim = [](void*, oa_ref32, int32_t surface, uint32_t flags) {
            OA_CHECK(surface == 78 && flags == 0x812);
            return 79;
        };
        hooks.fill_names = [](void* p, SaveLoadGame& d, std::istream& in) {
            auto& f = get(p);
            f.first_name = d.names;
            ++f.filled;
            f.events.push_back("fill");
            if (!f.paths.empty()) {
                std::string text;
                in >> text;
                OA_CHECK(text == "row");
            }
            d.names = 36;
        };
        hooks.filename = [](void* p, oa_ref32 ref, int32_t index) -> const char* {
            auto& f = get(p);
            ++f.list_queries;
            OA_CHECK(ref == 36);
            return index == 0 ? "Old.tak" : f.empty_stem ? ".tak" : "Harbor.tak";
        };
        hooks.erase = [](void* p, const char* path) { get(p).erased = path; };
        hooks.make_folder = [](void* p, const char* folder) { get(p).folder = folder; };
        hooks.valid_name = [](void* p, const char* name) -> uint8_t {
            get(p).checked = name;
            return name == "Fleet"sv;
        };
        hooks.save_path = [](void*,
                             char (&path)[256],
                             const char* folder,
                             const char* name,
                             const char* extension) {
            std::snprintf(path, 256, "%s\\%s.%s", folder, name, extension);
        };
        hooks.write_summary = [](void* p, const char* path, const char* description, int32_t flag) {
            get(p).saved = path;
            OA_CHECK(description == "No Description"sv && flag == 0);
        };
        hooks.set_name = [](void* p, KingdomsSingleEdit& edit, const char* name) {
            auto& f = get(p);
            OA_CHECK(&edit == &f.edit);
            f.copied = name;
            edit.text.length = static_cast<uint32_t>(f.copied.size());
            f.records[38] = f.copied.data();
            edit.text.characters = 38;
        };
        dialogs.prepare_box = [](void*, frontend::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        dialogs.fill_box = [](void* p,
                              frontend::KingdomsMesgBox*,
                              const char* text,
                              int32_t kind,
                              void (*answer)(int32_t)) {
            OA_CHECK(kind == 1 && !answer);
            get(p).message = text;
        };
        dialogs.text_object = [](void* p) { return &get(p).text_lock; };
        dialogs.bind_text = [](void*, frontend::TextLock* lock) { return lock; };
        dialogs.pop_text = [](void*, frontend::TextLock*) {};
        dialogs.read_saved_name = [](void* p, void* source) -> const char* {
            OA_CHECK(source == &get(p).list);
            return get(p).list.selection == 1 ? "Harbor.tak" : "";
        };
        dialogs.compose_saved_name = [](void* p, void* slot, const char* name) {
            OA_CHECK(slot == get(p).records.at(36));
            return name;
        };
        dialogs.load_script = [](void* p, const char* path) {
            auto& f = get(p);
            ++f.opened;
            f.events.push_back("open");
            f.reads.emplace_back(path);
            return f.load_ok ? 77u : 0u;
        };
        dialogs.open_section = [](void*, uint32_t, const char*) { return 1; };
        dialogs.read_text = [](void*, uint32_t, const char*, int32_t) { return "forest"; };
        dialogs.mission_exists = [](void*, uint32_t, const char*) { return 1; };
        dialogs.has_key = [](void*, uint32_t, const char*) { return 0; };
        dialogs.close_battle_window = [](void*) {};
        dialogs.report_load = [](void* p, int32_t value) {
            OA_CHECK(value == static_cast<int32_t>(get(p).load_ok));
        };
        dialogs.abandon_load = [](void*) {};
        dialogs.strings.allocate = [](void*, uint32_t) { return 0u; };
    }

    /// Builds a saved game for the preview and load tests.
    /// @param ticks game time
    /// @param between whether the save is between missions
    /// @param include whether to write the summary
    /// @param description bank description
    /// @param bad whether to damage the radar image size
    void make_save(
        int32_t ticks,
        int32_t between,
        bool include = true,
        const char* description = "Kingdoms Saved Game v1",
        bool bad = false
    ) {
        bank::Bank b{};
        OA_CHECK(bank::bank_reset(&b));
        OA_CHECK(!bank::bank_open_account(&b, "Other"));
        OA_CHECK(bank::bank_set_int(&b, "Unused", 5));
        if (include) {
            OA_CHECK(!bank::bank_open_account(&b, "Summary"));
            OA_CHECK(bank::bank_set_text(&b, "Side", "Veruna"));
            OA_CHECK(bank::bank_set_text(&b, "Map", "Vale"));
            if (!omit_numbers) {
                OA_CHECK(bank::bank_set_int(&b, "Game Time", ticks));
                OA_CHECK(bank::bank_set_int(&b, "BetweenMissions", between));
            }
            OA_CHECK(!bank::bank_open_blob_name(&b, "Radar Image"));
            uint8_t bytes[] = {radar_width, 0, 0, 0, 3, 0, 0, 0,  1,  2,
                               3,           4, 5, 6, 7, 8, 9, 10, 11, 12};
            if (bad)
                bytes[3] = 255;
            OA_CHECK(bank::bank_blob_write(&b, bytes, radar_bytes) == radar_bytes);
        }
        bank::ByteImage out{};
        OA_CHECK(bank::bank_write_image(&b, description, false, &out, data::persist::bank_layout));
        if (out.data)
            file.assign(out.data, out.data + out.size);
        bank::byte_image_free(&out);
        bank::bank_destroy(&b);
    }
};

} // namespace oa::kingdoms::ui::ingame_menus
