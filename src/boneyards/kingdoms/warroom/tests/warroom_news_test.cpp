// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The news, the ladders, the player's profile and the help on the game's
// multiplayer screens, driven by a Rover replay through the War Room session:
// every control of the three panels, from the War Room and from the Crusades,
// every page the installed lists name, and the pages after the War Room's boxes
// with pages of their own have closed. Everything is done with the pointer and
// the keys.

#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/screens/contents.hpp"
#include "oa/boneyards/war_room_stage.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards::war_room_stage;
namespace contents = oa::boneyards::screens;
namespace profiles = oa::boneyards::kingdoms_ui_screens_by_profile;
using Samples = std::vector<uint16_t>;

constexpr const char* kReplay = OA_NEWS_TEST_DATA "/kingdoms_news.replay";
constexpr std::string_view kWarRoom = "bywarconsole";
constexpr std::string_view kCrusadesRoom = "bymetawarconsole";
constexpr std::string_view kMap = "bymetaconsole";
constexpr std::string_view kNews = "bynniconsole";
constexpr std::string_view kHelp = "byhelpconsole";
constexpr std::string_view kSearch = "byladdersearchdialogue";
constexpr std::string_view kProfile = "byprofileeditdialogue";
constexpr std::string_view kQuickPlay = "oa_by_quickplay";
constexpr std::string_view kPlayer = "byviewprofiledialogue";
constexpr std::string_view kGathering = "byviewgatheringdialogue";
/// A page of Help with rules 280 pixels wide between its parts.
constexpr const char* kRuledPage = "Boneyards\\Help\\Help14.htm";

/// A stage on a replayed session, in the War Room.
struct Yard : public Replayed, public Stage {
    Yard(oa::AssetStore& files, const char* install)
        : Replayed(kReplay, install), Stage(
                                          files,
                                          session.dialogue(),
                                          [this](uint32_t now) { session.pump(now); },
                                          [this] { return &session.dialogue(); }
                                      ) {
        step(20);
        OA_CHECK(on(kWarRoom));
    }

    /// Presses a control and lets what it asked for come.
    void go(std::string_view control) {
        click(control);
        step(8);
    }

    /// Presses a row of the list of headlines.
    void go_row(int32_t index) {
        const Widget& list = at("List");
        click(Point{list.x + 40, list.y + 17 * index + 8});
        step(8);
    }

    /// The middle of the cell of a list that shows some words.
    [[nodiscard]] Point cell(std::string_view list, std::string_view words) const {
        for (const Widget& w : at(list).children)
            if (w.enabled != 0 && !w.texts.empty() && w.texts.front().text.text == words)
                return {w.x + w.width / 2, w.y + w.height / 2};
        std::fprintf(stderr, "no row %s\n", std::string(words).c_str());
        OA_CHECK(false);
        return {};
    }

    /// The words of the notice in front, which is closed.
    std::string told() {
        std::string words;
        for (const char* label : {"Message", "HelpText"})
            if (words.empty() && find(label) != nullptr)
                words = text(label);
        click("Ok");
        step(2);
        return words;
    }

    /// Searches for some words.
    void look_for(std::string_view words) {
        go("ActionButton");
        OA_CHECK(on(kSearch));
        screens.type(words);
        key(kEnter);
        step(8);
    }

    [[nodiscard]] Samples page() {
        Samples samples;
        for (const auto& picture : session.dialogue().pictures())
            samples.insert(samples.end(), picture.samples.begin(), picture.samples.end());
        return samples;
    }

    /// The help shown while the pointer rests on a control.
    [[nodiscard]] std::string help(std::string_view control) {
        (void)screens.hover(centre(control).x, centre(control).y);
        return text("HelpText");
    }
};

