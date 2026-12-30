// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The films of the two campaigns, in the application and without a window.
// Before a chapter come its side's film and its own; after a won chapter comes
// the film the installation has for it, which is one chapter's of the Book of
// Darien. The side is the one the mission file names for its first player, and
// a film is a file in Movies. One argument selects the part to run.

#include "campaign.hpp"
#include "match_end.hpp"
#include "runtime.hpp"
#include "skirmish.hpp"

#include "oa/kingdoms/app/start.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/make_link.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

namespace app = oa::kingdoms::app;
namespace fs = std::filesystem;
using Kind = app::MenuEvent::Kind;
using Screen = oa::kingdoms::ui::screens_campaign::Screen;
using Lines = std::vector<std::string>;

constexpr const char* darien = "book of darien.tdf";
constexpr const char* plague = "the iron plague.tdf";
constexpr std::string_view film_report = "Campaign movie ";
const app::MenuEvent escape{Kind::key, 0, 0, app::menu_keys::escape};

/// Prepares a run without a window, sound or the start's own movie.
void prepare(app::Runtime& run, const fs::path& folder, const fs::path& home) {
    run.folder = folder;
    run.profiles = home;
    run.headless = true;
    run.seed = 7;
    run.preferences_file = home / "options";
    run.skip_intro = true;
    run.cinema.muted = true;
    run.frame_limit = 64;
}

/// The films a run reported, in order, each with how it ended.
Lines films(const app::Runtime& run) {
    Lines found;
    for (const auto& line : run.pending)
        if (line.starts_with(film_report))
            found.push_back(line.substr(film_report.size()));
    return found;
}

/// Compares the reported films and prints the whole report when they differ.
void expect_films(const app::Runtime& run, const Lines& expected) {
    const auto found = films(run);
    if (found != expected)
        for (const auto& line : run.pending)
            std::fprintf(stderr, "report: %.200s\n", line.c_str());
    OA_CHECK(found == expected);
}

/// Position of the first report that holds a text, past the end when none does.
std::size_t line_of(const app::Runtime& run, std::string_view text) {
    const auto at = std::find_if(run.pending.begin(), run.pending.end(), [&](const auto& line) {
        return line.find(text) != std::string::npos;
    });
    return static_cast<std::size_t>(at - run.pending.begin());
}

/// Plays one chapter of the Book of Darien from its loading to Proceed.
struct Walk {
    fs::path home{oa::test::make_scratch_directory("kingdoms-films")};
    app::Runtime run{quiet};

    /// @param folder installation
    /// @param page chapter, counted from one
    /// @param keys keys waiting for the first film, after the one that leaves the story's
    /// @param won how the chapter ends
    Walk(
        const fs::path& folder,
        uint32_t page,
        std::initializer_list<app::MenuEvent> keys = {},
        bool won = true
    ) {
        prepare(run, folder, home);
        run.progress[{"Walker", darien}] = page;
        run.campaign_walk = true;
        run.campaign_chapters = 1;
        run.campaign_defeat = !won;
        // The story's own film comes first, as on any first visit to the book.
        run.cinema.input = {escape};
        run.cinema.input.insert(run.cinema.input.end(), keys);
        auto hooks = run.game_hooks();
        const bool walked = hooks.create(hooks.context);
        if (!walked)
            std::fprintf(stderr, "walk: %s\n", run.problem.c_str());
        OA_CHECK(walked && run.problem.empty());
    }

    ~Walk() { fs::remove_all(home); }

    Walk(const Walk&) = delete;
    Walk& operator=(const Walk&) = delete;
};

/// Chapter 24 has a film before it and one after its victory, whose panel waits for it.
void after_victory(const fs::path& folder) {
    const Walk whole(folder, 24);
    expect_films(
        whole.run,
        {"Movies\\ARAMON.bik: finished",
         "movies/takmission24_mt.bik: finished",
         "movies/posttakmission24_mt.bik: finished"}
    );
    const auto film = line_of(whole.run, "Campaign movie movies/posttakmission24_mt.bik");
    OA_CHECK(line_of(whole.run, "Ready for play.") < film);
    OA_CHECK(film < line_of(whole.run, "Opened guis/VictoryARA.gui"));
    OA_CHECK(line_of(whole.run, "Opened guis/VictoryARA.gui") < whole.run.pending.size());
}

