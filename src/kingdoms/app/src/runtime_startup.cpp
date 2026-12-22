// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms start from the command line: the mutators a command names, the
// options this start honours, reading the command into a launch, and running
// it with the extensions the program was started with.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

CommandMutators
resolve_command_mutators(const Launch& launch, const std::filesystem::path& user_folder) {
    CommandMutators out;
    if (launch.no_mutators) {
        std::string named;
        for (std::size_t index = 0; index != launch.mutators.size(); ++index) {
            if (index != 0)
                named.append(", ");
            named.append(launch.mutators[index]);
        }
        if (!named.empty()) {
            out.refused.append("open-annihilation: mutators: --no-mutators refused ");
            out.refused.append(named);
        }
        return out;
    }
    if (launch.mutators.empty())
        return out;
    const oa::data::mutator_library::Listing listing = oa::data::mutator_library::list_installed(
        user_folder / std::string(oa::data::mutator_library::mutators_folder_name)
    );
    std::vector<oa::data::mutators::PipelineMutator> listed;
    std::vector<std::string> installed;
    for (std::size_t index = 0; index != launch.mutators.size(); ++index) {
        const std::string& value = launch.mutators[index];
        std::string version;
        if (index < launch.mutator_versions.size())
            version = launch.mutator_versions[index];
        std::string error;
        const std::optional<oa::data::mutators::ResolvedMutator> found =
            oa::data::mutators::resolve_run_choice(value, version, listing, &error);
        if (!found) {
            out.error = "open-annihilation: --mutator: " + value + ": " + error;
            return out;
        }
        oa::data::mutators::PipelineMutator entry;
        entry.package = found->package_folder;
        entry.manifest = found->manifest;
        entry.options = found->options;
        installed.push_back(oa::formats::oamut::version_text(found->manifest.version));
        listed.push_back(std::move(entry));
        out.chosen.push_back(*found);
    }
    // A list the manifests refuse, as Total Annihilation refuses it: one id
    // twice, a prerequisite that is not above it, or two that conflict.
    const std::string refusal = oa::data::mutators::list_refusal(listed, installed);
    if (!refusal.empty()) {
        out.chosen.clear();
        out.error = "open-annihilation: --mutator: " + refusal;
    }
    return out;
}

namespace {

int run_with_extensions(const Launch& launch, const RunningExtensions* active_extensions) {
    try {
        return started(launch, active_extensions);
    } catch (const std::exception& error) {
        std::string message("Kingdoms could not start: ");
        message.append(error.what());
        write_problem(message);
        return 1;
    }
}

} // namespace

int run(const Launch& launch) {
    return run_with_extensions(launch, nullptr);
}

namespace {

constexpr std::array<std::string_view, 33> kHonouredOptions{
    "--game",
    "--game-dir",
    "--skip-intro",
    "--mute",
    "--preferences-file",
    "--headless-check",
    "--frames",
    "--snapshot",
    "--input-events",
    "--terrain",
    "--match-ticks",
    "--seed",
    "--trace-digest",
    "--give-orders",
    "--resolution",
    "--play-demo",
    "--net-record",
    "--mutator",
    "--no-mutators",
    "--user-folder",
    "--host",
    "--join",
    "--player-name",
    "--game-name",
    "--game-password",
    "--mod",
    "--mod-dir",
    "--check-map-side",
    "--brain-match",
    "--brain-levels",
    "--brain-sides",
    "--brain-map",
    "--language",
};

} // namespace

std::span<const std::string_view> honoured_options() noexcept {
    return kHonouredOptions;
}

