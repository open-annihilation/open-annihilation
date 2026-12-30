// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room console over the shared chat console, which keeps the members,
// the silenced players, the whisper lock and the typed commands. This file
// keeps the areas and gatherings, and says what the installed screens show.
// The game's multiplayer screens draw them and route the player's input.
#include "oa/boneyards/kingdoms_ui_screens_by_war.hpp"

#include "chat_text.hpp"
#include "room_tree.hpp"

#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"
#include "oa/boneyards/release.hpp"
#include "oa/boneyards/screens/chat.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/boneyards/utf8.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_war {
namespace {

using formats::gui::Kind;
using formats::gui::Widget;
using kingdoms_ui_screens_by_meta::MetaConsole;
namespace shown = oa::kingdoms::ui::screens_multiplayer;
namespace panels = oa::kingdoms::ui::gui::panel;

constexpr std::string_view kConsoleScreen = "bywarconsole";
constexpr std::string_view kPeopleScreen = "bywarpeoplewindow";
constexpr std::string_view kGatheringScreen = "bywargatheringwindow";
constexpr std::string_view kFinderScreen = "bywarfinderwindow";
constexpr std::string_view kBattlesScreen = "bywarbattleswindow";
constexpr std::string_view kMetaConsoleScreen = "bymetawarconsole";
constexpr std::string_view kMetaPeopleScreen = "bymetawarpeoplewindow";
constexpr std::string_view kMetaGatheringScreen = "bymetawargatheringwindow";
constexpr std::string_view kMetaBattlesScreen = "bymetawarbattleswindow";
constexpr std::string_view kMetaFinderScreen = "bymetawarfinderwindow";
constexpr std::string_view kPageScreen = "bywarplayerpagedialogue";
constexpr std::string_view kMessageScreen = "bypagemessagedialogue";
/// The menus of one to four lines.
constexpr std::string_view kMenuScreens[] = {"rc1line", "rc2line", "rc3line", "rc4line"};
constexpr std::string_view kHostButton = "BattleAction";

constexpr std::string_view kChatList = "ChatResults";
constexpr std::string_view kPeopleList = "PeopleList";
constexpr std::string_view kRoomList = "ChatRoomList";
constexpr std::string_view kBattleList = "BattleList";
constexpr std::string_view kFoundList = "List"; ///< the locator window's
constexpr std::size_t kOwnLists = 3;            ///< the chat, the people and the gatherings
constexpr std::string_view kChatEntry = "ChatEntry";
constexpr std::string_view kReplyCaption = "ReplyCaption";

constexpr const char* kTextFont = "Times New Roman (100).gaf";
constexpr const char* kShadowFont = "B_Times New Roman (100).gaf";
constexpr const char* kAreaFont = "B_Times New Roman (100B).gaf";

constexpr const char* kWelcome = "<Welcome to the TA Kingdoms Boneyards OPEN BETA. Use the help in "
                                 "the lower right hand corner of the screen if you get stuck.>";
constexpr const char* kCrusadesWelcome = "<Welcome to the Darien Crusades.>";
constexpr const char* kNoRoomTitle = "War Room";
constexpr const char* kTitle = "War Room: {gathering}";
constexpr const char* kUnknownName = "UNK";
constexpr const char* kReplyName = "<Reply to Page>";

/// The bit of a chat area's id that is set for the Crusades' territories and
/// clear for the War Room's areas. Each room lists its own.
constexpr uint32_t kCrusadesAreas = 0x2000;
/// The area of the gatherings everybody can enter.
constexpr uint32_t kFirstArea = 1;

/// The highest id of a house. An id over it stands for no house to invite into.
constexpr uint32_t kLastHouse = 0xfffffff;

constexpr int32_t kLeft = 1;          ///< a caption at the left, centred between top and bottom
constexpr int32_t kChatWidth = 0x130; ///< where a chat line breaks

/// The marks under and over the row of a person or a gathering.
constexpr shown::DialogueColour kChosenRow{0x50, 100, 0x5a, 100};
constexpr shown::DialogueColour kLockedRow{0xbe, 0xaf, 0x5a, 100};
constexpr shown::DialogueColour kSilencedRow{0x32, 0x32, 0x32, 0x96};

/// States of a button, a tab and a check box in the screen files.
constexpr int32_t kDisabled = 0;
constexpr int32_t kPressed = 1;
constexpr int32_t kRaised = 2;
constexpr int32_t kClear = 3;
constexpr int32_t kTicked = 4;

/// Captions: broken into lines, centred both ways.
constexpr int32_t kWrapped = 0x10;

constexpr int32_t kMessageLimit = 255;

/// How many rank pictures the War Room and the Crusades have, and how many of
/// the Crusades' are of one side.
constexpr int32_t kRankPictures = 24;
constexpr int32_t kCrusadesRankPictures = 20;
constexpr int32_t kRanksPerSide = 10;
/// The side whose pictures come first in the Crusades.
constexpr int32_t kFirstSide = 1;
/// The War Room picture of a player without a rank in the Crusades.
constexpr int32_t kNoRankPicture = 1;

enum class Tab : uint8_t { people, gatherings, finder, battles };
enum class Order : uint8_t { name, rank, time };

/// Which panel takes the player's input.
enum class Front : uint8_t { none, console, menu, page, message, invitation };

/// Returns the colour of a chat line; none for the list's own white.
std::optional<shown::DialogueColour> line_colour(LineStyle style) {
    switch (style) {
    case LineStyle::notice:
        return shown::DialogueColour{0xff, 0x43, 0x3e};
    case LineStyle::whisper:
        return shown::DialogueColour{0x69, 0xb3, 0xd6};
    case LineStyle::system:
        return shown::DialogueColour{0x99, 0x99, 0x99};
    case LineStyle::privileged:
        return shown::DialogueColour{0x99, 0xe4, 0x59};
    case LineStyle::intel:
        return shown::DialogueColour{0xe6, 0xe6, 0xaa};
    case LineStyle::plain:
        break;
    }
    return std::nullopt;
}

/// Returns the words over a gathering: its name in lower case.
///
/// @param name the gathering's name
std::string gathering_title(std::string_view name) {
    std::string title(name);
    for (char& letter : title)
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    return worded(kTitle, {{"{gathering}", title}});
}

/// Returns the picture of a player's rank. The War Room shows the one the
/// service names. In the Crusades it is the rank's among those of the
/// player's side, and a player without a rank has one of the War Room's.
///
/// @param player the player
/// @param crusades true in the Crusades' war room
/// @return the picture; none when its number is negative
shown::DialogueIcon person_picture(const screens::ChatPlayer& player, bool crusades) {
    // Every side but the first has the second's pictures here. The player's
    // page shows them the first's.
    const bool ranked = crusades && player.rank != 0;
    int32_t number = crusades ? kNoRankPicture : player.user_icon;
    if (ranked)
        number = player.rank - 1 + (std::atoi(player.allegiance) == kFirstSide ? 0 : kRanksPerSide);
    const auto pictures = kingdoms_ui_screens_by_battles::rank_pictures(ranked);
    const int32_t last = (ranked ? kCrusadesRankPictures : kRankPictures) - 1;
    return {pictures.file, pictures.name, std::min(number, last)};
}

/// Puts a text in an entry.
void fill_entry(Widget& panel, std::string_view name, const std::string& text) {
    if (Widget* entry = panels::find(panel, name))
        entry->edit_text = {static_cast<int32_t>(text.size()), text};
}

/// Gives an entry the letters of the chat.
void prepare_entry(Widget& panel, std::string_view name) {
    if (Widget* w = panels::find(panel, name))
        w->font.name.text = kTextFont;
}

/// Makes a line that stands over a list's rows.
shown::DialogueRow heading(std::string text) {
    shown::DialogueRow row;
    row.text = std::move(text);
    row.font = kTextFont;
    row.heading = true;
    return row;
}

/// Counts the battles for the line over the people.
std::string battles_line(std::size_t count) {
    if (count == 0)
        return worded("No Battles");
    return worded(
        count == 1 ? "{count} Battle" : "{count} Battles", {{"{count}", std::to_string(count)}}
    );
}

struct Page {
    uint32_t reply_to{}; ///< the player a reply goes to, 0 for a page by name
    bool fresh{};        ///< its panel has not been filled
};

/// A page from another player.
struct MessageBox {
    std::string text{};
    uint32_t sender{}; ///< who can be answered, 0 for nobody
    bool fresh{true};  ///< its panel has not been filled
};

/// The menu of a row, and where it opens.
struct RowMenu {
    uint32_t user{};                      ///< the person it is for, 0 for another row
    std::pair<uint32_t, uint32_t> room{}; ///< the gathering's area and id
    int32_t x{}, y{};
    std::vector<std::string> lines{}; ///< the words of one to four lines
    /// What the locator found, when the menu is for that.
    std::optional<kingdoms_ui_screens_by_gatherings::QuickAccess> found{};
};

/// What the player asked for in the Crusades that needs a side.
struct Errand {
    /// The battle to join; empty when the player hosts one.
    std::optional<kingdoms_ui_screens_by_battles::BattleToJoin> joins{};
};

/// A list's rows and the number that changes with them.
struct Rows {
    std::vector<shown::DialogueRow> rows{};
    uint32_t revision{};

