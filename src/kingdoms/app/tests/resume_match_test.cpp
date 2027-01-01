// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A skirmish save uses the same accounts as a recorded skirmish, and Load
// opens that file, including a side name written in another letter case.
// A file that still carries a Resume account is refused, and so is one that asks
// for more than a match holds or that the installed game cannot load. Two to eight players come back with their rules,
// and the player's units in their groups.
// Restart in a loaded battle begins the saved battle again.
#include "campaign.hpp"
#include "far_shot.hpp"
#include "input_script.hpp"
#include "match_keys.hpp"
#include "match_setup.hpp"
#include "menu_play.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"

#include "oa/base/bytes.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/persist/match_sections.hpp"
#include "oa/kingdoms/data/persist/sight_grid.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/features/archive.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/sim/trace/stream.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t saved_tick = 40;
constexpr std::size_t later_ticks = 2;
/// A battle of many players is saved after its computers have built and fought.
constexpr int crowded_tick = 600;
constexpr int crowded_later = 100;
constexpr uint32_t match_seed = 7;
using oa::kingdoms::app::MenuPlay;
/// Seed of the original game's traces. The computer player's name depends on it.
constexpr uint32_t recorded_seed = 1;
constexpr uint32_t resumed_seats = OA_KINGDOMS_PLAYER_COUNT;
/// A map with starts for eight players and no script.
constexpr const char* eight_starts = "Black Heart Jungle";
constexpr std::string_view refusal_text = "The saved game file is corrupted.";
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
    // A mod without an id or name cannot be written. Dismissing the
    // warning must return to this same battle, ready for another save.
    const auto* battle = play.run.battle.get();
    auto& mod = play.run.battle->state->saved_mod;
    mod.emplace();
    play.key('x');
    play.key(menu_keys::enter);
    OA_CHECK(reported(play.run, "Could not save x.tak"));
    OA_CHECK(reported(play.run, "Message box ok"));
    OA_CHECK(saved_battle_path(play.run).empty());
    play.key(menu_keys::enter);
    OA_CHECK(play.run.showing_battle && play.run.battle.get() == battle);
    if (!play.run.showing_battle || play.run.battle.get() != battle)
        return false;
    mod.reset();
    play.key(menu_keys::f1);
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

/// The folder the menus read saved skirmishes from.
std::filesystem::path saves_folder() {
    const auto folder = oa::platform::preferences::default_user_folder() /
                        std::string(oa::platform::kingdoms().id) /
                        std::string(oa::platform::application().saves_folder);
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    OA_CHECK(!error);
    return folder;
}

/// Chooses a save, the only one in the player's folder, in an open skirmish room.
void load_in_room(MenuPlay& play, const std::filesystem::path& save) {
    const SavedLeaf leaf{saves_folder() / "chosen.tak"};
    std::error_code error;
    std::filesystem::copy_file(
        save, leaf.path, std::filesystem::copy_options::overwrite_existing, error
    );
    OA_CHECK(!error);
    play.click(143, 434);
    OA_CHECK(play.run.chooser != nullptr);
    if (play.run.chooser)
        play.key(oa::kingdoms::app::menu_keys::enter);
}