/// The news: its headlines, its pages by row and by link, the page's slider,
/// and its search.
void check_news(Yard& yard) {
    yard.go("News");
    OA_CHECK(yard.on(kNews));
    OA_CHECK(yard.rows("List") == (Rows{"The Realm", "Harvest Home", "Siege Lifted", "The Arena"}));
    OA_CHECK(yard.at("News&Info").state == 1 && yard.at("Ladders").state == 2);
    // The headline whose page opened by itself is shaded.
    OA_CHECK(yard.at("List").selection == 1);
    // Words begin after the arrow, which stands at the row's edge.
    const Widget& list = yard.at("List");
    const auto arrow = std::ranges::find_if(list.children, [](const Widget& w) {
        return w.enabled != 0 && !w.frames.empty() &&
               w.frames.front().sequence.text == "Icon_Arrow_Down";
    });
    OA_CHECK(arrow != list.children.end() && arrow->x == list.x && arrow->y == list.y + 2);
    const auto words = std::ranges::find_if(list.children, [](const Widget& w) {
        return !w.texts.empty() && w.texts.front().text.text == "The Realm";
    });
    OA_CHECK(words != list.children.end() && words->x == list.x + 14);

    const Samples harvest = yard.page();
    yard.go_row(2);
    const Samples siege = yard.page();
    OA_CHECK(!siege.empty() && siege != harvest);
    OA_CHECK(yard.at("List").selection == 2);
    yard.go_row(1);
    OA_CHECK(yard.page() == harvest);
    // The link of that page, found by pressing down its left column.
    const Widget left = yard.at("HTML_LEFT");
    for (int32_t y = 0; y < 100 && yard.page() == harvest; y += 4) {
        yard.click(Point{left.x + 20, left.y + y});
        yard.step(4);
    }
    OA_CHECK(yard.page() == siege);

    yard.go_row(3);
    OA_CHECK(yard.rows("List").size() == 5);
    const Samples arena = yard.page();
    OA_CHECK(yard.at("HTMLSlider").width > 0);
    // The slider's lower button moves the page.
    const Widget track = yard.at("HTMLSlider");
    yard.click(Point{track.x + track.width / 2, track.y + track.height - 10});
    yard.step(2);
    OA_CHECK(yard.page() != arena && yard.session.dialogue().scroll().position == 1);
    // The trough moves a window of text, stopping at either end.
    OA_CHECK(track.step == 79);
    const auto last = yard.session.dialogue().scroll().last;
    OA_CHECK(last > 2 && last <= 79);
    yard.click(Point{track.x + track.width / 2, track.y + track.height / 2});
    OA_CHECK(yard.session.dialogue().scroll().position == last);
    yard.click(Point{track.x + track.width / 2, track.y + track.height / 2});
    OA_CHECK(yard.session.dialogue().scroll().position == 0 && yard.page() == arena);

    // Twice the same words go from one article to the next.
    yard.look_for("feast");
    OA_CHECK(yard.on(kNews) && yard.page() == harvest);
    yard.look_for("feast");
    OA_CHECK(yard.page() == arena);
    yard.look_for("dragons");
    OA_CHECK(yard.told() == "Could not find keyword: dragons");
    OA_CHECK(yard.on(kNews) && yard.page() == arena);
    yard.go("ActionButton");
    OA_CHECK(yard.on(kSearch));
    // The second Escape finds no box, and the news stay.
    for (int press = 0; press < 2; ++press) {
        yard.key(kEscape);
        OA_CHECK(yard.on(kNews));
    }
    // The entry takes sixteen characters.
    yard.go("ActionButton");
    yard.screens.type("a word far too long");
    OA_CHECK(yard.typed("Name") == "a word far too l");
    yard.go("Cancel");
    OA_CHECK(yard.on(kNews) && yard.page() == arena);
}

/// The ladders, and a player found and not found on one.
void check_ladders(Yard& yard) {
    yard.go("Ladders");
    OA_CHECK(yard.on(kNews) && yard.at("Ladders").state == 1);
    OA_CHECK((yard.rows("List") == Rows{"Two Player", "Duel", "Three Player", "Clash of Nations"}));
    OA_CHECK(yard.help("ActionButton") == "Search Ladders");
    const Samples first = yard.page();
    yard.look_for("kirenna");
    const Samples second = yard.page();
    OA_CHECK(yard.on(kNews) && second != first);
    // Nothing behind the notice works until it is answered.
    std::vector<Point> behind;
    for (const char* control : {"News&Info", "Profile", "ActionButton", "WarRoom", "Back"})
        behind.push_back(yard.centre(control));
    yard.look_for("kelda");
    OA_CHECK(!yard.on(kNews));
    for (const Point place : behind) {
        yard.click(place);
        yard.step(8);
        OA_CHECK(!yard.on(kNews) && yard.session.status().open);
    }
    OA_CHECK(yard.told() == "User \u201ckelda\u201d is not listed in this ladder.");
    OA_CHECK(yard.on(kNews) && yard.page() == second);
}