    void take(std::vector<shown::DialogueRow> made) {
        if (made == rows)
            return;
        rows = std::move(made);
        ++revision;
    }
};

} // namespace

struct WarConsole::State {
    WarConsole* owner{}; ///< what the service's answers find; it outlives this state
    /// The gathering the player was in when the console last closed, id 0 for
    /// none, and what they typed to enter it.
    LastGathering came_from{};
    bool awaiting_dossier{}; ///< the chat areas can arrive before the dossier
    bool open{};
    bool crusades{};        ///< the Crusades' panels stand on the console
    bool crusades_wanted{}; ///< the Crusades button was pressed
    /// The console of pages whose button was pressed.
    std::optional<kingdoms_ui_screens_by_nni::ContentsKind> contents_wanted{};
    bool stands{};  ///< the console's panel has been loaded
    bool leaving{}; ///< the player leaves the War Room
    bool dirty{true};
    uint32_t clock_ms{};
    /// The map's lettering while the first visit explains the Crusades button.
    const kingdoms_crusades::MarkerPictures* invitation{};
    std::optional<uint32_t> invitation_since{}; ///< while the hint grows

    BoneyardsService service{};
    SessionRecord record{};
    kingdoms_ui_screens_by_profile::ProfileDialogues* profiles{};
    kingdoms_ui_screens_by_gatherings::Gatherings* gatherings{};
    kingdoms_ui_screens_by_battles::BattleDialogues* battles{};
    kingdoms_ui_screens_by_houses::HouseDialogues* houses{};
    screens::ChatSession session{};
    screens::ChatConsole chat{};
    screens::ChatRules rules{};

    bool public_chat{};
    bool answering_battle_command{};
    std::vector<shown::DialogueRow> heard{};

    RoomTree tree{};
    uint32_t opened_area{};
    bool wants_default{};    ///< enter a gathering of wanted_area once it is listed
    uint32_t wanted_area{};  ///< the area whose list is awaited, 0 for none
    bool entering_default{}; ///< the entry under way is to a gathering nobody named
    bool was_unlisted{};     ///< the gathering was absent when entry was requested
    /// The gathering's name; empty before the first answer to an entry,
    /// while the screen's own words stay.
    std::string title{};
    std::pair<uint32_t, uint32_t> previous{}; ///< the gathering to go back to
    std::string typed{};                      ///< the password of the last entry
    bool turned_away{};                       ///< the player goes back at the next pump

    std::vector<ChatLine> lines{};
    Tab tab{Tab::people};
    Order order{Order::name};
    std::vector<uint32_t> people{}; ///< the people list's rows after its first
    std::size_t battles_shown{};    ///< the number in that first row
    Rows chat_rows{}, people_rows{}, room_rows{};
    /// The console's own lists, then those of the battles and the gathering dialogues.
    std::vector<shown::DialogueList> lists = std::vector<shown::DialogueList>(kOwnLists);

    std::string last_paged{};
    std::optional<Page> page{};
    std::optional<RowMenu> menu{};
    /// The player's own place in the Crusades; empty until their profile has come.
    std::optional<kingdoms_ui_screens_by_profile::Standing> standing{};
    std::optional<Errand> errand{}; ///< goes on once the player has a side
    std::map<uint32_t, uint32_t> member_houses{};
    uint32_t invited{};            ///< the person the player was asked about last
    std::string invite_question{}; ///< to be asked; empty once it is
    std::deque<MessageBox> messages{};
    std::deque<shown::DialogueNotice> notices{}; ///< one that goes on closes the War Room
    bool last_notice{};                          ///< the one showing does

    panels::WayOut way_out{}; ///< turns while an answer is awaited
    Widget reply{};           ///< the message box's tick as installed

    // ---- What the console keeps ----

    void changed() { dirty = true; }

    static constexpr std::size_t kept_lines = 500;

    /// Queues a gathering line or a local reply for the battle room.
    void hear(std::string text, LineStyle style) {
        if (heard.size() == kept_lines)
            heard.erase(heard.begin());
        heard.push_back({.text = std::move(text), .colour = line_colour(style)});
    }

    void say(std::string_view text, LineStyle style) {
        if (lines.size() == kept_lines)
            lines.erase(lines.begin());
        lines.push_back({std::string(text), style});
        changed();
    }

    void tell(std::string_view text, bool leaves = false) {
        notices.push_back({.text = worded(text), .goes_on = leaves});
    }

    /// Runs the typed commands this console has beyond +whisper and +page.
    bool command(std::string_view word) {
        const auto is = [&](std::string_view name) {
            return !name_before(word, name) && !name_before(name, word);
        };
        if (is("+sortpeoplebyname")) {
            order = Order::name;
            say(worded("<Sorting people list by Name>"), LineStyle::system);
        } else if (is("+sortpeoplebyrank")) {
            order = Order::rank;
            say(worded("<Sorting people list by Rank>"), LineStyle::system);
        } else if (is("+sortpeoplebytime")) {
            order = Order::time;
            say(worded("<Sorting people list by Time on>"), LineStyle::system);
        } else
            return false;
        return true;
    }