/// Escape leaves a film. Before a chapter it leaves out the film that would follow.
void skipped(const fs::path& folder) {
    const Walk both(folder, 24, {escape, escape});
    expect_films(
        both.run, {"Movies\\ARAMON.bik: skipped", "movies/posttakmission24_mt.bik: skipped"}
    );
    OA_CHECK(both.run.cinema.input.empty());
    // The first chapter has no film after it.
    const Walk first(folder, 1, {escape});
    expect_films(
        first.run,
        {"Movies\\ARAMON.bik: skipped", "movies/posttakmission01_mt.bik: not in this installation"}
    );
    OA_CHECK(line_of(first.run, "Opened guis/VictoryARA.gui") < first.run.pending.size());
    // A lost chapter shows its films again on Proceed, once, and has none of its own.
    const Walk lost(folder, 1, {escape, escape}, false);
    expect_films(lost.run, {"Movies\\ARAMON.bik: skipped", "Movies\\ARAMON.bik: skipped"});
    OA_CHECK(line_of(lost.run, "Opened guis/Defeat.gui") < lost.run.pending.size());
}

/// An installation without its Movies folder plays the chapter without films.
void missing(const fs::path& folder) {
    const auto bare = oa::test::make_scratch_directory("kingdoms-no-films");
    for (const auto& entry : fs::directory_iterator(folder))
        if (entry.path().filename() != "Movies")
            oa::test::bring_in(entry.path(), bare / entry.path().filename());
    {
        const Walk walk(bare, 24);
        expect_films(
            walk.run,
            {"Movies\\ARAMON.bik: not in this installation",
             "movies/takmission24_mt.bik: not in this installation",
             "movies/posttakmission24_mt.bik: not in this installation"}
        );
        OA_CHECK(line_of(walk.run, "Ready for play.") < walk.run.pending.size());
        OA_CHECK(line_of(walk.run, "Opened guis/VictoryARA.gui") < walk.run.pending.size());
    }
    fs::remove_all(bare);
}

/// Drives the book as a player does.
struct Desk {
    fs::path home{oa::test::make_scratch_directory("kingdoms-films-book")};
    app::Runtime run{quiet};
    oa::app::GameHooks hooks{};

    explicit Desk(const fs::path& folder) {
        prepare(run, folder, home);
        hooks = run.game_hooks();
        OA_CHECK(hooks.create(hooks.context));
    }

    ~Desk() { fs::remove_all(home); }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void send(std::initializer_list<app::MenuEvent> events) {
        run.cinema.input = events;
        OA_CHECK(hooks.receive_input(hooks.context));
    }

    void key(int32_t code) { send({{Kind::key, 0, 0, code}, {Kind::key_up, 0, 0, code}}); }

    void click(int32_t x, int32_t y) {
        send({{Kind::move, x, y}, {Kind::press, x, y}, {Kind::release, x, y}});
    }

    /// Runs one frame of the battle.
    void step() { OA_CHECK(hooks.step(hooks.context)); }
};

/// Play in the book shows the side's film, then the chapter's own, before the load.
void book(const fs::path& folder) {
    Desk desk(folder);
    desk.click(320, 300);
    desk.key('a');
    desk.key(app::menu_keys::enter);
    desk.key(app::menu_keys::enter);
    OA_CHECK(desk.run.story != nullptr);
    if (!desk.run.story)
        return;
    OA_CHECK(desk.run.story->journal.screen == Screen::loading && desk.run.battle);
    expect_films(
        desk.run, {"Movies\\ARAMON.bik: finished", "movies/takmission01_mt.bik: finished"}
    );
    OA_CHECK(line_of(desk.run, "movies/takmission01_mt.bik") < line_of(desk.run, "LoadScreen"));
    // Restart shows them again, as the game loads the chapter anew.
    OA_CHECK(desk.run.showing_battle);
    desk.step();
    desk.key(app::menu_keys::enter);
    desk.step();
    desk.key(app::menu_keys::f1);
    desk.step();
    desk.click(256, 204);
    desk.step();
    desk.run.pending.clear();
    // The first of the two films takes the key that waits behind the button.
    desk.send({{Kind::move, 325, 200}, {Kind::press, 325, 200}, {Kind::release, 325, 200}, escape});
    desk.step();
    expect_films(desk.run, {"Movies\\ARAMON.bik: skipped"});
    OA_CHECK(desk.run.battle != nullptr);
}

/// Loading a saved chapter shows its films before the battle returns.
void saved(const fs::path& folder) {
    Desk desk(folder);
    desk.click(320, 300);
    desk.key('a');
    desk.key(app::menu_keys::enter);
    desk.send({{Kind::key, 0, 0, app::menu_keys::enter}, escape});
    expect_films(desk.run, {"Movies\\ARAMON.bik: skipped"});
    OA_CHECK(desk.run.showing_battle);
    desk.step();
    desk.key(app::menu_keys::enter);
    desk.step();
    desk.key(app::menu_keys::f1);
    desk.step();
    desk.click(424, 204);
    desk.key('f');
    desk.key(app::menu_keys::enter);
    desk.step();
    OA_CHECK(line_of(desk.run, "Saved chapter to ") < desk.run.pending.size());
    desk.key(app::menu_keys::f1);
    desk.step();
    desk.click(340, 204);
    desk.run.pending.clear();
    desk.key(app::menu_keys::enter);
    expect_films(
        desk.run, {"Movies\\ARAMON.bik: finished", "movies/takmission01_mt.bik: finished"}
    );
    const auto restored = line_of(desk.run, "Restored chapter at tick ");
    OA_CHECK(line_of(desk.run, "movies/takmission01_mt.bik") < restored);
    OA_CHECK(restored < desk.run.pending.size());
    OA_CHECK(desk.run.showing_battle && desk.run.battle);
}

