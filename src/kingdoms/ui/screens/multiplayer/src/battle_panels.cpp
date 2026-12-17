// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "battle_panels.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace oa::kingdoms::ui::screens_multiplayer {
namespace {
using formats::gui::Widget;
using formats::gui::Kind;
using namespace std::literals;
namespace screens = frontend::screens;
namespace ops = gui::toolkit_ops;

Widget& named(Widget& root, std::string_view name) {
    return *std::ranges::find_if(root.children, [name](const auto& w) {
        return w.name.text == name;
    });
}

void flatten(Widget& root, Widget child) {
    auto nested = std::exchange(child.children, {});
    root.children.push_back(std::move(child));
    for (auto& w : nested)
        flatten(root, std::move(w));
}

void caption(Widget& w, std::string_view text, int32_t alignment) {
    auto slot = static_cast<std::size_t>(w.state);
    if (w.texts.size() <= slot)
        w.texts.resize(slot + 1);
    auto& label = w.texts[slot];
    label.text = {static_cast<int32_t>(text.size()), std::string(text)};
    label.alignment = alignment;
}

void move(Widget& w, int32_t dx, int32_t dy) {
    w.x += dx;
    w.y += dy;
    for (auto& child : w.children)
        move(child, dx, dy);
}
} // namespace

struct BattlePanels::Data {
    AssetStore& store;
    Session& session;
    const data::languages::TranslationTable& translations;
    screens::ScreenMenuState counts{};
    screens::ScreenHooks screen{};
    frontend::DialogHooks dialogs{};
    gui::DesktopRecords desktop{};
    ingame_menus::MenuHooks hooks{};
    ingame_menus::Menus owner;
    ingame_menus::BattleMenu* pause{};
    frontend::GameInformation* info{};
    Widget dialog{}, panel{};
    screens::WindowStack stack{};
    KingdomsUi ui{};
    KingdomsDrawPrefix drawing{};
    std::array<oa_ref32, 21> cursors{};
    int32_t cursor{};

    // F2, the information dialog and its current page share one desktop.
    // Each tab change reclaims the page and its rows together.
    std::array<uint8_t, 65536> records{};
    oa_ref32 base{1}, used{}, before_info{}, player{};

    struct File {
        std::string path{};
        std::vector<uint8_t> bytes{};
    };

    std::vector<File> files{};
    std::string_view stream{};

    static Data& self(void* p) { return *static_cast<Data*>(p); }

    static uint8_t* at(void* p, oa_ref32 ref) {
        auto& d = self(p);
        if (ref && ref == d.player)
            return reinterpret_cast<uint8_t*>(&d.session.match->info[d.owner.game.local_seat]);
        return &d.records.at(ref - d.base);
    }

    static oa_ref32 allocate(void* p, uint32_t size) {
        auto& d = self(p);
        if (size > d.records.size() - d.used)
            ingame_menus::not_implemented("battle menu storage full");
        const auto ref = d.base + d.used;
        d.used += size;
        std::memset(at(p, ref), 0, size);
        return ref;
    }

    gui::ToolkitAccess access() { return {desktop.store, desktop.hooks}; }

    oa_ref32 text(const std::string& s) {
        auto ref = allocate(this, static_cast<uint32_t>(s.size() + 1));
        std::memcpy(at(this, ref), s.c_str(), s.size() + 1);
        return ref;
    }

    KingdomsWindow& window(oa_ref32 ref) { return *access().resolve<KingdomsWindow>(ref); }

    KingdomsWindow& child(KingdomsWindow& w, const char* name) {
        return *gui::window_named(desktop, w, name, nullptr);
    }