    void start() {
        screens::ChatUi ui{};
        ui.user = this;
        ui.print_line = [](void* user, const char* text, int32_t color, bool) {
            State& s = *static_cast<State*>(user);
            if (s.answering_battle_command)
                s.hear(text, static_cast<LineStyle>(color));
            else
                s.say(text, static_cast<LineStyle>(color));
        };
        ui.message_box = [](void* user, const char* text) {
            // What a dialogue asked for is answered over it.
            State& s = *static_cast<State*>(user);
            if (s.answering_battle_command)
                s.hear(text, LineStyle::system);
            else if (!s.gatherings->tell(text))
                s.tell(text);
        };
        session.system_font = static_cast<int32_t>(LineStyle::system);
        session.self_user_id = record.user_id;
        session.area_id = record.area_id != 0 ? record.area_id : kFirstArea;
        if (came_from.room != 0)
            session.area_id = came_from.area;
        screens::chat_console_init(&chat, &session, &service, ui);
        rules.whisper_prefix = kWhisperMark;
        rules.whisper_color = static_cast<int32_t>(LineStyle::whisper);
        rules.quiet = true;
        rules.any_member_icon = true;
        rules.command = [](screens::ChatConsole* console, const char* word) {
            return static_cast<State*>(console->ui.user)->command(word);
        };
        kingdoms_ui_screens_by_gatherings::set_gathering_rules(rules);
        chat.rules = &rules;
        gatherings->begin(
            service, {&chat, this, [](void* user, const Room& room, const char* password) {
                          static_cast<State*>(user)->go_to(room, password);
                      }}
        );
        battles->set_join_allowed(
            [](void* context, const kingdoms_ui_screens_by_battles::BattleToJoin& battle) {
                State& s = *static_cast<WarConsole*>(context)->state_;
                return !s.open || s.has_side({battle});
            },
            owner
        );
        say(worded(crusades ? kCrusadesWelcome : kWelcome), LineStyle::system);
        if (!std::exchange(awaiting_dossier, false)) {
            request_areas();
            ask_standing();
        }
        request_default(session.area_id);
    }

    // ---- Gatherings ----

    void request_areas() {
        service.request_areas(service.user, kCrusadesAreas, crusades ? kCrusadesAreas : 0);
    }

    /// Lists an area's gatherings, and enters one of them when the list is complete.
    void request_default(uint32_t area) {
        wants_default = true;
        wanted_area = area;
        service.request_room_list(service.user, area);
        changed();
    }

    /// Lists the areas, and enters a gathering of one of them when its list is complete.
    void ask_for_default(uint32_t area) {
        request_areas();
        request_default(area);
    }

    [[nodiscard]] bool waiting() const { return session.pending_room_id != 0 || wanted_area != 0; }

    /// Asks to enter a gathering. Nothing is asked while an answer is awaited.
    void enter(const Room& room, bool by_default, const char* password = nullptr) {
        if (session.pending_room_id != 0)
            return;
        if (password != nullptr && password[0] == '\0')
            password = nullptr;
        previous = {session.area_id, session.room_id};
        typed = password != nullptr ? password : "";
        // The service lists the battles of one gathering at a time, so the
        // player leaves both before the next is asked for.
        leave_gathering();
        session.pending_area_id = room.area;
        session.pending_room_id = room.id;
        utf8::copy(
            session.pending_room_name, sizeof session.pending_room_name, room.name.c_str(), 0
        );
        entering_default = by_default;
        was_unlisted = tree.find(room.area, room.id) == nullptr;
        service.join_room(service.user, room.area, room.id, password, room.name.c_str());
        changed();
    }

    /// Leaves the gathering the player is in, or is entering, and its battles.
    void leave_gathering() {
        // A list or a refusal may arrive after the player has left for the map.
        wants_default = false;
        wanted_area = 0;
        turned_away = false;
        entering_default = false;
        const bool entered = session.room_id != 0;
        const uint32_t area = entered ? session.area_id : session.pending_area_id;
        const uint32_t room = entered ? session.room_id : session.pending_room_id;
        if (Room* left = entered ? tree.find(area, room) : nullptr)
            left->people = std::max(0, chat.player_count - 1);
        session.room_id = 0;
        session.pending_area_id = 0;
        session.pending_room_id = 0;
        if (room != 0)
            service.leave_room(service.user, area, room);
        battles->leave_gathering();
    }

    /// Goes to a gathering the player chose.
    ///
    /// @param chosen the gathering, which the list can be without
    /// @param password what the player typed; null asks for it when it is needed
    void go_to(const Room& chosen, const char* password) {
        if (chosen.area == session.area_id && chosen.id == session.room_id)
            return;
        const Room* listed = tree.find(chosen.area, chosen.id);
        const Room& room = listed != nullptr ? *listed : chosen;
        if (room.password && password == nullptr)
            gatherings->ask_password(room);
        else
            enter(room, false, password);
    }

    // ---- The player's side in the Crusades ----

    /// Asks the server for the player's own profile.
    void ask_standing() {
        const ServiceResult sent = service.request_profile(
            service.user,
            record.user_id,
            [](void* context, bool ok, const screens::ProfileFields* reply) {
                // The console can have closed, and opened as the War Room's, since.
                State& s = *static_cast<WarConsole*>(context)->state_;
                if (!s.open || !s.crusades)
                    return;
                if (ok && reply != nullptr)
                    s.take_standing(kingdoms_ui_screens_by_profile::read_standing(*reply));
                else if (!s.standing)
                    s.errand.reset();
            },
            nullptr,
            owner
        );
        if (sent != ServiceResult::pending && sent != ServiceResult::ok)
            errand.reset();
    }

    /// Keeps the player's place in the Crusades, and goes on with what waited for it.
    void take_standing(const kingdoms_ui_screens_by_profile::Standing& now) {
        const bool waited = !standing;
        standing = now;
        if (waited)
            run_errand();
    }

    /// Tells whether the player may do something the Crusades want a side for.
    /// A player without one is asked for it and goes on once the server has
    /// taken it. While their profile has not come they are asked nothing.
    ///
    /// @param wanted what the player goes on with
    bool has_side(Errand wanted) {
        if (!crusades || (standing && standing->side != 0))
            return true;
        errand = std::move(wanted);
        if (!standing)
            ask_standing();
        else if (!profiles->choose_side(
                     *standing,
                     [](void* context, int32_t side) {
                         State& s = *static_cast<WarConsole*>(context)->state_;
                         if (!s.open || !s.standing)
                             return;
                         s.standing->side = side;
                         s.run_errand();
                     },
                     owner
                 ))
            errand.reset();
        return false;
    }

    /// Goes on with what waited for the player's side.
    void run_errand() {
        const std::optional<Errand> wanted = std::exchange(errand, std::nullopt);
        if (!wanted)
            return;
        if (wanted->joins) {
            if (has_side(*wanted))
                battles->join(*wanted->joins);
        } else {
            // Hosting starts from the console, and reads nothing on it.
            Widget panel;
            host(panel);
        }
    }