/// The player's own pages, and the profile dialogue over them.
void check_profile(Yard& yard) {
    yard.go("Profile");
    OA_CHECK(yard.on(kNews) && yard.at("Profile").state == 1);
    OA_CHECK(
        (yard.rows("List") ==
         Rows{"About You ...", "Your Profile", "Darien Crusades", "Ladder Standings"})
    );
    OA_CHECK(yard.help("ActionButton") == "Edit Profile");
    const Samples own = yard.page();
    yard.go("ActionButton");
    OA_CHECK(yard.on(kProfile));
    yard.key(kEscape);
    yard.step(8);
    OA_CHECK(yard.on(kNews) && yard.page() == own);
}

/// The help, and its search on the installed pages.
void check_help(Yard& yard) {
    yard.go("Help");
    OA_CHECK(yard.on(kHelp));
    OA_CHECK(yard.rows("List").at(0) == "Getting Started");
    OA_CHECK(yard.rows("List").at(1) == "Where Do I Begin?");
    const Samples first = yard.page();
    yard.look_for("locator");
    OA_CHECK(yard.on(kHelp) && yard.page() != first);
    const auto rows = yard.rows("List");
    OA_CHECK(std::ranges::find(rows, "Locator") != rows.end());
}

/// Over and over, a player's profile box and a gathering's box are opened and
/// closed, and then each page is opened. Leaving the War Room closes the
/// gathering's page with its fonts, and the other pages go on with their own.
///
/// @param rounds how often
/// @param[in,out] first the pages as they were shown first, which every later
///     round shows again; empty before the first round
void check_pages_after_boxes(Yard& yard, int rounds, std::vector<Samples>& first) {
    // A page keeps the letters it has opened. The news alone are met before the
    // first box closes, so the pages after it open new ones.
    yard.go("News");
    OA_CHECK(yard.on(kNews));
    yard.go("WarRoom");
    for (int round = 0; round < rounds; ++round) {
        std::vector<Samples> shown;
        OA_CHECK(yard.on(kWarRoom));
        yard.click("People");
        const Point person = yard.cell("PeopleList", "oa_check");
        yard.click(person);
        yard.click(person);
        yard.step(8);
        OA_CHECK(yard.on(kPlayer));
        shown.push_back(yard.page());
        yard.key(kEscape);
        OA_CHECK(yard.on(kWarRoom));

        yard.click("Gatherings");
        yard.click(yard.cell("ChatRoomList", "Great Hall"), true);
        yard.click("1");
        yard.step(2);
        OA_CHECK(yard.on(kGathering));
        shown.push_back(yard.page());
        yard.key(kEscape);

        for (const char* tab : {"News", "Ladders", "Profile", "Help"}) {
            yard.go(tab);
            OA_CHECK(yard.on(std::string_view(tab) == "Help" ? kHelp : kNews));
            shown.push_back(yard.page());
        }
        yard.go("WarRoom");
        OA_CHECK(std::ranges::none_of(shown, &Samples::empty));
        if (first.empty())
            first = shown;
        OA_CHECK(shown == first);
    }
}

