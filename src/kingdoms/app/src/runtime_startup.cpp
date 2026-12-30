// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms start from the command line: the mutators a command names, the
// options this start honours, reading the command into a launch, and running
// it with the extensions the program was started with.

#include "runtime_calls.hpp"
#include "runtime_replay_index.hpp"

#include "oa/kingdoms/app/hook_call.hpp"
#include "oa/app/shell/capture_error.hpp"

#include <optional>

namespace oa::kingdoms::app {

CommandMutators
resolve_command_mutators(const Launch& launch, const std::filesystem::path& packages_folder) {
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
        packages_folder / std::string(oa::data::mutator_library::mutators_folder_name)
    );
    auto run =
        oa::data::mutators::resolve_run_list(launch.mutators, launch.mutator_versions, listing);
    if (!run.error.empty()) {
        out.chosen = std::move(run.chosen);
        out.error = "open-annihilation: --mutator: " + launch.mutators[out.chosen.size()] + ": " +
                    run.error;
        return out;
    }
    const std::string refusal = run.refusal();
    if (!refusal.empty())
        out.error = "open-annihilation: --mutator: " + refusal;
    else
        out.chosen = std::move(run.chosen);
    return out;
}

namespace {

int run_with_extensions(
    const Launch& launch,
    oa::ui::game_switch::GameServices& services,
    const ExtensionList* active_extensions
) {
    try {
        return started(launch, services, active_extensions);
    } catch (const oa::app::CaptureError& error) {
        // The game had started, and the capture says itself what stopped it.
        write_problem(std::string("open-annihilation: ") + error.what());
        return 1;
    } catch (const std::exception& error) {
        std::string message("Kingdoms could not start: ");
        message.append(error.what());
        write_problem(message);
        return 1;
    }
}

} // namespace

int run(const Launch& launch, oa::ui::game_switch::GameServices& services) {
    return run_with_extensions(launch, services, nullptr);
}

namespace {

// [kingdoms-options]
constexpr std::array<std::string_view, 61> kHonouredOptions{
    "--game",
    "--game-dir",
    "--skip-intro",
    "--mute",
    "--first-run",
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
    "--replay-index",
    "--output",
    "--content",
    "--replay-map-pack",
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
    "--base-game",
    "--check-map-side",
    "--brain-match",
    "--brain-levels",
    "--brain-sides",
    "--brain-map",
    "--brain-shadow",
    "--brain-shadow-sections",
    "--brain-shadow-log",
    "--language",
    "--keys",
    "--keys-reset",
    "--capture-video",
    "--check-first-run",
    "--update-channel",
    "--update-feed",
    "--update-key",
    "--update-install-folder",
    "--update-and-quit",
    "--updated-from",
    "--rolled-back-from",
    "--roll-back-reason",
    "--data-dir",
    "--fark",
    "--fark-address",
    "--fark-file",
    "--open",
    "--install-mod",
    "--replay-seek",
};
// [kingdoms-options]

} // namespace

std::span<const std::string_view> honoured_options() noexcept {
    return kHonouredOptions;
}

int start_from_command_line(
    const oa::app::GameStartFacts& facts, oa::ui::game_switch::GameServices& services
) {
    std::string interface_language;
    std::optional<ExtensionList> early_online;
    bool needs_language = false;
    const auto accepts = [&](const std::string& word, bool listed) {
        if (needs_language) {
            if (word.empty())
                return false;
            // A pack read later may supply a language the installation did not ship.
            interface_language = word;
            needs_language = false;
            return true;
        }
        if (word == "--language") {
            needs_language = true;
            return true;
        }
        if (const char* language = ui::language::command_word(word)) {
            interface_language = language;
            return true;
        }
        if (listed)
            return true;
        if (!early_online)
            early_online.emplace(registered_extensions(), true);
        return call_hook_or_raise<&Extension::honours_option>(early_online->table(), word.c_str());
    };
    const auto options = honoured_options();
    const auto refused = oa::app::first_refused_word(facts.command_words, options, accepts);
    if (needs_language) {
        write_problem("Kingdoms takes --language with the language's word.");
        return 2;
    }
    if (!refused.empty()) {
        std::string message("Kingdoms cannot do what ");
        message.append(refused);
        message.append(" asks yet. This start takes only ");
        for (std::size_t index = 0; index < options.size(); ++index) {
            if (index != 0)
                message.append(index + 1 == options.size() ? " and " : ", ");
            message.append(options[index]);
        }
        message.append(".");
        write_problem(message);
        return 2;
    }
    if (const auto refusal = endpoint_refusal(facts.headless); !refusal.empty()) {
        write_problem(refusal);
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
            services,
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
    Launch launch{facts};
    launch.skip_intro = std::ranges::any_of(facts.command_words, [](const auto& word) {
        return word == "--skip-intro" || word == "--open" || word == "--install-mod";
    });
    launch.mute = std::ranges::find(facts.command_words, "--mute") != facts.command_words.end();
    launch.first_run =
        std::ranges::find(facts.command_words, "--first-run") != facts.command_words.end();
    launch.check_first_run =
        std::ranges::find(facts.command_words, "--check-first-run") != facts.command_words.end();
    if (std::ranges::find(facts.command_words, "--play-demo") == facts.command_words.end())
        launch.play_demo.clear();
    if (const std::optional<int> index_exit = prepare_replay_index(launch))
        return *index_exit;
    if (std::ranges::find(facts.command_words, "--replay-seek") != facts.command_words.end()) {
        if (facts.replay_seeks.empty()) {
            write_problem("--replay-seek expects FROM:TO");
            return 2;
        }
        launch.recording_seeks.reserve(facts.replay_seeks.size());
        for (const auto& seek : facts.replay_seeks)
            launch.recording_seeks.push_back(RecordingSeek{seek.from, seek.to});
    }
    launch.check_map_side = check_map_side;
    if (launch.terrain_map.empty() && !launch.brain_map.empty())
        launch.terrain_map = launch.brain_map;
    launch.interface_language = std::move(interface_language);
    return run_with_extensions(launch, services, early_online ? &*early_online : nullptr);
}

int start_program(
    const oa::app::GameStartFacts& facts, oa::ui::game_switch::GameServices& services
) {
    // The machine's row of budgets, so a run shows which one it took, and how
    // much of a map's ground it keeps.
    namespace cache = present::terrain_cache;
    std::cerr << "open-annihilation: device budget: "
              << cache::budget_for(cache::host_platform()).name << " (terrain cache "
              << cache::machine_terrain_budget() / cache::square_bytes << " units)\n";
    return start_from_command_line(facts, services);
}

} // namespace oa::kingdoms::app
