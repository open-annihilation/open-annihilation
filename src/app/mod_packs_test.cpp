// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game with mods that carry graphics packs in
// sub-folders of their own. A mod whose sub-folder holds a pack and its
// shader draws the pack's picture; another mod, and no mod, do not; a mod
// with a pack that cannot be read still plays and draws its other pack, and
// the log names the pack passed over; adding the key to a profile changes
// neither of its hashes.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#endif

#if !defined(_WIN32)
extern char** environ;

namespace {

namespace fs = std::filesystem;

/// What one start of the game said and how it ended.
struct Run {
    int status{-1};     ///< the exit status; -1 when it did not exit
    std::string said{}; ///< its output and error streams
};

/// Runs the game with `extra` after the shared options, OA_MOD_PACKS set to
/// `mode` (unset when empty), both streams into one log.
///
/// @param game the program
/// @param user the player's folder, which holds the log
/// @param preferences the preferences file
/// @param extra the run's own options
/// @param mode OA_MOD_PACKS's value
/// @return what the run said
Run run_game(
    const fs::path& game,
    const fs::path& user,
    const fs::path& preferences,
    const std::vector<std::string>& extra,
    const std::string& mode
) {
    // Each start begins with no pack of the player's own.
    std::error_code ignored;
    fs::remove_all(user / "Graphics", ignored);
    std::vector<std::string> args{
        game.string(),
        "--skip-intro",
        "--mute",
        "--user-folder",
        user.string(),
        "--data-dir",
        (user / "data").string(),
        "--preferences-file",
        preferences.string(),
    };
    args.insert(args.end(), extra.begin(), extra.end());
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (std::string& arg : args)
        argv.push_back(arg.data());
    argv.push_back(nullptr);

    std::vector<std::string> stored;
    for (char** cursor = environ; cursor != nullptr && *cursor != nullptr; ++cursor) {
        const std::string line(*cursor);
        if (line.starts_with("OA_MOD_PACKS=") || line.starts_with("SDL_AUDIO_DRIVER=") ||
            line.starts_with("SDL_VIDEO_DRIVER="))
            continue;
        stored.push_back(line);
    }
    if (!mode.empty())
        stored.push_back("OA_MOD_PACKS=" + mode);
    stored.emplace_back("SDL_AUDIO_DRIVER=dummy");
    stored.emplace_back("SDL_VIDEO_DRIVER=dummy");
    std::vector<char*> envp;
    envp.reserve(stored.size() + 1);
    for (std::string& line : stored)
        envp.push_back(line.data());
    envp.push_back(nullptr);

    const fs::path log = user / "game.log";
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 1, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&actions, 1, 2);
    Run run;
    pid_t child = 0;
    const int spawned = posix_spawn(&child, argv[0], &actions, nullptr, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&actions);
    if (spawned != 0) {
        std::fprintf(stderr, "mod packs: could not start the game: %s\n", std::strerror(spawned));
        return run;
    }
    int status = 0;
    if (waitpid(child, &status, 0) >= 0 && WIFEXITED(status))
        run.status = WEXITSTATUS(status);
    std::ifstream in(log, std::ios::binary);
    run.said.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return run;
}

/// Writes a text file, making its folders.
///
/// @param path the file
/// @param text its bytes
void write_text(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
    OA_CHECK(static_cast<bool>(out));
}

/// A profile with the given id, and the key's line when it is not empty.
///
/// @param id the mod's id
/// @param bundled the bundledPackages line, or empty for none
/// @return the profile
std::string profile(const std::string& id, const std::string& bundled) {
    std::string text = "oamod: 1\nid: " + id + "\nname: " + id +
                       "\nversion: \"1.0\"\nauthor: {name: The Open Annihilation Authors}\n"
                       "packaging: {revision: 1, date: 2026-12-19, packager: The Open "
                       "Annihilation Authors}\nlimits:\n  units-per-player: {default: 500, max: "
                       "1000}\n";
    if (!bundled.empty())
        text += bundled + "\n";
    return text;
}

/// The value of the first line of the output that starts with `label`.
///
/// @param said the output
/// @param label the line's start
/// @return the rest of the line; empty when no line starts so
std::string line_after(const std::string& said, const std::string& label) {
    const std::size_t at = said.find("\n" + label);
    const std::size_t start = said.starts_with(label) ? 0 : at;
    if (start == std::string::npos)
        return {};
    const std::size_t from = start + (start == 0 ? 0 : 1) + label.size();
    return said.substr(from, said.find('\n', from) - from);
}

/// Reports a run that ended badly, with what it said.
///
/// @param what the run
/// @param run what it said
void report(const char* what, const Run& run) {
    if (run.status != 0)
        std::fprintf(stderr, "mod packs: %s exited %d\n%s", what, run.status, run.said.c_str());
}

} // namespace
#endif

