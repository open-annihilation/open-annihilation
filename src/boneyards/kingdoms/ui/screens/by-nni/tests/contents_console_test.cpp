// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The consoles of pages over a service that is written here and installed
// files made here: what a press on a category selects, against recorded
// cases, the files asked for and when each is shown, the searches, the links,
// the player's profile and what the buttons ask for. The War Room's
// warroom_news_test.cpp checks the screens themselves over a replay.

#include "category_press_cases.hpp"

#include "oa/boneyards/kingdoms_ui_screens_by_nni.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace oa::boneyards;
using namespace oa::boneyards::kingdoms_ui_screens_by_nni;
using namespace oa::boneyards::kingdoms_ui_screens_by_nni::by_test;
namespace fs = std::filesystem;
namespace profiles = oa::boneyards::kingdoms_ui_screens_by_profile;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using Rows = std::vector<std::string>;
using Texts = std::map<std::string, std::string>;

constexpr const char* kNews = "http://news.example:80";
constexpr const char* kLadders = "http://ladders.example:8080";
constexpr const char* kNewsList = "/boneyards/tak/news/news.def";

/// Writes a file of the installed game, with its folders.
void install(const fs::path& root, const char* name, const std::string& text) {
    fs::create_directories((root / name).parent_path());
    std::ofstream(root / name, std::ios::binary) << text;
}

std::string category(int id, const std::string& name) {
    return "{[News<S:command=category><I:id=" + std::to_string(id) + "><S:name=" + name +
           "><I:sort=" + std::to_string(id) + ">]}\n";
}

std::string headline(
    int parent,
    int sort,
    const std::string& title,
    const std::string& file,
    const std::string& keywords = ""
) {
    return "{[News<S:command=headline><I:id=" + std::to_string(sort) +
           "><I:category=" + std::to_string(parent) + "><S:headline=" + title +
           "><I:sort=" + std::to_string(sort) + "><S:file=" + file + "><S:keywords=" + keywords +
           ">]}\n";
}

/// A single ladder for the installed list and the one sent to the player.
std::string duel_list() {
    return category(1, "Two Player") +
           headline(1, 1, "Duel", "#Remote#/Boneyards/TAK/Ladders/TAK_DUEL1.htm");
}

/// Collects the two panels of a page in drawing order.
std::vector<uint16_t> page_samples(const auto& page) {
    std::vector<uint16_t> samples;
    for (const auto& picture : page.pictures())
        samples.insert(samples.end(), picture.samples.begin(), picture.samples.end());
    return samples;
}

/// A profile's answer made of texts.
screens::ProfileFields fields_of(const Texts& texts) {
    screens::ProfileFields made{};
    made.user = const_cast<Texts*>(&texts);
    made.get_string = [](void* user, const char* key, char* out, std::size_t capacity) {
        const auto& all = *static_cast<const Texts*>(user);
        const auto found = all.find(key);
        if (found == all.end())
            return false;
        std::snprintf(out, capacity, "%s", found->second.c_str());
        return true;
    };
    made.get_int = [](void*, const char*, int32_t*) { return false; };
    made.get_uint = [](void*, const char*, uint32_t*) { return false; };
    return made;
}

/// The content servers, and a console over them.
struct Desk {
    fs::path folder;        ///< where fetched files are saved
    oa::AssetStore files;   ///< the installed files
    Texts served{};         ///< what the servers have, by address
    Rows asked{};           ///< every address asked for, in order
    Rows saved{};           ///< the file of each
    std::size_t sent{};     ///< how many of them have come
    bool has_servers{true}; ///< the service knows the servers
    ProfileCallback on_profile{};
    LadderCallback on_ladder{};
    void* asking{};       ///< what asked for the profile
    int profiles_asked{}; ///< how often it was
    BoneyardsService service{};
    SessionRecord record{};
    Widget panel{};
    ContentsConsole console{};

