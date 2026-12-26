// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/kingdoms_start.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

using namespace oa::app;
using namespace oa::app::game_files;
namespace prefs = oa::platform::preferences;

/// The command options the start uses.
struct NamedStart {
    std::string game{};
    fs::path game_dir{};
    std::vector<std::string> command_words{};
    /// The destination consumed by --join, empty for other starts.
    std::string join_address{};
    bool headless_check{};
    fs::path snapshot{};
    std::string terrain_map{};
    std::optional<std::size_t> match_ticks{};
    std::optional<uint32_t> seed{};
    fs::path trace_digest{};
    bool give_orders{};
    /// Requested skirmish display size in pixels, zero for the default view.
    int match_width{};
    int match_height{};
    bool window_resolution{};
    fs::path input_events{};
    std::optional<std::size_t> frame_limit{};
    std::optional<fs::path> preferences_file{};
    std::optional<fs::path> user_folder{};
    std::optional<fs::path> data_dir{};
    std::vector<std::string> mutators{};
    std::vector<std::string> mutator_versions{};
    bool no_mutators{false};
    std::string keys{};
    bool keys_reset{false};
    bool unattended{};
    bool no_game_files_screen{};
    bool check_game_files{};
    enum class Route { folder, demo };
    Route game_files_route{Route::folder};
    fs::path game_files_source{};
    /// --mod-dir, empty when this start did not name one.
    fs::path mod_dir{};
    /// --base-game skips the stored mod for this run.
    bool base_game{};
    /// --mod, empty when this start did not name a profile file.
    fs::path mod_file{};
    /// Library specs for a brain match, empty when this start did not name any.
    std::string brain_match{};
    /// Levels for those seats, empty when this start did not name any.
    std::string brain_levels{};
    /// Sides for those seats, empty when this start did not name any.
    std::string brain_sides{};
    /// Map a brain match plays when --terrain was not given.
    std::string brain_map{};
    fs::path capture_video{};
};

/// The choices and observations shared by the two callbacks.
struct Run {
    LocatedInstall choice{};
    ImportPaths paths{};
    bool quit{};
    bool asked{};
    bool started{};
    fs::path folder{};
    std::optional<fs::path> preferences_file{};
    bool headless{};
    std::vector<std::string> words{};
    std::string address{};
    fs::path picture{};
    std::string terrain_map{};
    std::optional<std::size_t> match_ticks{};
    std::optional<uint32_t> seed{};
    fs::path trace_digest{};
    bool give_orders{};
    /// Requested skirmish display size in pixels, zero for the default view.
    int match_width{};
    int match_height{};
    fs::path events{};
    std::optional<std::size_t> frames{};
    /// The mod folder and profile file the start handed to Kingdoms.
    fs::path mod_folder{};
    fs::path mod_file{};
    bool mod_from_command_line{};
    std::string keys{};
    bool keys_reset{};
    fs::path capture_video{};
};

Run run;

/// Returns the selection, like pressing Play.
bool choose(const NamedStart& options, const ImportPaths& paths, LocatedInstall& selection) {
    OA_CHECK(options.game == "kingdoms");
    run.asked = true;
    run.paths = paths;
    selection = run.choice;
    return !run.quit;
}

/// Records the folder and options that reached the game.
int play(const GameStartFacts& facts) {
    run.started = true;
    run.folder = facts.folder;
    run.preferences_file = facts.preferences_file;
    run.headless = facts.headless;
    run.words.assign(facts.command_words.begin(), facts.command_words.end());
    run.address = facts.join_address;
    run.picture = facts.snapshot;
    run.terrain_map = facts.terrain_map;
    run.match_ticks = facts.match_ticks;
    run.seed = facts.seed;
    run.trace_digest = facts.trace_digest;
    run.give_orders = facts.give_orders;
    run.match_width = facts.match_width;
    run.match_height = facts.match_height;
    run.events = facts.input_events;
    run.frames = facts.frame_limit;
    run.mod_folder = facts.mod_folder;
    run.mod_file = facts.mod_file;
    run.mod_from_command_line = facts.mod_from_command_line;
    run.keys = facts.keys;
    run.keys_reset = facts.keys_reset;
    run.capture_video = facts.capture_video;
    return 17;
}

constexpr std::string_view ta[] = {"totala"};
constexpr std::string_view tak[] = {"kingdoms", "tak"};
constexpr GameStart games[] = {
    {"totala", ta, nullptr}, {"kingdoms", tak, play, {}, kingdoms_start_hooks}
};