    void install(KingdomsWindow& target, const Widget& w) {
        target.calls = static_cast<oa_ref32>(w.kind);
        target.name = text(w.name.text);
        target.width = w.width;
        target.height = w.height;
        target.left = w.x;
        target.top = w.y;
        target.state_count = w.state_count;
        target.state_index = w.state;
        target.enabled = 1;
        if (w.children.empty())
            return;
        auto bytes = static_cast<uint32_t>(sizeof(oa_ref32) * w.children.size());
        target.children_begin = allocate(this, bytes);
        target.children_end = target.children_cap = target.children_begin + bytes;
        auto pos = target.children_begin;
        for (const auto& control : w.children) {
            auto size =
                control.kind == Kind::list_box ? sizeof(KingdomsListBox) : sizeof(KingdomsWindow);
            auto ref = allocate(this, static_cast<uint32_t>(size));
            auto& item = window(ref);
            item.parent = access().reference(&target);
            install(item, control);
            std::memcpy(at(this, pos), &ref, sizeof ref);
            pos += sizeof ref;
        }
    }

    void load(KingdomsWindow& w, Widget& target) {
        auto doc = formats::gui::parse(stream);
        target = std::move(doc.value->roots.front());
        install(w, target);
        w.help_text = static_cast<int32_t>(text(target.help.text.text));
        for (auto& child_widget : std::exchange(target.children, {}))
            flatten(target, std::move(child_widget));
    }

