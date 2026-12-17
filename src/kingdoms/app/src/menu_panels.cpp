// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "menu_panels.hpp"
#include "campaign.hpp"
#include "skirmish.hpp"
#include "window.hpp"

#include "game_sound.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"

#include "oa/kingdoms/platform/options.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {
namespace front = ui::frontend;
namespace lobby = netgame::lobby;

namespace {

/// Keep the controls and the blocks their constructors allocate in the
/// same reference space. Zero is the absent control.
struct Panel {
    formats::gui::Widget& root;
    std::vector<std::unique_ptr<uint8_t[]>> blocks{};
    std::vector<oa_ref32> children{};
    std::string_view source{};
    std::string_view stream{};
    std::string file{};
    std::string player{};
    std::string caption{};
    oa_ref32 active{};
    oa_ref32 template_box{};
    bool listing{};
    int32_t list_kind{};
    formats::gui::Colour selection{};
    formats::gui::Colour focus_selection{};
    platform::Options preferences{};
    front::BookScreen* book{};
    bool several_books{};
    std::string_view section{};
    std::string_view chooser_file{};
    oa_ref32 chooser{};
    std::string favorite_campaign{};

    static Panel& get(void* context) { return *static_cast<Panel*>(context); }

    static oa_ref32 allocate(void* context, uint32_t size) {
        auto& slots = get(context).blocks;
        // Storage released by the screen loader is available for the panel's
        // strings. Keep all other references stable while reusing the slot.
        const auto free = std::find(slots.begin(), slots.end(), nullptr);
        if (free != slots.end()) {
            *free = std::make_unique<uint8_t[]>(size);
            return static_cast<oa_ref32>(free - slots.begin()) + 1;
        }
        slots.push_back(std::make_unique<uint8_t[]>(size));
        return static_cast<oa_ref32>(slots.size());
    }

    static uint8_t* bytes(void* context, oa_ref32 slot) {
        return get(context).blocks.at(slot - 1).get();
    }

    static void release(void* context, oa_ref32 slot) {
        if (slot)
            get(context).blocks.at(slot - 1).reset();
    }

    front::messages::OptionStore store() { return {this, allocate, release, bytes}; }

    static void fill(KingdomsWindow& control, const formats::gui::Widget& child) {
        control.left = child.x;
        control.top = child.y;
        control.width = child.width;
        control.height = child.height;
        control.state_count = child.state_count;
        control.state_index = child.state;
        control.enabled = static_cast<uint8_t>(child.enabled);
        control.active = static_cast<uint8_t>(child.active);
    }

    KingdomsWindow& window(oa_ref32 slot) {
        return *reinterpret_cast<KingdomsWindow*>(bytes(this, slot));
    }

    /// The radio buttons, game template and room settings live inside
    /// groups. Give the direct children priority over names in a group.
    template <class Visit>
    void visit_controls(Visit visit) const {
        std::size_t index = 0;
        const auto walk = [&](auto& self, formats::gui::Widget& parent) -> void {
            for (auto& child : parent.children)
                visit(child, index++);
            for (auto& child : parent.children)
                self(self, child);
        };
        walk(walk, root);
    }

    oa_ref32 find(std::string_view name) const {
        oa_ref32 result = 0;
        visit_controls([&](const auto& child, std::size_t index) {
            if (!result && menu::same_name(child.name.text, name))
                result = children.at(index);
        });
        return result;
    }

    formats::gui::Widget& visible(const KingdomsWindow& control) {
        formats::gui::Widget* result = nullptr;
        visit_controls([&](auto& child, std::size_t index) {
            if (&window(children.at(index)) == &control)
                result = &child;
        });
        if (!result)
            throw std::logic_error("The panel has no such control.");
        return *result;
    }

    void controls() {
        visit_controls([&](const auto& widget, std::size_t) {
            const auto slot = allocate(this, sizeof(KingdomsWindow));
            children.push_back(slot);
            fill(window(slot), widget);
        });
    }

    void apply() {
        visit_controls([&](auto& child, std::size_t index) {
            const auto& control = window(children.at(index));
            child.width = control.width;
            child.height = control.height;
            child.state_count = control.state_count;
            child.state = control.state_index;
            child.enabled = control.enabled;
            if (control.close)
                child.hittable = 0;
        });
    }

