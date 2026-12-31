// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "menu_panels.hpp"
#include "campaign.hpp"
#include "skirmish.hpp"
#include "window.hpp"

#include "game_sound.hpp"
#include "unit_ceiling.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"

#include "oa/kingdoms/platform/options.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace oa::kingdoms::app {
namespace front = ui::frontend;
namespace lobby = netgame::lobby;

namespace {

/// Keep the controls and the blocks their constructors allocate in the
/// same reference space. Zero is the absent control.
struct Panel {
    formats::gui::Widget& root;
    const oa::ui::game_switch::GameServices& services;
    const oa::data::mod_profile::ModProfile* profile{};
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
    std::optional<Promotion> promotion{};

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

    /// The references of the online room's own records, apart from the slots:
    /// its window, and the list of its controls.
    static constexpr oa_ref32 room_reference = 0x40000000;
    static constexpr oa_ref32 list_reference = 0x50000000;
    lobby::BattleRoomMenu* room{};
    std::vector<oa_ref32> listed{};

    /// Gives the online room's window its named controls, which the lobby
    /// looks up there. The last place is for the list of people it adds.
    void list_controls(KingdomsWindow& window_of_room) {
        visit_controls([&](const auto& child, std::size_t index) {
            const std::string& name = child.name.text;
            const auto slot = allocate(this, static_cast<uint32_t>(name.size() + 1));
            std::memcpy(bytes(this, slot), name.c_str(), name.size() + 1);
            window(children.at(index)).name = slot;
        });
        listed = children;
        listed.push_back(0);
        constexpr uint32_t entry = sizeof(oa_ref32);
        window_of_room.children_begin = list_reference;
        window_of_room.children_end =
            list_reference + static_cast<oa_ref32>(children.size()) * entry;
        window_of_room.children_cap = list_reference + static_cast<oa_ref32>(listed.size()) * entry;
    }

    /// Binds the store and the class test the lobby finds the controls with.
    void bind_online_controls(lobby::BattleMenuHooks& hooks) {
        auto& desktop = hooks.desktop;
        desktop.store.bytes = [](void* p, oa_ref32 reference) -> uint8_t* {
            auto& panel = get(p);
            if (reference >= list_reference)
                return reinterpret_cast<uint8_t*>(panel.listed.data()) +
                       (reference - list_reference);
            if (reference == room_reference)
                return reinterpret_cast<uint8_t*>(panel.room);
            return bytes(p, reference);
        };
        desktop.store.reference_of = [](void* p, const void* record) -> oa_ref32 {
            auto& panel = get(p);
            if (record == panel.room)
                return room_reference;
            if (record == &panel.room->lists)
                return room_reference + offsetof(lobby::BattleRoomMenu, lists);
            const auto& slots = panel.blocks;
            const auto found = std::ranges::find_if(slots, [&](const auto& block) {
                return block.get() == record;
            });
            if (found == slots.end())
                throw std::logic_error("The battle room has no such control.");
            return static_cast<oa_ref32>(found - slots.begin()) + 1;
        };
        desktop.store.name_text = [](void* p, oa_ref32 name) {
            return reinterpret_cast<char*>(bytes(p, name));
        };
        desktop.hooks.context = this;
        desktop.hooks.is_class = [](void* p, oa_ref32 id, const char* kind) {
            auto& panel = get(p);
            const auto wanted = menu::same_name(kind, "ListBox")    ? formats::gui::Kind::list_box
                                : menu::same_name(kind, "Slider")   ? formats::gui::Kind::slider
                                : menu::same_name(kind, "CheckBox") ? formats::gui::Kind::check_box
                                                                    : formats::gui::Kind::window;
            return panel.visible(panel.window(id)).kind == wanted;
        };
        // The list of people is new, so it is on no desktop yet.
        desktop.hooks.desktop_remove = [](void*, oa_ref32) {};
        hooks.init_people = [](void* p, oa_ref32 slot, uint8_t) {
            auto& people = *std::construct_at(reinterpret_cast<KingdomsListBox*>(bytes(p, slot)));
            people.window.font_id = -1;
            people.selection = -1;
            return slot;
        };
        // The list of people takes the place its panel keeps for it.
        auto& copy = hooks.controls;
        copy.context = this;
        copy.type_code = [](void* p, const KingdomsWindow& source) {
            return static_cast<int32_t>(get(p).visible(source).kind);
        };
        copy.write_record = [](void*, const KingdomsWindow& source, ui::gui::ControlText& text) {
            const auto place = std::to_string(source.left) + ' ' + std::to_string(source.top) +
                               ' ' + std::to_string(source.width) + ' ' +
                               std::to_string(source.height);
            for (const char byte : place)
                ui::gui::append_control_byte(text, byte);
        };
        copy.load_record = [](void*, KingdomsWindow& target, ui::gui::ControlText& text) {
            std::istringstream place(
                std::string(text.bytes.data() + text.position, text.size - text.position)
            );
            place >> target.left >> target.top >> target.width >> target.height;
        };
        auto& brushes = hooks.brushes;
        brushes.context = this;
        brushes.set_highlight = [](void* p, KingdomsListBox&, ui::gui::ListColour colour) {
            get(p).selection = {3, {colour.red, colour.green, colour.blue, colour.alpha}};
        };
        brushes.set_focused_highlight = [](void* p, KingdomsListBox&, ui::gui::ListColour colour) {
            get(p).focus_selection = {3, {colour.red, colour.green, colour.blue, colour.alpha}};
        };
    }