    void host(Widget& panel) {
        if (has_side({}))
            battles->press(panel, kHostButton);
    }

    void listed(uint32_t area, bool last) {
        changed();
        if (!last || area != wanted_area)
            return;
        wanted_area = 0;
        if (!std::exchange(wants_default, false))
            return;
        const LastGathering back = std::exchange(came_from, {});
        if (const Room* room = back.area == area ? tree.find(area, back.room) : nullptr)
            enter(*room, false, back.password.c_str());
        else if (const Room* first = tree.default_room(area))
            enter(*first, true);
    }

    void entered() {
        const uint32_t area = session.pending_area_id;
        title = session.pending_room_name;
        member_houses.clear();
        session.area_id = area;
        screens::chat_enter_pending_room(&chat);
        opened_area = 0;
        tree.keep_rooms_of(area);
        const bool missing = tree.find(area, session.room_id) == nullptr;
        if (missing)
            tree.put(Room{area, session.room_id, title, 1});
        // A new gathering can be announced before entry succeeds. That single
        // row says nothing about the other gatherings in the area.
        if (was_unlisted || missing)
            service.request_room_list(service.user, area);
        battles->enter_gathering(session.room_id);
        say(worded("<Entered Gathering: {gathering}>", {{"{gathering}", title}}),
            LineStyle::system);
    }

    /// The player is in no gathering: goes back to the last one, or to one of the first area.
    void refused() {
        const uint32_t area = session.pending_area_id;
        const bool was_default = entering_default;
        leave_gathering();
        screens::chat_enter_pending_room(&chat);
        title = worded(kNoRoomTitle);
        if (was_default && area == kFirstArea) {
            tell("The Boneyards is too busy right now.\nPlease try again, later.", true);
            return;
        }
        // The client is still busy with this answer, and would lose one to a request made now.
        turned_away = true;
        changed();
    }

    /// Asks for the gathering the player goes back to.
    void go_back() {
        if (const Room* room =
                previous.second != 0 ? tree.find(previous.first, previous.second) : nullptr) {
            tell("Failed to enter Gathering.\nReturning to Previous Gathering.");
            enter(*room, false);
            return;
        }
        tell("Failed to enter Gathering.\nReturning to default gathering.");
        session.area_id = kFirstArea;
        ask_for_default(kFirstArea);
    }

    /// Counts the battles of the gathering the player is in.
    [[nodiscard]] std::size_t battles_here() const {
        return session.room_id != 0 ? battles->listed() : 0;
    }

    /// Returns the lines over the gatherings: the server's name.
    [[nodiscard]] std::vector<std::string> server_lines() const {
        const char* name =
            service.current_server != nullptr ? service.current_server(service.user) : nullptr;
        return server_rows(name != nullptr ? name : "");
    }

    /// Returns what a row of the gathering list shows; nothing for a line over them.
    [[nodiscard]] TreeRow tree_row(int32_t row) const {
        const auto rooms = tree.rows(session.area_id, opened_area, crusades);
        const auto at = static_cast<std::size_t>(row) - server_lines().size();
        return at < rooms.size() ? rooms[at] : TreeRow{};
    }

    [[nodiscard]] int32_t people_in(const Room& room) const {
        const bool here = room.area == session.area_id && room.id == session.room_id;
        return here ? chat.player_count : room.people;
    }

    /// Shows the population on the row, including the current gathering's live count.
    void view_room(Room room) {
        room.people = people_in(room);
        gatherings->view(room);
    }

    void press_room(const shown::DialogueRowPress& pressed) {
        const auto [area, room] = tree_row(pressed.row);
        if (pressed.twice) {
            if (room != nullptr)
                view_room(*room);
            return;
        }
        if (area != nullptr) {
            if (area->id == session.area_id)
                return;
            opened_area = opened_area == area->id ? 0 : area->id;
            if (opened_area != 0)
                service.request_room_list(service.user, opened_area);
            changed();
            return;
        }
        if (room != nullptr)
            go_to(*room, nullptr);
    }

    /// Opens the menu of a gathering's row. An area has none.
    void open_room_menu(const shown::DialogueRowPress& pressed) {
        const Room* room = tree_row(pressed.row).room;
        if (room == nullptr)
            return;
        menu = RowMenu{
            0,
            {room->area, room->id},
            pressed.x,
            pressed.y,
            {worded("View Gathering"), worded("Enter Gathering"), worded("Hide Gathering")}
        };
        changed();
    }

    /// Opens the menu of a person's row.
    void open_person_menu(uint32_t user, const shown::DialogueRowPress& pressed) {
        menu = RowMenu{
            user,
            {},
            pressed.x,
            pressed.y,
            {worded("View Profile"),
             worded(chat.whisper_lock_user == user ? "Whisper UnLock" : "Whisper Lock"),
             worded(screens::chat_is_silenced(&chat, user) ? "Un-Mute User" : "Mute User")}
        };
        if (can_invite(user))
            menu->lines.push_back(worded("Invite into House"));
        changed();
    }

    /// Opens the menu of what the locator found. The Crusades' names have none.
    void open_found_menu(const shown::DialogueRowPress& pressed) {
        auto found = crusades ? std::nullopt : gatherings->quick_access(pressed.row);
        if (!found)
            return;
        RowMenu made{0, {}, pressed.x, pressed.y};
        for (const auto line : found->lines)
            made.lines.push_back(worded(kingdoms_ui_screens_by_gatherings::quick_line_text(line)));
        made.found = std::move(found);
        menu = std::move(made);
        changed();
    }

    // ---- People ----

    /// Returns where a rank's picture stands, in the Crusades among those of its side.
    [[nodiscard]] int32_t place(const screens::ChatPlayer& player) const {
        const int32_t number = person_picture(player, crusades).frame;
        return crusades && number >= kRanksPerSide ? number - kRanksPerSide : number;
    }

    void sort_people() {
        people.clear();
        const std::span<const screens::ChatPlayer> players(chat.players, chat.player_total);
        std::vector<const screens::ChatPlayer*> sorted;
        for (const auto& player : players)
            sorted.push_back(&player);
        if (order == Order::name)
            std::ranges::stable_sort(sorted, [](const auto* a, const auto* b) {
                return name_before(a->name, b->name);
            });
        else if (order == Order::rank)
            std::ranges::stable_sort(sorted, [this](const auto* a, const auto* b) {
                return place(*a) > place(*b);
            });
        for (const auto* player : sorted)
            people.push_back(player->user_id);
    }

    /// True for the staff, whose lines are green. The Crusades show nobody as staff.
    [[nodiscard]] bool privileged(const screens::ChatPlayer* player) const {
        constexpr int32_t host_icon = 3, first_staff_icon = 0x2c;
        return player && !crusades &&
               (player->user_icon == host_icon || player->user_icon >= first_staff_icon);
    }

    void open_page(uint32_t reply_to) { page = Page{reply_to, true}; }

