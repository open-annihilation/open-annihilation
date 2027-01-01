// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The suite's scenes, the battle every scaled scene plays, and the files and
// command line of one run of a scene.
#include "oa/app/benchmark_suite.hpp"

#include "classic_files.hpp"

#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::benchmark_suite {
namespace {

/// The counts the scaled scenes climb, in units.
constexpr std::array<uint32_t, 4> kCounts{2'000, 5'000, 10'000, 20'000};
/// The most units Off plays a scaled battle at: past it a side outgrows
/// most_off_units_per_side.
constexpr uint32_t kMostOffUnits = 10'000;
/// Map pixels between neighbours in the battle's blocks: a light kbot's
/// footprint, 32 map pixels, and a gap.
constexpr int32_t kSpacing = 40;
/// The map's width in map pixels; CORE's blocks mirror ARM's across it.
constexpr int32_t kMapWidth = 10'240;
/// Of every five columns of a block, the rocket kbots take one at the back.
constexpr int32_t kColumnsPerRocketColumn = 5;
/// A check's runs play a tenth of a scene's units.
constexpr uint32_t kCheckDivisor = 10;
/// A check's warm-up and span, in ticks.
constexpr uint32_t kCheckTicks = 30;
/// The ticks a still scene measures: 25 seconds of the battle.
constexpr uint32_t kStillTicks = 750;
/// The ticks the fly-over's tour lasts: 60 seconds of the battle.
constexpr uint32_t kTourTicks = 1'800;
/// The ticks a ticks scene measures: 30 seconds of the battle.
constexpr uint32_t kSimulationTicks = 900;
/// The units of a battle scene, both sides together.
constexpr uint32_t kBattleUnits = 2'000;
/// The match ticks a battle scene measures, in which a turning camera goes
/// round once: 25 seconds.
constexpr uint32_t kBattleTicks = 750;
/// The longest a drawn span lasts however slowly the battle runs, in seconds.
constexpr uint32_t kLongestSpanSeconds = 600;
/// The longest a check's span lasts, in seconds.
constexpr uint32_t kCheckSeconds = 120;

/// A block of the map's clear ground on ARM's side, in map pixels: the
/// first and last unit centres across and down at which the aligned
/// patrol's 48-pixel grid found every light kbot's footprint clear.
struct Block {
    int32_t left{};   ///< the first unit centre across
    int32_t right{};  ///< the last
    int32_t top{};    ///< the first unit centre down
    int32_t bottom{}; ///< the last
};

/// ARM's blocks, the front's first: the centre of the front, its north and
/// south ends, the bands across the west half nearest the middle, the
/// outer bands, and the rear. CORE's are their mirror images. Together they
/// hold 11,160 units at kSpacing, more than a side of 20,000 needs.
constexpr std::array<Block, 9> kBlocks{{
    {3088, 4048, 4544, 5744},
    {3520, 4048, 1184, 2528},
    {3520, 4048, 7856, 9200},
    {1120, 4048, 2576, 3200},
    {1120, 4048, 7088, 7808},
    {1120, 4048, 512, 1136},
    {1120, 4048, 9248, 9872},
    {1120, 1504, 3248, 7040},
    {496, 1072, 512, 9872},
}};

/// One side of the battle.
struct Side {
    int player{};             ///< its player number in the stage
    std::string_view group;   ///< its group's name
    std::string_view troops;  ///< its light kbot
    std::string_view rockets; ///< its rocket kbot
    std::string_view facing;  ///< the way it faces the enemy
    bool mirrored{};          ///< whether its blocks mirror ARM's
    int32_t patrol_x{};       ///< the map pixel across it patrols to
};

/// ARM, the computer player in the west, and CORE, the local player in the east.
constexpr std::array<Side, 2> kSides{{
    {1, "arm", "ARMPW", "ARMROCK", "east", false, 8544},
    {0, "core", "CORAK", "CORSTORM", "west", true, 1696},
}};

/// The fly-over's keys, in ticks of its 60-second tour: along the front
/// from north to south, to the centre, round it, in to CORE's army, held,
/// and out.
struct TourKey {
    uint32_t tick{};       ///< the key's tick in the tour
    std::string_view rest; ///< its transition and camera, as a tour line writes them
};

constexpr std::array<TourKey, 8> kTour{{
    {0, "cut 5120 1500 0.6 0 -40"},
    {450, "move 5120 8700 0.6 0 -40"},
    {600, "move 5120 5120 0.4 90 -40"},
    {825, "move 5120 5120 0.4 210 -40"},
    {1050, "move 5120 5120 0.4 330 -40"},
    {1350, "move 6900 5120 2 330 -30"},
    {1650, "cut 6900 5120 2 330 -30"},
    {1800, "move 5120 5120 0.4 330 -40"},
}};

/// The middle of front_battle_map, across and down, in map pixels.
constexpr int32_t kFrontCentre = 4'864;
/// The ground between the two armies as they start, in map pixels.
constexpr int32_t kFrontGap = 240;
/// The units abreast along the front.
constexpr uint32_t kFrontFiles = 50;
/// Of every four ranks of an army, the rocket kbots take one at the back.
constexpr uint32_t kRanksPerRocketRank = 4;
/// How far past the middle each army is sent, in map pixels.
constexpr int32_t kFrontReach = 1'200;

/// The zoom every battle scene is seen at, which each renderer of both games
/// draws and which holds most of both armies at 1920x1080.
constexpr std::string_view kBattleZoom = "0.5";
/// The map Kingdoms' battle is played on.
constexpr std::string_view kKingdomsBattleMap = "Tarosian Plain";

/// Returns a scaled scene's name: KIND-UNITS-RULES.
std::string scaled_name(SceneKind kind, uint32_t units, Rules rules) {
    return std::string(kind_name(kind)) + "-" + std::to_string(units) + "-" +
           std::string(rules_name(rules));
}

/// Returns the units a scene's run plays.
uint32_t run_units(const Scene& scene, bool check) {
    if (!check)
        return scene.units;
    const uint32_t units = scene.units / kCheckDivisor;
    return std::max(fewest_battle_units, units - units % 2);
}

/// Returns a whole number's text with a thousands comma.
std::string grouped(uint32_t number) {
    // Appended digit by digit: GCC 12 reports a std::string insert here as
    // an overlapping copy, a false warning that stops a build with warnings
    // as errors.
    const std::string digits = std::to_string(number);
    std::string text;
    for (std::size_t index = 0; index < digits.size(); ++index) {
        if (index != 0 && (digits.size() - index) % 3 == 0)
            text += ',';
        text += digits[index];
    }
    return text;
}

/// The lines of a preferences file, keyed by their key's text as written.
using PreferenceLines = std::vector<std::pair<std::string, std::string>>;

/// Returns a preferences file's text.
std::string preferences_file(const PreferenceLines& lines) {
    std::string text = "open-annihilation-preferences 1\n";
    for (const auto& [key, value] : lines)
        text += "\"" + key + "\" \"" + value + "\"\n";
    return text;
}

/// Reads a preferences file's lines: "KEY" "VALUE", as written.
PreferenceLines preference_lines(std::string_view text) {
    PreferenceLines lines;
    std::istringstream input{std::string(text)};
    std::string line;
    while (std::getline(input, line)) {
        // A checkout with Windows line ends builds the file in with them.
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line.front() != '"')
            continue;
        const auto key_end = line.find("\" \"");
        if (key_end == std::string::npos || line.back() != '"')
            continue;
        lines.emplace_back(
            line.substr(1, key_end - 1), line.substr(key_end + 3, line.size() - key_end - 4)
        );
    }
    return lines;
}