/// Loads a recorded skirmish from the skirmish room and plays a tick.
void load_from_room(const std::filesystem::path& save, const std::filesystem::path& trace) {
    MenuPlay play;
    play.run.trace_digest = trace;
    play.run.seed = recorded_seed;
    OA_CHECK(play.open_room());
    load_in_room(play, save);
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
        load_from_room(folder / expected.file, trace);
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
    bank::bank_open_account(&saved, "Player0");
    if (!bank::bank_set_int(&saved, "Controller", 1))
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

/// The game's own box tells why the save was refused. OK closes it.
void dismiss_refusal(MenuPlay& play, std::string_view words = refusal_text) {
    auto& run = play.run;
    OA_CHECK(!run.chooser && run.requester != nullptr);
    if (!run.requester)
        return;
    std::string shown;
    for (const auto& item : run.message_box.root.children)
        if (item.name.text == "Message" && item.state >= 0)
            shown = item.texts.at(static_cast<std::size_t>(item.state)).text.text;
    if (shown != words)
        std::cerr << "the box says: " << shown << '\n';
    OA_CHECK(shown == words);
    play.key(oa::kingdoms::app::menu_keys::enter);
    OA_CHECK(!run.requester && !run.paused);
}

/// A corrupted file ends what it was chosen in, as in the original: its box stands over the
/// main menu, which takes the next press once the box is answered.
void dismiss_to_main_menu(MenuPlay& play) {
    auto& run = play.run;
    const auto at_menu = [&] {
        return !run.showing_battle && !run.battle && !run.skirmish && !run.in_setup && !run.story;
    };
    OA_CHECK(at_menu());
    dismiss_refusal(play);
    OA_CHECK(at_menu());
    play.click(121, 298);
    OA_CHECK(run.in_setup && run.skirmish);
}

/// Opens the battle menu's Load and chooses the only save in the player's folder.
void load_in_battle(MenuPlay& play) {
    namespace app = oa::kingdoms::app;
    play.key(app::menu_keys::f1);
    OA_CHECK(play.run.battle && app::battle_menu_open(*play.run.battle));
    if (!play.run.battle || !app::battle_menu_open(*play.run.battle))
        return;
    const auto [dx, dy] = app::battle_menu_shift(*play.run.battle);
    play.click(358 + dx, 139 + dy);
    OA_CHECK(play.run.chooser != nullptr);
    play.run.pending.clear();
    if (play.run.chooser)
        play.key(app::menu_keys::enter);
}

/// Load of a file that still carries Resume reports the ordinary corrupt notice
/// and ends the battle that is showing.
void refuse_early_save() {
    const SavedLeaf leaf{saves_folder() / "early.tak"};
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
    play.steps(2);
    load_in_battle(play);
    OA_CHECK(reported(play.run, "SAVED_GAME_CURRUPT"));
    OA_CHECK(!reported(play.run, "Ready for play."));
    OA_CHECK(!reported(play.run, "Choose a saved skirmish."));
    dismiss_to_main_menu(play);
}

/// Load of a mission's saved game in a skirmish says the file is corrupted, as the original
/// does, over the main menu, whether the battle or its room was open.
void refuse_mission_save(const std::filesystem::path& folder) {
    if (folder.empty()) {
        std::cerr << "skipping refused mission save: kingdoms-saves is absent\n";
        return;
    }
    const SavedLeaf leaf{saves_folder() / "mission.tak"};
    std::error_code ec;
    std::filesystem::copy_file(folder / recorded_chapter, leaf.path, ec);
    OA_CHECK(!ec);
    MenuPlay play;
    OA_CHECK(play.start());
    if (!play.run.showing_battle || !play.run.battle)
        return;
    play.steps(2);
    load_in_battle(play);
    OA_CHECK(reported(play.run, "SAVED_GAME_CURRUPT"));
    dismiss_to_main_menu(play);
    play.run.pending.clear();
    load_in_room(play, folder / recorded_chapter);
    OA_CHECK(reported(play.run, "SAVED_GAME_CURRUPT"));
    dismiss_to_main_menu(play);
    // The room opened from there plays its battle.
    OA_CHECK(play.begin());
    play.steps(2);
}

/// The map stands still while a box of the battle is open, for a held arrow key and for the
/// pointer at the picture's edge. Recorded from the original, with the save box, the load box
/// and the game information open.
void map_stands_behind_boxes() {
    namespace app = oa::kingdoms::app;
    namespace menu_keys = app::menu_keys;
    using Event = app::MenuEvent;
    MenuPlay play;
    OA_CHECK(play.start());
    auto& run = play.run;
    if (!run.showing_battle || !run.battle)
        return;
    play.steps(2);
    const auto& game = run.battle->state->game;
    const auto view = [&] { return std::pair{game.view_x, game.view_y}; };
    const auto move = [&](int x, int y) {
        run.cinema.input.push_back({.kind = Event::Kind::move, .x = x, .y = y, .focused = true});
        OA_CHECK(play.hooks.receive_input(&run));
    };
    /// Holds one way and then the other, so that no edge of the map can stop both.
    const auto moves = [&] {
        bool moved = false;
        for (const int code : {menu_keys::right, menu_keys::left}) {
            const auto before = view();
            play.key(code);
            play.steps(8);
            run.cinema.input.push_back({Event::Kind::key_up, 0, 0, code});
            OA_CHECK(play.hooks.receive_input(&run));
            moved = moved || view() != before;
        }
        for (const int x : {run.frame->width() - 1, 0}) {
            const auto before = view();
            move(x, 200);
            play.steps(8);
            moved = moved || view() != before;
        }
        move(300, 200);
        return moved;
    };
    OA_CHECK(moves());
    const auto boxed = [&](const char* button) {
        app::runtime_calls::open_chooser(run, button);
        OA_CHECK(run.chooser != nullptr);
        play.steps(1);
        OA_CHECK(!moves());
        play.key(menu_keys::escape);
        OA_CHECK(!run.chooser && run.showing_battle);
        play.steps(1);
        OA_CHECK(moves());
    };
    boxed("SaveGame");
    const SavedLeaf leaf{saves_folder() / "behind.tak"};
    OA_CHECK(write_early_save(leaf.path));
    boxed("LoadGame");
    play.key(menu_keys::f2);
    OA_CHECK(run.information);
    play.steps(1);
    OA_CHECK(!moves());
}

const oa::data::save_bank::BankAccount*
find_account(const oa::data::save_bank::Bank& bank, std::string_view name) {
    for (int32_t i = 0; bank.accounts != nullptr && i < bank.accounts->count; ++i)
        if (name == bank.accounts->items[i].name)
            return &bank.accounts->items[i];
    return nullptr;
}

/// Every named number and text of an account, in the order they were written.
std::vector<std::string> account_values(const oa::data::save_bank::BankAccount& account) {
    std::vector<std::string> values;
    for (int32_t i = 0; i < account.field_count; ++i) {
        const auto& field = account.fields[i];
        values.push_back(
            std::string(field.name) + " = " +
            (field.text ? std::string(field.text)
                        : std::to_string(field.integer) + " " + std::to_string(field.real))
        );
    }
    return values;
}

/// The units of a save, each with what the load must bring back: its type, seat
/// and slot, its place and heading, its health, kills and experience.
std::vector<std::string> saved_units(oa::data::save_bank::Bank& bank) {
    namespace sb = oa::data::save_bank;
    using oa::kingdoms::data::persist::SavedUnit;
    std::vector<std::string> units;
    OA_CHECK(sb::bank_open_account(&bank, "Units"));
    const int32_t count = sb::bank_get_int(&bank, "Number of Units", 0);
    for (int32_t index = 0; index < count; ++index) {
        OA_CHECK(sb::bank_open_blob_id(&bank, index));
        std::string bytes(sizeof(SavedUnit), '\0');
        OA_CHECK(sb::bank_blob_read(&bank, bytes.data(), sizeof(SavedUnit)) == sizeof(SavedUnit));
        units.push_back(
            bytes.substr(0, offsetof(SavedUnit, order_count)) +
            bytes.substr(
                offsetof(SavedUnit, pos_x),
                offsetof(SavedUnit, level_override) - offsetof(SavedUnit, pos_x)
            )
        );
    }
    return units;
}

/// The players, their mana, the rules, the clock and the units of two saves agree.
void expect_same_battle(
    const std::filesystem::path& before, const std::filesystem::path& after, uint16_t players
) {
    auto first = open_save(before);
    auto second = open_save(after);
    OA_CHECK(first && second);
    if (!first || !second)
        return;
    expect_same(account_names(*second), account_names(*first), "accounts after the load");
    for (const auto& name : account_names(*first)) {
        // Units are compared one by one, without the orders they are given at the load.
        const auto* left = find_account(*first, name);
        const auto* right = find_account(*second, name);
        if (name == "Units" || !left || !right)
            continue;
        const bool same = account_values(*left) == account_values(*right);
        if (!same)
            std::cerr << players << " players: " << name << " changed\n";
        OA_CHECK(same);
    }
    const auto units = saved_units(*first);
    OA_CHECK(units.size() >= players);
    OA_CHECK(saved_units(*second) == units);
}

struct SavedRules {
    int32_t monarch_death{};
    uint8_t random_starts{};
    uint8_t mapping{};
    uint8_t sight{};
    uint8_t crusades{};
    int32_t units{};

    void put(oa::kingdoms::KingdomsMatchSettings& rules) const {
        rules.monarch_death = monarch_death;
        rules.random_start_locations = random_starts;
        rules.mapping_on = mapping;
        rules.los_on = sight;
        rules.crusades_balance = crusades;
        rules.unit_modulus = units;
    }

    bool held_by(const oa::kingdoms::KingdomsMatchSettings& rules) const {
        return rules.monarch_death == monarch_death &&
               rules.random_start_locations == random_starts && rules.mapping_on == mapping &&
               rules.los_on == sight && rules.crusades_balance == crusades &&
               rules.unit_modulus == units;
    }
};

constexpr SavedRules plain_rules{1, 0, 1, 1, 0, 150};
constexpr SavedRules other_rules{0, 1, 0, 0, 1, 150};
// The rooms the saves are loaded in, each with the other's rules and more units.
constexpr SavedRules plain_room{1, 0, 1, 1, 0, 500};
constexpr SavedRules other_room{0, 1, 0, 0, 1, 500};

/// Plays a skirmish of this many players and saves it in mid-battle.
void save_players(
    const std::filesystem::path& save, uint16_t players, const SavedRules& rules, int ticks
) {
    MenuPlay play;
    OA_CHECK(play.open_room(players, eight_starts));
    rules.put(play.run.setup_battle->rules);
    OA_CHECK(play.begin());
    if (!play.run.battle)
        return;
    play.steps(ticks);
    OA_CHECK(oa::kingdoms::app::save_match(*play.run.battle, save.string().c_str()));
}

/// The state digest of one tick in a trace, or nothing when it is not there.
std::optional<uint32_t> state_at(const std::filesystem::path& trace, uint32_t tick) {
    std::vector<TraceRecord> records;
    OA_CHECK(read_trace(trace, records));
    for (const auto& record : records)
        if (record.word[0] == static_cast<uint32_t>(oa::sim::trace::RecordKind::section) &&
            record.word[1] == tick &&
            record.word[2] == static_cast<uint32_t>(oa::sim::trace::Section::total))
            return record.word[3];
    return std::nullopt;
}

struct Crowd {
    uint16_t players{};
    const SavedRules& rules;
    const SavedRules& room;
    uint32_t first{}; ///< the original's state at the first tick after it loads the save
    uint32_t last{};  ///< the original's state a hundred ticks after the save
};

// Traced from the original game, which loaded the same eight saves with seed one.
constexpr Crowd crowds[] = {
    {2, plain_rules, other_room, 0xe6c7f7d1, 0xffb52308},
    {3, plain_rules, other_room, 0x4c69e124, 0x802c93fd},
    {4, plain_rules, other_room, 0x51717846, 0x4970996a},
    {5, plain_rules, other_room, 0xbeecaff2, 0x212c4a7d},
    {6, plain_rules, other_room, 0xa1aed4b8, 0x4e706de7},
    {7, plain_rules, other_room, 0xf79b48f5, 0x41806cea},
    {8, plain_rules, other_room, 0xb4051c1d, 0x47d5f0c1},
    {3, other_rules, plain_room, 0xed24ee5d, 0x13d382d7},
};

/// Loads the crowd's save in a room with other rules, saves it again at once
/// and plays on.
void play_loaded(
    const std::filesystem::path& save,
    const std::filesystem::path& again,
    const std::filesystem::path& trace,
    const Crowd& crowd
) {
    MenuPlay play;
    play.run.trace_digest = trace;
    play.run.seed = recorded_seed;
    OA_CHECK(play.open_room());
    crowd.room.put(play.run.setup_battle->rules);
    load_in_room(play, save);
    OA_CHECK(play.run.showing_battle && play.run.battle);
    if (!play.run.showing_battle || !play.run.battle)
        return;
    OA_CHECK(crowd.rules.held_by(play.run.battle->state->rules));
    OA_CHECK(oa::kingdoms::app::save_match(*play.run.battle, again.string().c_str()));
    play.steps(crowded_later);
    OA_CHECK(play.run.showing_battle);
}

/// A battle of this many players comes back from its save with its players, its
/// units and its rules, whatever the room holds. It plays on as the original
/// game does from the same file.
void players_come_back(const std::filesystem::path& root, const Crowd& crowd) {
    const auto save = root / "players.tak";
    const auto again = root / "players-again.tak";
    const auto trace = root / "players.trace";
    save_players(save, crowd.players, crowd.rules, crowded_tick);
    play_loaded(save, again, trace, crowd);
    expect_same_battle(save, again, crowd.players);
    const auto first = state_at(trace, crowded_tick + 1);
    const auto last = state_at(trace, crowded_tick + crowded_later);
    if (first != crowd.first || last != crowd.last)
        std::cerr << crowd.players << " players: state " << std::hex << first.value_or(0) << " and "
                  << last.value_or(0) << std::dec << '\n';
    OA_CHECK(first == crowd.first);
    OA_CHECK(last == crowd.last);
}

/// Changes one saved unit's record.
template <class Change>
void change_unit(oa::data::save_bank::Bank& bank, Change change, int32_t index = 0) {
    namespace sb = oa::data::save_bank;
    oa::kingdoms::data::persist::SavedUnit unit{};
    OA_CHECK(sb::bank_open_account(&bank, "Units"));
    OA_CHECK(sb::bank_open_blob_id(&bank, index));
    OA_CHECK(sb::bank_blob_read(&bank, &unit, sizeof unit) == sizeof unit);
    change(unit);
    sb::bank_blob_seek(&bank, 0);
    OA_CHECK(sb::bank_blob_write(&bank, &unit, sizeof unit) == sizeof unit);
}

/// Writes a copy of a save with one change.
bool write_changed(
    const std::filesystem::path& whole,
    const std::filesystem::path& edited,
    void (*change)(oa::data::save_bank::Bank&)
) {
    namespace sb = oa::data::save_bank;
    namespace persist = oa::kingdoms::data::persist;
    auto bank = open_save(whole);
    OA_CHECK(static_cast<bool>(bank));
    if (!bank)
        return false;
    change(*bank);
    const auto sink = sb::stdio_file_sink();
    const bool written = sb::bank_write_file(
        bank.get(),
        edited.string().c_str(),
        persist::savegame_description,
        true,
        false,
        &sink,
        persist::bank_layout
    );
    OA_CHECK(written);
    return written;
}

/// A save that asks for more than a match holds is not readable, and choosing
/// one tells the player so over the room or the battle it was chosen in.
void refuse_crowded_saves(const std::filesystem::path& root) {
    namespace sb = oa::data::save_bank;
    using oa::base::bytes::store_le16;
    using oa::base::bytes::store_le32;
    using oa::kingdoms::app::resume_file_readable;
    const auto whole = root / "whole.tak";
    const auto edited = root / "crowded.tak";
    save_players(whole, 3, plain_rules, static_cast<int>(saved_tick));
    OA_CHECK(resume_file_readable(whole.string().c_str()));

    struct Case {
        const char* what{};
        void (*change)(sb::Bank&){};
    };

    constexpr Case cases[] = {
        {"units",
         [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Units"));
             OA_CHECK(sb::bank_set_int(&bank, "Number of Units", 1 << 20));
         }},
        {"slot",
         [](sb::Bank& bank) {
             change_unit(bank, [](auto& unit) { store_le16(unit.slot, 0xffff); });
         }},
        {"seat", [](sb::Bank& bank) { change_unit(bank, [](auto& unit) { unit.seat = 10; }); }},
        {"seat with no player",
         [](sb::Bank& bank) { change_unit(bank, [](auto& unit) { unit.seat = 3; }); }},
        {"squad",
         [](sb::Bank& bank) {
             change_unit(bank, [](auto& unit) { store_le32(unit.squad_index, 5000); });
         }},
        {"orders",
         [](sb::Bank& bank) {
             change_unit(bank, [](auto& unit) { store_le32(unit.order_count, 1u << 20); });
         }},
        {"local player",
         [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Players"));
             OA_CHECK(sb::bank_set_int(&bank, "Human Player", 9));
         }},
        {"local seat no match has",
         [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Players"));
             OA_CHECK(sb::bank_set_int(&bank, "Human Player", 256));
         }},
        {"logo",
         [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Player1"));
             OA_CHECK(sb::bank_set_int(&bank, "Logo", 10));
         }},
        {"team",
         [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Player1"));
             OA_CHECK(sb::bank_set_int(&bank, "Team", 5));
         }},
        {"unknown player",
         [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Player1"));
             OA_CHECK(sb::bank_set_int(&bank, "Controller", 9));
         }},
        {"player below none",
         [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Player1"));
             OA_CHECK(sb::bank_set_int(&bank, "Controller", -1));
         }},
        {"moving features", [](sb::Bank& bank) {
             constexpr uint32_t count = OA_KINGDOMS_FEATURE_ANIM_COUNT + 1;
             const std::vector<oa::kingdoms::sim::features::SavedPicture> rows(count);
             OA_CHECK(sb::bank_open_account(&bank, "Features"));
             OA_CHECK(sb::bank_set_int(&bank, "Number of Animating Features", count));
             sb::bank_open_blob_name(&bank, "Animating Features");
             sb::bank_blob_seek(&bank, 0);
             const auto bytes = static_cast<uint32_t>(rows.size() * sizeof rows[0]);
             OA_CHECK(sb::bank_blob_write(&bank, rows.data(), bytes) == bytes);
         }},
    };
    for (const auto& entry : cases) {
        if (!write_changed(whole, edited, entry.change))
            return;
        const bool readable = resume_file_readable(edited.string().c_str());
        if (readable)
            std::cerr << "too many or too large: " << entry.what << '\n';
        OA_CHECK(!readable);
    }
    MenuPlay play;
    OA_CHECK(play.open_room());
    load_in_room(play, edited);
    OA_CHECK(reported(play.run, "SAVED_GAME_CURRUPT"));
    dismiss_to_main_menu(play);
    OA_CHECK(play.begin());
}

/// Overwrites part of the first unit's script record, from this byte on.
void change_script(oa::data::save_bank::Bank& bank, int32_t from, uint32_t word) {
    namespace sb = oa::data::save_bank;
    OA_CHECK(sb::bank_open_account(&bank, "Units"));
    sb::bank_open_blob_name(&bank, "Script0");
    OA_CHECK(sb::bank_blob_size(&bank) > from);
    sb::bank_blob_seek(&bank, from);
    OA_CHECK(sb::bank_blob_write(&bank, &word, sizeof word) == sizeof word);
}

/// A save the installed game cannot load, though its lists are sound, is refused
/// with words. A corrupted one ends the room or the battle. One refused in this engine's own
/// words leaves both as they were.
void refuse_unloadable_saves(const std::filesystem::path& root) {
    namespace sb = oa::data::save_bank;
    const auto whole = root / "sound.tak";
    const auto edited = root / "unloadable.tak";
    save_players(whole, 3, plain_rules, static_cast<int>(saved_tick));

    struct Case {
        const char* what{};
        std::string_view words{};
        void (*change)(sb::Bank&){};
    };

    constexpr Case cases[] = {
        {"another script's record",
         refusal_text,
         [](sb::Bank& bank) { change_script(bank, 0, 0xffffffff); }},
        {"a thread in no known state",
         refusal_text,
         [](sb::Bank& bank) { change_script(bank, 4, 0xffffffff); }},
        {"a unit without its script record",
         refusal_text,
         [](sb::Bank& bank) {
             change_unit(bank, [](auto& unit) {
                 // Another unit's name leaves this one with a record of the wrong script.
                 std::fill(std::begin(unit.unitname), std::end(unit.unitname), '\0');
                 constexpr std::string_view archer = "ARAARCH";
                 std::copy(archer.begin(), archer.end(), unit.unitname);
             });
         }},
        {"a feature outside the map",
         refusal_text,
         [](sb::Bank& bank) {
             oa::kingdoms::sim::features::SavedFeature row{};
             OA_CHECK(sb::bank_open_account(&bank, "Features"));
             OA_CHECK(sb::bank_get_int(&bank, "Number of Normal Features", 0) > 0);
             sb::bank_open_blob_name(&bank, "Normal Features");
             OA_CHECK(sb::bank_blob_read(&bank, &row, sizeof row) == sizeof row);
             row.x = 60000;
             sb::bank_blob_seek(&bank, 0);
             OA_CHECK(sb::bank_blob_write(&bank, &row, sizeof row) == sizeof row);
         }},
        {"more players than starts",
         "This saved game has 10 players. Its map, Black Heart Jungle, has room for 8.",
         [](sb::Bank& bank) {
             for (int seat = 3; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
                 const auto account = "Player" + std::to_string(seat);
                 // A seat with no player has no account yet. Opening it makes one.
                 sb::bank_open_account(&bank, account.c_str());
                 OA_CHECK(sb::bank_set_int(&bank, "Controller", 2));
             }
         }},
        {"a map that is not installed", "Could not find maps/No Such Map.ota.", [](sb::Bank& bank) {
             OA_CHECK(sb::bank_open_account(&bank, "Summary"));
             OA_CHECK(sb::bank_set_text(&bank, "Map", "No Such Map"));
         }},
    };
    MenuPlay room;
    MenuPlay battle;
    OA_CHECK(room.open_room());
    OA_CHECK(battle.start());
    if (!battle.run.battle)
        return;
    battle.steps(2);
    const auto* live = battle.run.battle.get();
    for (const auto& entry : cases) {
        std::cerr << "refusing " << entry.what << '\n';
        if (!write_changed(whole, edited, entry.change))
            return;
        OA_CHECK(oa::kingdoms::app::resume_file_readable(edited.string().c_str()));
        load_in_room(room, edited);
        const bool corrupted = entry.words == refusal_text;
        if (corrupted)
            dismiss_to_main_menu(room);
        else
            dismiss_refusal(room, entry.words);
        OA_CHECK(room.run.in_setup && room.run.skirmish && !room.run.battle);
        const SavedLeaf leaf{saves_folder() / "chosen.tak"};
        std::error_code error;
        std::filesystem::copy_file(edited, leaf.path, error);
        OA_CHECK(!error);
        load_in_battle(battle);
        if (corrupted) {
            dismiss_to_main_menu(battle);
            OA_CHECK(battle.begin());
            battle.steps(2);
            live = battle.run.battle.get();
            if (!live)
                return;
            continue;
        }
        dismiss_refusal(battle, entry.words);
        OA_CHECK(battle.run.showing_battle && battle.run.battle.get() == live);
        if (battle.run.battle.get() != live)
            return;
        if (oa::kingdoms::app::battle_menu_open(*battle.run.battle))
            battle.key(oa::kingdoms::app::menu_keys::f1);
        battle.steps(2);
    }
    // Both go on: the room plays its own battle, and loads the save as it was.
    OA_CHECK(room.begin());
    MenuPlay sound;
    OA_CHECK(sound.open_room());
    load_in_room(sound, whole);
    OA_CHECK(sound.run.showing_battle);
}

/// A fault that shows only as the units are placed stops the load with words,
/// not the game. The room opened after it plays a battle as before.
void refuse_half_loaded_save(const std::filesystem::path& root) {
    namespace sb = oa::data::save_bank;
    const auto whole = root / "built.tak";
    const auto edited = root / "half.tak";
    save_players(whole, 3, plain_rules, crowded_tick);
    const auto move_a_building = [](sb::Bank& bank) {
        using oa::base::bytes::load_le32;
        using oa::base::bytes::store_le32;
        OA_CHECK(sb::bank_open_account(&bank, "Units"));
        const int32_t count = sb::bank_get_int(&bank, "Number of Units", 0);
        for (int32_t index = 0; index < count; ++index) {
            bool building = false;
            change_unit(
                bank,
                [&](auto& unit) {
                    building = load_le32(unit.has_motion) == 0;
                    store_le32(unit.has_motion, 1);
                },
                index
            );
            if (building)
                return;
        }
        OA_CHECK(false);
    };
    if (!write_changed(whole, edited, move_a_building))
        return;
    MenuPlay play;
    OA_CHECK(play.open_room());
    load_in_room(play, edited);
    dismiss_to_main_menu(play);
    OA_CHECK(play.begin());
    if (!play.run.battle)
        return;
    play.steps(2);
    const SavedLeaf leaf{saves_folder() / "chosen.tak"};
    std::error_code error;
    std::filesystem::copy_file(edited, leaf.path, error);
    OA_CHECK(!error);
    load_in_battle(play);
    dismiss_to_main_menu(play);
}

/// Plays Darien's first chapter and saves it from the battle's menu, which closes.
/// @param[out] leaf the file
/// @return true once the file is written
bool save_first_chapter(MenuPlay& play, SavedLeaf& leaf) {
    namespace app = oa::kingdoms::app;
    namespace menu_keys = app::menu_keys;
    auto& run = play.run;
    OA_CHECK(play.hooks.create(&run));
    play.click(320, 300);
    play.key('a');
    play.key(menu_keys::enter);
    // Escape leaves the chapter's film in the step that begins it.
    run.cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, menu_keys::enter});
    play.key(menu_keys::escape);
    // The chapter opens by itself, under its aims, and Enter starts it.
    play.steps(1);
    play.key(menu_keys::enter);
    OA_CHECK(run.story && run.showing_battle && run.battle);
    if (!run.showing_battle || !run.battle)
        return false;
    play.steps(1);
    play.key(menu_keys::f1);
    play.steps(1);
    play.click(424, 204);
    play.key('f');
    play.key(menu_keys::enter);
    play.steps(1);
    constexpr std::string_view prefix = "Saved chapter to ";
    for (const auto& line : run.pending)
        if (line.starts_with(prefix))
            leaf.path = line.substr(prefix.size());
    OA_CHECK(!leaf.path.empty());
    return !leaf.path.empty();
}

