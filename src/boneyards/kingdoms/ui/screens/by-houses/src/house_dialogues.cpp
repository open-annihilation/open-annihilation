// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each house screen shows and what its controls do. A console keeps its
// house while a menu, the dialogue for everyone who waits or one for the
// house's texts lies over it.

#include "oa/boneyards/kingdoms_ui_screens_by_houses.hpp"

#include "crest.hpp"
#include "houses.hpp"
#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_houses {
namespace {

using formats::gui::Widget;
namespace panels = oa::kingdoms::ui::gui::panel;
namespace profiles = oa::boneyards::kingdoms_ui_screens_by_profile;
namespace shown = oa::kingdoms::ui::screens_multiplayer;

constexpr std::string_view kHonourConsole = "byhouseconsole_honor";
constexpr std::string_view kTerrorConsole = "byhouseconsole_terror";
constexpr std::string_view kNonMember = "byhousenonmember";
constexpr std::string_view kEveryone = "byacceptorrejectalldialogue";
constexpr std::string_view kCrest = "byhcrestdialogue";
constexpr std::string_view kCreate1 = "byhcreate1dialogue";
constexpr std::string_view kCreate2 = "byhcreate2dialogue";
constexpr std::string_view kMenu2 = "rc2line";
constexpr std::string_view kMenu3 = "rc3line";
constexpr std::string_view kScreens[] = {
    kHonourConsole,
    kTerrorConsole,
    kNonMember,
    kEveryone,
    kCrest,
    kCreate1,
    kCreate2,
    kMenu2,
    kMenu3
};

constexpr int32_t kHonour = 1;
constexpr int32_t kTerror = 2;
/// The team of a player who waits for a house to take them in.
constexpr uint32_t kPendingTeam = 0x3000000;
/// The rank above which a player may create a house.
constexpr int32_t kCreatorRank = 3;

constexpr std::string_view kOverviewPage = "boneyards/Profile/TAK_HouseO.htm";
constexpr std::string_view kAchievementsPage = "boneyards/Profile/TAK_HouseA.htm";
constexpr std::string_view kMemberPage = "boneyards/Profile/Personal.htm";
constexpr profiles::PageView kPageView{"HTML_LEFT", "HTML_RIGHT", 301, 239};
constexpr std::string_view kPageSlider = "HTMLSlider";

constexpr std::string_view kList = "List";
constexpr std::string_view kOfficerFont = "B_Times New Roman (100).gaf";
constexpr shown::DialogueColour kLeaderColour{0xb4, 0x9f, 0xef};
constexpr shown::DialogueColour kChampionColour{0xef, 0x9f, 0xa3};
/// The shades of the row chosen and of the member the player follows.
constexpr shown::DialogueColour kChosenRow{190, 175, 90, 100};
constexpr shown::DialogueColour kFealtyRow{50, 50, 50, 150};
constexpr std::string_view kRankFile = "bymetaplayer/BYMetaPlayer.tsf";
constexpr std::string_view kRankSequence = "BYPlayerMetaRankIcons";

/// States of a button in the screen files.
constexpr int32_t kDisabled = 0;
constexpr int32_t kPressed = 1;
constexpr int32_t kRaised = 2;

/// Faces of a check box.
constexpr int32_t kClear = 3;
constexpr int32_t kTicked = 4;

using kingdoms_crusades::Crest;

/// One part of a new house's crest: its slider, the box that locks it, the
/// line that counts it, and where the crest holds it.
struct CrestPart {
    std::string_view slider{};
    std::string_view lock{};
    std::string_view count{};
    int32_t Crest::* value{};
};

constexpr CrestPart kCrestParts[] = {
    {"IconSlider", "IconLock", "IconValue", &Crest::icon},
    {"IconColorSlider", "IColorLock", "IconColorValue", &Crest::icon_colour},
    {"ShieldSlider", "ShieldLock", "ShieldValue", &Crest::shape},
    {"ShieldColor1Slider", "PSColorLock", "ShieldColor1Value", &Crest::primary},
    {"ShieldColor2Slider", "SSColorLock", "ShieldColor2Value", &Crest::secondary},
};
/// The last value of each of the crest's colours.
constexpr int32_t kLastCrestColour = 14;
/// Crests the server finds stop below this number.
constexpr uint32_t kFoundCrestLimit = 0x1000000;

/// The controls of the five shields, four pieces each: two halves and the two
/// rows under them.
constexpr std::string_view kShieldPieces[] = {
    "00", "01", "02", "03", "10", "11", "12", "13", "20", "21",
    "22", "23", "30", "31", "32", "33", "40", "41", "42", "43",
};
constexpr std::size_t kPiecesPerShield = 4;
constexpr int32_t kMiddleShield = 2;
constexpr int32_t kPieceWidth = kingdoms_crusades::kCrestWidth / 2;
constexpr int32_t kUpperRows = 32;

/// An entry that takes one of a house's texts.
struct HouseEntry {
    std::string_view control{};
    std::string_view field{}; ///< the text's name in the house's own fields
    std::size_t limit{};
};

constexpr HouseEntry kHouseEntries[] = {
    {"HName", "", 25},
    {"Creed", "creed", 100},
    {"OotD", "orders", 255},
    {"HDesc", "house_desc", 255},
    {"ContactInfo", "contact_info", 255},
};

/// A caption that breaks its words over as many lines as they need.
constexpr int32_t kWrapped = 0x10;

/// The console's pages.
enum class Page : uint8_t { overview, members, online, pending };

constexpr const char* kPageButtons[] = {"Overview", "Members", "Online", "Pending"};

/// One row of the console's list.
struct Row {
    std::string text{};
    uint32_t user_id{}; ///< 0 for a row that is no member
    int32_t rank_icon{};
    uint32_t office{}; ///< the member_status bit of the office the row shows
};

enum class MenuChoice : uint8_t { view, page, fealty, boot, champion, accept, reject };

struct MenuLine {
    const char* text{};
    MenuChoice choice{};
};

/// A member's menu, and where it was asked for.
struct Menu {
    std::vector<MenuLine> lines{};
    uint32_t user_id{};
    std::string name{};
    int32_t x{}, y{};
};

/// The house a console shows.
struct House {
    uint32_t id{};
    std::string name{};
    uint32_t fealty{};             ///< the member the player follows
    profiles::PageFields fields{}; ///< what the house's pages name
    std::vector<HouseMember> members{}, arriving{};
    bool loading{}; ///< the members have been asked for and are not all here
    int32_t achievements{};