/// Lays pinned values over a file's: each pinned key replaces the file's.
PreferenceLines pinned_over(PreferenceLines lines, const PreferenceLines& pinned) {
    for (const auto& [key, value] : pinned) {
        const auto found = std::find_if(lines.begin(), lines.end(), [&](const auto& line) {
            return line.first == key;
        });
        if (found != lines.end())
            found->second = value;
        else
            lines.emplace_back(key, value);
    }
    return lines;
}

/// Returns a view file's text without the lines of the keys given, then
/// with the lines added.
std::string view_with(std::string_view text, const std::vector<std::string>& lines) {
    std::set<std::string> replaced;
    for (const auto& added : lines)
        replaced.insert(added.substr(0, added.find(' ')));
    std::string out;
    std::istringstream input{std::string(text)};
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const auto key = line.substr(0, line.find(' '));
        if (!replaced.contains(key))
            out += line + "\n";
    }
    for (const auto& added : lines)
        out += added + "\n";
    return out;
}

/// Returns the settings every scene pins, beside the scene's own.
PreferenceLines common_pins() {
    return {
        {"open-annihilation.first-run", "done"},
        {"open-annihilation.update-check", "never"},
        {"open-annihilation.content-updates", "never"},
        // Full 3D, the renderer that draws the turned view on the card.
        {"open-annihilation.renderer", "full-3d"},
        {"open-annihilation.anti-aliasing", "4"},
        {"open-annihilation.allow-full-3d", "1"},
        {"open-annihilation.unlocked-camera", "1"},
        {"open-annihilation.vertical-sync", "0"},
        {"open-annihilation.lighter-far-units", "0"},
        {"open-annihilation.zoomed-out-units", "rendered"},
        {"open-annihilation.frame-stats", "1"},
        {"open-annihilation.window-edge", "free"},
        {"open-annihilation.modern-fonts", "1"},
        {"open-annihilation.ui.look", "modern"},
        {"open-annihilation.interface-size", "automatic"},
    };
}

