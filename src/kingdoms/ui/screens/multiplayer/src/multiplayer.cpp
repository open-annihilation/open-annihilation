// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include "battle_panels.hpp"
#include "recordings.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/formats/url.hpp"
#include "oa/netgame/http/lookup.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <cstdio>
#include <iostream>
#include <limits>
#include <iterator>
#include <optional>
#include <sstream>
#include <utility>

namespace oa::kingdoms::ui::screens_multiplayer {
namespace {
namespace ops = gui::toolkit_ops;
namespace menus = ingame_menus;
namespace messages = frontend::messages;
namespace lobby = netgame::lobby;
using formats::gui::Kind;
using formats::gui::Widget;
using namespace std::literals;
constexpr auto connection = "selectgame"sv;
constexpr auto battle = "battlemenumulti"sv;
constexpr auto recordings = "oa_recordings"sv;
constexpr auto control = "multiplayercontrol"sv;
constexpr auto address = "entertcpipaddress"sv;
constexpr auto password = "entergamepassword"sv;
constexpr auto host = "hostgame"sv;
constexpr auto search = "searchmessage"sv;
constexpr auto information = "gameinformation"sv;
constexpr auto reject = "reject"sv;
constexpr auto leaderboard = "leaderboard"sv;
constexpr auto pause_menu = "f2menumultiplayer"sv;
constexpr auto options_page = "options"sv;
constexpr auto view_map = "viewmap"sv;
constexpr auto choose_map = "choosemap"sv;
constexpr auto briefing = "gameinfobriefing"sv;
constexpr auto settings_page = "gamesettings"sv;
constexpr auto online = "byupdateconsole"sv;
constexpr auto view_profile = "byviewprofiledialogue"sv;
constexpr auto edit_profile = "byprofileeditdialogue"sv;
constexpr auto edit_registration = "byeditregistrationdialogue"sv;
constexpr auto question = "yesno"sv;
constexpr auto notice_page = "ok"sv;
constexpr auto consent = "okcancel"sv;
constexpr std::string_view installed[] = {
    question,     notice_page,  consent,           pause_menu,    options_page,
    view_map,     choose_map,   briefing,          settings_page, online,
    view_profile, edit_profile, edit_registration, connection,    battle,
    control,      address,      password,          host,          search,
    information,  reject,       leaderboard
};
constexpr int checked = 4;
constexpr int unchecked = 3;

constexpr auto absent = std::string::npos;

/// Finds a control by name in the active panel.
Widget* find(Widget& root, std::string_view name) {
    for (auto& w : root.children)
        if (w.name.text == name)
            return &w;
    return nullptr;
}

/// The alignment of a sentence that wraps and stands in the middle of its box.
constexpr int32_t wrapped = 0x10;

/// Writes a caption in the control's current state, and its alignment when one is given.
void caption(Widget& w, std::string_view text, std::optional<int32_t> alignment = {}) {
    if (w.state < 0 || w.state >= formats::gui::limit::states)
        return;
    const auto slot = static_cast<std::size_t>(w.state);
    if (w.texts.size() <= slot)
        w.texts.resize(slot + 1);
    w.texts[slot].text = {static_cast<int32_t>(text.size()), std::string(text)};
    if (alignment)
        w.texts[slot].alignment = *alignment;
}

/// Keeps the screen coordinates and depth-first order of nested controls.
void append(Widget& root, Widget w) {
    auto children = std::exchange(w.children, {});
    root.children.push_back(std::move(w));
    for (auto& child : children)
        append(root, std::move(child));
}

/// Resolves the full name before it enters the 16-byte search field.
bool resolve(std::string& text) {
    if (text.empty() || formats::url::is_ipv4_literal(text))
        return true;
    if (text.find_first_not_of("0123456789.") == std::string::npos)
        return false;
    constexpr uint32_t wait_ms = 3000;
    auto result = oa::netgame::http::lookup_ipv4(text, nullptr, nullptr, wait_ms);
    if (result.failure != oa::netgame::http::Failure::none)
        return false;
    const auto& ip = result.ip;
    text = std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." + std::to_string(ip[2]) + "." +
           std::to_string(ip[3]);
    return true;
}

/// Holds the records used during one dialog notification. Space covers the
/// host's three edits, names, checkbox, notification source and room or notice.
struct Form {
    messages::GameList* list{};
    bool expansion{};
    Action result{};
    uint32_t recipient{};
    int32_t code{};
    std::array<uint8_t, 4096> bytes{};
    oa_ref32 used{1};

    static uint8_t* at(void* p, oa_ref32 slot) { return &static_cast<Form*>(p)->bytes.at(slot); }

    static oa_ref32 allocate(void* p, uint32_t n) {
        auto& form = *static_cast<Form*>(p);
        if (n > form.bytes.size() - form.used)
            frontend::not_implemented("dialog storage full");
        const auto slot = form.used;
        form.used += n;
        return slot;
    }

    messages::OptionStore blocks{this, allocate, nullptr, at};
    gui::DesktopRecords desktop{};

    Form() {
        desktop.store.context = this;
        desktop.store.bytes = at;
        desktop.store.allocate = allocate;
        desktop.store.name_text = [](void* p, oa_ref32 ref) {
            return reinterpret_cast<char*>(at(p, ref));
        };
        desktop.store.reference_of = [](void* p, const void* data) {
            return static_cast<oa_ref32>(
                static_cast<const uint8_t*>(data) - static_cast<Form*>(p)->bytes.data()
            );
        };
        desktop.hooks.is_class = [](void*, oa_ref32, const char* kind) {
            return kind == "SingleEdit"sv;
        };
    }

    template <class T>
    T& get(oa_ref32 slot) {
        return *reinterpret_cast<T*>(at(this, slot));
    }

    oa_ref32 text(std::string_view s) {
        const auto slot = allocate(this, static_cast<uint32_t>(s.size() + 2)) + 1;
        if (!s.empty())
            std::memcpy(at(this, slot), s.data(), s.size());
        return slot;
    }

    oa_ref32 button(std::string_view name) {
        const auto slot = allocate(this, sizeof(KingdomsWindow));
        get<KingdomsWindow>(slot).name = text(name);
        return slot;
    }

    oa_ref32 edit(std::string_view name, std::string_view value) {
        const auto slot = allocate(this, sizeof(KingdomsSingleEdit));
        auto& e = get<KingdomsSingleEdit>(slot);
        e.window.name = text(name);
        e.text.characters = text(value);
        e.text.length = static_cast<uint32_t>(value.size());
        return slot;
    }
};

/// One slider and its three children in the installed panel's flattened order.
/// Keep the actual desktop capture, repeat counter and press until release.
struct ScrollBar {
    static constexpr std::size_t parts = 4;
    static constexpr auto rules = gui::toolkit_rules::scroll;
    Form form{};
    oa_ref32 desk = Form::allocate(&form, sizeof(KingdomsUiBlock));
    oa_ref32 message = Form::allocate(&form, sizeof(gui::WindowMessage));
    oa_ref32 bar = Form::allocate(&form, sizeof(KingdomsSlider));
    KingdomsSlider& slider = form.get<KingdomsSlider>(bar);
    std::span<Widget> widgets;
    Session* owner{};

    gui::ToolkitAccess access() const {
        return gui::ToolkitAccess(form.desktop.store, form.desktop.hooks, desk);
    }

    /// Resolves the track and its buttons by their order in the panel.
    KingdomsWindow& part(std::size_t i) {
        if (i == 0)
            return slider.window;
        return *access().child_at(&slider.window, static_cast<int32_t>(i - 1));
    }

    explicit ScrollBar(std::span<Widget> items) : widgets(items) {
        auto& h = form.desktop.hooks;
        h.context = this;
        h.track_pressed = [](void* p, oa_ref32 ref) {
            return static_cast<ScrollBar*>(p)->form.get<KingdomsWindow>(ref).state_index ==
                   ops::face::pressed;
        };
        h.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            const auto& w = static_cast<ScrollBar*>(p)->form.get<KingdomsWindow>(ref);
            return x >= w.left && y >= w.top && int64_t(x) - w.left < w.width &&
                   int64_t(y) - w.top < w.height;
        };
        h.slider_set_value = [](void* p, oa_ref32 ref, int32_t index) {
            auto& b = *static_cast<ScrollBar*>(p);
            ops::slider_set_value(&b.form.get<KingdomsSlider>(ref), index, b.access());
        };
        h.notify = [](void* p, oa_ref32 ref, const gui::WindowNotify* note) {
            auto& b = *static_cast<ScrollBar*>(p);
            auto event = *note;
            if (event.code == rules.dragged)
                event.value = static_cast<int32_t>(b.message);
            ops::slider_on_notify(&b.form.get<KingdomsSlider>(ref), &event, b.access());
        };
        h.play_sound = [](void* p, int32_t id) {
            const auto& b = *static_cast<ScrollBar*>(p);
            if (id > 0 && b.owner && b.owner->sound)
                b.owner->sound(b.owner->context, b.widgets[id].sounds.front().name.text);
        };
        auto& window = slider.window;
        std::array<oa_ref32, parts - 1> buttons{};
        for (std::size_t i = 0; i < buttons.size(); ++i) {
            const auto ref = form.button(items[i + 1].name.text);
            auto& button = form.get<KingdomsWindow>(ref);
            button.parent = bar;
            const auto& sounds = items[i + 1].sounds;
            if (!sounds.empty() && !sounds.front().name.text.empty()) {
                std::array<int32_t, ops::face::button_count> handles{};
                handles[ops::face::activate_sound] = static_cast<int32_t>(i + 1);
                button.sound_begin = Form::allocate(&form, sizeof handles);
                std::memcpy(Form::at(&form, button.sound_begin), handles.data(), sizeof handles);
            }
            buttons[i] = ref;
        }
        const auto begin = Form::allocate(&form, sizeof buttons);
        std::memcpy(Form::at(&form, begin), buttons.data(), sizeof buttons);
        window.children_begin = begin;
        window.children_end = window.children_cap = begin + sizeof buttons;
        for (std::size_t i = 0; i < parts; ++i) {
            auto& w = part(i);
            w.left = items[i].x;
            w.top = items[i].y;
            w.width = items[i].width;
            w.height = items[i].height;
            w.state_count = items[i].state_count;
            w.state_index = items[i].state;
        }
        slider.maximum = items.front().maximum;
        slider.value = items.front().value;
        slider.step = items.front().step;
        slider.repeat_delay = gui::toolkit_rules::slider_repeat_delay;
    }

