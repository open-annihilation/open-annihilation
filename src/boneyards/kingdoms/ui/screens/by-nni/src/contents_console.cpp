// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The two consoles of pages. A list of headlines is an installed file or one
// the content server keeps, and so is each page. Installed files are read
// when the console is next drawn, fetched ones once they have come. Reading a
// list opens its first category and shows its first page.

#include "oa/boneyards/kingdoms_ui_screens_by_nni.hpp"

#include "standings.hpp"

#include "oa/boneyards/release.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/boneyards/screens/contents.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_nni {
namespace {

using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
namespace panels = oa::kingdoms::ui::gui::panel;
namespace profiles = kingdoms_ui_screens_by_profile;
namespace shown = oa::kingdoms::ui::screens_multiplayer;

constexpr std::string_view kNewsScreen = "bynniconsole";
constexpr std::string_view kHelpScreen = "byhelpconsole";
constexpr std::string_view kSearchScreen = "byladdersearchdialogue";

/// The consoles these ones open in place of. The map of Darien stays under them.
constexpr std::string_view kReplaced[] = {
    "bywarconsole",
    "bymetawarconsole",
    "byhouseconsole_honor",
    "byhouseconsole_terror",
    "byhousenonmember",
};

/// The lists, of which News and Information has the first three.
enum class Tab : uint8_t { news, ladders, profile, help };

/// What a list is called on its console, and where it is.
struct TabLook {
    std::string_view button{};  ///< the radio button that opens it
    const char* list{};         ///< the address of its headlines
    int32_t server{};           ///< the content server its addresses are on
    const char* action{};       ///< what the console's action button does
    std::string_view picture{}; ///< that button's pictures
    const char* sought{};       ///< what the search asks for
};

constexpr const char* kLaddersList = "./boneyards/Ladders/Ladders.def";
constexpr const char* kProfileList = "./boneyards/Profile/Profile.def";
/// The list of a player who has a side in the Crusades.
constexpr const char* kCrusadesProfileList = "./boneyards/Profile/MGProfile.def";

constexpr const char* kHelpList = "./boneyards/Help/Help.def";

constexpr TabLook kTabs[] = {
    {"News&Info",
     "#Remote#/boneyards/tak/news/news.def",
     kContentServerNews,
     "Search News",
     "ActionSearchButton",
     "News Article"},
    {"Ladders",
     kLaddersList,
     kContentServerLadders,
     "Search Ladders",
     "ActionSearchButton",
     "Player Name"},
    {"Profile", kProfileList, kContentServerNews, "Edit Profile", "ActionEditProfileButton", ""},
    {"", kHelpList, kContentServerNews, "Search", "", "Help Keyword"},
};

/// The first pages, shown until a list comes.
constexpr const char* kWaitingHere = "Waiting for contents list to load.";
constexpr const char* kWaitingThere = "Waiting for contents list to load from Internet.";
/// Shown in their place when no list, or no first page, can be had.
constexpr const char* kNoList = "The contents list could not be loaded.";
constexpr const char* kNoPage = "The page could not be loaded.";
constexpr const char* kTabPressed = "For details on a house, select it from the list.\nUse "
                                    "the filter button to narrow down your search.";

constexpr const char* kNewsPictures = "BYNewsConsole.gaf";
constexpr std::string_view kAction = "ActionButton";
constexpr std::string_view kWarRoomButton = "WarRoom";
constexpr std::string_view kMapButton = "Metagame";
constexpr std::string_view kQuickPlayButton = "Quickplay";
constexpr std::string_view kHouseButton = "House";

constexpr std::string_view kList = "List";
constexpr std::string_view kLeftPage = "HTML_LEFT";
constexpr std::string_view kRightPage = "HTML_RIGHT";
constexpr std::string_view kPageSlider = "HTMLSlider";
constexpr profiles::PageView kPageView{kLeftPage, kRightPage, 301, 239};
/// A trough press advances the whole three-row steps that fit in the window.
constexpr int32_t kPageStep = 79;

constexpr std::string_view kCategoryFont = "B_Times New Roman (100B).gaf";
constexpr std::string_view kHeadlineFont = "B_Times New Roman (100).gaf";
constexpr std::string_view kChosenFont = "Times New Roman (100).gaf";
/// The shade of the headline chosen.
constexpr oa::formats::gui::Colour kChosenShade{3, {190, 175, 90, 100}};

/// The search's entry, its caption, and the line of the ladder it searches.
constexpr std::string_view kSearchEntry = "Name";
constexpr std::string_view kSearchCaption = "EnterTCP/IPAddressOrLeaveBlankToSearch";
constexpr const char* kLadderFont = "Lombardic (CD).GAF";
constexpr int32_t kLadderX = 0x3c;
constexpr int32_t kLadderY = 0x1d;
constexpr int32_t kLadderWidth = 0x96;
constexpr int32_t kLadderHeight = 0x14;

/// States of a button in the screen files.
constexpr int32_t kDisabled = 0;
constexpr int32_t kRaised = 2;

constexpr std::size_t kAddressBytes = 0x400;
constexpr std::size_t kMostRows =
    screens::kMaxContentsCategories * (screens::kMaxContentsHeadlines + 1);

/// A file that has come: an installed one, or one the service has fetched.
struct Arrival {
    std::string address{}; ///< what it was asked for by
    std::string file{};    ///< where it was saved; empty for an installed one
    bool failed{};         ///< the fetch failed
};

/// Returns an installed file's path as the game's files name it.
std::string_view installed_path(std::string_view address) {
    while (address.starts_with("./") || address.starts_with(".\\"))
        address.remove_prefix(2);
    return address;
}

/// Deletes a file the service saved.
void discard(const Arrival& arrival) {
    std::error_code gone;
    if (!arrival.file.empty())
        std::filesystem::remove(oa::platform::path_from_utf8(arrival.file), gone);
}

/// Reads a list, a page or an index that has come; empty when it cannot be read.
std::string read_text(const Arrival& arrival, const oa::AssetStore& files) {
    std::string text;
    if (arrival.failed)
        return text;
    if (arrival.file.empty()) {
        // A list the service put in the player's folder takes precedence.
        std::vector<uint8_t> bytes;
        if (arrival.address == kLaddersList && rover_session_read_file(kLaddersList, &bytes))
            text.assign(bytes.begin(), bytes.end());
        else if (
            const char* const packed =
                oa::kingdoms::ui::language::file_text(installed_path(arrival.address));
            packed != nullptr && arrival.address == kHelpList
        )
            text = packed;
        else if (
            const auto found = files.read_if_present(
                installed_path(arrival.address), oa::LoosePolicy::prefer_loose
            )
        )
            text.assign(found->bytes.begin(), found->bytes.end());
    } else {
        std::ifstream in(oa::platform::path_from_utf8(arrival.file), std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), {});
    }
    // A text ends at its first null.
    return text.substr(0, text.find('\0'));
}