    void send_page(Widget& panel) {
        const std::string text = panels::typed(panel, "Message");
        if (page->reply_to != 0)
            service.page_user_id(service.user, page->reply_to, text.c_str());
        else {
            last_paged = panels::typed(panel, "Name");
            service.page_user(service.user, last_paged.c_str(), text.c_str());
        }
        page.reset();
    }

    /// Runs a line of the menu a gathering's row opens.
    void run_room_menu(uint32_t area, uint32_t id, int32_t line) {
        Room* room = tree.find(area, id);
        if (room == nullptr)
            return;
        if (line == 0)
            view_room(*room);
        else if (line == 1)
            go_to(*room, nullptr);
        else if (area != session.area_id || id != session.room_id)
            room->hidden = true;
    }

    /// Runs a line of the menu of what the locator found.
    void
    run_found_menu(const kingdoms_ui_screens_by_gatherings::QuickAccess& found, std::size_t line) {
        using kingdoms_ui_screens_by_gatherings::QuickLine;
        const LocateReport& person = found.person;
        switch (found.lines[line]) {
        case QuickLine::view_profile:
            (void)profiles->view(person.user_id);
            break;
        case QuickLine::go_to: {
            Room room{person.area_id, person.room_id, person.room_name};
            room.password = person.pass_required != 0;
            go_to(room, nullptr);
            break;
        }
        case QuickLine::page_person:
        case QuickLine::page:
            last_paged = person.user_name;
            open_page(0);
            break;
        case QuickLine::find_battle:
            gatherings->find_named(person.game_name);
            break;
        case QuickLine::go_to_server:
            tell("Going to another server is not in this build.");
            break;
        case QuickLine::crusades:
            crusades_wanted = true;
            break;
        case QuickLine::view_battle:
        case QuickLine::join_battle:
            battles->view(found.battle, found.lines[line] == QuickLine::join_battle);
            break;
        }
    }

    /// Tells whether the player can invite a person: from their own house, one who has none.
    [[nodiscard]] bool can_invite(uint32_t user) const {
        const uint32_t own = standing ? standing->house.value_or(0) : 0;
        const auto theirs = member_houses.find(user);
        return crusades && own != 0 && own <= kLastHouse &&
               (theirs == member_houses.end() || theirs->second == 0);
    }

    void ask_to_invite(uint32_t user) {
        const auto* player = screens::chat_find_player(&chat, user);
        if (player == nullptr)
            return;
        invited = user;
        invite_question =
            kingdoms_ui_screens_by_houses::HouseDialogues::invite_question(player->name);
    }

    /// Runs a line of the menu a row opens.
    void run_menu(int32_t line) {
        const RowMenu opened = *std::exchange(menu, std::nullopt);
        const uint32_t user = opened.user;
        changed();
        if (opened.found)
            run_found_menu(*opened.found, static_cast<std::size_t>(line));
        else if (user == 0)
            run_room_menu(opened.room.first, opened.room.second, line);
        else if (line == 0)
            (void)profiles->view(user);
        else if (line == 1)
            screens::chat_set_whisper_lock(&chat, user, chat.whisper_lock_user != user);
        else if (line == 3)
            ask_to_invite(user);
        else
            (void)screens::chat_toggle_silence(&chat, user);
    }

    void close_menu() {
        menu.reset();
        changed();
    }

    // ---- What the lists hold ----

    void fill_people() {
        sort_people();
        std::vector<shown::DialogueRow> rows{heading(battles_line(battles_shown))};
        for (const uint32_t user : people) {
            const auto* player = screens::chat_find_player(&chat, user);
            shown::DialogueRow row;
            row.text = player->name;
            row.font = kShadowFont;
            row.before = person_picture(*player, crusades);
            row.after = {"BYIconsLatency.Gaf", "Latency_Icons", player->latency_icon - 1};
            if (menu && menu->user == user)
                row.shade = kChosenRow;
            if (player->whisper_locked)
                row.second_shade = kLockedRow;
            if (player->silenced)
                row.cover = kSilencedRow;
            rows.push_back(std::move(row));
        }
        people_rows.take(std::move(rows));
    }

    void fill_rooms() {
        std::vector<shown::DialogueRow> rows;
        for (auto& line : server_lines())
            rows.push_back(heading(std::move(line)));
        for (const auto& [area, room] : tree.rows(session.area_id, opened_area, crusades)) {
            shown::DialogueRow row;
            row.text = area != nullptr ? area->name : room->name;
            row.font = kAreaFont;
            if (area != nullptr) {
                row.before = kingdoms_ui_screens_by_nni::tree_arrow(
                    area->id == session.area_id || area->id == opened_area
                );
            } else {
                const bool here = room->area == session.area_id && room->id == session.room_id;
                row.font = here ? kTextFont : kShadowFont;
                row.count = std::to_string(people_in(*room));
                if (menu && menu->room == std::pair{room->area, room->id})
                    row.shade = kChosenRow;
                if (here)
                    row.second_shade = kLockedRow;
            }
            rows.push_back(std::move(row));
        }
        room_rows.take(std::move(rows));
    }

    void fill_chat() {
        std::vector<shown::DialogueRow> rows;
        for (const ChatLine& line : lines) {
            shown::DialogueRow row;
            row.text = line.text;
            row.font = kTextFont;
            row.colour = line_colour(line.style);
            rows.push_back(std::move(row));
        }
        chat_rows.take(std::move(rows));
    }

    void fill_lists() {
        const std::size_t battles_now = battles_here();
        if (std::exchange(battles_shown, battles_now) != battles_now)
            dirty = true;
        if (!std::exchange(dirty, false))
            return;
        fill_chat();
        fill_people();
        fill_rooms();
        const auto list = [](std::string_view name, shown::DialogueRows shape, const Rows& rows) {
            shown::DialogueList made;
            made.control = name;
            made.shape = shape;
            made.rows = rows.rows;
            made.revision = rows.revision;
            return made;
        };
        lists = {
            list(kChatList, shown::DialogueRows::wrapped, chat_rows),
            list(kPeopleList, shown::DialogueRows::people, people_rows),
            list(kRoomList, shown::DialogueRows::counted, room_rows),
        };
        lists.front().follows = true;
        lists.front().wrap = kChatWidth;
        lists.front().hanging = kHangingSpaces;
    }

    // ---- The installed screens ----

    [[nodiscard]] std::string_view console_screen() const {
        return crusades ? kMetaConsoleScreen : kConsoleScreen;
    }

    [[nodiscard]] Front front() const {
        if (!open)
            return Front::none;
        // The console opens first, and everything else stands on it.
        if (!stands)
            return Front::console;
        if (invitation)
            return Front::invitation;
        if (!messages.empty())
            return Front::message;
        if (page)
            return Front::page;
        return menu ? Front::menu : Front::console;
    }