    void opponent(front::SelectGame& screen) {
        front::PlayDialogHooks hooks{};
        hooks.context = this;
        hooks.store = store();
        hooks.open_file = [](void* p, const char* path, int32_t, int32_t, int32_t) {
            get(p).file = path;
        };
        hooks.prepare = [](void* p, int32_t kind) { get(p).list_kind = kind; };
        hooks.find_widget = [](void* p, const char* name, const char*) {
            return get(p).find(name);
        };
        hooks.read_template = [](void* p, front::SelectGame*, KingdomsWindow* box) {
            if (box)
                get(p).template_box = get(p).find("GameInfoTemplate");
        };
        hooks.lay_out = [](void* p, KingdomsWindow* box) {
            if (box)
                box->enabled = 0;
            get(p).active = get(p).find("Name");
        };
        hooks.mark_list = [](void* p, front::SelectGame* dialog, int32_t flag) {
            if (dialog->game_list)
                get(p).window(dialog->game_list).enabled = static_cast<uint8_t>(flag);
        };
        hooks.tint_back = [](void* p, int32_t r, int32_t g, int32_t b, int32_t a) {
            get(p).selection = {3, {a, r, g, b}};
        };
        hooks.tint_front = [](void* p, int32_t r, int32_t g, int32_t b, int32_t a) {
            get(p).focus_selection = {3, {a, r, g, b}};
        };
        hooks.apply_name = [](void* p, front::SelectGame*, const char* text) {
            get(p).player = text;
        };
        hooks.refresh_games = [](void* p, front::SelectGame*) { get(p).listing = true; };
        hooks.directplay_current = [](void*) -> uint8_t { return 0; };
        // Keep the online promotion out of the local browser.
        hooks.read_highlight = [](void*, const char*, char* text, int32_t length) {
            if (length > 0)
                std::snprintf(text, static_cast<std::size_t>(length), "1");
        };
        fill(screen.window, root);
        front::ui_fill_boneyards_play_dialog(screen, 0, 0, "", "", 0, hooks);
        if (screen.game_list) {
            auto& list = visible(window(screen.game_list));
            list.selected_colour = list.active ? focus_selection : selection;
        }
    }

    void skirmish_options(front::MatchOptionRow& row) {
        // The single-player room binds the named controls, with neither
        // the live updates nor the held view of an in-game options page.
        row.live = 0;
        row.held = 0;
        constexpr std::string_view names[] = {
            "MonarchDeath",
            "StartLocations",
            "Mapping",
            "LineOfSight",
            "CheatCodes",
            "Watching",
            "GameStatus",
            "MapScript",
            "SlowGame",
            "CrusadesBalance",
            "MaxUnits",
            "NumberOfUnits",
        };
        for (std::size_t index = 0; index < std::size(names); ++index)
            row.picture[index] = find(names[index]);
        constexpr std::string_view section_name = "Skirmish_GameOptions";
        auto rules = skirmish_settings();
        rules.monarch_death =
            preferences.flag(section_name, "MonarchDeath", rules.monarch_death != 0);
        rules.random_start_locations = preferences.flag(
            section_name, "RandomStartLocations", rules.random_start_locations != 0
        );
        rules.mapping_on = preferences.flag(section_name, "MappingOn", rules.mapping_on != 0);
        rules.los_on = preferences.flag(section_name, "LosOn", rules.los_on != 0);
        rules.disable_map_script =
            preferences.flag(section_name, "DisableMapScript", rules.disable_map_script != 0);
        rules.crusades_balance =
            preferences.flag(section_name, "CrusadesBalance", rules.crusades_balance != 0);
        rules.unit_modulus = static_cast<int32_t>(preferences.clamped_dword(
            section_name,
            "FavoriteUnitsPerPlayer",
            OA_KINGDOMS_UNIT_MODULUS_MIN,
            OA_KINGDOMS_UNIT_MODULUS_MAX,
            static_cast<uint32_t>(rules.favorite_units)
        ));
        front::MatchOptionHooks paint{};
        paint.context = this;
        paint.store = store();
        paint.set_state = [](void*, KingdomsWindow& control, int32_t index) {
            control.state_index = index;
        };
        // There is no mission until the player selects a map.
        paint.cheat_picture = [](void*, const KingdomsMatchSettings*, const int32_t*) -> uint8_t {
            return 0;
        };
        paint.set_range = [](void* p, KingdomsWindow& slider, int32_t maximum) {
            get(p).visible(slider).maximum = maximum;
        };
        paint.set_position = [](void* p, KingdomsWindow& slider, int32_t position) {
            get(p).visible(slider).value = position;
        };
        paint.set_caption = [](void* p, KingdomsWindow& label, const char* value, int32_t) {
            auto& texts = get(p).visible(label).texts;
            const auto index = static_cast<std::size_t>(label.state_index);
            if (index < texts.size()) {
                auto& text = texts[index].text;
                text.text = value;
                text.length = static_cast<int32_t>(text.text.size());
            }
        };
        front::ui_apply_match_option_widgets(row, 0, 1, rules, {}, nullptr, 0, paint);
        if (const auto load = find("LoadSkirmish"))
            window(load).enabled = 1;
        if (const auto view = find("ViewOptions"))
            window(view).enabled = 0;
    }