    /// Copies the current faces and thumb position back for drawing.
    void display() {
        widgets.front().value = slider.value;
        for (std::size_t i = 0; i < parts; ++i) {
            auto& w = part(i);
            widgets[i].x = w.left;
            widgets[i].y = w.top;
            widgets[i].state = w.state_index;
        }
    }

    /// Starts the hold on the track or on one of its buttons.
    void press(std::size_t i, int x, int y) {
        const auto a = access();
        if (i == 0) {
            const gui::WindowMessage msg{a.codes().left_down, 0, x, y, rules.buttons};
            ops::slider_left_down(&slider, &msg, a);
        } else
            ops::scroll_button_left_down(&part(i), gui::toolkit_rules::controls, a);
    }

    /// Forwards captured motion even outside the track.
    void move(int x, int y) {
        const auto a = access();
        auto& msg = form.get<gui::WindowMessage>(message);
        msg = {a.codes().mouse_move, 0, x, y, rules.buttons};
        if (auto* w = a.captured()) {
            if (w == &slider.window)
                ops::slider_mouse_move(&slider, &msg, a);
            else
                (void)ops::scroll_button_mouse_move(
                    w,
                    &msg,
                    ops::face::disabled,
                    ops::face::pressed,
                    ops::face::unpressed,
                    rules.dragged,
                    rules.buttons,
                    a
                );
        }
    }

    /// Advances the repeat delay while the pointer is over the pressed control.
    void pulse() {
        const auto a = access();
        if (auto* w = a.captured()) {
            if (w == &slider.window)
                ops::slider_pulse(&slider, a);
            else if (w->state_index == ops::face::pressed)
                ops::window_notify_parent(w, rules.activated, 0, a);
        }
    }

    /// Returns the button or track to its raised face.
    void release() {
        const auto a = access();
        if (auto* w = a.captured()) {
            if (w == &slider.window)
                ops::slider_left_up(&slider, a);
            else {
                const gui::WindowMessage msg{a.codes().left_up};
                (void)ops::scroll_button_left_up(
                    w, &msg, ops::face::pressed, ops::face::unpressed, rules.released, a
                );
            }
        }
        display();
    }
};

/// Vertical lists count up from the bottom. The horizontal unit limit counts from the left.
void place_slider(
    Widget& root, int maximum, int position, std::string_view name = "slider", bool enabled = true
) {
    auto* track = find(root, name);
    if (!track)
        return;
    auto items = std::span(root.children).subspan(track - root.children.data());
    if (items.size() < ScrollBar::parts)
        return;
    track->maximum = maximum;
    ScrollBar b(items.first(ScrollBar::parts));
    const auto a = b.access();
    if (enabled && maximum > 0)
        ops::slider_enable(&b.slider.window, a);
    else
        ops::slider_disable(&b.slider.window, a);
    const bool reversed = ops::slider_reversed(&b.slider.window, a);
    // When a list fits there is no travel and its thumb rests at the top.
    if (maximum > 0)
        ops::slider_set_index(&b.slider, reversed ? maximum - position : position, a);
    else {
        b.slider.value = 0;
        auto* thumb = ops::window_find_named(&b.slider.window, "sbutton", nullptr, a);
        if (thumb)
            thumb->top = ops::slider_track(&b.slider.window, a).low - thumb->height / 2;
    }
    b.display();
}
} // namespace

void ui_cancel_watch(
    menus::ControlDialog& panel,
    menus::Click& click,
    netgame::records::Session& match,
    menus::BootQueue& queue,
    menus::ActionHooks& hooks
) {
    const auto& game = match.game;
    const auto& widgets = hooks.widgets;
    if (!widgets.toolkit)
        menus::not_implemented("widget services");
    const gui::ToolkitAccess access(widgets.store, *widgets.toolkit, widgets.desktop);
    auto& window = panel.dialog.help.window;
    if (!click.source)
        click.source = access.reference(ops::window_find_named(&window, "Ok", "Button", access));
    auto* button = access.resolve<KingdomsWindow>(click.source);
    if (!button)
        menus::not_implemented("control button");
    constexpr uint32_t finish = 201;
    if (ops::window_is_named(button, "Ok", access)) {
        if (click.kind == finish) {
            window.close = 1;
            return;
        }
        auto* player =
            access.resolve<KingdomsPlayerInfo>(game.players[game.local_seat].player_info);
        if (!player)
            menus::not_implemented("local player information");
        player->flags ^= (panel.watcher[0] ^ player->flags) & OA_KINGDOMS_INFO_LOW_OPTION;
        netgame::records::net_send_player_setup(match);
        menus::ui_checked_boot_seats(window, game, queue, hooks);
        menus::ui_open_control_or_reject(queue, game, hooks);
    } else if (ops::window_is_named(button, "Cancel", access))
        window.close = 1;
    else if (ops::window_is_named(button, "Watching", access))
        panel.watcher[0] ^= OA_KINGDOMS_INFO_LOW_OPTION;
}

KingdomsMatchSettings& Session::rules() {
    return match && match->world.settings ? *match->world.settings : settings;
}

struct Screens::State {
    AssetStore& store;
    Session session;
    std::vector<Widget> layers;
    std::string_view screen;
    std::vector<std::string_view> parents;
    bool hosting{};

    bool on_info() const {
        return screen == information || screen == briefing || screen == settings_page;
    }

    void back() {
        if (parents.empty())
            return;
        if (on_info()) {
            battle_panels->close_info();
            layers.pop_back();
        } else if (screen == pause_menu) {
            battle_panels.reset();
        }
        layers.pop_back();
        screen = parents.back();
        parents.pop_back();
        focus = held = absent;
        if (screen == battle)
            focus_on("Chat");
        if (screen == edit_profile)
            focus_on("EMail");
        message.clear();
    }

    data::languages::TranslationTable translations{};

    ~State() { data::languages::translation_table_free(&translations); }

    std::string message, value, recording_name;
    int32_t message_kind{};
    messages::GameListReply reply{};
    std::size_t saved_focus{absent};

    void notice(
        const char* text,
        int32_t kind,
        messages::GameListReply response = messages::GameListReply::none
    ) {
        message = text;
        message_kind = kind;
        reply = response;
    }

    /// Tells whether a sentence box is showing over the others.
    bool on_message() const {
        return screen == question || screen == notice_page || screen == consent;
    }

    /// Returns the button chosen by Enter, Escape or the localized shortcut.
    std::size_t message_key(int32_t key) {
        Form form;
        frontend::KingdomsMesgBox box{};
        box.hold = 1;
        box.answer = 1;
        box.enter.characters = form.text(screen == question ? "Yes" : "Ok");
        box.enter.length = screen == question ? 3 : 2;
        const std::string_view refusal = screen == question  ? "No"
                                         : screen == consent ? "Cancel"
                                                             : "Ok";
        box.escape.characters = form.text(refusal);
        box.escape.length = static_cast<int32_t>(refusal.size());
        frontend::DialogHooks h{};

        struct Buttons {
            State& owner;
            Form& form;
        } buttons{*this, form};

        h.context = &buttons;
        h.strings = form.blocks;
        h.lookup = [](void* p, const char* key) {
            auto& s = static_cast<Buttons*>(p)->owner;
            return s.hooks.lookup(&s, key);
        };
        h.find_widget = [](void* p, void*, const char* name, const char*) -> KingdomsWindow* {
            auto& b = *static_cast<Buttons*>(p);
            if (!find(b.owner.active(), name))
                return nullptr;
            return &b.form.get<KingdomsWindow>(b.form.button(name));
        };
        h.press_child = [](void* p, KingdomsWindow* w) {
            auto& b = *static_cast<Buttons*>(p);
            if (w)
                b.owner.focus_on(b.form.desktop.store.name_text(&b.form, w->name));
        };
        h.forward_key = [](void*,
                           frontend::KingdomsMesgBox*,
                           const messages::ControlClick*) -> uint8_t { return 0; };
        h.invoke_answer = [](void* p, oa_ref32, int32_t code) {
            static_cast<Buttons*>(p)->owner.focus_on(code == 4 ? "Yes" : code == 8 ? "No" : "Ok");
        };
        frontend::ui_message_box_result(box, {1, static_cast<oa_ref32>(key)}, h);
        return std::exchange(focus, absent);
    }

    std::size_t focus{absent}, held{absent};
    int last_row{-1};
    std::chrono::steady_clock::time_point clicked{};
    int32_t found{};
    Recordings recordings_list;
    HostedGame hosted{};
    frontend::FrontendBootState boot{};
    platform::Options options{};
    messages::GameListScreen browser{};
    messages::GameDescriptions games{};
    KingdomsListBox rows{};
    KingdomsPlayerInfo local{};
    KingdomsGame game{};
    std::unique_ptr<BattlePanels> battle_panels;
    oa::netgame::WireRules wire{};
    messages::GameListHooks hooks{};
    messages::PlayerNameHooks names{};
    frontend::FrontendBootHooks menus{};
    messages::GameList list{browser, game, boot, menus, options, names, hooks, wire};
    uint16_t passcode{};
    Action action{};
    std::string_view next{};
    std::vector<std::unique_ptr<KingdomsGroupBox>> entries;
    KingdomsWindow join{};
    KingdomsWindow summary{};
    std::string field;
    std::string selected_control;

    static State& self(void* p) { return *static_cast<State*>(p); }

    Widget& active() {
        // The embedded page occupies the guide. The parent still owns
        // both tabs, the help line and the default button.
        return on_info() ? layers[layers.size() - 2] : layers.back();
    }

    std::string& input(std::string_view name) {
        auto* w = find(active(), name);
        if (!w)
            frontend::not_implemented(name);
        return w->edit_text.text;
    }

    void focus_on(std::string_view name) {
        auto* w = find(active(), name);
        if (w)
            focus = static_cast<std::size_t>(w - active().children.data());
    }

    void label(std::string_view name, std::string_view text) {
        if (auto* w = find(layers.front(), name))
            caption(*w, text);
    }