/// Returns the sentence about a player a ladder does not list. Its quotes are
/// written as the notices are; the name may hold any bytes.
std::string not_listed(const std::string& name) {
    constexpr const char* player = "{player}";
    char text[kAddressBytes];
    screens::ladder_not_listed_message(player, text, sizeof text);
    std::string sentence = text;
    const auto start = sentence.find('"');
    const auto end = sentence.rfind('"');
    if (start == std::string::npos || end == start)
        return worded(sentence, {{player, name}});
    sentence.replace(end, 1, "\u201d");
    sentence.replace(start, 1, "\u201c");
    return worded(sentence, {{player, name}});
}

/// Gives a button other pictures, one for each of its faces.
void show_pictures(Widget& panel, std::string_view name, const char* file, std::string_view art) {
    Widget* button = panels::find(panel, name);
    if (button == nullptr)
        return;
    for (std::size_t face = 0; face < button->frames.size(); ++face) {
        button->frames[face].gaf.text = file;
        button->frames[face].sequence.text = art;
        button->frames[face].frame = static_cast<int32_t>(face);
    }
}

void set_help(Widget& panel, std::string_view name, const char* text) {
    if (Widget* control = panels::find(panel, name))
        control->help.text.text = worded(text);
}

} // namespace

struct ContentsConsole::State {
    // ---- What lasts from one console to the next ----

    profiles::ProfilePage page{{}, kPageView};
    std::multiset<std::string> awaited{}; ///< the addresses the service is fetching
    uint32_t clock_ms{};