/// Every control of a console: what each leads to, and nothing for the rest.
void check_controls(Yard& yard, std::string_view screen, bool crusades) {
    const std::string_view room = crusades ? kCrusadesRoom : kWarRoom;
    const std::string_view other = screen == kNews ? kHelp : kNews;
    const auto return_here = [&] {
        if (yard.screens.current() == room || yard.screens.current() == kMap)
            yard.go(screen == kNews ? "News" : "Help");
        else if (yard.screens.current() == other)
            yard.go("Help");
        else if (yard.screens.current() != screen)
            yard.key(kEscape);
        yard.step(4);
        OA_CHECK(yard.on(screen));
    };
    std::vector<std::string> controls;
    for (const Widget& control : yard.screens.controls())
        controls.push_back(control.name.text);
    OA_CHECK(controls.size() > 8);
    for (const std::string& control : controls) {
        if (control.empty() || control == "Back" || yard.find(control) == nullptr)
            continue;
        std::string_view wanted = screen;
        if (control == "WarRoom")
            wanted = room;
        else if (control == "Metagame")
            wanted = kMap;
        else if (control == "Help")
            wanted = other;
        else if (control == "Quickplay" && !crusades)
            wanted = kQuickPlay;
        else if (control == "ActionButton")
            wanted = yard.at("ActionButton").help.text.text == "Edit Profile" ? kProfile : kSearch;
        yard.go(control);
        if (!yard.on(wanted)) {
            const Widget* pressed = yard.find(control);
            std::fprintf(
                stderr,
                "control %s, state %d, help %s\n",
                control.c_str(),
                pressed != nullptr ? pressed->state : -1,
                pressed != nullptr ? pressed->help.text.text.c_str() : ""
            );
            OA_CHECK(false);
        }
        // Quick Play stands over the War Room, and the map opens by itself.
        if (wanted == kQuickPlay) {
            yard.key(kEscape);
            yard.step(4);
            OA_CHECK(yard.on(kWarRoom));
        }
        if (wanted == kMap && !crusades) {
            yard.go("WarRoom");
            yard.go("Ok");
            OA_CHECK(yard.on(kWarRoom));
        }
        return_here();
    }
}

/// A picture of one red pixel, a PNG file.
constexpr auto kDot = std::to_array<uint8_t>({
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48,
    0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00,
    0x00, 0x90, 0x77, 0x53, 0xde, 0x00, 0x00, 0x00, 0x0c, 0x49, 0x44, 0x41, 0x54, 0x78,
    0xda, 0x63, 0xf8, 0xcf, 0xc0, 0x00, 0x00, 0x03, 0x01, 0x01, 0x00, 0xf7, 0x03, 0x41,
    0x43, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
});

/// The visible part of a page at every position of its slider, a row after another.
std::vector<std::vector<uint16_t>> rows_of(profiles::ProfilePage& page) {
    std::vector<std::vector<uint16_t>> rows;
    for (int32_t position = 0; position <= page.last(); ++position) {
        page.scroll_to(position);
        const auto parts = page.pictures();
        for (int32_t row = 0; row < parts.front().height; ++row) {
            auto& line = rows.emplace_back();
            for (const auto& part : parts) {
                const auto from = part.samples.begin() + std::ptrdiff_t{row} * part.width;
                line.insert(line.end(), from, from + part.width);
            }
        }
    }
    return rows;
}

/// Shows a Help page whose text a rule 280 pixels wide divides: FOG.PNG, a picture
/// the game does not install. The fill in its place is 256 pixels wide, as wide as
/// the original draws any picture of a page.
void check_rule(const oa::AssetStore& files) {
    const std::string fonts =
        oa::platform::path_to_utf8(oa::platform::text_font::bundled_font_directory());
    profiles::ProfilePage page(kRuledPage, {"HTML_LEFT", "HTML_RIGHT", 301, 239});
    page.set_font_folder(fonts);
    page.load(files, {});
    const auto missing = page.missing_pictures();
    const auto rule = std::ranges::find_if(missing, [](const std::string& name) {
        return name.ends_with("FOG.PNG");
    });
    OA_CHECK(rule != missing.end());
    if (rule == missing.end())
        return;
    const auto filled = rows_of(page);

    // With one pixel in the rule's place the page keeps its lines, and what
    // changes is the fill.
    const auto file = std::filesystem::temp_directory_path() / "oa-warroom-news-rule.png";
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char*>(kDot.data()), kDot.size());
    page.take_picture(*rule, oa::platform::path_to_utf8(file));
    std::filesystem::remove(file);
    const auto bare = rows_of(page);
    OA_CHECK(bare.size() == filled.size());
    if (bare.size() != filled.size())
        return;
    std::size_t first = SIZE_MAX, last = 0;
    for (std::size_t row = 0; row < bare.size(); ++row)
        for (std::size_t column = 0; column < bare[row].size(); ++column)
            if (bare[row][column] != filled[row][column]) {
                first = std::min(first, column);
                last = std::max(last, column);
            }
    const std::size_t wide = first == SIZE_MAX ? 0 : last - first + 1;
    if (wide != 256)
        std::fprintf(stderr, "the rule is %zu wide\n", wide);
    OA_CHECK(wide == 256);
}

