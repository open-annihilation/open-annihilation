// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include "battle_panels.hpp"
#include "dialogue_lists.hpp"
#include "dialogue_text.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/text_ticker.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/base/text.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/formats/url.hpp"
#include "oa/netgame/http/lookup.hpp"
#include "oa/netgame/recorder_commands.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/library/recordings_button.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <iostream>
#include <limits>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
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
constexpr auto edit_profile = "byprofileeditdialogue"sv;
constexpr auto edit_registration = "byeditregistrationdialogue"sv;
constexpr auto question = "yesno"sv;
constexpr auto notice_page = "ok"sv;
constexpr auto consent = "okcancel"sv;
constexpr std::string_view installed[] = {question,      notice_page, consent,    pause_menu,
                                          options_page,  view_map,    choose_map, briefing,
                                          settings_page, online,      connection, battle,
                                          control,       address,     password,   host,
                                          search,        information, reject,     leaderboard};

/// A screen an online session can show, and the installed panel it is made of.
/// The dialogue gives the oa_by_register panels and byregisterconsole itself
/// (WarRoomDialogue::layout).
struct OnlineScreen {
    std::string_view id{};
    std::string_view file{};
    /// Whether the panel stands where its file or the dialogue places it: a
    /// row's menu, or a window of a console. The others stand in the middle.
    bool placed{};
};

constexpr OnlineScreen session_screens[] = {
    {"byloginconsole", "byloginconsole"},
    {"oa_by_register", "oa_by_register"},
    {"oa_by_register_deck", "oa_by_register_deck"},
    {"byregisterconsole", "byregisterconsole"},
    {"byviewprofiledialogue", "byviewprofiledialogue"},
    {edit_profile, edit_profile},
    {edit_registration, edit_registration},
    {"byeditaffiliationdialogue", "byeditaffiliationdialogue"},
    {"bywarconsole", "bywarconsole"},
    {"bywarplayerpagedialogue", "bywarplayerpagedialogue"},
    {"bypagemessagedialogue", "bypagemessagedialogue"},
    {"rc1line", "rc1line", true},
    {"rc2line", "rc2line", true},
    {"rc3line", "rc3line", true},
    {"rc4line", "rc4line", true},
    {"bygatheringcreatedialogue", "bygatheringcreatedialogue"},
    {"byviewgatheringdialogue", "byviewgatheringdialogue"},
    {"oa_by_gathering_password", password},
    {"bylocatordialogue", "bylocatordialogue"},
    {"bymetamovie", "bymetamovie"},
    {"bymovieviewerdialogue", "bymovieviewerdialogue"},
    {"bybattlehostdialogue", "bybattlehostdialogue"},
    {"bymetabattlehostdialogue", "bymetabattlehostdialogue"},
    {"bybattleformingdialogue", "bybattleformingdialogue"},
    {"oa_by_battle_password", password},
    {"bybattleinprogressdialogue", "bybattleinprogressdialogue"},
    {"oa_by_quickplay", "bybattlehostdialogue"},
    {"oa_by_quickplay_searching", "bybattlehostdialogue"},
    {"oa_by_quickplay_map", "choosemap"},
    {"bymetaconsole", "bymetaconsole"},
    {"bymetaleave", "bymetaleave"},
    {"bymetawarconsole", "bymetawarconsole"},
    {"bymetawarpeoplewindow", "bymetawarpeoplewindow", true},
    {"bymetawargatheringwindow", "bymetawargatheringwindow", true},
    {"bymetawarbattleswindow", "bymetawarbattleswindow", true},
    {"bymetawarfinderwindow", "bymetawarfinderwindow", true},
    {"bynniconsole", "bynniconsole"},
    {"byhelpconsole", "byhelpconsole"},
    {"byladdersearchdialogue", "byladdersearchdialogue"},
    {"byhouseconsole_honor", "byhouseconsole_honor"},
    {"byhouseconsole_terror", "byhouseconsole_terror"},
    {"byhousenonmember", "byhousenonmember"},
    {"byacceptorrejectalldialogue", "byacceptorrejectalldialogue"},
    {"byhcrestdialogue", "byhcrestdialogue"},
    {"byhcreate1dialogue", "byhcreate1dialogue"},
    {"byhcreate2dialogue", "byhcreate2dialogue"},
};
using gui::panel::caption;
using gui::panel::find;
using gui::panel::place_slider;
using gui::panel::ScrollBar;
constexpr int checked = 4;
constexpr int unchecked = 3;

constexpr auto absent = std::string::npos;

/// Returns the toolkit's key for one that moves through a list or edits a line; 0 for another.
int32_t toolkit_key(int32_t code) {
    constexpr int backspace = 8, del = 0x7f, home = 0x4000004a, end = 0x4000004d,
                  page_up = 0x4000004b, page_down = 0x4000004e, right = 0x4000004f,
                  left = 0x40000050, down = 0x40000051, up = 0x40000052;
    constexpr auto keys = gui::toolkit_rules::keys();
    switch (code) {
    case backspace:
        return keys.backspace;
    case del:
        return keys.del;
    case home:
        return keys.home;
    case end:
        return keys.end;
    case page_up:
        return keys.page_up;
    case page_down:
        return keys.page_down;
    case left:
        return keys.left;
    case right:
        return keys.right;
    case down:
        return keys.down;
    case up:
        return keys.up;
    default:
        return 0;
    }
}

/// Tells whether a toolkit key moves through a list.
bool moves_list(int32_t key) {
    constexpr auto keys = gui::toolkit_rules::keys();
    return key == keys.home || key == keys.end || key == keys.page_up || key == keys.page_down ||
           key == keys.up || key == keys.down;
}

bool is_entry(const Widget& w) {
    return w.kind == Kind::single_edit || w.kind == Kind::edit_box;
}

/// Tells whether a control makes a button's sounds.
bool clicks(const Widget& w) {
    return w.kind == Kind::button || w.kind == Kind::radio_button || w.kind == Kind::stage_button;
}

/// The longest time between the two presses of a double click.
constexpr auto double_click = 500ms;
/// The farthest the pointer moves between them, in columns and in rows.
constexpr int double_click_reach = 2;

/// The alignment of a sentence that wraps and stands in the middle of its box.
constexpr int32_t wrapped = 0x10;
/// The menus' small font, for words that need more room than their box has.
constexpr std::string_view small_font = "times new roman (100).gaf";
/// The box of a page from another player.
constexpr std::string_view page_message = "bypagemessagedialogue";

/// Holds the records used during one dialog notification. Space covers the
/// host's three edits, names, checkbox, notification source and room or notice.
struct Form : gui::panel::Records {
    messages::GameList* list{};
    bool expansion{};
    Action result{};
    uint32_t recipient{};
    int32_t code{};

    messages::OptionStore blocks{this, allocate, nullptr, at};