    explicit Desk(const fs::path& root) : folder(root / "fetched"), files(root) {
        fs::create_directories(folder);
        record.user_id = 7;
        service.user = this;
        service.content_server =
            [](void* user, int32_t type, char* host, std::size_t capacity, uint16_t* port) {
                const bool ladders = type == kContentServerLadders;
                std::snprintf(host, capacity, "%s", ladders ? "ladders.example" : "news.example");
                *port = ladders ? 8080 : 80;
                return static_cast<Desk*>(user)->has_servers;
            };
        service.fetch_file = [](void* user, const char* url, char* path, std::size_t capacity) {
            auto& desk = *static_cast<Desk*>(user);
            const auto file = desk.folder / ("f" + std::to_string(desk.asked.size()) + ".TMP");
            desk.asked.emplace_back(url);
            desk.saved.push_back(oa::platform::path_to_utf8(file));
            std::snprintf(path, capacity, "%s", desk.saved.back().c_str());
            return ServiceResult::pending;
        };
        service.request_profile = [](void* user,
                                     uint32_t id,
                                     ProfileCallback profile,
                                     LadderCallback ladder,
                                     void* context) {
            auto& desk = *static_cast<Desk*>(user);
            OA_CHECK(id == 7);
            desk.on_profile = profile;
            desk.on_ladder = ladder;
            desk.asking = context;
            ++desk.profiles_asked;
            return ServiceResult::pending;
        };
        console.set_font_folder(OA_FONTS_DIR);
    }

    /// Loads the panel of the screen in front, as the game's screens do.
    void load() {
        panel = Widget{};
        panel.x = 185;
        panel.y = 126;
        const auto add =
            [&](const char* name, Kind kind, int32_t x, int32_t y, int32_t w, int32_t h) {
                Widget& made = panel.children.emplace_back();
                made.name.text = name;
                made.kind = kind;
                made.x = x;
                made.y = y;
                made.width = w;
                made.height = h;
                made.enabled = 1;
                made.state = kind == Kind::button ? 2 : 0;
                made.frames.resize(3);
            };
        if (console.screen() == "byladdersearchdialogue") {
            add("Name", Kind::edit_box, 242, 199, 153, 20);
            add("Ok", Kind::button, 378, 242, 40, 20);
            add("Cancel", Kind::button, 217, 242, 40, 20);
            add("EnterTCP/IPAddressOrLeaveBlankToSearch", Kind::static_widget, 200, 160, 200, 20);
        } else {
            for (const char* name :
                 {"Back",
                  "Metagame",
                  "WarRoom",
                  "Help",
                  "Quickplay",
                  "ActionButton",
                  "Ladders",
                  "News&Info",
                  "Profile",
                  "House"})
                add(name, Kind::button, 0, 0, 10, 10);
            add("List", Kind::list_box, 47, 141, 174, 208);
            add("HTML_LEFT", Kind::panel, 273, 142, 256, 256);
            add("HTML_RIGHT", Kind::panel, 529, 142, 64, 256);
        }
        console.opened(panel, files);
    }

    void open(ContentsKind kind, bool crusades = false) {
        console.open(service, record, kind, crusades);
        load();
    }

    void draw() { (void)console.refresh(panel, files); }

    /// Presses a control and shows what follows.
    void press(std::string_view control) {
        const std::string before(console.screen());
        console.press(panel, control);
        if (console.screen() != before)
            load();
        else
            draw();
    }

    /// Delivers one of the files asked for; one the servers do not have fails.
    void arrive(std::size_t at) {
        const auto found = served.find(asked.at(at));
        const bool has = found != served.end();
        if (has)
            std::ofstream(oa::platform::path_from_utf8(saved[at]), std::ios::binary)
                << found->second;
        console.on_file_arrived(asked[at].c_str(), saved[at].c_str(), has ? 200 : kFetchFailed);
    }

    /// Delivers every file, and those asked for on reading them.
    void settle() {
        draw();
        for (; sent < asked.size(); draw())
            arrive(sent++);
        draw();
    }

    [[nodiscard]] Rows rows() const {
        Rows found;
        for (const auto& row : console.lists().front().rows)
            found.emplace_back(row.text);
        return found;
    }

    [[nodiscard]] int32_t selected() const { return console.lists().front().selected; }

    void choose(int32_t row) {
        console.choose(panel, "List", row);
        settle();
    }

    void search(const std::string& words) {
        press("ActionButton");
        OA_CHECK(console.screen() == "byladdersearchdialogue");
        for (Widget& control : panel.children)
            if (control.name.text == "Name")
                control.edit_text.text = words;
        press("Ok");
        settle();
    }

    [[nodiscard]] const Widget& at(std::string_view name) const {
        const auto found = std::ranges::find_if(panel.children, [&](const Widget& w) {
            return w.name.text == name;
        });
        OA_CHECK(found != panel.children.end());
        static const Widget none{};
        return found != panel.children.end() ? *found : none;
    }

