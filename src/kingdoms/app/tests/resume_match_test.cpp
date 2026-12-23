// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A skirmish save uses the same accounts as a recorded skirmish, and Load
// opens that file, including a side name written in another letter case.
// A file that still carries a Resume account is refused.
#include "campaign.hpp"
#include "input_script.hpp"
#include "match_keys.hpp"
#include "match_setup.hpp"
#include "runtime.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"

#include "oa/base/bytes.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/persist/save-01.hpp"
#include "oa/kingdoms/data/persist/save-02.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/sim/trace/stream.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::size_t saved_tick = 40;
constexpr std::size_t later_ticks = 2;
constexpr uint32_t match_seed = 7;
/// Seed of the original game's traces. The computer player's name depends on it.
constexpr uint32_t recorded_seed = 1;
constexpr uint32_t resumed_seats = OA_KINGDOMS_PLAYER_COUNT;
constexpr const char* recorded_skirmish = "skirmish-aramon.tak";
constexpr const char* recorded_creon = "skirmish-creon.tak";
constexpr const char* recorded_chapter = "campaign-darien-1.tak";

struct Run {
    std::string problem{};
    bool completed{};
    std::string report{};
};

Run play(
    oa::AssetStore& store,
    const std::string& name,
    std::size_t ticks,
    oa::kingdoms::app::LiveBattle* battle,
    const oa::kingdoms::KingdomsMatchSettings* rules,
    const std::filesystem::path& trace = {},
    const oa::kingdoms::app::SkirmishSides* sides = nullptr,
    oa::kingdoms::app::Campaign* story = nullptr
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

bool folder_ready(const std::filesystem::path& folder) {
    std::error_code error;
    return !folder.empty() && std::filesystem::is_directory(folder, error);
}

/// The suite's kingdoms-saves resource, or an empty path when it is absent.
std::filesystem::path recorded_saves() {
    if (const auto resources = oa::test::directory_from_environment("OA_REGRESSION_RESOURCES");
        folder_ready(resources / "kingdoms-saves"))
        return resources / "kingdoms-saves";
    std::error_code error;
    if (const auto corpus = oa::test::kingdoms_corpus_directory(); !corpus.empty()) {
        const auto resolved = std::filesystem::weakly_canonical(corpus, error);
        const auto beside = (error ? corpus : resolved).parent_path() / "kingdoms-saves";
        if (folder_ready(beside))
            return beside;
    }
    auto home = oa::test::directory_from_environment("HOME");
    if (home.empty())
        home = oa::test::directory_from_environment("USERPROFILE");
    const auto standard = home / "open-annihilation" / "regression-resources" / "kingdoms-saves";
    if (folder_ready(standard))
        return standard;
    return {};
}

oa::kingdoms::data::persist::SavedGame open_save(const std::filesystem::path& path) {
    return oa::kingdoms::data::persist::save_open_kingdoms_saved_game(
        path.string().c_str(), oa::data::save_bank::stdio_file_source()
    );
}

std::set<std::string> account_names(const oa::data::save_bank::Bank& bank) {
    std::set<std::string> names;
    const auto* table = bank.accounts;
    if (table == nullptr)
        return names;
    for (int32_t i = 0; i < table->count; ++i) {
        const char* name = table->items[i].name;
        if (name != nullptr)
            names.emplace(name);
    }
    return names;
}

/// Field names of Summary, apart from the build stamp. The stamp's key carries
/// the program's own date, so two programs never share it.
std::set<std::string> summary_fields(oa::data::save_bank::Bank& bank) {
    std::set<std::string> names;
    if (!oa::data::save_bank::bank_open_account(&bank, "Summary"))
        return names;
    const auto* table = bank.accounts;
    if (table == nullptr || table->open < 0)
        return names;
    const auto& account = table->items[table->open];
    for (int32_t i = 0; i < account.field_count; ++i) {
        const char* name = account.fields[i].name;
        if (name == nullptr || std::string_view(name).starts_with("BUILD "))
            continue;
        names.emplace(name);
    }
    return names;
}

int32_t radar_bytes(oa::data::save_bank::Bank& bank) {
    if (!oa::data::save_bank::bank_open_account(&bank, "Summary"))
        return -1;
    const auto* table = bank.accounts;
    if (table == nullptr || table->open < 0)
        return -1;
    const auto& account = table->items[table->open];
    for (int32_t i = 0; i < account.blob_count; ++i) {
        const char* name = account.blobs[i].name;
        if (name != nullptr && std::string_view(name) == "Radar Image")
            return account.blobs[i].size;
    }
    return -1;
}

std::set<std::string> summary_blobs(oa::data::save_bank::Bank& bank) {
    std::set<std::string> names;
    if (!oa::data::save_bank::bank_open_account(&bank, "Summary"))
        return names;
    const auto* table = bank.accounts;
    if (table == nullptr || table->open < 0)
        return names;
    const auto& account = table->items[table->open];
    for (int32_t i = 0; i < account.blob_count; ++i) {
        const char* name = account.blobs[i].name;
        if (name != nullptr)
            names.emplace(name);
    }
    return names;
}

/// Trigger accounts are created as a chapter runs, so two saves of one mission
/// need not name the same set. Every other account is part of the layout.
std::set<std::string> without_triggers(const std::set<std::string>& names) {
    std::set<std::string> kept;
    for (const auto& name : names)
        if (!name.starts_with("Trigger"))
            kept.insert(name);
    return kept;
}

void reject_engine_accounts(const std::set<std::string>& names) {
    for (const char* extra : {"OpenMap", "Resume", "AiResume", "Paths"}) {
        if (names.contains(extra))
            std::cerr << "engine account " << extra << '\n';
        OA_CHECK(!names.contains(extra));
    }
}

void expect_same(
    const std::set<std::string>& written, const std::set<std::string>& recorded, const char* label
) {
    if (written == recorded)
        return;
    std::cerr << label << " differ\n";
    for (const auto& name : written)
        if (!recorded.contains(name))
            std::cerr << "  only in the saved game: " << name << '\n';
    for (const auto& name : recorded)
        if (!written.contains(name))
            std::cerr << "  only in the recorded game: " << name << '\n';
    OA_CHECK(written == recorded);
}

/// The saved team of a seat, or -1 when the file has no such seat.
int32_t saved_team(oa::data::save_bank::Bank& bank, const char* seat) {
    if (!oa::data::save_bank::bank_open_account(&bank, seat))
        return -1;
    return oa::data::save_bank::bank_get_int(&bank, "Team", -1);
}

void compare_recorded(oa::data::save_bank::Bank& written, const std::filesystem::path& folder) {
    const auto path = folder / recorded_skirmish;
    auto recorded = open_save(path);
    OA_CHECK(static_cast<bool>(recorded));
    if (!recorded)
        return;
    expect_same(account_names(written), account_names(*recorded), "accounts");
    expect_same(summary_fields(written), summary_fields(*recorded), "Summary fields");
    for (const char* seat : {"Player0", "Player1"}) {
        OA_CHECK(saved_team(*recorded, seat) >= 0);
        OA_CHECK(saved_team(written, seat) == saved_team(*recorded, seat));
    }
    const auto saved_radar = radar_bytes(written);
    const auto recorded_radar = radar_bytes(*recorded);
    if (saved_radar != recorded_radar)
        std::cerr << "Radar Image " << saved_radar << " against " << recorded_radar << '\n';
    OA_CHECK(saved_radar == recorded_radar);
    OA_CHECK(saved_radar > 0);
}

struct TraceRecord {
    std::array<uint32_t, 6> word{};
};

bool read_trace(const std::filesystem::path& path, std::vector<TraceRecord>& records) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::array<unsigned char, oa::sim::trace::header_size> header{};
    in.read(reinterpret_cast<char*>(header.data()), header.size());
    if (!in)
        return false;
    while (in) {
        std::array<unsigned char, oa::sim::trace::record_size> bytes{};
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

/// The players section's last word is the number of occupied seats.
bool players_hold(const std::filesystem::path& trace, uint32_t seats) {
    std::vector<TraceRecord> records;
    if (!read_trace(trace, records)) {
        std::cerr << "missing tick trace\n";
        return false;
    }
    std::size_t found = 0;
    const auto kind = static_cast<uint32_t>(oa::sim::trace::RecordKind::section);
    const auto section = static_cast<uint32_t>(oa::sim::trace::Section::players);
    for (const auto& record : records) {
        if (record.word[0] != kind || record.word[2] != section)
            continue;
        ++found;
        if (record.word[5] != seats) {
            std::cerr << "players section has " << record.word[5] << " items\n";
            return false;
        }
    }
    if (found == 0)
        std::cerr << "no players section in the trace\n";
    return found != 0;
}

std::string match_types_line(const std::string& report) {
    const auto at = report.find("Match types:");
    if (at == std::string::npos)
        return {};
    const auto end = report.find('\n', at);
    return report.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

void resume_file(
    oa::AssetStore& store,
    const std::filesystem::path& save,
    const std::filesystem::path& trace,
    const oa::kingdoms::KingdomsMatchSettings& rules,
    const char* label
) {
    auto next = oa::kingdoms::app::begin_battle();
    const auto opened = oa::kingdoms::app::prepare_skirmish_resume(*next, save.string().c_str());
    OA_CHECK(opened.has_value());
    if (!opened)
        return;
    expect_run(play(store, *opened, later_ticks, next.get(), &rules, trace), label);
    OA_CHECK(players_hold(trace, resumed_seats));
}

void save_skirmish(oa::AssetStore& store, const std::filesystem::path& root) {
    using namespace oa::kingdoms;
    auto rules = app::skirmish_settings();
    rules.random_start_locations = 0;
    const auto save = root / "skirmish.tak";
    auto battle = app::begin_battle();
    expect_run(play(store, "Alkhest Quadrille", saved_tick, battle.get(), &rules), "skirmish save");
    OA_CHECK(app::save_match(*battle, save.string().c_str()));
    auto written = open_save(save);
    OA_CHECK(static_cast<bool>(written));
    if (!written)
        return;
    const auto folder = recorded_saves();
    if (folder.empty())
        std::cerr << "skipping recorded skirmish layout: kingdoms-saves is absent\n";
    else
        compare_recorded(*written, folder);
    resume_file(store, save, root / "skirmish-resumed.trace", rules, "skirmish resume");
}

/// Load keeps the saved sides when the menu seats are different, and does not
/// add a commander for a seat the save did not list. Zhon's name uses Z.
/// @return the Match types line of that save, empty when the save did not start
std::string resume_other_side(oa::AssetStore& store, const std::filesystem::path& root) {
    using namespace oa::kingdoms;
    auto rules = app::skirmish_settings();
    rules.random_start_locations = 0;
    const app::SkirmishSides sides{"Zhon", "Taros"};
    const auto save = root / "zhon.tak";
    auto battle = app::begin_battle();
    const auto written =
        play(store, "Alkhest Quadrille", saved_tick, battle.get(), &rules, {}, &sides);
    expect_run(written, "zhon save");
    const auto types = match_types_line(written.report);
    OA_CHECK(!types.empty());
    OA_CHECK(app::save_match(*battle, save.string().c_str()));
    auto next = app::begin_battle();
    const auto opened = app::prepare_skirmish_resume(*next, save.string().c_str());
    OA_CHECK(opened.has_value());
    if (!opened)
        return {};
    auto menu = app::skirmish_settings();
    menu.random_start_locations = 0;
    const auto loaded = play(store, *opened, later_ticks, next.get(), &menu);
    expect_run(loaded, "zhon resume");
    OA_CHECK(match_types_line(loaded.report) == types);
    return types;
}

const char* summary_text(oa::data::save_bank::Bank& bank, const char* field) {
    if (!oa::data::save_bank::bank_open_account(&bank, "Summary"))
        return nullptr;
    return oa::data::save_bank::bank_get_text(&bank, field, nullptr);
}

void resume_recorded(oa::AssetStore& store, const std::filesystem::path& root) {
    const auto folder = recorded_saves();
    if (folder.empty()) {
        std::cerr << "skipping recorded skirmish load: kingdoms-saves is absent\n";
        return;
    }
    const auto path = folder / recorded_skirmish;
    auto recorded = open_save(path);
    OA_CHECK(static_cast<bool>(recorded));
    if (!recorded)
        return;
    const char* map = summary_text(*recorded, "Map");
    OA_CHECK(map != nullptr && map[0] != '\0');
    if (map == nullptr || map[0] == '\0')
        return;
    const std::string expected(map);
    recorded.reset();
    auto rules = oa::kingdoms::app::skirmish_settings();
    rules.random_start_locations = 0;
    auto next = oa::kingdoms::app::begin_battle();
    const auto opened = oa::kingdoms::app::prepare_skirmish_resume(*next, path.string().c_str());
    OA_CHECK(opened.has_value());
    if (!opened)
        return;
    OA_CHECK(*opened == expected);
    expect_run(
        play(store, *opened, later_ticks, next.get(), &rules, root / "recorded-resumed.trace"),
        "recorded skirmish"
    );
    OA_CHECK(players_hold(root / "recorded-resumed.trace", resumed_seats));

    // A blank Map uses the Mission text from the same file.
    auto source = open_save(path);
    OA_CHECK(static_cast<bool>(source));
    if (!source)
        return;
    const char* mission = summary_text(*source, "Mission");
    OA_CHECK(mission != nullptr && mission[0] != '\0');
    if (mission == nullptr || mission[0] == '\0')
        return;
    const std::string mission_name(mission);
    source.reset();
    const auto blank = root / "blank-map.tak";
    std::error_code error;
    std::filesystem::copy_file(
        path, blank, std::filesystem::copy_options::overwrite_existing, error
    );
    OA_CHECK(!error);
    if (error)
        return;
    auto edited = open_save(blank);
    OA_CHECK(static_cast<bool>(edited));
    if (!edited || !oa::data::save_bank::bank_open_account(edited.get(), "Summary"))
        return;
    OA_CHECK(oa::data::save_bank::bank_set_text(edited.get(), "Map", ""));
    const auto sink = oa::data::save_bank::stdio_file_sink();
    OA_CHECK(
        oa::data::save_bank::bank_write_file(
            edited.get(),
            blank.string().c_str(),
            oa::kingdoms::data::persist::savegame_description,
            true,
            false,
            &sink,
            oa::kingdoms::data::persist::bank_layout
        )
    );
    edited.reset();
    auto named = oa::kingdoms::app::begin_battle();
    const auto ground = oa::kingdoms::app::prepare_skirmish_resume(*named, blank.string().c_str());
    OA_CHECK(ground.has_value());
    if (!ground)
        return;
    OA_CHECK(*ground == mission_name);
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

    MenuPlay() {
        run.folder = oa::test::require_kingdoms_game_directory("resumed match");
        run.headless = run.skip_intro = run.cinema.muted = true;
        run.frame_limit = 10000;
        run.seed = match_seed;
        hooks = run.game_hooks();
    }

    bool start() { return open_room() && begin(); }

    bool open_room() {
        if (!hooks.create(&run))
            return false;
        click(121, 298);
        if (!run.in_setup)
            return false;
        // Start Locations off: each side takes its own marker.
        click(564, 137);
        return run.setup_battle->rules.random_start_locations == 0;
    }

    bool begin() {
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

/// Saves at the battle menu, loads that file at the same menu and plays on.
/// @return true when the loaded match ran
bool menu_save_and_load(SavedLeaf& leaf, const std::filesystem::path& resumed) {
    using oa::kingdoms::app::battle_menu_open;
    using oa::kingdoms::app::battle_menu_shift;
    namespace menu_keys = oa::kingdoms::app::menu_keys;
    MenuPlay play;
    OA_CHECK(play.start());
    if (!play.run.showing_battle)
        return false;
    play.steps(static_cast<int>(saved_tick));
    play.key(menu_keys::f1);
    OA_CHECK(play.run.battle && battle_menu_open(*play.run.battle));
    if (!play.run.battle || !battle_menu_open(*play.run.battle))
        return false;
    const auto [dx, dy] = battle_menu_shift(*play.run.battle);
    play.click(442 + dx, 139 + dy);
    play.key('r');
    play.key(menu_keys::enter);
    leaf.path = saved_battle_path(play.run);
    OA_CHECK(!leaf.path.empty());
    if (leaf.path.empty())
        return false;
    {
        auto written = open_save(leaf.path);
        OA_CHECK(static_cast<bool>(written));
        if (written)
            reject_engine_accounts(account_names(*written));
    }
    if (battle_menu_open(*play.run.battle))
        play.key(menu_keys::f1);
    play.key(menu_keys::f1);
    OA_CHECK(battle_menu_open(*play.run.battle));
    if (!battle_menu_open(*play.run.battle))
        return false;
    const auto [load_dx, load_dy] = battle_menu_shift(*play.run.battle);
    play.click(358 + load_dx, 139 + load_dy);
    OA_CHECK(play.run.chooser != nullptr);
    if (!play.run.chooser)
        return false;
    play.run.trace_digest = resumed;
    play.run.pending.clear();
    play.key(menu_keys::enter);
    OA_CHECK(reported(play.run, "Ready for play."));
    OA_CHECK(play.run.showing_battle);
    play.steps(static_cast<int>(later_ticks));
    return play.run.showing_battle;
}

/// The battle menu's Save writes the recorded layout, and its Load opens that
/// file and plays on with every seat named.
void menu_round_trip(const std::filesystem::path& root) {
    const auto resumed = root / "menu-resumed.trace";
    SavedLeaf leaf;
    // The trace is complete once the run closes.
    if (!menu_save_and_load(leaf, resumed))
        return;
    OA_CHECK(players_hold(resumed, resumed_seats));
}

/// The players' part of the first tick in a trace, empty when it has none.
std::vector<uint32_t> first_players(const std::filesystem::path& trace) {
    std::vector<TraceRecord> records;
    OA_CHECK(read_trace(trace, records));
    for (const auto& record : records)
        if (record.word[0] == static_cast<uint32_t>(oa::sim::trace::RecordKind::section) &&
            record.word[2] == static_cast<uint32_t>(oa::sim::trace::Section::players))
            return {record.word.begin(), record.word.end()};
    OA_CHECK(false);
    return {};
}

/// The players' part of the first tick of a match whose sixth seat, a vacant
/// one, has this label in the room.
std::vector<uint32_t> players_after(const std::filesystem::path& trace, std::string_view label) {
    {
        MenuPlay play;
        play.run.trace_digest = trace;
        if (!play.open_room()) {
            OA_CHECK(false);
            return {};
        }
        auto& seat = play.run.setup_battle->game.players[5];
        OA_CHECK(!seat.occupied);
        std::fill(std::begin(seat.name), std::end(seat.name), '\0');
        std::copy(label.begin(), label.end(), seat.name);
        OA_CHECK(play.begin());
        play.steps(1);
    }
    return first_players(trace);
}

/// A match takes the room's vacant seats with it, down to their labels.
void vacant_seats_reach_the_match(const std::filesystem::path& root) {
    const auto first = players_after(root / "vacant-first.trace", "Player 6");
    OA_CHECK(!first.empty());
    OA_CHECK(players_after(root / "vacant-again.trace", "Player 6") == first);
    OA_CHECK(players_after(root / "vacant-other.trace", "Nobody") != first);
}

/// A recorded Creon skirmish loads with Creon's commander and every seat named.
void resume_recorded_creon(oa::AssetStore& store, const std::filesystem::path& root) {
    const auto folder = recorded_saves();
    if (folder.empty()) {
        std::cerr << "skipping recorded Creon load: kingdoms-saves is absent\n";
        return;
    }
    const auto path = folder / recorded_creon;
    auto rules = oa::kingdoms::app::skirmish_settings();
    rules.random_start_locations = 0;
    auto next = oa::kingdoms::app::begin_battle();
    const auto opened = oa::kingdoms::app::prepare_skirmish_resume(*next, path.string().c_str());
    OA_CHECK(opened.has_value());
    if (!opened)
        return;
    const auto trace = root / "creon-resumed.trace";
    const auto loaded = play(store, *opened, later_ticks, next.get(), &rules, trace);
    expect_run(loaded, "recorded Creon");
    // The original game saved this battle with its camera here. The battle goes
    // on from the same view, so its shots aim as they do there.
    OA_CHECK(next->state != nullptr);
    if (next->state) {
        OA_CHECK(next->state->fixed_view.x == 3184);
        OA_CHECK(next->state->fixed_view.y == 392);
    }
    // The menu seats are reported before the save is bound; the unit table
    // names the commander of the side the save recorded.
    const auto types = match_types_line(loaded.report);
    if (types.find("CRESAGE") == std::string::npos)
        std::cerr << "recorded Creon types: " << types << '\n';
    OA_CHECK(types.find("CRESAGE") != std::string::npos);
    OA_CHECK(players_hold(trace, resumed_seats));
}

/// Loads a skirmish save by name from the skirmish room and plays a tick.
void load_from_room(
    const std::filesystem::path& save, const std::string& name, const std::filesystem::path& trace
) {
    namespace menu_keys = oa::kingdoms::app::menu_keys;
    const auto saves = oa::platform::preferences::default_user_folder() /
                       std::string(oa::platform::kingdoms().id) /
                       std::string(oa::platform::application().saves_folder);
    std::error_code error;
    std::filesystem::create_directories(saves, error);
    SavedLeaf leaf{saves / name};
    std::filesystem::copy_file(
        save, leaf.path, std::filesystem::copy_options::overwrite_existing, error
    );
    OA_CHECK(!error);
    MenuPlay play;
    play.run.trace_digest = trace;
    play.run.seed = recorded_seed;
    OA_CHECK(play.open_room());
    play.click(143, 434);
    OA_CHECK(play.run.chooser != nullptr);
    if (!play.run.chooser)
        return;
    play.key(menu_keys::enter);
    OA_CHECK(play.run.showing_battle);
    if (play.run.showing_battle)
        play.steps(1);
}

/// Each recorded skirmish goes on with the players the original game has at the
/// first tick after it loads the same file.
void recorded_players_go_on(const std::filesystem::path& root) {
    const auto folder = recorded_saves();
    if (folder.empty()) {
        std::cerr << "skipping recorded players: kingdoms-saves is absent\n";
        return;
    }

    struct Recorded {
        const char* file;
        uint32_t tick;
        uint32_t players;
    };

    // Traced from the original game, one run for each file.
    constexpr Recorded recorded[] = {
        {"skirmish-aramon.tak", 318, 0xdd72f6f3},
        {"skirmish-taros.tak", 311, 0x920e0f6b},
        {"skirmish-veruna.tak", 358, 0x23217bff},
        {"skirmish-zhon.tak", 339, 0xe9cfac04},
        {"skirmish-creon.tak", 325, 0xeab31d08},
    };
    for (const auto& expected : recorded) {
        const auto trace = root / (std::string(expected.file) + ".trace");
        load_from_room(folder / expected.file, expected.file, trace);
        const auto players = first_players(trace);
        OA_CHECK(players.size() == 6);
        if (players.size() != 6)
            continue;
        if (players[1] != expected.tick || players[3] != expected.players)
            std::cerr << expected.file << ": tick " << players[1] << ", players " << std::hex
                      << players[3] << std::dec << '\n';
        OA_CHECK(players[1] == expected.tick);
        OA_CHECK(players[3] == expected.players);
    }
}

/// A recorded skirmish whose two players share a team loads with them allied,
/// and saving it again writes the same teams.
void teams_survive_a_load(oa::AssetStore& store, const std::filesystem::path& root) {
    namespace bank = oa::data::save_bank;
    namespace persist = oa::kingdoms::data::persist;
    const auto folder = recorded_saves();
    if (folder.empty()) {
        std::cerr << "skipping saved teams: kingdoms-saves is absent\n";
        return;
    }
    constexpr int32_t shared_team = 2;
    const auto source = root / "teams.tak";
    {
        auto edited = open_save(folder / recorded_skirmish);
        OA_CHECK(static_cast<bool>(edited));
        if (!edited)
            return;
        for (const char* seat : {"Player0", "Player1"}) {
            OA_CHECK(bank::bank_open_account(edited.get(), seat));
            OA_CHECK(bank::bank_set_int(edited.get(), "Team", shared_team));
        }
        const auto sink = bank::stdio_file_sink();
        OA_CHECK(
            bank::bank_write_file(
                edited.get(),
                source.string().c_str(),
                persist::savegame_description,
                true,
                false,
                &sink,
                persist::bank_layout
            )
        );
    }
    auto rules = oa::kingdoms::app::skirmish_settings();
    rules.random_start_locations = 0;
    auto battle = oa::kingdoms::app::begin_battle();
    const auto opened =
        oa::kingdoms::app::prepare_skirmish_resume(*battle, source.string().c_str());
    OA_CHECK(opened.has_value());
    if (!opened)
        return;
    expect_run(play(store, *opened, later_ticks, battle.get(), &rules), "saved teams");
    const auto again = root / "teams-again.tak";
    OA_CHECK(oa::kingdoms::app::save_match(*battle, again.string().c_str()));
    auto written = open_save(again);
    OA_CHECK(static_cast<bool>(written));
    if (!written)
        return;
    for (const char* seat : {"Player0", "Player1"}) {
        OA_CHECK(saved_team(*written, seat) == shared_team);
        std::array<uint8_t, OA_KINGDOMS_PLAYER_RECORD_COUNT> allied{};
        OA_CHECK(bank::bank_open_blob_name(written.get(), "Alliances"));
        OA_CHECK(bank::bank_blob_size(written.get()) == static_cast<int32_t>(allied.size()));
        bank::bank_blob_read(written.get(), allied.data(), static_cast<uint32_t>(allied.size()));
        OA_CHECK(allied[0] == 1);
        OA_CHECK(allied[1] == 1);
        OA_CHECK(allied[2] == 0);
    }
}

enum class FoldedSide { written, plain, failed };

/// Rewrites Player0's side in lower case. A side with no capital letter is
/// plain, so the caller skips that case. A copy or write error fails the test.
FoldedSide
write_folded_side(const std::filesystem::path& source, const std::filesystem::path& dest) {
    std::error_code error;
    std::filesystem::copy_file(
        source, dest, std::filesystem::copy_options::overwrite_existing, error
    );
    if (error) {
        std::cerr << "folded side copy: " << error.message() << '\n';
        return FoldedSide::failed;
    }
    auto bank = open_save(dest);
    if (!bank || !oa::data::save_bank::bank_open_account(bank.get(), "Player0")) {
        std::cerr << "folded side has no Player0 account\n";
        return FoldedSide::failed;
    }
    const char* side = oa::data::save_bank::bank_get_text(bank.get(), "Side", nullptr);
    if (side == nullptr || side[0] == '\0') {
        std::cerr << "folded side has no Player0 Side\n";
        return FoldedSide::failed;
    }
    std::string lower;
    bool capital = false;
    for (unsigned char letter : std::string_view(side)) {
        if (letter >= 'A' && letter <= 'Z') {
            capital = true;
            lower.push_back(static_cast<char>(letter - 'A' + 'a'));
        } else {
            lower.push_back(static_cast<char>(letter));
        }
    }
    if (!capital)
        return FoldedSide::plain;
    if (!oa::data::save_bank::bank_set_text(bank.get(), "Side", lower.c_str())) {
        std::cerr << "folded side could not store Side\n";
        return FoldedSide::failed;
    }
    const auto sink = oa::data::save_bank::stdio_file_sink();
    if (!oa::data::save_bank::bank_write_file(
            bank.get(),
            dest.string().c_str(),
            oa::kingdoms::data::persist::savegame_description,
            true,
            false,
            &sink,
            oa::kingdoms::data::persist::bank_layout
        )) {
        std::cerr << "folded side could not be written\n";
        return FoldedSide::failed;
    }
    return FoldedSide::written;
}

/// A side stored in another letter case still selects that side's commander.
void resume_folded_side(
    oa::AssetStore& store, const std::filesystem::path& root, const std::string& types
) {
    if (types.empty())
        return;
    const auto folded = root / "folded-side.tak";
    const auto wrote = write_folded_side(root / "zhon.tak", folded);
    if (wrote == FoldedSide::plain) {
        std::cerr << "skipping folded side: Player0 Side has no capital letter\n";
        return;
    }
    OA_CHECK(wrote == FoldedSide::written);
    if (wrote != FoldedSide::written)
        return;
    auto menu = oa::kingdoms::app::skirmish_settings();
    menu.random_start_locations = 0;
    auto next = oa::kingdoms::app::begin_battle();
    const auto opened = oa::kingdoms::app::prepare_skirmish_resume(*next, folded.string().c_str());
    OA_CHECK(opened.has_value());
    if (!opened)
        return;
    const auto loaded = play(store, *opened, later_ticks, next.get(), &menu);
    expect_run(loaded, "folded side");
    OA_CHECK(match_types_line(loaded.report) == types);
}

void compare_chapter(oa::data::save_bank::Bank& written, const std::filesystem::path& folder) {
    auto recorded = open_save(folder / recorded_chapter);
    OA_CHECK(static_cast<bool>(recorded));
    if (!recorded)
        return;
    expect_same(
        without_triggers(account_names(written)),
        without_triggers(account_names(*recorded)),
        "chapter accounts"
    );
    expect_same(summary_fields(written), summary_fields(*recorded), "chapter Summary fields");
    expect_same(summary_blobs(written), summary_blobs(*recorded), "chapter Summary blobs");
    const auto saved_radar = radar_bytes(written);
    const auto recorded_radar = radar_bytes(*recorded);
    if (saved_radar != recorded_radar)
        std::cerr << "Radar Image " << saved_radar << " against " << recorded_radar << '\n';
    OA_CHECK(saved_radar == recorded_radar);
    OA_CHECK(saved_radar > 0);
}

/// One chapter save uses the recorded chapter's accounts, and Load opens that file.
void save_chapter(oa::AssetStore& store, const std::filesystem::path& root) {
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
    const auto open_page = [&] {
        story.victory.reset();
        story.journal.resume_page("book of darien.tdf", 1);
        OA_CHECK(story.journal.problem.empty());
        OA_CHECK(story.read_orders(store).empty());
    };
    open_page();
    const auto save = root / "chapter.tak";
    auto battle = app::begin_battle();
    expect_run(
        play(store, "chapter", saved_tick, battle.get(), nullptr, {}, nullptr, &story),
        "chapter save"
    );
    OA_CHECK(app::save_match(*battle, save.string().c_str()));
    auto written = open_save(save);
    OA_CHECK(static_cast<bool>(written));
    if (!written)
        return;
    const auto names = account_names(*written);
    reject_engine_accounts(names);
    const auto folder = recorded_saves();
    if (folder.empty())
        std::cerr << "skipping recorded chapter layout: kingdoms-saves is absent\n";
    else
        compare_chapter(*written, folder);
    open_page();
    auto next = app::begin_battle();
    const auto location = app::prepare_chapter_resume(*next, story, store, save.string().c_str());
    OA_CHECK(location.has_value());
    if (!location)
        return;
    story.journal.resume_page(
        story.books.at(static_cast<size_t>(location->book)).file, location->page
    );
    OA_CHECK(story.read_orders(store).empty());
    expect_run(
        play(store, "chapter", later_ticks, next.get(), nullptr, {}, nullptr, &story),
        "chapter resume"
    );
}

/// Writes the smallest bank a skirmish Load would accept, plus one Resume field.
/// That field is the account an earlier engine build stored beside the original layout.
bool write_early_save(const std::filesystem::path& path) {
    namespace bank = oa::data::save_bank;
    namespace persist = oa::kingdoms::data::persist;
    bank::Bank saved{};
    if (!bank::bank_reset(&saved))
        return false;

    struct Close {
        bank::Bank* bank;

        ~Close() { bank::bank_destroy(bank); }
    } close{&saved};

    bank::bank_open_account(&saved, "Summary");
    if (!bank::bank_set_int(&saved, "Gametype", 2) ||
        !bank::bank_set_text(&saved, "Mission", "Abnar's Terrace"))
        return false;
    bank::bank_open_account(&saved, "Players");
    if (!bank::bank_set_int(&saved, "Human Player", 0))
        return false;
    bank::bank_open_account(&saved, "Units");
    if (!bank::bank_set_int(&saved, "Number of Units", 1))
        return false;
    bank::bank_open_account(&saved, "Resume");
    if (!bank::bank_set_int(&saved, "Version", 1))
        return false;
    const auto sink = bank::stdio_file_sink();
    return bank::bank_write_file(
        &saved,
        path.string().c_str(),
        persist::savegame_description,
        true,
        false,
        &sink,
        persist::bank_layout
    );
}

/// Load of a file that still carries Resume reports the ordinary corrupt notice
/// and leaves the battle that is already showing in place.
void refuse_early_save() {
    using oa::kingdoms::app::battle_menu_open;
    using oa::kingdoms::app::battle_menu_shift;
    namespace menu_keys = oa::kingdoms::app::menu_keys;
    const auto folder = oa::platform::preferences::default_user_folder() /
                        std::string(oa::platform::kingdoms().id) /
                        std::string(oa::platform::application().saves_folder);
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    OA_CHECK(!error);
    if (error)
        return;
    SavedLeaf leaf;
    leaf.path = folder / "early.tak";
    OA_CHECK(write_early_save(leaf.path));
    auto opened = open_save(leaf.path);
    OA_CHECK(static_cast<bool>(opened));
    if (!opened)
        return;
    const auto names = account_names(*opened);
    OA_CHECK(names.contains("Resume"));
    OA_CHECK(names.contains("Summary"));
    OA_CHECK(names.contains("Players"));
    OA_CHECK(names.contains("Units"));
    opened.reset();
    OA_CHECK(!oa::kingdoms::app::resume_file_readable(leaf.path.string().c_str()));
    auto battle = oa::kingdoms::app::begin_battle();
    const auto resumed =
        oa::kingdoms::app::prepare_skirmish_resume(*battle, leaf.path.string().c_str());
    OA_CHECK(!resumed.has_value());
    // Starting the prepared match would play the refused file. Stop so the
    // check fails here instead.
    if (resumed)
        return;
    MenuPlay play;
    OA_CHECK(play.start());
    if (!play.run.showing_battle || !play.run.battle)
        return;
    auto* live = play.run.battle.get();
    play.steps(2);
    play.key(menu_keys::f1);
    OA_CHECK(battle_menu_open(*play.run.battle));
    if (!play.run.battle || !battle_menu_open(*play.run.battle))
        return;
    const auto [dx, dy] = battle_menu_shift(*play.run.battle);
    play.click(358 + dx, 139 + dy);
    OA_CHECK(play.run.chooser != nullptr);
    if (!play.run.chooser)
        return;
    play.run.pending.clear();
    play.key(menu_keys::enter);
    OA_CHECK(reported(play.run, "SAVED_GAME_CURRUPT"));
    OA_CHECK(!reported(play.run, "Ready for play."));
    OA_CHECK(!reported(play.run, "Choose a saved skirmish."));
    OA_CHECK(play.run.showing_battle);
    OA_CHECK(play.run.battle.get() == live);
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
    refuse_early_save();
    save_skirmish(store, root);
    const auto types = resume_other_side(store, root);
    resume_folded_side(store, root, types);
    resume_recorded(store, root);
    resume_recorded_creon(store, root);
    recorded_players_go_on(root);
    teams_survive_a_load(store, root);
    save_chapter(store, root);
    menu_round_trip(root);
    vacant_seats_reach_the_match(root);
    prefs::use_location_roots(prefs::LocationLayout::host);
    return oa::test::check_exit_status();
}
