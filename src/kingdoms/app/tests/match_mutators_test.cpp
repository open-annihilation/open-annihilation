// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms match start runs the chosen mutators and the loaders read the
// mounted files. The save records that loadout, and a resume plays it again.
#include "match_keys.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"

#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/saves/save_mod.hpp"
#include "oa/data/saves/save_mutators.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/persist/match_sections.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices shell{};

namespace fs = std::filesystem;
namespace mutators = oa::data::mutators;

constexpr std::size_t k_ticks = 40;
constexpr uint32_t k_seed = 7;

void write_text(const fs::path& path, std::string_view text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    OA_CHECK(out.good());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::string map_stem(std::string_view open_map) {
    const auto slash = open_map.find_last_of("/\\");
    std::string_view leaf = slash == std::string_view::npos ? open_map : open_map.substr(slash + 1);
    if (leaf.size() >= 4) {
        const auto ext = leaf.substr(leaf.size() - 4);
        if (ext == ".tnt" || ext == ".TNT")
            leaf.remove_suffix(4);
    }
    return std::string{leaf};
}

struct Run {
    std::string problem{};
    bool completed{};
    std::string report{};
};

Run play(
    oa::AssetStore& store,
    const std::string& name,
    oa::kingdoms::app::LiveBattle* battle,
    const oa::kingdoms::KingdomsMatchSettings& rules,
    const std::vector<mutators::ResolvedMutator>& mutators,
    const fs::path& folder,
    bool no_mutators = false,
    std::size_t ticks = k_ticks,
    const oa::data::mod_profile::ModProfile* profile = nullptr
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
        k_seed,
        {},
        nullptr,
        false,
        nullptr,
        battle,
        nullptr,
        nullptr,
        nullptr,
        &rules,
        {},
        nullptr,
        profile,
        mutators,
        folder,
        no_mutators
    );
    return run;
}

void expect_run(const Run& run, const char* label) {
    if (!run.problem.empty() || !run.completed)
        std::cerr << label << ": " << run.problem << '\n' << run.report << '\n';
    OA_CHECK(run.problem.empty());
    OA_CHECK(run.completed);
}

std::string folded_unit(const oa::AssetStore& store) {
    static constexpr const char* paths[] = {
        "units/ARAKING.fbi", "units/araking.fbi", "units/ARAKING.FBI", "units\\ARAKING.fbi"
    };
    for (const char* path : paths) {
        const oa::AssetData data = store.read(path);
        if (data.bytes.empty())
            continue;
        std::string text(reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size());
        for (char& character : text) {
            if (character >= 'A' && character <= 'Z')
                character = static_cast<char>(character - 'A' + 'a');
        }
        return text;
    }
    return {};
}

void expect_tables(const oa::kingdoms::app::LiveBattle& battle) {
    const std::optional<int32_t> range = oa::kingdoms::app::match_weapon_range(battle, "ARAKING");
    const std::optional<std::string> name = oa::kingdoms::app::match_weapon_name(battle, "ARAKING");
    const std::optional<double> priority =
        oa::kingdoms::app::match_menu_priority(battle, "ARAKING", "ARAWALL");
    if (!range || *range != 40 || !name || *name != "Lightning" || !priority || *priority != 4.0) {
        std::cerr << "range " << (range ? std::to_string(*range) : "none") << " name "
                  << (name ? *name : "none") << " priority "
                  << (priority ? std::to_string(*priority) : "none") << '\n';
    }
    OA_CHECK(range.has_value());
    OA_CHECK(range && *range == 40);
    OA_CHECK(name.has_value());
    OA_CHECK(name && *name == "Lightning");
    OA_CHECK(priority.has_value());
    OA_CHECK(priority && *priority == 4.0);
    OA_CHECK(!oa::kingdoms::app::match_menu_priority(battle, "ARAKING", "ARAGREN").has_value());
    OA_CHECK(!oa::kingdoms::app::match_menu_priority(battle, "ARAKING", nullptr).has_value());
    OA_CHECK(!oa::kingdoms::app::match_weapon_range(battle, "ARACASTL").has_value());
    const std::optional<int32_t> closing = oa::kingdoms::app::match_closing_weapon_range(battle);
    if (!closing)
        std::cerr << "no unit holds the last weapon slot\n";
    OA_CHECK(closing.has_value());
}