    void open_console(Widget& panel) {
        stands = true;
        prepare_entry(panel, kChatEntry);
        way_out.opened(panel);
        Widget* quick = panels::find(panel, "Quickplay");
        if (crusades) {
            if (Widget* map = panels::find(panel, "Metagame"); map != nullptr)
                map->help.text.text = worded("Map of Darien");
            // This button leads to the houses here, which are not finished either.
            if (quick != nullptr && record.matchmaking_enabled == 0) {
                quick->state = kDisabled;
                quick->help.text.text = worded("Houses (Coming Soon)");
            }
        } else if (
            quick != nullptr &&
            !gated_feature_shown(ReleaseFeature::kingdoms_quickplay, record.matchmaking_enabled)
        ) {
            quick->state = kDisabled;
            quick->help.text.text = worded("Quick Play (Coming Soon)");
        }
    }

    bool show_console(Widget& panel) const {
        bool differs = panels::recaption(
            panel, "GatheringName", title.empty() ? worded(kNoRoomTitle) : gathering_title(title)
        );
        differs |= panels::set_face(panel, "People", tab == Tab::people ? kPressed : kRaised);
        differs |=
            panels::set_face(panel, "Gatherings", tab == Tab::gatherings ? kPressed : kRaised);
        differs |= panels::set_face(panel, "Locator", tab == Tab::finder ? kPressed : kRaised);
        differs |= panels::set_face(panel, "Battles", tab == Tab::battles ? kPressed : kRaised);
        // The Crusades have no gatherings but their territories'.
        if (crusades && tab == Tab::gatherings)
            differs |= panels::set_face(panel, "GatherAction", kDisabled);
        if (tab == Tab::battles)
            differs |= battles->show_window(panel);
        return way_out.show(panel, waiting(), clock_ms) || differs;
    }

    static void prepare_page(Widget& panel) {
        // Only a house's own page goes to the whole house.
        std::erase_if(panel.children, [](const Widget& w) {
            return w.name.text == "PageAll" || w.name.text == "invisostatic";
        });
        prepare_entry(panel, "Name");
        prepare_entry(panel, "Message");
    }

    bool show_page(Widget& panel) {
        const bool fresh = std::exchange(page->fresh, false);
        if (fresh) {
            const bool answers = page->reply_to != 0;
            fill_entry(panel, "Message", "");
            fill_entry(panel, "Name", answers ? "" : last_paged);
            // The one who is answered cannot be changed.
            if (Widget* name = panels::find(panel, "Name")) {
                name->kind = answers ? Kind::static_widget : Kind::single_edit;
                panels::caption(*name, answers ? worded(kReplyName) : "", kLeft);
            }
        }
        const bool ready = !panels::typed(panel, "Message").empty() &&
                           (page->reply_to != 0 || !panels::typed(panel, "Name").empty());
        return panels::set_face(panel, "Okay", ready ? kRaised : kDisabled) || fresh;
    }

    void prepare_message(Widget& panel) {
        const Widget* tick = panels::find(panel, "Reply");
        if (tick == nullptr)
            return;
        reply = *tick;
        panels::label_tick(panel, reply, kReplyCaption, "");
        messages.front().fresh = true;
    }

    bool show_message(Widget& panel) {
        MessageBox& box = messages.front();
        if (!std::exchange(box.fresh, false))
            return false;
        if (Widget* message = panels::find(panel, "Message"))
            panels::caption(*message, box.text, kWrapped);
        panels::recaption(
            panel, kReplyCaption, box.sender != 0 ? worded(reply.help.text.text) : ""
        );
        if (Widget* tick = panels::find(panel, "Reply")) {
            *tick = reply;
            tick->state = kClear;
            if (box.sender == 0) {
                tick->frames.clear();
                tick->width = 0;
            }
        }
        return true;
    }

    // ---- What the buttons do ----

    void press_message(Widget& panel, std::string_view name) {
        if (name != "Ok" && name != "Cancel")
            return;
        const Widget* tick = panels::find(panel, "Reply");
        const uint32_t sender = messages.front().sender;
        const bool answers =
            name == "Ok" && sender != 0 && tick != nullptr && tick->state == kTicked;
        messages.pop_front();
        if (answers)
            open_page(sender);
    }

    void press_page(Widget& panel, std::string_view name) {
        if (name == "Okay")
            send_page(panel);
        else if (name == "Cancel")
            page.reset();
    }

    void press_console(Widget& panel, std::string_view name) {
        if (name == "Back")
            leaving = true;
        else if (name == "Metagame")
            crusades_wanted = true;
        else if (name == "People")
            tab = Tab::people;
        else if (name == "Gatherings")
            tab = Tab::gatherings;
        else if (name == "Locator")
            tab = Tab::finder;
        else if (name == "Battles")
            tab = Tab::battles;
        else if (name == kHostButton)
            host(panel);
        else if (name == "PageAction")
            open_page(0);
        else if (name == "GatherAction")
            gatherings->create();
        else if (name == "ActionButton")
            gatherings->locate();
        else if (name == "Quickplay" && crusades)
            (void)houses->enter();
        else if (name == "Quickplay")
            gatherings->quick_play();
        else if (name == "News")
            contents_wanted = kingdoms_ui_screens_by_nni::ContentsKind::news;
        else if (name == "Help")
            contents_wanted = kingdoms_ui_screens_by_nni::ContentsKind::help;
    }
};

WarConsole::WarConsole() : state_(std::make_unique<State>()) {
}

WarConsole::~WarConsole() = default;

void WarConsole::request_login_areas(const BoneyardsService& service) {
    close();
    state_->service = service;
    state_->awaiting_dossier = true;
    state_->request_areas();
}

void WarConsole::open(
    const BoneyardsService& service,
    const SessionRecord& session,
    kingdoms_ui_screens_by_profile::ProfileDialogues& profiles,
    kingdoms_ui_screens_by_battles::BattleDialogues& battles,
    kingdoms_ui_screens_by_gatherings::Gatherings& gatherings,
    kingdoms_ui_screens_by_houses::HouseDialogues& houses,
    bool on_battles
) {
    const bool crusades = state_->crusades;
    if (!state_->awaiting_dossier)
        close();
    State& s = *state_;
    s.owner = this;
    s.came_from = last_;
    s.crusades = crusades;
    s.tab = on_battles ? Tab::battles : Tab::people;
    s.service = service;
    s.record = session;
    s.profiles = &profiles;
    s.gatherings = &gatherings;
    s.battles = &battles;
    s.houses = &houses;
    s.open = true;
    s.start();
}

void WarConsole::close() {
    if (state_->gatherings != nullptr)
        state_->gatherings->end();
    state_ = std::make_unique<State>();
}

void WarConsole::leave_gathering() {
    State& s = *state_;
    if (!s.open)
        return;
    if (s.session.room_id != 0)
        last_ = {s.session.area_id, s.session.room_id, s.typed};
    s.public_chat = false;
    s.heard.clear();
    s.leave_gathering();
    // Nobody is told of the people who come and go from here on.
    screens::chat_clear_players(&s.chat);
    s.changed();
}

void WarConsole::battle_started() {
    if (state_->public_chat)
        leave_gathering();
    else if (state_->open && last_.room != 0)
        state_->service.leave_room(state_->service.user, last_.area, last_.room);
}

void WarConsole::forget_gathering() {
    last_ = {};
}

bool WarConsole::is_open() const noexcept {
    return state_->open;
}