    void battle(
        lobby::BattleRoomMenu& room, lobby::BattleMenuState& state, int32_t mode, uint32_t service
    ) {
        lobby::BattleMenuHooks hooks{};
        hooks.context = this;
        auto& store = hooks.desktop.store;
        store.context = this;
        store.allocate = allocate;
        store.bytes = bytes;
        store.reference_of = [](void*, const void*) -> oa_ref32 {
            return offsetof(lobby::BattleRoomMenu, lists) + 1;
        };
        auto& s = hooks.screens;
        s.context = this;
        s.construct_panel = [](void*, KingdomsWindow& w) { w = {}; };
        // The main menu keeps its pointer while this panel loads.
        s.take_bytes = [](void* p, uint32_t size) -> oa_ref32 {
            return size == sizeof(int32_t) ? 0 : allocate(p, size);
        };
        s.file_size = [](void* p, const char* path) {
            auto& panel = get(p);
            panel.file = path;
            return static_cast<uint32_t>(panel.source.size());
        };
        s.read_file = [](void* p, const char*, oa_ref32 slot, uint32_t offset, uint32_t size) {
            std::memcpy(bytes(p, slot), get(p).source.data() + offset, size);
        };
        s.make_stream = allocate;
        s.open_stream = [](void* p, oa_ref32, oa_ref32 slot, uint32_t size, int32_t, int32_t) {
            get(p).stream = {reinterpret_cast<const char*>(bytes(p, slot)), size};
        };
        s.prepare_load = [](void* p, oa_ref32, int32_t* size) {
            *size = static_cast<int32_t>(get(p).stream.size());
        };
        s.load_panel = [](void* p, KingdomsWindow& w, oa_ref32) {
            auto& panel = get(p);
            fill(w, panel.root);
            panel.caption = panel.root.help.text.text;
        };
        // Help is drawn by the destination desktop after it takes the root.
        s.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        s.set_active = [](void* p, KingdomsWindow&, oa_ref32 slot) { get(p).active = slot; };
        s.finish_stream = [](void* p, oa_ref32) { get(p).stream = {}; };
        s.destroy_stream = [](void* p, oa_ref32 slot, int32_t) { release(p, slot); };
        s.release_bytes = release;
        s.text_lock = [](void*) -> oa_ref32 { return 0; };
        // The parser owns the caption on the input thread.
        s.text_acquire = [](void*, oa_ref32) {};
        s.text_release = s.text_acquire;
        s.help_caption = [](void* p, oa_ref32, oa_ref32, int32_t*) {
            return get(p).caption.c_str();
        };
        s.release_caption = [](void*, const char*) {};
        s.reserve_text = [](void* p, KingdomsStringObject& text, uint32_t length, int32_t) {
            text.characters = allocate(p, length + 1);
            text.capacity = length + 1;
            return true;
        };
        s.text_of = [](void* p, const KingdomsStringObject& text) {
            return reinterpret_cast<char*>(bytes(p, text.characters));
        };
        s.clear_caption = [](void*, KingdomsWindow& w, int32_t) { w.help_text = -1; };
        hooks.init_strings = [](void*, oa_ref32 slot) { return slot; };
        hooks.fill_options = [](void* p, lobby::BattleRoomMenu& menu, std::iostream& chat) {
            get(p).skirmish_options(menu.options);
            chat.clear();
        };
        lobby::boneyards_open_battlemenumulti(room, mode, service, state, hooks);
    }