    /// Tells whether the player, whose row is first, leads the house.
    [[nodiscard]] bool led() const {
        return !members.empty() && (members.front().status & member_status::leader) != 0;
    }
};

/// A question or a sentence, and the action Ok sends.
struct Notice {
    shown::DialogueNotice notice{};
    std::optional<MemberAction> action{};
    uint32_t user_id{};
};

/// Tells whether a radio button is the one chosen.
bool is_chosen(Widget& panel, std::string_view name) {
    const Widget* button = panels::find(panel, name);
    return button != nullptr && button->state == kPressed;
}

} // namespace

struct HouseDialogues::State {
    std::optional<BoneyardsService> service{};
    std::optional<uint32_t> player{};
    std::vector<std::string_view> open{};
    std::vector<Notice> notices{};
    Notice answered{}; ///< the notice taken last
    bool leaving{};
    bool map_wanted{};
    /// The console of pages the player asked for.
    std::optional<kingdoms_ui_screens_by_nni::ContentsKind> contents_wanted{};

    /// The player, as their own profile says.
    bool entering{};
    bool waits{}; ///< a house has yet to take the player in
    bool may_create{};
    int32_t side{};

    House house{};
    Page page{};
    std::vector<Row> rows{};
    int32_t chosen{-1};
    uint32_t viewing{}; ///< the member whose profile has been asked for
    /// Each member asked for, passed with the request so that its answer names them.
    std::map<uint32_t, State*> asked{};
    profiles::PageFields member_fields{};
    profiles::ProfilePage html{kOverviewPage, kPageView};
    bool shows_member{}; ///< the page is a member's and not the house's
    bool console_changed{}, page_changed{}, page_moved{};
    std::vector<shown::DialogueRow> list_rows{};
    std::array<shown::DialogueList, 1> list{{{kList, shown::DialogueRows::people}}};

    Menu menu{};

    // The crest of a new house. Its values are those of the panel's sliders.
    const kingdoms_crusades::CrestPictures* crests{};
    bool creating{};              ///< the server has yet to answer the house asked for
    std::optional<Crest> found{}; ///< a crest the server found, not yet on the sliders
    bool crest_changed{};
    std::array<std::vector<uint16_t>, std::size(kShieldPieces)> shield_samples{};
    std::array<shown::DialoguePicture, std::size(kShieldPieces)> shields{};

    uint32_t written{};   ///< the house whose texts the player writes
    bool written_first{}; ///< that house has just been created

    [[nodiscard]] bool is_open(std::string_view screen) const {
        return std::ranges::find(open, screen) != open.end();
    }

    [[nodiscard]] bool console_open() const {
        return is_open(kHonourConsole) || is_open(kTerrorConsole);
    }

    [[nodiscard]] bool console_in_front() const {
        return !open.empty() && (open.back() == kHonourConsole || open.back() == kTerrorConsole);
    }

    void close(std::string_view screen) { std::erase(open, screen); }

    void tell(std::string text) { notices.push_back({{std::move(text), false}}); }

    void not_here(const char* what) { tell(std::string(what) + " not in this build."); }

    // ---- The console ----

    /// Opens a house's console and asks for everything on it.
    void open_console(uint32_t house_id, int32_t side) {
        open.clear();
        house = {};
        house.id = house_id;
        house.loading = true;
        house.fields["ladder_subid"] = std::to_string(side);
        open.push_back(side == kHonour ? kHonourConsole : kTerrorConsole);
        show_page(Page::overview);
        service->house_info_req(service->user, "core_info", house_id);
        service->house_info_req(service->user, "overview", house_id);
        service->house_info_req(service->user, "members", house_id);
        service->house_info_req(service->user, "history", house_id);
    }

    /// Asks for the members again, after one of them has changed.
    void ask_members() {
        house.arriving.clear();
        house.loading = true;
        service->house_info_req(service->user, "members", house.id);
    }

