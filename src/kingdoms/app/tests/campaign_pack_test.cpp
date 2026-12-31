// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// An installed campaign played as a player does: chosen in the book, started,
// saved, won by its own rules and closed, with progress of its own. Without
// arguments the campaign is made up from two missions of the installation.
// Given a Maps folder and a pack's id, the first mission of that campaign is
// played instead and its pictures are written.

#include "campaign.hpp"
#include "match_setup.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "skirmish.hpp"

#include "oa/app/mod_profile.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/map_pack/campaign.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

namespace app = oa::kingdoms::app;
namespace fs = std::filesystem;
using Kind = app::MenuEvent::Kind;
using Screen = oa::kingdoms::ui::screens_campaign::Screen;

/// The shell of every run here, which does nothing for them.
oa::test::QuietGameServices quiet{};

constexpr const char* darien = "book of darien.tdf";
constexpr std::string_view player = "a";
/// How long a mission runs before its enemies are taken away, in ticks.
constexpr uint32_t usual_ticks = 90;
/// The frames a mission has to notice that it is won.
constexpr int most_frames = 1800;
/// The frames a unit has to walk to the place that wins its mission.
constexpr int most_walking_frames = 9000;
/// A hit no unit stands, and the kind of a plain blow.
constexpr int32_t deadly_hit = 30000;
constexpr uint32_t blow = 1;
/// The frames between one look for enemies to take away and the next.
constexpr int frames_between_waves = 120;

/// Drives the campaign book without a window.
struct Desk {
    app::Runtime run{quiet};
    oa::app::GameHooks hooks{};

    /// @param folder the installation
    /// @param home the player's folder, which holds Maps
    /// @param mod the mod in play; empty for none
    Desk(const fs::path& folder, const fs::path& home, const fs::path& mod = {}) {
        run.folder = folder;
        run.profiles = home;
        run.headless = true;
        run.seed = 7;
        run.preferences_file = home / "options";
        // The player's folder is the scratch one, never the real one.
        fs::create_directories(home);
        oa::platform::preferences::save(
            *run.preferences_file,
            {{std::string(oa::app::user_folder_preference), fs::absolute(home).string()}}
        );
        run.mod_folder = mod;
        if (!mod.empty()) {
            // The game's start reads the mod's own file, which names it.
            auto played = oa::app::resolve_folder_profile(
                {mod, folder},
                {mod, {}, false, nullptr, std::string(oa::data::mod_profile::kingdoms_base_game_id)}
            );
            for (const auto& error : played.errors)
                std::fprintf(stderr, "mod: %s\n", error.c_str());
            OA_CHECK(played.profile != nullptr);
            run.profile = played.profile;
        }
        run.skip_intro = true;
        run.cinema.muted = true;
        run.frame_limit = 64;
        hooks = run.game_hooks();
        const bool opened = hooks.create(hooks.context);
        if (!opened)
            std::fprintf(stderr, "open: %s\n", run.problem.c_str());
        OA_CHECK(opened);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    /// Gives the run some input and lets it take it.
    void send(std::initializer_list<app::MenuEvent> events) {
        run.cinema.input = events;
        OA_CHECK(hooks.receive_input(hooks.context));
    }

    /// Presses and releases a key.
    void key(int32_t code) { send({{Kind::key, 0, 0, code}, {Kind::key_up, 0, 0, code}}); }

    /// Clicks a point.
    void click(int32_t x, int32_t y) {
        send({{Kind::move, x, y}, {Kind::press, x, y}, {Kind::release, x, y}});
    }

    /// Runs one frame.
    void step() { OA_CHECK(hooks.step(hooks.context)); }

    /// The tick of the battle on the screen.
    [[nodiscard]] uint32_t tick() const {
        const auto* game = run.battle ? app::battle_game(*run.battle) : nullptr;
        return game != nullptr ? game->sim_tick : 0;
    }

    /// Prints what the run reported.
    void report() const {
        for (const auto& line : run.pending)
            std::fprintf(stderr, "report: %.300s\n", line.c_str());
    }
};

/// Writes the frame on the screen as a picture.
void write_picture(
    const fs::path& path, const std::optional<oa::kingdoms::present::surface::Frame>& shown
) {
    OA_CHECK(shown.has_value());
    if (!shown)
        return;
    const auto& frame = *shown;
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << frame.width() << ' ' << frame.height() << "\n255\n";
    for (int32_t y = 0; y < frame.height(); ++y) {
        const uint16_t* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        for (int32_t x = 0; x < frame.width(); ++x) {
            const uint32_t red = (row[x] >> 10U) & 31U;
            const uint32_t green = (row[x] >> 5U) & 31U;
            const uint32_t blue = row[x] & 31U;
            out.put(static_cast<char>((red << 3U) | (red >> 2U)));
            out.put(static_cast<char>((green << 3U) | (green >> 2U)));
            out.put(static_cast<char>((blue << 3U) | (blue >> 2U)));
        }
    }
}

/// Opens the book on one campaign.
///
/// @param[in,out] desk the run
/// @param table the campaign's table
/// @return true when the book shows it
bool open_book(Desk& desk, const std::string& table) {
    auto& run = desk.run;
    run.options.set_text("GameOptions", "FavoriteCampaign", table);
    desk.click(320, 300);
    if (run.story && run.story->journal.choice.profiles.empty())
        desk.key(player.front());
    desk.key(app::menu_keys::enter);
    const bool shown = run.story && run.story->journal.screen == Screen::book &&
                       run.story->journal.file() == table;
    if (!shown) {
        desk.report();
        std::fprintf(
            stderr,
            "%s did not open: %s\n",
            table.c_str(),
            run.story ? run.story->journal.file().c_str() : run.problem.c_str()
        );
    }
    return shown;
}

/// Starts the chapter on the page and leaves its loading picture.
///
/// @param[in,out] desk the run, with the book open
/// @return true when the battle runs
bool start_mission(Desk& desk) {
    desk.key(app::menu_keys::enter);
    if (!desk.run.showing_battle || !desk.run.battle) {
        desk.report();
        return false;
    }
    desk.step();
    desk.key(app::menu_keys::enter);
    desk.step();
    return true;
}

/// Strikes every other seat's units down with a hit none of them stands, so each dies as it
/// does in a fight.
///
/// @param[in,out] setup the battle
void strike_enemies(app::Setup& setup) {
    for (const auto& seat : setup.game.players) {
        if (!seat.occupied || seat.index == setup.game.local_seat || seat.unit_limit == 0)
            continue;
        for (uint32_t slot = seat.units_begin; slot <= seat.units_end; ++slot) {
            auto& unit = setup.slots.at(slot);
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                (unit.flags & OA_KINGDOMS_UNIT_DYING) == 0)
                oa::kingdoms::sim::combat::net_send_weapon_hit(
                    setup.announcements, nullptr, unit, deadly_hit, blow, 0
                );
        }
    }
}

