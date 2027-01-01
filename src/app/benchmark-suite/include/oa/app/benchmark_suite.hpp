// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Benchmark Suite (--benchmark-suite): a fixed ladder of scenes, each a
// staged battle played and measured the same way on every machine and
// build, and one result file (schema 1) that any two machines or builds
// compare by. README.md beside this header says how it runs.
#pragma once

#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::benchmark_suite {

/// The result file's schema; a reader refuses any other.
inline constexpr int64_t result_schema = 1;
/// The random seed every scene plays.
inline constexpr uint32_t scene_seed = 7;
/// The match ticks every scene plays before it measures.
inline constexpr uint32_t warmup_ticks = 600;
/// The window every drawn scene plays in unless --benchmark-resolution names
/// another, in the size --resolution takes.
inline constexpr std::string_view scene_resolution = "1920x1080";
/// The map every scaled battle is played on, 10,240 map pixels square.
inline constexpr std::string_view battle_map = "Core Prime Industrial Area";
/// The map the Battle suite's battle is played on, 9,728 map pixels square
/// with open ground in the middle, where the armies meet along their whole front.
inline constexpr std::string_view front_battle_map = "Painted Desert";
/// The most units a scaled battle holds, the two commanders among them.
inline constexpr uint32_t most_battle_units = 20'000;
/// The fewest units a scaled battle holds, the two commanders among them.
inline constexpr uint32_t fewest_battle_units = 4;
/// The most units a side holds with Enhanced Mode Off (the limits' highest).
inline constexpr uint32_t most_off_units_per_side = 6'553;
/// Seconds of rest between two runs, so that one run's heat and caches do
/// not carry into the next.
inline constexpr uint32_t rest_seconds = 10;
/// The longest the pre-flight waits for a quiet machine before it plays the
/// run anyway and marks it as played on a busy machine.
inline constexpr uint32_t quiet_wait_seconds = 300;
/// The same for the battle scenes alone, which are played often while the
/// engine changes, mostly on a machine that is also building it.
inline constexpr uint32_t battle_quiet_wait_seconds = 30;
/// A busy process: one using more than this share of one core, in percent.
inline constexpr double busy_process_percent = 20;

/// The game a scene plays.
enum class Game : uint8_t {
    totala,  ///< Total Annihilation
    kingdoms ///< Total Annihilation: Kingdoms
};

/// What a scene measures.
enum class SceneKind : uint8_t {
    ticks,    ///< the simulation alone, headless: tick times
    classic,  ///< the frame bench's 550-unit battle, as tools/bench plays it
    overview, ///< the whole battle, still, zoomed out
    flyover,  ///< a 60-second tour of the battle keyed to its ticks
    close,    ///< zoom 2 over the densest clash
    idle,     ///< the two commanders: the frame's fixed cost
    battle    ///< 1,000 units a side fighting, by one renderer and camera
};

/// The rules a scene plays by.
enum class Rules : uint8_t {
    off,      ///< Enhanced Mode Off: 3.1c's rules
    revision1 ///< Enhanced Mode, Revision 1
};

/// One scene of the suite.
struct Scene {
    std::string name; ///< its name on the command line and in the result file
    SceneKind kind{}; ///< what it measures
    uint32_t units{}; ///< the units of its battle, the commanders among them
    Rules rules{};    ///< the rules it plays by
    /// A classic scene's tools/bench view, low-across or turning; a battle
    /// scene's camera, top or turning.
    std::string view{};
    std::string renderer{"full-3d"}; ///< the renderer that draws it, as --renderer names it
    Game game{};                     ///< the game it plays
};

/// Returns a game's name, as --game takes it: totala or kingdoms.
///
/// @param game the game
/// @return its name
[[nodiscard]] std::string_view game_name(Game game) noexcept;

/// Returns a kind's name in the result file: ticks, classic, overview,
/// flyover, close, idle or battle.
///
/// @param kind the kind
/// @return its name
[[nodiscard]] std::string_view kind_name(SceneKind kind) noexcept;

/// Returns a rule set's name in the result file: off or r1.
///
/// @param rules the rules
/// @return its name
[[nodiscard]] std::string_view rules_name(Rules rules) noexcept;

