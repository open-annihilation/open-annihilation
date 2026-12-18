// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A saved match and an unsaved match share every later tick digest.
#include "campaign.hpp"
#include "input_script.hpp"
#include "match_keys.hpp"
#include "runtime.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"

#include "oa/base/bytes.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/data/persist/save-01.hpp"
#include "oa/kingdoms/data/persist/save-02.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

constexpr std::size_t saved_tick = 40;
constexpr std::size_t later_ticks = 20;
constexpr uint32_t match_seed = 7;

struct TraceRecord {
    std::array<uint32_t, 6> word{};
};

bool read_trace(const std::filesystem::path& path, std::vector<TraceRecord>& records) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::array<unsigned char, 16> header{};
    in.read(reinterpret_cast<char*>(header.data()), header.size());
    if (!in)
        return false;
    while (in) {
        std::array<unsigned char, 24> bytes{};
        in.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
        if (in.gcount() == 0)
            break;
        if (in.gcount() != static_cast<std::streamsize>(bytes.size()))
            return false;
        TraceRecord record{};
        for (size_t i = 0; i < record.word.size(); ++i)
            record.word[i] = oa::base::bytes::load_le32(bytes.data() + i * 4);
        records.push_back(record);
    }
    return !records.empty();
}

bool same_continuation(
    const std::filesystem::path& full,
    const std::filesystem::path& resumed,
    uint32_t after,
    uint32_t until
) {
    std::vector<TraceRecord> played, loaded;
    if (!read_trace(full, played) || !read_trace(resumed, loaded)) {
        std::cerr << "missing tick trace\n";
        return false;
    }
    std::size_t compared = 0;
    for (const auto& record : played) {
        if (record.word[1] <= after || record.word[1] > until)
            continue;
        ++compared;
        const auto found =
            std::find_if(loaded.begin(), loaded.end(), [&](const TraceRecord& other) {
                return other.word == record.word;
            });
        if (found == loaded.end()) {
            std::cerr << "tick " << record.word[1] << " kind " << record.word[0] << " section "
                      << record.word[2] << " differs after save\n";
            auto dump = [](const char* label, const TraceRecord& row) {
                std::cerr << label;
                for (uint32_t word : row.word)
                    std::cerr << ' ' << std::hex << word;
                std::cerr << std::dec << '\n';
            };
            dump("full", record);
            for (const auto& other : loaded) {
                if (other.word[1] == record.word[1] && other.word[0] == record.word[0])
                    dump("resumed", other);
            }
            return false;
        }
    }
    if (compared == 0)
        std::cerr << "no ticks after the save\n";
    return compared != 0;
}

bool same_records_at(
    const std::filesystem::path& full, const std::filesystem::path& saved, uint32_t tick
) {
    std::vector<TraceRecord> played, loaded;
    if (!read_trace(full, played) || !read_trace(saved, loaded)) {
        std::cerr << "missing tick trace\n";
        return false;
    }
    std::size_t compared = 0;
    for (const auto& record : played) {
        if (record.word[1] != tick)
            continue;
        ++compared;
        const auto found =
            std::find_if(loaded.begin(), loaded.end(), [&](const TraceRecord& other) {
                return other.word == record.word;
            });
        if (found == loaded.end()) {
            std::cerr << "save tick " << tick << " kind " << record.word[0] << " section "
                      << record.word[2] << " differs\n";
            return false;
        }
    }
    if (compared == 0)
        std::cerr << "no record at tick " << tick << '\n';
    return compared != 0;
}

struct Run {
    std::string problem{};
    bool completed{};
    std::string report{};
};

Run play(
    oa::AssetStore& store,
    const std::string& name,
    std::size_t ticks,
    const std::filesystem::path& trace,
    oa::kingdoms::app::LiveBattle* battle,
    oa::kingdoms::app::Campaign* story,
    const oa::kingdoms::KingdomsMatchSettings* rules,
    const oa::kingdoms::app::SkirmishSides* sides = nullptr
) {
    using namespace oa::kingdoms;
    app::BattleKeyboard keyboard{};
    std::optional<present::surface::Frame> frame{};
    Run run{};
    run.problem = app::check_terrain(
        keyboard,
        store,
        name,
        false,
        ticks,
        frame,
        run.report,
        run.completed,
        match_seed,
        trace,
        story,
        false,
        nullptr,
        battle,
        sides,
        nullptr,
        nullptr,
        rules
    );
    return run;
}

void expect_run(const Run& run, const char* label) {
    if (!run.problem.empty() || !run.completed)
        std::cerr << label << ": " << run.problem << '\n' << run.report << '\n';
    OA_CHECK(run.problem.empty());
    OA_CHECK(run.completed);
}