/// Takes every other seat's units away and waits until the mission's own rules
/// call it won.
///
/// @param[in,out] desk the run, with the battle on
/// @return true when the results show a victory
bool win_mission(Desk& desk) {
    auto& run = desk.run;
    auto& setup = *run.battle->state;
    // A mission with a place to reach is won by walking there.
    std::ostringstream orders;
    const bool walks = app::issue_replay_move(setup, setup.game.local_seat, orders);
    const int frames = walks ? most_walking_frames : most_frames;
    for (int frame = 0; frame < frames && !run.match; ++frame) {
        // A mission's script may bring more of them once the first are gone.
        if (frame % frames_between_waves == 0)
            strike_enemies(setup);
        desk.step();
    }
    return run.match && run.match->panel_name().starts_with("Victory");
}

/// Presses Proceed under the results.
void proceed(Desk& desk) {
    const auto* button = desk.run.menu->battle_panel("Proceed", "Button");
    OA_CHECK(button != nullptr);
    if (button != nullptr)
        desk.click(button->left + button->width / 2, button->top + button->height / 2);
}

/// Copies a mission of the installation under a new name into a pack.
///
/// @param store the installation's files
/// @param from the mission's name
/// @param pack the pack's folder
/// @param to the new name
/// @return the manifest's list of its files
std::string copy_mission(
    const oa::AssetStore& store,
    const std::string& from,
    const fs::path& pack,
    const std::string& to
) {
    std::string files;
    fs::create_directories(pack / "missions");
    for (const char* extension : {".ota", ".tnt", ".cob", ".crt", ".tdf", ".txt"}) {
        const auto read = store.read_if_present("missions/" + from + extension);
        if (!read)
            continue;
        const std::string name = "missions/" + to + extension;
        std::ofstream out(pack / name, std::ios::binary);
        out.write(
            reinterpret_cast<const char*>(read->bytes.data()),
            static_cast<std::streamsize>(read->bytes.size())
        );
        files += (files.empty() ? "\"" : ", \"") + name + "\"";
    }
    return files;
}