    /// Tells whether a page is the one showing, and prints both when not.
    [[nodiscard]] bool shows(const std::string& address) const {
        if (console.page_shown() != address)
            std::fprintf(
                stderr,
                "shows \"%s\", not \"%s\"\n",
                std::string(console.page_shown()).c_str(),
                address.c_str()
            );
        return console.page_shown() == address;
    }

    /// Returns the samples of the page showing.
    [[nodiscard]] std::vector<uint16_t> page() const { return page_samples(console); }
};

/// What a recorded press did.
struct Recorded {
    int32_t pressed{-1};  ///< the row
    bool opened{};        ///< the category opened
    int32_t selected{-1}; ///< the row selected afterwards; -1 for none
};

/// Reads the press out of the calls a case made.
template <typename Case, typename Call, typename Called>
Recorded recorded_press(
    const Case& c, const Call* calls, Called chosen_row, Called toggle, Called select_row
) {
    Recorded press;
    bool toggled = false;
    for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
        const Call& call = calls[i];
        if (call.called == chosen_row && press.pressed < 0)
            press.pressed = static_cast<int32_t>(call.result.offset);
        if (call.called == toggle && !std::exchange(toggled, true))
            press.opened = call.result.offset != 0;
        if (call.called == select_row)
            press.selected = static_cast<int32_t>(call.arguments[1].offset);
    }
    return press;
}

/// How the list stood before each recorded press: its categories, each of two
/// headlines, and which of them were open.
constexpr struct {
    int categories{};
    unsigned open{}; ///< a bit for each category
} kBefore[] = {
    {3, 0b000},
    {3, 0b000},
    {3, 0b000},
    {2, 0b11},
    {2, 0b11},
    {3, 0b001},
    {3, 0b010},
    {3, 0b100},
    {4, 0b1000},
};

static_assert(std::size(kBefore) == oa::test::row_count<decltype(category_press_cases)>);
static_assert(std::size(kBefore) == oa::test::row_count<decltype(help_press_cases)>);

/// Makes a press in one of the consoles and checks what it selects.
void check_press(Desk& desk, std::size_t which, const Recorded& wanted) {
    const auto& before = kBefore[which];
    const auto row = [&](int category) {
        const auto rows = desk.rows();
        const auto found = std::ranges::find(rows, "Part " + std::to_string(category));
        return static_cast<int32_t>(found - rows.begin());
    };
    const auto is_open = [&](int category) {
        const auto rows = desk.rows();
        const auto next = static_cast<std::size_t>(row(category)) + 1;
        return next < rows.size() && !rows[next].starts_with("Part ");
    };
    // Opened first, closed after, so that something stays open meanwhile.
    for (const bool open : {true, false})
        for (int category = before.categories; category-- > 0;)
            if (((before.open >> category) & 1U) == (open ? 1U : 0U) && is_open(category) != open)
                desk.choose(row(category));
    OA_CHECK(desk.rows().at(static_cast<std::size_t>(wanted.pressed)).starts_with("Part "));
    const auto rows_before = desk.rows().size();
    desk.choose(wanted.pressed);
    OA_CHECK((desk.rows().size() > rows_before) == wanted.opened);
    if (desk.selected() != wanted.selected)
        std::fprintf(
            stderr, "case %zu selects %d, not %d\n", which, desk.selected(), wanted.selected
        );
    OA_CHECK(desk.selected() == wanted.selected);
}

/// Returns a list of categories of two headlines, all on the news server.
std::string parts(int categories) {
    std::string list;
    for (int each = 0; each < categories; ++each) {
        const std::string part = std::to_string(each);
        list += category(each, "Part " + part);
        for (const char* sort : {"1", "2"})
            list += headline(
                each, sort[0] - '0', "Line " + part + sort, "#Remote#/" + part + sort + ".htm"
            );
    }
    return list;
}

void test_category_presses(const fs::path& scratch) {
    for (std::size_t i = 0; i < std::size(kBefore); ++i) {
        const fs::path root = scratch / ("press" + std::to_string(i));
        const std::string list = parts(kBefore[i].categories);
        install(root, "boneyards/Help/Help.def", list);
        Desk desk(root);
        desk.served[std::string(kNews) + kNewsList] = list;
        desk.open(ContentsKind::news);
        desk.settle();
        check_press(
            desk,
            i,
            recorded_press(
                category_press_cases[i],
                category_press_calls,
                category_press_calls_chosen_row,
                category_press_calls_toggle,
                category_press_calls_select_row
            )
        );
        // The help never has every category closed, as the cases that open
        // one have.
        if (kBefore[i].open == 0)
            continue;
        desk.press("Help");
        desk.settle();
        check_press(
            desk,
            i,
            recorded_press(
                help_press_cases[i],
                help_press_calls,
                help_press_calls_chosen_row,
                help_press_calls_toggle,
                help_press_calls_select_row
            )
        );
    }
}