    // ---- The console open ----

    bool open{};
    bool crusades{};
    bool leaving{};
    BoneyardsService service{};
    SessionRecord record{};
    Tab tab{};
    ContentsRequest request{};
    std::vector<std::string> notices{};
    panels::WayOut way_out{};
    bool waiting{}; ///< a list, a page or an index is on its way

    std::deque<Arrival> arrivals{}; ///< not read yet
    std::string list_address{}, page_address{}, index_address{};
    std::string list_read{}, page_read{}; ///< the ones shown last
    std::map<std::string, std::string>
        pictures{}; ///< the names of pictures being fetched, by address

    std::unique_ptr<screens::Contents> contents = std::make_unique<screens::Contents>();
    std::vector<screens::ContentsRow> places{};
    std::vector<shown::DialogueRow> rows{};
    int32_t chosen{-1};
    shown::DialogueList list{
        .control = kList,
        .shape = shown::DialogueRows::pictured,
        .selected = -1,
    };
    bool page_changed{}, look_changed{};

    bool searching{};
    std::string ladder{};      ///< the ladder searched, over the search's entry
    std::string player{};      ///< the player looked for on a ladder last
    std::string sought{};      ///< the words searched for last in the articles
    std::size_t passed_over{}; ///< how many headlines that search has shown already

    Standings standings{};
    std::string page_headline{}; ///< the headline whose standing the page shows
    bool standings_changed{};

    static State& self(void* context) { return *static_cast<State*>(context); }

    [[nodiscard]] const TabLook& look() const { return kTabs[static_cast<std::size_t>(tab)]; }

    [[nodiscard]] std::string_view console_screen() const {
        return tab == Tab::help ? kHelpScreen : kNewsScreen;
    }

    void forget_arrivals() {
        std::ranges::for_each(arrivals, discard);
        arrivals.clear();
    }

    // ---- Lists and pages ----

    /// Asks for a file. Returns the address it will come by. A list or page
    /// with no server fails at once. A search with no server has no answer.
    std::string ask(std::string_view address, bool report_failure = true) {
        char text[kAddressBytes];
        text[address.copy(text, sizeof text - 1)] = '\0';
        const auto found =
            screens::resolve_document_locator(&service, look().server, text, sizeof text, true);
        waiting = found == screens::LocatorKind::remote;
        if (waiting)
            awaited.insert(text);
        else if (found == screens::LocatorKind::local)
            arrivals.push_back({.address = text});
        else if (report_failure)
            arrivals.push_back({.address = text, .failed = true});
        return text;
    }

    void show_words(const char* words, const oa::AssetStore& files) {
        page.set_text("<BODY>\n" + worded(words) + "\n<BODY>\n");
        page.load(files, {});
        page_changed = true;
        page_read.clear();
    }

    /// The words the page has until the list comes, once they can be drawn.
    const char* words_wanted{};

    /// Opens a list. The rows of the one before stay until it comes.
    void open_list(const char* address, const char* words) {
        words_wanted = words;
        page_address.clear();
        index_address.clear();
        list_address = ask(address);
    }

    void open_tab(Tab next) {
        tab = next;
        look_changed = true;
        page_headline.clear();
        open_list(look().list, kTabPressed);
        if (tab == Tab::profile)
            ask_profile();
    }

    void open_page(std::string_view address) { page_address = ask(address); }

    /// Reads a list that has come. One that failed, or that lists nothing, is told of.
    void read_list(const Arrival& arrival, const oa::AssetStore& files) {
        contents = std::make_unique<screens::Contents>();
        screens::contents_read_records(read_text(arrival, files), contents.get());
        char first[screens::kContentsTextCapacity] = {};
        fill_rows(true, first, sizeof first);
        chosen = places.size() > 1 && !places[1].is_category ? 1 : -1;
        show_rows();
        if (places.empty()) {
            show_words(kNoList, files);
            list_read.clear();
            return;
        }
        list_read = list_address;
        page_headline = title(chosen);
        if (first[0] == '\0') {
            show_words(kNoPage, files);
            return;
        }
        open_page(first);
        // Ladders asks twice for its opening page. The first answer stays
        // visible until the second arrives.
        if (tab == Tab::ladders && waiting)
            open_page(first);
    }