    File& file(std::string path) {
        for (auto& c : path) {
            if (c == '\\')
                c = '/';
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c + ('a' - 'A'));
        }
        return *std::ranges::find(files, path, &File::path);
    }

    void bind_loader() {
        auto& s = screen;
        s.context = this;
        s.file_size = [](void* p, const char* path) {
            return static_cast<uint32_t>(self(p).file(path).bytes.size());
        };
        s.take_bytes = allocate;
        s.bytes_of = [](void* p, oa_ref32 ref) { return reinterpret_cast<char*>(at(p, ref)); };
        s.read_file = [](void* p, const char* path, oa_ref32 ref, uint32_t offset, uint32_t n) {
            std::memcpy(at(p, ref), self(p).file(path).bytes.data() + offset, n);
        };
        s.make_stream = allocate;
        s.open_stream = [](void* p, oa_ref32, oa_ref32 ref, uint32_t n, int32_t, int32_t) {
            self(p).stream = {self(p).screen.bytes_of(p, ref), n};
        };
        s.prepare_load = [](void*, oa_ref32, int32_t* scratch) { *scratch = 0; };
        s.finish_stream = [](void* p, oa_ref32) { self(p).stream = {}; };
        s.destroy_stream = [](void*, oa_ref32, int32_t) {};
        s.release_bytes = desktop.store.release;
        s.free_object = desktop.store.release;
        s.construct_dialog = [](void*, KingdomsWindow& w) { w = {}; };
        s.construct_panel = s.construct_dialog;
        s.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) {
            self(p).load(w, self(p).dialog);
        };
        s.load_panel = [](void* p, KingdomsWindow& w, oa_ref32) { self(p).load(w, self(p).panel); };
        s.find_child = [](void* p, KingdomsWindow* w, const char* name, const char* type) {
            return gui::window_named(self(p).desktop, *w, name, type);
        };
        // The persistent Widget already contains the installed HelpText static.
        s.make_static = [](void*, uint32_t) -> KingdomsWindow* { return nullptr; };
        s.set_active = [](void*, KingdomsWindow& w, oa_ref32 parent) { w.parent = parent; };
        s.view_size = [](void*) { return frontend::profiles::ViewSize{640, 480}; };
        s.windows.context = this;
        s.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
            w.left = x;
            w.top = y;
        };
        s.parent_enabled = [](void*, const KingdomsWindow& w) { return w.enabled; };
        s.query_desktop = [](void*, oa_ref32 ref, int32_t, int32_t, int32_t, int32_t) {
            return ref;
        };
        s.release_desktop = desktop.store.release;
        s.release_dialog = [](void*, KingdomsWindow& w) { w.close = 1; };
        s.window_stack = [](void* p) { return &self(p).stack; };
        s.swap_focus = [](void*, screens::WindowStack&, oa_ref32) {};
        // The application owns focus, cursors and drawing. These menus are
        // loaded synchronously on its UI thread and retain no graphics handles.
        s.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) { return 0u; };
        s.release_brush = desktop.store.release;
        s.text_lock = [](void*) { return 0u; };
        s.text_acquire = desktop.store.release;
        s.text_release = desktop.store.release;
        s.help_caption = [](void* p, oa_ref32, oa_ref32 ref, int32_t*) -> const char* {
            return self(p).screen.bytes_of(p, ref);
        };
        s.reserve_text = [](void* p, KingdomsStringObject& line, uint32_t length, int32_t) {
            line.characters = allocate(p, length + 1);
            line.capacity = length + 1;
            return true;
        };
        s.text_of = [](void* p, const KingdomsStringObject& line) {
            return self(p).screen.bytes_of(p, line.characters);
        };
        s.release_caption = [](void*, const char*) {};
        s.clear_caption = [](void*, KingdomsWindow& w, int32_t) { w.help_text = -1; };
        s.release_text = [](void*, KingdomsStringObject& line) { line = {}; };
        s.cursors = [](void* p) -> std::span<const oa_ref32> { return self(p).cursors; };
        s.cursor.context = this;
        s.cursor.interface.context = this;
        s.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return self(p).ui; };
        s.cursor.interface.release = [](void*) {};
        s.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return self(p).drawing; };
        s.cursor.release = [](void*) {};
        s.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        s.cursor.cursor = [](void* p, KingdomsUi&) { return self(p).cursor; };
        s.cursor.select = [](void* p, oa_ref32 ref) { self(p).cursor = static_cast<int32_t>(ref); };
        s.apply_cursor = [](void* p, oa_ref32 ref) {
            if (ref)
                std::memcpy(&self(p).cursor, at(p, ref), sizeof(int32_t));
        };
        s.lookup = [](void* p, const char* key) {
            return data::languages::translate(&self(p).translations, key);
        };
    }

    void bind_rows() {
        // Save the installed group once. Each read starts with those two
        // statics and place_row commits their new captions to the visible list.
        hooks.write_row = [](void* p, std::ostream& out, KingdomsWindow& row) {
            out << self(p).access().reference(&row) << '\n';
        };
        hooks.read_row = [](void* p, std::istream& in) -> KingdomsWindow& {
            oa_ref32 ref{};
            in >> ref;
            return self(p).window(ref);
        };
        screen.set_caption = [](void* p, KingdomsWindow& w, const char* value, int32_t style) {
            auto& d = self(p);
            caption(named(d.panel, d.desktop.store.name_text(p, w.name)), value, style);
        };
        screen.prepare_list = [](void* p, KingdomsListBox& list) {
            auto& box = named(self(p).panel, "SettingsListbox");
            box.children.clear();
            box.item_count = list.item_count = 0;
            list.selection = -1;
        };
        screen.place_row = [](void* p, KingdomsListBox& list, KingdomsWindow& row) {
            auto& root = self(p).panel;
            auto& box = named(root, "SettingsListbox");
            for (const auto* key : {"Attribute", "Setting"}) {
                auto& cell = box.children.emplace_back(named(root, key));
                cell.y += list.item_count * row.height;
            }
            box.item_count = ++list.item_count;
            list.last_visible = list.item_count - 1;
        };
        owner.selection.context = this;
        owner.selection.layout_slider = [](void* p, KingdomsListBox& list) {
            auto& box = named(self(p).panel, "SettingsListbox");
            box.first_row = list.first_visible;
            box.last_row = list.last_visible;
        };
        owner.selection.notice_selection = [](void* p, KingdomsListBox& list) {
            named(self(p).panel, "SettingsListbox").selection = list.selection;
        };
    }

    oa_ref32 briefing(screens::HelpPrefix& page, frontend::GameInformation& parent) {
        screens::build_panel_from_file(page, "GameInfoBriefing.gui", 1, counts, screen);
        auto& guide = child(parent.window, "PanelPlacementGuide");
        gui::util_set_active_child(desktop, page.window, &guide);
        gui::gui_clamp_widget_in_parent(desktop, page.window, guide.left, guide.top);
        auto& box = named(panel, "Briefing");
        const auto& pattern = named(panel, "BriefingText");
        std::istringstream lines(session.briefing_text);
        box.item_count = 0;
        for (std::string line; std::getline(lines, line);) {
            auto& item = box.children.emplace_back(pattern);
            caption(item, line, 1);
            item.y += box.item_count++ * pattern.height;
        }
        return access().reference(&page);
    }

    void bind_dialogs() {
        hooks.context = this;
        hooks.cancel_command = [](void* p, KingdomsGame& game) {
            auto& visit = self(p).session;
            if (visit.cancel_command)
                visit.cancel_command(visit.context, game);
        };
        hooks.map_name = [](void* p, oa_ref32) { return self(p).session.map_name.c_str(); };
        hooks.briefing = [](void* p, oa_ref32) {
            auto& d = self(p);
            return d.session.briefing_text.empty() ? 0u : d.text(d.session.briefing_text);
        };
        dialogs.context = this;
        dialogs.mission_kind = [](void*, uint32_t) { return 3; };
        dialogs.control = [](void* p, oa_ref32 ref) -> KingdomsWindow& {
            return self(p).window(ref);
        };
        dialogs.widget_named = [](void* p, KingdomsWindow* w, const char* name) -> uint8_t {
            return ops::window_is_named(w, name, self(p).access());
        };
        dialogs.widget_class = [](void* p, KingdomsWindow* w, const char* type) -> uint8_t {
            return self(p).access().is_class(w, type);
        };
        dialogs.open_settings =
            [](void* p, frontend::InformationPage* page, frontend::GameInformation* parent) {
                auto& d = self(p);
                return d.access().reference(
                    &ingame_menus::ui_bind_game_settings(*page, *parent, d.owner)
                );
            };
        dialogs.open_briefing =
            [](void* p, screens::HelpPrefix* page, frontend::GameInformation* parent) {
                return self(p).briefing(*page, *parent);
            };
        dialogs.release_query = screen.release_desktop;
        dialogs.tear_down = [](void* p, void* address) {
            auto& d = self(p);
            screens::HelpDialog opened{};
            std::memcpy(static_cast<void*>(&opened), address, sizeof opened);
            screens::close_dialog(opened, d.counts, d.screen);
            d.used = d.before_info;
            d.info = nullptr;
        };
        // The switcher closes the old page before allocating the replacement.
        dialogs.strings = {
            this,
            [](void* p, uint32_t size) {
                auto& d = self(p);
                auto& guide = d.child(d.info->window, "PanelPlacementGuide");
                guide.children_begin = guide.children_end = guide.children_cap = 0;
                d.used = d.info->page - d.base;
                return allocate(p, size);
            },
            desktop.store.release,
            at
        };
    }

    Data(
        AssetStore& assets,
        Session& visit,
        KingdomsGame& game,
        const data::languages::TranslationTable& language
    )
        : store(assets), session(visit), translations(language),
          owner{
              visit.match ? visit.match->game : game,
              visit.rules(),
              counts,
              screen,
              dialogs,
              desktop,
              hooks
          } {
        owner.restrict_control = visit.restrict_control;
        if (visit.match) {
            player = owner.game.players[owner.game.local_seat].player_info;
            if (player <= records.size())
                base = player + 1;
        }
        desktop.store.context = this;
        desktop.store.allocate = allocate;
        desktop.store.bytes = at;
        desktop.store.release = [](void*, oa_ref32) {};
        desktop.store.name_text = [](void* p, oa_ref32 ref) {
            return reinterpret_cast<char*>(at(p, ref));
        };
        desktop.store.reference_of = [](void* p, const void* address) {
            auto& d = self(p);
            return d.base +
                   static_cast<oa_ref32>(static_cast<const uint8_t*>(address) - d.records.data());
        };
        desktop.hooks.context = this;
        desktop.hooks.desktop_remove = [](void* p, oa_ref32 ref) {
            self(p).window(ref).active = 0;
        };
        desktop.hooks.is_class = [](void* p, oa_ref32 ref, const char* type) {
            switch (static_cast<Kind>(self(p).window(ref).calls)) {
            case Kind::static_widget:
                return type == "Static"sv;
            case Kind::button:
                return type == "Button"sv;
            case Kind::radio_button:
                return type == "RadioButton"sv;
            case Kind::group_box:
                return type == "GroupBox"sv;
            case Kind::list_box:
                return type == "ListBox"sv;
            default:
                return false;
            }
        };
        bind_loader();
        bind_rows();
        bind_dialogs();
    }
};