/// Files come in any order: only the page chosen last is shown, a failed one
/// changes nothing, and each is deleted once it is read or no longer wanted.
void test_arrivals(const fs::path& scratch) {
    const fs::path root = scratch / "arrivals";
    fs::create_directories(root);
    Desk desk(root);
    // Draw the expected messages separately from the console under test.
    profiles::ProfilePage expected({}, {"HTML_LEFT", "HTML_RIGHT", 301, 239});
    expected.set_font_folder(OA_FONTS_DIR);
    const auto message = [&](const std::string& words) {
        expected.set_text("<BODY>\n" + words + "\n</BODY>\n");
        expected.load(desk.files, {});
        return page_samples(expected);
    };
    const auto told = message("The contents list could not be loaded.");
    const auto no_page = message("The page could not be loaded.");
    const auto left = [&] {
        return std::ranges::distance(fs::directory_iterator(desk.folder), fs::directory_iterator{});
    };
    const std::string base = kNews;
    desk.served = {
        {base + kNewsList, parts(2)},
        {base + "/01.htm", "<BODY>One</BODY>"},
        {base + "/02.htm", "<BODY>Two and two</BODY>"},
    };
    desk.open(ContentsKind::news);
    OA_CHECK(desk.asked == Rows{base + kNewsList});
    OA_CHECK(desk.rows().empty() && desk.console.list_shown().empty());
    // The page has words of its own until the list comes.
    const auto waiting = desk.page();
    OA_CHECK(std::ranges::count(waiting, waiting.front()) != std::ssize(waiting));

    // The list opens on its first headline, whose row is lit from the start.
    desk.arrive(0);
    desk.draw();
    OA_CHECK(desk.console.list_shown() == base + kNewsList);
    OA_CHECK((desk.rows() == Rows{"Part 0", "Line 01", "Line 02", "Part 1"}));
    OA_CHECK(desk.selected() == 1 && desk.asked.back() == base + "/01.htm");

    // The second page is chosen before the first has come.
    desk.console.choose(desk.panel, "List", 2);
    OA_CHECK(desk.selected() == 2 && desk.asked.back() == base + "/02.htm");
    desk.arrive(2);
    desk.draw();
    OA_CHECK(desk.shows(base + "/02.htm"));
    const auto second = desk.page();
    OA_CHECK(second != waiting);
    desk.arrive(1);
    desk.draw();
    OA_CHECK(desk.shows(base + "/02.htm") && desk.page() == second && left() == 0);

    // The servers do not have this one.
    desk.sent = desk.asked.size();
    desk.choose(3);
    OA_CHECK((desk.rows() == Rows{"Part 0", "Line 01", "Line 02", "Part 1", "Line 11", "Line 12"}));
    desk.console.choose(desk.panel, "List", 4);
    desk.settle();
    OA_CHECK(desk.asked.back() == base + "/11.htm");
    OA_CHECK(desk.shows(base + "/02.htm") && desk.page() == second);

    // One that comes after the console has closed, and one nobody asked for.
    desk.console.choose(desk.panel, "List", 1);
    desk.console.close();
    desk.arrive(desk.asked.size() - 1);
    OA_CHECK(left() == 0);
    const auto other = desk.folder / "other.TMP";
    std::ofstream(other) << "x";
    desk.console.on_file_arrived(
        "http://news.example:80/other", oa::platform::path_to_utf8(other).c_str(), 200
    );
    OA_CHECK(left() == 1);

    // Without a server's name nothing is asked, and the page says that there
    // is no list instead of waiting for one.
    desk.has_servers = false;
    const auto asked = desk.asked.size();
    desk.open(ContentsKind::news);
    desk.settle();
    OA_CHECK(desk.page() == told);
    OA_CHECK(desk.asked.size() == asked && desk.rows().empty());
    OA_CHECK(told != waiting && told != second);
    OA_CHECK(std::ranges::count(told, told.front()) != std::ssize(told));

    // A list the server has not got is told of in the same words once it has failed.
    desk.has_servers = true;
    desk.served.clear();
    desk.sent = desk.asked.size();
    desk.open(ContentsKind::news);
    OA_CHECK(desk.page() == waiting);
    desk.settle();
    OA_CHECK(desk.page() == told && desk.rows().empty() && desk.console.list_shown().empty());

    // The ladders' list lies in the game's folder: none there, one that lists
    // nothing, then the real thing, whose first page then fails.
    const auto open_ladders = [&] {
        desk.press("Ladders");
        desk.settle();
        return desk.page();
    };
    OA_CHECK(open_ladders() == told && desk.rows().empty());
    install(root, "boneyards/Ladders/Ladders.def", "nothing");
    desk.files.mark_loose_shadows();
    OA_CHECK(open_ladders() == told && desk.rows().empty());
    install(root, "boneyards/Ladders/Ladders.def", parts(1));
    OA_CHECK(open_ladders() == no_page);
    OA_CHECK((desk.rows() == Rows{"Part 0", "Line 01", "Line 02"}));
    OA_CHECK(no_page != told && no_page != waiting);
    OA_CHECK(desk.asked.back() == std::string(kLadders) + "/01.htm");

    // A list sent to the player's folder replaces the one in the game.
    const auto player = scratch / "player";
    install(player, "Boneyards/Ladders/Ladders.def", duel_list());
    rover_session_configure(oa::platform::path_to_utf8(root).c_str(), "");
    rover_session_set_player_folder(oa::platform::path_to_utf8(player).c_str());
    const std::string duel = std::string(kLadders) + "/Boneyards/TAK/Ladders/TAK_DUEL1.htm";
    // Opening Ladders shows each answer to the first page in turn.
    desk.press("Ladders");
    OA_CHECK((desk.rows() == Rows{"Two Player", "Duel"}));
    const auto instructions = message(
        "For details on a house, select it from the list.\n"
        "Use the filter button to narrow down your search."
    );
    OA_CHECK(desk.page() == instructions);
    for (const std::string words : {"FIRST ALPHA", "SECOND BRAVO"}) {
        OA_CHECK(desk.sent < desk.asked.size());
        if (desk.sent == desk.asked.size())
            break;
        OA_CHECK(desk.asked[desk.sent] == duel);
        desk.served[duel] = "<BODY>\n" + words + "\n</BODY>\n";
        desk.arrive(desk.sent++);
        desk.draw();
        OA_CHECK(desk.shows(duel) && desk.page() == message(words));
    }
    OA_CHECK(desk.sent == desk.asked.size());
    rover_session_configure(nullptr, nullptr);
}