void WarConsole::pump(uint32_t clock_ms) {
    state_->clock_ms = clock_ms;
    if (!state_->open)
        return;
    if (std::exchange(state_->turned_away, false) && state_->session.pending_room_id == 0)
        state_->go_back();
    state_->gatherings->pump(clock_ms);
}

void WarConsole::area_listed(uint32_t area_id, const char* name) {
    if (!state_->open && !state_->awaiting_dossier)
        return;
    state_->tree.put(Area{area_id, name != nullptr ? name : ""});
    state_->changed();
}

void WarConsole::room_listed(
    bool gone, const kingdoms_ui_screens_by_gatherings::Gathering& gathering, bool last
) {
    State& s = *state_;
    if (!s.open)
        return;
    if (gone) {
        s.tree.remove(gathering.area, gathering.id);
        if (s.menu && s.menu->room == std::pair{gathering.area, gathering.id})
            s.close_menu();
    } else if (gathering.id != 0)
        s.tree.put(gathering);
    s.listed(gathering.area, last);
}

void WarConsole::room_created(uint32_t area_id, uint32_t room_id, const char* name) {
    State& s = *state_;
    if (!s.open)
        return;
    const std::string made = name != nullptr ? name : "";
    if (area_id != 0 && room_id != 0) {
        s.gatherings->created();
        s.chat.create_dialog.submitting = false;
        s.enter(Room{area_id, room_id, made}, false, s.chat.create_dialog.password);
    } else
        screens::chat_on_room_created(&s.chat, area_id, room_id, made.c_str());
    s.changed();
}

uint32_t WarConsole::area() const noexcept {
    return state_->session.room_id != 0 ? state_->session.area_id : 0;
}

void WarConsole::room_entered(int32_t result) {
    if (!state_->open || state_->session.pending_room_id == 0)
        return;
    if (state_->public_chat) {
        // Only the talk and people come into the battle room, not the list of battles.
        state_->member_houses.clear();
        if (result != 0) {
            state_->session.pending_room_id = 0;
            state_->hear(
                worded("<Couldn't re-enter gathering. Chat temporarily disabled>"),
                LineStyle::system
            );
        }
        screens::chat_enter_pending_room(&state_->chat);
        state_->changed();
        return;
    }
    if (result == 0) {
        state_->entering_default = false;
        state_->entered();
    } else
        state_->refused();
}

void WarConsole::room_member(
    bool left,
    uint32_t user_id,
    const char* name,
    int32_t latency,
    int32_t icon,
    int32_t rank,
    const char* allegiance
) {
    if (!state_->open || (state_->public_chat && !state_->session.room_id))
        return;
    screens::chat_update_player(
        &state_->chat,
        left ? screens::PlayerListChange::left : screens::PlayerListChange::joined,
        user_id,
        name != nullptr ? name : "",
        latency,
        icon,
        rank,
        allegiance != nullptr ? allegiance : ""
    );
    if (left && state_->menu && state_->menu->user == user_id)
        state_->close_menu();
    state_->changed();
}

void WarConsole::member_house(uint32_t user_id, uint32_t house_id) {
    if (state_->open)
        state_->member_houses[user_id] = house_id;
}

void WarConsole::chat_message(uint32_t user_id, const char* text) {
    State& s = *state_;
    if (!s.open || text == nullptr || screens::chat_is_silenced(&s.chat, user_id))
        return;
    // Battle lines arrive through the seats, even when the speaker is staff.
    if (s.public_chat && (!s.session.room_id || user_id == s.session.self_user_id ||
                          std::string_view(text).find(kIntelMark) != std::string_view::npos))
        return;
    const auto* player = screens::chat_find_player(&s.chat, user_id);
    ChatLine line = spoken_line(player ? player->name : kUnknownName, text, s.privileged(player));
    if (s.public_chat)
        s.hear(std::move(line.text), line.style);
    else
        s.say(line.text, line.style);
}

void WarConsole::game_message(const char* text) {
    if (state_->open && text && *text)
        state_->say(worded("<Game: {text}>", {{"{text}", worded(text)}}), LineStyle::system);
}

void WarConsole::set_public_chat(bool enabled) {
    State& s = *state_;
    if (!s.open || !last_.room || enabled == s.public_chat)
        return;
    if (!enabled) {
        leave_gathering();
        return;
    }
    s.public_chat = true;
    s.enter(Room{last_.area, last_.room, s.title}, false, last_.password.c_str());
}

bool WarConsole::battle_command(std::string_view text) {
    State& s = *state_;
    if (!text.starts_with('+'))
        return false;
    const bool joined = s.public_chat && s.session.room_id != 0;
    s.answering_battle_command = true;
    const bool handled = screens::chat_submit_directed(
        &s.chat,
        std::string(text).c_str(),
        screens::ChatSource::battle_room,
        joined ? nullptr : shown::whisper_disabled
    );
    s.answering_battle_command = false;
    return handled;
}

void WarConsole::say_in_gathering(std::string_view text) {
    State& s = *state_;
    if (!s.public_chat || !s.session.room_id)
        return;
    const std::string marked = std::string(kIntelMark) + std::string(text);
    s.service.send_chat(s.service.user, s.session.room_id, s.session.area_id, 0, marked.c_str());
}

std::vector<shown::DialogueRow> WarConsole::take_gathering_chat() {
    return std::exchange(state_->heard, {});
}

void WarConsole::set_standing(const kingdoms_ui_screens_by_profile::Standing& standing) {
    if (state_->open && state_->crusades)
        state_->take_standing(standing);
}

void WarConsole::alert(const AlertReport& alert) {
    State& s = *state_;
    if (!s.open || alert.text == nullptr)
        return;
    if (alert.kind == static_cast<int32_t>(AlertKind::message_box))
        s.tell(alert.text);
    else if (
        alert.kind == static_cast<int32_t>(AlertKind::page) &&
        !screens::chat_is_silenced(&s.chat, alert.sender_id)
    )
        s.messages.push_back({alert.text, alert.sender_id});
}

void WarConsole::tell_of_crusades(const kingdoms_crusades::MarkerPictures& markers) {
    state_->invitation = &markers;
}

std::string_view WarConsole::screen() const {
    switch (state_->front()) {
    case Front::console:
        return state_->console_screen();
    case Front::invitation:
        return kMenuScreens[0];
    case Front::menu:
        return kMenuScreens[state_->menu->lines.size() - 1];
    case Front::page:
        return kPageScreen;
    case Front::message:
        return kMessageScreen;
    case Front::none:
        break;
    }
    return {};
}

void WarConsole::opened(Widget& panel, const AssetStore& files) {
    State& s = *state_;
    switch (s.front()) {
    case Front::console:
        s.battles->set_installed(files);
        s.open_console(panel);
        break;
    case Front::invitation:
        s.invitation_since = s.clock_ms;
        (void)MetaConsole::prepare_invitation(panel, *s.invitation, 0);
        break;
    case Front::menu:
        panels::fill_menu(panel, s.menu->x, s.menu->y, s.menu->lines);
        break;
    case Front::page:
        State::prepare_page(panel);
        (void)s.show_page(panel);
        break;
    case Front::message:
        s.prepare_message(panel);
        break;
    case Front::none:
        break;
    }
}