/// Plays a made-up campaign of two missions from its first page to its
/// closing words, then takes the pack away.
void made_up_campaign(const fs::path& folder) {
    const auto home = oa::test::make_scratch_directory("kingdoms-own-campaign");
    const std::string id = "two-trials";
    const std::string table = oa::data::map_pack::campaign_table_name(id) + ".tdf";
    {
        Desk desk(folder, home);
        const fs::path pack = home / "Maps" / id;
        const std::string first = copy_mission(*desk.run.store, "takmission01_mt", pack, "one");
        const std::string second = copy_mission(*desk.run.store, "takmission01_mt", pack, "two");
        std::ofstream(pack / "oamap.yaml")
            << "oamap: 1\nid: \"" << id << "\"\nname: \"Two Trials\"\nversion: \"1\"\n"
            << "author: {name: \"Core Prime\"}\nsupportedGames: [\"kingdoms\"]\n"
            << "packaging: {revision: 1, date: \"2026-12-31\", packager: \"test\"}\n"
            << "campaign:\n  title: \"Two Trials\"\n  closing: \"Both trials are over.\"\n"
            << "  missions:\n    - {stem: \"one\", title: \"The First Trial\", side: \"Aramon\", "
            << "difficulty: easy, files: [" << first << "]}\n"
            << "    - {stem: \"two\", title: \"The Second Trial\", side: \"Aramon\", files: ["
            << second << "]}\n";
        desk.run.progress[{std::string(player), darien}] = 5;

        if (!open_book(desk, table)) {
            OA_CHECK(false);
            return;
        }
        auto& journal = desk.run.story->journal;
        OA_CHECK(app::runtime_calls::campaign_pack_title(desk.run, table) == "Two Trials");
        OA_CHECK(journal.mission() == "The First Trial" && journal.page() == 1);
        OA_CHECK(start_mission(desk));

        // A save made in the mission returns to it.
        desk.key(app::menu_keys::f1);
        desk.step();
        desk.click(424, 204);
        desk.key('f');
        desk.key(app::menu_keys::enter);
        desk.step();
        if (!app::battle_menu_open(*desk.run.battle))
            desk.key(app::menu_keys::f1);
        desk.step();
        desk.click(340, 204);
        desk.run.pending.clear();
        desk.key(app::menu_keys::enter);
        const bool restored = std::ranges::any_of(desk.run.pending, [](const auto& line) {
            return line.find("Restored chapter at tick ") != std::string::npos;
        });
        if (!restored)
            desk.report();
        OA_CHECK(restored && desk.run.battle && desk.run.showing_battle);
        if (!desk.run.battle)
            return;
        // The loaded mission waits under its aims for a key.
        desk.step();
        desk.key(app::menu_keys::enter);

        OA_CHECK(win_mission(desk));
        if (!desk.run.match)
            return;
        proceed(desk);
        OA_CHECK(desk.run.story && journal.page() == 2 && journal.file() == table);
        OA_CHECK(!desk.run.requester);
        OA_CHECK((desk.run.progress[{std::string(player), darien}]) == 5);

        // The last victory brings the closing words, over the main menu.
        OA_CHECK(start_mission(desk) && win_mission(desk));
        if (!desk.run.match)
            return;
        proceed(desk);
        OA_CHECK(desk.run.requester != nullptr);
        OA_CHECK(!desk.run.story);
        desk.key(app::menu_keys::enter);
        OA_CHECK(desk.run.requester == nullptr);
        OA_CHECK((desk.run.progress[{std::string(player), darien}]) == 5);
        std::error_code error;
        fs::remove_all(pack, error);
    }
    {
        // Without its pack the campaign is gone and the game's own is as it was.
        Desk desk(folder, home);
        desk.run.progress[{std::string(player), darien}] = 5;
        OA_CHECK(open_book(desk, darien));
        for (const auto& book : desk.run.story->books)
            OA_CHECK(oa::data::map_pack::campaign_table_id(book.file).empty());
    }
    std::error_code error;
    fs::remove_all(home, error);
}