/// Presses Exit in the battle's menu, then Restart.
void press_restart(MenuPlay& play) {
    namespace app = oa::kingdoms::app;
    play.steps(2);
    if (!app::battle_menu_open(*play.run.battle))
        play.key(app::menu_keys::f1);
    OA_CHECK(app::battle_menu_open(*play.run.battle));
    play.click(256, 204);
    play.run.pending.clear();
    play.run.cinema.input.push_back({app::MenuEvent::Kind::move, 325, 200});
    play.run.cinema.input.push_back({app::MenuEvent::Kind::press, 325, 200});
    play.run.cinema.input.push_back({app::MenuEvent::Kind::release, 325, 200});
    // A chapter's film is left with Escape. A skirmish has none, and no use for the key.
    if (play.run.story)
        play.run.cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, app::menu_keys::escape});
    OA_CHECK(play.hooks.receive_input(&play.run));
}

/// A mutator that shortens a weapon, installed in this folder.
std::vector<oa::data::mutators::ResolvedMutator> short_range(const std::filesystem::path& folder) {
    namespace mutators = oa::data::mutators;
    oa::kingdoms::app::tests::install_far_shot(folder);
    std::string error;
    const auto choice = mutators::parse_choice("far-shot", &error);
    const auto resolved = choice ? mutators::resolve_choice(*choice, folder, &error) : std::nullopt;
    if (!resolved)
        std::cerr << error << '\n';
    OA_CHECK(resolved.has_value());
    if (!resolved)
        return {};
    return {*resolved};
}