/// Writes only what the start needs to recognise the folder.
void install(const fs::path& folder) {
    fs::create_directories(folder);
    std::ofstream(folder / "data.hpi", std::ios::binary).write("HAPI\0\0\2\0", 8);
}

/// An explicit folder or the environment takes priority over any desktop search.
void explicit_start(const fs::path& root) {
    NamedStart options;
    options.game = "totala";
    run = {};
    OA_CHECK(!start_named_game(options, games, {}, {}, choose));
    OA_CHECK(!run.asked && !run.started);
    options.game = "kingdoms";
    options.game_dir = root / "named";
    options.command_words = {"--game-dir", "--skip-intro"};
    options.frame_limit = 6;
    options.keys = "ridge-keys";
    options.keys_reset = true;
    options.window_resolution = true;
    options.match_width = 640;
    options.match_height = 480;
    options.snapshot = "menu.ppm";
    options.input_events = "events.json";
    options.capture_video = "menu.mp4";
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(run.started && !run.asked && !run.headless);
    OA_CHECK(!run.preferences_file);
    OA_CHECK(run.match_width == 0 && run.match_height == 0);
    OA_CHECK(run.folder == root / "named" && run.words == options.command_words);
    OA_CHECK(run.frames == 6 && run.picture == "menu.ppm" && run.events == "events.json");
    OA_CHECK(!run.seed && run.trace_digest.empty() && !run.give_orders);
    OA_CHECK(run.keys == "ridge-keys" && run.keys_reset);
    OA_CHECK(run.capture_video == "menu.mp4");
    NamedStart join;
    join.game = "kingdoms";
    join.game_dir = options.game_dir;
    join.headless_check = true;
    join.command_words = {"--game-dir", "--headless-check", "--join"};
    join.join_address = "127.0.0.1";
    run = {};
    OA_CHECK(start_named_game(join, games, {}, {}, choose) == 17);
    OA_CHECK(run.started && run.headless && run.address == "127.0.0.1");
    OA_CHECK(!run.preferences_file);
    join.preferences_file = root / "isolated.conf";
    OA_CHECK(start_named_game(join, games, {}, {}, choose) == 17);
    OA_CHECK(run.preferences_file == root / "isolated.conf");
    options.game_dir.clear();
    options.seed = 0;
    options.trace_digest = "castle.oat";
    options.terrain_map = "Castle";
    options.match_ticks = 200;
    options.give_orders = true;
    run = {};
    OA_CHECK(start_named_game(options, games, {}, "environment", choose) == 17);
    OA_CHECK(run.match_width == 640 && run.match_height == 480);
    OA_CHECK(run.terrain_map == "Castle" && run.match_ticks == 200);
    OA_CHECK(run.seed == 0 && run.trace_digest == "castle.oat" && run.give_orders);
    OA_CHECK(!run.asked && run.folder.empty());
    options.unattended = true;
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder.empty());
    OA_CHECK(!run.preferences_file);
    options.game = "kingdoms";
    options.game_dir = root / "named";
    options.unattended = false;
    options.mod_dir = root / "layered";
    options.mod_file = root / "layered" / "oamod.yaml";
    options.preferences_file.reset();
    run = {};
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(run.mod_folder == options.mod_dir && run.mod_from_command_line);
    OA_CHECK(run.mod_file == options.mod_file);
    const auto stored = root / "stored-mod";
    const auto file = root / "mods.conf";
    prefs::Values values;
    remember_mod_directory(values, stored, kingdoms_mod_directory_preference);
    prefs::save(file, values);
    options.mod_dir.clear();
    options.mod_file.clear();
    options.preferences_file = file;
    options.base_game = true;
    run = {};
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(run.mod_folder.empty() && run.mod_from_command_line);
    OA_CHECK(prefs::load(file) == values);

    options.base_game = false;
    run = {};
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(run.mod_folder == fs::absolute(stored).lexically_normal());
    OA_CHECK(!run.mod_from_command_line);
    OA_CHECK(run.mod_file.empty());
    options.mod_dir = root / "layered";
    run = {};
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(run.mod_folder == options.mod_dir);
    OA_CHECK(run.mod_file.empty());
    prefs::Values plain{{"keep", "1"}};
    const auto plain_file = root / "plain.conf";
    prefs::save(plain_file, plain);
    options.mod_dir.clear();
    options.preferences_file = plain_file;
    run = {};
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(run.mod_folder.empty() && run.mod_file.empty());
}