/// Says what a mission that goes on still waits for.
///
/// @param id the pack's id
/// @param setup the battle
void report_goals(const std::string& id, app::Setup& setup) {
    for (int32_t i = 0; i < setup.objectives.victory_count; ++i) {
        const auto& goal = setup.objectives.victory[static_cast<std::size_t>(i)];
        std::printf(
            "%s: goal %d of %.32s counts %d, reached %d\n",
            id.c_str(),
            static_cast<int>(goal.kind),
            goal.type_name,
            static_cast<int>(goal.units_counted),
            static_cast<int>(goal.satisfied)
        );
    }
    for (const auto& seat : setup.game.players) {
        int alive = 0;
        if (seat.occupied)
            for (uint32_t slot = seat.units_begin; slot <= seat.units_end; ++slot)
                alive += (setup.slots.at(slot).flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
        if (alive != 0)
            std::printf("%s: seat %d has %d units\n", id.c_str(), seat.index, alive);
    }
}

/// Plays the first mission of an installed campaign.
///
/// @param folder the installation
/// @param home the player's folder, which holds Maps
/// @param id the pack's id
/// @param ticks how long it runs before its enemies are taken away
/// @param mod the mod it needs; empty for none
void installed_campaign(
    const fs::path& folder,
    const fs::path& home,
    const std::string& id,
    uint32_t ticks,
    const fs::path& mod
) {
    Desk desk(folder, home, mod);
    OA_CHECK(desk.run.problem.empty());
    if (!open_book(desk, oa::data::map_pack::campaign_table_name(id) + ".tdf")) {
        OA_CHECK(false);
        return;
    }
    auto& journal = desk.run.story->journal;
    const std::string mission(journal.mission());
    OA_CHECK(app::runtime_calls::compose_menu(desk.run));
    write_picture(home / (id + "-page.ppm"), desk.run.frame);
    if (!start_mission(desk)) {
        OA_CHECK(false);
        return;
    }
    while (desk.run.battle && !desk.run.match && desk.tick() < ticks)
        desk.step();
    write_picture(home / (id + "-mission.ppm"), desk.run.frame);
    std::printf("%s: %s ran to tick %u\n", id.c_str(), mission.c_str(), desk.tick());
    if (desk.run.match)
        std::printf("%s: ended by itself: %s\n", id.c_str(), desk.run.match->panel_name().c_str());
    const bool won = !desk.run.match && win_mission(desk);
    std::printf(
        "%s: %s at tick %u, %s\n",
        id.c_str(),
        won ? "won by its own rules" : "not won",
        desk.tick(),
        desk.run.match ? std::string(desk.run.match->panel_name()).c_str() : "still playing"
    );
    // A mission may name no way to win; it then plays until the player leaves or loses.
    if (!won && !desk.run.match) {
        const bool endless = desk.run.battle->state->objectives.victory_count == 0;
        std::printf(
            "%s: %s\n", id.c_str(), endless ? "its map names no objective" : "should have ended"
        );
        if (!endless)
            report_goals(id, *desk.run.battle->state);
        OA_CHECK(endless);
        return;
    }
    OA_CHECK(desk.run.match != nullptr);
    if (!desk.run.match)
        return;
    proceed(desk);
    // The last mission's victory closes the book.
    if (!desk.run.story) {
        std::printf("%s: the campaign is finished\n", id.c_str());
        if (desk.run.requester && app::runtime_calls::compose_menu(desk.run))
            write_picture(home / (id + "-closing.ppm"), desk.run.composed);
        return;
    }
    const auto& after = desk.run.story->journal;
    std::printf(
        "%s: the book is on page %u, %s\n",
        id.c_str(),
        after.page(),
        std::string(after.mission()).c_str()
    );
}

} // namespace

int main(int argc, char** argv) {
    const auto folder = oa::test::require_kingdoms_game_directory("an installed campaign");
    if (argc > 2)
        installed_campaign(
            folder,
            argv[1],
            argv[2],
            argc > 3 ? static_cast<uint32_t>(std::stoul(argv[3])) : usual_ticks,
            argc > 4 ? fs::path(argv[4]) : fs::path()
        );
    else
        made_up_campaign(folder);
    return oa::test::check_exit_status();
}