    State(AssetStore& assets, Session settings) : store(assets), session(std::move(settings)) {
        // The session was copied. Point the host form at this copy's names.
        multiplayer::bind_host_command(session.launch, session.command);
        options.set_text("GameOptions", "PlayerName", session.saved_player);
        options.set_text("GameOptions", "GameName", session.saved_game);
        options.set_text("GameOptions", "GamePassword", session.saved_password);
        if (!data::languages::load_translation_table(
                &translations, store, session.language.c_str()
            ))
            frontend::not_implemented("menu translations");
        wire.join_version_word = static_cast<uint16_t>(netgame::transport::net_join_version_word());
        names.context = this;
        names.text = [](void* p) {
            return find(self(p).layers.front(), "Name")->edit_text.text.c_str();
        };
        names.set_text = [](void* p, const char* s) { self(p).input("Name") = s; };
        hooks.context = this;
        hooks.named = [](void* p, oa_ref32, const char* s) {
            return self(p).selected_control == s;
        };
        hooks.host = [](void* p) { self(p).next = host; };
        hooks.check_media = [](void*) -> uint8_t { return 0; };
        hooks.ask_address = [](void* p) { self(p).next = address; };
        hooks.ask_password = [](void* p, uint16_t code) {
            self(p).passcode = code;
            self(p).next = password;
        };
        hooks.connected = [](void* p) -> uint8_t {
            const auto& owner = self(p).session;
            return owner.connected && owner.connected(owner.context);
        };
        hooks.connect = [](void* p, int32_t mode) {
            auto& s = self(p);
            if (s.session.connect)
                s.session.connect(s.session.context, mode);
            s.action = Action::online;
        };
        hooks.clear_launch = [](void* p) { self(p).session.launch = {}; };
        menus.context = this;
        menus.construct_menu = [](void* p, frontend::MainMenu*, const char*, int32_t) {
            self(p).action = Action::main_menu;
        };
        menus.choose_skirmish = [](void* p, frontend::MainMenu*) { self(p).entries.clear(); };
        hooks.focus = [](void* p, KingdomsWindow*) { self(p).focus_on("Name"); };
        hooks.lookup = [](void* p, const char* key) {
            return data::languages::translate(&self(p).translations, key);
        };
        hooks.notice = [](void* p, const char* s, int32_t kind, messages::GameListReply reply) {
            self(p).notice(s, kind, reply);
        };
        hooks.player = [](void* p, oa_ref32) -> KingdomsPlayerInfo& { return self(p).local; };
        hooks.expansion = [](void* p) -> uint8_t { return self(p).session.expansion; };
        hooks.online = [](void*) -> uint8_t { return 0; };
        hooks.list_box = [](void* p, oa_ref32) -> KingdomsListBox& { return self(p).rows; };
        hooks.descriptions = [](void* p, oa_ref32) -> messages::GameDescriptions& {
            return self(p).games;
        };
        hooks.search = [](void* p, const char* ip) { self(p).value = ip; };
        hooks.release_descriptions = [](void* p, oa_ref32) { self(p).browser.descriptions = 0; };
        hooks.allocate_descriptions = [](void*) -> oa_ref32 { return 1; };
        hooks.enumerate = [](void* p, KingdomsGame&, messages::GameDescriptions&, int32_t) {
            return self(p).found;
        };
        hooks.clear = [](void* p, KingdomsListBox& box) {
            box = {};
            auto& s = self(p);
            s.entries.clear();
            if (auto* games = find(s.layers.front(), "GameList")) {
                games->children.clear();
                s.place_games(0);
            }
        };
        hooks.load_row = [](void*) { return std::make_unique<KingdomsGroupBox>(); };
        hooks.name_row = [](void* p, KingdomsGroupBox& group, const char*) {
            group.name = static_cast<oa_ref32>(self(p).entries.size() + 1);
        };
        hooks.find = [](void* p, KingdomsWindow&, const char* s, const char*) {
            auto& state = self(p);
            state.field = s;
            return state.field == "Join" ? &state.join : &state.summary;
        };
        hooks.state_text = [](void* p, KingdomsStatic&, int32_t, const char* text, int32_t) {
            auto& s = self(p);
            auto& root = s.layers.front();
            auto* games = find(root, "GameList");
            const auto* line = find(root, "GameInfoTemplate");
            const auto* source = find(root, s.field);
            if (!source || !games || !line || line->height <= 0)
                return;
            const int row = static_cast<int>(s.entries.size());
            auto& cell = games->children.emplace_back(*source);
            cell.y = games->y + row * line->height;
            caption(cell, text);
        };
        hooks.append = [](void* p, KingdomsListBox& box, std::unique_ptr<KingdomsGroupBox> group) {
            self(p).entries.push_back(std::move(group));
            ++box.item_count;
        };
        hooks.select = [](void* p, KingdomsListBox&, int32_t i) { self(p).select_game(i); };
        hooks.set_state = [](void* p, KingdomsButton& b, int32_t state) {
            b.state_index = state;
            if (auto* w = find(self(p).layers.front(), "Join"))
                w->state = state;
        };
        hooks.caption = [](void* p, KingdomsStatic&, const char* text, int32_t) {
            auto& s = self(p);
            s.label(s.field, text);
        };
        hooks.press = [](void* p, KingdomsButton&, uint32_t code, int32_t, int32_t) {
            if (code == 200)
                self(p).connection_click("Join", false);
        };
        menus.explain_join =
            [](
                void* p, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t, int32_t
            ) -> int32_t {
            auto& s = self(p);
            auto room = s.games[s.rows.selection];
            room.instance = {{a, b, c, d}};
            if (!s.session.join || !s.session.join(s.session.context, room, s.boot.player_name))
                return 0;
            s.action = Action::join;
            return 1;
        };
        menus.open_battle = [](void* p, frontend::BattleMenu*, int32_t, int32_t) {
            self(p).hosting = false;
            self(p).next = battle;
        };
    }

    // The template stays in file form so each new line owns its two captions.
    std::istringstream chat_template;
    KingdomsListBox chat_list{};

    /// Aligns complete chat rows with the bottom edge of the room.
    void place_chat(int top) {
        auto& box = *find(active(), "UserChat");
        const auto height = find(active(), "ChatTemplate")->height;
        const int count = chat_list.item_count;
        const int visible = std::min(count, (box.height - 1) / height);
        const int hidden = count - visible;
        top = std::clamp(top, 0, hidden);
        box.item_count = count;
        box.selection = chat_list.selection;
        box.first_row = chat_list.first_visible = top;
        box.last_row = chat_list.last_visible = top + visible - 1;
        const int start = box.y + box.height - visible * height;
        for (std::size_t i = 0; i < box.children.size(); ++i)
            box.children[i].y = start + (static_cast<int>(i / 2) - top) * height;
        place_slider(active(), hidden, top);
    }

    /// Binds each line to the room's template and follows the newest row.
    bool show_chat(uint32_t seat, std::string text) {
        constexpr uint32_t announcement = 10;
        auto* box = find(active(), "UserChat");
        const auto* line = find(active(), "ChatTemplate");
        const auto* name = find(active(), "ChatPlayerName");
        const auto* body = find(active(), "Message");
        if (!box || !line || !name || !body || line->height <= 0 || box->height <= line->height)
            return false;
        std::string author;
        if (seat == announcement)
            author = ">>";
        else {
            const uint32_t local_seat = session.match ? session.match->game.local_seat : 0;
            if (session.match) {
                const auto& seats = session.match->game.players;
                if (seat >= std::size(seats))
                    return false;
                const auto& player = seats[seat];
                author.assign(
                    player.name, std::find(std::begin(player.name), std::end(player.name), '\0')
                );
            }
            if (author.empty() && session.player_name)
                author = session.player_name(session.context, seat);
            if (author.empty() && seat == local_seat)
                author = hosting ? hosted.player : boot.player_name;
            author += ':';
        }
        if (!session.chat_font)
            frontend::not_implemented("chat font");
        const auto face = session.chat_font(name->font.name.text.c_str());
        if (face.slot < 0)
            return false;
        int32_t width{}, height{};
        text::fonts::gui_measure_font_text(
            face.handler, face.store, width, height, face.slot, author.c_str()
        );
        ++width;
        const int available = name->width + body->width - width;
        (void)text::fonts::text_wrap_font_line(
            face.handler, face.store, available, text.data(), face.slot
        );

        struct Line {
            State& room;
            Widget& box;
            Widget player{}, message{};
            KingdomsWindow row{}, label{}, content{};
        } binding{*this, *box};

        gui::AnimHooks h{};
        h.context = &binding;
        h.read_row = [](void* p, std::istream& stream) -> KingdomsWindow& {
            auto& b = *static_cast<Line*>(p);
            const std::string source{std::istreambuf_iterator<char>(stream), {}};
            auto doc = formats::gui::parse(source);
            if (!doc.ok() || doc.value->roots.size() != 2)
                frontend::not_implemented("chat row");
            b.player = std::move(doc.value->roots.front());
            b.message = std::move(doc.value->roots.back());
            b.label.width = b.player.width;
            b.content.left = b.message.x;
            b.content.width = b.message.width;
            return b.row;
        };
        h.find = [](void* p, KingdomsWindow&, const char* key, const char*) {
            auto& b = *static_cast<Line*>(p);
            if (key == "UserChat"sv)
                return &b.room.chat_list.window;
            return key == "Message"sv ? &b.content : &b.label;
        };
        h.caption = [](void* p, KingdomsWindow& field, const char* label, int32_t style) {
            auto& b = *static_cast<Line*>(p);
            auto& cell = &field == &b.label ? b.player : b.message;
            caption(cell, label);
            cell.texts.at(cell.state).alignment = style;
        };
        h.set_width = [](void*, KingdomsWindow& field, int32_t pixels) { field.width = pixels; };
        h.insert = [](void* p, KingdomsListBox& list, KingdomsWindow&) {
            auto& b = *static_cast<Line*>(p);
            b.player.width = b.label.width;
            b.message.width = b.content.width;
            b.message.x = b.content.left;
            auto& cells = b.box.children;
            if (list.item_count == list.item_limit) {
                cells.erase(cells.begin(), cells.begin() + 2);
                --list.selection;
            } else
                ++list.item_count;
            cells.push_back(std::move(b.player));
            cells.push_back(std::move(b.message));
        };
        h.select = [](void* p, KingdomsListBox& list, int32_t index) {
            auto& b = *static_cast<Line*>(p);
            gui::ListSelectHooks select{};
            select.context = &b.room;
            select.layout_slider = [](void* context, KingdomsListBox& rows) {
                self(context).place_chat(rows.first_visible);
            };
            select.notice_selection = [](void*, KingdomsListBox&) {};
            gui::gui_select_list_index(list, index, select);
        };
        KingdomsWindow panel{};
        bool shown = false;
        std::istringstream lines(std::move(text));
        for (std::string part; std::getline(lines, part);) {
            if (part.empty())
                continue;
            gui::gui_bind_user_chat(
                panel, chat_template, shown ? nullptr : author.c_str(), part.c_str(), width, h
            );
            shown = true;
        }
        return shown;
    }