void continue_skirmish(oa::AssetStore& store, const std::filesystem::path& root) {
    using namespace oa::kingdoms;
    auto rules = app::skirmish_settings();
    rules.random_start_locations = 0;
    const auto full = root / "skirmish-full.trace";
    const auto saved_trace = root / "skirmish-saved.trace";
    const auto resumed = root / "skirmish-resumed.trace";
    const auto save = root / "skirmish.sav";
    auto held = app::begin_battle();
    expect_run(
        play(
            store, "Alkhest Quadrille", saved_tick + later_ticks, full, held.get(), nullptr, &rules
        ),
        "skirmish"
    );
    auto battle = app::begin_battle();
    expect_run(
        play(store, "Alkhest Quadrille", saved_tick, saved_trace, battle.get(), nullptr, &rules),
        "skirmish save"
    );
    OA_CHECK(app::save_match(*battle, save.string().c_str()));
    OA_CHECK(same_records_at(full, saved_trace, static_cast<uint32_t>(saved_tick)));
    auto next = app::begin_battle();
    const auto opened = app::prepare_skirmish_resume(*next, save.string().c_str());
    OA_CHECK(opened.has_value());
    expect_run(
        play(store, "Alkhest Quadrille", later_ticks, resumed, next.get(), nullptr, &rules),
        "skirmish resume"
    );
    OA_CHECK(same_continuation(
        full,
        resumed,
        static_cast<uint32_t>(saved_tick),
        static_cast<uint32_t>(saved_tick + later_ticks)
    ));
}