/// A link opens its page wherever the page has been moved to, and a picture
/// that is not installed is fetched.
void test_links_and_pictures(const fs::path& scratch) {
    // Three pixels in a row of a red and green table: green, red, green.
    const std::string gif = std::string("GIF89a\x03\x00\x01\x00\x80\x00\x00", 13) +
                            std::string("\xff\x00\x00\x00\xff\x00", 6) +
                            std::string(",\x00\x00\x00\x00\x03\x00\x01\x00\x00", 10) +
                            std::string("\x02\x03\x0c\x52\x00\x00;", 7);
    const std::vector<uint16_t> pixels{0x83e0, 0xfc00, 0x83e0};
    const std::string base = kNews;
    const fs::path root = scratch / "links";
    install(root, "boneyards/here.htm", "<BODY>Here</BODY>");
    Desk desk(root);
    std::string tall = "<BODY>";
    for (int i = 0; i < 40; ++i)
        tall += "line<BR>";
    desk.served = {
        {base + kNewsList,
         category(1, "Part") + headline(1, 1, "Links", "#Remote#/links.htm") +
             headline(1, 2, "Tall", "#Remote#/tall.htm")},
        {base + "/links.htm",
         "<BODY><A HREF=\"boneyards/here.htm\">HERE HERE HERE</A><BR>"
         "<IMG SRC=\"#Remote#/pic.gif\"><BR>x</BODY>"},
        {base + "/tall.htm", tall + "<A HREF=\"boneyards/here.htm\">HERE HERE HERE</A></BODY>"},
        {base + "/pic.gif", gif},
    };
    const auto drawn = [&] {
        const auto page = desk.page();
        return !std::ranges::search(page, pixels).empty();
    };
    desk.open(ContentsKind::news);
    // The page's picture is fetched after it, and is drawn in its place.
    desk.arrive(0);
    desk.draw();
    desk.arrive(1);
    desk.draw();
    OA_CHECK(desk.shows(base + "/links.htm") && desk.asked.back() == base + "/pic.gif");
    OA_CHECK(!drawn());
    desk.arrive(2);
    desk.draw();
    OA_CHECK(drawn());
    desk.sent = desk.asked.size();

    // Presses down the left page until one opens a link; returns the row, -1 for none.
    const auto find_link = [&](bool secondary) {
        const Widget left = desk.at("HTML_LEFT");
        for (int32_t y = 0; y < left.height; ++y) {
            desk.console.pressed_away(desk.panel, left.x + 20, left.y + y, secondary);
            desk.draw();
            if (desk.console.page_shown() == "boneyards/here.htm")
                return y;
        }
        return -1;
    };
    OA_CHECK(find_link(true) == -1);
    const int32_t top = find_link(false);
    OA_CHECK(top >= 0 && top < 40);
    // A press beside the page is not one on it.
    desk.choose(1);
    OA_CHECK(desk.shows(base + "/links.htm"));
    const Widget left = desk.at("HTML_LEFT");
    desk.console.pressed_away(desk.panel, left.x - 5, left.y + top + 2, false);
    desk.draw();
    OA_CHECK(desk.shows(base + "/links.htm"));

    // The link at the end of a tall page is reached once the page has moved.
    desk.choose(2);
    OA_CHECK(desk.shows(base + "/tall.htm") && desk.console.scroll().last > 0);
    OA_CHECK(find_link(false) == -1);
    desk.console.scroll_to(desk.console.scroll().last);
    OA_CHECK(find_link(false) > 100);
}