/// Whether the battle on screen plays with the shortened weapon.
bool range_is_short(const MenuPlay& play) {
    return oa::kingdoms::app::match_weapon_range(*play.run.battle, "ARAKING") == 40;
}

constexpr uint16_t restart_players = 4;
// The standard units, which the mutator changes. A new room has the other rules.
constexpr SavedRules restart_rules{0, 1, 0, 0, 0, 150};
/// The seats of the saved battle: none has what a new room would give it.
constexpr std::array<uint8_t, restart_players> restart_sides{2, 3, 0, 1};
constexpr std::array<uint8_t, restart_players> restart_colours{6, 2, 9, 4};
constexpr std::array<uint8_t, restart_players> restart_teams{1, 2, 2, 1};

/// Checks the fresh battle against the four seats and rules chosen in the room.
void expect_begun_again(MenuPlay& play) {
    OA_CHECK(play.run.showing_battle && play.run.battle);
    if (!play.run.showing_battle || !play.run.battle)
        return;
    auto& state = *play.run.battle->state;
    OA_CHECK(state.game.sim_tick == 0);
    OA_CHECK(std::string_view(state.selected.mission_name) == eight_starts);
    play.steps(1);
    OA_CHECK(state.game.player_count == restart_players);
    OA_CHECK(restart_rules.held_by(state.rules));
    OA_CHECK(range_is_short(play));
    for (std::size_t seat = 0; seat < restart_players; ++seat) {
        const auto& player = state.game.players[seat];
        OA_CHECK(player.status == (seat == 0 ? 1 : 2));
        OA_CHECK(player.player_info > 0 && player.player_info <= OA_KINGDOMS_PLAYER_RECORD_COUNT);
        if (!player.player_info || player.player_info > OA_KINGDOMS_PLAYER_RECORD_COUNT)
            continue;
        auto& info = state.info[player.player_info - 1];
        OA_CHECK(info.side == restart_sides[seat]);
        OA_CHECK(info.colour == restart_colours[seat]);
        OA_CHECK(
            oa::kingdoms::sim::core::phases::info_alliance_mark(info).mark == restart_teams[seat]
        );
        for (std::size_t other = 0; other < restart_players; ++other)
            OA_CHECK((player.allied[other] != 0) == (restart_teams[seat] == restart_teams[other]));
        // Each player starts with just a monarch, without the units built before the save.
        OA_CHECK(std::ranges::count_if(state.slots, [seat](const auto& unit) {
                     return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.seat_byte == seat;
                 }) == 1);
    }
}