/// Returns every scene of the Full suite, in the order it plays them: the
/// ticks at 2,000, 5,000, 10,000 and 20,000 units, then the classic view,
/// the overview and the fly-over at the same counts, the close fight and
/// the idle match. Counts to 10,000 play Off and Revision 1; 20,000, past
/// Off's limit, plays Revision 1 only.
///
/// @return the scenes
[[nodiscard]] std::vector<Scene> full_scenes();

/// Returns the Quick suite's scenes: the overview and the fly-over at 2,000
/// and 5,000 units, Revision 1.
///
/// @return the scenes
[[nodiscard]] std::vector<Scene> quick_scenes();

/// Returns the battle group's scenes, the same four in either game: 1,000
/// units a side fighting on one map from one seed, seen from straight above
/// by Software, Hardware 2D and Full 3D, then by a camera that circles the
/// battle once, which Full 3D alone draws.
///
/// @param game the game
/// @return the scenes
[[nodiscard]] std::vector<Scene> battle_scenes(Game game);

/// Returns every scene a game has: the Full suite's and the battle group's
/// in Total Annihilation, the battle group's in Kingdoms.
///
/// @param game the game
/// @return the scenes
[[nodiscard]] std::vector<Scene> known_scenes(Game game);

/// What --benchmark-suite asked for.
struct Choice {
    std::string suite;         ///< quick, battle, full, or scenes for a list of scenes
    Game game{};               ///< the game every scene plays
    std::vector<Scene> scenes; ///< the scenes, in the order they play
    uint32_t runs{};           ///< the runs of each scene
    /// The drawn scenes' window, WIDTHxHEIGHT (--benchmark-resolution): one a
    /// smaller display holds, so that machines can be compared at one size.
    std::string resolution{scene_resolution};
    /// Where each drawn scene's runs leave the frame they presented once
    /// their span ended, as SCENE-RUN.png (--benchmark-shots); empty for
    /// none.
    std::filesystem::path shots;
    /// The drawn scenes play with no window on the screen
    /// (--benchmark-offscreen).
    bool offscreen{};
};

/// Reads --benchmark-suite's value: quick, battle, full, or scene names
/// separated by commas. Kingdoms' suite is its battle group, by any of the
/// three names.
///
/// @param game the game to play
/// @param request the value
/// @param runs the runs of each scene --benchmark-runs asks for; 0 for the
///        suite's own: one for Quick and the battle group, three otherwise
/// @param[out] choice the scenes and their runs
/// @param[out] error why the value is refused, naming the known scenes
/// @return true when every name is a scene, none twice
[[nodiscard]] bool choose_scenes(
    Game game, std::string_view request, uint32_t runs, Choice& choice, std::string& error
);

/// Returns the battle every scaled scene plays, as a stage file's text: the
/// battle definition, scaled to a count. Two armies face each other across
/// the middle of Core Prime Industrial Area, CORE (player 0, the local
/// player) on the east and ARM (player 1, the computer player) on the west,
/// each its commander and an army of light kbots with rocket kbots behind
/// them, placed by formation lines in clear blocks of the map, the front's
/// blocks first, and sent on patrol through each other at Fire at Will and
/// Maneuver. Each side holds half the count, its commander among them.
///
/// @param units the battle's units, from fewest_battle_units to
///        most_battle_units, even
/// @return the stage's text, about 40 lines at 20,000 units
[[nodiscard]] std::string battle_stage(uint32_t units);

/// Returns the stage of the Battle suite's battle on front_battle_map: the
/// two armies drawn up face to face across its middle, already in reach of
/// each other, CORE (player 0) in the east and ARM (player 1) in the west.
///
/// @param units the units of both sides, the two commanders among them
/// @return the stage file's text
[[nodiscard]] std::string front_battle_stage(uint32_t units);

/// The files one run of a scene plays from, and how it is played.
struct RunFiles {
    /// Each file's name in the run's folder and its text.
    std::vector<std::pair<std::string, std::string>> files;
    std::string view;        ///< the bench view file's name; empty for a ticks scene
    std::string stage;       ///< the stage file's name
    std::string preferences; ///< the preferences file's name
    std::string profile;     ///< a mod profile's name for --mod; empty for none
    bool check{};            ///< a check's short run (run_files' check)
};