/// A chosen desktop folder is saved and rechecked. A local copy takes priority.
void desktop(const fs::path& root) {
    NamedStart options;
    options.game = "tak";
    const auto file = root / "desktop.conf";
    options.preferences_file = file;
    const auto ta_folder = root / "Total Annihilation";
    prefs::Values values{{"keep", "unchanged"}, {"open-annihilation.mod-directory", "ridge"}};
    remember_game_directory(values, ta_folder);
    prefs::save(file, values);
    OA_CHECK(!stored_game_directory(prefs::load(file), prefs::GameScope::kingdoms));
    const auto source = root / "installed";
    const auto copy = root / "Open Annihilation" / "Kingdoms";
    install(source);
    run = {};
    run.choice = {source, "kingdoms", {}};
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(run.asked && run.paths.game_folder == copy && run.folder == source);
    OA_CHECK(run.preferences_file == file);
    OA_CHECK(run.paths.data_folder == copy.parent_path());
    const auto saved = prefs::load(file);
    OA_CHECK(saved.at("keep") == "unchanged");
    OA_CHECK(saved.at("open-annihilation.mod-directory") == "ridge");
    OA_CHECK(saved.contains("open-annihilation.game-directory"));
    OA_CHECK(stored_game_directory(saved) == path_to_utf8(ta_folder));
    OA_CHECK(stored_game_directory(saved, prefs::GameScope::kingdoms) == path_to_utf8(source));
    OA_CHECK(saved.contains("open-annihilation.kingdoms.game-directory"));
    auto changed = saved;
    remember_game_directory(changed, root / "moved");
    prefs::save(file, changed);
    const auto reloaded = prefs::load(file);
    OA_CHECK(stored_game_directory(reloaded) == path_to_utf8(root / "moved"));
    OA_CHECK(stored_game_directory(reloaded, prefs::GameScope::kingdoms) == path_to_utf8(source));
    options.game_dir.clear();
    run = {};
    run.quit = true;
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder == source);
    install(copy);
    options.game_dir.clear();
    options.unattended = true;
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder == copy);
    fs::remove(source / "data.hpi");
    fs::remove(copy / "data.hpi");
    options.game_dir.clear();
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder.empty());
    options.unattended = false;
    options.no_game_files_screen = true;
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder.empty());
    options.no_game_files_screen = false;
    run = {};
    run.quit = true;
    OA_CHECK(start_named_game(options, games, {}, {}, choose) == 0);
    OA_CHECK(run.asked && !run.started);
    run = {};
    run.choice = {root / "other", "totala", {}};
    OA_CHECK(!start_named_game(options, games, {}, {}, choose));
    OA_CHECK(run.asked && !run.started);
    OA_CHECK(options.game == "totala" && options.game_dir == root / "other");
    OA_CHECK(prefs::load(file) == changed);
}