    /// Adds a row for each member with every bit of `needed`, those who hold an office first.
    void add_members(uint32_t needed) {
        constexpr uint32_t officers = member_status::leader | member_status::champion;
        for (const uint32_t office : {member_status::leader, member_status::champion, 0U})
            for (const HouseMember& member : house.members) {
                const bool belongs =
                    office != 0 ? (member.status & office) != 0 : (member.status & officers) == 0;
                if (belongs && (member.status & needed) == needed)
                    rows.push_back({member.name, member.user_id, member.rank_icon, office});
            }
    }

    /// Turns the console to a page, with nobody chosen on it.
    void show_page(Page wanted) {
        page = wanted;
        chosen = -1;
        viewing = 0;
        rows.clear();
        console_changed = true;
        switch (page) {
        case Page::overview:
            rows.push_back({"Overview" + house.name});
            rows.push_back({"Achievements"});
            choose_part(0);
            break;
        case Page::members:
            add_members(0);
            break;
        case Page::online:
            add_members(member_status::online);
            break;
        case Page::pending:
            for (const HouseMember& member : house.members)
                if ((member.status & member_status::pending) != 0)
                    rows.push_back({member.name, member.user_id, member.rank_icon});
            break;
        }
    }

    /// Shows the house's overview or its achievements.
    void choose_part(int32_t row) {
        chosen = row;
        shows_member = false;
        html.set_file(row == 1 ? kAchievementsPage : kOverviewPage);
        console_changed = page_changed = true;
    }

    /// Chooses a member and asks for the profile shown beside the list.
    void choose_member(int32_t row) {
        // Another member can be chosen once this one's profile has come.
        if (viewing != 0)
            return;
        chosen = row;
        viewing = rows[static_cast<std::size_t>(row)].user_id;
        shows_member = true;
        html.set_file(kMemberPage);
        member_fields.clear();
        console_changed = page_changed = true;
        service->request_profile(
            service->user,
            viewing,
            [](void* context, bool, const screens::ProfileFields* reply) {
                const auto& [user_id, state] = *static_cast<decltype(asked)::value_type*>(context);
                // Another page has been turned to since, or another member chosen.
                if (state->viewing != user_id)
                    return;
                state->viewing = 0;
                profiles::add_profile_fields(*reply, state->member_fields);
                state->page_changed = true;
            },
            nullptr,
            &*asked.emplace(viewing, this).first
        );
    }

    /// Chooses a row of the page showing.
    void choose_row(int32_t row) {
        if (house.loading || row < 0 || static_cast<std::size_t>(row) >= rows.size())
            return;
        if (page == Page::overview)
            choose_part(row);
        else
            choose_member(row);
    }

    void drop_choice() {
        chosen = -1;
        console_changed = true;
    }

    /// Asks the player before an action is sent. The choice in the list is dropped.
    void ask(MemberAction action, uint32_t user_id, const std::string& name) {
        notices.push_back({{member_question(action, name), true}, action, user_id});
        drop_choice();
    }

    void send(MemberAction action, uint32_t user_id, uint32_t house_id) {
        service->set_house_member_info(
            service->user, member_action_type(action), user_id, house_id
        );
    }

    /// Does what the button under the list says on this page.
    void act() {
        if (house.loading)
            return;
        switch (page) {
        case Page::overview:
            if (house.led())
                open_texts(kCreate1, house.id, false);
            break;
        case Page::members:
            if (chosen < 0)
                break;
            if (const Row& row = rows[static_cast<std::size_t>(chosen)]; house.led())
                ask(MemberAction::boot, row.user_id, row.text);
            else
                drop_choice();
            break;
        case Page::online:
            // It pages the whole house, whoever is chosen.
            not_here("Paging a house is");
            break;
        case Page::pending:
            open.push_back(kEveryone);
            break;
        }
    }

    /// Accepts or rejects everyone who waits, each with a request of their own.
    void settle_pending(MemberAction action) {
        for (const HouseMember& member : house.members)
            if ((member.status & member_status::pending) != 0)
                send(action, member.user_id, house.id);
        drop_choice();
    }

    /// Opens the menu of the member under the pointer.
    void open_menu(const shown::DialogueRowPress& pressed) {
        constexpr MenuLine view{"View Profile", MenuChoice::view};
        constexpr MenuLine page_member{"Page Member", MenuChoice::page};
        constexpr MenuLine champion{"Set Champion", MenuChoice::champion};
        constexpr MenuLine boot{"Boot Member", MenuChoice::boot};
        constexpr MenuLine fealty{"Pledge Fealty", MenuChoice::fealty};
        constexpr MenuLine accept{"Accept User", MenuChoice::accept};
        constexpr MenuLine reject{"Reject User", MenuChoice::reject};
        if (house.loading || page == Page::overview ||
            static_cast<std::size_t>(pressed.row) >= rows.size())
            return;
        const Row& member = rows[static_cast<std::size_t>(pressed.row)];
        const bool led = house.led();
        std::vector<MenuLine> lines;
        if (page == Page::pending) {
            if (!led)
                return;
            lines = {accept, reject};
        } else if (page == Page::online)
            lines = {view, page_member, led ? boot : fealty};
        else if (led)
            lines = {view, member.office == 0 ? champion : page_member, boot};
        else
            lines = {view, fealty};
        chosen = pressed.row;
        console_changed = true;
        open.push_back(lines.size() == 2 ? kMenu2 : kMenu3);
        menu = {std::move(lines), member.user_id, member.text, pressed.x, pressed.y};
    }