int main(int argc, char** argv) {
    OA_CHECK(argc == 4);
    if (argc != 4)
        return oa::test::check_exit_status();
#if defined(_WIN32)
    OA_CHECK(false);
#else
    // The installed game comes first, the program second, and a shader
    // folder a shipped pack carries third.
    const fs::path data(argv[1]);
    const fs::path game(argv[2]);
    const fs::path shader(argv[3]);
    const fs::path scratch = oa::test::make_scratch_directory("oa-mod-packs-");

    struct Scratch {
        fs::path path;

        ~Scratch() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    } guard{scratch};

    const fs::path preferences = scratch / "preferences.conf";
    write_text(
        preferences,
        "open-annihilation-preferences 1\n\"open-annihilation.update-check\" \"never\"\n"
        "\"open-annihilation.content-updates\" \"never\"\n"
    );
    const fs::path mods = scratch / "mods";
    // A mod whose sub-folder holds its pack and the pack's shader. The game
    // writes the pack's pictures for the commander's faces.
    const fs::path carried = mods / "carried";
    write_text(carried / "oamod.yaml", profile("carried", "bundledPackages: [graphics/faces]"));
    fs::create_directories(carried / "graphics/faces/shaders");
    fs::copy(
        shader, carried / "graphics/faces/shaders" / shader.filename(), fs::copy_options::recursive
    );
    // A mod with no pack.
    write_text(mods / "plain" / "oamod.yaml", profile("plain", ""));
    // A mod with a pack that cannot be read, a pack whose shader is missing,
    // and the pack of its faces.
    const fs::path broken = mods / "broken";
    write_text(
        broken / "oamod.yaml",
        profile(
            "broken", "bundledPackages: [graphics/unreadable, graphics/shader-only, graphics/faces]"
        )
    );
    write_text(broken / "graphics/unreadable/oagfx.yaml", "oagfx: [\n");
    write_text(
        broken / "graphics/shader-only/oagfx.yaml",
        "oagfx: 1\nid: shader-only\nname: shader-only\nversion: \"1.0\"\nauthor:\n  name: The "
        "Open Annihilation Authors\nlicence: Original work.\nshaders:\n  - shaders/missing\n"
    );
    fs::create_directories(broken / "graphics/faces/shaders");
    fs::copy(
        shader, broken / "graphics/faces/shaders" / shader.filename(), fs::copy_options::recursive
    );

    const std::vector<std::string> check{"--game-dir", data.string(), "--check-live-renderer"};
    auto with_mod = [&](const fs::path& mod) {
        std::vector<std::string> args = check;
        args.push_back("--mod-dir");
        args.push_back(mod.string());
        return args;
    };

    // The mod's pack and its shader are read from its sub-folder and drawn.
    const Run drawn = run_game(game, scratch, preferences, with_mod(carried), "draws");
    OA_CHECK(drawn.status == 0);
    report("the mod that carries a pack", drawn);
    OA_CHECK(drawn.said.find("mod packs: the mod's pack drew its picture") != std::string::npos);
    OA_CHECK(drawn.said.find("graphics pack mod-faces: ") == std::string::npos);

    // Another mod, and no mod, draw none of it, though its folder still holds it.
    const Run other = run_game(game, scratch, preferences, with_mod(mods / "plain"), "none");
    OA_CHECK(other.status == 0);
    report("another mod", other);
    OA_CHECK(other.said.find("mod packs: no pack drawn") != std::string::npos);
    const Run none = run_game(game, scratch, preferences, check, "none");
    OA_CHECK(none.status == 0);
    report("no mod", none);
    OA_CHECK(none.said.find("mod packs: no pack drawn") != std::string::npos);

    // The pack that cannot be read is passed over alone and named; the
    // missing shader is named with its pack; the mod plays and draws.
    const Run skipped = run_game(game, scratch, preferences, with_mod(broken), "draws");
    OA_CHECK(skipped.status == 0);
    report("the mod with a broken pack", skipped);
    OA_CHECK(skipped.said.find("graphics pack unreadable: oagfx.yaml: ") != std::string::npos);
    OA_CHECK(
        skipped.said.find("graphics pack shader-only: shaders/missing: ") != std::string::npos
    );
    OA_CHECK(skipped.said.find("mod packs: the mod's pack drew its picture") != std::string::npos);

    // The key changes neither hash, so a save, a recording and a room
    // compare the same with it or without.
    const fs::path with = scratch / "profiles/with/oamod.yaml";
    const fs::path without = scratch / "profiles/without/oamod.yaml";
    write_text(with, profile("hashed", "bundledPackages: [graphics/faces, shaders/tint]"));
    write_text(without, profile("hashed", ""));
    const Run printed_with =
        run_game(game, scratch, preferences, {"--print-profile", "--mod", with.string()}, {});
    const Run printed_without =
        run_game(game, scratch, preferences, {"--print-profile", "--mod", without.string()}, {});
    OA_CHECK(printed_with.status == 0);
    OA_CHECK(printed_without.status == 0);
    report("the profile with the key", printed_with);
    const std::string sim = line_after(printed_with.said, "sha256-sim");
    const std::string full = line_after(printed_with.said, "sha256-full");
    OA_CHECK(!sim.empty());
    OA_CHECK(!full.empty());
    OA_CHECK(sim == line_after(printed_without.said, "sha256-sim"));
    OA_CHECK(full == line_after(printed_without.said, "sha256-full"));
#endif
    return oa::test::check_exit_status();
}