struct Scratch {
    fs::path root;

    explicit Scratch(std::string_view name) : root(oa::test::make_scratch_directory(name)) {}

    ~Scratch() { fs::remove_all(root); }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
};

void expect_match_loads_mutators() {
    const Scratch scratch("kg-k11-10-match");
    const fs::path& root = scratch.root;
    const fs::path folder = root / "Mutators";
    const char script[] = "function mutate(ctx)\n"
                          "  return {\n"
                          "    units = function(units, ctx)\n"
                          "      ctx.kingdoms:weapon(\"ARAKING\", 1).range = 40\n"
                          "      ctx.kingdoms:menu(\"ARAKING\", \"ARAWALL\", 4)\n"
                          "    end\n"
                          "  }\n"
                          "end\n";
    const std::string manifest = "oamut: 1\n"
                                 "id: keep-range\n"
                                 "name: \"Keep Range\"\n"
                                 "version: \"1.0\"\n"
                                 "author:\n"
                                 "  name: \"Keep\"\n"
                                 "tags: [\"gameplay\"]\n"
                                 "works-with: [\"*\"]\n"
                                 "layers: [\"units\", \"menus\"]\n";
    write_text(folder / "keep-range" / "oamut.yaml", manifest);
    write_text(folder / "keep-range" / "mutator.lua", script);

    std::string error;
    const std::optional<mutators::MutatorChoice> choice =
        mutators::parse_choice("keep-range", &error);
    if (!choice)
        std::cerr << error << '\n';
    OA_CHECK(choice.has_value());
    if (!choice)
        return;
    const std::optional<mutators::ResolvedMutator> resolved =
        mutators::resolve_choice(*choice, folder, &error);
    if (!resolved)
        std::cerr << error << '\n';
    OA_CHECK(resolved.has_value());
    if (!resolved)
        return;
    const std::vector<mutators::ResolvedMutator> chosen{*resolved};
    const std::string expected = mutators::canonical_loadout(mutators::loadout_of(chosen));

    oa::AssetStore store(oa::test::require_kingdoms_game_directory("kingdoms mutator match"));
    store.discover(oa::kingdoms_discovery_plan());
    auto rules = oa::kingdoms::app::skirmish_settings();
    rules.random_start_locations = 0;
    const std::string stock = folded_unit(store);
    OA_CHECK(!stock.empty());
    OA_CHECK(stock.find("range=40") == std::string::npos);
    auto battle = oa::kingdoms::app::begin_battle();
    const Run started = play(store, "Alkhest Quadrille", battle.get(), rules, chosen, folder);
    expect_run(started, "start");
    if (started.report.find("first ARANGATE") == std::string::npos)
        std::cerr << started.report << '\n';
    OA_CHECK(started.report.find("ARAKING weapon 1 range 40") != std::string::npos);
    OA_CHECK(started.report.find("first ARANGATE") != std::string::npos);
    OA_CHECK(started.report.find("ARAKING/ARAWALL priority 4") != std::string::npos);
    const std::string mounted = folded_unit(store);
    if (mounted.find("range=40") == std::string::npos)
        std::cerr << "mounted unit file has no range=40, bytes " << mounted.size() << '\n';
    OA_CHECK(mounted.find("range=40") != std::string::npos);
    expect_tables(*battle);

    const fs::path save = root / "match.sav";
    OA_CHECK(oa::kingdoms::app::save_match(*battle, save.string().c_str()));
    battle.reset();
    const auto bank = oa::kingdoms::data::persist::save_open_kingdoms_saved_game(
        save.string().c_str(), oa::data::save_bank::stdio_file_source()
    );
    OA_CHECK(bank != nullptr);
    if (!bank)
        return;
    const std::optional<std::string> recorded = oa::data::saves::save_read_mutators(bank.get());
    if (!recorded || *recorded != expected)
        std::cerr << "recorded '" << (recorded ? *recorded : std::string{}) << "'\n";
    OA_CHECK(recorded.has_value());
    OA_CHECK(recorded && *recorded == expected);

    auto resumed = oa::kingdoms::app::begin_battle();
    const std::optional<std::string> opened =
        oa::kingdoms::app::prepare_skirmish_resume(*resumed, save.string().c_str());
    OA_CHECK(opened.has_value());
    OA_CHECK(opened && !opened->empty());
    if (!opened || opened->empty())
        return;
    const std::vector<mutators::ResolvedMutator> none;
    expect_run(play(store, map_stem(*opened), resumed.get(), rules, none, folder), "resume");
    expect_tables(*resumed);

    auto quiet = oa::kingdoms::app::begin_battle();
    const std::optional<std::string> again =
        oa::kingdoms::app::prepare_skirmish_resume(*quiet, save.string().c_str());
    OA_CHECK(again.has_value());
    if (!again || again->empty())
        return;
    const Run refused = play(store, map_stem(*again), quiet.get(), rules, none, folder, true, 0);
    expect_run(refused, "no mutators");
    const std::optional<int32_t> stock_range =
        oa::kingdoms::app::match_weapon_range(*quiet, "ARAKING");
    if (!stock_range || *stock_range != 250)
        std::cerr << "stock range " << (stock_range ? std::to_string(*stock_range) : "none") << '\n'
                  << refused.report << '\n';
    OA_CHECK(stock_range && *stock_range == 250);
    OA_CHECK(refused.report.find("Mutators:") == std::string::npos);
}