    void close_menu() {
        close(kMenu2);
        close(kMenu3);
    }

    void fill_menu(Widget& panel) const {
        std::vector<std::string> words;
        for (const MenuLine& line : menu.lines)
            words.emplace_back(line.text);
        panels::fill_menu(panel, menu.x, menu.y, words);
    }

    void press_menu(std::string_view name) {
        for (std::size_t line = 0; line < menu.lines.size(); ++line)
            if (name == std::to_string(line + 1)) {
                close_menu();
                choose_line(menu.lines[line].choice);
                return;
            }
    }

    void choose_line(MenuChoice choice) {
        switch (choice) {
        case MenuChoice::view:
            choose_row(chosen);
            break;
        case MenuChoice::page:
            not_here("Paging a member is");
            break;
        case MenuChoice::fealty:
            drop_choice();
            break;
        case MenuChoice::boot:
            ask(MemberAction::boot, menu.user_id, menu.name);
            break;
        case MenuChoice::champion:
            ask(MemberAction::champion, menu.user_id, menu.name);
            break;
        case MenuChoice::accept:
            ask(MemberAction::accept, menu.user_id, menu.name);
            break;
        case MenuChoice::reject:
            ask(MemberAction::reject, menu.user_id, menu.name);
            break;
        }
    }

    /// Makes the list's rows as the game's own people list draws them.
    void fill_list() {
        list_rows.clear();
        for (const Row& row : rows) {
            shown::DialogueRow made;
            made.text = row.text;
            if (row.user_id != 0)
                made.before = {kRankFile, kRankSequence, row.rank_icon};
            if (row.office != 0) {
                made.font = kOfficerFont;
                made.colour = row.office == member_status::leader ? kLeaderColour : kChampionColour;
            }
            if (static_cast<int32_t>(list_rows.size()) == chosen)
                made.shade = kChosenRow;
            if (row.user_id != 0 && row.user_id == house.fealty)
                made.second_shade = kFealtyRow;
            list_rows.push_back(std::move(made));
        }
        list.front().rows = list_rows;
        list.front().selected = chosen;
        ++list.front().revision;
    }

    /// Dresses the button under the list for the page.
    void dress_action(Widget& panel) const {
        constexpr struct {
            std::string_view picture;
            std::string_view leader;
            std::string_view member;
        } faces[] = {
            {"ActionEditHouseButton", "Change Orders", "Leave House"},
            {"ActionBootButton", "Boot House Member", "Pledge Fealty"},
            {"ActionPageButton", "Page House Members", "Page House Members"},
            {"ActionPendingButton", "Accept/Reject All", "Accept/Reject Person"},
        };

        Widget* button = panels::find(panel, "ActionButton");
        if (button == nullptr)
            return;
        const auto& dress = faces[static_cast<std::size_t>(page)];
        const auto name = [](std::string_view text) {
            return formats::gui::TextSpan{static_cast<int32_t>(text.size()), std::string(text)};
        };
        for (auto& picture : button->frames)
            picture.sequence = name(dress.picture);
        button->help.text = name(house.led() ? dress.leader : dress.member);
        button->state = page == Page::pending && !house.led() ? kDisabled : kRaised;
    }

    /// Shows what changed on the console, whether it is in front or under a menu.
    bool refresh_console(Widget& panel) {
        if (!std::exchange(console_changed, false))
            return false;
        if (!house.name.empty())
            panels::recaption(panel, "HouseName", house.name);
        dress_action(panel);
        fill_list();
        return true;
    }

    bool refresh_page(const oa::AssetStore& files) {
        const bool moved = std::exchange(page_moved, false);
        if (!std::exchange(page_changed, false))
            return moved;
        html.load(files, shows_member ? member_fields : house.fields);
        return true;
    }

    void press_console(std::string_view name) {
        for (std::size_t at = 0; at < std::size(kPageButtons); ++at)
            if (name == kPageButtons[at] && page != static_cast<Page>(at))
                show_page(static_cast<Page>(at));
        if (name == "ActionButton")
            act();
        else if (name == "WarRoom")
            open.clear();
        else if (name == "Back" || name == "Metagame") {
            open.clear();
            leaving = name == "Back";
            map_wanted = name == "Metagame";
        } else if (name == "News" || name == "Help") {
            open.clear();
            contents_wanted = name == "News" ? kingdoms_ui_screens_by_nni::ContentsKind::news
                                             : kingdoms_ui_screens_by_nni::ContentsKind::help;
        }
    }

    // ---- The dialogues of one choice ----

    void open_non_member(Widget& panel) const {
        if (Widget* message = panels::find(panel, "Message"))
            panels::caption(*message, membership_message(waits, may_create), kWrapped);
        if (!may_create) {
            panels::hide(panel, "CreateH");
            panels::hide(panel, "SCreateH");
        }
        const char* first = may_create ? "CreateH" : "ChatRoom";
        if (waits)
            first = may_create ? "ChatRoom" : "NewsNInfo";
        panels::choose_radio(panel, first);
    }