BattlePanels::BattlePanels(
    AssetStore& store,
    Session& session,
    KingdomsGame& fallback,
    const data::languages::TranslationTable& translations
)
    : data_(std::make_unique<Data>(store, session, fallback, translations)), menus(data_->owner) {
}

BattlePanels::~BattlePanels() {
    close_info();
    if (data_->pause)
        ingame_menus::ui_destroy_f2_menu(*data_->pause, menus);
}

bool BattlePanels::prepare(std::string_view name) {
    auto& d = *data_;
    std::string path = "guis/" + std::string(name) + ".gui";
    if (std::ranges::find(d.files, path, &Data::File::path) != d.files.end())
        return true;
    auto bytes = d.store.read_if_present(path);
    if (!bytes)
        return false;
    auto doc = formats::gui::parse(
        {reinterpret_cast<const char*>(bytes->bytes.data()), bytes->bytes.size()}
    );
    if (!doc.ok() || doc.value->roots.size() != 1)
        return false;
    d.files.push_back({std::move(path), std::move(bytes->bytes)});
    return true;
}

Widget BattlePanels::take_pause(oa_ref32 ref) {
    auto& d = *data_;
    d.pause = d.access().resolve<ingame_menus::BattleMenu>(ref);
    named(d.dialog, "Control").state = d.child(d.pause->dialog.help.window, "Control").state_index;
    return std::move(d.dialog);
}