/// Restart in a skirmish that came from a save begins the saved battle again: its map,
/// players, rules and mutators. So it does a second time, and after the save is loaded
/// from inside the battle. The room keeps its own battle, which Play and its Restart start.
void restart_loaded_skirmish(const std::filesystem::path& root) {
    const auto save = root / "restart.tak";
    const auto folder = root / "Mutators";
    {
        MenuPlay play;
        OA_CHECK(play.open_room(restart_players, eight_starts));
        restart_rules.put(play.run.setup_battle->rules);
        for (std::size_t seat = 0; seat < restart_players; ++seat) {
            auto& player = play.run.setup_battle->info[seat];
            player.side = restart_sides[seat];
            player.colour = restart_colours[seat];
            oa::kingdoms::sim::core::phases::info_alliance_mark(player).mark = restart_teams[seat];
        }
        play.run.mutators_folder = folder;
        play.run.mutators = short_range(folder);
        OA_CHECK(play.begin());
        if (!play.run.battle)
            return;
        play.steps(crowded_tick);
        OA_CHECK(range_is_short(play));
        OA_CHECK(oa::kingdoms::app::save_match(*play.run.battle, save.string().c_str()));
    }
    MenuPlay play;
    play.run.mutators_folder = folder;
    OA_CHECK(play.open_room());
    const auto own_map = play.run.setup_battle->map;
    OA_CHECK(own_map != eight_starts);
    load_in_room(play, save);
    OA_CHECK(play.run.showing_battle && play.run.battle);
    if (!play.run.battle)
        return;
    play.steps(2);
    for (int time = 0; time < 2; ++time) {
        press_restart(play);
        expect_begun_again(play);
        if (!play.run.battle)
            return;
    }
    const SavedLeaf leaf{saves_folder() / "chosen.tak"};
    std::error_code error;
    std::filesystem::copy_file(save, leaf.path, error);
    OA_CHECK(!error);
    load_in_battle(play);
    OA_CHECK(reported(play.run, "Ready for play."));
    OA_CHECK(play.run.battle && play.run.battle->state->game.sim_tick >= crowded_tick);
    if (!play.run.battle)
        return;
    press_restart(play);
    expect_begun_again(play);
    if (!play.run.battle)
        return;

    MenuPlay room;
    room.run.mutators_folder = folder;
    // A loaded battle and one begun again have the player's options.
    room.run.options.set_dword("InterfaceOptions", "MaxTextLines", 4);
    room.run.options.set_dword("InterfaceOptions", "TextScrollTime", 5);
    room.run.options.set_dword("InterfaceOptions", "ScrollSpeed", 40);
    room.run.options.set_dword("VisualOptions", "DisplayDamageBars", 1);
    room.run.options.set_dword("InterfaceOptions", "GameSpeed", 13);
    const auto has_options = [&] {
        const auto& state = *room.run.battle->state;
        return state.options.max_text_lines == 4 && state.options.text_scroll_time == 5 &&
               state.options.scroll_speed == 40 && state.visual.damage_bars == 1 &&
               state.speed.target == 13 && state.speed.live == 13;
    };
    OA_CHECK(room.open_room());
    load_in_room(room, save);
    OA_CHECK(room.run.showing_battle);
    OA_CHECK(room.run.battle && has_options());
    room.steps(2);
    room.key(oa::kingdoms::app::menu_keys::f1);
    room.click(256, 204);
    room.click(256, 200);
    OA_CHECK(!room.run.battle);
    if (!room.run.in_setup)
        room.click(121, 298);
    OA_CHECK(room.run.in_setup && room.run.setup_battle->map == own_map);
    OA_CHECK(room.begin());
    for (int time = 0; time < 2; ++time) {
        if (!room.run.battle)
            return;
        room.steps(2);
        OA_CHECK(room.run.battle->state->game.player_count == 2);
        OA_CHECK(has_options());
        OA_CHECK(room.run.battle->state->selected.mission_name == own_map);
        if (time == 0)
            press_restart(room);
    }
}