    void read_page(const Arrival& arrival, const oa::AssetStore& files) {
        if (arrival.file.empty())
            page.set_file(installed_path(arrival.address));
        else
            page.set_text(read_text(arrival, files));
        page.load(
            files, tab == Tab::profile ? standings.of(page_headline) : profiles::PageFields{}
        );
        page_changed = true;
        page_read = page_address;
        for (const std::string& name : page.missing_pictures()) {
            char text[kAddressBytes];
            text[std::string_view(name).copy(text, sizeof text - 1)] = '\0';
            if (screens::resolve_document_locator(
                    &service, look().server, text, sizeof text, true
                ) != screens::LocatorKind::remote)
                continue;
            awaited.insert(text);
            pictures[text] = name;
        }
    }

    /// Reads what has come. An installed file asked for meanwhile is read too.
    void read_arrivals(const oa::AssetStore& files) {
        if (words_wanted != nullptr)
            show_words(std::exchange(words_wanted, nullptr), files);
        while (!arrivals.empty()) {
            const Arrival arrival = std::move(arrivals.front());
            arrivals.pop_front();
            if (!arrival.file.empty())
                waiting = false;
            if (arrival.address == list_address)
                read_list(arrival, files);
            else if (arrival.address == page_address && !arrival.failed)
                read_page(arrival, files);
            else if (arrival.address == page_address && page_read.empty())
                show_words(kNoPage, files);
            else if (arrival.address == index_address)
                read_index(arrival, files);
            else if (
                const auto picture = pictures.find(arrival.address); picture != pictures.end()
            ) {
                if (!arrival.failed)
                    page.take_picture(picture->second, arrival.file);
                pictures.erase(picture);
                page_changed = true;
            }
            discard(arrival);
        }
        if (std::exchange(standings_changed, false) && tab == Tab::profile)
            read_list_again();
    }

    // ---- The rows ----

    /// Lays the categories and the headlines of the open ones out.
    void fill_rows(bool first_list, char* first, std::size_t capacity) {
        places.resize(kMostRows);
        places.resize(
            screens::contents_build_rows(
                contents.get(), first_list, places.data(), places.size(), first, capacity
            )
        );
    }

    [[nodiscard]] const screens::ContentsHeadline* headline(int32_t row) const {
        if (row < 0 || static_cast<std::size_t>(row) >= places.size())
            return nullptr;
        const auto& place = places[static_cast<std::size_t>(row)];
        return place.is_category ? nullptr
                                 : &contents->categories[place.category].headlines[place.headline];
    }

    [[nodiscard]] std::string title(int32_t row) const {
        const auto* about = headline(row);
        return about != nullptr ? about->title : "";
    }

    void show_rows() {
        rows.clear();
        // The game's own lists are worded here. Their titles stay as written, because the
        // standings are found by them. The news are the service's words.
        const auto shown = [&](const char* words) {
            return tab == Tab::news ? std::string(words) : worded(words);
        };
        for (std::size_t i = 0; i < places.size(); ++i) {
            const auto& category = contents->categories[places[i].category];
            shown::DialogueRow& row = rows.emplace_back();
            if (places[i].is_category) {
                row.text = shown(category.name);
                row.font = kCategoryFont;
                row.before = tree_arrow(category.expanded);
            } else {
                row.text = shown(category.headlines[places[i].headline].title);
                row.font = static_cast<int32_t>(i) == chosen ? kChosenFont : kHeadlineFont;
            }
        }
        list.rows = rows;
        list.selected = chosen;
        ++list.revision;
    }

    /// Chooses a headline and opens its page. A category is not chosen so.
    void choose_headline(int32_t row) {
        const auto* about = headline(row);
        if (about == nullptr)
            return;
        chosen = row;
        page_headline = about->title;
        show_rows();
        open_page(about->locator);
    }