void test_searches(const fs::path& scratch) {
    const fs::path root = scratch / "searches";
    const std::string base = kNews;
    const std::string list = category(1, "First") + category(2, "Second") +
                             headline(1, 1, "Harvest", "boneyards/a.htm", "harvest moon") +
                             headline(2, 1, "Siege", "boneyards/b.htm", "siege moon") +
                             headline(2, 2, "Peace", "boneyards/c.htm", "peace");
    install(root, "boneyards/Help/Help.def", list);
    for (const char* page : {"boneyards/a.htm", "boneyards/b.htm", "boneyards/c.htm"})
        install(root, page, "<BODY>x</BODY>");
    install(root, "boneyards/Ladders/Ladders.def", duel_list());
    Desk desk(root);
    desk.served[base + kNewsList] = list;
    desk.open(ContentsKind::news);
    desk.settle();
    OA_CHECK(desk.shows("boneyards/a.htm"));

    // The same words again go on to the next article, and round to the first.
    for (const char* page : {"boneyards/a.htm", "boneyards/b.htm", "boneyards/a.htm"}) {
        desk.search("MOON");
        OA_CHECK(desk.console.screen() == "bynniconsole" && desk.shows(page));
    }
    OA_CHECK((desk.rows() == Rows{"First", "Harvest", "Second", "Siege", "Peace"}));
    desk.search("peace");
    OA_CHECK(desk.shows("boneyards/c.htm") && desk.selected() == 4);
    desk.search("dragon");
    OA_CHECK(desk.console.take_notice().text == "Could not find keyword: dragon");
    OA_CHECK(desk.console.take_notice().text.empty() && desk.shows("boneyards/c.htm"));

    // The help shows the first page found each time.
    desk.press("Help");
    desk.settle();
    OA_CHECK(desk.console.screen() == "byhelpconsole");
    for (int again = 0; again < 2; ++again) {
        desk.search("moon");
        OA_CHECK(desk.shows("boneyards/a.htm"));
    }

    // Ok waits for something typed, and Cancel searches nothing.
    desk.press("ActionButton");
    OA_CHECK(desk.at("Ok").state == 0);
    for (Widget& control : desk.panel.children)
        if (control.name.text == "Name")
            control.edit_text.text = "peace";
    desk.draw();
    OA_CHECK(desk.at("Ok").state != 0);
    desk.press("Cancel");
    OA_CHECK(desk.console.screen() == "byhelpconsole" && desk.shows("boneyards/a.htm"));

    // A ladder is searched by the index of the name's first letter, whose
    // place tells the page, a hundred names to each.
    const std::string ladders = std::string(kLadders) + "/Boneyards/TAK/Ladders/";
    desk.served[ladders + "TAK_DUEL1.htm"] = "<BODY>first</BODY>";
    desk.served[ladders + "TAK_DUEL2.htm"] = "<BODY>second</BODY>";
    desk.served[ladders + "TAK_DUELc.byi"] = "carol 12\r\ncorin 123\r\n";
    desk.press("Help");
    desk.settle();
    desk.press("Ladders");
    desk.settle();
    OA_CHECK(desk.shows(ladders + "TAK_DUEL1.htm"));
    desk.press("ActionButton");
    const Widget& line = desk.panel.children.back();
    OA_CHECK(line.kind == Kind::static_widget && line.texts.at(0).text.text == "Duel");
    desk.press("Cancel");
    desk.search("corin");
    OA_CHECK(desk.shows(ladders + "TAK_DUEL2.htm"));
    desk.search("cedric");
    const std::string not_listed = "User \u201ccedric\u201d is not listed in this ladder.";
    OA_CHECK(desk.console.take_notice().text == not_listed);
    OA_CHECK(desk.shows(ladders + "TAK_DUEL2.htm"));

    // A player looked for between two searches of the news with the same words
    // does not start those again.
    desk.press("News&Info");
    desk.settle();
    desk.search("moon");
    OA_CHECK(desk.shows("boneyards/a.htm"));
    desk.press("Ladders");
    desk.settle();
    desk.search("corin");
    desk.press("News&Info");
    desk.settle();
    desk.search("moon");
    OA_CHECK(desk.shows("boneyards/b.htm"));
}