    /// A game occupies one template height. A partial line cannot be picked.
    int game_page() {
        auto& root = layers.front();
        const auto* box = find(root, "GameList");
        const auto* line = find(root, "GameInfoTemplate");
        if (!box || !line || line->height <= 0 || box->height < line->height)
            frontend::not_implemented("game list row");
        return box->height / line->height;
    }

    /// The slider counts up from the bottom of the list.
    void place_games(int top) {
        auto& root = layers.front();
        const int page = game_page();
        auto& box = *find(root, "GameList");
        const int height = find(root, "GameInfoTemplate")->height;
        const int count = rows.item_count;
        const int hidden = std::max(0, count - page);
        top = std::clamp(top, 0, hidden);
        for (auto& cell : box.children)
            cell.y += (box.first_row - top) * height;
        box.item_count = count;
        box.first_row = top;
        rows.first_visible = top;
        box.last_row = std::min(count, top + page) - 1;
        rows.last_visible = box.last_row;
        box.selection = rows.selection;
        place_slider(root, hidden, top);
    }

    /// A pointer or arrow keeps the current page until the selection leaves it.
    void select_game(int index) {
        rows.selection = index;
        const int first = rows.first_visible;
        place_games(std::clamp(first, index - game_page() + 1, index));
    }

    /// Let the list handle Home, End and page changes with its inclusive visible range.
    bool game_key(int code) {
        constexpr int home = 0x4000004a, end = 0x4000004d, page_up = 0x4000004b,
                      page_down = 0x4000004e, down = 0x40000051, up = 0x40000052;
        constexpr auto keys = gui::toolkit_rules::keys();
        gui::WindowMessage key{};
        key.code = gui::ToolkitAccess::codes().key_down;
        switch (code) {
        case home:
            key.key = keys.home;
            break;
        case end:
            key.key = keys.end;
            break;
        case page_up:
            key.key = keys.page_up;
            break;
        case page_down:
            key.key = keys.page_down;
            break;
        case down:
            key.key = keys.down;
            break;
        case up:
            key.key = keys.up;
            break;
        default:
            return false;
        }
        gui::ListSelectHooks handlers{};
        handlers.context = this;
        handlers.layout_slider = [](void* p, KingdomsListBox& box) {
            self(p).place_games(box.first_visible);
        };
        handlers.notice_selection = [](void* p, KingdomsListBox&) {
            messages::ui_describe_game_rules(self(p).list);
        };
        handlers.choose = [](void* p, KingdomsListBox&, int32_t index) {
            self(p).select_game(index);
            messages::ui_describe_game_rules(self(p).list);
        };
        return gui::list_box_on_key(rows, &key, handlers, {});
    }

    /// Returns the online session's dialogue, or null when it has none.
    WarRoomDialogue* dialogue() const {
        return session.war_room_dialogue ? session.war_room_dialogue(session.context) : nullptr;
    }

    bool on_dialogue() const {
        return screen == view_profile || screen == edit_profile || screen == edit_registration;
    }

    /// The dialogue's slider and its buttons as installed, while its page fits
    /// and they are out of sight.
    std::vector<Widget> slider_parts;

    /// Shows the page's slider at the page's place, or hides it when all of
    /// the page is in view.
    void place_page_slider(const DialogueScroll& page) {
        auto* track = find(active(), page.slider);
        if (!track)
            return;
        auto parts = std::span(active().children).subspan(track - active().children.data());
        if (parts.size() < ScrollBar::parts)
            return;
        parts = parts.first(ScrollBar::parts);
        if (page.last > 0) {
            if (!slider_parts.empty())
                std::ranges::move(std::exchange(slider_parts, {}), parts.begin());
            place_slider(active(), page.last, page.position, page.slider);
            return;
        }
        if (!slider_parts.empty())
            return;
        slider_parts.assign(parts.begin(), parts.end());
        for (auto& part : parts) {
            part.frames.clear();
            part.width = 0;
        }
    }

    std::unique_ptr<ScrollBar> scrolling;

    /// Routes the slider's value to the list or rule that owns it.
    void scroll(ScrollBar& b) {
        auto& track = b.widgets.front();
        if (track.value != b.slider.value) {
            if (track.name.text == "MaxUnits") {
                change_units(b.slider.value);
                if (track.value != b.slider.value)
                    ops::slider_set_index(&b.slider, track.value, b.access());
            } else if (on_dialogue()) {
                if (auto* shown = dialogue())
                    shown->scroll_to(b.slider.maximum - b.slider.value);
            } else if (screen == battle)
                place_chat(b.slider.maximum - b.slider.value);
            else
                place_games(b.slider.maximum - b.slider.value);
        }
        b.display();
    }

    /// Begins capture on a slider or one of its own buttons.
    bool press_slider(std::size_t hit, int x, int y) {
        if ((screen != connection && screen != battle && !on_dialogue()) || hit == absent)
            return false;
        auto items = std::span(active().children);
        auto first = hit;
        while (first > 0 && items[first].kind != Kind::slider && hit - first < ScrollBar::parts)
            --first;
        if (items[first].kind != Kind::slider || hit - first >= ScrollBar::parts ||
            items.size() - first < ScrollBar::parts)
            return false;
        const auto& track = items[first];
        if (track.name.text == "slider" &&
            !(screen == battle ? chat_list.item_count : rows.item_count))
            return true;
        if (track.state == ops::face::disabled || track.maximum <= 0)
            return true;
        if (track.name.text == "MaxUnits")
            focus = first;
        scrolling = std::make_unique<ScrollBar>(items.subspan(first, ScrollBar::parts));
        scrolling->owner = &session;
        scrolling->press(hit - first, x, y);
        scroll(*scrolling);
        return true;
    }

    /// Applies a keyboard command without changing the selected list row.
    void scroll_key(std::string_view name, int key) {
        auto* track = find(active(), name);
        if (!track || track->maximum <= 0)
            return;
        auto items = std::span(active().children).subspan(track - active().children.data());
        if (items.size() < ScrollBar::parts)
            return;
        ScrollBar b(items.first(ScrollBar::parts));
        const auto a = b.access();
        const gui::WindowMessage press{a.codes().key_down, key};
        if (ops::slider_key_down(
                &b.slider,
                &press,
                gui::toolkit_rules::keys(),
                gui::toolkit_rules::slider_disabled_state,
                a.codes().key_down,
                a
            ))
            scroll(b);
    }

    /// Nudges or pages the unit slider.
    void scroll_units(int key) { scroll_key("MaxUnits", key); }

    /// Passes the selected control through the frontend's session checks.
    void connection_click(std::string_view name, bool twice) {
        if (name == "Recordings") {
            next = recordings;
            return;
        }
        if (name == "incbutton" || name == "decbutton") {
            constexpr auto keys = gui::toolkit_rules::keys();
            scroll_key("slider", name == "incbutton" ? keys.up : keys.down);
            return;
        }
        if ((name == "GameList" || name == "Join") && !rows.item_count)
            return;
        if (name == "Update") {
            found = 0;
            next = search;
            action = Action::search;
        }
        selected_control = name;
        messages::ui_handle_game_list_clicks(list, {twice ? 2u : 1u, 0});
    }

    /// The owner's seat controls the rules even if the host changed after joining.
    bool may_change_rules() const {
        if (session.restrict_control)
            return false;
        if (!session.match)
            return hosting;
        const auto& match = *session.match;
        const auto seat = match.game.local_seat;
        return match.game.players[seat].occupied && match.info[seat].host;
    }

    /// A pending room has no mission until the match owner supplies one.
    uint8_t effective_cheats(const KingdomsMatchSettings& rules) const {
        const auto* match = session.match;
        if (!match || !match->world.mission)
            return 0;
        return console::console_effective_cheats(match->game, rules, *match->world.mission);
    }

    /// Returns the seat number `0..7` of a seat group box, or `OA_KINGDOMS_PLAYER_COUNT`.
    static uint32_t seat_group(const Widget& w) {
        return w.name.text.size() == 1 && w.name.text[0] >= '0' && w.name.text[0] <= '7'
                   ? static_cast<uint32_t>(w.name.text[0] - '0')
                   : OA_KINGDOMS_PLAYER_COUNT;
    }

    /// Updates each seat row's team face from the live room.
    bool show_seats(Widget& root) {
        if (!session.seat_team)
            return false;
        bool changed = false;
        uint32_t seat = OA_KINGDOMS_PLAYER_COUNT;
        for (auto& w : root.children) {
            if (w.kind == Kind::group_box) {
                seat = seat_group(w);
                continue;
            }
            if (seat >= OA_KINGDOMS_PLAYER_COUNT)
                continue;
            if (w.name.text == "PlayerTeam") {
                const uint8_t clamped =
                    std::min(session.seat_team(session.context, seat), multiplayer::no_team);
                const int32_t state = multiplayer::team_stage_base + static_cast<int32_t>(clamped);
                if (w.state != state) {
                    w.state = state;
                    changed = true;
                }
            }
        }
        return changed;
    }

    /// Shows the room's check marks, unit slider and label from the same settings as F2.
    void show_rules(Widget& root) {
        constexpr std::string_view option_names[] = {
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
            "NumberOfUnits"
        };
        Form form;
        frontend::MatchOptionRow row{};
        for (std::size_t i = 0; i < std::size(option_names); ++i) {
            if (!find(root, option_names[i]))
                continue;
            const auto slot = form.button(option_names[i]);
            row.picture[i] = slot;
            // A script may have disabled these since the last refresh.
            form.get<KingdomsWindow>(slot).state_index = unchecked;
        }

        struct Controls {
            Form& form;
            Widget& root;
            bool enabled{};
            const State& room;

            Widget& widget(const KingdomsWindow& window) {
                return *find(root, form.desktop.store.name_text(&form, window.name));
            }
        } controls{form, root, may_change_rules(), *this};

        frontend::MatchOptionHooks h{};
        h.context = &controls;
        h.store = form.blocks;
        h.cheat_picture = [](void* p, const KingdomsMatchSettings* rules, const int32_t*) {
            return static_cast<Controls*>(p)->room.effective_cheats(*rules);
        };
        h.set_state = [](void* p, KingdomsWindow& window, int32_t state) {
            static_cast<Controls*>(p)->widget(window).state = state;
        };
        h.set_range = [](void* p, KingdomsWindow& window, int32_t range) {
            static_cast<Controls*>(p)->widget(window).maximum = range;
        };
        h.set_position = [](void* p, KingdomsWindow& window, int32_t index) {
            auto& c = *static_cast<Controls*>(p);
            auto& bar = c.widget(window);
            place_slider(c.root, bar.maximum, index, bar.name.text, c.enabled);
        };
        h.set_caption = [](void* p, KingdomsWindow& window, const char* text, int32_t) {
            caption(static_cast<Controls*>(p)->widget(window), text);
        };
        const auto* match = session.match;
        const auto& info = match ? match->info[match->game.local_seat] : local;
        frontend::ui_apply_match_option_widgets(
            row, 0, 1, session.rules(), info, nullptr, session.restrict_control, h
        );
    }