/// Returns a scaled scene's skirmish: CORE, the local player, against a
/// computer ARM on the battle's map, as the stage's sides need.
PreferenceLines battle_skirmish(const Scene& scene, uint32_t units) {
    const uint32_t per_side = units / 2;
    return {
        {"open-annihilation.unit-limit", std::to_string(per_side)},
        {"open-annihilation.enhanced-mode", scene.rules == Rules::off ? "0" : "1"},
        {"Total Annihilation\\\\Skirmish|Player0Controller", "1"},
        {"Total Annihilation\\\\Skirmish|Player0Side", "1"},
        {"Total Annihilation\\\\Skirmish|Player0AllyGroup", "0"},
        {"Total Annihilation\\\\Skirmish|Player0Metal", "1000"},
        {"Total Annihilation\\\\Skirmish|Player0Energy", "1000"},
        {"Total Annihilation\\\\Skirmish|Player1Controller", "2"},
        {"Total Annihilation\\\\Skirmish|Player1Side", "0"},
        {"Total Annihilation\\\\Skirmish|Player1AllyGroup", "1"},
        {"Total Annihilation\\\\Skirmish|Player1Metal", "1000"},
        {"Total Annihilation\\\\Skirmish|Player1Energy", "1000"},
        {"Total Annihilation|NumSkirmishPlayers", "2"},
        {"Total Annihilation|SkirmishMap",
         std::string(scene.kind == SceneKind::battle ? front_battle_map : battle_map)},
        {"Total Annihilation|SkirmishLocation", "1"},
        {"Total Annihilation|SkirmishCommanderDeath", "0"},
        {"Total Annihilation|SkirmishLineOfSight", "0"},
        {"Total Annihilation|SkirmishMapping", "0"},
    };
}

/// Returns what a Kingdoms scene pins: the settings both games share, and
/// no cap on the frame rate.
PreferenceLines kingdoms_pins() {
    return pinned_over(common_pins(), {{"open-annihilation.max-frame-rate", "0"}});
}

/// Returns whether a scene plays the scaled battle.
bool scaled(const Scene& scene) {
    return scene.kind != SceneKind::classic && scene.kind != SceneKind::idle;
}