/// Finds every page a list names among the installed files and lays it out.
/// @return how many there were
int check_pages(const oa::AssetStore& files, std::string_view list) {
    const auto read = files.read_if_present(list, oa::LoosePolicy::prefer_loose);
    OA_CHECK(read.has_value());
    if (!read)
        return 0;
    const auto all = std::make_unique<contents::Contents>();
    contents::contents_read_records(
        {reinterpret_cast<const char*>(read->bytes.data()), read->bytes.size()}, all.get()
    );
    int pages = 0;
    for (std::size_t at = 0; at < all->category_count; ++at) {
        const auto& category = all->categories[at];
        for (std::size_t line = 0; line < category.headline_count; ++line) {
            const std::string file = category.headlines[line].locator;
            if (file.starts_with('#'))
                continue;
            ++pages;
            const std::string fonts =
                oa::platform::path_to_utf8(oa::platform::text_font::bundled_font_directory());
            const bool installed =
                files.read_if_present(file, oa::LoosePolicy::prefer_loose).has_value();
            profiles::ProfilePage page(file, {"HTML_LEFT", "HTML_RIGHT", 301, 239});
            page.set_font_folder(fonts);
            page.load(files, {});
            const auto& samples = page.pictures().front().samples;
            const bool drawn =
                std::ranges::any_of(samples, [](uint16_t sample) { return sample != 0x7c1f; });
            // Many of the pages name a rule, FOG.PNG, that the game does not
            // install. Every picture that is installed is shown.
            const auto missing = page.missing_pictures();
            const bool shown = std::ranges::none_of(missing, [&](std::string name) {
                std::ranges::replace(name, '\\', '/');
                return files.read_if_present(name, oa::LoosePolicy::prefer_loose).has_value();
            });
            if (!installed || !drawn || !shown)
                std::fprintf(stderr, "page %s\n", file.c_str());
            OA_CHECK(installed && drawn && shown);
        }
    }
    return pages;
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room's news and help");
    const std::string install = oa::platform::path_to_utf8(folder);
    oa::AssetStore files(folder);
    files.discover(oa::kingdoms_discovery_plan());
    {
        Yard yard(files, install.c_str());
        check_news(yard);
        check_ladders(yard);
        check_profile(yard);
        check_controls(yard, kNews, false);
        check_help(yard);
        check_controls(yard, kHelp, false);
        // Escape stays, and the way out leaves the Boneyards.
        yard.key(kEscape);
        OA_CHECK(yard.on(kHelp));
        yard.go("Back");
        OA_CHECK(yard.on("selectgame") && !yard.screens.in_war_room());
        yard.session.leave();
        OA_CHECK(yard.dialogue.screen().empty());
    }
    {
        Yard yard(files, install.c_str());
        yard.go("Metagame");
        OA_CHECK(yard.on(kMap));
        yard.go("News");
        OA_CHECK(yard.on(kNews) && yard.help("WarRoom") == "Crusades War Room");
        OA_CHECK(yard.help("Metagame") == "Map of Darien" && yard.at("Quickplay").state == 0);
        check_controls(yard, kNews, true);
        yard.go("WarRoom");
        OA_CHECK(yard.on(kCrusadesRoom));
        yard.go("Help");
        OA_CHECK(yard.on(kHelp) && yard.help("WarRoom") == "Crusades War Room");
        check_controls(yard, kHelp, true);
    }
    // Fifty rounds in five visits: a replay answers 64 downloads, and a round
    // makes three.
    std::vector<Samples> pages;
    for (int visit = 0; visit < 5; ++visit) {
        Yard yard(files, install.c_str());
        check_pages_after_boxes(yard, 10, pages);
    }
    // The lists have as many pages as they name: the ladders' are all remote.
    check_rule(files);
    OA_CHECK(check_pages(files, "boneyards/Help/Help.def") == 35);
    OA_CHECK(check_pages(files, "boneyards/Profile/Profile.def") == 8);
    OA_CHECK(check_pages(files, "boneyards/Profile/MGProfile.def") == 8);
    OA_CHECK(check_pages(files, "boneyards/Ladders/Ladders.def") == 0);
    return oa::test::check_exit_status();
}