    /// Updates the room's selected limit, counting the first slider position as twenty.
    void change_units(int position) {
        if (!may_change_rules())
            return;
        session.rules().unit_modulus =
            std::min(OA_KINGDOMS_UNIT_MODULUS_MIN + position, OA_KINGDOMS_UNIT_MODULUS_MAX);
        show_rules(active());
    }

    /// Applies a room rule. The two negative choices are Map Revealed and Monarch Expendable.
    void change_rule(std::string_view name, bool selected) {
        auto& rules = session.rules();
        if (name == "MonarchDeath")
            rules.monarch_death =
                selected ? OA_KINGDOMS_MONARCH_DEATH_OFF : OA_KINGDOMS_MONARCH_DEATH_ON;
        else if (name == "StartLocations")
            rules.random_start_locations = selected;
        else if (name == "Mapping")
            rules.mapping_on = !selected;
        else if (name == "LineOfSight")
            rules.los_on = selected;
        else if (name == "CheatCodes") {
            rules.allow_cheating = selected;
            if (session.match) {
                if (effective_cheats(rules)) {
                    if (!session.apply_cheats)
                        frontend::not_implemented("apply cheats");
                    session.apply_cheats(session.context, 1, 0);
                } else {
                    if (!session.clear_cheats)
                        frontend::not_implemented("clear cheats");
                    session.clear_cheats(session.context);
                }
            }
        } else if (name == "CrusadesBalance") {
            rules.crusades_balance = selected;
            if (auto* match = session.match) {
                auto& info = match->info[match->game.local_seat];
                if (selected)
                    info.flags_hi |= OA_KINGDOMS_INFO_HI_CRUSADES;
                else
                    info.flags_hi &= static_cast<uint8_t>(~OA_KINGDOMS_INFO_HI_CRUSADES);
            }
        } else if (name == "MapScript") {
            rules.disable_map_script =
                !selected || (!session.map_script_available && session.briefing_text.empty());
        } else if (name == "SlowGame") {
            constexpr int32_t normal_limit = 200;
            rules.option_high = selected;
            const int32_t limit = selected ? OA_KINGDOMS_UNIT_MODULUS_MAX : normal_limit;
            if (rules.unit_modulus > limit)
                rules.unit_modulus = limit;
        }
        show_rules(active());
    }

    /// Supplies the live records and the launch settings to the host form.
    void form_click(std::string_view name, bool load);
    /// Dispatches the briefing, settings and timeout buttons.
    void dialog_click(std::string_view name);
};

void Screens::State::form_click(std::string_view name, bool load) {
    // A command-line name fills the gaps from saved text. With none set, a
    // launch the caller already filled stays as it is.
    if (load && screen == host &&
        (session.command.player_set || session.command.game_set || session.command.password_set)) {
        const auto saved = [this](std::string_view key) {
            for (const auto& spec : platform::text_rules)
                if (spec.name == key)
                    return platform::text_value(options, spec, "");
            return std::string{};
        };
        session.launch = {};
        multiplayer::keep_saved_host_texts(
            session.command, saved("PlayerName"), saved("GameName"), saved("GamePassword")
        );
        multiplayer::bind_host_command(session.launch, session.command);
    }
    Form f;
    selected_control = name;
    const messages::ControlClick click{1, f.button(name)};
    frontend::screens::ScreenMenuState menu{};
    frontend::screens::ScreenHooks screen_hooks{};
    screen_hooks.text_lock = [](void*) -> oa_ref32 { return 1; };
    screen_hooks.text_acquire = [](void*, oa_ref32) {};
    screen_hooks.text_release = [](void*, oa_ref32) {};
    lobby::BattleRoomHooks services{};

    f.list = &list;
    services.find_list = [](void* p, const char*, const char*) {
        return static_cast<Form*>(p)->list;
    };
    services.set_search_address = [](void*, messages::GameListScreen& screen, const char* ip) {
        std::snprintf(screen.address, sizeof(screen.address), "%s", ip);
    };
    services.set_edit = [](void* p, KingdomsSingleEdit& e, const char* text) {
        auto& form = *static_cast<Form*>(p);
        e.text.characters = form.text(text);
        e.text.length = static_cast<uint32_t>(std::strlen(text));
    };
    services.context = &f;
    lobby::BattleRoom room{
        game, menu, screen_hooks, f.desktop, options, services, {}, session.launch
    };
    auto common = [&](auto& h) {
        h.context = this;
        h.store = f.blocks;
        h.named = [](void* p, const KingdomsWindow&, const char* key) -> uint8_t {
            return self(p).selected_control == key;
        };
        h.lookup_line = hooks.lookup;
        h.show_line =
            [](
                void* p, oa_ref32, frontend::KingdomsMesgBox&, const char* s, int32_t kind, int32_t
            ) { self(p).notice(s, kind); };
        h.find_dialog = [](void* p, const char*, const char*) { return &self(p).browser.window; };
    };
    if (screen == address) {
        auto& text = input("TCPIPAddress");
        if (!load && name == "Ok") {
            std::cout << "Kingdoms join " << (text.empty() ? "local" : text) << '\n';
            if (!resolve(text)) {
                notice(hooks.lookup(this, "TCPIP_ADDRESS_MALFORMED"), 1);
                return;
            }
        }
        lobby::AddressDialog form{};
        form.edit = f.edit("TCPIPAddress", text);
        if (load) {
            if (const auto given = oa::platform::environment_value("OA_KINGDOMS_JOIN_ADDRESS"))
                text = given->substr(0, 253);
            else {
                lobby::net_store_game_address(form, true, room);
                text = room.address;
            }
            return;
        }
        auto& window = form.dialog.help.window;
        window.children_begin = Form::allocate(&f, sizeof(oa_ref32));
        window.children_end = window.children_begin + sizeof(oa_ref32);
        std::memcpy(Form::at(&f, window.children_begin), &form.edit, sizeof(oa_ref32));
        if (name == "Ok")
            found = 0;
        lobby::net_store_tcpip_address(form, click, room);
        if (window.close) {
            if (name == "Ok") {
                next = search;
                action = Action::search;
            } else
                next = connection;
        }
    } else if (screen == password) {
        frontend::PasswordDialog form{};
        form.edit = f.edit("Password", input("Password"));
        form.stored_code = passcode;
        frontend::PasswordHooks h{};
        common(h);
        h.password_code = [](void* p, const char* text) {
            const auto code = self(p).session.password_code;
            return code ? code(text) : multiplayer::password_code(text);
        };
        h.join_game = [](void* p, KingdomsWindow*) { messages::ui_show_join_error(self(p).list); };
        frontend::enter_game_password_handle_password(form, click, h);
        if (form.window.close && next.empty())
            next = connection;
    } else {
        frontend::HostForm form{};
        form.player_name = f.edit("PlayerName", input("PlayerName"));
        form.game_name = f.edit("GameName", input("GameName"));
        form.third_line = f.edit("GamePassword", input("GamePassword"));
        form.side = Form::allocate(&f, sizeof(KingdomsCheckBox));
        auto& side = f.get<KingdomsCheckBox>(form.side).window;
        auto* box = find(active(), "AllowCreon");
        side.state_count = box->state_count;
        side.state_index = box->state;
        f.expansion = session.expansion;
        services.has_iron_plague = [](void* p) -> uint8_t {
            return static_cast<Form*>(p)->expansion;
        };
        if (load) {
            lobby::net_read_hosted_options(form, true, room);
            for (auto ref : {form.player_name, form.game_name, form.third_line}) {
                auto& e = f.get<KingdomsSingleEdit>(ref);
                input(f.desktop.store.name_text(&f, e.window.name)) =
                    f.desktop.store.name_text(&f, e.text.characters);
            }
            box->state = side.state_index;
            return;
        }
        frontend::HostFormHooks h{};
        common(h);
        h.expansion_ready = hooks.expansion;
        h.find_widget = [](void* p, const char* key, const char*) {
            self(p).field = key;
            return &self(p).summary;
        };
        h.focus_widget = [](void* p, KingdomsWindow*) { self(p).focus_on(self(p).field); };
        h.register_player =
            [](void* p, const char* player, const char* title, const char* code, int32_t allow) {
                auto& s = self(p);
                s.hosted = {player, title, code, allow != 0};
            };
        h.open_room = [](void* p, oa_ref32, int32_t, int32_t) {
            self(p).next = battle;
            self(p).hosting = true;
            self(p).action = Action::host;
        };
        h.close_select = [](void* p, int32_t) { self(p).browser.window.close = 1; };
        h.leave_lobby = [](void* p) { self(p).entries.clear(); };
        frontend::host_game_handle_host_form(form, click, h);
        if (action == Action::host)
            lobby::net_read_hosted_options(form, false, room);
        if (form.window.close && next.empty())
            next = connection;
    }
}

void Screens::State::dialog_click(std::string_view name) {
    if (on_info()) {
        action = battle_panels->click(active(), std::string(name));
        if (action == Action::briefing || action == Action::settings)
            layers.back() = battle_panels->page();
        return;
    }
    Form f;
    const messages::ControlClick click{1, f.button(name)};
    frontend::DialogHooks h{};
    h.strings = f.blocks;
    h.context = &f;
    h.control = [](void* p, oa_ref32 ref) -> KingdomsWindow& {
        return static_cast<Form*>(p)->get<KingdomsWindow>(ref);
    };
    h.widget_named = [](void* p, KingdomsWindow* w, const char* key) -> uint8_t {
        auto& s = *static_cast<Form*>(p);
        return ops::window_is_named(w, key, gui::ToolkitAccess(s.desktop.store, s.desktop.hooks));
    };
    h.send_reject = [](void* p, uint32_t player, int32_t code) {
        auto& form = *static_cast<Form*>(p);
        form.result = Action::reject;
        form.recipient = player;
        form.code = code;
    };
    frontend::RejectPlayer dialog{};
    dialog.selected = session.late_player;
    frontend::ui_send_reject(dialog, click, h);
    if (dialog.window.close && session.match)
        netgame::records::net_send_reject(
            *session.match, f.recipient, static_cast<uint8_t>(f.code)
        );
    action = f.result;
}

Screens::Screens(AssetStore& store, Session session)
    : state_(std::make_unique<State>(store, std::move(session))) {
    open(connection);
}