/// The profile that raises Off's unit limit for the scaled battles.
constexpr std::string_view kUnitsProfile =
    R"(# The Benchmark Suite's profile for its battles with Enhanced Mode Off:
# 3.1c's rules with the highest unit limit Off holds, so that a side can
# field the suite's counts. Everything else plays as 3.1c.
oamod: 1
id: benchmark-suite-units
name: Benchmark Suite units
version: "1.0"
author: {name: Open Annihilation}
packaging: {revision: 1, date: 2026-11-30, packager: Open Annihilation}

limits:
  units-per-player: {default: 6553, max: 6553}
)";

} // namespace

std::string_view game_name(Game game) noexcept {
    return game == Game::kingdoms ? "kingdoms" : "totala";
}

std::string_view kind_name(SceneKind kind) noexcept {
    switch (kind) {
    case SceneKind::ticks:
        return "ticks";
    case SceneKind::classic:
        return "classic";
    case SceneKind::overview:
        return "overview";
    case SceneKind::flyover:
        return "flyover";
    case SceneKind::close:
        return "close";
    case SceneKind::idle:
        return "idle";
    case SceneKind::battle:
        return "battle";
    }
    return "ticks";
}

std::string_view rules_name(Rules rules) noexcept {
    return rules == Rules::off ? "off" : "r1";
}