bool BattlePanels::information(Widget& parent) {
    auto& d = *data_;
    if (!prepare("gameinformation") || !prepare("gameinfobriefing") || !prepare("gamesettings"))
        return false;
    d.before_info = d.used;
    d.info = d.access().resolve<frontend::GameInformation>(
        ingame_menus::ui_open_game_information(menus)
    );
    if (!d.info)
        return false;
    parent = std::move(d.dialog);
    for (auto key : {"Briefing", "GameSettings"})
        named(parent, key).state = d.child(d.info->window, key).state_index;
    return true;
}

Widget BattlePanels::page() {
    auto& d = *data_;
    auto& w = d.window(d.info->page);
    auto page = std::move(d.panel);
    std::erase_if(page.children, [](auto& c) {
        return c.name.text == "SettingTemplate" || c.name.text == "Setting" ||
               c.name.text == "Attribute" || c.name.text == "BriefingText";
    });
    move(page, w.left - page.x, w.top - page.y);
    return page;
}

Action BattlePanels::click(Widget& parent, const std::string& name) {
    auto& d = *data_;
    auto& info = *d.info;
    auto& source = d.child(info.window, name.c_str());
    frontend::ui_switch_game_information_page(info, {1, d.access().reference(&source)}, d.dialogs);
    if (info.window.close)
        return Action::dismiss;
    if (name != "Briefing" && name != "GameSettings")
        return Action::none;
    for (auto key : {"Briefing", "GameSettings"}) {
        auto& radio = d.child(info.window, key);
        ops::window_set_state(&radio, name == key ? 1 : 0, d.access());
        named(parent, key).state = radio.state_index;
    }
    return name == "Briefing" ? Action::briefing : Action::settings;
}

void BattlePanels::close_info() {
    if (data_->info)
        frontend::ui_close_game_information(
            *data_->info, menus.game, menus.info_open, data_->dialogs
        );
}

} // namespace oa::kingdoms::ui::screens_multiplayer