Screens::~Screens() = default;

bool Screens::open(std::string_view id) {
    auto& s = *state_;
    if (s.scrolling) {
        s.scrolling->release();
        s.scrolling.reset();
    }
    Widget root;
    if (id == pause_menu) {
        s.battle_panels =
            std::make_unique<BattlePanels>(s.store, s.session, s.game, s.translations);
        if (!s.battle_panels->prepare("f2menumultiplayer"))
            return false;
        const auto ref = menus::ui_open_f2_menu(s.battle_panels->menus);
        if (!ref)
            return false;
        root = s.battle_panels->take_pause(ref);
    } else if (id == information) {
        if (s.on_info()) {
            s.screen = information;
            return true;
        }
        if (!s.battle_panels)
            s.battle_panels =
                std::make_unique<BattlePanels>(s.store, s.session, s.game, s.translations);
        if (!s.battle_panels->information(root))
            return false;
        id = information;
    } else if (id == briefing || id == settings_page) {
        if (!s.on_info() && !open(information))
            return false;
        for (std::size_t i = 0; i < controls().size(); ++i) {
            if (controls()[i].name.text == (id == briefing ? "Briefing" : "GameSettings")) {
                activate(i);
                return s.screen == id;
            }
        }
        return false;
    } else if (id == recordings) {
        s.recordings_list.read(s.session);
        root = recording_panel();
        id = recordings;
    } else {
        const auto it = std::ranges::find(installed, id);
        if (it == std::end(installed))
            return false;
        id = *it;
        const auto bytes = s.store.read_if_present("guis/" + std::string(id) + ".gui");
        if (!bytes)
            return false;
        auto doc = formats::gui::parse(
            {reinterpret_cast<const char*>(bytes->bytes.data()), bytes->bytes.size()}
        );
        if (!doc.ok() || doc.value->roots.size() != 1)
            return false;
        root = std::move(doc.value->roots.front());
        for (auto& child : std::exchange(root.children, {}))
            append(root, std::move(child));
        if (id == battle) {
            auto* player = find(root, "ChatPlayerName");
            auto* message = find(root, "Message");
            if (!player || !message)
                return false;
            std::ostringstream row;
            for (const auto& token : formats::gui::tokens({{*player, *message}}))
                row << token << ' ';
            s.chat_template = std::istringstream(row.str());
            s.chat_list = {};
            s.chat_list.selection = -1;
            s.chat_list.item_limit = std::numeric_limits<uint16_t>::max();
            s.chat_list.rows_at_bottom = s.chat_list.hide_selection = 1;
        }
        for (auto& w : root.children) {
            if (w.kind != Kind::static_widget)
                continue;
            // The row templates provide positions and fonts, never a live row.
            const auto& key = w.name.text;
            if ((id == connection && (key == "GameName" || key == "HostName")) ||
                (id == battle && (key == "ChatPlayerName" || key == "Message")) ||
                key == "HelpText") {
                caption(w, "");
                continue;
            }
            if (id == battle && key == "MapName") {
                caption(w, s.session.map_name);
                continue;
            }
            if (w.state >= 0 && static_cast<std::size_t>(w.state) < w.texts.size()) {
                const auto& label = w.texts[w.state].text.text;
                if (!label.empty())
                    caption(w, s.hooks.lookup(&s, label.c_str()));
            }
        }
        if (id == connection) {
            if (auto* button = find(root, "Mplayer")) {
                button->name = {10, "Recordings"};
                button->frames.clear();
                button->state_count = 3;
                button->state = 2;
                button->sounds.resize(1);
                button->sounds.front().name = {14, "menubutton.wav"};
                button->help.text = {17, "Watch a Recording"};
            }
            if (!find(root, "Name"))
                return false;
        }
        if (id == host && (!find(root, "PlayerName") || !find(root, "GameName") ||
                           !find(root, "GamePassword") || !find(root, "AllowCreon")))
            return false;
        if ((id == address && !find(root, "TCPIPAddress")) ||
            (id == password && !find(root, "Password")))
            return false;
    }
    if (id == host || id == search || id == password || id == address || id == recordings ||
        id == online) {
        while (!s.parents.empty())
            s.back();
        if (s.screen != connection && !open(connection))
            return false;
        s.label("HelpText", "");
    }
    const bool modal = id == notice_page || id == question || id == consent;
    if (modal) {
        auto* text = find(root, "Message");
        if (!text)
            return false;
        text->kind = Kind::static_widget;
        if (text->font.name.text.empty())
            text->font.name.text = "times new roman (100).gaf";
        caption(*text, s.message, wrapped);
        s.saved_focus = s.focus;
    }
    if (id == address || id == password || modal) {
        KingdomsWindow window{};
        window.width = root.width;
        window.height = root.height;
        frontend::profiles::WindowHooks hooks{};
        hooks.context = &root;
        hooks.move = [](void* p, KingdomsWindow&, int32_t x, int32_t y) {
            auto& dialog = *static_cast<Widget*>(p);
            for (auto& child : dialog.children) {
                child.x += x - dialog.x;
                child.y += y - dialog.y;
            }
            dialog.x = x;
            dialog.y = y;
        };
        frontend::profiles::ui_center_in_view(
            window, {s.layers.front().width, s.layers.front().height}, hooks
        );
    }
    if (id == battle || id == connection ||
        ((id == reject || id == leaderboard) && s.screen != battle) ||
        ((id == control || id == information) && s.screen != pause_menu)) {
        if (id != information)
            s.battle_panels.reset();
        s.parents.clear();
        s.layers.clear();
        s.recording_name.clear();
    } else {
        if (s.screen == id)
            return true;
        if (!s.layers.empty())
            s.parents.push_back(s.screen);
    }
    if (id == battle) {
        if (!s.session.map_script_available && s.session.briefing_text.empty())
            s.session.rules().disable_map_script = 1;
        constexpr int32_t default_units = 150;
        auto& rules = s.session.rules();
        const int32_t limit = rules.unit_modulus;
        rules.unit_modulus =
            limit < 1
                ? default_units
                : std::clamp(limit, OA_KINGDOMS_UNIT_MODULUS_MIN, OA_KINGDOMS_UNIT_MODULUS_MAX);
        s.show_rules(root);
        static_cast<void>(s.show_seats(root));
        if (auto* hidden = find(root, s.hosting ? "ViewMap" : "Map")) {
            hidden->frames.clear();
            hidden->width = 0;
        }
    }
    if (id == control && s.session.match && s.session.control) {
        auto& match = *s.session.match;
        auto& panel = *s.session.control;
        auto& window = panel.dialog.help.window;
        window.close = 0;
        if (s.session.queue)
            *s.session.queue = {};
        if (auto* hooks = s.session.actions) {
            auto& widgets = hooks->widgets;
            if (!widgets.toolkit)
                menus::not_implemented("widget services");
            gui::ToolkitAccess access(widgets.store, *widgets.toolkit, widgets.desktop);
            auto seats = std::span(match.game.players);
            auto seat = seats.begin();
            std::string group;
            for (auto& w : root.children) {
                if (w.kind == Kind::group_box) {
                    group = w.name.text;
                    while (seat != seats.end() && !menus::boot_candidate(*seat, *hooks))
                        ++seat;
                } else if (w.name.text == "PlayerName") {
                    if (w.font.name.text.empty())
                        w.font.name.text = "times new roman (100).gaf";
                    if (seat == seats.end())
                        caption(w, "");
                    else
                        caption(
                            w,
                            std::string_view(
                                seat->name,
                                std::find(std::begin(seat->name), std::end(seat->name), '\0')
                            )
                        );
                } else if (w.name.text == "BootPlayer") {
                    w.state = seat == seats.end() ? 0 : unchecked;
                    if (auto* row =
                            ops::window_find_named(&window, group.c_str(), "GroupBox", access))
                        if (auto* box =
                                ops::window_find_named(row, "BootPlayer", "CheckBox", access))
                            box->state_index = w.state;
                    if (seat != seats.end())
                        ++seat;
                }
            }
        }
        panel.watcher[0] = match.info[match.game.local_seat].flags & OA_KINGDOMS_INFO_LOW_OPTION;
        if (auto* watch = find(root, "Watching"))
            watch->state = panel.watcher[0] ? checked : unchecked;
    }
    s.layers.push_back(std::move(root));
    if (id == information)
        s.layers.push_back(s.battle_panels->page());
    s.screen = id;
    s.focus = s.held = absent;
    if (!modal)
        s.message.clear();
    if (id == connection) {
        s.found = 0;
        s.rows = {};
        s.entries.clear();
        s.browser.window.close = 0;
        s.browser.rows = 1;
        messages::ui_read_player_options(
            s.options, s.names, s.session.launch.player ? s.session.launch.player : "", 1
        );
        s.focus_on("Name");
        if (auto* join = find(s.active(), "Join"))
            join->state = 0;
    }
    if (id == address || id == host)
        s.form_click({}, true);
    if (id == address)
        s.focus_on("TCPIPAddress");
    if (id == password)
        s.focus_on("Password");
    if (id == host)
        s.focus_on("PlayerName");
    if (id == battle)
        s.focus_on("Chat");
    if (id == edit_profile)
        s.focus_on("EMail");
    if (id == edit_registration)
        s.focus_on("ChangePassword");
    return true;
}

std::string_view Screens::current() const {
    return state_->screen;
}

std::span<const Widget> Screens::controls() const {
    if (state_->layers.empty())
        return {};
    return state_->active().children;
}

std::span<const Widget> Screens::panels() const {
    return state_->layers;
}

std::string_view Screens::notice() const {
    return current() == recordings ? state_->recordings_list.message : state_->message;
}

const std::string& Screens::value() const {
    return state_->value;
}

const HostedGame& Screens::hosted() const {
    return state_->hosted;
}

void Screens::refuse(std::string reason) {
    auto& s = *state_;
    if (s.screen == recordings) {
        s.recordings_list.message = std::move(reason);
        s.recordings_list.refused = true;
    } else {
        s.message = std::move(reason);
        if (!s.layers.empty())
            s.label("HelpText", s.message);
    }
}

bool Screens::in_war_room() const {
    return state_->screen == online ||
           std::ranges::find(state_->parents, online) != state_->parents.end();
}

std::string Screens::shown_text(const Widget& entry) const {
    const auto& text = entry.edit_text.text;
    if (!state_->on_dialogue())
        return text;
    const auto* shown = state_->dialogue();
    return shown && shown->masked(entry.name.text) ? std::string(text.size(), '*') : text;
}