/// Returns the files one run of a scene plays from: its stage, its bench
/// view, its pinned preferences and, for a scaled battle Off plays, the
/// profile that raises Off's unit limit.
///
/// @param scene the scene
/// @param check whether the run is a check's: a tenth of the units, 30
///        ticks of warm-up and a short span, for the engine's checks
/// @return the files
[[nodiscard]] RunFiles run_files(const Scene& scene, bool check);

/// Returns the preferences every run of a scene pins, as KEY and VALUE,
/// the keys as the preferences file writes them.
///
/// @param scene the scene
/// @return the pinned settings
[[nodiscard]] std::vector<std::pair<std::string, std::string>>
pinned_preferences(const Scene& scene);

/// Where one run of a scene plays.
struct RunPlace {
    std::string program;            ///< the game's executable
    std::filesystem::path folder;   ///< the run's folder, holding its files
    std::filesystem::path game_dir; ///< --game-dir to pass; empty for none
    std::filesystem::path mod_dir;  ///< --mod-dir to pass; empty for none
    std::filesystem::path report;   ///< a ticks scene's battle report
    /// The drawn scene's window, WIDTHxHEIGHT (Choice::resolution).
    std::string resolution{scene_resolution};
    /// The file the bench writes the frame after its span to
    /// (--bench-shot); empty for none.
    std::filesystem::path shot;
    bool offscreen{}; ///< no window is shown (Choice::offscreen)
};

/// Returns the command line of one run of a scene: the game with the run's
/// files, its own data and log folders, the seed, and for a drawn scene its
/// renderer in a window of the place's resolution with no frame cap.
///
/// @param scene the scene
/// @param files the run's files (run_files)
/// @param place where it plays
/// @return the arguments, the program first
[[nodiscard]] std::vector<std::string>
run_arguments(const Scene& scene, const RunFiles& files, const RunPlace& place);

/// One named number a run measured.
struct Metric {
    std::string name; ///< its name, such as fps or frame_p99_ms
    double value{};   ///< its value
};

/// The numbers of one segment of a fly-over's tour.
struct Segment {
    uint32_t from_tick{};        ///< the segment's first key's tick in the span
    uint32_t to_tick{};          ///< its last key's
    std::vector<Metric> metrics; ///< frames, fps, low1_fps, frame_p50_ms, frame_p99_ms
};

/// The pre-flight's look at the machine before a run.
struct Quiet {
    bool checked{};             ///< whether the machine was looked at; false in a check
    bool quiet{};               ///< whether it was quiet when the run began
    double waited_seconds{};    ///< how long the run waited for it
    std::optional<double> load; ///< the 1-minute load average, where the system reports one
    double load_limit{};        ///< the load counted quiet: 2 for every 8 logical processors
    std::optional<double> busy_percent; ///< the processors' busy share, where no load is reported
    /// The processes using more than busy_process_percent of a core: name and percent.
    std::vector<std::pair<std::string, double>> busy;
    std::string power;                      ///< ac, battery or unknown
    std::optional<int64_t> battery_percent; ///< the battery's charge, where there is one
    std::string thermal;                    ///< nominal, throttled or unknown
    std::string thermal_detail;             ///< what the system said of it
    std::optional<bool> low_power;          ///< whether a low-power mode was on, where reported
};

/// One run of a scene.
struct Run {
    bool measured{};               ///< whether its numbers measure the scene
    std::string reason;            ///< why not, when not
    double seconds{};              ///< its wall time, start to end
    Quiet quiet;                   ///< the pre-flight before it
    std::vector<Metric> metrics;   ///< what it measured
    std::vector<Segment> segments; ///< a fly-over's segments
    /// What the run said of the graphics card and display (bench DEVICE).
    std::vector<std::pair<std::string, std::string>> device;
};

/// A metric's median and spread over a scene's measured runs.
struct Summary {
    std::string name; ///< the metric
    double median{};  ///< its median: the middle run's, or the mean of the two middle ones
    double least{};   ///< its least
    double most{};    ///< its most
};

/// One scene's runs and their medians.
struct SceneResult {
    Scene scene{};                ///< the scene
    bool measured{};              ///< whether any run measured it
    std::string reason;           ///< why none did, when none did
    std::vector<Run> runs;        ///< its runs, in the order they played
    std::vector<Summary> summary; ///< each metric's median and spread over the measured runs
};