    void press_non_member(Widget& panel, std::string_view name) {
        if (name != "Ok" && name != "Cancel")
            return;
        close(kNonMember);
        if (name == "Cancel")
            return;
        // The chat rooms are the War Room this dialogue lies over.
        if (is_chosen(panel, "CreateH"))
            open_crest();
        else if (is_chosen(panel, "NewsNInfo"))
            contents_wanted = kingdoms_ui_screens_by_nni::ContentsKind::news;
        else if (is_chosen(panel, "Help"))
            contents_wanted = kingdoms_ui_screens_by_nni::ContentsKind::help;
    }

    // ---- The crest of a new house ----

    /// Opens the dialogue for a new house with nothing chosen in it.
    void open_crest() {
        creating = false;
        found.reset();
        open.push_back(kCrest);
    }

    /// Returns the last value of each part of a crest.
    [[nodiscard]] Crest last_crest() const {
        const auto last = [](const kingdoms_crusades::CrestSheet& sheet) {
            return std::max(0, static_cast<int32_t>(sheet.frames.size()) - 1);
        };
        if (crests == nullptr)
            return {};
        return {
            0,
            last(crests->icons),
            kLastCrestColour,
            last(crests->primary),
            kLastCrestColour,
            kLastCrestColour
        };
    }

    /// Returns the crest the sliders stand at.
    [[nodiscard]] static Crest crest_of(Widget& panel) {
        Crest crest;
        for (const CrestPart& part : kCrestParts)
            if (const Widget* slider = panels::find(panel, part.slider))
                crest.*part.value = slider->value;
        return crest;
    }

    /// Moves a slider of the crest and leaves it grey when it is.
    void place_part(Widget& panel, const CrestPart& part, int32_t value) const {
        const Widget* slider = panels::find(panel, part.slider);
        panels::place_slider(
            panel,
            last_crest().*part.value,
            value,
            part.slider,
            slider != nullptr && slider->state != kDisabled
        );
    }

    /// Paints the five shields and counts each part.
    void fill_crest(Widget& panel) {
        const Crest crest = crest_of(panel);
        const Crest last = last_crest();
        for (const CrestPart& part : kCrestParts)
            panels::recaption(
                panel,
                part.count,
                std::to_string(crest.*part.value + 1) + "/" + std::to_string(last.*part.value + 1)
            );
        crest_changed = true;
        if (crests == nullptr)
            return;
        for (std::size_t at = 0; at < std::size(kShieldPieces); at += kPiecesPerShield) {
            const int32_t place = static_cast<int32_t>(at / kPiecesPerShield) - kMiddleShield;
            Crest drawn;
            for (const CrestPart& part : kCrestParts)
                drawn.*part.value = crest_shown(crest.*part.value, last.*part.value, place);
            cut_shield(kingdoms_crusades::paint_crest(*crests, drawn), at);
        }
    }

    /// Cuts a painted crest in the four pieces of its shield.
    /// @param crest the painted crest
    /// @param at the shield's first piece
    void cut_shield(const kingdoms_crusades::ColourPicture& crest, std::size_t at) {
        for (std::size_t piece = 0; piece < kPiecesPerShield; ++piece) {
            const int32_t left = piece % 2 == 0 ? 0 : kPieceWidth;
            const int32_t top = piece < 2 ? 0 : kUpperRows;
            const int32_t rows = piece < 2 ? kUpperRows : crest.height - kUpperRows;
            auto& samples = shield_samples[at + piece];
            samples.clear();
            for (int32_t row = top; row < top + rows; ++row) {
                const auto from = crest.pixels.begin() + row * crest.width + left;
                samples.insert(samples.end(), from, from + kPieceWidth);
            }
            shields[at + piece] = {kShieldPieces[at + piece], kPieceWidth, rows, samples};
        }
    }

    /// Lets Ok be pressed once the house has a name and no answer is awaited.
    bool dress_crest_ok(Widget& panel) const {
        const bool ready = !creating && !panels::typed(panel, "HName").empty();
        return panels::set_face(panel, "OK", ready ? kRaised : kDisabled);
    }

    void fill_new_crest(Widget& panel) {
        for (const CrestPart& part : kCrestParts)
            panels::place_slider(panel, last_crest().*part.value, 0, part.slider);
        // The file numbers the pieces of each shield. Their pictures take the numbers' place.
        for (const std::string_view piece : kShieldPieces)
            panels::recaption(panel, piece, "");
        fill_crest(panel);
        dress_crest_ok(panel);
    }

    /// Shows what the server found and what the player typed.
    ///
    /// @quirk A crest the server found moves the sliders and is the one sent,
    /// but the shields and the counts change only with the next move.
    bool refresh_crest(Widget& panel) {
        const bool moved = found.has_value();
        if (const auto crest = std::exchange(found, std::nullopt))
            for (const CrestPart& part : kCrestParts)
                place_part(panel, part, std::min((*crest).*part.value, last_crest().*part.value));
        const bool dressed = dress_crest_ok(panel);
        return std::exchange(crest_changed, false) || moved || dressed;
    }