/// The alternate ending's mission has no film: its side's plays and the load follows.
void alternate(const fs::path& folder) {
    Desk desk(folder);
    desk.run.progress[{"a", plague}] = 25;
    desk.click(320, 300);
    desk.key('a');
    desk.click(368, 236);
    desk.key(app::menu_keys::enter);
    OA_CHECK(desk.run.story && desk.run.story->journal.page() == 25);
    if (!desk.run.story)
        return;
    desk.send(
        {{Kind::key, 0, 0, app::menu_keys::left_shift}, {Kind::key, 0, 0, app::menu_keys::enter}}
    );
    OA_CHECK(desk.run.story->journal.launch_mission() == "takx26_dh");
    expect_films(
        desk.run, {"Movies\\CREON.bik: finished", "movies/takx26_dh.bik: not in this installation"}
    );
    OA_CHECK(desk.run.story->journal.screen == Screen::loading && desk.run.battle);
}

/// Escape under "Victory" of the last chapter opens its results, and the next Escape plays the
/// ending on the way to the main menu, once. Main Menu itself plays none, as in the game.
void ending(const fs::path& folder) {
    constexpr uint32_t last_page = 48;
    constexpr int32_t far_off = 1 << 20;
    const app::MenuEvent pad_b{.kind = Kind::pad, .key = 1};
    const Lines whole{
        "Movies\\Victory.bik: finished",
        "Movies\\Credits.bik: finished",
        "Movies\\PostTakCredits.bik: finished"
    };

    const struct {
        const char* name;
        app::MenuEvent press;
        bool button;
    } ways[]{{"Escape", escape, false}, {"B", pad_b, false}, {"Main Menu", escape, true}};

    for (const auto& way : ways) {
        Desk desk(folder);
        auto& run = desk.run;
        run.progress[{"a", darien}] = last_page;
        desk.click(320, 300);
        desk.key('a');
        desk.key(app::menu_keys::enter);
        desk.send({{Kind::key, 0, 0, app::menu_keys::enter}, escape});
        OA_CHECK(run.showing_battle && run.battle);
        if (!run.battle)
            return;
        desk.step();
        // Enter leaves the loading picture.
        desk.key(app::menu_keys::enter);
        desk.step();
        // The chapter is won, and its statistics are hours away.
        OA_CHECK(app::arm_campaign_result(*run.battle, true));
        auto& game = const_cast<oa::kingdoms::KingdomsGame&>(*app::battle_game(*run.battle));
        game.finish_clock = far_off;
        desk.step();
        OA_CHECK(run.showing_battle && !run.match);
        desk.send({way.press});
        desk.step();
        OA_CHECK(run.match && !run.showing_battle && run.match->panel_name() == "VictoryARA");
        if (!run.match) {
            std::fprintf(stderr, "%s did not open the results\n", way.name);
            return;
        }
        run.pending.clear();
        auto held = escape;
        held.repeat = true;
        desk.send({held});
        OA_CHECK(run.match != nullptr && films(run).empty());
        if (way.button)
            desk.click(88, 432);
        else
            desk.send({way.press});
        OA_CHECK(!run.match && !run.battle && run.oa_screens->screen_id() == "mainmenu1");
        expect_films(run, way.button ? Lines{} : whole);
    }
}

} // namespace

int main(int argc, char** argv) {
    const auto folder = oa::test::require_kingdoms_game_directory("the campaign films");
    const std::string_view part = argc > 1 ? argv[1] : "";
    // The battle menu saves into the player's own folder, so the run has one of its own.
    namespace prefs = oa::platform::preferences;
    const auto root = oa::test::make_scratch_directory("kingdoms-campaign-films-player");
    prefs::use_location_roots(
        prefs::LocationLayout::linux, {.config_home = root / "config", .home = root}
    );
    if (part == "victory")
        after_victory(folder);
    else if (part == "skipped")
        skipped(folder);
    else if (part == "missing")
        missing(folder);
    else if (part == "book")
        book(folder);
    else if (part == "saved")
        saved(folder);
    else if (part == "ending")
        ending(folder);
    else if (part == "alternate")
        alternate(folder);
    else
        OA_CHECK(false);
    prefs::use_location_roots(prefs::LocationLayout::host);
    std::error_code error;
    fs::remove_all(root, error);
    return oa::test::check_exit_status();
}