void expect_script_error_names_the_package() {
    const Scratch scratch("kg-k11-10-boom");
    const fs::path folder = scratch.root / "Mutators";
    const char script[] = "function mutate(ctx)\n"
                          "  error(\"boom\")\n"
                          "end\n";
    const std::string manifest = "oamut: 1\n"
                                 "id: boom-unit\n"
                                 "name: \"Boom\"\n"
                                 "version: \"1.0\"\n"
                                 "author:\n"
                                 "  name: \"Boom\"\n"
                                 "tags: [\"gameplay\"]\n"
                                 "works-with: [\"*\"]\n"
                                 "layers: [\"units\"]\n";
    write_text(folder / "boom-unit" / "oamut.yaml", manifest);
    write_text(folder / "boom-unit" / "mutator.lua", script);
    std::string error;
    const std::optional<mutators::MutatorChoice> choice =
        mutators::parse_choice("boom-unit", &error);
    OA_CHECK(choice.has_value());
    if (!choice)
        return;
    const std::optional<mutators::ResolvedMutator> resolved =
        mutators::resolve_choice(*choice, folder, &error);
    if (!resolved)
        std::cerr << error << '\n';
    OA_CHECK(resolved.has_value());
    if (!resolved)
        return;

    oa::AssetStore store(oa::test::require_kingdoms_game_directory("kingdoms mutator match"));
    store.discover(oa::kingdoms_discovery_plan());
    auto rules = oa::kingdoms::app::skirmish_settings();
    rules.random_start_locations = 0;
    auto battle = oa::kingdoms::app::begin_battle();
    const Run run = play(store, "Alkhest Quadrille", battle.get(), rules, {*resolved}, folder);
    if (run.problem.find("boom-unit") == std::string::npos)
        std::cerr << "problem: " << run.problem << '\n';
    OA_CHECK(!run.problem.empty());
    OA_CHECK(run.problem.find("boom-unit") != std::string::npos);
}

void write_keep_range(const fs::path& folder) {
    const char script[] = "function mutate(ctx)\n"
                          "  return {\n"
                          "    units = function(units, ctx)\n"
                          "      ctx.kingdoms:weapon(\"ARAKING\", 1).range = 40\n"
                          "      ctx.kingdoms:menu(\"ARAKING\", \"ARAWALL\", 4)\n"
                          "    end\n"
                          "  }\n"
                          "end\n";
    const std::string manifest = "oamut: 1\n"
                                 "id: keep-range\n"
                                 "name: \"Keep Range\"\n"
                                 "version: \"1.0\"\n"
                                 "author:\n"
                                 "  name: \"Keep\"\n"
                                 "tags: [\"gameplay\"]\n"
                                 "works-with: [\"*\"]\n"
                                 "layers: [\"units\", \"menus\"]\n";
    write_text(folder / "keep-range" / "oamut.yaml", manifest);
    write_text(folder / "keep-range" / "mutator.lua", script);
}

struct Captured {
    int status{};
    std::string out{};
    std::string err{};
};

Captured capture_start(const oa::app::GameStartFacts& facts) {
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous_out = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    Captured captured;
    captured.status = oa::kingdoms::app::start_from_command_line(facts, shell);
    std::cout.rdbuf(previous_out);
    std::cerr.rdbuf(previous_err);
    captured.out = output.str();
    captured.err = errors.str();
    return captured;
}