/// A device ignores desktop selections and always starts from its copy.
void device(const fs::path& root) {
    NamedStart options;
    options.game = "kingdoms";
    const auto file = root / "device.conf";
    options.preferences_file = file;
    install(root / "external");
    prefs::save(file, {{"kingdoms-folder", path_to_utf8(root / "external")}});
    const auto copy = root / "Documents" / "Kingdoms";
    auto path = path_to_utf8(root / "Documents" / "Total Annihilation");
    run = {};
    GameFilesHooks missing;
    missing.context = &path;
    missing.game_folder = [](void* context, std::string* folder) {
        *folder = *static_cast<std::string*>(context);
        return false;
    };
    OA_CHECK(start_named_game(options, games, missing, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder == root / "external");
    const auto migrated = prefs::load(file);
    OA_CHECK(!migrated.contains("kingdoms-folder"));
    OA_CHECK(!stored_game_directory(migrated));
    OA_CHECK(
        migrated.at("open-annihilation.kingdoms.game-directory") == path_to_utf8(root / "external")
    );
    auto stale = migrated;
    stale["kingdoms-folder"] = "obsolete";
    prefs::save(file, stale);
    options.game_dir.clear();
    OA_CHECK(start_named_game(options, games, missing, {}, choose) == 17);
    OA_CHECK(prefs::load(file) == migrated);
    options.game_dir.clear();
    missing.game_folder = [](void*, std::string*) { return true; };
    OA_CHECK(start_named_game(options, games, missing, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder == root / "external");
    options.game_dir.clear();
    GameFilesHooks hooks;
    hooks.context = &path;
    hooks.game_folder = [](void* context, std::string* folder) {
        *folder = *static_cast<std::string*>(context);
        return true;
    };
    run = {};
    run.choice = {copy, "kingdoms", {}};
    OA_CHECK(start_named_game(options, games, hooks, {}, choose) == 17);
    OA_CHECK(run.asked && run.paths.game_folder == copy && run.folder == copy);
    OA_CHECK(
        prefs::load(file).at("open-annihilation.kingdoms.game-directory") ==
        path_to_utf8(root / "external")
    );
    install(copy);
    options.game_dir.clear();
    run = {};
    OA_CHECK(start_named_game(options, games, hooks, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder == copy);
    options.game_dir.clear();
    options.preferences_file.reset();
    options.check_game_files = true;
    options.game_files_source = root / "external";
    run.choice = {copy, "kingdoms", {}};
    OA_CHECK(start_named_game(options, games, hooks, "environment", choose) == 17);
    OA_CHECK(run.asked && run.headless && run.folder == copy);
}

/// Checks refuse incomplete requests and leave unrelated options for the game.
void native_check(const fs::path& root) {
    NamedStart options;
    options.game = "kingdoms";
    options.check_game_files = true;
    options.game_files_source = root / "source";
    run = {};
    const auto refuses = [&] {
        try {
            (void)start_named_game(options, games, {}, {}, choose);
            OA_CHECK(false);
        } catch (const std::runtime_error&) {
            OA_CHECK(!run.started && !run.asked);
        }
    };
    refuses();
    options.preferences_file = root / "check.conf";
    options.game_files_source.clear();
    refuses();
    options.game_files_source = root / "source";
    options.game_files_route = NamedStart::Route::demo;
    refuses();
    options.game_files_route = NamedStart::Route::folder;
    options.command_words = {
        "--game",
        "--check-game-files",
        "--game-files-source",
        "--mute",
        "--game-files-route",
        "--other"
    };
    const std::vector<std::string> kept{"--game", "--mute", "--other"};
    options.user_folder = root / "custom";
    run.choice = {root / "custom" / "Kingdoms", "kingdoms", {}};
    install(run.choice.folder);
    std::ostringstream output;
    OA_CHECK(start_named_game(options, games, {}, "environment", choose, output) == 17);
    OA_CHECK(output.str() == "Kingdoms copy: " + path_to_utf8(run.choice.folder) + "\n");
    OA_CHECK(run.asked && run.paths.game_folder == run.choice.folder && run.headless);
    OA_CHECK(run.words == kept && !fs::exists(*options.preferences_file));
}

/// The hooks of a game's row settle its folder and mod, whatever its id is.
void row_hooks(const fs::path& root) {
    constexpr std::string_view words[] = {"other"};
    constexpr GameStartHooks other{
        .find_folder = [](const KingdomsFolders& folders,
                          const GameFilesHooks&,
                          const ChooseFolder&) -> std::optional<LocatedInstall> {
            return LocatedInstall{*folders.user_folder / "found", "other", {}};
        },
        .set_mod =
            [](GameStartFacts& facts, const fs::path& mod_dir, const fs::path& mod_file) {
                facts.mod_folder = mod_dir / "layer";
                facts.mod_file = mod_file;
            }
    };
    const GameStart hooked[] = {{"other", words, play, {}, other}};
    NamedStart options;
    options.game = "other";
    options.user_folder = root;
    options.mod_dir = root / "mods";
    options.mod_file = root / "profile.yaml";
    run = {};
    OA_CHECK(start_named_game(options, hooked, {}, {}, choose) == 17);
    OA_CHECK(!run.asked && run.folder == root / "found");
    OA_CHECK(run.mod_folder == root / "mods" / "layer" && run.mod_file == root / "profile.yaml");

    // The same words without hooks: nothing is searched and no mod is read.
    const GameStart plain[] = {{"kingdoms", tak, play}};
    options.game = "kingdoms";
    options.game_dir.clear();
    run = {};
    OA_CHECK(start_named_game(options, plain, {}, {}, choose) == 17);
    OA_CHECK(run.started && !run.asked && run.folder.empty());
    OA_CHECK(run.mod_folder.empty() && run.mod_file.empty());
}

} // namespace

int main() {
    const auto root = oa::test::make_scratch_directory("kingdoms-start");
    explicit_start(root);
    desktop(root);
    device(root);
    native_check(root);
    row_hooks(root);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