std::string match_types_line(const std::string& report) {
    const auto at = report.find("Match types:");
    if (at == std::string::npos)
        return {};
    const auto end = report.find('\n', at);
    return report.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

/// Saves a Veruna skirmish and loads it while the menu seats stay Aramon
/// against Taros, which is what Load does when the player has not changed sides.
void continue_other_side(oa::AssetStore& store, const std::filesystem::path& root) {
    using namespace oa::kingdoms;
    auto rules = app::skirmish_settings();
    rules.random_start_locations = 0;
    const app::SkirmishSides sides{"Veruna", "Taros"};
    const auto full = root / "veruna-full.trace";
    const auto saved_trace = root / "veruna-saved.trace";
    const auto resumed = root / "veruna-resumed.trace";
    const auto save = root / "veruna.sav";
    auto held = app::begin_battle();
    expect_run(
        play(
            store,
            "Alkhest Quadrille",
            saved_tick + later_ticks,
            full,
            held.get(),
            nullptr,
            &rules,
            &sides
        ),
        "veruna"
    );
    auto battle = app::begin_battle();
    const auto written = play(
        store, "Alkhest Quadrille", saved_tick, saved_trace, battle.get(), nullptr, &rules, &sides
    );
    expect_run(written, "veruna save");
    OA_CHECK(written.report.find("Seat 0 (local, VER),") != std::string::npos);
    const auto types = match_types_line(written.report);
    OA_CHECK(!types.empty());
    OA_CHECK(app::save_match(*battle, save.string().c_str()));
    OA_CHECK(same_records_at(full, saved_trace, static_cast<uint32_t>(saved_tick)));
    auto next = app::begin_battle();
    const auto opened = app::prepare_skirmish_resume(*next, save.string().c_str());
    OA_CHECK(opened.has_value());
    auto menu = app::skirmish_settings();
    menu.random_start_locations = 0;
    const auto loaded =
        play(store, "Alkhest Quadrille", later_ticks, resumed, next.get(), nullptr, &menu);
    expect_run(loaded, "veruna resume");
    OA_CHECK(loaded.report.find(types) != std::string::npos);
    OA_CHECK(same_continuation(
        full,
        resumed,
        static_cast<uint32_t>(saved_tick),
        static_cast<uint32_t>(saved_tick + later_ticks)
    ));
}

void continue_campaign(oa::AssetStore& store, const std::filesystem::path& root) {
    using namespace oa::kingdoms;
    auto game = std::make_unique<KingdomsGame>();
    app::Campaign story(store, *game);
    ui::screens_campaign::Progress progress;
    std::vector<std::string> reports;
    OA_CHECK(story.open(store, reports, root / "profile", {.progress = &progress}).empty());
    OA_CHECK(!story.books.empty());
    if (story.books.empty())
        return;
    for (const char letter : {'W', 'a', 'l', 'k'})
        story.journal.key(letter);
    story.journal.click("OK");
    story.journal.click("ChangeUser");
    story.journal.click("BookOfDarien", true);
    OA_CHECK(story.journal.problem.empty());
    const auto full = root / "campaign-full.trace";
    const auto saved_trace = root / "campaign-saved.trace";
    const auto resumed = root / "campaign-resumed.trace";
    const auto save = root / "campaign.sav";
    const auto chapter = [&] {
        story.victory.reset();
        story.journal.resume_page("book of darien.tdf", 1);
        OA_CHECK(story.journal.problem.empty());
        OA_CHECK(story.read_orders(store).empty());
    };
    chapter();
    auto held = app::begin_battle();
    expect_run(
        play(store, "chapter", saved_tick + later_ticks, full, held.get(), &story, nullptr),
        "campaign"
    );
    chapter();
    auto battle = app::begin_battle();
    expect_run(
        play(store, "chapter", saved_tick, saved_trace, battle.get(), &story, nullptr),
        "campaign save"
    );
    OA_CHECK(app::save_match(*battle, save.string().c_str()));
    OA_CHECK(same_records_at(full, saved_trace, static_cast<uint32_t>(saved_tick)));
    chapter();
    auto next = app::begin_battle();
    const auto location = app::prepare_chapter_resume(*next, story, store, save.string().c_str());
    OA_CHECK(location.has_value());
    if (location) {
        story.journal.resume_page(
            story.books.at(static_cast<size_t>(location->book)).file, location->page
        );
        OA_CHECK(story.read_orders(store).empty());
    }
    expect_run(
        play(store, "chapter", later_ticks, resumed, next.get(), &story, nullptr), "campaign resume"
    );
    OA_CHECK(same_continuation(
        full,
        resumed,
        static_cast<uint32_t>(saved_tick),
        static_cast<uint32_t>(saved_tick + later_ticks)
    ));
}

struct SavedLeaf {
    std::filesystem::path path{};

    ~SavedLeaf() {
        std::error_code ec;
        if (!path.empty())
            std::filesystem::remove(path, ec);
    }
};

bool reported(const oa::kingdoms::app::Runtime& run, std::string_view text) {
    return std::ranges::any_of(run.pending, [&](const std::string& line) {
        return line.find(text) != std::string::npos;
    });
}

std::string saved_battle_path(const oa::kingdoms::app::Runtime& run) {
    constexpr std::string_view prefix = "Saved battle to ";
    for (const auto& line : run.pending) {
        if (line.starts_with(prefix))
            return line.substr(prefix.size());
    }
    return {};
}

struct MenuPlay {
    oa::kingdoms::app::Runtime run{};
    oa::app::GameHooks hooks{};

    explicit MenuPlay(const std::filesystem::path& trace) {
        run.folder = oa::test::require_kingdoms_game_directory("resumed match");
        run.headless = run.skip_intro = run.cinema.muted = true;
        run.frame_limit = 10000;
        run.seed = match_seed;
        run.trace_digest = trace;
        hooks = run.game_hooks();
    }

    bool start() {
        if (!hooks.create(&run))
            return false;
        run.skirmish_rules.random_start_locations = 0;
        click(121, 298);
        if (!run.in_setup)
            return false;
        click(563, 432);
        return run.showing_battle && run.battle != nullptr;
    }

    void click(int x, int y) {
        run.cinema.input.push_back({oa::kingdoms::app::MenuEvent::Kind::move, x, y});
        run.cinema.input.push_back({oa::kingdoms::app::MenuEvent::Kind::press, x, y});
        run.cinema.input.push_back({oa::kingdoms::app::MenuEvent::Kind::release, x, y});
        OA_CHECK(hooks.receive_input(&run));
    }

    void key(int code) {
        run.cinema.input.push_back({oa::kingdoms::app::MenuEvent::Kind::key, 0, 0, code});
        OA_CHECK(hooks.receive_input(&run));
    }

    void steps(int count) {
        for (int i = 0; i < count; ++i)
            OA_CHECK(hooks.step(&run));
    }
};

void menu_resume(const std::filesystem::path& root) {
    using oa::kingdoms::app::battle_menu_open;
    using oa::kingdoms::app::battle_menu_shift;
    namespace menu_keys = oa::kingdoms::app::menu_keys;
    const auto full = root / "menu-full.trace";
    const auto saved = root / "menu-saved.trace";
    const auto resumed = root / "menu-resumed.trace";
    {
        MenuPlay play(full);
        OA_CHECK(play.start());
        play.steps(static_cast<int>(saved_tick + later_ticks));
    }
    SavedLeaf leaf;
    {
        MenuPlay play(saved);
        OA_CHECK(play.start());
        if (!play.run.showing_battle)
            return;
        play.steps(static_cast<int>(saved_tick));
        play.key(menu_keys::f1);
        OA_CHECK(play.run.battle && battle_menu_open(*play.run.battle));
        if (!play.run.battle || !battle_menu_open(*play.run.battle))
            return;
        const auto [dx, dy] = battle_menu_shift(*play.run.battle);
        play.click(442 + dx, 139 + dy);
        play.key('r');
        play.key(menu_keys::enter);
        leaf.path = saved_battle_path(play.run);
        OA_CHECK(!leaf.path.empty());
        if (leaf.path.empty())
            return;
        if (battle_menu_open(*play.run.battle))
            play.key(menu_keys::f1);
        play.key(menu_keys::f1);
        OA_CHECK(battle_menu_open(*play.run.battle));
        if (!battle_menu_open(*play.run.battle))
            return;
        const auto [load_dx, load_dy] = battle_menu_shift(*play.run.battle);
        play.click(358 + load_dx, 139 + load_dy);
        OA_CHECK(play.run.chooser != nullptr);
        if (!play.run.chooser)
            return;
        play.run.trace_digest = resumed;
        play.run.pending.clear();
        play.key(menu_keys::enter);
        OA_CHECK(reported(play.run, "Ready for play."));
        OA_CHECK(play.run.showing_battle);
        play.steps(static_cast<int>(later_ticks));
    }
    OA_CHECK(same_records_at(full, saved, static_cast<uint32_t>(saved_tick)));
    OA_CHECK(same_continuation(
        full,
        resumed,
        static_cast<uint32_t>(saved_tick),
        static_cast<uint32_t>(saved_tick + later_ticks)
    ));
}

void menu_corrupt_resume() {
    using oa::kingdoms::app::battle_menu_open;
    using oa::kingdoms::app::battle_menu_shift;
    namespace menu_keys = oa::kingdoms::app::menu_keys;
    namespace bank = oa::data::save_bank;
    namespace persist = oa::kingdoms::data::persist;
    MenuPlay play({});
    OA_CHECK(play.start());
    if (!play.run.showing_battle)
        return;
    play.steps(2);
    play.key(menu_keys::f1);
    if (!play.run.battle || !battle_menu_open(*play.run.battle)) {
        OA_CHECK(false);
        return;
    }
    const auto [dx, dy] = battle_menu_shift(*play.run.battle);
    play.click(442 + dx, 139 + dy);
    play.key('c');
    play.key(menu_keys::enter);
    SavedLeaf leaf;
    leaf.path = saved_battle_path(play.run);
    OA_CHECK(!leaf.path.empty());
    if (leaf.path.empty())
        return;
    const auto source = bank::stdio_file_source();
    auto opened = persist::save_open_kingdoms_saved_game(leaf.path.c_str(), source);
    OA_CHECK(static_cast<bool>(opened));
    if (!opened)
        return;
    OA_CHECK(bank::bank_open_account(opened.get(), "Resume"));
    OA_CHECK(bank::bank_set_int(opened.get(), "Version", 99));
    const auto sink = bank::stdio_file_sink();
    OA_CHECK(
        bank::bank_write_file(
            opened.get(),
            leaf.path.c_str(),
            persist::savegame_description,
            true,
            false,
            &sink,
            persist::bank_layout
        )
    );
    opened.reset();
    auto check = persist::save_open_kingdoms_saved_game(leaf.path.c_str(), source);
    OA_CHECK(static_cast<bool>(check));
    if (check) {
        OA_CHECK(bank::bank_open_account(check.get(), "Summary"));
        OA_CHECK(bank::bank_get_int(check.get(), "Gametype", 0) == 2);
    }
    OA_CHECK(!oa::kingdoms::app::resume_file_readable(leaf.path.c_str()));
    if (battle_menu_open(*play.run.battle))
        play.key(menu_keys::f1);
    play.key(menu_keys::f1);
    const auto [load_dx, load_dy] = battle_menu_shift(*play.run.battle);
    play.click(358 + load_dx, 139 + load_dy);
    play.run.pending.clear();
    play.key(menu_keys::enter);
    OA_CHECK(reported(play.run, "SAVED_GAME_CURRUPT"));
    OA_CHECK(play.run.showing_battle);
    OA_CHECK(!reported(play.run, "Ready for play."));
}

} // namespace

int main() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("resumed match"));
    store.discover(oa::kingdoms_discovery_plan());
    const auto root = oa::test::make_scratch_directory("kingdoms-resume-match");
    // The battle menu writes into the player's saves folder. Parallel runs of this
    // check share a machine, so each one is aimed at its own copy of that folder.
    namespace prefs = oa::platform::preferences;
    prefs::use_location_roots(
        prefs::LocationLayout::linux, {.config_home = root / "config", .home = root}
    );
    continue_skirmish(store, root);
    continue_other_side(store, root);
    continue_campaign(store, root);
    menu_resume(root);
    menu_corrupt_resume();
    prefs::use_location_roots(prefs::LocationLayout::host);
    return oa::test::check_exit_status();
}