    /// Turns every part that is not locked to what a shield shows, which the
    /// middle shield then shows.
    /// @param place the shield's place from the middle one, -2 to 2
    void step_crest(Widget& panel, int32_t place) {
        const Crest crest = crest_of(panel);
        const Crest last = last_crest();
        for (const CrestPart& part : kCrestParts) {
            const Widget* lock = panels::find(panel, part.lock);
            const int32_t end = last.*part.value;
            if (end > 0 && lock != nullptr && lock->state != kTicked)
                place_part(panel, part, end - crest_shown(crest.*part.value, end, place));
        }
        fill_crest(panel);
    }

    void press_shield(Widget& panel, int32_t x, int32_t y) {
        const Widget* piece = panels::control_at(panel, x, y);
        if (piece == nullptr)
            return;
        const auto* found_piece = std::ranges::find(kShieldPieces, piece->name.text);
        if (found_piece == std::end(kShieldPieces))
            return;
        const auto shield =
            static_cast<std::size_t>(found_piece - std::begin(kShieldPieces)) / kPiecesPerShield;
        step_crest(panel, static_cast<int32_t>(shield) - kMiddleShield);
    }

    void press_crest(Widget& panel, std::string_view name) {
        const Crest crest = crest_of(panel);
        if (name == "Previous")
            step_crest(panel, 1);
        else if (name == "Next")
            step_crest(panel, -1);
        else if (name == "Cancel")
            close(kCrest);
        else if (name == "Submit") {
            // The sliders of the boxes cleared here stay grey.
            for (const CrestPart& part : kCrestParts)
                panels::set_face(panel, part.lock, kClear);
            service->find_house_default_crest(service->user, pack_crest(crest));
        } else if (name == "OK")
            create_house(panel, crest);
        const auto* part = std::ranges::find(kCrestParts, name, &CrestPart::lock);
        if (part == std::end(kCrestParts))
            return;
        const Widget* lock = panels::find(panel, part->lock);
        panels::place_slider(
            panel,
            last_crest().*part->value,
            crest.*part->value,
            part->slider,
            lock == nullptr || lock->state != kTicked
        );
    }

    /// Asks for the house. The game refuses the first crest itself.
    void create_house(Widget& panel, const Crest& crest) {
        constexpr int32_t crest_taken = -1;
        const uint32_t number = pack_crest(crest);
        if (number == 0) {
            tell(creation_failure(crest_taken));
            return;
        }
        creating = true;
        dress_crest_ok(panel);
        service->create_house(service->user, panels::typed(panel, "HName").c_str(), number, side);
    }

    // ---- The texts of a house ----

    /// Opens one of the two dialogues for a house's texts.
    void open_texts(std::string_view screen, uint32_t house_id, bool first) {
        written = house_id;
        written_first = first;
        open.push_back(screen);
    }

    /// Writes the texts the house has in the entries for them.
    void fill_texts(Widget& panel) const {
        if (written_first)
            return;
        for (const HouseEntry& entry : kHouseEntries) {
            Widget* edit = panels::find(panel, entry.control);
            const auto text = house.fields.find(std::string(entry.field));
            if (edit != nullptr && text != house.fields.end())
                edit->edit_text = {static_cast<int32_t>(text->second.size()), text->second};
        }
    }

    /// Goes on from one of the dialogues for a house's texts.
    void press_texts(Widget& panel, std::string_view screen, std::string_view name) {
        if (name != "OK" && name != "Cancel")
            return;
        close(screen);
        const bool first = screen == kCreate1;
        if (name == "OK") {
            send_texts(panel);
            if (first)
                open_texts(kCreate2, written, written_first);
            else if (written_first)
                open_console(written, side);
        } else if (written_first && first)
            open_crest();
        else if (written_first)
            open_texts(kCreate1, written, true);
    }

    /// Sends the texts of a panel's entries, and asks for those of the open
    /// console's house again.
    void send_texts(Widget& panel) {
        const auto text = [&](std::string_view control) { return panels::typed(panel, control); };
        service->set_house_info(
            service->user,
            written,
            text("OotD").c_str(),
            text("Creed").c_str(),
            text("ContactInfo").c_str(),
            text("HDesc").c_str()
        );
        if (written_first)
            return;
        for (const HouseEntry& entry : kHouseEntries)
            if (panels::find(panel, entry.control) != nullptr)
                house.fields[std::string(entry.field)] = text(entry.control);
        show_house_again();
        service->house_info_req(service->user, "overview", house.id);
    }

    // ---- Everyone who waits ----

    void press_everyone(Widget& panel, std::string_view name) {
        if (name != "Ok" && name != "Cancel")
            return;
        close(kEveryone);
        if (name == "Ok")
            settle_pending(is_chosen(panel, "Honor") ? MemberAction::accept : MemberAction::reject);
    }

    // ---- What the server answers ----

    void take(const HouseReply& reply) {
        const std::string_view command = reply.command;
        if (command == "house_created_conf")
            take_created(reply);
        else if (command == "house_found")
            take_found(reply);
        else if (command == "house_info_set_conf")
            take_texts_set(reply);
        else if (console_open())
            take_house(command, reply);
    }