bool WarConsole::refresh(Widget& panel, const AssetStore& /*files*/) {
    State& s = *state_;
    switch (s.front()) {
    case Front::console:
        return s.show_console(panel);
    case Front::invitation:
        if (!s.invitation_since)
            return false;
        if (MetaConsole::prepare_invitation(panel, *s.invitation, s.clock_ms - *s.invitation_since))
            s.invitation_since.reset();
        return true;
    case Front::page:
        return s.show_page(panel);
    case Front::message:
        return s.show_message(panel);
    case Front::menu:
    case Front::none:
        break;
    }
    return false;
}

bool WarConsole::refresh_under(std::string_view screen, Widget& panel) {
    return state_->open && screen == state_->console_screen() && state_->show_console(panel);
}

void WarConsole::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    switch (s.front()) {
    case Front::console:
        s.press_console(panel, control);
        break;
    case Front::invitation:
        s.invitation = nullptr;
        break;
    case Front::menu:
        for (const std::string_view line : {"1", "2", "3", "4"})
            if (control == line) {
                s.run_menu(line.front() - '1');
                break;
            }
        break;
    case Front::page:
        s.press_page(panel, control);
        break;
    case Front::message:
        s.press_message(panel, control);
        break;
    case Front::none:
        break;
    }
}

void WarConsole::choose(Widget& panel, std::string_view list, int32_t row) {
    if (list == kBattleList)
        state_->battles->choose(panel, list, row);
}

void WarConsole::press_row(
    Widget& panel, std::string_view list, const shown::DialogueRowPress& pressed
) {
    State& s = *state_;
    if (list == kBattleList) {
        s.battles->press_row(panel, list, pressed);
        return;
    }
    if (list == kRoomList) {
        if (pressed.secondary)
            s.open_room_menu(pressed);
        else
            s.press_room(pressed);
        return;
    }
    if (list == kFoundList) {
        if (pressed.secondary)
            s.open_found_menu(pressed);
        return;
    }
    // The battles' line stands over the people.
    const auto row = static_cast<std::size_t>(pressed.row) - 1;
    if (list != kPeopleList || row >= s.people.size())
        return;
    if (pressed.secondary) {
        s.open_person_menu(s.people[row], pressed);
    } else if (pressed.twice)
        (void)s.profiles->view(s.people[row]);
}

void WarConsole::pressed_away(
    Widget& /*panel*/, int32_t /*x*/, int32_t /*y*/, bool /*secondary*/
) {
    if (state_->front() == Front::menu)
        state_->close_menu();
}

void WarConsole::pointed(Widget& panel, std::string_view control) {
    if (state_->front() == Front::menu)
        panels::point_at_line(panel, control);
}

bool WarConsole::entered(Widget& panel) {
    State& s = *state_;
    if (s.front() == Front::invitation) {
        s.invitation = nullptr;
        return true;
    }
    if (s.front() == Front::menu)
        return true;
    if (s.front() != Front::console)
        return false;
    utf8::copy(
        s.chat.input, sizeof s.chat.input, panels::typed(panel, kChatEntry).c_str(), kMessageLimit
    );
    (void)screens::chat_submit_input(&s.chat);
    fill_entry(panel, kChatEntry, s.chat.input);
    s.changed();
    return true;
}

bool WarConsole::holds(std::string_view screen) const {
    const State& s = *state_;
    if (s.invitation && screen == kMenuScreens[0])
        return true;
    if (std::ranges::find(kMenuScreens, screen) != std::end(kMenuScreens))
        return s.menu && screen == kMenuScreens[s.menu->lines.size() - 1];
    if (screen == kPageScreen)
        return s.page.has_value();
    if (screen == kMessageScreen)
        return !s.messages.empty();
    return screen != s.console_screen() || s.open;
}

void WarConsole::dismiss() {
    State& s = *state_;
    switch (s.front()) {
    case Front::invitation:
        s.invitation = nullptr;
        break;
    case Front::console:
        s.open = false;
        break;
    case Front::menu:
        s.close_menu();
        break;
    case Front::page:
        s.page.reset();
        break;
    case Front::message:
        s.messages.pop_front();
        break;
    case Front::none:
        break;
    }
}

shown::DialogueNotice WarConsole::take_notice() {
    State& s = *state_;
    s.last_notice = false;
    if (!s.invite_question.empty())
        return {.text = std::exchange(s.invite_question, {}), .asks = true};
    if (s.notices.empty())
        return {};
    shown::DialogueNotice notice = std::move(s.notices.front());
    s.notices.pop_front();
    s.last_notice = notice.goes_on;
    return notice;
}

void WarConsole::agree() {
    State& s = *state_;
    if (std::exchange(s.last_notice, false)) {
        s.leaving = true;
        return;
    }
    const uint32_t user = std::exchange(s.invited, 0);
    if (s.open && user != 0 && s.standing)
        s.houses->invite(user, s.standing->house.value_or(0));
}

std::size_t WarConsole::text_limit(std::string_view control) const {
    return control == "Name" ? kPlayerNameCharacters : kMessageLimit;
}

bool WarConsole::masked(std::string_view /*control*/) const {
    return false;
}

std::span<const shown::DialoguePicture> WarConsole::pictures() const {
    return {};
}

shown::DialogueScroll WarConsole::scroll() const {
    return {};
}

void WarConsole::scroll_to(int32_t /*position*/) {
}

std::span<const shown::DialogueList> WarConsole::lists() const {
    if (!state_->open)
        return {};
    State& s = *state_;
    s.lists.resize(kOwnLists);
    s.fill_lists();
    std::ranges::copy(s.battles->lists(), std::back_inserter(s.lists));
    std::ranges::copy(s.gatherings->lists(), std::back_inserter(s.lists));
    // A house's list has the name of the locator's, which it covers.
    for (const shown::DialogueList& list : s.houses->lists()) {
        std::erase_if(s.lists, [&](const auto& under) { return under.control == list.control; });
        s.lists.push_back(list);
    }
    return s.lists;
}

shown::DialogueWindow WarConsole::window() const {
    if (!state_->open)
        return {};
    static constexpr std::string_view windows[] = {
        kPeopleScreen, kGatheringScreen, kFinderScreen, kBattlesScreen
    };
    static constexpr std::string_view crusades_windows[] = {
        kMetaPeopleScreen, kMetaGatheringScreen, kMetaFinderScreen, kMetaBattlesScreen
    };
    const auto tab = static_cast<std::size_t>(state_->tab);
    return {state_->console_screen(), state_->crusades ? crusades_windows[tab] : windows[tab]};
}

bool WarConsole::leaves() {
    return std::exchange(state_->leaving, false);
}

void WarConsole::set_crusades(bool crusades) {
    state_->crusades = crusades;
}

bool WarConsole::takes_crusades() {
    return std::exchange(state_->crusades_wanted, false);
}

std::optional<kingdoms_ui_screens_by_nni::ContentsKind> WarConsole::takes_contents() {
    return std::exchange(state_->contents_wanted, std::nullopt);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_war