/// The pages about the player show the standing their headline names.
void test_profile(const fs::path& scratch) {
    const fs::path root = scratch / "profile";
    constexpr const char* ladder_page = "boneyards/ladder.htm";
    constexpr const char* own_page = "boneyards/own.htm";
    install(root, ladder_page, "<BODY><$LOGINNAME|nobody$> <$GC|none$> <$ladder_subid|0$></BODY>");
    install(root, own_page, "<BODY><$LOGINNAME|nobody$> <$GC|none$></BODY>");
    const auto list = [&](const char* crusades) {
        return category(1, "About You") + category(2, "Standings") +
               headline(1, 1, "Your Profile", own_page) + headline(2, 1, "Aramon", ladder_page) +
               headline(2, 2, "Taros", ladder_page) + headline(2, 3, crusades, ladder_page);
    };
    install(root, "boneyards/Profile/Profile.def", list("Darien Crusades"));
    install(root, "boneyards/Profile/MGProfile.def", list("Winner Take All"));

    // Every page takes its fonts from the one that opened them last, so this
    // one is ready before the console opens its own.
    Desk desk(root);
    profiles::ProfilePage expected({}, {"HTML_LEFT", "HTML_RIGHT", 301, 239});
    expected.set_font_folder(OA_FONTS_DIR);
    const auto looks = [&](const char* file, const profiles::PageFields& fields) {
        expected.set_file(file);
        expected.load(desk.files, fields);
        return page_samples(expected);
    };
    const auto bare = looks(ladder_page, {});
    OA_CHECK(bare != looks(ladder_page, {{"GC", "11"}}));

    desk.open(ContentsKind::news);
    desk.press("Profile");
    desk.settle();
    OA_CHECK(desk.console.list_shown() == "./boneyards/Profile/Profile.def");
    OA_CHECK(desk.profiles_asked == 1 && desk.shows(own_page));
    OA_CHECK(desk.page() == looks(own_page, {}));

    // The answers: the profile, and the standings on two nations' ladders.
    const Texts profile{{"LOGINNAME", "oa_check"}};
    const Texts aramon{{"GC", "11"}}, taros{{"GC", "44"}};
    auto reply = fields_of(profile);
    desk.on_profile(desk.asking, true, &reply);
    reply = fields_of(aramon);
    desk.on_ladder(desk.asking, 4, 1, &reply);
    reply = fields_of(taros);
    desk.on_ladder(desk.asking, 4, 4, &reply);
    desk.settle();
    OA_CHECK(desk.shows(own_page) && desk.page() == looks(own_page, {{"LOGINNAME", "oa_check"}}));
    OA_CHECK(desk.console.list_shown() == "./boneyards/Profile/Profile.def");
    desk.choose(2);
    const profiles::PageFields first{
        {"LOGINNAME", "oa_check"}, {"GC", "11"}, {"ladder_subid", "1"}
    };
    const profiles::PageFields fourth{
        {"LOGINNAME", "oa_check"}, {"GC", "44"}, {"ladder_subid", "4"}
    };
    OA_CHECK(desk.selected() == 3 && desk.page() == looks(ladder_page, first));
    desk.choose(4);
    OA_CHECK(desk.page() == looks(ladder_page, fourth));
    // A ladder without a standing has the page's own words.
    desk.choose(5);
    OA_CHECK(desk.page() == bare);

    // A side in the Crusades brings the other list.
    desk.press("ActionButton");
    OA_CHECK(desk.console.take_request() == ContentsRequest::edit_profile);
    OA_CHECK(desk.console.take_request() == ContentsRequest::none);
    desk.console.profile_edited();
    OA_CHECK(desk.profiles_asked == 2);
    const Texts sided{{"LOGINNAME", "oa_check"}, {"CRUSADES_ALLEGIANCE", "1"}};
    reply = fields_of(sided);
    desk.on_profile(desk.asking, true, &reply);
    desk.settle();
    OA_CHECK(desk.console.list_shown() == "./boneyards/Profile/MGProfile.def");
    OA_CHECK(desk.shows(own_page) && desk.rows().size() == 3);

    // An answer that comes while another list shows is kept for later.
    desk.served[std::string(kNews) + kNewsList] = parts(1);
    desk.press("News&Info");
    desk.settle();
    desk.on_profile(desk.asking, true, &reply);
    desk.settle();
    OA_CHECK(desk.console.list_shown() == std::string(kNews) + kNewsList);
}