void expect_unstarted_battle_reads_nothing() {
    const auto battle = oa::kingdoms::app::begin_battle();
    OA_CHECK(!oa::kingdoms::app::match_weapon_range(*battle, "ARAKING").has_value());
    OA_CHECK(!oa::kingdoms::app::match_menu_priority(*battle, "ARAKING", "ARAWALL").has_value());
}

void expect_resolve_reports_the_choice() {
    const Scratch scratch("kg-k11-10-resolve");
    oa::kingdoms::app::Launch launch;
    launch.mutators = {"missing-mutator"};
    const auto missing = oa::kingdoms::app::resolve_command_mutators(launch, scratch.root);
    const std::string missing_line =
        "open-annihilation: --mutator: missing-mutator: \"missing-mutator\" is not an installed "
        "mutator";
    if (missing.error != missing_line)
        std::cerr << "missing '" << missing.error << "'\n";
    OA_CHECK(missing.error == missing_line);
    OA_CHECK(missing.chosen.empty());
    OA_CHECK(missing.refused.empty());

    launch.mutators = {"keep-range:factor"};
    const auto parsed = oa::kingdoms::app::resolve_command_mutators(launch, scratch.root);
    const std::string parsed_line =
        "open-annihilation: --mutator: keep-range:factor: \"keep-range:factor\" is not an id or a "
        "path";
    if (parsed.error != parsed_line)
        std::cerr << "parsed '" << parsed.error << "'\n";
    OA_CHECK(parsed.error == parsed_line);
    OA_CHECK(parsed.chosen.empty());

    write_keep_range(scratch.root / "Mutators");
    launch.mutators = {"keep-range"};
    launch.mutator_versions = {"9.9"};
    const auto wrong = oa::kingdoms::app::resolve_command_mutators(launch, scratch.root);
    const std::string wrong_line =
        "open-annihilation: --mutator: keep-range: \"keep-range\" 9.9 is not installed; 1.0 is";
    if (wrong.error != wrong_line)
        std::cerr << "version '" << wrong.error << "'\n";
    OA_CHECK(wrong.error == wrong_line);
    OA_CHECK(wrong.chosen.empty());

    launch.mutator_versions = {"1.0"};
    const auto matched = oa::kingdoms::app::resolve_command_mutators(launch, scratch.root);
    OA_CHECK(matched.error.empty());
    OA_CHECK(matched.refused.empty());
    OA_CHECK(matched.chosen.size() == 1);

    launch.no_mutators = true;
    launch.mutator_versions.clear();
    const auto refused = oa::kingdoms::app::resolve_command_mutators(launch, scratch.root);
    OA_CHECK(refused.chosen.empty());
    OA_CHECK(refused.error.empty());
    OA_CHECK(refused.refused == "open-annihilation: mutators: --no-mutators refused keep-range");

    launch.mutators.clear();
    const auto none = oa::kingdoms::app::resolve_command_mutators(launch, scratch.root);
    OA_CHECK(none.chosen.empty());
    OA_CHECK(none.refused.empty());
    OA_CHECK(none.error.empty());
}

void expect_missing_mutator_stops() {
    const Scratch scratch("kg-k11-10-missing");
    oa::app::GameStartFacts facts;
    facts.folder = "/no/such/kingdoms";
    facts.headless = true;
    facts.user_folder = scratch.root;
    facts.mutators = {"missing-mutator"};
    const std::vector<std::string> words{
        "--game", "--mutator", "--user-folder", "--headless-check"
    };
    facts.command_words = words;
    const Captured captured = capture_start(facts);
    const std::string line =
        "open-annihilation: --mutator: missing-mutator: \"missing-mutator\" is not an installed "
        "mutator\n";
    if (captured.status != 2 || captured.err != line)
        std::cerr << "status " << captured.status << '\n' << captured.err << captured.out;
    OA_CHECK(captured.status == 2);
    OA_CHECK(captured.err == line);
}