bool Screens::follow_dialogue() {
    auto& s = *state_;
    auto* shown = s.dialogue();
    if (!shown || !in_war_room() || s.on_message())
        return false;
    bool changed = false;
    const auto wanted = shown->screen();
    // A dialogue that opened another stays under it until that one closes.
    while (s.on_dialogue() && s.screen != wanted &&
           (wanted.empty() || std::ranges::find(s.parents, wanted) != s.parents.end())) {
        s.back();
        changed = true;
    }
    if (!wanted.empty() && s.screen != wanted) {
        s.slider_parts.clear();
        if (!open(wanted)) {
            s.notice(("Could not open " + std::string(wanted)).c_str(), 0);
            shown->dismiss();
            s.label("HelpText", s.message);
            return true;
        }
        shown->opened(s.active(), s.store);
        s.place_page_slider(shown->scroll());
        changed = true;
    }
    if (s.on_dialogue() && shown->refresh(s.active(), s.store)) {
        s.place_page_slider(shown->scroll());
        changed = true;
    }
    if (const auto notice = shown->take_notice(); !notice.text.empty()) {
        s.notice(notice.text.c_str(), 0);
        if (!open(notice.asks ? consent : notice_page))
            s.label("HelpText", s.message);
        changed = true;
    }
    return changed;
}

bool Screens::update() {
    auto& s = *state_;
    if (s.scrolling) {
        s.scrolling->pulse();
        s.scroll(*s.scrolling);
        return true;
    }
    if (follow_dialogue())
        return true;
    auto& owner = s.session;
    if (s.screen == control && owner.confirmation && owner.confirmation->answer) {
        s.message = owner.confirmation->text;
        return open(question);
    }
    if (s.screen == control && owner.control && owner.control->dialog.help.window.close) {
        s.back();
        return true;
    }
    if (s.screen == battle && owner.receive_chat) {
        uint32_t seat{};
        std::string text;
        if (owner.receive_chat(owner.context, seat, text) && s.show_chat(seat, text))
            return true;
    }
    if (s.screen == battle && s.show_seats(s.active()))
        return true;
    if (s.screen == battle && owner.poll) {
        const auto event = owner.poll(owner.context, owner.late_player);
        if (event == Overlay::reject)
            return open(reject);
        if (event == Overlay::leaderboard && !open(leaderboard))
            return false;
    }
    if (s.screen != leaderboard)
        return false;
    if (!owner.scores)
        return true;
    const auto scores = owner.scores(owner.context);
    std::size_t row = 0;
    for (auto& w : s.active().children) {
        const std::string& name = w.name.text;
        if (name != "Player" && name != "Kills" && name != "Losses" && name != "Score")
            continue;
        if (w.font.name.text.empty())
            w.font.name.text = "times new roman (100).gaf";
        if (row >= scores.size())
            caption(w, "");
        else {
            const auto& score = scores[row];
            if (name == "Player")
                caption(w, score.player);
            else
                caption(
                    w,
                    std::to_string(
                        name == "Kills"    ? score.kills
                        : name == "Losses" ? score.losses
                                           : score.score
                    )
                );
        }
        if (name == "Score")
            ++row;
    }
    return true;
}

void Screens::discovered(std::span<const messages::ListedGame> games) {
    auto& s = *state_;
    if (s.screen == search) {
        s.back();
    }
    if (s.screen != connection)
        return;
    if (games.size() > s.games.size())
        frontend::not_implemented("game descriptions full");
    std::copy(games.begin(), games.end(), s.games.begin());
    for (auto& g : std::span(s.games).first(games.size())) {
        g.game[sizeof(g.game) - 1] = g.host[sizeof(g.host) - 1] = g.map[sizeof(g.map) - 1] = '\0';
        g.description.stored_text[sizeof(g.description.stored_text) - 1] = '\0';
    }
    s.last_row = -1;
    s.found = static_cast<int32_t>(games.size());
    messages::ui_fill_game_summary(s.list);
}

Action Screens::activate(std::size_t index, bool twice) {
    auto& s = *state_;
    if (s.layers.empty() || index >= controls().size())
        return Action::none;
    auto& w = s.active().children[index];
    const std::string& name = w.name.text;
    s.next = {};
    s.action = Action::none;
    const bool modal = s.on_message();
    const bool room_option =
        s.screen == battle && w.kind == Kind::check_box && name != "PlayerReady";
    if (room_option && (w.state == 0 || !s.may_change_rules()))
        return Action::none;
    if ((modal && name != "Yes" && name != "No" && name != "Ok" && name != "Cancel") ||
        ((name == "Control" || name == "BootPlayer") && w.state == 0))
        return Action::none;
    s.message.clear();
    if (s.session.sound && !w.sounds.empty() && !w.sounds.front().name.text.empty())
        s.session.sound(s.session.context, w.sounds.front().name.text);
    if (modal) {
        const bool yes = name == "Yes";
        const bool agreed = s.screen == consent && name == "Ok";
        const auto reply = std::exchange(s.reply, messages::GameListReply::none);
        s.back();
        s.focus = s.saved_focus;
        if (in_war_room()) {
            if (auto* shown = agreed ? s.dialogue() : nullptr)
                shown->agree();
            static_cast<void>(follow_dialogue());
            return Action::none;
        }
        if (s.screen == control && s.session.confirmation) {
            if (auto answer = std::exchange(s.session.confirmation->answer, nullptr))
                answer(yes ? 4 : 8);
            if (s.session.control && s.session.control->dialog.help.window.close)
                s.action = Action::dismiss;
        } else if (reply == messages::GameListReply::connect && yes) {
            s.hooks.connect(&s, 0);
            s.browser.window.close = 1;
        } else if (reply == messages::GameListReply::refresh)
            s.connection_click("Update", false);
    } else if (s.screen == recordings) {
        s.action = s.recordings_list.press(name, twice, s.value);
        if (s.action == Action::dismiss) {
            s.next = connection;
            s.action = Action::none;
        }
    } else if (w.kind == Kind::single_edit || w.kind == Kind::edit_box) {
        s.focus = index;
    } else if (
        w.kind == Kind::button || w.kind == Kind::check_box || w.kind == Kind::radio_button ||
        w.kind == Kind::list_box || w.kind == Kind::stage_button
    ) {
        if (w.kind == Kind::check_box && w.state != 0)
            w.state = w.state == checked ? unchecked : checked;
        if (s.on_dialogue()) {
            if (auto* shown = s.dialogue()) {
                shown->press(s.active(), std::string(name));
                static_cast<void>(follow_dialogue());
            }
            return Action::none;
        }
        if (room_option)
            s.change_rule(name, w.state == checked);
        else if (s.screen == connection)
            s.connection_click(name, twice);
        else if (s.screen == address || s.screen == host || s.screen == password)
            s.form_click(name, false);
        else if (s.on_info() || s.screen == reject)
            s.dialog_click(name);
        else if (s.screen == control) {
            auto& session = s.session;
            if (session.control && session.match && session.queue && session.actions) {
                const auto& widgets = session.actions->widgets;
                auto& root = session.control->dialog.help.window;
                if (!widgets.toolkit)
                    menus::not_implemented("widget services");
                const gui::ToolkitAccess access(widgets.store, *widgets.toolkit, widgets.desktop);
                auto* parent = &root;
                if (name == "BootPlayer") {
                    for (auto n = index; n > 0; --n) {
                        const auto& group = controls()[n - 1];
                        if (group.kind != Kind::group_box)
                            continue;
                        parent = ops::window_find_named(
                            &root, group.name.text.c_str(), "GroupBox", access
                        );
                        break;
                    }
                }
                auto* hit = parent ? ops::window_find_named(parent, name.c_str(), nullptr, access)
                                   : nullptr;
                if (hit) {
                    if (w.kind == Kind::check_box)
                        hit->state_index = w.state;
                    menus::Click click{1, access.reference(hit)};
                    ui_cancel_watch(
                        *session.control, click, *session.match, *session.queue, *session.actions
                    );
                    if (root.close)
                        s.action = Action::dismiss;
                }
            } else if (name == "Cancel" || name == "Ok")
                s.action = Action::dismiss;
        } else if (s.screen == pause_menu) {
            if (name == "GameInfo")
                s.next = information;
            else if (name == "Options")
                s.next = options_page;
            else if (name == "Control")
                s.next = control;
            else if (name == "Resume")
                s.action = Action::dismiss;
        } else if (
            s.screen == options_page || s.screen == choose_map || s.screen == view_map ||
            s.screen == online
        ) {
            if (name == "Ok" || name == "OK" || name == "Cancel")
                s.action = Action::dismiss;
        } else if (s.screen == battle) {
            if (name == "Previous")
                s.next = connection;
            else if (name == "Play") {
                s.value = s.recording_name;
                s.action = Action::play;
            } else if (name == "Options")
                s.action = Action::options;
            else if (name == "Map")
                s.action = Action::choose_map;
            else if (name == "ViewMap")
                s.action = Action::view_map;
            else if (name == "PlayerTeam") {
                uint32_t seat = OA_KINGDOMS_PLAYER_COUNT;
                for (auto n = index; n > 0; --n) {
                    const auto& group = controls()[n - 1];
                    if (group.kind != Kind::group_box)
                        continue;
                    seat = Screens::State::seat_group(group);
                    break;
                }
                // The room keeps this player in seat 0.
                if (seat == 0 && s.session.choose_team && s.session.seat_team) {
                    const auto next_mark =
                        multiplayer::next_team(s.session.seat_team(s.session.context, seat));
                    if (auto error = s.session.choose_team(s.session.context, next_mark);
                        !error.empty())
                        s.message = std::move(error);
                    static_cast<void>(s.show_seats(s.active()));
                }
            }
        }
    }
    switch (s.action) {
    case Action::online:
        s.next = online;
        break;
    case Action::options:
        s.next = options_page;
        break;
    case Action::view_map:
        s.next = view_map;
        break;
    case Action::choose_map:
        s.next = choose_map;
        break;
    case Action::briefing:
        s.screen = briefing;
        break;
    case Action::settings:
        s.screen = settings_page;
        break;
    case Action::reject:
    case Action::dismiss:
        s.back();
        break;
    default:
        break;
    }
    if (s.next == connection && s.layers.size() > 1) {
        auto notice = std::move(s.message);
        s.back();
        if (s.message_kind)
            s.message = std::move(notice);
        s.focus = absent;
    } else if (!s.next.empty() && !open(s.next))
        s.message = "Could not open " + std::string(s.next);
    if (const auto kind = std::exchange(s.message_kind, 0)) {
        if (!open(kind == 4 ? question : notice_page))
            s.label("HelpText", s.message);
    } else if (!s.message.empty())
        s.label("HelpText", s.message);
    return s.action;
}