    /// Goes on to the new house's texts, or tells why there is none.
    void take_created(const HouseReply& reply) {
        if (!is_open(kCrest))
            return;
        creating = false;
        if (const uint32_t house_id = reply_id(reply, "house_id"); house_id != 0) {
            open.clear();
            open_texts(kCreate1, house_id, true);
        } else
            tell(creation_failure(reply_number(reply, "result")));
    }

    /// Takes the default crest closest to the player's.
    ///
    /// @quirk Any crest with a second shield colour but the first counts as none.
    void take_found(const HouseReply& reply) {
        if (!is_open(kCrest))
            return;
        const uint32_t number = reply_id(reply, "house_id");
        if (number != 0 && number < kFoundCrestLimit)
            found = kingdoms_crusades::crest_from_number(number);
        else
            tell("Could not find a valid default house");
    }

    /// Tells that the house's texts were not taken, as an answer without a result does.
    void take_texts_set(const HouseReply& reply) {
        if (reply_text(reply, "result") == nullptr || reply_number(reply, "result") != 0)
            tell(
                "Warning: House info could not be set. Please try to set this information again "
                "later."
            );
    }

    /// Takes an answer about the console's house.
    void take_house(std::string_view command, const HouseReply& reply) {
        if (command == "house_member_info_set_conf") {
            if (reply_number(reply, "result") == 0)
                tell(member_failure(reply_text(reply, "type")));
            else
                ask_members();
        } else if (command == "house_core") {
            if (const char* name = reply_text(reply, "name"))
                house.name = name;
            house.fealty = reply_id(reply, "fealty_uid");
            take_fields(reply);
            rename_overview();
        } else if (command == "house_overview")
            take_fields(reply);
        else if (command == "house_history") {
            if (const char* description = reply_text(reply, "description")) {
                house.fields["ach" + std::to_string(++house.achievements)] = description;
                show_house_again();
            }
        } else if (command == "house_members") {
            read_members(reply, house.arriving);
            if (reply_number(reply, "last") != 0)
                take_members();
        }
    }

    void take_fields(const HouseReply& reply) {
        for (std::size_t at = 0; at < reply.field_count; ++at)
            house.fields[reply.fields[at].key] = reply.fields[at].value;
        console_changed = true;
        show_house_again();
    }

    /// Puts the house's name on the first row of its overview.
    void rename_overview() {
        if (page == Page::overview)
            rows.front().text = "Overview" + house.name;
    }

    /// Reads the house's page again, unless a member's lies beside the list.
    void show_house_again() { page_changed = page_changed || !shows_member; }

    void take_members() {
        house.members = std::exchange(house.arriving, {});
        house.loading = false;
        // The player's own row stands first.
        const auto own = std::ranges::find(house.members, *player, &HouseMember::user_id);
        if (own != house.members.end())
            std::rotate(house.members.begin(), own, own + 1);
        for (const HouseMember& member : house.members) {
            if ((member.status & member_status::leader) != 0)
                house.fields["house_leader"] = member.name;
            if ((member.status & member_status::champion) != 0)
                house.fields["house_champion_s"] =
                    member.name + " has been awarded the honor of House Champion.";
        }
        // The menu named a member of the list before.
        close_menu();
        show_page(page);
    }
};

HouseDialogues::HouseDialogues() : state_(std::make_unique<State>()) {
}

HouseDialogues::~HouseDialogues() = default;

void HouseDialogues::set_font_folder(std::string folder) {
    state_->html.set_font_folder(std::move(folder));
}

void HouseDialogues::set_crests(const kingdoms_crusades::CrestPictures* pictures) {
    state_->crests = pictures;
}

void HouseDialogues::bind(const BoneyardsService* service) {
    State& s = *state_;
    s.open.clear();
    s.notices.clear();
    s.answered = {};
    s.house = {};
    s.entering = s.leaving = s.map_wanted = false;
    s.contents_wanted.reset();
    s.viewing = 0;
    s.player.reset();
    s.service.reset();
    if (service != nullptr)
        s.service = *service;
}

void HouseDialogues::set_player(uint32_t user_id) {
    state_->player = user_id;
}

bool HouseDialogues::enter() {
    State& s = *state_;
    if (!s.service || !s.player)
        return false;
    s.entering = true;
    s.service->request_profile(
        s.service->user,
        *s.player,
        [](void* context, bool, const screens::ProfileFields* reply) {
            State& owner = *static_cast<State*>(context);
            if (!std::exchange(owner.entering, false))
                return;
            const profiles::Standing standing = profiles::read_standing(*reply);
            if (!standing.house)
                return;
            owner.may_create = standing.rank > kCreatorRank;
            owner.waits = *standing.house == kPendingTeam;
            owner.side = standing.side == kHonour ? kHonour : kTerror;
            if (*standing.house != 0 && !owner.waits)
                owner.open_console(*standing.house, owner.side);
            else
                owner.open = {kNonMember};
        },
        nullptr,
        &s
    );
    return true;
}

void HouseDialogues::take(const HouseReply& reply) {
    state_->take(reply);
}

std::string HouseDialogues::invite_question(const std::string& name) {
    return member_question(MemberAction::invite, name);
}

void HouseDialogues::invite(uint32_t user_id, uint32_t house_id) {
    if (state_->service)
        state_->send(MemberAction::invite, user_id, house_id);
}