/// The group of each living unit of the player's, by slot.
std::map<uint16_t, int32_t> player_groups(const oa::kingdoms::app::Setup& match) {
    std::map<uint16_t, int32_t> groups;
    for (const auto& unit : match.slots)
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.seat_byte == match.game.local_seat)
            groups[unit.slot_index] = static_cast<int32_t>(unit.squad_index);
    return groups;
}

/// Each of the player's units is listed under its own group and no other.
void expect_groups_listed(const oa::kingdoms::app::Setup& match) {
    std::map<int32_t, int32_t> members;
    for (const auto& [slot, group] : player_groups(match))
        if (group > 0)
            ++members[group];
    const auto& table = match.squads.at(match.game.local_seat);
    for (std::size_t group = 1; group < table.size(); ++group)
        OA_CHECK(
            oa::kingdoms::sim::orders::squad_list_count(table[group]) ==
            members[static_cast<int32_t>(group)]
        );
}

/// The player's groups come back with a saved battle: a number of one digit and
/// of two, a formation's mark, a unit in no group, one that changed group, and a
/// unit placed where a member of a group died, which starts in none.
void groups_come_back(const std::filesystem::path& root) {
    namespace app = oa::kingdoms::app;
    namespace units = oa::kingdoms::sim::core::units;
    const auto save = root / "groups.tak";
    std::map<uint16_t, int32_t> saved;
    {
        MenuPlay play;
        OA_CHECK(play.start());
        if (!play.run.battle)
            return;
        play.steps(2);
        auto& match = *play.run.battle->state;
        const auto seat = match.game.local_seat;
        const auto monarch = *std::ranges::find_if(match.slots, [&](const auto& unit) {
            return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.seat_byte == seat;
        });
        // A walking fighter: the death of a monarch would end its player.
        int32_t walker = 1;
        while (walker < match.game.unit_def_count - 1) {
            const auto& def = match.env.defs[walker];
            if ((def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) != 0 && def.bmcode != 0 &&
                def.build_list_b == 0 && def.weapon_1 != 0 && def.weapon_3 == 0 &&
                (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
                break;
            ++walker;
        }
        const auto place = [&](int32_t right, uint16_t slot = 0) -> oa::kingdoms::KingdomsUnit& {
            constexpr int32_t pixel = 1 << 16;
            auto* placed = units::sim_place_unit(
                match.env,
                seat,
                static_cast<uint32_t>(walker),
                monarch.pos_x + right * pixel,
                monarch.pos_y,
                monarch.pos_z,
                1,
                1,
                slot,
                0,
                0
            );
            OA_CHECK(placed != nullptr);
            return placed == nullptr ? match.slots[0] : *placed;
        };
        const auto group = [&](oa::kingdoms::KingdomsUnit& unit, int32_t number) {
            match.env.calls.assign_squad(match.env.calls.context, unit, number);
        };
        auto& first = place(64);
        auto& formed = place(128);
        auto& moved = place(192);
        auto& gone = place(256);
        place(-64);
        group(first, 1);
        group(formed, 12);
        app::set_squad_formation(&match, &match.game.players[seat], 12, 1);
        group(moved, 1);
        group(moved, 9);
        group(gone, 5);
        const auto slot = gone.slot_index;
        match.env.calls.send_unit_death(&match, gone, 0);
        for (int step = 0; step < 60 && (gone.flags & OA_KINGDOMS_UNIT_ALIVE) != 0; ++step)
            play.steps(1);
        OA_CHECK((gone.flags & OA_KINGDOMS_UNIT_ALIVE) == 0);
        expect_groups_listed(match);
        OA_CHECK(place(256, slot).slot_index == slot);
        saved = player_groups(match);
        OA_CHECK(saved.size() == 6);
        OA_CHECK(saved[first.slot_index] == 1);
        OA_CHECK(saved[formed.slot_index] == 12);
        OA_CHECK(saved[moved.slot_index] == 9);
        OA_CHECK(saved[slot] == 0);
        expect_groups_listed(match);
        OA_CHECK(app::save_match(*play.run.battle, save.string().c_str()));
    }
    MenuPlay play;
    OA_CHECK(play.open_room());
    load_in_room(play, save);
    OA_CHECK(play.run.showing_battle && play.run.battle);
    if (!play.run.showing_battle || !play.run.battle)
        return;
    const auto& match = *play.run.battle->state;
    OA_CHECK(player_groups(match) == saved);
    expect_groups_listed(match);
    const auto* player = &match.game.players[match.game.local_seat];
    const auto& table = match.squads.at(match.game.local_seat);
    OA_CHECK(oa::kingdoms::sim::ai::squads::sim_squad_field(player, 12, table) != 0);
    OA_CHECK(oa::kingdoms::sim::ai::squads::sim_squad_field(player, 9, table) == 0);
}

/// The recorded Creon skirmish begins again on its own map with its monarch.
void restart_recorded_creon() {
    const auto folder = recorded_saves();
    if (folder.empty()) {
        std::cerr << "skipping recorded Creon restart: kingdoms-saves is absent\n";
        return;
    }
    const auto path = folder / recorded_creon;
    auto saved = open_save(path);
    OA_CHECK(saved);
    if (!saved)
        return;
    const char* ground = summary_text(*saved, "Map");
    OA_CHECK(ground && *ground);
    if (!ground || !*ground)
        return;
    const auto map = oa::kingdoms::app::map_stem(ground);
    MenuPlay play;
    OA_CHECK(play.open_room());
    load_in_room(play, path);
    OA_CHECK(play.run.showing_battle && play.run.battle);
    if (!play.run.battle)
        return;
    OA_CHECK(play.run.battle->state->game.sim_tick > 0);
    press_restart(play);
    OA_CHECK(play.run.showing_battle && play.run.battle);
    if (!play.run.battle)
        return;
    const auto& state = *play.run.battle->state;
    OA_CHECK(state.game.sim_tick == 0);
    OA_CHECK(state.selected.mission_name == map);
    OA_CHECK(reported(play.run, "CRESAGE"));
}

/// Restart in a chapter that came from a save, once or twice loaded, begins the chapter
/// again with the mutators the save brought.
void restart_loaded_chapter(const std::filesystem::path& root) {
    namespace app = oa::kingdoms::app;
    MenuPlay play;
    auto& run = play.run;
    run.mutators_folder = root / "Mutators";
    run.mutators = short_range(run.mutators_folder);
    SavedLeaf leaf;
    if (!save_first_chapter(play, leaf))
        return;
    OA_CHECK(range_is_short(play));
    constexpr std::string_view book = "book of darien.tdf";
    const auto darien = std::ranges::find(run.story->books, book, &app::Campaign::Book::file);
    OA_CHECK(darien != run.story->books.end() && darien->table.count > 0);
    if (darien == run.story->books.end() || darien->table.count <= 0)
        return;
    const std::string mission = darien->table.missions[0].name;
    OA_CHECK(!mission.empty());
    run.mutators.clear();
    for (int time = 0; time < 2; ++time) {
        if (!app::battle_menu_open(*run.battle))
            play.key(app::menu_keys::f1);
        play.steps(1);
        play.click(340, 204);
        OA_CHECK(run.chooser != nullptr);
        run.pending.clear();
        run.cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, app::menu_keys::enter});
        play.key(app::menu_keys::escape);
        OA_CHECK(reported(run, "Restored chapter at tick "));
        OA_CHECK(run.showing_battle && run.battle && range_is_short(play));
        if (!run.battle)
            return;
        // The aims open with the chapter, and Enter closes them.
        play.steps(1);
        play.key(app::menu_keys::enter);
        press_restart(play);
        OA_CHECK(!reported(run, "Restored chapter at tick "));
        OA_CHECK(reported(run, "Ready for play."));
        OA_CHECK(run.story && run.showing_battle && run.battle);
        if (!run.battle)
            return;
        OA_CHECK(run.battle->state->game.sim_tick == 0);
        const auto& selected = run.battle->state->selected;
        OA_CHECK(selected.campaign_name == book);
        OA_CHECK(selected.mission_index == 0);
        OA_CHECK(selected.mission_name == mission);
        OA_CHECK(range_is_short(play));
        play.steps(1);
        play.key(app::menu_keys::enter);
        play.steps(1);
    }
}