std::vector<Scene> full_scenes() {
    std::vector<Scene> scenes;
    const auto ladder = [&](SceneKind kind) {
        for (const uint32_t units : kCounts) {
            if (units <= kMostOffUnits)
                scenes.push_back({scaled_name(kind, units, Rules::off), kind, units, Rules::off});
            scenes.push_back(
                {scaled_name(kind, units, Rules::revision1), kind, units, Rules::revision1}
            );
        }
    };
    ladder(SceneKind::ticks);
    scenes.push_back({"classic-low-across", SceneKind::classic, 550, Rules::off, "low-across"});
    scenes.push_back({"classic-turning", SceneKind::classic, 550, Rules::off, "turning"});
    ladder(SceneKind::overview);
    ladder(SceneKind::flyover);
    scenes.push_back(
        {scaled_name(SceneKind::close, 2'000, Rules::revision1),
         SceneKind::close,
         2'000,
         Rules::revision1}
    );
    scenes.push_back({"idle", SceneKind::idle, 2, Rules::off, "idle"});
    return scenes;
}

std::vector<Scene> quick_scenes() {
    std::vector<Scene> scenes;
    for (const SceneKind kind : {SceneKind::overview, SceneKind::flyover})
        for (const uint32_t units : {2'000U, 5'000U})
            scenes.push_back(
                {scaled_name(kind, units, Rules::revision1), kind, units, Rules::revision1}
            );
    return scenes;
}

std::vector<Scene> battle_scenes(Game game) {
    std::vector<Scene> scenes;
    const auto add = [&](std::string_view camera, std::string_view renderer) {
        scenes.push_back(
            {"battle-" + std::string(camera) + "-" + std::string(renderer),
             SceneKind::battle,
             kBattleUnits,
             game == Game::totala ? Rules::revision1 : Rules::off,
             std::string(camera),
             std::string(renderer),
             game}
        );
    };
    for (const std::string_view renderer : {"software", "hardware-2d", "full-3d"})
        add("top", renderer);
    add("turning", "full-3d");
    return scenes;
}

std::vector<Scene> known_scenes(Game game) {
    std::vector<Scene> scenes;
    if (game == Game::totala)
        scenes = full_scenes();
    for (Scene& scene : battle_scenes(game))
        scenes.push_back(std::move(scene));
    return scenes;
}

bool choose_scenes(
    Game game, std::string_view request, uint32_t runs, Choice& choice, std::string& error
) {
    Choice chosen;
    chosen.game = game;
    const bool named_group = request == "quick" || request == "battle" || request == "full";
    if (request == "battle" || (game == Game::kingdoms && named_group)) {
        chosen.suite = std::string(request);
        chosen.scenes = battle_scenes(game);
        chosen.runs = runs != 0 ? runs : request == "full" ? 3 : 1;
    } else if (request == "quick") {
        chosen.suite = "quick";
        chosen.scenes = quick_scenes();
        chosen.runs = runs != 0 ? runs : 1;
    } else if (request == "full") {
        chosen.suite = "full";
        chosen.scenes = full_scenes();
        chosen.runs = runs != 0 ? runs : 3;
    } else {
        chosen.suite = "scenes";
        chosen.runs = runs != 0 ? runs : 3;
        const auto known = known_scenes(game);
        std::set<std::string, std::less<>> named;
        std::size_t at = 0;
        while (at <= request.size()) {
            const auto comma = request.find(',', at);
            const auto name = request.substr(
                at, comma == std::string_view::npos ? std::string_view::npos : comma - at
            );
            const auto found = std::find_if(known.begin(), known.end(), [&](const Scene& scene) {
                return scene.name == name;
            });
            if (found == known.end()) {
                error = "--benchmark-suite takes quick, battle, full or scenes separated by "
                        "commas, not " +
                        std::string(name) + "; the scenes are";
                for (const auto& scene : known)
                    error += " " + scene.name;
                return false;
            }
            if (!named.emplace(name).second) {
                error = "--benchmark-suite names the scene " + std::string(name) + " twice";
                return false;
            }
            chosen.scenes.push_back(*found);
            if (comma == std::string_view::npos)
                break;
            at = comma + 1;
        }
    }
    choice = std::move(chosen);
    return true;
}

std::string battle_stage(uint32_t units) {
    units = std::clamp(units, fewest_battle_units, most_battle_units);
    units -= units % 2;
    const uint32_t troops = units / 2 - 1;
    std::string text = "# The Benchmark Suite's battle at " + grouped(units) +
                       " units (battle_stage, src/app/benchmark-suite): on " +
                       std::string(battle_map) +
                       ", CORE (player 0)\n"
                       "# in the east against a computer ARM (player 1) in the west, " +
                       grouped(troops) +
                       " troops a side beside its commander, light kbots with rocket kbots\n"
                       "# behind them, in clear blocks of the map, the front's first; each army "
                       "patrols through the\n# other at Fire at Will and Maneuver.\n";
    for (const Side& side : kSides) {
        text += "group " + std::string(side.group) + "\n";
        uint32_t left = troops;
        for (const Block& block : kBlocks) {
            if (left == 0)
                break;
            const int32_t columns = (block.right - block.left) / kSpacing + 1;
            const int32_t rows = (block.bottom - block.top) / kSpacing + 1;
            const int32_t rocket_columns = std::max(1, columns / kColumnsPerRocketColumn);
            const int32_t troop_columns = columns - rocket_columns;
            const auto capacity = static_cast<uint32_t>(columns * rows);
            const uint32_t placed = std::min(left, capacity);
            const auto used_rows = static_cast<uint32_t>(
                (placed + static_cast<uint32_t>(columns) - 1) / static_cast<uint32_t>(columns)
            );
            // The troops take their share of the block's columns in the
            // rows the block uses; the rocket kbots the rest.
            const uint32_t troop_room = static_cast<uint32_t>(troop_columns) * used_rows;
            const auto share = static_cast<uint32_t>(std::lround(
                static_cast<double>(placed) * troop_columns / static_cast<double>(columns)
            ));
            const uint32_t troop_count = std::min(troop_room, share);
            const uint32_t rocket_count = placed - troop_count;
            // ARM's front is its blocks' east side, CORE's their west side.
            const int32_t left_edge = side.mirrored ? kMapWidth - block.right : block.left;
            const int32_t troop_x =
                side.mirrored ? left_edge : left_edge + rocket_columns * kSpacing;
            const int32_t rocket_x =
                side.mirrored ? left_edge + troop_columns * kSpacing : left_edge;
            const auto line = [&](std::string_view type, uint32_t count, int32_t x, int32_t width) {
                if (count == 0)
                    return;
                text += "formation " + std::to_string(side.player) + " " + std::string(type) + " " +
                        std::to_string(count) + " " + std::to_string(x) + " " +
                        std::to_string(block.top) + " " + std::to_string(width) + " " +
                        std::to_string(kSpacing) + " " + std::string(side.facing) + "\n";
            };
            line(side.troops, troop_count, troop_x, troop_columns);
            line(side.rockets, rocket_count, rocket_x, rocket_columns);
            left -= placed;
        }
    }
    text += "group\n";
    for (const Side& side : kSides)
        text += "fire-order " + std::string(side.group) + " 2\nmove-order " +
                std::string(side.group) + " 1\n";
    for (const Side& side : kSides)
        text +=
            "patrol " + std::string(side.group) + " " + std::to_string(side.patrol_x) + " 5120\n";
    return text;
}

namespace {

/// Returns what a scene pins beside its game's own choices, with its renderer.
PreferenceLines with_renderer(PreferenceLines lines, const Scene& scene) {
    return pinned_over(std::move(lines), {{"open-annihilation.renderer", scene.renderer}});
}

} // namespace

std::string front_battle_stage(uint32_t units) {
    units = std::clamp(units, fewest_battle_units, most_battle_units);
    const uint32_t troops = units / 2 - 1;
    const uint32_t ranks = std::max(2U, (troops + kFrontFiles - 1) / kFrontFiles);
    const uint32_t rocket_ranks = std::max(1U, ranks / kRanksPerRocketRank);
    const uint32_t troop_ranks = ranks - rocket_ranks;
    const uint32_t troop_count = std::min(troops, troop_ranks * kFrontFiles);
    const int32_t top = kFrontCentre - static_cast<int32_t>(kFrontFiles) * kSpacing / 2;
    std::string text =
        "# The Benchmark Suite's battle of " + grouped(units) +
        " units face to face (front_battle_stage,\n"
        "# src/app/benchmark-suite): on " +
        std::string(front_battle_map) +
        ", CORE (player 0) in the east against a\n"
        "# computer ARM (player 1) in the west, light kbots with rocket kbots behind\n"
        "# them, each army sent through the other at Fire at Will and Maneuver.\n";
    for (const Side& side : kSides) {
        text += "group " + std::string(side.group) + "\n";
        // The edges of the ranks nearest the map's west.
        const auto wide = static_cast<int32_t>(troop_ranks) * kSpacing;
        const auto wide_rockets = static_cast<int32_t>(rocket_ranks) * kSpacing;
        const int32_t troop_x = side.mirrored ? kFrontCentre + kFrontGap / 2
                                              : kFrontCentre - kFrontGap / 2 - wide + kSpacing;
        const int32_t rocket_x = side.mirrored ? troop_x + wide : troop_x - wide_rockets;
        const auto line = [&](std::string_view type, uint32_t count, int32_t x, uint32_t width) {
            if (count != 0)
                text += "formation " + std::to_string(side.player) + " " + std::string(type) + " " +
                        std::to_string(count) + " " + std::to_string(x) + " " +
                        std::to_string(top) + " " + std::to_string(width) + " " +
                        std::to_string(kSpacing) + " " + std::string(side.facing) + "\n";
        };
        line(side.troops, troop_count, troop_x, troop_ranks);
        line(side.rockets, troops - troop_count, rocket_x, rocket_ranks);
    }
    text += "group\n";
    for (const Side& side : kSides)
        text += "fire-order " + std::string(side.group) + " 2\nmove-order " +
                std::string(side.group) + " 1\n";
    for (const Side& side : kSides)
        text += "patrol " + std::string(side.group) + " " +
                std::to_string(kFrontCentre + (side.mirrored ? -kFrontReach : kFrontReach)) + " " +
                std::to_string(kFrontCentre) + "\n";
    return text;
}

std::vector<std::pair<std::string, std::string>> pinned_preferences(const Scene& scene) {
    if (scene.game == Game::kingdoms)
        return with_renderer(kingdoms_pins(), scene);
    if (scaled(scene))
        return with_renderer(
            pinned_over(common_pins(), battle_skirmish(scene, scene.units)), scene
        );
    return pinned_over(
        preference_lines(classic_preferences()),
        pinned_over(common_pins(), {{"open-annihilation.enhanced-mode", "0"}})
    );
}

RunFiles run_files(const Scene& scene, bool check) {
    RunFiles files;
    files.check = check;
    files.stage = "battle.stage";
    files.preferences = "preferences.conf";
    const uint32_t units = run_units(scene, check);
    PreferenceLines preferences;
    if (scene.game == Game::kingdoms) {
        // Kingdoms' bench lays its armies out itself, from the view file.
        files.stage.clear();
        preferences = kingdoms_pins();
    } else if (scaled(scene)) {
        files.files.emplace_back(
            files.stage,
            scene.kind == SceneKind::battle ? front_battle_stage(units) : battle_stage(units)
        );
        preferences = pinned_over(common_pins(), battle_skirmish(scene, units));
        if (scene.rules == Rules::off) {
            files.profile = "units.oamod.yaml";
            files.files.emplace_back(files.profile, std::string(kUnitsProfile));
        }
    } else {
        files.files.emplace_back(
            files.stage,
            std::string(
                scene.kind == SceneKind::idle ? classic_idle_stage() : classic_battle_stage()
            )
        );
        preferences = pinned_over(
            preference_lines(classic_preferences()),
            pinned_over(common_pins(), {{"open-annihilation.enhanced-mode", "0"}})
        );
    }
    files.files.emplace_back(
        files.preferences, preferences_file(with_renderer(preferences, scene))
    );
    if (scene.kind == SceneKind::ticks)
        return files;
    files.view = scene.name + ".bench";
    const uint32_t warmup = check ? kCheckTicks : warmup_ticks;
    std::vector<std::string> lines{
        "label " + scene.name,
        "warmup_ticks " + std::to_string(warmup),
    };
    if (scene.game == Game::kingdoms) {
        lines.push_back("map " + std::string(kKingdomsBattleMap));
        lines.push_back("units_per_side " + std::to_string(units / 2));
    } else {
        lines.push_back("stage " + files.stage);
    }
    // A scaled scene's span is its ticks however long they take, within
    // kLongestSpanSeconds; a classic view keeps the frame bench's own span,
    // the turning view's 25 seconds among them. A check's are short.
    if (check || scaled(scene))
        lines.push_back(
            "measure_seconds " + std::to_string(check ? kCheckSeconds : kLongestSpanSeconds)
        );
    if (scene.rules == Rules::revision1)
        lines.push_back("enhanced_revision 1");
    std::string view;
    switch (scene.kind) {
    case SceneKind::classic:
    case SceneKind::idle: {
        const std::string_view base = scene.kind == SceneKind::idle ? classic_idle_view()
                                      : scene.view == "turning"     ? classic_turning_view()
                                                                    : classic_low_across_view();
        if (check)
            lines.push_back("measure_ticks " + std::to_string(kCheckTicks));
        view = view_with(base, lines);
        break;
    }
    case SceneKind::overview:
    case SceneKind::close: {
        const bool overview = scene.kind == SceneKind::overview;
        lines.push_back("measure_ticks " + std::to_string(check ? kCheckTicks : kStillTicks));
        lines.push_back("shot_ticks " + std::to_string(check ? kCheckTicks / 2 : 360));
        lines.push_back("centre_x 5120");
        lines.push_back("centre_z 5120");
        lines.push_back(overview ? "zoom 0" : "zoom 2");
        lines.push_back("yaw 20");
        lines.push_back(overview ? "pitch -53" : "pitch -45");
        view = view_with("", lines);
        break;
    }
    case SceneKind::flyover: {
        // A check's tour is the same tour in a 30th of its ticks.
        const uint32_t length = check ? 2 * kCheckTicks : kTourTicks;
        lines.push_back("measure_ticks " + std::to_string(length));
        lines.push_back("shot_ticks " + std::to_string(length / 2));
        for (const TourKey& key : kTour)
            lines.push_back(
                "tour " + std::to_string(key.tick * length / kTourTicks) + " " +
                std::string(key.rest)
            );
        view = view_with("", lines);
        break;
    }
    case SceneKind::battle: {
        const uint32_t length = check ? kCheckTicks : kBattleTicks;
        lines.push_back("measure_ticks " + std::to_string(length));
        lines.push_back("shot_ticks " + std::to_string(length / 2));
        // Kingdoms' bench looks at the armies it places.
        if (scene.game == Game::totala) {
            lines.push_back("centre_x " + std::to_string(kFrontCentre));
            lines.push_back("centre_z " + std::to_string(kFrontCentre));
        }
        lines.push_back("zoom " + std::string(kBattleZoom));
        lines.push_back("yaw 0");
        if (scene.view == "turning") {
            // Once round, keyed to the ticks: every run shows the same turn.
            lines.push_back("pitch -40");
            lines.push_back("turn_ticks " + std::to_string(length));
        } else {
            lines.push_back("pitch 0");
        }
        view = view_with("", lines);
        break;
    }
    case SceneKind::ticks:
        break;
    }
    files.files.emplace_back(files.view, view);
    return files;
}

std::vector<std::string>
run_arguments(const Scene& scene, const RunFiles& files, const RunPlace& place) {
    const auto in_folder = [&](const std::string& name) {
        return oa::platform::path_to_utf8(place.folder / name);
    };
    std::vector<std::string> arguments{place.program, "--game", std::string(game_name(scene.game))};
    if (!place.game_dir.empty())
        arguments.insert(
            arguments.end(), {"--game-dir", oa::platform::path_to_utf8(place.game_dir)}
        );
    if (!place.mod_dir.empty())
        arguments.insert(arguments.end(), {"--mod-dir", oa::platform::path_to_utf8(place.mod_dir)});
    if (!files.profile.empty())
        arguments.insert(arguments.end(), {"--mod", in_folder(files.profile)});
    arguments.insert(
        arguments.end(),
        {"--skip-intro",
         "--mute",
         "--preferences-file",
         in_folder(files.preferences),
         "--data-dir",
         in_folder("data"),
         "--log-dir",
         in_folder("logs"),
         "--user-folder",
         in_folder("user"),
         "--seed",
         std::to_string(scene_seed)}
    );
    if (scene.game == Game::totala)
        arguments.emplace_back(
            scene.rules == Rules::off ? "--no-enhanced-mode" : "--enhanced-mode"
        );
    if (scene.kind == SceneKind::ticks) {
        // A check's warm-up and span are a few ticks.
        const bool check = files.check;
        arguments.insert(
            arguments.end(),
            {"--headless-check",
             "--battle-benchmark",
             oa::platform::path_to_utf8(place.report),
             "--benchmark-scenario",
             "stage",
             "--stage",
             in_folder(files.stage),
             "--benchmark-warmup",
             std::to_string(check ? kCheckTicks : warmup_ticks),
             "--match-ticks",
             std::to_string(check ? kCheckTicks : kSimulationTicks)}
        );
        if (scene.rules == Rules::revision1)
            arguments.insert(arguments.end(), {"--enhanced-revision", "1"});
        return arguments;
    }
    arguments.insert(
        arguments.end(),
        {"--bench",
         in_folder(files.view),
         "--renderer=" + scene.renderer,
         "--resolution",
         place.resolution,
         "--max-fps",
         "0"}
    );
    if (place.offscreen)
        arguments.emplace_back("--bench-offscreen");
    if (!place.shot.empty())
        arguments.insert(arguments.end(), {"--bench-shot", oa::platform::path_to_utf8(place.shot)});
    return arguments;
}

} // namespace oa::app::benchmark_suite