int start_from_command_line(const oa::app::GameStartFacts& facts) {
    std::string interface_language;
    std::string_view refused;
    std::optional<RunningExtensions> early_online;
    for (std::size_t index = 0; index < facts.command_words.size(); ++index) {
        const std::string& word = facts.command_words[index];
        // The word is kept as given. Packs are read later, so a language the
        // installation did not ship can still be chosen here.
        if (word == "--language") {
            if (index + 1 >= facts.command_words.size() || facts.command_words[index + 1].empty()) {
                write_problem("Kingdoms takes --language with the language's word.");
                return 2;
            }
            interface_language = facts.command_words[++index];
            continue;
        }
        if (const char* language = ui::language::command_word(word)) {
            interface_language = language;
            continue;
        }
        bool honoured = false;
        for (const std::string_view option : kHonouredOptions) {
            if (word == option) {
                honoured = true;
                break;
            }
        }
        if (!honoured) {
            if (!early_online)
                early_online.emplace();
            honoured = extension_honours_option(early_online->table(), word.c_str());
        }
        if (!honoured) {
            refused = word;
            break;
        }
    }
    if (!refused.empty()) {
        std::string message("Kingdoms cannot do what ");
        message.append(refused);
        message.append(
            " asks yet. This start takes only --game, --game-dir, --skip-intro, --mute, "
            "--preferences-file, --headless-check, --frames, --snapshot, --input-events, "
            "--terrain, --match-ticks, --seed, --trace-digest, --give-orders, --resolution, "
            "--play-demo, --net-record, --mutator, --no-mutators, --user-folder, --host, --join, "
            "--player-name, --game-name, --game-password, --mod, --mod-dir, "
            "--check-map-side, --brain-match, --brain-levels, --brain-sides, "
            "--brain-map and --language."
        );
        write_problem(message);
        return 2;
    }
    if (facts.frame_limit && *facts.frame_limit == 0) {
        write_problem("Kingdoms draws at least one frame: --frames 0 asks for none.");
        return 2;
    }
    if (!facts.headless && !facts.snapshot.empty() && !facts.frame_limit) {
        write_problem(
            "Kingdoms takes a snapshot of its window on the last of the frames --frames asks "
            "for: give --frames, or --headless-check."
        );
        return 2;
    }
    {
        ui::multiplayer::HostCommand command;
        const auto host_refusal = ui::multiplayer::accept_host_texts(
            facts.player_name, facts.game_name, facts.game_password, command
        );
        if (!host_refusal.empty()) {
            write_problem(host_refusal);
            return 2;
        }
    }
    const bool host = std::ranges::find(facts.command_words, "--host") != facts.command_words.end();
    const bool join = std::ranges::find(facts.command_words, "--join") != facts.command_words.end();
    const bool check_map_side =
        std::ranges::find(facts.command_words, "--check-map-side") != facts.command_words.end();
    if (check_map_side && (host || join)) {
        write_problem("Kingdoms takes --check-map-side on its own, not with --host or --join.");
        return 2;
    }
    if (host || join) {
        if (!facts.headless || host == join || (join && facts.join_address.empty()) ||
            facts.frame_limit || !facts.input_events.empty() || !facts.snapshot.empty() ||
            !facts.terrain_map.empty() || facts.match_ticks || facts.seed || facts.give_orders ||
            !facts.trace_digest.empty() || facts.match_width || facts.match_height ||
            !facts.brain_match.empty() || !facts.brain_map.empty()) {
            write_problem(
                "Kingdoms takes --host or --join ADDRESS alone with --headless-check for the "
                "opening exchange."
            );
            return 2;
        }
        auto folder = facts.folder;
        if (folder.empty()) {
            if (const auto installed = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR"))
                folder = *installed;
        }
        if (folder.empty() || !oa::inspect_kingdoms_install(folder).present) {
            write_problem("Network play needs the full Kingdoms installation.");
            return 1;
        }
        const auto bind = oa::platform::environment_value("OA_KINGDOMS_BIND_ADDRESS");
        const auto error = exchange_lan_setup(
            host,
            std::cout,
            bind.value_or("127.0.0.1"),
            facts.join_address,
            facts.player_name,
            facts.game_name,
            oa::platform::environment_value("OA_KINGDOMS_ADVERTISE_ADDRESS").value_or("")
        );
        if (!error.empty()) {
            write_problem(error);
            return 1;
        }
        return 0;
    }
    Launch launch;
    launch.folder = facts.folder;
    launch.headless = facts.headless;
    launch.skip_intro =
        std::ranges::find(facts.command_words, "--skip-intro") != facts.command_words.end();
    launch.preferences_file = facts.preferences_file;
    launch.mute = std::ranges::find(facts.command_words, "--mute") != facts.command_words.end();
    launch.snapshot = facts.snapshot;
    launch.frame_limit = facts.frame_limit;
    launch.input_events = facts.input_events;
    launch.terrain_map = facts.terrain_map;
    launch.ground = facts.ground;
    launch.match_ticks = facts.match_ticks;
    launch.seed = facts.seed;
    launch.trace_digest = facts.trace_digest;
    launch.give_orders = facts.give_orders;
    launch.match_width = facts.match_width;
    launch.match_height = facts.match_height;
    if (std::ranges::find(facts.command_words, "--play-demo") != facts.command_words.end())
        launch.play_demo = facts.play_demo;
    launch.net_record = facts.net_record;
    launch.mutators = facts.mutators;
    launch.mutator_versions = facts.mutator_versions;
    if (facts.no_mutators)
        launch.no_mutators = true;
    if (facts.user_folder) {
        if (!facts.user_folder->empty())
            launch.user_folder = *facts.user_folder;
    }
    launch.host_player = facts.player_name;
    launch.host_game = facts.game_name;
    launch.host_password = facts.game_password;
    launch.mod_folder = facts.mod_folder;
    launch.mod_file = facts.mod_file;
    launch.check_map_side = check_map_side;
    launch.brain_match = facts.brain_match;
    launch.brain_levels = facts.brain_levels;
    launch.brain_sides = facts.brain_sides;
    launch.brain_map = facts.brain_map;
    if (launch.terrain_map.empty() && !launch.brain_map.empty())
        launch.terrain_map = launch.brain_map;
    launch.interface_language = std::move(interface_language);
    return run_with_extensions(launch, early_online ? &*early_online : nullptr);
}

int start_program(const oa::app::GameStartFacts& facts) {
    // The machine's row of budgets, so a run shows which one it took, and how
    // much of a map's ground it keeps.
    namespace cache = present::terrain_cache;
    std::cerr << "open-annihilation: device budget: "
              << cache::budget_for(cache::host_platform()).name << " (terrain cache "
              << cache::machine_terrain_budget() / cache::square_bytes << " units)\n";
    return start_from_command_line(facts);
}

} // namespace oa::kingdoms::app