    /// Opens a category and shows its first headline, or closes it and shows
    /// the first one left. The last one to close opens the first again: in the
    /// help always, and elsewhere unless it stood in one of the first two rows.
    void press_category(int32_t row) {
        const auto& place = places[static_cast<std::size_t>(row)];
        auto& category = contents->categories[place.category];
        category.expanded = !category.expanded;
        const bool opened = category.expanded;
        fill_rows(false, nullptr, 0);
        chosen = -1;
        if (opened)
            choose_headline(row + 1);
        else {
            const auto left = std::ranges::find(places, false, &screens::ContentsRow::is_category);
            if (left != places.end())
                choose_headline(static_cast<int32_t>(left - places.begin()));
            else if (tab == Tab::help || row > 1) {
                contents->categories[0].expanded = true;
                fill_rows(false, nullptr, 0);
                choose_headline(1);
            }
        }
        show_rows();
    }

    void press_row(int32_t row) {
        if (row < 0 || static_cast<std::size_t>(row) >= places.size())
            return;
        if (places[static_cast<std::size_t>(row)].is_category)
            press_category(row);
        else
            choose_headline(row);
    }

    // ---- The searches ----

    void open_search() {
        searching = true;
        ladder = tab == Tab::ladders ? worded(title(chosen)) : "";
    }

    void search(const std::string& words) {
        if (words.empty()) {
            notices.push_back(worded("You must enter a ladder name"));
            return;
        }
        searching = false;
        if (tab == Tab::ladders) {
            player = words;
            search_ladder();
            return;
        }
        // The same words again go on to the next article; the help starts anew.
        passed_over = tab == Tab::news && words == sought ? passed_over + 1 : 0;
        sought = words;
        screens::ContentsRow found{};
        if (!screens::contents_find_keyword(contents.get(), words.c_str(), passed_over, &found)) {
            notices.push_back(worded("Could not find keyword: {word}", {{"{word}", words}}));
            return;
        }
        contents->categories[found.category].expanded = true;
        fill_rows(false, nullptr, 0);
        const auto place = std::ranges::find_if(places, [&](const screens::ContentsRow& row) {
            return !row.is_category && row.category == found.category &&
                   row.headline == found.headline;
        });
        choose_headline(static_cast<int32_t>(place - places.begin()));
    }

    /// Asks for the names of the chosen ladder that begin with the letter.
    void search_ladder() {
        const auto* about = headline(chosen);
        if (about == nullptr)
            return;
        char address[kAddressBytes];
        screens::ladder_index_locator(about->locator, player[0], address, sizeof address);
        index_address = ask(address, false);
    }

    /// Opens the page of the ladder the player searched for stands on.
    void read_index(const Arrival& arrival, const oa::AssetStore& files) {
        const std::string index = read_text(arrival, files);
        const int32_t place =
            screens::ladder_index_position(index.data(), index.size(), player.c_str());
        if (place < 0) {
            notices.push_back(not_listed(player));
            return;
        }
        char address[kAddressBytes];
        screens::ladder_page_locator(index_address.c_str(), place, address, sizeof address);
        open_page(address);
    }

    // ---- The player's profile ----

    void ask_profile() {
        service.request_profile(
            service.user,
            record.user_id,
            [](void* context, bool, const screens::ProfileFields* reply) {
                self(context).standings.take_profile(*reply);
                self(context).standings_changed = true;
            },
            [](void* context, int32_t id, int32_t division, const screens::ProfileFields* reply) {
                self(context).standings.take_ladder(id, division, *reply);
                self(context).standings_changed = true;
            },
            this
        );
    }

    /// Reads the list again now that its pages have more to say.
    void read_list_again() {
        list_address = ask(standings.in_crusades() ? kCrusadesProfileList : list_address);
    }

    // ---- The panels ----

    void open_console(Widget& panel) {
        way_out.opened(panel);
        if (crusades) {
            const char* art =
                tab == Tab::help ? "BYHelpCrusadesButton" : "BYNewsnInfoCrusadesButton";
            show_pictures(panel, kWarRoomButton, (std::string(art) + ".gaf").c_str(), art);
            set_help(panel, kWarRoomButton, "Crusades War Room");
            set_help(panel, kMapButton, "Map of Darien");
        }
        if (crusades ||
            !gated_feature_shown(ReleaseFeature::kingdoms_quickplay, record.matchmaking_enabled)) {
            (void)panels::set_face(panel, kQuickPlayButton, kDisabled);
            set_help(panel, kQuickPlayButton, "Quick Play (Coming Soon)");
        }
        if (Widget* box = panels::find(panel, kList))
            box->selected_colour = kChosenShade;
        if (Widget* slider = panels::find(panel, kPageSlider))
            slider->step = kPageStep;
        show_tab(panel);
    }