/// The machine a suite ran on.
struct Machine {
    std::string platform;         ///< macos, windows, linux or another system's name
    std::string os;               ///< the system's name and version
    std::string architecture;     ///< the processor's architecture, as the version line names it
    std::string model;            ///< the computer's model, where the system names it
    std::string cpu;              ///< the processor's name
    uint32_t logical_cores{};     ///< threads it runs at once
    uint32_t physical_cores{};    ///< its cores; 0 when not known
    uint32_t performance_cores{}; ///< its performance cores; 0 when not told apart
    uint32_t efficiency_cores{};  ///< its efficiency cores; 0 when not told apart
    uint64_t memory_bytes{};      ///< its memory
};

/// A whole suite's result: result schema 1.
struct Result {
    std::string suite;          ///< quick, battle, full or scenes
    Game game{};                ///< the game played; a file without one is Total Annihilation's
    bool offscreen{};           ///< the drawn scenes showed no window
    bool check{};               ///< a check's run, whose numbers measure nothing
    uint32_t runs{};            ///< the runs of each scene
    std::string started;        ///< when it began, UTC, ISO 8601
    std::string finished;       ///< when it ended; empty while it runs
    std::string engine_version; ///< the engine's version
    std::string engine_build;   ///< the commit it was built from
    std::string version_line;   ///< the --version line
    Machine machine;            ///< what it ran on
    /// The graphics card, driver and display the drawn runs reported, from
    /// the first that reported them.
    std::vector<std::pair<std::string, std::string>> graphics;
    /// The settings every run pinned, beside the scenes' own.
    std::vector<std::pair<std::string, std::string>> settings;
    std::vector<SceneResult> scenes; ///< every scene, in the order they played
};

/// Reads a bench run's lines into a run: its frame rates, frame times,
/// stage timers, counts, segments and device; a FAILED line, an AWAY line
/// or frames the requested path did not draw leave it not measured, with
/// the reason.
///
/// @param text the run's output, its bench: lines among others
/// @param[out] played the run's numbers, measured or not
void read_bench_output(std::string_view text, Run& played);

/// Reads a ticks scene's battle report (--battle-benchmark) into a run:
/// tick times at the median, 95th and 99th percentiles, the over-budget
/// ticks and each simulation phase's mean; a report that did not complete
/// leaves the run not measured, with the reason.
///
/// @param text the report's JSON
/// @param[out] played the run's numbers, measured or not
void read_battle_report(std::string_view text, Run& played);

/// Fills a scene's medians and spread from its measured runs, and whether
/// any measured it.
///
/// @param[in,out] scene the scene's runs; its summary is replaced
void summarise(SceneResult& scene);

/// Writes a result as JSON, result schema 1.
///
/// @param result the result
/// @return the JSON text, one line
[[nodiscard]] std::string result_json(const Result& result);

/// Reads a result file's JSON.
///
/// @param text the JSON
/// @param[out] result what it holds
/// @param[out] error why it is refused: not JSON, another schema, or a
///        member missing or of the wrong kind
/// @return true when it is a result of schema 1
[[nodiscard]] bool read_result(std::string_view text, Result& result, std::string& error);

/// Returns this machine's description, read from the system.
///
/// @return the machine
[[nodiscard]] Machine read_machine();

/// Looks at the machine once, for the pre-flight: its load, its busy
/// processes, its power and its thermal state, where the system reports
/// them.
///
/// @return what it saw; quiet when the load is under the limit and no
///         process is busy
[[nodiscard]] Quiet look_at_machine();

/// What --benchmark-suite plays.
struct Request {
    Choice choice{};                ///< the scenes and their runs
    std::filesystem::path out;      ///< the result file
    bool check{};                   ///< a check's run (--benchmark-check)
    std::string program;            ///< the game's executable
    std::filesystem::path game_dir; ///< --game-dir, passed to every run
    std::filesystem::path mod_dir;  ///< --mod-dir, passed to every run
    std::string engine_version;     ///< the engine's version
    std::string engine_build;       ///< the commit it was built from
    std::string version_line;       ///< the --version line
};

/// Plays a suite: each scene's runs one after another, each in a child
/// process of the game with its own folder, after the pre-flight and with
/// rests between them, and writes the result file after each scene.
///
/// @param request what to play
/// @param out where progress lines go
/// @return 0 when the result file was written, 1 when it could not be
[[nodiscard]] int run(const Request& request, std::ostream& out);

} // namespace oa::app::benchmark_suite