/// A damaged chapter chosen while a chapter is played is refused, and ends the chapter that
/// is played. A whole one is taken from the same menu.
void refuse_damaged_chapter(const std::filesystem::path& root) {
    namespace app = oa::kingdoms::app;
    namespace menu_keys = app::menu_keys;
    MenuPlay play;
    auto& run = play.run;
    SavedLeaf leaf;
    if (!save_first_chapter(play, leaf))
        return;
    const auto whole = root / "chapter-whole.tak";
    std::error_code error;
    std::filesystem::copy_file(leaf.path, whole, error);
    OA_CHECK(!error);
    OA_CHECK(write_changed(whole, leaf.path, [](oa::data::save_bank::Bank& bank) {
        change_script(bank, 0, 0xffffffff);
    }));
    play.key(menu_keys::f1);
    play.steps(1);
    play.click(340, 204);
    OA_CHECK(run.chooser != nullptr);
    run.pending.clear();
    play.key(menu_keys::enter);
    OA_CHECK(reported(run, "SAVED_GAME_CURRUPT"));
    dismiss_to_main_menu(play);

    MenuPlay again;
    auto& next = again.run;
    SavedLeaf sound;
    if (!save_first_chapter(again, sound))
        return;
    if (!app::battle_menu_open(*next.battle))
        again.key(menu_keys::f1);
    again.steps(1);
    again.click(340, 204);
    OA_CHECK(next.chooser != nullptr);
    next.pending.clear();
    next.cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, menu_keys::enter});
    again.key(menu_keys::escape);
    OA_CHECK(reported(next, "Restored chapter at tick "));
    OA_CHECK(next.showing_battle && next.battle);
}

/// Every recorded save of the original game that this folder holds is readable.
void recorded_saves_are_readable() {
    const auto folder = recorded_saves();
    if (folder.empty()) {
        std::cerr << "skipping recorded saves: kingdoms-saves is absent\n";
        return;
    }
    std::size_t seen = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() != ".tak")
            continue;
        ++seen;
        const bool readable =
            oa::kingdoms::app::resume_file_readable(entry.path().string().c_str());
        if (!readable)
            std::cerr << "refused: " << entry.path().filename().string() << '\n';
        OA_CHECK(readable);
    }
    OA_CHECK(seen > 0);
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
    refuse_mission_save(recorded_saves());
    map_stands_behind_boxes();
    for (const auto& crowd : crowds)
        players_come_back(root, crowd);
    groups_come_back(root);
    refuse_crowded_saves(root);
    refuse_unloadable_saves(root);
    refuse_half_loaded_save(root);
    refuse_damaged_chapter(root);
    restart_recorded_creon();
    restart_loaded_skirmish(root);
    restart_loaded_chapter(root);
    recorded_saves_are_readable();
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