std::size_t HouseDialogues::member_count() const noexcept {
    return state_->house.members.size();
}

std::string HouseDialogues::leader_name() const {
    const auto& fields = state_->house.fields;
    const auto found = fields.find("house_leader");
    return found != fields.end() ? found->second : std::string{};
}

bool HouseDialogues::takes_map() {
    return std::exchange(state_->map_wanted, false);
}

std::optional<kingdoms_ui_screens_by_nni::ContentsKind> HouseDialogues::takes_contents() {
    return std::exchange(state_->contents_wanted, std::nullopt);
}

std::string_view HouseDialogues::screen() const {
    return state_->open.empty() ? std::string_view{} : state_->open.back();
}

bool HouseDialogues::holds(std::string_view screen) const {
    return std::ranges::find(kScreens, screen) == std::end(kScreens) || state_->is_open(screen);
}

void HouseDialogues::opened(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    const std::string_view screen = this->screen();
    if (s.console_in_front()) {
        panels::choose_radio(panel, kPageButtons[static_cast<std::size_t>(s.page)]);
        s.console_changed = s.page_changed = true;
        s.refresh_console(panel);
        s.refresh_page(files);
    } else if (screen == kNonMember)
        s.open_non_member(panel);
    else if (screen == kEveryone)
        panels::choose_radio(panel, "Honor");
    else if (screen == kCrest)
        s.fill_new_crest(panel);
    else if (screen == kCreate1 || screen == kCreate2)
        s.fill_texts(panel);
    else if (screen == kMenu2 || screen == kMenu3)
        s.fill_menu(panel);
}

bool HouseDialogues::refresh(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    if (screen() == kCrest)
        return s.refresh_crest(panel);
    if (!s.console_in_front())
        return false;
    const bool console = s.refresh_console(panel);
    return s.refresh_page(files) || console;
}

bool HouseDialogues::refresh_under(std::string_view screen, Widget& panel) {
    return (screen == kHonourConsole || screen == kTerrorConsole) && state_->refresh_console(panel);
}

void HouseDialogues::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    const std::string_view screen = this->screen();
    if (s.console_in_front())
        s.press_console(control);
    else if (screen == kNonMember)
        s.press_non_member(panel, control);
    else if (screen == kEveryone)
        s.press_everyone(panel, control);
    else if (screen == kCrest)
        s.press_crest(panel, control);
    else if (screen == kCreate1 || screen == kCreate2)
        s.press_texts(panel, screen, control);
    else if (screen == kMenu2 || screen == kMenu3)
        s.press_menu(control);
}

void HouseDialogues::dismiss() {
    if (!state_->open.empty())
        state_->open.pop_back();
}

shown::DialogueNotice HouseDialogues::take_notice() {
    State& s = *state_;
    if (s.notices.empty())
        return {};
    s.answered = std::move(s.notices.front());
    s.notices.erase(s.notices.begin());
    return s.answered.notice;
}

void HouseDialogues::agree() {
    State& s = *state_;
    const Notice answered = std::exchange(s.answered, {});
    if (s.service && answered.action)
        s.send(*answered.action, answered.user_id, s.house.id);
}

std::size_t HouseDialogues::text_limit(std::string_view control) const {
    const auto* entry = std::ranges::find(kHouseEntries, control, &HouseEntry::control);
    return entry != std::end(kHouseEntries) ? entry->limit : 0;
}

bool HouseDialogues::masked(std::string_view) const {
    return false;
}

std::span<const shown::DialoguePicture> HouseDialogues::pictures() const {
    if (state_->is_open(kCrest))
        return state_->shields;
    if (!state_->console_open())
        return {};
    return state_->html.pictures();
}

shown::DialogueScroll HouseDialogues::scroll() const {
    if (!state_->console_in_front())
        return {};
    return {kPageSlider, state_->html.last(), state_->html.position()};
}

void HouseDialogues::scroll_to(int32_t position) {
    state_->html.scroll_to(position);
    state_->page_moved = true;
}

void HouseDialogues::slid(Widget& panel, std::string_view /*slider*/, int32_t /*value*/) {
    if (screen() == kCrest)
        state_->fill_crest(panel);
}

std::span<const shown::DialogueList> HouseDialogues::lists() const {
    if (!state_->console_open())
        return {};
    return state_->list;
}

void HouseDialogues::choose(Widget& /*panel*/, std::string_view /*list*/, int32_t row) {
    state_->choose_row(row);
}

void HouseDialogues::press_row(
    Widget& /*panel*/, std::string_view /*list*/, const shown::DialogueRowPress& pressed
) {
    if (pressed.secondary)
        state_->open_menu(pressed);
    else
        state_->choose_row(pressed.row);
}

void HouseDialogues::pressed_away(Widget& panel, int32_t x, int32_t y, bool secondary) {
    if (screen() != kCrest)
        state_->close_menu();
    else if (!secondary)
        state_->press_shield(panel, x, y);
}

void HouseDialogues::pointed(Widget& panel, std::string_view control) {
    const std::string_view screen = this->screen();
    if (screen == kMenu2 || screen == kMenu3)
        panels::point_at_line(panel, control);
}

bool HouseDialogues::leaves() {
    return std::exchange(state_->leaving, false);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_houses