void Screens::hover(int x, int y) {
    auto& s = *state_;
    if (s.scrolling) {
        s.scrolling->move(x, y);
        s.scroll(*s.scrolling);
        return;
    }
    auto& files = s.recordings_list;
    if (s.on_dialogue()) {
        std::string_view help;
        for (const auto& w : controls())
            if (w.kind == Kind::button && x >= w.x && y >= w.y && int64_t(x) - w.x < w.width &&
                int64_t(y) - w.y < w.height)
                help = w.help.text.text;
        if (auto* line = find(s.active(), "HelpText"))
            caption(*line, help);
        return;
    }
    if (current() != recordings && current() != connection)
        return;
    files.hover.clear();
    files.help.clear();
    if (current() == recordings && (files.asking || files.refused)) {
        files.hover = files.answer(x, y);
        return;
    }
    for (const auto& w : controls()) {
        if (w.kind != Kind::button || x < w.x || y < w.y || int64_t(x) - w.x >= w.width ||
            int64_t(y) - w.y >= w.height)
            continue;
        files.hover = w.name.text;
        files.help = w.help.text.text;
    }
    if (current() == connection)
        s.label("HelpText", files.help);
}

Action Screens::pointer(int x, int y, bool down) {
    auto& s = *state_;
    auto& files = s.recordings_list;
    if (!down && s.scrolling) {
        s.scrolling->release();
        s.scrolling.reset();
        return Action::none;
    }
    hover(x, y);
    if (current() == recordings && (files.asking || files.refused)) {
        if (down)
            files.held = files.hover;
        else if (std::exchange(files.held, {}) == files.hover && !files.hover.empty()) {
            files.sound(s.session, files.hover);
            return files.press(files.hover, false, s.value);
        }
        return Action::none;
    }
    files.held = down ? files.hover : "";
    if (current() == recordings && down) {
        files.held_row = files.row_at(x, y);
        if (!files.held_row)
            files.last_click.reset();
    }
    std::size_t hit = absent;
    for (std::size_t i = 0; i < controls().size(); ++i) {
        const auto& w = controls()[i];
        if (w.kind == Kind::static_widget || w.kind == Kind::group_box || w.kind == Kind::window)
            continue;
        if (x >= w.x && y >= w.y && int64_t(x) - w.x < w.width && int64_t(y) - w.y < w.height)
            hit = i;
    }
    if (down) {
        if (s.press_slider(hit, x, y)) {
            s.held = absent;
            return Action::none;
        }
        s.held = hit;
        return Action::none;
    }
    if (std::exchange(s.held, absent) != hit || hit == absent)
        return Action::none;
    const auto& w = controls()[hit];
    if (w.name.text == "GameList") {
        if (current() == recordings) {
            const auto row = files.row_at(x, y);
            if (!row || row != files.held_row) {
                files.last_click.reset();
                return Action::none;
            }
            const auto now = std::chrono::steady_clock::now();
            const bool twice = files.last_click == row && now - files.when <= 500ms;
            files.select(*row);
            files.last_click = row;
            files.when = now;
            return activate(hit, twice);
        }
        const auto* row = find(s.active(), "GameInfoTemplate");
        if (row && row->height > 0) {
            const int item = s.rows.first_visible + (y - w.y) / row->height;
            if (item > s.rows.last_visible || item >= s.rows.item_count)
                return Action::none;
            const auto now = std::chrono::steady_clock::now();
            const bool twice = s.last_row == item && now - s.clicked <= 500ms;
            s.last_row = item;
            s.clicked = now;
            s.select_game(item);
            return activate(hit, twice);
        }
    }
    return activate(hit);
}

Action Screens::key(int32_t code) {
    constexpr int enter = 13, escape = 27, backspace = 8, tab = 9, up = 0x40000052,
                  down = 0x40000051;
    auto& s = *state_;
    if (s.on_message())
        return activate(s.message_key(code));
    if (current() == search && code == escape) {
        s.back();
        return Action::dismiss;
    }
    if (code == 0x4000003b && current() == battle && s.session.match) {
        open(pause_menu);
        return Action::none;
    }
    if ((code == escape || code == enter) &&
        (current() == pause_menu || current() == leaderboard || current() == briefing ||
         current() == settings_page || current() == view_map ||
         (current() == information && code == escape))) {
        s.back();
        return Action::dismiss;
    }
    if (current() == recordings) {
        auto& files = s.recordings_list;
        if (files.asking || files.refused) {
            if (code == enter || code == escape) {
                const auto* button = files.refused ? "Ok" : code == enter ? "Yes" : "No";
                files.sound(s.session, button);
                return files.press(button, false, s.value);
            }
            return Action::none;
        }
        if (code == up || code == down)
            files.select(files.selected + (code == up ? -1 : 1));
    }
    if (current() == connection && s.rows.item_count && s.game_key(code))
        return Action::none;
    if (code == tab) {
        const auto size = controls().size();
        auto focus = s.focus;
        for (std::size_t n = 0; n < size; ++n) {
            focus = (focus + 1) % size;
            if (controls()[focus].kind == Kind::single_edit ||
                controls()[focus].kind == Kind::edit_box) {
                s.focus = focus;
                break;
            }
        }
        return Action::none;
    }
    if (current() == battle && s.focus < controls().size() &&
        controls()[s.focus].name.text == "MaxUnits" && code != escape) {
        constexpr int left = 0x40000050, right = 0x4000004f, page_up = 0x4000004b,
                      page_down = 0x4000004e;
        constexpr auto keys = gui::toolkit_rules::keys();
        switch (code) {
        case page_up:
            s.scroll_units(keys.page_up);
            return Action::none;
        case page_down:
            s.scroll_units(keys.page_down);
            return Action::none;
        case up:
        case right:
            s.scroll_units(keys.up);
            return Action::none;
        case down:
        case left:
            s.scroll_units(keys.down);
            return Action::none;
        default:
            s.focus_on("Chat");
        }
    }
    if (current() == battle && code == enter)
        s.focus_on("Chat");
    if (s.focus < controls().size()) {
        auto& w = s.active().children[s.focus];
        auto& text = w.edit_text.text;
        if (code == enter && w.name.text == "Chat") {
            auto line = std::exchange(text, {});
            caption(w, {});
            const auto start = line.find_first_not_of(' ');
            if (start == std::string::npos)
                return Action::none;
            const auto input = std::string_view(line).substr(start);
            auto& owner = s.session;
            if (input.front() == '+') {
                const auto command = input.substr(1);
                std::string verb(command.substr(0, command.find(' ')));
                for (char& ch : verb)
                    if (ch >= 'A' && ch <= 'Z')
                        ch = static_cast<char>(ch + ('a' - 'A'));
                if (verb.starts_with("whisper")) {
                    refuse(
                        "<Whisper disabled while not in gathering. Click the button at the "
                        "end of the chat line to re-enter the gathering>"
                    );
                    return Action::none;
                }
                if (verb == "page" || verb == "p") {
                    if (owner.page)
                        owner.page(owner.context, command);
                    else
                        refuse("Paging is unavailable.");
                    return Action::none;
                }
            }
            constexpr auto record = ".record"sv;
            if (input == record || input.starts_with(".record ")) {
                s.recording_name = input == record ? ""sv : input.substr(record.size() + 1);
                s.value = s.recording_name;
                s.label("HelpText", s.recording_name);
                return Action::none;
            }
            s.value = std::move(line);
            if (owner.chat) {
                owner.chat(owner.context, s.value);
                s.show_chat(owner.match ? owner.match->game.local_seat : 0, s.value);
            } else
                refuse("Chat is unavailable.");
            return Action::chat;
        }
        constexpr std::size_t name_limit = 15, long_limit = 253;
        auto limit = current() == address || current() == battle ? long_limit : name_limit;
        if (s.on_dialogue())
            if (const auto* shown = s.dialogue())
                limit = shown->text_limit(w.name.text);
        if (code == backspace && !text.empty())
            text.pop_back();
        if (code >= ' ' && code < 127 && text.size() < limit)
            text.push_back(static_cast<char>(code));
        caption(w, shown_text(w));
    }
    if (code != escape && code != enter)
        return Action::none;
    std::string_view name = code == enter ? "Ok" : "Cancel";
    if (s.on_dialogue())
        name = code == enter || current() == view_profile ? "Okay" : "Cancel";
    if (current() == recordings && code == enter)
        name = "Watch";
    if (current() == connection)
        name = code == enter ? "Join" : "MainMenu";
    if (current() == battle) {
        if (code == enter)
            return Action::none;
        name = "Previous";
    }
    for (std::size_t i = 0; i < controls().size(); ++i)
        if (controls()[i].name.text == name)
            return activate(i);
    return Action::none;
}

void Screens::draw_pictures(const Widget& panel, present::surface::Frame& frame) const {
    const auto* shown = in_war_room() ? state_->dialogue() : nullptr;
    if (!shown)
        return;
    for (const auto& picture : shown->pictures()) {
        const auto place = std::ranges::find_if(panel.children, [&](const Widget& w) {
            return w.name.text == picture.control;
        });
        if (place == panel.children.end())
            continue;
        const auto columns = static_cast<std::size_t>(picture.width);
        for (int32_t y = 0; y < picture.height; ++y) {
            for (int32_t x = 0; x < picture.width; ++x) {
                const int32_t column = place->x + x, row = place->y + y;
                if (column < 0 || row < 0 || column >= frame.width() || row >= frame.height())
                    continue;
                const auto sample =
                    picture.samples
                        [static_cast<std::size_t>(y) * columns + static_cast<std::size_t>(x)];
                if (sample != dialogue_clear_sample)
                    frame.pixels()
                        [static_cast<std::size_t>(row) * static_cast<std::size_t>(frame.stride()) +
                         static_cast<std::size_t>(column)] = sample;
            }
        }
    }
}

void Screens::draw(present::surface::Frame& frame) const {
    const bool modal =
        current() == host || current() == address || current() == password || current() == search;
    if (modal || current() == recordings || current() == connection)
        state_->recordings_list.draw(frame, current() == recordings, state_->session.folder);
    if (modal) {
        constexpr uint16_t black = 0x8000;
        present::blit::Draw shade{};
        shade.dest_right = frame.width();
        shade.dest_bottom = frame.height();
        shade.blend = present::blit::Blend::average;
        present::blit::scale_picture(frame, {1, 1, &black}, shade);
    }
}

} // namespace oa::kingdoms::ui::screens_multiplayer