    /// The options callbacks have no context argument. The synchronous
    /// construction below is the only time they resolve this panel.
    static thread_local Panel* editing;

    void options(front::OptionsDialog& dialog) {
        front::OptionsRoot live{};
        live.interface_options = allocate(this, sizeof(front::messages::InterfaceSettings));
        live.music = allocate(this, sizeof(front::messages::MusicSettings));
        front::OptionsHooks hooks{};
        hooks.store = store();
        hooks.open_options_file =
            [](front::OptionsDialog& d, const char* path, int32_t, int32_t, int32_t) {
                editing->file = path;
                fill(d.window, editing->root);
            };
        hooks.prepare_edited = [](front::OptionsRoot& opts) { opts = {}; };
        hooks.copy_options = [](front::OptionsRoot& to, const front::OptionsRoot& from) {
            to = from;
        };
        hooks.make_interface_page = [](oa_ref32 storage,
                                       int32_t,
                                       front::OptionsDialog&,
                                       front::messages::InterfaceSettings&) {
            const auto holder = editing->find("PlaceHolderForOptionPages");
            if (holder)
                editing->window(storage) = editing->window(holder);
            return storage;
        };
        hooks.refresh_page = [](KingdomsWindow& page) {
            page.enabled = 1;
            const auto holder = editing->find("PlaceHolderForOptionPages");
            if (holder)
                editing->window(holder).enabled = page.enabled;
        };
        hooks.find_child = [](KingdomsWindow&, const char* name, const char*) {
            return editing->find(name);
        };
        uint8_t mark{};

        struct Binding {
            Panel* previous;

            ~Binding() { editing = previous; }
        } binding{std::exchange(editing, this)};

        front::ui_open_options(dialog, live, mark, hooks);
    }
};

thread_local Panel* Panel::editing{};
} // namespace

struct MenuPanels::State {
    const AssetStore& store;
    const platform::Options& options;
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    std::unique_ptr<Panel> panel{};
    lobby::BattleMenuState battle{};
};

MenuPanels::MenuPanels(const AssetStore& store, const platform::Options& options, GameSound* sound)
    : sound_(sound), state_(new State{store, options}) {
    state_->game->match_phase = 1;
}

MenuPanels::~MenuPanels() = default;

void MenuPanels::open(menu::Destination target, void* storage, int32_t mode, uint32_t service) {
    MenuSession::open(target, storage, mode, service);
    auto& state = *state_;
    const auto path = panel_file();
    state.battle.current = nullptr;
    state.battle.active_lists = nullptr;
    state.panel.reset();
    root.reset();
    problem.clear();
    network_missing =
        target == menu::Destination::opponent &&
        state.store.provider("KINGDOMS.icd", LoosePolicy::prefer_loose).kind == ProviderKind::none;
    if (network_missing)
        return;
    const auto file = state.store.read_if_present(path);
    if (!file)
        return;
    const std::string_view contents(
        reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()
    );
    auto decoded = formats::gui::parse(contents);
    if (!decoded.ok() || decoded.value->roots.empty()) {
        problem = "Cannot read " + std::string(path);
        return;
    }
    root = std::move(decoded.value->roots.front());
    state.panel = std::make_unique<Panel>(*root);
    auto& panel = *state.panel;
    panel.preferences = state.options;
    panel.source = contents;
    panel.controls();
    switch (target) {
    case menu::Destination::book: {
        auto& book = *std::construct_at(static_cast<front::BookScreen*>(storage));
        Panel::fill(book.window, *root);
        book.mode = mode;
        book.pending = 1;
        panel.book = &book;
        break;
    }
    case menu::Destination::machine:
        panel.battle(
            *std::construct_at(static_cast<lobby::BattleRoomMenu*>(storage)),
            state.battle,
            mode,
            service
        );
        break;
    case menu::Destination::opponent:
        panel.opponent(*std::construct_at(static_cast<front::SelectGame*>(storage)));
        break;
    case menu::Destination::options:
        if (panel.find("Interface"))
            panel.options(*std::construct_at(static_cast<front::OptionsDialog*>(storage)));
        break;
    case menu::Destination::none:
        break;
    }
    if (!panel.file.empty()) {
        const auto name = panel.file.substr(panel.file.find_last_of("/\\") + 1);
        if (!menu::same_name(name, path.substr(path.find_last_of('/') + 1))) {
            problem = "Unexpected screen " + panel.file;
            return;
        }
    }
    panel.source = {};
    panel.apply();
}