void expect_version_stops() {
    const Scratch scratch("kg-k11-10-version");
    write_keep_range(scratch.root / "Mutators");
    oa::app::GameStartFacts facts;
    facts.folder = "/no/such/kingdoms";
    facts.headless = true;
    facts.user_folder = scratch.root;
    facts.mutators = {"keep-range"};
    facts.mutator_versions = {"9.9"};
    const std::vector<std::string> words{
        "--game", "--mutator", "--user-folder", "--headless-check"
    };
    facts.command_words = words;
    const Captured captured = capture_start(facts);
    const std::string line =
        "open-annihilation: --mutator: keep-range: \"keep-range\" 9.9 is not installed; 1.0 is\n";
    if (captured.status != 2 || captured.err != line)
        std::cerr << "status " << captured.status << '\n' << captured.err;
    OA_CHECK(captured.status == 2);
    OA_CHECK(captured.err == line);
}

void expect_refused_list_stops() {
    const Scratch scratch("kg-k11-10-twice");
    write_keep_range(scratch.root / "Mutators");
    oa::app::GameStartFacts facts;
    facts.folder = "/no/such/kingdoms";
    facts.headless = true;
    facts.user_folder = scratch.root;
    facts.mutators = {"keep-range", "keep-range"};
    const std::vector<std::string> words{
        "--game", "--mutator", "--mutator", "--user-folder", "--headless-check"
    };
    facts.command_words = words;
    const Captured captured = capture_start(facts);
    const std::string line = "open-annihilation: --mutator: keep-range is listed twice\n";
    if (captured.status != 2 || captured.err != line)
        std::cerr << "status " << captured.status << '\n' << captured.err;
    OA_CHECK(captured.status == 2);
    OA_CHECK(captured.err == line);
}

void expect_no_mutators_continues() {
    const Scratch scratch("kg-k11-10-refused");
    write_keep_range(scratch.root / "Mutators");
    oa::app::GameStartFacts facts;
    facts.folder = "/no/such/kingdoms";
    facts.headless = true;
    facts.no_mutators = true;
    facts.user_folder = scratch.root;
    facts.mutators = {"keep-range"};
    const std::vector<std::string> words{
        "--game", "--no-mutators", "--mutator", "--user-folder", "--headless-check"
    };
    facts.command_words = words;
    const Captured captured = capture_start(facts);
    const bool refused =
        captured.err.find("open-annihilation: mutators: --no-mutators refused keep-range") !=
        std::string::npos;
    const bool missing = captured.err.find("does not exist") != std::string::npos;
    if (captured.status != 1 || !refused || !missing)
        std::cerr << "status " << captured.status << '\n' << captured.err;
    OA_CHECK(captured.status == 1);
    OA_CHECK(refused);
    OA_CHECK(missing);
}

void expect_command_line_plays_the_mutator() {
    const Scratch scratch("kg-k11-10-command");
    write_keep_range(scratch.root / "Mutators");
    oa::app::GameStartFacts facts;
    facts.folder = oa::test::require_kingdoms_game_directory("kingdoms mutator command");
    facts.headless = true;
    facts.terrain_map = "Alkhest Quadrille";
    facts.match_ticks = 0;
    facts.mutators = {"keep-range"};
    facts.user_folder = scratch.root;
    const std::vector<std::string> words{
        "--game",
        "--skip-intro",
        "--mute",
        "--headless-check",
        "--terrain",
        "--match-ticks",
        "--mutator",
        "--user-folder"
    };
    facts.command_words = words;
    const Captured captured = capture_start(facts);
    if (captured.status != 0)
        std::cerr << captured.out << captured.err;
    OA_CHECK(captured.status == 0);
    if (captured.out.find("first ARANGATE") == std::string::npos)
        std::cerr << captured.out << '\n';
    OA_CHECK(captured.out.find("ARAKING weapon 1 range 40") != std::string::npos);
    OA_CHECK(captured.out.find("first ARANGATE") != std::string::npos);
    OA_CHECK(captured.out.find("ARAKING/ARAWALL priority 4") != std::string::npos);
    const std::string marker = "loadout ";
    const auto at = captured.out.find(marker);
    OA_CHECK(at != std::string::npos);
    if (at == std::string::npos)
        return;
    const auto end = captured.out.find(", save ", at);
    OA_CHECK(end != std::string::npos);
    if (end == std::string::npos)
        return;
    const std::string loadout = captured.out.substr(at + marker.size(), end - (at + marker.size()));
    OA_CHECK(loadout.find("keep-range") != std::string::npos);
    const fs::path save = scratch.root / "SavedGames" / "mutators.tak";
    OA_CHECK(fs::is_regular_file(save));
    const auto bank = oa::kingdoms::data::persist::save_open_kingdoms_saved_game(
        save.string().c_str(), oa::data::save_bank::stdio_file_source()
    );
    OA_CHECK(bank != nullptr);
    if (!bank)
        return;
    const std::optional<std::string> recorded = oa::data::saves::save_read_mutators(bank.get());
    if (!recorded || *recorded != loadout)
        std::cerr << "recorded '" << (recorded ? *recorded : std::string{}) << "'\nline " << loadout
                  << '\n';
    OA_CHECK(recorded && *recorded == loadout);
}

} // namespace