    /// Names the online room's numbered option boxes after their rules and
    /// captions them, so the room shows them as the plain one does.
    void online_options() {
        struct Option {
            std::string_view box, label, rule, caption;
        };

        constexpr Option options[] = {
            {"Button01", "Desc01", "MonarchDeath", "Monarch Expendable"},
            {"Button02", "Desc02", "StartLocations", "Random Start Locations"},
            {"Button03", "Desc03", "Mapping", "Map Revealed"},
            {"Button04", "Desc04", "LineOfSight", "Line of Sight"},
            {"Button05", "Desc05", "CheatCodes", "Power Codes"},
            {"Button06", "Desc06", "MapScript", "Use Map Script"},
            {"Button07", "Desc07", "CrusadesBalance", "Crusades Balance"},
        };
        visit_controls([&](auto& child, std::size_t) {
            for (const auto& option : options) {
                if (menu::same_name(child.name.text, option.box))
                    child.name = {
                        static_cast<int32_t>(option.rule.size()), std::string(option.rule)
                    };
                else if (menu::same_name(child.name.text, option.label)) {
                    for (auto& line : child.texts)
                        line.text = {
                            static_cast<int32_t>(option.caption.size()), std::string(option.caption)
                        };
                    // The first label's installed help still describes a custom scenario.
                    if (option.rule == "MonarchDeath" && !child.texts.empty())
                        child.help.text = child.texts.front().text;
                }
            }
        });
    }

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
            get(p).selection = {3, {r, g, b, a}};
        };
        hooks.tint_front = [](void* p, int32_t r, int32_t g, int32_t b, int32_t a) {
            get(p).focus_selection = {3, {r, g, b, a}};
        };
        hooks.apply_name = [](void* p, front::SelectGame*, const char* text) {
            get(p).player = text;
        };
        hooks.refresh_games = [](void* p, front::SelectGame*) { get(p).listing = true; };
        hooks.directplay_current = [](void*) -> uint8_t { return 0; };
        hooks.read_highlight = [](void* p, const char* name, char* text, int32_t length) {
            const auto stored = get(p).preferences.text(boneyards_options, name);
            if (stored && length > 0)
                std::snprintf(text, static_cast<std::size_t>(length), "%s", stored->c_str());
        };
        hooks.write_highlight = [](void* p, const char*, const char* name, const char* value) {
            auto& promotion = get(p).promotion.emplace();
            promotion.option = name;
            promotion.value = value;
        };
        hooks.show_promo = [](void* p,
                              oa_ref32,
                              const char* text,
                              int32_t x,
                              int32_t y,
                              int32_t width,
                              int32_t,
                              int32_t) {
            auto& promotion = get(p).promotion;
            if (!promotion)
                return;
            promotion->text = data::languages::pack_wording(text);
            promotion->x = x;
            promotion->y = y;
            promotion->width = width;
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
        rules.unit_modulus = favorite_units(services, profile, preferences, section_name);
        front::MatchOptionHooks paint{};
        paint.context = this;
        const auto units = unit_range(services, profile);
        paint.unit_ceiling = units.most;
        paint.unit_floor = units.least;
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
        lobby::BattleRoomMenu& made, lobby::BattleMenuState& state, int32_t mode, uint32_t service
    ) {
        room = &made;
        lobby::BattleMenuHooks hooks{};
        hooks.context = this;
        auto& store = hooks.desktop.store;
        store.context = this;
        store.allocate = allocate;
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
            w.font_id = -1;
            panel.list_controls(w);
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
        bind_online_controls(hooks);
        hooks.fill_options = [](void* p, lobby::BattleRoomMenu& menu, std::iostream& chat) {
            // The room's host chooses a network game's rules.
            if (menu.mode == 0)
                get(p).skirmish_options(menu.options);
            else if (menu.list_live)
                get(p).online_options();
            chat.clear();
        };
        lobby::boneyards_open_battlemenumulti(made, mode, service, state, hooks);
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
    const oa::ui::game_switch::GameServices& services;
    const oa::data::mod_profile::ModProfile* profile{};
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    std::unique_ptr<Panel> panel{};
    lobby::BattleMenuState battle{};
};

MenuPanels::MenuPanels(
    const AssetStore& store,
    const platform::Options& options,
    const oa::ui::game_switch::GameServices& services,
    const oa::data::mod_profile::ModProfile* profile,
    GameSound* sound
)
    : sound_(sound), state_(new State{store, options, services, profile}) {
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
    promotion.reset();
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
    state.panel = std::make_unique<Panel>(*root, state.services, state.profile);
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
        promotion = std::move(panel.promotion);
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