std::string_view MenuPanels::refresh_book(Campaign& campaign, const Campaign::Progress& accounts) {
    if (state_->panel == nullptr || state_->panel->book == nullptr)
        return {};
    auto& panel = *state_->panel;
    panel.several_books = campaign.books.size() > 1;
    panel.chooser_file = {};
    front::PageHooks hooks{};
    hooks.context = &panel;
    hooks.store = panel.store();
    hooks.several_books = [](void* p) -> uint8_t { return Panel::get(p).several_books; };
    hooks.open_player = [](void* p, oa_ref32 slot) {
        auto& owner = Panel::get(p);
        owner.chooser = slot;
        owner.chooser_file = "guis/playerdialogue.gui";
    };
    hooks.open_section = [](void* p, int32_t, const char* name) { Panel::get(p).section = name; };
    hooks.read_favorite =
        [](void* p, const char* key, char* buffer, int32_t length, const char* blank) {
            auto& owner = Panel::get(p);
            const auto value = owner.preferences.text(owner.section, key);
            if (length > 0) {
                const auto size = static_cast<std::size_t>(length);
                std::snprintf(
                    buffer, size, "%s", value && value->size() < size ? value->c_str() : blank
                );
            }
        };
    hooks.close_section = [](void* p) { Panel::get(p).section = {}; };
    hooks.open_player_campaign = [](void* p, oa_ref32 slot, const char* user, const char* title) {
        auto& owner = Panel::get(p);
        owner.chooser = slot;
        owner.chooser_file = "guis/playercampaigndialogue.gui";
        owner.player = user ? user : "";
        owner.favorite_campaign = title ? title : "";
    };
    // The first refresh asks for a profile. The book owns the pending
    // byte, independent of the menu's story selection.
    (void)front::bod_main_refresh_page(*panel.book, {}, "", 0, "", hooks);
    const auto path = panel.chooser_file;
    if (path.empty())
        return {};
    const auto file = state_->store.read_if_present(path);
    if (!file)
        return path;
    auto decoded = formats::gui::parse(
        std::string_view(reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size())
    );
    if (!decoded.ok() || decoded.value->roots.empty()) {
        problem = "Cannot read " + std::string(path);
        return path;
    }
    auto& chooser = decoded.value->roots.front();
    auto& screen = *std::construct_at(
        reinterpret_cast<front::PlayerScreen*>(Panel::bytes(&panel, panel.chooser))
    );
    Panel::fill(screen.window, chooser);
    campaign.chooser = std::move(chooser);
    if (panel.several_books)
        campaign.restore_favorites(accounts, panel.player, panel.favorite_campaign);
    return path;
}

void MenuPanels::pause(int32_t value) {
    MenuSession::pause(value);
    if (sound_)
        sound_->pause(paused);
}

void MenuPanels::exit_front() {
    front::OptionsHooks hooks{};
    hooks.release_clip = Window::release_pointer;
    hooks.store.context = this;
    hooks.request_shutdown = [](void* p, int32_t) {
        static_cast<MenuPanels*>(p)->MenuSession::exit_front();
    };
    front::ui_exit_front(*state_->game, hooks);
}

} // namespace oa::kingdoms::app