/// A match played with a mod profile records the mod in its save. The save
/// resumes with the same profile and is refused, naming the mod, without it.
void expect_save_keeps_the_mod() {
    const Scratch scratch("kg-room-agree-mod");
    const fs::path& root = scratch.root;
    const fs::path folder = root / "Mutators";
    oa::data::mod_profile::ModProfile profile;
    profile.id = "kept-mod";
    profile.name = "Kept Mod";
    profile.version = "1.0";
    for (std::size_t at = 0; at < profile.sim_hash.size(); ++at)
        profile.sim_hash[at] = static_cast<uint8_t>(at);
    const oa::data::saves::SavedMod expected{
        "kept-mod",
        "Kept Mod",
        "1.0",
        "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    };

    oa::AssetStore store(oa::test::require_kingdoms_game_directory("kingdoms mod save"));
    store.discover(oa::kingdoms_discovery_plan());
    auto rules = oa::kingdoms::app::skirmish_settings();
    rules.random_start_locations = 0;
    const std::vector<mutators::ResolvedMutator> none;
    auto battle = oa::kingdoms::app::begin_battle();
    expect_run(
        play(
            store, "Alkhest Quadrille", battle.get(), rules, none, folder, false, k_ticks, &profile
        ),
        "mod start"
    );
    const fs::path save = root / "mod.sav";
    OA_CHECK(oa::kingdoms::app::save_match(*battle, save.string().c_str()));
    battle.reset();
    const auto bank = oa::kingdoms::data::persist::save_open_kingdoms_saved_game(
        save.string().c_str(), oa::data::save_bank::stdio_file_source()
    );
    OA_CHECK(bank != nullptr);
    if (!bank)
        return;
    const std::optional<oa::data::saves::SavedMod> recorded =
        oa::data::saves::save_read_mod(bank.get());
    OA_CHECK(recorded.has_value());
    OA_CHECK(recorded && *recorded == expected);
    OA_CHECK(!oa::data::saves::save_read_mutators(bank.get()).has_value());

    auto same = oa::kingdoms::app::begin_battle();
    const std::optional<std::string> opened =
        oa::kingdoms::app::prepare_skirmish_resume(*same, save.string().c_str());
    OA_CHECK(opened && !opened->empty());
    if (!opened || opened->empty())
        return;
    expect_run(
        play(store, map_stem(*opened), same.get(), rules, none, folder, false, k_ticks, &profile),
        "mod resume"
    );

    auto without = oa::kingdoms::app::begin_battle();
    const std::optional<std::string> again =
        oa::kingdoms::app::prepare_skirmish_resume(*without, save.string().c_str());
    OA_CHECK(again && !again->empty());
    if (!again || again->empty())
        return;
    const Run refused = play(store, map_stem(*again), without.get(), rules, none, folder);
    if (refused.problem.empty())
        std::cerr << refused.report << '\n';
    OA_CHECK(
        refused.problem == "This save was played with the mod Kept Mod, which is not installed for "
                           "this game. Start with that mod to load it."
    );
    OA_CHECK(!refused.completed);
}

int main() {
    expect_unstarted_battle_reads_nothing();
    expect_resolve_reports_the_choice();
    expect_missing_mutator_stops();
    expect_version_stops();
    expect_refused_list_stops();
    expect_no_mutators_continues();
    if (oa::test::failed_checks() != 0)
        return oa::test::check_exit_status();
    expect_match_loads_mutators();
    expect_script_error_names_the_package();
    expect_command_line_plays_the_mutator();
    expect_save_keeps_the_mod();
    return oa::test::check_exit_status();
}