    void show_tab(Widget& panel) {
        look_changed = false;
        set_help(panel, kAction, look().action);
        if (tab == Tab::help)
            return;
        panels::choose_radio(panel, look().button);
        show_pictures(panel, kAction, kNewsPictures, look().picture);
    }

    bool show_console(Widget& panel) {
        bool differs = std::exchange(look_changed, false);
        if (differs)
            show_tab(panel);
        // Choosing a radio button raises the others; this one refuses a press.
        differs |= panels::set_face(panel, kHouseButton, kDisabled);
        differs |= std::exchange(page_changed, false);
        return way_out.show(panel, waiting, clock_ms) || differs;
    }

    void open_search_panel(Widget& panel) const {
        (void)panels::recaption(panel, kSearchCaption, worded(look().sought));
        if (Widget* entry = panels::find(panel, kSearchEntry))
            entry->edit_text = {};
        (void)gate_search(panel);
        if (ladder.empty())
            return;
        Widget line;
        line.kind = Kind::static_widget;
        line.x = panel.x + kLadderX;
        line.y = panel.y + kLadderY;
        line.width = kLadderWidth;
        line.height = kLadderHeight;
        line.state_count = 1;
        line.font.name.text = kLadderFont;
        panels::caption(line, ladder, 0);
        panels::append(panel, std::move(line));
    }

    /// Lets the search start once something is typed.
    static bool gate_search(Widget& panel) {
        return panels::set_face(
            panel, "Ok", panels::typed(panel, kSearchEntry).empty() ? kDisabled : kRaised
        );
    }

    void press_console(std::string_view name) {
        if (name == "Back")
            leaving = true;
        else if (name == kWarRoomButton)
            request = ContentsRequest::war_room;
        else if (name == kMapButton)
            request = ContentsRequest::map;
        else if (name == kQuickPlayButton)
            request = ContentsRequest::quick_play;
        else if (name == "Help")
            start(tab == Tab::help ? Tab::news : Tab::help);
        else if (name == kAction && tab == Tab::profile)
            request = ContentsRequest::edit_profile;
        else if (name == kAction)
            open_search();
        else
            for (const Tab each : {Tab::news, Tab::ladders, Tab::profile})
                if (name == kTabs[static_cast<std::size_t>(each)].button)
                    open_tab(each);
    }

    /// Opens a console on its first list.
    void start(Tab first) {
        forget_arrivals();
        tab = first;
        searching = false;
        request = {};
        pictures.clear();
        list_read.clear();
        page_read.clear();
        sought.clear();
        passed_over = 0;
        chosen = -1;
        contents = std::make_unique<screens::Contents>();
        places.clear();
        show_rows();
        open_list(look().list, look().list[0] == '#' ? kWaitingThere : kWaitingHere);
    }
};

ContentsConsole::ContentsConsole() : state_(std::make_unique<State>()) {
}

ContentsConsole::~ContentsConsole() {
    state_->forget_arrivals();
}

void ContentsConsole::set_font_folder(std::string folder) {
    state_->page.set_font_folder(std::move(folder));
}

void ContentsConsole::open(
    const BoneyardsService& service, const SessionRecord& record, ContentsKind kind, bool crusades
) {
    State& s = *state_;
    close();
    s.service = service;
    s.record = record;
    s.crusades = crusades;
    s.open = true;
    s.start(kind == ContentsKind::help ? Tab::help : Tab::news);
}

void ContentsConsole::close() {
    State& s = *state_;
    s.forget_arrivals();
    s.open = s.leaving = s.searching = s.standings_changed = false;
    s.request = {};
    s.notices.clear();
    s.standings = {};
}

bool ContentsConsole::is_open() const noexcept {
    return state_->open;
}

void ContentsConsole::pump(uint32_t clock_ms) {
    state_->clock_ms = clock_ms;
}