    Form() {
        desktop.hooks.is_class = [](void*, oa_ref32, const char* kind) {
            return kind == "SingleEdit"sv;
        };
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

/// Reads the complete run of aligned, zero-terminated tips following the frame name.
/// Installations that contain just the archives have no such table.
std::vector<std::string> installed_tips(const AssetStore& store) {
    constexpr uint32_t max_file = 8 * 1024 * 1024;
    constexpr std::size_t count = 21, longest = 255, alignment = 4;
    constexpr auto marker = "MarquiCorners\0"sv;
    std::unique_ptr<ResourceFile, decltype(&AssetStore::close)> file(
        store.open("KINGDOMS.icd", LoosePolicy::prefer_loose), AssetStore::close
    );
    if (!file || AssetStore::archived(file.get()))
        return {};
    const auto size = AssetStore::length(file.get());
    if (!size || size > max_file)
        return {};
    std::vector<uint8_t> bytes(size);
    if (AssetStore::read(file.get(), bytes) != static_cast<int32_t>(size))
        return {};
    std::string_view data(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    const auto start = data.find(marker);
    if (start == data.npos)
        return {};
    std::vector<std::string> lines;
    auto at = start + marker.size();
    while (lines.size() < count) {
        at = (at + alignment - 1) / alignment * alignment;
        const auto end = data.find('\0', at);
        if (end == data.npos || end == at || end - at > longest)
            return {};
        const auto line = data.substr(at, end - at);
        if (!std::ranges::all_of(line, [](char c) { return c >= ' ' && c <= '~'; }))
            return {};
        lines.emplace_back(line);
        at = end + 1;
    }
    return lines;
}

/// Where the Recordings button's picture stands on the connection screen.
constexpr int recordings_left = 515, recordings_top = 33;

/// Lays the connection screen's Recordings button over the menu.
///
/// @param[in,out] frame the menu
/// @param over the pointer is over it
/// @param down it is held
void draw_recordings_button(present::surface::Frame& frame, bool over, bool down) {
    using State = oa::ui::kit::OaButtonState;
    const auto button = oa::ui::library::draw_recordings_button(
        down   ? State::pressed
        : over ? State::hovered
               : State::idle
    );
    const int columns = std::min(button.width, frame.width() - recordings_left);
    const int rows = std::min(button.height, frame.height() - recordings_top);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x) {
            const auto* pixel = &button.rgba[static_cast<std::size_t>(y * button.width + x) * 4];
            if (pixel[3] != 0)
                frame.pixels()[(recordings_top + y) * frame.stride() + recordings_left + x] =
                    present::palette::pack_opaque(pixel[0], pixel[1], pixel[2]);
        }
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
    oa::netgame::http::Lookup lookup;
    std::string pending_host;

    /// Leaves the connection screen out of the War Room.
    std::span<Widget> visible_panels(bool war_room) {
        return std::span(layers).subspan(war_room ? 1 : 0);
    }

    bool on_info() const {
        return screen == information || screen == briefing || screen == settings_page;
    }

    void back() {
        if (parents.empty())
            return;
        stop_scrolling();
        if (screen == address)
            lookup.reset();
        const bool leaving_war_room = screen == online;
        if (leaving_war_room) {
            ticker = {};
            tips = {};
        }
        const bool searched = screen == search;
        const bool on_form = screen == host || screen == address || screen == password;
        const bool on_box =
            pointer_at && gui::panel::stands_at(active(), (*pointer_at)[0], (*pointer_at)[1]);
        if (on_info()) {
            battle_panels->close_info();
            layers.pop_back();
        } else if (leaving_war_room && parents.back().empty()) {
            // Only the optional background has an unnamed place in the stack.
            layers.pop_back();
            parents.pop_back();
        } else if (screen == pause_menu) {
            battle_panels.reset();
        }
        layers.pop_back();
        screen = parents.back();
        parents.pop_back();
        focus = held = absent;
        if (screen == battle)
            focus_on("Chat");
        if (leaving_war_room && screen == connection)
            focus_on("Name");
        if (screen == edit_profile)
            focus_on("EMail");
        else if (on_dialogue())
            focus_first();
        message.clear();
        keep_bright = false;
        if (screen == connection) {
            // The original game takes no moves while it searches, so the line says what it said
            // before. Under a form it follows a pointer that has left the form.
            const bool hint_closed = std::exchange(hint_press, std::nullopt) == pointer_at;
            const auto place = std::exchange(covered_at, std::nullopt);
            const bool beside = on_form && !on_box && !hint_closed;
            if (const auto& shown = beside ? pointer_at : place;
                shown && (searched || shown == pointer_at))
                show_help((*shown)[0], (*shown)[1]);
        }
    }

    /// Shows the help of the game list's button at a place, and notes the button.
    void show_help(int x, int y) {
        hovered_button.clear();
        std::string help;
        for (const auto& w : active().children) {
            if (w.kind != Kind::button || x < w.x || y < w.y || int64_t(x) - w.x >= w.width ||
                int64_t(y) - w.y >= w.height)
                continue;
            hovered_button = w.name.text;
            help = w.help.text.text;
        }
        help_line(translated(help));
    }

    /// Lets go of a slider held when its panel closes or changes.
    void stop_scrolling() {
        if (auto held_slider = std::exchange(scrolling, nullptr))
            held_slider->release();
    }

    data::languages::TranslationTable translations{};

    ~State() { data::languages::translation_table_free(&translations); }

    std::string message, value, recording_name;
    std::optional<Hint> hint{}; ///< what the connection screen says until the first press or key
    int32_t message_kind{};
    messages::GameListReply reply{};
    std::size_t saved_focus{absent};
    /// The notice leaves the panel beneath it at full brightness.
    bool keep_bright{};
    bool goes_on{}; ///< the dialogue goes on when the box showing closes

    void notice(
        const char* text,
        int32_t kind,
        messages::GameListReply response = messages::GameListReply::none
    ) {
        message = text;
        message_kind = kind;
        reply = response;
    }

    /// Notes a primary press on none of a dialogue's controls.
    /// @return true when it is the second press of a double click
    bool pressed_off_again(int x, int y) {
        const OffPress now{x, y, std::chrono::steady_clock::now()};
        const bool twice = last_off && now.when - last_off->when <= double_click &&
                           std::abs(x - last_off->x) <= double_click_reach &&
                           std::abs(y - last_off->y) <= double_click_reach;
        last_off = twice ? std::nullopt : std::optional(now);
        return twice;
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
    bool held_secondary{}; ///< `held` was pressed with the secondary button
    gui::panel::Caret caret{};
    int last_row{-1};
    std::chrono::steady_clock::time_point clicked{};

    /// A primary press on none of a dialogue's controls.
    struct OffPress {
        int x{}, y{};
        std::chrono::steady_clock::time_point when{};
    };

    std::optional<OffPress> last_off{}; ///< the last one, unless it ended a double click
    int32_t found{};
    /// The connection screen's button under the pointer, and the one pressed there.
    std::string hovered_button, held_button;
    std::optional<std::array<int, 2>> pointer_at{}; ///< where the pointer moved to last
    std::optional<std::array<int, 2>> hint_press{}; ///< where a press closed the hint
    /// Where the pointer stood when a box covered the game list. Its help is back with the list
    /// when the pointer has not moved, except after the press that closed the hint.
    std::optional<std::array<int, 2>> covered_at{};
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

    /// Puts the keys in a dialogue's first entry, or else its first list.
    void focus_first() {
        const auto& controls = active().children;
        auto first = std::ranges::find_if(controls, is_entry);
        if (first == controls.end())
            first = std::ranges::find(controls, Kind::list_box, &Widget::kind);
        focus =
            first == controls.end() ? absent : static_cast<std::size_t>(first - controls.begin());
    }

    /// Returns the dialogue's entry that takes the keys: the one in focus, or
    /// its first one while a list is; null when it has none.
    Widget* typed_entry() {
        if (!on_dialogue())
            return nullptr;
        auto& controls = active().children;
        if (focus < controls.size() && is_entry(controls[focus]))
            return &controls[focus];
        const auto first = std::ranges::find_if(controls, is_entry);
        return first == controls.end() ? nullptr : &*first;
    }

    /// Returns the bytes before the caret, which stands at the end of a text not typed here.
    std::size_t caret_at(const std::string& text) const {
        return caret.text == text ? static_cast<std::size_t>(caret.at) : text.size();
    }

    /// Makes room for all of a message box's words.
    ///
    /// The box grows both ways into the paper around it. Words that need still
    /// more room get the smaller of the menus' fonts.
    ///
    /// @param[in,out] root the panel with a control named Message
    void fit_message(Widget& root) const {
        // The paper's edge in the message boxes' own picture.
        constexpr int32_t paper_top = 26;
        auto* box = find(root, "Message");
        if (!box || !session.text_height || box->state < 0 ||
            static_cast<std::size_t>(box->state) >= box->texts.size())
            return;
        const auto& words = box->texts[static_cast<std::size_t>(box->state)].text.text;
        const auto needed = [&] {
            return session.text_height(box->font.name.text.c_str(), words, box->width);
        };
        if (needed() <= box->height)
            return;
        if (const int32_t more = box->y - root.y - paper_top; more > 0) {
            box->y -= more;
            box->height += more * 2;
        }
        if (needed() > box->height)
            box->font.name.text = small_font;
    }

    /// Fits and paints what the War Room's own panels share.
    ///
    /// @return true when a panel changed
    bool dress_panels() {
        if (screen == page_message)
            fit_message(active());
        if (!session.picture_frames)
            return false;
        bool changed = false;
        const auto pictures = session.picture_frames(
            {std::string(gui::panel::AdBanner::file), std::string(gui::panel::AdBanner::sequence)}
        );
        using namespace std::chrono;
        const auto clock_ms = static_cast<uint32_t>(
            duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count()
        );
        for (auto& layer : layers)
            changed = banner.show(layer, pictures, clock_ms) || changed;
        return changed;
    }

    gui::TextTicker ticker{};
    gui::TickerState tips{};
    std::string tip_font{};
    static constexpr auto strip_name = "TipStrip"sv;
    static constexpr auto line_name = "WarRoomTip"sv;

    /// Sets up the ticker once per visit and adds its three layers to each console.
    void open_tips(Widget& panel) {
        constexpr auto art = "BYMessageMarquee.gaf";
        constexpr auto corners = "MarquiCorners";
        constexpr auto background = "MarquiBG";
        constexpr int32_t strip_height = 13;
        if (!session.chat_font || !session.picture_frames)
            return;
        if (!ticker.queue.sentinel) {
            const auto lines = installed_tips(store);
            if (lines.empty() || !session.picture_frames({art, corners}) ||
                !session.picture_frames({art, background}))
                return;
            for (auto* entry : {&ticker.queue, &ticker.tips, &tips.announcements}) {
                const auto id = static_cast<oa_ref32>(tips.nodes.size() + 1);
                entry->sentinel = id;
                tips.nodes.push_back({id, id});
            }
            // Draw paths in reverse order, but keep the finished list in file order.
            constexpr int32_t scroll = 1, random_path = 0;
            constexpr std::size_t login = 7, profile = 15, disco = 16, leap = 17;
            for (std::size_t i = lines.size(); i-- > 0;) {
                const auto style = i == login || i == profile ? scroll : random_path;
                uint32_t duration = 100;
                if (i == profile)
                    duration = 50;
                else if (i == disco)
                    duration = 0;
                else if (i == leap)
                    duration = 25;
                gui::prepend_ticker_tip(
                    ticker,
                    tips,
                    data::languages::pack_wording(lines[i].c_str()),
                    i == profile ? 1 : 2,
                    duration,
                    style
                );
            }
        }
        ticker.window.width = panel.width;
        ticker.window.height = strip_height;
        ticker.window.enabled = 1;
        Widget strip;
        strip.kind = Kind::static_widget;
        strip.name.text = strip_name;
        strip.width = panel.width;
        strip.height = strip_height;
        strip.frames.resize(1);
        strip.frames.front().gaf.text = art;
        strip.frames.front().sequence.text = background;
        panel.children.push_back(strip);
        Widget label;
        label.kind = Kind::static_widget;
        label.name.text = line_name;
        label.height = strip_height;
        panel.children.push_back(std::move(label));
        strip.name.text = "TipCorners";
        strip.frames.front().sequence.text = corners;
        panel.children.push_back(std::move(strip));
    }

    /// Advances the topmost console's tip even while a menu stands over it.
    bool pulse_tips() {
        if (!ticker.tips.count)
            return false;
        Widget* label = nullptr;
        for (auto& panel : std::ranges::reverse_view(layers))
            if ((label = find(panel, line_name)))
                break;
        if (!label)
            return false;
        gui::TickerHooks service{};
        service.context = this;
        service.shown = [](void*, const KingdomsWindow& w) { return w.enabled; };
        service.set_font = [](void* owner, KingdomsWindow& window, const char* font, uint32_t) {
            auto& s = self(owner);
            // The highest draw can pick the end of the list, which has no words.
            if (!s.ticker.current.text)
                return;
            s.tip_font = font;
            const auto face = s.session.chat_font(font);
            window.font_id = face.slot;
            if (face.slot < 0)
                return;
            const auto& words = s.tips.strings[s.ticker.current.text - 1].bytes;
            int32_t width{}, height{};
            text::fonts::gui_measure_font_text(
                face.handler, face.store, width, height, face.slot, words.c_str()
            );
            s.ticker.text_width = width;
            s.ticker.text_height = height;
        };
        gui::gui_layout_text_line(ticker, tips, service);
        constexpr int32_t top_left = 5, margin = 5;
        if (!ticker.current.kind || !ticker.current.text || ticker.window.font_id < 0) {
            if (label->texts.empty())
                return false;
            label->texts.clear();
            return true;
        }
        const auto& words = tips.strings[ticker.current.text - 1].bytes;
        if (label->x == ticker.x && label->y == ticker.y && !label->texts.empty() &&
            label->texts.front().text.text == words)
            return false;
        label->font.name.text = tip_font;
        label->x = ticker.x;
        label->y = ticker.y;
        label->width = ticker.text_width + margin;
        caption(*label, words, top_left);
        return true;
    }

    /// The turn of the pictures at the top of the consoles.
    gui::panel::AdBanner banner{};

    void label(std::string_view name, std::string_view text) {
        if (auto* w = find(layers.front(), name))
            caption(*w, text);
    }

    /// Writes the help line of the screen at the back. A long sentence wraps.
    void help_line(std::string_view text) {
        if (auto* w = find(layers.front(), "HelpText"))
            caption(*w, text, wrapped);
    }

    State(AssetStore& assets, Session settings) : store(assets), session(std::move(settings)) {
        // The session was copied. Point the host form at this copy's names.
        multiplayer::bind_host_command(session.launch, session.command);
        options.set_text("GameOptions", "PlayerName", session.saved_player);
        options.set_text("GameOptions", "GameName", session.saved_game);
        options.set_text("GameOptions", "GamePassword", session.saved_password);
        if (!data::languages::load_translation_table(
                &translations, store, ui::language::active_word()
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
        hooks.state_text = [](void* p, KingdomsStatic&, int32_t, const char* text, int32_t place) {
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
            caption(cell, text, place);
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
        hooks.caption = [](void* p, KingdomsStatic&, const char* text, int32_t place) {
            auto& s = self(p);
            auto* line = find(s.layers.front(), s.field);
            if (line && s.field == "MapName")
                caption(*line, screens_skirmish::map_title(text), place);
            else if (line)
                caption(*line, text, place);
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
        (void)text::fonts::break_text(face.handler, face.store, available, text, face.slot);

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
        // The game list parks its disabled thumb against the lower arrow.
        if (!hidden) {
            auto* thumb = find(root, "sbutton");
            const auto* arrow = find(root, "decbutton");
            if (thumb && arrow)
                thumb->y = arrow->y - thumb->height;
        }
    }

    /// A pointer or arrow keeps the current page until the selection leaves it.
    void select_game(int index) {
        rows.selection = index;
        const int first = rows.first_visible;
        place_games(std::clamp(first, index - game_page() + 1, index));
    }

    /// Let the list handle Home, End and page changes with its inclusive visible range.
    bool game_key(int code) {
        const gui::WindowMessage key{gui::ToolkitAccess::codes().key_down, toolkit_key(code)};
        if (!moves_list(key.key))
            return false;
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
        return std::ranges::find(session_screens, screen, &OnlineScreen::id) !=
               std::end(session_screens);
    }

    /// Returns a text in the player's language.
    std::string translated(const std::string& english) {
        return hooks.lookup(this, english.c_str());
    }

    /// Reads a panel, its nested controls beside its own.
    ///
    /// @param file the installed panel
    /// @param layout the panel's text when the dialogue gives it; empty for an installed one
    std::optional<Widget> load_panel(std::string_view file, std::string_view layout = {}) const {
        std::optional<AssetData> bytes;
        if (layout.empty()) {
            bytes = store.read_if_present("guis/" + std::string(file) + ".gui");
            if (!bytes)
                return std::nullopt;
            layout = {reinterpret_cast<const char*>(bytes->bytes.data()), bytes->bytes.size()};
        }
        auto doc = formats::gui::parse(layout);
        if (!doc.ok() || doc.value->roots.size() != 1)
            return std::nullopt;
        auto root = std::move(doc.value->roots.front());
        gui::panel::flatten(root);
        return root;
    }

    /// The window on one of the dialogues, and the place of its first control there.
    DialogueWindow window{};
    std::size_t window_place{absent};

    /// Puts the dialogue's window on its panel, in place of the one there.
    bool show_window(const DialogueWindow& wanted) {
        if (wanted.screen != screen || (wanted.file == window.file && window_place != absent))
            return false;
        auto& controls = active().children;
        if (window_place != absent)
            controls.resize(window_place);
        window = {};
        window_place = absent;
        held = absent;
        if (focus >= controls.size())
            focus = absent;
        filled.clear();
        auto root = load_panel(wanted.file);
        if (!root) {
            message = "Could not open " + std::string(wanted.file);
            help_line(message);
            return true;
        }
        window = wanted;
        window_place = controls.size();
        std::ranges::move(root->children, std::back_inserter(controls));
        return true;
    }

    /// The rows each list box has, by its name and the number they came with.
    std::map<std::string, uint32_t, std::less<>> filled;

    /// Refreshes the dialogue's screens under the one in front, each with a panel of its own.
    bool refresh_below(WarRoomDialogue& shown) {
        bool changed = false;
        for (std::size_t i = 0; i < parents.size() && i + 1 < layers.size(); ++i)
            if (std::ranges::find(session_screens, parents[i], &OnlineScreen::id) !=
                std::end(session_screens))
                changed = shown.refresh_under(parents[i], layers[i]) || changed;
        return changed;
    }

    /// Puts the dialogue's rows in the list boxes whose rows have changed.
    bool show_lists(const WarRoomDialogue& shown) {
        bool changed = false;
        for (const auto& entry : shown.lists()) {
            const auto seen = filled.find(entry.control);
            if (seen != filled.end() && seen->second == entry.revision)
                continue;
            for (auto& layer : std::ranges::reverse_view(layers)) {
                const auto* box = find(layer, entry.control);
                if (!box)
                    continue;
                fill_list(
                    layer,
                    static_cast<std::size_t>(box - layer.children.data()),
                    entry,
                    [this](const std::string& text) { return translated(text); },
                    session
                );
                filled.insert_or_assign(std::string(entry.control), entry.revision);
                changed = true;
                break;
            }
        }
        return changed;
    }

    /// Returns the rows' shape of a list the player can choose from.
    std::optional<DialogueRows> choices(const WarRoomDialogue& shown, const Widget& box) const {
        const auto lists = shown.lists();
        const auto entry = std::ranges::find(lists, box.name.text, &DialogueList::control);
        if (entry == lists.end() || entry->shape == DialogueRows::wrapped)
            return std::nullopt;
        return entry->shape;
    }

    /// Returns the online session's dialogue when the player can choose a row
    /// of this list, or open a menu on one with the secondary button.
    WarRoomDialogue* chooser(const Widget& box, bool secondary = false) const {
        auto* shown = on_dialogue() ? dialogue() : nullptr;
        if (!shown || choices(*shown, box))
            return shown;
        const auto lists = shown->lists();
        const auto entry = std::ranges::find(lists, box.name.text, &DialogueList::control);
        return secondary && entry != lists.end() && entry->menus ? shown : nullptr;
    }

    /// The list and the row pressed last, for a double click.
    std::pair<std::string, int32_t> pressed_row{{}, -1};

    /// Presses the row under the pointer.
    void press_row(WarRoomDialogue& shown, std::size_t place, int x, int y, bool secondary) {
        gui::panel::RowList box_rows(active(), place);
        DialogueRowPress pressed{box_rows.row_at(x, y), x, y, secondary};
        const std::string name = box_rows.box.name.text;
        const auto now = std::chrono::steady_clock::now();
        if (!secondary) {
            pressed.twice =
                pressed_row == std::pair{name, pressed.row} && now - clicked <= double_click;
            pressed_row = {name, pressed.twice ? -1 : pressed.row};
            clicked = now;
        }
        const auto lists = shown.lists();
        const auto entry = std::ranges::find(lists, name, &DialogueList::control);
        if (entry != lists.end())
            pressed.row = dialogue_row_at(
                box_rows.box,
                *entry,
                pressed.row,
                [this](const std::string& text) { return translated(text); },
                session
            );
        if (pressed.row < 0)
            return;
        if (!secondary) {
            box_rows.click(pressed.row);
            // The row of a person or a number has no shade but its own.
            const auto shape = choices(shown, box_rows.box);
            if (shape == DialogueRows::people || shape == DialogueRows::counted)
                box_rows.list.selection = -1;
            box_rows.display();
            focus = place;
        }
        shown.press_row(active(), name, pressed);
    }

    /// Moves the choice with a key.
    void choose_row(WarRoomDialogue& shown, std::size_t place, int32_t key) {
        gui::panel::RowList box_rows(active(), place);
        const std::string name = box_rows.box.name.text;
        const auto lists = shown.lists();
        const auto entry = std::ranges::find(lists, name, &DialogueList::control);
        // A person's row has no shade but its own, so the box keeps no choice of its own.
        const bool people = entry != lists.end() && entry->shape == DialogueRows::people;
        if (people)
            box_rows.list.selection = entry->selected;
        const int32_t before = box_rows.list.selection;
        box_rows.key(key);
        const int32_t chosen = box_rows.list.selection;
        if (people)
            box_rows.list.selection = -1;
        box_rows.display();
        if (chosen != before && box_rows.list.item_count > 0)
            shown.choose(active(), name, chosen);
    }

    /// The slider and its buttons as installed, of each dialogue whose page
    /// fits, while they are out of sight.
    std::map<std::string, std::vector<Widget>, std::less<>> slider_parts;

    /// Shows the page's slider at the page's place, or hides it when all of
    /// the page is in view.
    void place_page_slider(const DialogueScroll& page) {
        if (page.slider.empty())
            return;
        auto* track = find(active(), page.slider);
        if (!track)
            return;
        auto parts = std::span(active().children).subspan(track - active().children.data());
        if (parts.size() < ScrollBar::parts)
            return;
        parts = parts.first(ScrollBar::parts);
        const auto hidden = slider_parts.find(screen);
        if (page.last > 0) {
            if (hidden != slider_parts.end()) {
                std::ranges::move(hidden->second, parts.begin());
                slider_parts.erase(hidden);
            }
            place_slider(active(), page.last, page.position, page.slider);
            return;
        }
        if (hidden != slider_parts.end())
            return;
        slider_parts.emplace(screen, std::vector<Widget>(parts.begin(), parts.end()));
        for (auto& part : parts) {
            part.frames.clear();
            part.width = 0;
        }
    }

    std::unique_ptr<ScrollBar> scrolling;

    /// Routes the slider's value to the list or rule that owns it.
    void scroll(ScrollBar& b) {
        auto& track = b.widgets.front();
        if (track.value != b.slider.value && !b.moves_rows()) {
            if (track.name.text == "MaxUnits") {
                change_units(b.slider.value);
                if (track.value != b.slider.value)
                    ops::slider_set_index(&b.slider, track.value, b.access());
            } else if (on_dialogue()) {
                auto* shown = dialogue();
                if (shown && track.name.text != shown->scroll().slider) {
                    // A slider of the dialogue's own holds its value in the panel.
                    b.display();
                    shown->slid(active(), track.name.text, track.value);
                } else if (shown) {
                    // Read the slider in the same direction as place_slider draws it.
                    const bool reversed = ops::slider_reversed(&b.slider.window, b.access());
                    shown->scroll_to(reversed ? b.slider.maximum - b.slider.value : b.slider.value);
                }
            } else if (screen == battle)
                place_chat(b.slider.maximum - b.slider.value);
            else
                place_games(b.slider.maximum - b.slider.value);
        }
        b.display();
    }

    /// Plays the sound a control names for one of its moments.
    void sound(const Widget& w, std::size_t moment) const {
        if (session.sound && moment < w.sounds.size() && !w.sounds[moment].name.text.empty())
            session.sound(session.context, w.sounds[moment].name.text);
    }

    /// Plays what a control sounds like when it is pressed. A disabled one has
    /// its own sound, and a check box that takes the press has none.
    void press_sound(const Widget& w) const {
        if (!clicks(w) && w.kind != Kind::check_box)
            return;
        if (w.state == ops::face::disabled)
            sound(w, ops::face::disabled_sound);
        else if (clicks(w) && w.state != ops::face::pressed)
            sound(w, ops::face::press_sound);
    }

    /// Begins capture on a slider or one of its own buttons.
    bool press_slider(std::size_t hit, int x, int y) {
        if ((screen != connection && screen != battle && !on_dialogue()) || hit == absent)
            return false;
        const auto items = gui::panel::slider_at(active(), hit);
        if (items.empty())
            return false;
        const auto first = static_cast<std::size_t>(items.data() - active().children.data());
        const auto& track = items.front();
        const bool rows_held =
            on_dialogue() && first > 0 && active().children[first - 1].kind == Kind::list_box;
        if (!rows_held && track.name.text == "slider" &&
            !(screen == battle ? chat_list.item_count : rows.item_count))
            return true;
        if (track.state == ops::face::disabled || track.maximum <= 0)
            return true;
        if (track.name.text == "MaxUnits")
            focus = first;
        if (rows_held)
            scrolling = std::make_unique<gui::panel::RowList>(active(), first - 1);
        else
            scrolling = std::make_unique<ScrollBar>(items);
        scrolling->sound_context = session.context;
        scrolling->sound = session.sound;
        const bool wrap_arrows = !rows_held && screen == "byhcrestdialogue";
        scrolling->press(hit - first, x, y, wrap_arrows);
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
            if (session.open_recordings)
                session.open_recordings(session.context);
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
        keep_texts();
    }

    /// Reads a text the forms have saved.
    std::string saved_text(std::string_view key) const {
        for (const auto& spec : platform::text_rules)
            if (spec.name == key)
                return platform::text_value(options, spec, "");
        return {};
    }

    /// Gives the owner the names and the password as the forms last saved them.
    void keep_texts() const {
        if (session.save_texts)
            session.save_texts(
                session.context,
                saved_text("PlayerName"),
                saved_text("GameName"),
                saved_text("GamePassword")
            );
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
        h.unit_ceiling = session.unit_ceiling;
        h.unit_floor = session.unit_floor;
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

    /// Updates the room's selected limit. The first slider position is the lowest limit.
    void change_units(int position) {
        if (!may_change_rules())
            return;
        session.rules().unit_modulus = frontend::room_units(
            session.unit_floor + position, session.unit_ceiling, session.unit_floor
        );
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
            const int32_t limit = selected ? frontend::room_unit_ceiling(session.unit_ceiling)
                                           : std::max(normal_limit, session.unit_floor);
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
        session.launch = {};
        multiplayer::keep_saved_host_texts(
            session.command,
            saved_text("PlayerName"),
            saved_text("GameName"),
            saved_text("GamePassword")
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
            if (!text.empty() && !formats::url::is_ipv4_literal(text)) {
                if (text.find_first_not_of("0123456789.") == std::string::npos)
                    notice(hooks.lookup(this, "TCPIP_ADDRESS_MALFORMED"), 1);
                else if (!lookup || pending_host != text) {
                    pending_host = text;
                    lookup = oa::netgame::http::start_lookup(text, session.resolve_host);
                }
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
        auto& form_window = form.dialog.help.window;
        form_window.children_begin = Form::allocate(&f, sizeof(oa_ref32));
        form_window.children_end = form_window.children_begin + sizeof(oa_ref32);
        std::memcpy(Form::at(&f, form_window.children_begin), &form.edit, sizeof(oa_ref32));
        if (name == "Ok")
            found = 0;
        lobby::net_store_tcpip_address(form, click, room);
        if (form_window.close) {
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
    keep_texts();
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
    s.stop_scrolling();
    s.lookup.reset();
    s.hint.reset();
    Widget root;
    const auto online_screen = std::ranges::find(session_screens, id, &OnlineScreen::id);
    const bool dialogue = online_screen != std::end(session_screens);
    const auto file = dialogue ? online_screen->file : id;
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
    } else {
        const auto it = std::ranges::find(installed, id);
        if (!dialogue && it == std::end(installed))
            return false;
        const auto* shown = dialogue ? s.dialogue() : nullptr;
        auto panel = s.load_panel(file, shown != nullptr ? shown->layout() : std::string_view{});
        if (!panel)
            return false;
        id = dialogue ? online_screen->id : *it;
        root = std::move(*panel);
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
            // This shade stands for the file's own. A War Room dialogue that sets its list's
            // shade does so afterwards.
            if (w.kind == Kind::list_box && w.selected_colour.kind == 3)
                w.selected_colour = {3, {190, 175, 90, 100}};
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
                button->sounds.assign(ops::face::button_count, {});
                button->sounds[ops::face::press_sound].name = {14, "menubutton.wav"};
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
    if (id == host || id == search || id == password || id == address || id == online) {
        while (!s.parents.empty())
            s.back();
        if (s.screen != connection && !open(connection))
            return false;
        s.help_line("");
        s.covered_at = s.pointer_at == s.hint_press ? std::nullopt : s.pointer_at;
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
        s.fit_message(root);
        s.saved_focus = s.focus;
    }
    if (id == address || id == online || file == password || modal ||
        (dialogue && !online_screen->placed)) {
        KingdomsWindow window{};
        window.width = root.width;
        window.height = root.height;
        frontend::profiles::WindowHooks hooks{};
        hooks.context = &root;
        hooks.move = [](void* p, KingdomsWindow&, int32_t x, int32_t y) {
            auto& dialog = *static_cast<Widget*>(p);
            gui::panel::offset(dialog, x - dialog.x, y - dialog.y);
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
        // The pointer is over the box now, so no control under it has a help line.
        if (s.on_dialogue())
            if (auto* line = find(s.active(), "HelpText"))
                caption(*line, "");
        if (!s.layers.empty())
            s.parents.push_back(s.screen);
    }
    if (id == battle) {
        if (!s.session.map_script_available && s.session.briefing_text.empty())
            s.session.rules().disable_map_script = 1;
        auto& rules = s.session.rules();
        const int32_t limit = rules.unit_modulus;
        rules.unit_modulus = frontend::room_units(
            limit < 1 ? s.session.unit_start : limit, s.session.unit_ceiling, s.session.unit_floor
        );
        s.show_rules(root);
        static_cast<void>(s.show_seats(root));
        if (auto* hidden = find(root, s.hosting ? "ViewMap" : "Map")) {
            hidden->frames.clear();
            hidden->width = 0;
        }
        if (!s.hosting && !s.session.map_name.empty() &&
            !screens_skirmish::network_map_present(s.store, s.session.map_name))
            if (auto* view = find(root, "ViewMap"))
                view->state = ops::face::disabled;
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
    if (id == online) {
        // A damaged console is reported when it opens after login.
        if (auto backdrop = s.load_panel("bywarconsole")) {
            // It stands there with the words its file holds; only a pack replaces them.
            gui::panel::word_captions(*backdrop, data::languages::pack_wording);
            s.parents.emplace_back();
            s.layers.push_back(std::move(*backdrop));
        }
    }
    s.layers.push_back(std::move(root));
    if (id == information)
        s.layers.push_back(s.battle_panels->page());
    s.screen = id;
    s.keep_bright = false;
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
        s.focus_on("GameName");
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
    return state_->visible_panels(in_war_room());
}

std::span<Widget> Screens::panels_for_drawing() {
    return state_->visible_panels(in_war_room());
}

void Screens::show_hint(Hint hint) {
    hint.text = state_->translated(hint.text);
    state_->hint = std::move(hint);
}

const Hint* Screens::hint() const {
    return state_->hint ? &*state_->hint : nullptr;
}

bool Screens::show_notice(const DialogueNotice& notice) {
    auto& s = *state_;
    s.notice(s.translated(notice.text).c_str(), 0);
    s.goes_on = notice.goes_on;
    if (open(notice.asks ? consent : notice_page)) {
        s.keep_bright = notice.keep_bright;
        return true;
    }
    s.help_line(s.message);
    return false;
}

std::string_view Screens::notice() const {
    return state_->message;
}

const std::string& Screens::value() const {
    return state_->value;
}

const HostedGame& Screens::hosted() const {
    return state_->hosted;
}

void Screens::refuse(std::string reason) {
    auto& s = *state_;
    s.message = std::move(reason);
    if (!s.layers.empty())
        s.help_line(s.message);
}

bool Screens::in_war_room() const {
    return state_->screen == online ||
           std::ranges::find(state_->parents, online) != state_->parents.end();
}

std::string Screens::shown_text(const Widget& entry) const {
    const auto* shown = state_->on_dialogue() ? state_->dialogue() : nullptr;
    const auto& text = entry.edit_text.text;
    return shown && shown->masked(entry.name.text) ? std::string(text.size(), '*') : text;
}

std::optional<std::size_t> Screens::caret_in(const Widget& entry) const {
    auto& s = *state_;
    const auto shown = controls();
    // A dialogue's entry takes the letters while a list of it has the focus.
    const bool typed = s.on_dialogue() ? s.typed_entry() == &entry
                                       : s.focus < shown.size() && &shown[s.focus] == &entry;
    if (!is_entry(entry) || !typed)
        return std::nullopt;
    return s.caret_at(entry.edit_text.text);
}

bool Screens::follow_dialogue() {
    auto& s = *state_;
    auto* shown = s.dialogue();
    // A slider held keeps its panel until it is let go.
    if (!shown || !in_war_room() || s.scrolling)
        return false;
    // Under a sentence box the dialogue's screens go on showing what happens.
    if (s.on_message()) {
        const bool below = s.refresh_below(*shown);
        return s.show_lists(*shown) || below;
    }
    if (shown->leaves()) {
        while (in_war_room())
            s.back();
        return true;
    }
    bool changed = false;
    const auto wanted = shown->screen();
    // A dialogue that opened another stays under it until that one closes.
    while (s.on_dialogue() && s.screen != wanted &&
           (wanted.empty() || !shown->holds(s.screen) ||
            std::ranges::find(s.parents, wanted) != s.parents.end())) {
        // A screen under this one can have a list of the same name.
        std::erase_if(s.filled, [&](const auto& list) {
            return find(s.active(), list.first) != nullptr;
        });
        s.back();
        changed = true;
    }
    if (!wanted.empty() && s.screen != wanted) {
        // The panel is loaded again. Those under it keep what they hid.
        if (const auto hidden = s.slider_parts.find(wanted); hidden != s.slider_parts.end())
            s.slider_parts.erase(hidden);
        if (!open(wanted)) {
            s.notice(("Could not open " + std::string(wanted)).c_str(), 0);
            shown->dismiss();
            s.help_line(s.message);
            return true;
        }
        if (s.window.screen == wanted) {
            s.window = {};
            s.window_place = absent;
        }
        s.filled.clear();
        shown->opened(s.active(), s.store);
        if (wanted == "bywarconsole" || wanted == "bymetawarconsole" || wanted == "bymetaconsole")
            s.open_tips(s.active());
        s.place_page_slider(shown->scroll());
        if (s.focus == absent)
            s.focus_first();
        changed = true;
    }
    if (s.on_dialogue() && shown->refresh(s.active(), s.store)) {
        s.place_page_slider(shown->scroll());
        changed = true;
    }
    changed = s.refresh_below(*shown) || changed;
    if (s.on_dialogue() && s.show_window(shown->window()))
        changed = true;
    if (s.show_lists(*shown))
        changed = true;
    if (s.dress_panels())
        changed = true;
    if (const auto notice = shown->take_notice(); !notice.text.empty()) {
        show_notice(notice);
        changed = true;
    }
    return changed;
}

bool Screens::update() {
    auto& s = *state_;
    if (s.screen == address && s.lookup) {
        auto& text = s.input("TCPIPAddress");
        constexpr uint32_t wait_ms = 3000;
        if (text != s.pending_host)
            s.lookup.reset();
        else if (auto answer = oa::netgame::http::poll_lookup(s.lookup, wait_ms)) {
            s.lookup.reset();
            if (answer->failure != oa::netgame::http::Failure::none) {
                s.message = s.hooks.lookup(&s, "TCPIP_ADDRESS_MALFORMED");
                return open(notice_page);
            }
            // Only a resolved address fits the session's 16-byte field.
            const auto& ip = answer->ip;
            text = std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." +
                   std::to_string(ip[2]) + "." + std::to_string(ip[3]);
            s.form_click("Ok", false);
            return open(search);
        }
    }
    if (s.scrolling) {
        s.scrolling->pulse();
        s.scroll(*s.scrolling);
        return true;
    }
    const bool changed = follow_dialogue();
    if (s.pulse_tips() || changed)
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
    const bool refresh = s.screen == search;
    if (refresh)
        s.back();
    if (s.screen != connection)
        return;
    if (games.size() > s.games.size())
        frontend::not_implemented("game descriptions full");
    // A later reply must not move the highlight or pull a scrolled list to the top.
    const int first = s.rows.first_visible;
    const int selected = s.rows.selection;
    const bool keep =
        !refresh && selected >= 0 && selected < s.rows.item_count &&
        static_cast<std::size_t>(selected) < games.size() &&
        std::memcmp(
            &games[selected].instance, &s.games[selected].instance, sizeof(KingdomsNetGuid)
        ) == 0;
    std::copy(games.begin(), games.end(), s.games.begin());
    for (auto& g : std::span(s.games).first(games.size())) {
        g.game[sizeof(g.game) - 1] = g.host[sizeof(g.host) - 1] = g.map[sizeof(g.map) - 1] = '\0';
        g.description.stored_text[sizeof(g.description.stored_text) - 1] = '\0';
    }
    if (!keep)
        s.last_row = -1;
    s.found = static_cast<int32_t>(games.size());
    messages::ui_fill_game_summary(s.list);
    if (keep && selected < s.rows.item_count) {
        s.rows.selection = selected;
        s.place_games(first);
        messages::ui_describe_game_rules(s.list);
    }
}

Action Screens::press(std::size_t index) {
    if (index < controls().size())
        state_->press_sound(controls()[index]);
    return activate(index);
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
        ((name == "Control" || name == "BootPlayer" || name == "ViewMap") &&
         w.state == ops::face::disabled) ||
        (s.on_dialogue() && w.state == 0 &&
         (w.kind == Kind::button || w.kind == Kind::radio_button)))
        return Action::none;
    s.message.clear();
    if (clicks(w))
        s.sound(w, ops::face::activate_sound);
    if (modal) {
        const bool yes = name == "Yes";
        const bool agreed =
            std::exchange(s.goes_on, false) || (s.screen == consent && name == "Ok");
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
    } else if (w.kind == Kind::single_edit || w.kind == Kind::edit_box) {
        s.focus = index;
        s.caret = {};
    } else if (
        w.kind == Kind::button || w.kind == Kind::check_box || w.kind == Kind::radio_button ||
        w.kind == Kind::list_box || w.kind == Kind::stage_button
    ) {
        if (w.kind == Kind::check_box && w.state != 0)
            w.state = w.state == checked ? unchecked : checked;
        if (s.on_dialogue()) {
            if (w.kind == Kind::list_box)
                return Action::none;
            if (w.kind == Kind::radio_button)
                gui::panel::choose_radio(s.active(), index);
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
            s.help_line(s.message);
    } else if (!s.message.empty())
        s.help_line(s.message);
    return s.action;
}

void Screens::hover(int x, int y) {
    auto& s = *state_;
    s.pointer_at = {x, y};
    if (s.scrolling) {
        s.scrolling->move(x, y);
        s.scroll(*s.scrolling);
        return;
    }
    if (s.on_dialogue()) {
        std::string_view help;
        std::string_view name;
        for (const auto& w : controls()) {
            const bool pressed =
                w.kind == Kind::button || w.kind == Kind::radio_button || w.kind == Kind::check_box;
            if ((pressed || is_entry(w)) && x >= w.x && y >= w.y && int64_t(x) - w.x < w.width &&
                int64_t(y) - w.y < w.height) {
                help = w.help.text.text;
                name = pressed ? std::string_view(w.name.text) : std::string_view{};
            }
        }
        if (auto* line = find(s.active(), "HelpText"))
            caption(*line, s.translated(std::string(help)), wrapped);
        if (auto* shown = s.dialogue()) {
            shown->pointed(s.active(), std::string(name));
            shown->moved(s.active(), x, y);
        }
        return;
    }
    // The forms over the game list have a help line of their own, empty beside the form.
    if (current() == host || current() == address || current() == password) {
        const auto help = gui::panel::help_at(controls(), x, y);
        if (auto* line = find(s.active(), "HelpText"))
            caption(*line, s.translated(std::string(help)), wrapped);
        return;
    }
    if (current() != connection)
        return;
    s.show_help(x, y);
}

Action Screens::pointer(int x, int y, bool down, bool secondary) {
    auto& s = *state_;
    if (secondary && !s.on_dialogue())
        return Action::none;
    if (!down && !secondary && s.scrolling) {
        s.scrolling->release();
        s.scrolling.reset();
        return Action::none;
    }
    if (down && std::exchange(s.hint, std::nullopt))
        s.hint_press = {x, y};
    hover(x, y);
    s.held_button = down ? s.hovered_button : "";
    std::size_t hit = absent;
    for (std::size_t i = 0; i < controls().size(); ++i) {
        const auto& w = controls()[i];
        if (w.kind == Kind::static_widget || w.kind == Kind::group_box || w.kind == Kind::window)
            continue;
        if (x >= w.x && y >= w.y && int64_t(x) - w.x < w.width && int64_t(y) - w.y < w.height)
            hit = i;
    }
    auto* shown = s.on_dialogue() ? s.dialogue() : nullptr;
    if (down) {
        if (shown && !secondary) {
            const auto* strip = find(s.active(), State::strip_name);
            if (strip && gui::panel::stands_at(*strip, x, y)) {
                gui::click_text_ticker(s.ticker, s.tips, 0);
                s.held = absent;
                return Action::none;
            }
        }
        // A plain window is no button either; a page drawn over one has its links there.
        if (shown && (hit == absent || controls()[hit].kind == Kind::panel)) {
            if (secondary)
                s.last_off.reset();
            if (!secondary && s.pressed_off_again(x, y))
                shown->pressed_twice(s.active(), x, y);
            else
                shown->pressed_away(s.active(), x, y, secondary);
            static_cast<void>(follow_dialogue());
            s.held = absent;
            return Action::none;
        }
        if (!secondary && s.press_slider(hit, x, y)) {
            s.held = absent;
            return Action::none;
        }
        s.last_off.reset();
        s.held = hit;
        s.held_secondary = secondary;
        if (hit != absent && !secondary)
            s.press_sound(controls()[hit]);
        return Action::none;
    }
    if (std::exchange(s.held, absent) != hit || hit == absent || s.held_secondary != secondary)
        return Action::none;
    const auto& w = controls()[hit];
    if (auto* choosing = s.chooser(w, secondary)) {
        s.press_row(*choosing, hit, x, y, secondary);
        static_cast<void>(follow_dialogue());
        return Action::none;
    }
    if (secondary)
        return Action::none;
    if (w.name.text == "GameList") {
        const auto* row = find(s.active(), "GameInfoTemplate");
        if (row && row->height > 0) {
            const int item = s.rows.first_visible + (y - w.y) / row->height;
            if (item > s.rows.last_visible || item >= s.rows.item_count)
                return Action::none;
            const auto now = std::chrono::steady_clock::now();
            const bool twice = s.last_row == item && now - s.clicked <= double_click;
            s.last_row = item;
            s.clicked = now;
            s.select_game(item);
            return activate(hit, twice);
        }
    }
    return activate(hit);
}

Action Screens::key(int32_t code) {
    constexpr int enter = 13, escape = 27, tab = 9, up = 0x40000052, down = 0x40000051;
    auto& s = *state_;
    if (std::exchange(s.hint, std::nullopt) && code == escape)
        return Action::none;
    if (s.on_message())
        return press(s.message_key(code));
    if (auto* shown = s.on_dialogue() ? s.dialogue() : nullptr) {
        const int32_t taken = code >= ' ' && code < 127 ? code : toolkit_key(code);
        if (taken != 0 && shown->key(s.active(), taken)) {
            static_cast<void>(follow_dialogue());
            return Action::none;
        }
    }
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
    if (current() == connection && s.rows.item_count && s.game_key(code))
        return Action::none;
    if (code == tab) {
        const auto size = controls().size();
        auto focus = s.focus;
        for (std::size_t n = 0; n < size; ++n) {
            focus = (focus + 1) % size;
            if (is_entry(controls()[focus])) {
                s.focus = focus;
                s.caret = {};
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
    if (s.focus < controls().size() && moves_list(toolkit_key(code)))
        if (auto* shown = s.chooser(controls()[s.focus])) {
            s.choose_row(*shown, s.focus, toolkit_key(code));
            static_cast<void>(follow_dialogue());
            return Action::none;
        }
    const bool letter = (code >= ' ' && code < 127) || gui::is_letter_key(code);
    if (letter || gui::edits_line(toolkit_key(code)))
        if (const auto* entry = s.typed_entry())
            s.focus = static_cast<std::size_t>(entry - controls().data());
    if (s.focus < controls().size() && is_entry(controls()[s.focus])) {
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
                const auto verb = command.substr(0, command.find(' '));
                constexpr std::string_view whisper = "whisper";
                if (oa::base::text::iequals(verb.substr(0, whisper.size()), whisper)) {
                    refuse(whisper_disabled);
                    return Action::none;
                }
                if (oa::base::text::iequals(verb, "page") || oa::base::text::iequals(verb, "p")) {
                    if (owner.page)
                        owner.page(owner.context, command);
                    else
                        refuse("Paging is unavailable.");
                    return Action::none;
                }
            }
            const auto typed = oa::netgame::parse_recorder_command(line.c_str());
            if (typed.command == oa::netgame::RecorderCommand::record) {
                s.recording_name = typed.argument;
                s.value = s.recording_name;
                if (owner.record)
                    owner.record(owner.context, s.recording_name);
                s.help_line(multiplayer::recording_notice(s.recording_name));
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
        constexpr std::size_t long_limit = 253;
        const bool players = w.name.text == "Name" || w.name.text == "PlayerName";
        auto limit = current() == address || current() == battle ? long_limit
                     : players                                   ? multiplayer::host_player_limit
                                                                 : multiplayer::host_text_limit;
        if (s.on_dialogue())
            if (const auto* shown = s.dialogue())
                limit = shown->text_limit(w.name.text);
        if (letter || gui::edits_line(toolkit_key(code))) {
            // A room on the local network keeps its names in fields of so many bytes.
            const auto key = letter ? code : toolkit_key(code);
            if (s.on_dialogue())
                type_character(w, key, limit, s.caret);
            else
                gui::panel::type(w, key, limit, s.caret);
            caption(w, shown_text(w));
            static_cast<void>(follow_dialogue());
        }
    }
    if (code != escape && code != enter)
        return Action::none;
    if (auto* shown = code == enter && s.on_dialogue() ? s.dialogue() : nullptr;
        shown && shown->entered(s.active())) {
        static_cast<void>(follow_dialogue());
        return Action::none;
    }
    std::string_view name = code == enter ? "Ok" : "Cancel";
    if (s.on_dialogue()) {
        // A whole screen of the War Room stays for Escape. Its way out signs the player out, and
        // only a press on it does that.
        if (code == escape && find(s.active(), "Back"))
            return Action::none;
        // The panel names its buttons for the two keys; some name one they do not have.
        const std::string_view own = code == enter ? s.active().enter_key : s.active().escape_key;
        constexpr std::string_view accept[] = {"Okay", "Ok"};
        constexpr std::string_view leave[] = {"Cancel", "Okay"};
        if (!own.empty() && find(s.active(), own))
            name = own;
        else
            for (const auto button : code == enter ? std::span<const std::string_view>(accept)
                                                   : std::span<const std::string_view>(leave))
                if (find(s.active(), button)) {
                    name = button;
                    break;
                }
    }
    if (current() == connection)
        name = code == enter ? "Join" : "MainMenu";
    if (current() == battle) {
        if (code == enter)
            return Action::none;
        name = "Previous";
    }
    for (std::size_t i = 0; i < controls().size(); ++i)
        if (controls()[i].name.text == name)
            return press(i);
    if (auto* shown = code == escape && s.on_dialogue() ? s.dialogue() : nullptr) {
        shown->dismiss();
        static_cast<void>(follow_dialogue());
    }
    return Action::none;
}

bool Screens::wheel(int x, int y, int rows) {
    auto& s = *state_;
    if (s.scrolling || rows == 0)
        return false;
    if (current() == connection) {
        const auto* box = find(s.active(), "GameList");
        const auto first = box ? gui::panel::wheel_row(*box, x, y, rows) : std::nullopt;
        if (!first)
            return false;
        s.place_games(*first);
        return true;
    }
    return s.on_dialogue() && gui::panel::wheel(s.active(), x, y, rows);
}

bool Screens::takes_text() const {
    return !state_->layers.empty() && state_->typed_entry() != nullptr;
}

void Screens::type(std::string_view text) {
    auto& s = *state_;
    auto* entry = s.typed_entry();
    const auto* shown = s.dialogue();
    if (!entry || !shown)
        return;
    s.focus = static_cast<std::size_t>(entry - controls().data());
    const std::size_t limit = shown->text_limit(entry->name.text);
    for (const auto key : gui::letter_keys(text))
        type_character(*entry, key, limit, s.caret);
    caption(*entry, shown_text(*entry));
    static_cast<void>(follow_dialogue());
}

void Screens::draw_pictures(const Widget& panel, present::surface::Frame& frame, bool under) const {
    const auto* shown = in_war_room() ? state_->dialogue() : nullptr;
    if (!shown)
        return;
    for (const auto& picture : shown->pictures()) {
        if (picture.under != under)
            continue;
        int32_t left = panel.x, top = panel.y;
        if (!picture.control.empty()) {
            const auto place = std::ranges::find_if(panel.children, [&](const Widget& w) {
                return w.name.text == picture.control;
            });
            if (place == panel.children.end())
                continue;
            left = place->x;
            top = place->y;
        }
        left += picture.x;
        top += picture.y;
        const auto columns = static_cast<std::size_t>(picture.width);
        const bool blended =
            picture.alpha.size() >= columns * static_cast<std::size_t>(picture.height);
        for (int32_t y = 0; y < picture.height; ++y) {
            for (int32_t x = 0; x < picture.width; ++x) {
                const int32_t column = left + x, row = top + y;
                if (column < 0 || row < 0 || column >= frame.width() || row >= frame.height())
                    continue;
                const std::size_t at =
                    static_cast<std::size_t>(y) * columns + static_cast<std::size_t>(x);
                const auto sample = picture.samples[at];
                const int32_t opacity = blended ? picture.alpha[at] : 255;
                // A sample of no opacity mixes to the frame's own colour.
                if (sample == dialogue_clear_sample)
                    continue;
                auto& pixel =
                    frame.pixels()
                        [static_cast<std::size_t>(row) * static_cast<std::size_t>(frame.stride()) +
                         static_cast<std::size_t>(column)];
                if (opacity >= 255) {
                    pixel = sample;
                    continue;
                }
                // Each five-bit channel mixes by the sample's opacity.
                const auto mix = [&](int shift) {
                    const int32_t top_channel = (sample >> shift) & 31;
                    const int32_t under_channel = (pixel >> shift) & 31;
                    return (top_channel * opacity + under_channel * (255 - opacity)) / 255;
                };
                pixel = static_cast<uint16_t>(
                    (sample & 0x8000) | (mix(10) << 10) | (mix(5) << 5) | mix(0)
                );
            }
        }
    }
}

void Screens::draw(present::surface::Frame& frame) const {
    if (in_war_room())
        return;
    if (state_->screen == connection ||
        std::ranges::find(state_->parents, connection) != state_->parents.end())
        draw_recordings_button(
            frame, state_->hovered_button == "Recordings", state_->held_button == "Recordings"
        );
}

const Widget* Screens::front_box() const {
    auto& s = *state_;
    if (s.layers.size() < 2 || s.screen == leaderboard)
        return nullptr;
    const auto& under = s.layers.front();
    const auto& box = s.active();
    // The right button's menus and a refused battle leave the console at full light.
    if (s.screen == "rc1line" || s.screen == "rc2line" || s.screen == "rc3line" ||
        s.screen == "rc4line" || (s.screen == notice_page && s.keep_bright))
        return nullptr;
    const bool covers = box.width >= under.width && box.height >= under.height;
    return covers ? nullptr : &box;
}

std::optional<Widget> Screens::backdrop(const Widget& panel) const {
    const auto& s = *state_;
    const auto* shown = in_war_room() ? s.dialogue() : nullptr;
    const auto picture = shown ? shown->backdrop() : DialogueIcon{};
    // The panel of the dialogue in front can have a message over it.
    const auto place = static_cast<std::size_t>(&panel - s.layers.data());
    if (picture.file.empty() ||
        shown->screen() != (place < s.parents.size() ? s.parents[place] : s.screen))
        return std::nullopt;
    Widget behind;
    auto& face = behind.frames.emplace_back();
    face.gaf.text = picture.file;
    face.sequence.text = picture.sequence;
    face.frame = picture.frame;
    return behind;
}

bool Screens::pointer_hidden() const {
    const auto* shown = in_war_room() ? state_->dialogue() : nullptr;
    return shown && !state_->on_message() && shown->pointer_hidden();
}

} // namespace oa::kingdoms::ui::screens_multiplayer