/// What the buttons ask for, and how they stand in and out of the Crusades.
void test_ways_out(const fs::path& scratch) {
    const fs::path root = scratch / "ways";
    fs::create_directories(root);
    Desk desk(root);
    desk.record.matchmaking_enabled = true;
    OA_CHECK(desk.console.screen().empty() && !desk.console.leaves());
    for (const bool crusades : {false, true})
        for (const auto kind : {ContentsKind::news, ContentsKind::help}) {
            const std::string own = kind == ContentsKind::news ? "bynniconsole" : "byhelpconsole";
            desk.open(kind, crusades);
            const auto in_crusades = [&] {
                return desk.at("WarRoom").help.text.text == "Crusades War Room";
            };
            OA_CHECK(desk.console.is_open() && in_crusades() == crusades);
            OA_CHECK(desk.console.screen() == own && desk.console.holds(own));
            OA_CHECK(!desk.console.holds("byladdersearchdialogue"));
            // The console it opened from is gone; the map stays under it.
            OA_CHECK(!desk.console.holds("bywarconsole") && desk.console.holds("bymetaconsole"));
            OA_CHECK((desk.at("Quickplay").state == 0) == crusades);
            const std::string pictures = desk.at("WarRoom").frames.at(0).gaf.text;
            OA_CHECK(pictures.empty() != crusades);
            for (const auto& [button, asked] :
                 {std::pair{"WarRoom", ContentsRequest::war_room},
                  {"Metagame", ContentsRequest::map},
                  {"Quickplay", ContentsRequest::quick_play}}) {
                desk.press(button);
                OA_CHECK(desk.console.take_request() == asked);
                OA_CHECK(desk.console.take_request() == ContentsRequest::none);
            }
            // Each opens the other in its place, still in the Crusades or out of them.
            desk.press("Help");
            OA_CHECK(desk.console.screen() != own && in_crusades() == crusades);
            OA_CHECK(!desk.console.holds(own) && !desk.console.leaves());
            desk.press("Back");
            OA_CHECK(desk.console.leaves() && !desk.console.leaves());
            desk.console.dismiss();
            OA_CHECK(desk.console.leaves());
        }
    // Without the queue Quick Play is not offered.
    desk.record.matchmaking_enabled = false;
    desk.open(ContentsKind::news);
    OA_CHECK(desk.at("Quickplay").state == 0);
    OA_CHECK(desk.at("Quickplay").help.text.text == "Quick Play (Coming Soon)");
    // Houses are not there to be chosen.
    OA_CHECK(desk.at("House").state == 0);

    desk.console.tell("The server is going down.");
    OA_CHECK(desk.console.take_notice().text == "The server is going down.");
    desk.console.close();
    OA_CHECK(!desk.console.is_open() && desk.console.screen().empty());
    OA_CHECK(desk.console.lists().empty() && desk.console.pictures().empty());
}

} // namespace

int main() {
    const auto scratch = oa::test::make_scratch_directory("oa-kingdoms-contents-console");
    test_category_presses(scratch);
    test_arrivals(scratch);
    test_links_and_pictures(scratch);
    test_searches(scratch);
    test_profile(scratch);
    test_ways_out(scratch);
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    return oa::test::check_exit_status();
}