void ContentsConsole::on_file_arrived(const char* url, const char* path, int32_t status) {
    State& s = *state_;
    if (url == nullptr || path == nullptr)
        return;
    const auto asked = s.awaited.find(url);
    if (asked == s.awaited.end())
        return;
    s.awaited.erase(asked);
    Arrival arrival{url, path, status == kFetchFailed};
    if (s.open)
        s.arrivals.push_back(std::move(arrival));
    else
        discard(arrival);
}

void ContentsConsole::tell(std::string text) {
    state_->notices.push_back(std::move(text));
}

ContentsRequest ContentsConsole::take_request() {
    return std::exchange(state_->request, ContentsRequest::none);
}

void ContentsConsole::profile_edited() {
    if (state_->open && state_->tab == Tab::profile)
        state_->ask_profile();
}

std::string_view ContentsConsole::list_shown() const noexcept {
    return state_->list_read;
}

std::string_view ContentsConsole::page_shown() const noexcept {
    return state_->page_read;
}

std::string_view ContentsConsole::screen() const {
    const State& s = *state_;
    if (!s.open)
        return {};
    return s.searching ? kSearchScreen : s.console_screen();
}

void ContentsConsole::opened(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    if (s.searching)
        s.open_search_panel(panel);
    else
        s.open_console(panel);
    (void)refresh(panel, files);
}

bool ContentsConsole::refresh(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    s.read_arrivals(files);
    return s.searching ? State::gate_search(panel) : s.show_console(panel);
}

void ContentsConsole::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (!s.searching)
        s.press_console(control);
    else if (control == "Ok")
        s.search(panels::typed(panel, kSearchEntry));
    else if (control == "Cancel")
        s.searching = false;
}

void ContentsConsole::dismiss() {
    State& s = *state_;
    if (!std::exchange(s.searching, false))
        s.leaving = true;
}

shown::DialogueNotice ContentsConsole::take_notice() {
    State& s = *state_;
    if (s.notices.empty())
        return {};
    shown::DialogueNotice next{.text = std::move(s.notices.front())};
    s.notices.erase(s.notices.begin());
    return next;
}

void ContentsConsole::agree() {
}

std::size_t ContentsConsole::text_limit(std::string_view /*control*/) const {
    return static_cast<std::size_t>(kPlayerNameCharacters);
}

bool ContentsConsole::masked(std::string_view /*control*/) const {
    return false;
}

std::span<const shown::DialoguePicture> ContentsConsole::pictures() const {
    return state_->open ? state_->page.pictures() : std::span<const shown::DialoguePicture>{};
}

shown::DialogueScroll ContentsConsole::scroll() const {
    const State& s = *state_;
    if (!s.open || s.searching)
        return {};
    return {kPageSlider, s.page.last(), s.page.position()};
}

void ContentsConsole::scroll_to(int32_t position) {
    state_->page.scroll_to(position);
}

std::span<const shown::DialogueList> ContentsConsole::lists() const {
    return state_->open ? std::span(&state_->list, 1) : std::span<const shown::DialogueList>{};
}

void ContentsConsole::choose(Widget& /*panel*/, std::string_view list, int32_t row) {
    if (list == kList)
        state_->press_row(row);
}

void ContentsConsole::pressed_away(Widget& panel, int32_t x, int32_t y, bool secondary) {
    State& s = *state_;
    const Widget* left = panels::find(panel, kLeftPage);
    if (secondary || s.searching || left == nullptr)
        return;
    const auto holds_point = [&](std::string_view name) {
        const Widget* part = panels::find(panel, name);
        return part != nullptr && x >= part->x && y >= part->y && x < part->x + part->width &&
               y < part->y + part->height;
    };
    if (!holds_point(kLeftPage) && !holds_point(kRightPage))
        return;
    if (const std::string address = s.page.link_at(x - left->x, y - left->y); !address.empty())
        s.open_page(address);
}

bool ContentsConsole::holds(std::string_view screen) const {
    const State& s = *state_;
    if (screen == kSearchScreen)
        return s.open && s.searching;
    if (screen == kNewsScreen || screen == kHelpScreen)
        return s.open && screen == s.console_screen();
    return std::ranges::find(kReplaced, screen) == std::end(kReplaced);
}

bool ContentsConsole::leaves() {
    return std::exchange(state_->leaving, false);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_nni
