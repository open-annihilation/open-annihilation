// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The suite's scenes and their choice, the battle at every count, each run's
// files and command line, a run's numbers read back from the bench's lines
// and a battle report, the medians, and result schema 1 written and read.
#include "oa/app/benchmark_suite.hpp"

#include "bench.hpp"
#include "stage_formation.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace suite = oa::app::benchmark_suite;

/// Returns a file's path in a folder, as the command line names it.
std::string in(const std::filesystem::path& folder, std::string_view name) {
    return oa::platform::path_to_utf8(folder / name);
}

/// Returns whether a list holds a value.
bool holds(const std::vector<std::string>& list, std::string_view value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

/// Returns the argument after one, or empty.
std::string after(const std::vector<std::string>& list, std::string_view value) {
    const auto found = std::find(list.begin(), list.end(), value);
    return found == list.end() || found + 1 == list.end() ? std::string{} : *(found + 1);
}

/// Returns a run's metric, or -1.
double metric(const std::vector<suite::Metric>& metrics, std::string_view name) {
    for (const auto& entry : metrics)
        if (entry.name == name)
            return entry.value;
    return -1;
}

/// Returns a file of a run's files, or empty.
std::string file(const suite::RunFiles& files, std::string_view name) {
    for (const auto& [file_name, text] : files.files)
        if (file_name == name)
            return text;
    return {};
}

/// The Full suite climbs the counts in Off and Revision 1, 20,000 in
/// Revision 1 only; Quick is the overview and fly-over at 2,000 and 5,000.
void scenes_climb_the_counts() {
    const auto full = suite::full_scenes();
    OA_CHECK(full.size() == 25);
    std::set<std::string> names;
    for (const auto& scene : full) {
        OA_CHECK(names.insert(scene.name).second);
        if (scene.units == 20'000)
            OA_CHECK(scene.rules == suite::Rules::revision1);
    }
    for (const auto* name :
         {"ticks-2000-off",
          "ticks-20000-r1",
          "classic-low-across",
          "classic-turning",
          "overview-10000-off",
          "overview-20000-r1",
          "flyover-5000-r1",
          "close-2000-r1",
          "idle"})
        OA_CHECK(names.contains(name));
    OA_CHECK(!names.contains("overview-20000-off"));
    const auto quick = suite::quick_scenes();
    OA_CHECK(quick.size() == 4);
    for (const auto& scene : quick) {
        OA_CHECK(
            scene.rules == suite::Rules::revision1 && (scene.units == 2'000 || scene.units == 5'000)
        );
        OA_CHECK(
            scene.kind == suite::SceneKind::overview || scene.kind == suite::SceneKind::flyover
        );
    }
}

/// quick plays once, full and a list three times unless told otherwise; an
/// unknown or repeated scene is refused.
void choices_of_scenes() {
    suite::Choice choice;
    std::string error;
    OA_CHECK(suite::choose_scenes(suite::Game::totala, "quick", 0, choice, error));
    OA_CHECK(choice.suite == "quick" && choice.runs == 1 && choice.scenes.size() == 4);
    OA_CHECK(suite::choose_scenes(suite::Game::totala, "full", 0, choice, error));
    OA_CHECK(choice.suite == "full" && choice.runs == 3 && choice.scenes.size() == 25);
    OA_CHECK(suite::choose_scenes(suite::Game::totala, "idle,overview-2000-r1", 5, choice, error));
    OA_CHECK(choice.suite == "scenes" && choice.runs == 5 && choice.scenes.size() == 2);
    OA_CHECK(choice.scenes[0].name == "idle" && choice.scenes[1].name == "overview-2000-r1");
    OA_CHECK(!suite::choose_scenes(suite::Game::totala, "overview-2000-r2", 0, choice, error));
    OA_CHECK(error.find("not overview-2000-r2") != std::string::npos);
    OA_CHECK(error.find(" flyover-20000-r1") != std::string::npos);
    OA_CHECK(!suite::choose_scenes(suite::Game::totala, "idle,idle", 0, choice, error));
    OA_CHECK(error == "--benchmark-suite names the scene idle twice");
    OA_CHECK(!suite::choose_scenes(suite::Game::totala, "", 0, choice, error));
}

/// The battle at every count: each side half the units, its commander
/// among them, in formation lines that keep every unit on the map and on a
/// map pixel of its own; 20,000 units in about 40 lines.
void battle_scales() {
    for (const uint32_t units : {4U, 200U, 550U, 2'000U, 5'000U, 10'000U, 20'000U}) {
        const std::string stage = suite::battle_stage(units);
        std::istringstream lines(stage);
        std::string line;
        std::map<int32_t, uint32_t> placed;
        std::set<std::pair<int64_t, int64_t>> points;
        std::size_t line_count = 0;
        std::size_t patrols = 0;
        while (std::getline(lines, line)) {
            ++line_count;
            std::istringstream words(line);
            std::string action;
            words >> action;
            if (action == "patrol")
                ++patrols;
            if (action != "formation")
                continue;
            oa::app::StageFormation formation;
            std::string error;
            OA_CHECK(oa::app::read_stage_formation(words, formation, error));
            OA_CHECK(formation.spacing == 40);
            OA_CHECK(
                formation.facing == (formation.player == 0 ? "west" : "east") &&
                (formation.type == (formation.player == 0 ? "CORAK" : "ARMPW") ||
                 formation.type == (formation.player == 0 ? "CORSTORM" : "ARMROCK"))
            );
            placed[formation.player] += formation.count;
            for (uint32_t index = 0; index < formation.count; ++index) {
                const auto point = oa::app::formation_point(formation, index);
                OA_CHECK(point[0] >= 0 && point[0] < 10'240 && point[1] >= 0 && point[1] < 10'240);
                // CORE stands east of the middle and ARM west of it.
                OA_CHECK(formation.player == 0 ? point[0] > 5'120 : point[0] < 5'120);
                OA_CHECK(points.insert({point[0], point[1]}).second);
            }
        }
        OA_CHECK(placed[0] == units / 2 - 1 && placed[1] == units / 2 - 1);
        OA_CHECK(patrols == 2);
        if (units == 20'000)
            OA_CHECK(line_count <= 50);
    }
}

/// Each scene's run files: a view the bench reads, the stage, pinned
/// preferences and Off's profile; a check's are short and a tenth the size.
void run_files_play_each_scene() {
    for (const bool check : {false, true})
        for (const auto& scene : suite::full_scenes()) {
            const auto files = suite::run_files(scene, check);
            OA_CHECK(files.check == check);
            const std::string preferences = file(files, files.preferences);
            OA_CHECK(preferences.starts_with("open-annihilation-preferences 1\n"));
            OA_CHECK(
                preferences.find("\"open-annihilation.vertical-sync\" \"0\"") != std::string::npos
            );
            OA_CHECK(
                preferences.find("\"open-annihilation.renderer\" \"full-3d\"") != std::string::npos
            );
            const bool scaled =
                scene.kind != suite::SceneKind::classic && scene.kind != suite::SceneKind::idle;
            if (scaled) {
                OA_CHECK(
                    preferences.find(
                        "\"Total Annihilation|SkirmishMap\" \"Core Prime Industrial Area\""
                    ) != std::string::npos
                );
                const uint32_t units = check ? std::max(4U, scene.units / 10) : scene.units;
                OA_CHECK(
                    preferences.find(
                        "\"open-annihilation.unit-limit\" \"" + std::to_string(units / 2) + "\""
                    ) != std::string::npos
                );
                OA_CHECK(file(files, files.stage) == suite::battle_stage(units));
                OA_CHECK(files.profile.empty() == (scene.rules == suite::Rules::revision1));
            } else {
                OA_CHECK(
                    preferences.find("\"Total Annihilation|SkirmishMap\" \"Lava Highground\"") !=
                    std::string::npos
                );
                OA_CHECK(
                    file(files, files.stage).find("place ") != std::string::npos ||
                    scene.kind == suite::SceneKind::idle
                );
            }
            // The preferences hold each key once.
            std::set<std::string> keys;
            std::istringstream lines(preferences);
            std::string line;
            while (std::getline(lines, line))
                if (line.starts_with("\""))
                    OA_CHECK(keys.insert(line.substr(0, line.find("\" \""))).second);
            if (scene.kind == suite::SceneKind::ticks) {
                OA_CHECK(files.view.empty());
                continue;
            }
            oa::app::bench::View view;
            std::string error;
            OA_CHECK(oa::app::bench::parse_view(file(files, files.view), view, error));
            OA_CHECK(error.empty());
            OA_CHECK(view.label == scene.name && view.stage == files.stage);
            OA_CHECK(view.warmup_ticks == (check ? 30U : 600U));
            OA_CHECK(view.enhanced_revision == (scene.rules == suite::Rules::revision1 ? 1U : 0U));
            if (scene.kind == suite::SceneKind::flyover) {
                OA_CHECK(view.tour.size() == 8);
                OA_CHECK(view.measure_ticks == (check ? 60U : 1'800U));
                OA_CHECK(!view.tour.empty() && view.tour.back().at == view.measure_ticks);
            } else if (scene.kind == suite::SceneKind::overview) {
                OA_CHECK(view.zoom == 0 && view.tour.empty() && view.pitch == -53);
                OA_CHECK(view.measure_ticks == (check ? 30U : 750U));
            } else if (scene.kind == suite::SceneKind::close) {
                OA_CHECK(view.zoom == 2);
            } else if (scene.view == "turning") {
                // The frame bench's own span: 25 seconds of the turning view.
                OA_CHECK(view.turn_rate == 6 && view.measure_seconds == (check ? 120 : 25));
            }
        }
}

/// A drawn run's command line plays the bench in the window at 1080p with
/// no frame cap; a ticks run plays the battle report headless.
void run_command_lines() {
    suite::RunPlace place;
    place.program = "/games/open-annihilation";
    place.folder = "/runs/overview";
    place.game_dir = std::filesystem::path("/games") / "ta";
    place.report = place.folder / "report.json";
    suite::Choice choice;
    std::string error;
    OA_CHECK(
        suite::choose_scenes(
            suite::Game::totala,
            "overview-2000-r1,overview-5000-off,ticks-10000-r1",
            0,
            choice,
            error
        )
    );
    const auto drawn =
        suite::run_arguments(choice.scenes[0], suite::run_files(choice.scenes[0], false), place);
    OA_CHECK(drawn.front() == "/games/open-annihilation");
    OA_CHECK(after(drawn, "--game-dir") == in("/games", "ta"));
    OA_CHECK(after(drawn, "--bench") == in(place.folder, "overview-2000-r1.bench"));
    OA_CHECK(after(drawn, "--seed") == "7" && after(drawn, "--max-fps") == "0");
    OA_CHECK(after(drawn, "--resolution") == "1920x1080");
    OA_CHECK(after(drawn, "--preferences-file") == in(place.folder, "preferences.conf"));
    OA_CHECK(holds(drawn, "--enhanced-mode") && holds(drawn, "--renderer=full-3d"));
    // No screenshot unless the suite keeps them; then the run's own file.
    OA_CHECK(!holds(drawn, "--bench-shot"));
    auto shooting = place;
    shooting.shot = place.folder / "shot.png";
    OA_CHECK(
        after(
            suite::run_arguments(
                choice.scenes[0], suite::run_files(choice.scenes[0], false), shooting
            ),
            "--bench-shot"
        ) == in(place.folder, "shot.png")
    );
    // A smaller window, which every machine of a comparison holds.
    auto smaller = place;
    smaller.resolution = "1280x720";
    OA_CHECK(
        after(
            suite::run_arguments(
                choice.scenes[0], suite::run_files(choice.scenes[0], false), smaller
            ),
            "--resolution"
        ) == "1280x720"
    );
    OA_CHECK(holds(drawn, "--skip-intro") && holds(drawn, "--mute") && !holds(drawn, "--mod"));
    const auto off =
        suite::run_arguments(choice.scenes[1], suite::run_files(choice.scenes[1], false), place);
    OA_CHECK(holds(off, "--no-enhanced-mode"));
    OA_CHECK(after(off, "--mod") == in(place.folder, "units.oamod.yaml"));
    const auto ticks =
        suite::run_arguments(choice.scenes[2], suite::run_files(choice.scenes[2], false), place);
    OA_CHECK(holds(ticks, "--headless-check") && !holds(ticks, "--bench"));
    OA_CHECK(after(ticks, "--battle-benchmark") == in(place.folder, "report.json"));
    OA_CHECK(after(ticks, "--benchmark-scenario") == "stage");
    OA_CHECK(after(ticks, "--stage") == in(place.folder, "battle.stage"));
    OA_CHECK(after(ticks, "--benchmark-warmup") == "600" && after(ticks, "--match-ticks") == "900");
    OA_CHECK(after(ticks, "--enhanced-revision") == "1");
    const auto short_ticks =
        suite::run_arguments(choice.scenes[2], suite::run_files(choice.scenes[2], true), place);
    OA_CHECK(after(short_ticks, "--benchmark-warmup") == "30");
}

/// A finished fly-over's lines as the bench prints them.
constexpr std::string_view kBenchLines =
    "stage: formation 775 CORAK of player 0 from 6192,4544 to 7152,5744: units 2 to 776\n"
    "bench: INITIAL enhanced_mode 1 revision 1 features capacity requested_revision 1 "
    "requested_features -\n"
    "bench: WARMUP label=flyover-2000-r1 to tick 600\n"
    "bench: DEVICE output 1920x1080 pixels 3840x2160 refresh 60.000 density 2.000 vsync 0 "
    "max_fps 0 vram_mb 147456 turned_vram_mb 147456 unified 1 driver=metal turned_driver=metal "
    "adapter=Apple M2 Ultra turned_adapter=Apple M2 Ultra\n"
    "bench: MEASURING label=flyover-2000-r1 tick=600 seconds=600\n"
    "bench: SEC 0 frames 92 frame 10.9 sim 1.0 draw 8.0 units 1000+1000 vertices 830000 tick 630\n"
    "bench: SEC 1 frames 41 frame 24.4 sim 1.0 draw 20.0 units 1000+1000 vertices 830000 tick 660\n"
    "bench: SEC 2 frames 118 frame 8.5 sim 1.0 draw 6.0 units 1000+1000 vertices 830000 tick 690\n"
    "bench: RESULT label=flyover-2000-r1 seconds 61.20 frames 5508 fps 90.00 low1_fps 45.50 "
    "ticks 1800 (29.4/s) game speed 10 of 10\n"
    "bench: PATH label=flyover-2000-r1 frames 5508 turned 5508 fallback 0\n"
    "bench: SEGMENT 0 ticks 0 to 450 frames 1400 fps 92.00 low1_fps 50.00 p50 10.80 p99 18.00\n"
    "bench: SEGMENT 1 ticks 450 to 600 frames 460 fps 88.00 low1_fps 44.00 p50 11.20 p99 21.00\n"
    "bench: MEASURE frame          min     5.00 avg    11.11 p50    10.90 p95    15.00 p99    "
    "20.00 low1    21.98 max    40.00\n"
    "bench: MEASURE sim(per frame) min     0.00 avg     2.00 p50     1.00 p95     6.00 p99     "
    "8.00 low1     9.00 max    12.00\n"
    "bench: MEASURE tick(per tick)    avg     6.10\n"
    "bench: STAGE frame(render_match_surface)       9.50\n"
    "bench: STAGE   live_total                      8.25\n"
    "bench: STAGE     submit+wait                   1.00\n"
    "bench: STAGE   ds_after(megamap,hud_text)      0.50\n"
    "bench: COUNTS units 2000 (player0 1000, others 1000) drawn 1980 vertices 830000 terrain 1 "
    "card_models 1900\n"
    "bench: DONE label=flyover-2000-r1\n";

/// A run's numbers come from RESULT, MEASURE, STAGE, COUNTS, SEGMENT and
/// DEVICE; a failed, away or fallen-back run is not measured.
void bench_lines_read_back() {
    suite::Run run;
    suite::read_bench_output(kBenchLines, run);
    OA_CHECK(run.measured && run.reason.empty());
    OA_CHECK(metric(run.metrics, "fps") == 90 && metric(run.metrics, "low1_fps") == 45.5);
    // The slowest and fastest whole seconds, from the SEC lines.
    OA_CHECK(metric(run.metrics, "fps_min") == 41 && metric(run.metrics, "fps_max") == 118);
    OA_CHECK(metric(run.metrics, "frames") == 5508 && metric(run.metrics, "ticks") == 1800);
    OA_CHECK(
        metric(run.metrics, "frame_p99_ms") == 20 && metric(run.metrics, "frame_p50_ms") == 10.9
    );
    OA_CHECK(metric(run.metrics, "frame_low1_ms") == 21.98);
    OA_CHECK(metric(run.metrics, "sim_mean_ms") == 2 && metric(run.metrics, "tick_ms") == 6.1);
    OA_CHECK(metric(run.metrics, "stage.frame_render_match_surface") == 9.5);
    OA_CHECK(metric(run.metrics, "stage.live_total") == 8.25);
    OA_CHECK(metric(run.metrics, "stage.submit_wait") == 1);
    OA_CHECK(metric(run.metrics, "stage.ds_after_megamap_hud_text") == 0.5);
    OA_CHECK(metric(run.metrics, "units") == 2000 && metric(run.metrics, "vertices") == 830000);
    OA_CHECK(metric(run.metrics, "turned_frames") == 5508);
    OA_CHECK(run.segments.size() == 2);
    if (run.segments.size() == 2) {
        OA_CHECK(run.segments[1].from_tick == 450 && run.segments[1].to_tick == 600);
        OA_CHECK(metric(run.segments[1].metrics, "fps") == 88);
        OA_CHECK(metric(run.segments[0].metrics, "frame_p99_ms") == 18);
    }
    const std::map<std::string, std::string> device(run.device.begin(), run.device.end());
    OA_CHECK(device.at("output") == "1920x1080" && device.at("refresh") == "60.000");
    OA_CHECK(device.at("adapter") == "Apple M2 Ultra" && device.at("driver") == "metal");
    OA_CHECK(device.at("turned_adapter") == "Apple M2 Ultra");
    OA_CHECK(device.at("vram_mb") == "147456" && device.at("turned_vram_mb") == "147456");
    OA_CHECK(device.at("unified") == "1");

    std::string lines(kBenchLines);
    suite::Run away;
    suite::read_bench_output(
        lines + "bench: AWAY label=flyover-2000-r1 frames 12 of 5508: the window was away\n", away
    );
    OA_CHECK(!away.measured && away.reason.find("away for 12 frames") != std::string::npos);
    suite::Run fallen;
    std::string fell = lines;
    fell.replace(fell.find("fallback 0"), 10, "fallback 9");
    suite::read_bench_output(fell, fallen);
    OA_CHECK(
        !fallen.measured && fallen.reason.find("did not draw 9 of the 5508") != std::string::npos
    );
    suite::Run failed;
    suite::read_bench_output("bench: FAILED the skirmish did not start\n", failed);
    OA_CHECK(!failed.measured && failed.reason == "the bench stopped: the skirmish did not start");
    suite::Run cut;
    suite::read_bench_output(lines.substr(0, lines.find("bench: DONE")), cut);
    OA_CHECK(!cut.measured && cut.reason == "the game ended before the bench finished");
}

/// A ticks run's numbers come from the battle report's tick and phase times.
void battle_reports_read_back() {
    suite::Run run;
    suite::read_battle_report(
        R"({"schema_version": 1, "completed": true, "error": "", "initial_units": 2000,
            "final_units": 1990, "successful_ticks": 900,
            "simulation_phase_ns": {"units": {"count": 900, "min": 1, "p50": 2000000,
              "p95": 3000000, "p99": 4000000, "max": 5000000, "mean": 2500000, "total": 1,
              "over_budget": 0, "total_saturated": false}},
            "tick_ns": {"count": 900, "min": 1000000, "p50": 4000000, "p95": 6000000,
              "p99": 9000000, "max": 40000000, "mean": 5000000, "total": 1, "over_budget": 2,
              "total_saturated": false}})",
        run
    );
    OA_CHECK(run.measured);
    OA_CHECK(metric(run.metrics, "tick_p50_ms") == 4 && metric(run.metrics, "tick_p99_ms") == 9);
    OA_CHECK(metric(run.metrics, "over_budget_ticks") == 2 && metric(run.metrics, "ticks") == 900);
    OA_CHECK(metric(run.metrics, "ticks_per_second") == 200);
    OA_CHECK(metric(run.metrics, "phase.units_ms") == 2.5);
    suite::Run failed;
    suite::read_battle_report(R"({"completed": false, "error": "no map"})", failed);
    OA_CHECK(!failed.measured && failed.reason == "the battle report did not complete: no map");
    suite::Run empty;
    suite::read_battle_report("", empty);
    OA_CHECK(!empty.measured && empty.reason == "the battle report is not JSON");
}

/// The Battle suite's armies stand face to face about the map's middle, every
/// unit in its own place, CORE east of it and ARM west.
void armies_stand_face_to_face() {
    constexpr int32_t middle = 4'864;
    for (const uint32_t units : {200U, 2'000U}) {
        std::array<uint32_t, 2> placed{};
        std::array<int32_t, 2> nearest{middle, middle};
        std::set<std::pair<int32_t, int32_t>> points;
        std::istringstream lines(suite::front_battle_stage(units));
        std::string line;
        while (std::getline(lines, line)) {
            std::istringstream words(line);
            std::string action;
            words >> action;
            if (action != "formation")
                continue;
            oa::app::StageFormation formation;
            std::string error;
            OA_CHECK(oa::app::read_stage_formation(words, formation, error));
            placed[formation.player] += formation.count;
            for (uint32_t index = 0; index < formation.count; ++index) {
                const auto point = oa::app::formation_point(formation, index);
                const auto across = static_cast<int32_t>(point[0]);
                const auto down = static_cast<int32_t>(point[1]);
                const int32_t east = formation.player == 0 ? across - middle : middle - across;
                OA_CHECK(east > 0);
                nearest[formation.player] = std::min(nearest[formation.player], east);
                OA_CHECK(points.insert({across, down}).second);
            }
        }
        OA_CHECK(placed[0] == units / 2 - 1 && placed[1] == units / 2 - 1);
        OA_CHECK(nearest[0] == 120 && nearest[1] == 120);
    }
}

/// The Battle suite is the same four scenes in both games, each played by its
/// own renderer with the armies of its game; Kingdoms has no others.
void battles_play_in_both_games() {
    for (const auto game : {suite::Game::totala, suite::Game::kingdoms}) {
        const bool kingdoms = game == suite::Game::kingdoms;
        suite::Choice choice;
        std::string error;
        OA_CHECK(suite::choose_scenes(game, "battle", 0, choice, error));
        OA_CHECK(choice.suite == "battle" && choice.runs == 1 && choice.game == game);
        std::string names;
        for (const auto& scene : choice.scenes)
            names += scene.name + " ";
        OA_CHECK(
            names == "battle-top-software battle-top-hardware-2d battle-top-full-3d "
                     "battle-turning-full-3d "
        );
        OA_CHECK(suite::choose_scenes(game, "overview-2000-r1", 0, choice, error) == !kingdoms);

        const auto scenes = suite::battle_scenes(game);
        const auto files = suite::run_files(scenes.front(), false);
        const auto view = file(files, files.view);
        OA_CHECK(view.find("measure_ticks 750\n") != std::string::npos);
        OA_CHECK(view.find("turn_ticks") == std::string::npos);
        OA_CHECK((view.find("units_per_side 1000\n") != std::string::npos) == kingdoms);
        OA_CHECK((file(files, "battle.stage") == suite::front_battle_stage(2'000)) == !kingdoms);
        OA_CHECK(
            file(files, files.preferences).find("\"open-annihilation.renderer\" \"software\"") !=
            std::string::npos
        );
        const auto turning = suite::run_files(scenes.back(), false);
        OA_CHECK(file(turning, turning.view).find("turn_ticks 750\n") != std::string::npos);

        suite::RunPlace place;
        place.program = "open-annihilation";
        place.folder = "run";
        auto words = suite::run_arguments(scenes.front(), files, place);
        OA_CHECK(after(words, "--game") == (kingdoms ? "kingdoms" : "totala"));
        OA_CHECK(after(words, "--user-folder") == in(place.folder, "user"));
        OA_CHECK(holds(words, "--renderer=software") && !holds(words, "--bench-offscreen"));
        place.offscreen = true;
        words = suite::run_arguments(scenes.front(), files, place);
        OA_CHECK(holds(words, "--bench-offscreen"));

        suite::Result result;
        result.game = game;
        result.offscreen = true;
        suite::SceneResult played;
        played.scene = scenes.front();
        played.reason = "not played";
        result.scenes = {played};
        suite::Result read;
        OA_CHECK(suite::read_result(suite::result_json(result), read, error));
        OA_CHECK(read.game == game && read.offscreen && read.scenes.size() == 1);
        OA_CHECK(read.scenes.size() == 1 && read.scenes[0].scene.name == "battle-top-software");
    }
    suite::Run run;
    suite::read_bench_output(
        std::string(kBenchLines) +
            "bench: COMBAT tick 1350 shots 120+98 damage 4000+3100 deaths 9+14\n"
            "bench: COPIED upload_mb 8.294 readback_mb 0.000 a frame\n",
        run
    );
    OA_CHECK(metric(run.metrics, "battle_shots") == 218);
    OA_CHECK(metric(run.metrics, "battle_damage") == 7'100);
    OA_CHECK(metric(run.metrics, "battle_deaths") == 23);
    OA_CHECK(metric(run.metrics, "upload_mb") == 8.294);
    OA_CHECK(metric(run.metrics, "readback_mb") == 0);
}

/// A result from before the suite played two games has neither its game nor
/// whether it was offscreen: it is Total Annihilation's, in a window.
void older_results_still_read() {
    suite::Result result;
    std::string text = suite::result_json(result);
    for (const std::string_view member : {"\"game\":\"totala\",", "\"offscreen\":false,"}) {
        const auto at = text.find(member);
        OA_CHECK(at != std::string::npos);
        if (at != std::string::npos)
            text.erase(at, member.size());
    }
    suite::Result read;
    std::string error;
    OA_CHECK(suite::read_result(text, read, error) && error.empty());
    OA_CHECK(read.game == suite::Game::totala && !read.offscreen);
}

/// The median is the middle measured run's, or the mean of the middle two;
/// runs that did not measure are left out, and none measured says why.
void medians_of_measured_runs() {
    suite::SceneResult scene;
    scene.scene = suite::quick_scenes().front();
    for (const double fps : {90.0, 70.0, 100.0}) {
        suite::Run run;
        run.measured = true;
        run.metrics = {{"fps", fps}};
        run.segments = {{0, 450, {{"fps", fps / 2}}}};
        scene.runs.push_back(run);
    }
    suite::Run lost;
    lost.reason = "the window was away";
    lost.metrics = {{"fps", 1}};
    scene.runs.push_back(lost);
    suite::summarise(scene);
    OA_CHECK(scene.measured && scene.summary.size() == 2);
    if (scene.summary.size() == 2) {
        OA_CHECK(scene.summary[0].name == "fps" && scene.summary[0].median == 90);
        OA_CHECK(scene.summary[0].least == 70 && scene.summary[0].most == 100);
        OA_CHECK(scene.summary[1].name == "segment.0-450.fps" && scene.summary[1].median == 45);
    }
    scene.runs.erase(scene.runs.begin());
    suite::summarise(scene);
    OA_CHECK(scene.summary.size() == 2 && scene.summary[0].median == 85);
    suite::SceneResult none;
    none.scene = scene.scene;
    none.runs = {lost};
    suite::summarise(none);
    OA_CHECK(!none.measured && none.reason == "the window was away" && none.summary.empty());
}

/// A result written and read again is the same; another schema, another
/// kind or a missing member is refused.
void results_round_trip() {
    suite::Result result;
    result.suite = "quick";
    result.runs = 1;
    result.started = "2026-11-30T08:00:00Z";
    result.finished = "2026-11-30T08:05:00Z";
    result.engine_version = "0.9.3";
    result.engine_build = "99302e5ff";
    result.version_line = "Open Annihilation 0.9.3 (99302e5ff)";
    result.machine = {
        "macos", "macOS 26.5", "arm64", "Mac14,14", "Apple M2 Ultra", 24, 24, 16, 8, 137'438'953'472
    };
    result.graphics = {{"adapter", "Apple M2 Ultra"}, {"output", "1920x1080"}};
    result.settings = {{"seed", "7"}};
    suite::SceneResult scene;
    scene.scene = suite::quick_scenes()[1];
    suite::Run run;
    run.measured = true;
    run.seconds = 82.5;
    run.quiet.checked = true;
    run.quiet.quiet = true;
    run.quiet.load = 1.25;
    run.quiet.load_limit = 6;
    run.quiet.busy = {{"WindowServer", 21.5}};
    run.quiet.power = "ac";
    run.quiet.thermal = "nominal";
    run.quiet.low_power = false;
    run.metrics = {{"fps", 95.123456}, {"frames", 5508}, {"frame_p99_ms", 20.5}};
    run.segments = {{0, 450, {{"fps", 92}}}};
    run.device = {{"driver", "metal"}};
    scene.runs = {run};
    suite::summarise(scene);
    result.scenes = {scene};
    const std::string text = suite::result_json(result);
    OA_CHECK(text.starts_with("{\"schema\":1,\"kind\":\"open-annihilation-benchmark-suite\""));
    suite::Result read;
    std::string error;
    OA_CHECK(suite::read_result(text, read, error));
    OA_CHECK(error.empty());
    OA_CHECK(read.suite == "quick" && read.runs == 1 && read.finished == result.finished);
    OA_CHECK(read.engine_build == "99302e5ff" && read.version_line == result.version_line);
    OA_CHECK(read.machine.cpu == "Apple M2 Ultra" && read.machine.performance_cores == 16);
    OA_CHECK(read.machine.memory_bytes == 137'438'953'472);
    OA_CHECK(read.graphics == result.graphics && read.settings == result.settings);
    OA_CHECK(read.scenes.size() == 1);
    if (read.scenes.size() == 1) {
        const auto& got = read.scenes[0];
        OA_CHECK(got.scene.name == "overview-5000-r1" && got.measured);
        OA_CHECK(got.summary.size() == scene.summary.size());
        OA_CHECK(got.runs.size() == 1);
        if (got.runs.size() == 1) {
            const auto& again = got.runs[0];
            OA_CHECK(again.seconds == 82.5 && again.quiet.load == 1.25);
            OA_CHECK(again.quiet.busy.size() == 1 && again.quiet.busy[0].first == "WindowServer");
            OA_CHECK(again.quiet.low_power == false && again.quiet.power == "ac");
            OA_CHECK(!again.quiet.battery_percent);
            OA_CHECK(metric(again.metrics, "fps") == 95.123456);
            OA_CHECK(metric(again.metrics, "frames") == 5508);
            OA_CHECK(again.segments.size() == 1 && again.device == run.device);
        }
    }
    OA_CHECK(suite::result_json(read) == text);
    std::string other = text;
    other.replace(0, 11, "{\"schema\":2");
    OA_CHECK(!suite::read_result(other, read, error) && error == "the result is not of schema 1");
    std::string missing = text;
    missing.replace(missing.find("\"suite\""), 7, "\"suits\"");
    OA_CHECK(!suite::read_result(missing, read, error));
    OA_CHECK(error == "the result's suite is missing or not text");
    OA_CHECK(!suite::read_result("[]", read, error) && error == "the result is not a JSON object");
}

} // namespace

int main() {
    scenes_climb_the_counts();
    choices_of_scenes();
    battle_scales();
    run_files_play_each_scene();
    run_command_lines();
    bench_lines_read_back();
    battle_reports_read_back();
    medians_of_measured_runs();
    results_round_trip();
    armies_stand_face_to_face();
    battles_play_in_both_games();
    older_results_still_read();
    return oa::test::check_exit_status();
}
