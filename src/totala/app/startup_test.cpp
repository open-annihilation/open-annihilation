// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// oa-game command-line parsing: every option by its name, the flags that
// turn on one member each and the options that take a value, before any an
// extension takes; the trace stream, seed, drawing threads, game directory,
// data folder, window size, frame rate, hardware acceleration, video capture
// and showcase options (arm-first-mission and skirmish-battle), the Game
// files screen's check and its companions, and the options and switches an
// extension takes; last, --help's listing of every option, read as the
// program ends. --version's line is checked before that, and a line that
// carries it is not parsed: the program leaves before any other option runs.
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/app.hpp"
#if __has_include("oa_engine_build.hpp")
#include "oa_engine_build.hpp"
#endif
#include "oa/app/shell/version_line.hpp"
#include "oa/app/extension.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/command_line.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/platform/preferences.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <filesystem>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

const oa::app::ShellExtension kNoExtension{};

oa::app::Options parse(
    const std::vector<const char*>& arguments,
    const oa::app::ShellExtension& extension = kNoExtension
) {
    std::vector<std::string> storage{"open-annihilation"};
    storage.insert(storage.end(), arguments.begin(), arguments.end());
    std::vector<char*> argv;
    for (auto& argument : storage)
        argv.push_back(argument.data());
    return oa::app::parse_options(static_cast<int>(argv.size()), argv.data(), extension);
}

// The message parse_options rejects the arguments with, or "" when it takes them.
std::string rejection(
    const std::vector<const char*>& arguments,
    const oa::app::ShellExtension& extension = kNoExtension
) {
    try {
        (void)parse(arguments, extension);
    } catch (const std::runtime_error& error) {
        return error.what();
    }
    return {};
}

// A test extension: "--extra VALUE" (headless and unattended), "--quiet-extra"
// (no effects) that "--extra" must not follow, and the game's -y switch.
struct TestExtension {
    std::string extra;
    bool quiet = false;
    int switches_taken = 0;
    oa::app::command_line::SwitchHandler switches{};
};

oa::app::ShellExtension test_extension(TestExtension& state) {
    oa::app::ShellExtension table{};
    table.context = &state;
    table.take_option = [](void* context,
                           const char* name,
                           const oa::app::OptionValues& values,
                           uint32_t& effects) {
        auto& self = *static_cast<TestExtension*>(context);
        if (std::string_view(name) == "--extra") {
            self.extra = values.next(values.arguments);
            effects |= oa::app::option_effect::headless_check | oa::app::option_effect::unattended;
            return true;
        }
        if (std::string_view(name) == "--quiet-extra") {
            self.quiet = true;
            effects |= oa::app::option_effect::skip_intro;
            return true;
        }
        return false;
    };
    table.check_options = [](void* context) {
        const auto& self = *static_cast<TestExtension*>(context);
        if (self.quiet && !self.extra.empty())
            throw std::runtime_error("--extra and --quiet-extra are used apart");
    };
    state.switches.context = &state;
    state.switches.take = [](void* context,
                             char letter,
                             const oa::app::command_line::SwitchArguments*,
                             uint32_t* effects) {
        if (letter != 'y')
            return 0;
        ++static_cast<TestExtension*>(context)->switches_taken;
        *effects |= oa::app::command_line::switch_effect_skip_intro;
        return 1;
    };
    table.switch_handler = [](void* context) -> const oa::app::command_line::SwitchHandler* {
        return &static_cast<TestExtension*>(context)->switches;
    };
    table.text = [](void*, oa::app::ExtensionText which) -> const char* {
        return which == oa::app::ExtensionText::register_switch ? "-r is the extension's" : nullptr;
    };
    return table;
}

// --check-renderer-ladder and the failure --render-fault narrows it to.
void renderer_ladder_options() {
    const auto ladder = parse({"--check-renderer-ladder"});
    expect(
        ladder.check_renderer_ladder && ladder.fixed_clock && ladder.unattended &&
            !ladder.render_fault,
        "--check-renderer-ladder is a fixed-clock, unattended run of every case"
    );
    expect(!parse({}).check_renderer_ladder, "no renderer ladder check unasked");
    const std::pair<const char*, oa::app::RenderFaultPoint> points[] = {
        {"create", oa::app::RenderFaultPoint::create},
        {"present", oa::app::RenderFaultPoint::present},
        {"reset", oa::app::RenderFaultPoint::reset},
        {"lost", oa::app::RenderFaultPoint::lost},
        {"stall", oa::app::RenderFaultPoint::stall},
        {"float", oa::app::RenderFaultPoint::float_state},
        {"memory", oa::app::RenderFaultPoint::memory},
        {"card", oa::app::RenderFaultPoint::card},
        {"full-memory", oa::app::RenderFaultPoint::full_memory},
        {"effects", oa::app::RenderFaultPoint::effects},
    };
    for (const auto& [name, point] : points) {
        const auto faulted = parse({"--check-renderer-ladder", "--render-fault", name});
        expect(
            faulted.render_fault && faulted.render_fault->point == point &&
                !faulted.render_fault->frame,
            name
        );
        if (point == oa::app::RenderFaultPoint::create)
            continue;
        const std::string at_frame = std::string(name) + "@120";
        const auto framed = parse({"--check-renderer-ladder", "--render-fault", at_frame.c_str()});
        expect(
            framed.render_fault && framed.render_fault->point == point &&
                framed.render_fault->frame == 120U,
            at_frame.c_str()
        );
    }
    const std::string usage =
        "--render-fault takes create, present, reset, lost, stall, float, memory, card, "
        "full-memory or effects, optionally @FRAME";
    for (const char* refused : {"present@0", "present@x", "present@", "reset@-1", "melt", "@5"})
        expect(rejection({"--check-renderer-ladder", "--render-fault", refused}) == usage, refused);
    expect(
        rejection({"--check-renderer-ladder", "--render-fault"}) ==
            "--render-fault requires a value",
        "--render-fault takes a value"
    );
    expect(
        rejection({"--check-renderer-ladder", "--render-fault", "create@5"}) ==
            "--render-fault create acts at start-up and takes no frame",
        "create takes no frame"
    );
    expect(
        rejection({"--render-fault", "present"}) == "--render-fault needs --check-renderer-ladder",
        "--render-fault without the check is refused"
    );
    expect(
        rejection({"--render-script", "film.oascript", "--check-renderer-ladder"}) ==
            "--render-script cannot be used with --check-renderer-ladder",
        "the director does not run the renderer ladder check"
    );
}

// --check-game-files, its companions and --no-game-files-screen.
void game_files_options() {
    const auto check = parse({"--check-game-files"});
    expect(
        check.check_game_files && check.unattended && check.frame_limit == 30u &&
            check.game_files_route == oa::app::GameFilesRoute::folder &&
            check.game_files_expect == oa::app::GameFilesExpect::main_menu &&
            check.game_files_source.empty() && !check.game_files_free_bytes &&
            !check.game_files_copy_rate && !check.game_files_stop_after &&
            !check.no_game_files_screen,
        "--check-game-files runs the folder route unattended to 30 frames of the main menu"
    );
    expect(
        parse({"--check-game-files", "--frames", "5"}).frame_limit == 5u,
        "--frames sets how long the check stays at the main menu"
    );
    const auto plain = parse({});
    expect(
        !plain.check_game_files && !plain.no_game_files_screen && !plain.unattended,
        "a player's run checks nothing and keeps the Game files screen"
    );
    const std::pair<const char*, oa::app::GameFilesRoute> routes[] = {
        {"folder", oa::app::GameFilesRoute::folder},
        {"demo", oa::app::GameFilesRoute::demo},
        {"copy-yourself", oa::app::GameFilesRoute::copy_yourself},
        {"manage", oa::app::GameFilesRoute::manage},
    };
    for (const auto& [name, route] : routes)
        expect(
            parse({"--check-game-files", "--game-files-route", name}).game_files_route == route,
            name
        );
    const std::pair<const char*, oa::app::GameFilesExpect> expectations[] = {
        {"main-menu", oa::app::GameFilesExpect::main_menu},
        {"stopped-kept", oa::app::GameFilesExpect::stopped_kept},
        {"resumed", oa::app::GameFilesExpect::resumed},
        {"not-a-game", oa::app::GameFilesExpect::not_a_game},
        {"short-space", oa::app::GameFilesExpect::short_space},
        {"next-start", oa::app::GameFilesExpect::next_start},
    };
    for (const auto& [name, expected] : expectations)
        expect(
            parse({"--check-game-files", "--game-files-expect", name}).game_files_expect ==
                expected,
            name
        );
    const auto companions = parse(
        {"--check-game-files",
         "--game-files-source",
         "Total Annihilation.exe",
         "--game-files-free-bytes",
         "0",
         "--game-files-copy-rate",
         "4000000",
         "--game-files-stop-after",
         "8000000"}
    );
    expect(
        companions.game_files_source == "Total Annihilation.exe" &&
            companions.game_files_free_bytes == 0u &&
            companions.game_files_copy_rate == 4'000'000u &&
            companions.game_files_stop_after == 8'000'000u,
        "the companions take their values, no free space among them"
    );
    expect(
        parse({"--check-game-files", "--game-files-free-bytes", "18446744073709551615"})
                .game_files_free_bytes == 18'446'744'073'709'551'615u,
        "the free space takes any 64-bit count"
    );
    expect(
        rejection({"--check-game-files", "--game-files-route", "cloud"}) ==
            "--game-files-route takes folder, demo, copy-yourself or manage",
        "an unknown route is refused"
    );
    expect(
        rejection({"--check-game-files", "--game-files-expect", "menu"}) ==
            "--game-files-expect takes main-menu, stopped-kept, resumed, not-a-game, "
            "short-space or next-start",
        "an unknown expectation is refused"
    );
    for (const char* refused : {"-1", "lots", "18446744073709551616", "12 "})
        expect(
            rejection({"--check-game-files", "--game-files-free-bytes", refused}) ==
                "--game-files-free-bytes expects a whole number of bytes",
            refused
        );
    for (const char* option : {"--game-files-copy-rate", "--game-files-stop-after"})
        expect(
            rejection({"--check-game-files", option, "0"}) ==
                std::string(option) + " expects a whole number of bytes above 0",
            option
        );
    expect(
        rejection({"--check-game-files", "--game-files-source"}) ==
            "--game-files-source requires a value",
        "--game-files-source takes a value"
    );
    const std::vector<std::vector<const char*>> lone_companions = {
        {"--game-files-route", "demo"},
        {"--game-files-expect", "resumed"},
        {"--game-files-source", "folder"},
        {"--game-files-free-bytes", "5"},
        {"--game-files-copy-rate", "5"},
        {"--game-files-stop-after", "5"},
    };
    for (const auto& arguments : lone_companions)
        expect(
            rejection(arguments) == std::string(arguments[0]) + " needs --check-game-files",
            arguments[0]
        );
    const std::vector<std::pair<std::vector<const char*>, const char*>> conflicts = {
        {{"--game-dir", "/games/ta"}, "--game-dir"},
        {{"--choose-game-dir"}, "--choose-game-dir"},
        {{"--archive", "totala1.hpi"}, "--archive"},
        {{"--no-game-files-screen"}, "--no-game-files-screen"},
        {{"--headless-check"}, "--headless-check"},
        {{"--render-script", "film.oascript"}, "--render-script"},
        {{"--generate-script", "game.tad"}, "--generate-script"},
        {{"--replay-index", "game.tad", "--output", "game.json"}, "--replay-index"},
        {{"--capture-video", "check.mp4"}, "--capture-video"},
        {{"--showcase", "arm-first-mission"}, "--showcase"},
        {{"--benchmark", "10"}, "--benchmark"},
        {{"--bench", "low.bench"}, "--bench"},
        {{"--check-touch-controls"}, "--check-touch-controls"},
        {{"--check-pad-controls"}, "--check-pad-controls"},
        {{"--check-engine-settings"}, "--check-engine-settings"},
        {{"--check-registered-kit"}, "--check-registered-kit"},
        {{"--check-brain-lab"}, "--check-brain-lab"},
        {{"--check-kit-gallery"}, "--check-kit-gallery"},
        {{"--check-mod-switch"}, "--check-mod-switch"},
        {{"--check-navigation"}, "--check-navigation"},
        {{"--check-render-tiers"}, "--check-render-tiers"},
        {{"--check-unit-language", "fr"}, "--check-unit-language"},
        {{"--check-director-view"}, "--check-director-view"},
        {{"--check-photo"}, "--check-photo"},
    };
    for (const auto& [arguments, named] : conflicts) {
        std::vector<const char*> line{"--check-game-files"};
        line.insert(line.end(), arguments.begin(), arguments.end());
        expect(
            rejection(line) == std::string("--check-game-files cannot be used with ") + named, named
        );
    }
    TestExtension state;
    const auto extension = test_extension(state);
    expect(
        rejection({"--check-game-files", "--extra", "x"}, extension) ==
            "--check-game-files cannot be used with --headless-check",
        "an extension's headless run is refused as a headless check"
    );
    const auto notice = parse({"--no-game-files-screen", "--game-dir", "/games/ta"});
    expect(
        notice.no_game_files_screen && !notice.check_game_files && !notice.unattended &&
            notice.game_dir == "/games/ta",
        "--no-game-files-screen is the player's own switch"
    );
}

// An option that takes no value and only turns on one member of Options,
// and the options it needs beside it to be taken.
struct FlagCase {
    const char* name{};
    bool oa::app::Options::* member{};
    std::vector<const char*> beside;
};

// The options a headless skirmish drawn frame by frame needs.
const std::vector<const char*>& frame_rate_run() {
    static const std::vector<const char*> line{
        "--headless-check", "--match-ticks", "60", "--frame-rate", "30"
    };
    return line;
}

// Every option that takes no value and only turns on one member.
const std::vector<FlagCase>& flag_cases() {
    using oa::app::Options;
    static const std::vector<FlagCase> cases{
        {"--choose-game-dir", &Options::choose_game_dir, {}},
        {"--base-game", &Options::base_game, {}},
        {"--no-mutators", &Options::no_mutators, {}},
        {"--print-profile", &Options::print_profile, {"--game-dir", "ta"}},
        {"--accept-unimplemented-hacks",
         &Options::accept_unimplemented_hacks,
         {"--game-dir", "ta"}},
        {"--force-capable", &Options::force_capable, {"--check-render-tiers"}},
        {"--native-density", &Options::native_density, {}},
        {"--scroll-camera", &Options::scroll_camera, frame_rate_run()},
        {"--march", &Options::march, frame_rate_run()},
        {"--follow", &Options::follow, frame_rate_run()},
        {"--past-outcome", &Options::campaign_past_outcome, {}},
        {"--busy-combat", &Options::busy_combat, {"--combat", "4"}},
        {"--give-orders", &Options::give_orders, {}},
        {"--reclaim-check", &Options::reclaim_check, {}},
        {"--skip-intro", &Options::skip_intro, {}},
        {"--first-run", &Options::first_run, {}},
        {"--headless-check", &Options::headless_check, {}},
        {"--benchmark-check",
         &Options::benchmark_check,
         {"--benchmark-suite", "quick", "--benchmark-out", "quick.json"}},
        {"--benchmark-offscreen",
         &Options::benchmark_offscreen,
         {"--benchmark-suite", "quick", "--benchmark-out", "quick.json"}},
        {"--bench-offscreen", &Options::bench_offscreen, {"--bench", "view.bench"}},
        {"--brain-turn-times",
         &Options::brain_turn_times,
         {"--headless-check", "--match-ticks", "60", "--brain-record", "records.txt"}},
        {"--mute", &Options::mute, {}},
        {"--check-match-dialogs", &Options::check_match_dialogs, {}},
        {"--check-match-menu-presses", &Options::check_match_menu_presses, {}},
        {"--check-load-save", &Options::check_load_save, {}},
        {"--check-frontend-controls", &Options::check_frontend_controls, {}},
        {"--check-scroll-bars", &Options::check_scroll_bars, {}},
        {"--check-engine-settings", &Options::check_engine_settings, {}},
        {"--check-registered-kit", &Options::check_registered_kit, {}},
        {"--check-brain-lab", &Options::check_brain_lab, {}},
        {"--check-kit-gallery", &Options::check_kit_gallery, {}},
        {"--check-user-folder", &Options::check_user_folder, {}},
        {"--check-mod-switch", &Options::check_mod_switch, {}},
        {"--check-map-packs", &Options::check_map_packs, {}},
        {"--check-map-browser", &Options::check_map_browser, {}},
        {"--check-key-editor", &Options::check_key_editor, {}},
        {"--check-replay-viewer", &Options::check_replay_viewer, {}},
        {"--check-key-capture", &Options::check_key_capture, {}},
        {"--check-key-share", &Options::check_key_share, {}},
        {"--check-key-views", &Options::check_key_views, {}},
        {"--check-keys-overlay", &Options::check_keys_overlay, {}},
        {"--check-build-cards", &Options::check_build_cards, {}},
        {"--check-selection-keys", &Options::check_selection_keys, {}},
        {"--check-mutator-button", &Options::check_mutator_button, {}},
        {"--check-mutator-room", &Options::check_mutator_room, {}},
        {"--check-brain-room", &Options::check_brain_room, {}},
        {"--check-mutator-picker", &Options::check_mutator_picker, {}},
        {"--check-brain-picker", &Options::check_brain_picker, {}},
        {"--check-brain-seat-buttons", &Options::check_brain_seat_buttons, {}},
        {"--check-brain-campaign", &Options::check_brain_campaign, {}},
        {"--check-mutator-prompts", &Options::check_mutator_prompts, {}},
        {"--check-map-pack-lists", &Options::check_map_pack_lists, {}},
        {"--check-mod-map-settings", &Options::check_mod_map_settings, {}},
        {"--check-map-side", &Options::check_map_side, {}},
        {"--check-largest-map", &Options::check_largest_map, {}},
        {"--check-mod-warning", &Options::check_mod_warning, {}},
        {"--check-mod-install", &Options::check_mod_install, {}},
        {"--check-language-install", &Options::check_language_install, {}},
        {"--check-shader-install", &Options::check_shader_install, {}},
        {"--check-challenge", &Options::check_challenge, {}},
        {"--check-registries", &Options::check_registries, {}},
        {"--check-library", &Options::check_library, {}},
        {"--check-library-install", &Options::check_library_install, {}},
        {"--check-library-map-previews", &Options::check_library_map_previews, {}},
        {"--check-library-content", &Options::check_library_content, {}},
        {"--check-library-update-question", &Options::check_library_update_question, {}},
        {"--check-library-replays", &Options::check_library_replays, {}},
        {"--check-replay-import", &Options::check_replay_import, {}},
        {"--check-replays-content", &Options::check_replays_content, {}},
        {"--check-replays-core-prime", &Options::check_replays_core_prime, {}},
        {"--check-renderer-ladder", &Options::check_renderer_ladder, {}},
        {"--check-renderer-proof", &Options::check_renderer_proof, {}},
        {"--check-live-renderer", &Options::check_live_renderer, {}},
        {"--experimental-3d", &Options::experimental_3d, {}},
        {"--prototype-root-prefix", &Options::prototype_root_prefix, {}},
        {"--check-briefing-narration", &Options::check_briefing_narration, {}},
        {"--check-match-layers", &Options::check_match_layers, {}},
        {"--check-render-tiers", &Options::check_render_tiers, {}},
        {"--check-match-orders", &Options::check_match_orders, {}},
        {"--check-side-orders", &Options::check_side_orders, {}},
        {"--check-skirmish-sides", &Options::check_skirmish_sides, {}},
        {"--check-mod-limits", &Options::check_mod_limits, {}},
        {"--check-factory-orders", &Options::check_factory_orders, {}},
        {"--check-factory-departure", &Options::check_factory_departure, {}},
        {"--check-unit-speech", &Options::check_unit_speech, {}},
        {"--check-mutator-layer", &Options::check_mutator_layer, {}},
        {"--check-mutator-verdicts", &Options::check_mutator_verdicts, {}},
        {"--check-mutator-dry-run", &Options::check_mutator_dry_run, {}},
        {"--check-replay-loadout", &Options::check_replay_loadout, {}},
        {"--check-side-data-per-match", &Options::check_side_data_per_match, {}},
        {"--check-gadget-art-per-match", &Options::check_gadget_art_per_match, {}},
        {"--check-picture-frames", &Options::check_picture_frames, {}},
        {"--check-build-page-fallback", &Options::check_build_page_fallback, {}},
        {"--check-download-builds", &Options::check_download_builds, {}},
        {"--check-stockpile-builds", &Options::check_stockpile_builds, {}},
        {"--check-unit-page-memory", &Options::check_unit_page_memory, {}},
        {"--check-side-column", &Options::check_side_column, {}},
        {"--check-match-bars", &Options::check_match_bars, {}},
        {"--check-key-latches", &Options::check_key_latches, {}},
        {"--check-typed-lines", &Options::check_typed_lines, {}},
        {"--check-hardware-cursor", &Options::check_hardware_cursor, {}},
        {"--check-hold-confirm", &Options::check_hold_confirm, {}},
        {"--check-order-wheel", &Options::check_order_wheel, {}},
        {"--check-away-pause", &Options::check_away_pause, {}},
        {"--check-kill-board", &Options::check_kill_board, {}},
        {"--check-paused-save", &Options::check_paused_save, {}},
        {"--check-saved-brains", &Options::check_saved_brains, {}},
        {"--check-simulation-hash", &Options::check_simulation_hash, {}},
        {"--check-game-restart", &Options::check_game_restart, {}},
        {"--check-game-switch", &Options::check_game_switch, {}},
        {"--check-enhanced-mode", &Options::check_enhanced_mode, {}},
        {"--check-enhanced-room", &Options::check_enhanced_room, {}},
        {"--check-guest-mutators", &Options::check_guest_mutators, {}},
        {"--check-enhanced-skirmish", &Options::check_enhanced_skirmish, {}},
        {"--presence-without-enhanced-mode", &Options::presence_without_enhanced_mode, {}},
        {"--check-zoom-memory", &Options::check_zoom_memory, {}},
        {"--check-language-switch", &Options::check_language_switch, {}},
        {"--check-language-registry", &Options::check_language_registry, {}},
        {"--check-language-notice", &Options::check_language_notice, {}},
        {"--check-first-run", &Options::check_first_run, {}},
        {"--check-setup-window", &Options::check_setup_window, {}},
        {"--check-window-place", &Options::check_window_place, {}},
        {"--check-progress", &Options::check_progress, {}},
        {"--check-engine-feed", &Options::check_engine_feed, {}},
        {"--check-update-offer", &Options::check_update_offer, {}},
        {"--check-update-download", &Options::check_update_download, {}},
        {"--check-update-roll-back", &Options::check_update_roll_back, {}},
        {"--update-and-quit",
         &Options::update_and_quit,
         {"--update-feed", "http://127.0.0.1:9/v1/engine/stable.json"}},
        {"--check-icloud-wait", &Options::check_icloud_wait, {}},
        {"--check-text-fit", &Options::check_text_fit, {}},
        {"--check-folder-chooser", &Options::check_folder_chooser, {}},
        {"--check-patrol-reclaim", &Options::check_patrol_reclaim, {}},
        {"--check-reclaim-cursor", &Options::check_reclaim_cursor, {}},
        {"--check-wreck-pick", &Options::check_wreck_pick, {}},
        {"--check-map-feature-sight", &Options::check_map_feature_sight, {}},
        {"--check-underwater-features", &Options::check_underwater_features, {}},
        {"--check-click-snap", &Options::check_click_snap, {}},
        {"--check-player-mute", &Options::check_player_mute, {}},
        {"--check-build-past-edge", &Options::check_build_past_edge, {}},
        {"--check-build-preview", &Options::check_build_preview, {}},
        {"--check-dialog-backdrop", &Options::check_dialog_backdrop, {}},
        {"--check-share-dialog-size", &Options::check_share_dialog_size, {}},
        {"--check-pointer-interfaces", &Options::check_pointer_interfaces, {}},
        {"--check-key-timing", &Options::check_key_timing, {}},
        {"--check-pointer-keys", &Options::check_pointer_keys, {}},
        {"--check-megamap-clicks", &Options::check_megamap_clicks, {}},
        {"--check-single-player-offers", &Options::check_single_player_offers, {}},
        {"--check-radar-orders", &Options::check_radar_orders, {}},
        {"--check-touch-controls", &Options::check_touch_controls, {}},
        {"--check-pad-controls", &Options::check_pad_controls, {}},
        {"--check-running-while-inactive", &Options::check_running_while_inactive, {}},
        {"--touch-controls", &Options::touch_controls, {}},
        {"--check-game-files", &Options::check_game_files, {}},
        {"--no-game-files-screen", &Options::no_game_files_screen, {}},
        {"--check-multiplayer-menu", &Options::check_multiplayer_menu, {}},
        {"--check-director-view", &Options::check_director_view, {}},
        {"--check-director-render", &Options::check_director_render, {}},
        {"--check-interpolation", &Options::check_interpolation, {}},
        {"--check-unit-playout", &Options::check_unit_playout, {}},
        {"--trace-input", &Options::trace_input, {}},
        {"--keys-reset", &Options::keys_reset, {}},
        {"--debug-order-lines", &Options::debug_order_lines, {}},
    };
    return cases;
}

// An option that takes a value, a value it takes, and the options it needs
// beside it to be taken.
struct ValueCase {
    const char* name{};
    const char* value{};
    std::vector<const char*> beside;
};

// Every option that takes a value.
const std::vector<ValueCase>& value_cases() {
    static const std::vector<ValueCase> cases{
        {"--game-dir", "ta", {}},
        {"--game", "totala", {}},
        {"--content", "totala", {}},
        {"--archive", "totala1.hpi", {}},
        {"--mod", "mods/x/oamod.yaml", {}},
        {"--mutator", "ridge-swift:factor=4", {}},
        {"--keys", "ridge-grid", {}},
        {"--mod-dir", "mods/x", {}},
        {"--snapshot", "frame.ppm", {}},
        {"--terrain", "Sea Dragon Spine", {}},
        {"--input-events", "steps.json", {}},
        {"--preferences-file", "p.conf", {}},
        {"--data-dir", "data", {}},
        {"--user-folder", "own", {}},
        {"--core-prime-api", "http://127.0.0.1:9", {}},
        {"--log-dir", "logs", {}},
        {"--open", "a.oamod", {}},
        {"--install-mod", "a.oamod", {}},
        {"--frames", "10", {}},
        {"--language", "Pseudo", {}},
        {"--benchmark", "10", {}},
        {"--enhanced-revision", "1", {}},
        {"--enhanced-features", "capacity", {}},
        {"--battle-benchmark", "report.json", {}},
        {"--benchmark-suite", "quick", {"--benchmark-out", "quick.json"}},
        {"--benchmark-out", "quick.json", {"--benchmark-suite", "quick"}},
        {"--benchmark-runs", "3", {"--benchmark-suite", "quick", "--benchmark-out", "quick.json"}},
        {"--benchmark-resolution",
         "1280x720",
         {"--benchmark-suite", "quick", "--benchmark-out", "quick.json"}},
        {"--benchmark-shots",
         "shots",
         {"--benchmark-suite", "quick", "--benchmark-out", "quick.json"}},
        {"--bench-shot", "shot.png", {"--bench", "view.bench"}},
        {"--benchmark-units", "128", {"--battle-benchmark", "report.json"}},
        {"--benchmark-warmup", "30", {"--battle-benchmark", "report.json"}},
        {"--benchmark-scenario", "idle", {"--battle-benchmark", "report.json"}},
        {"--benchmark-map", "Coast To Coast", {"--battle-benchmark", "report.json"}},
        {"--benchmark-crossing",
         "bridge=10,0,10,20",
         {"--battle-benchmark",
          "report.json",
          "--benchmark-scenario",
          "stage",
          "--stage",
          "s.stage"}},
        {"--bench", "low.bench", {}},
        {"--max-fps", "60", {}},
        {"--display-modes", "none", {"--headless-check"}},
        {"--frame-rate", "30", {"--headless-check", "--match-ticks", "60"}},
        {"--frame-log", "run.frames", frame_rate_run()},
        {"--frame-clock", "0", frame_rate_run()},
        {"--resolution", "640x480", {}},
        {"--draw-threads", "2", {}},
        {"--match-ticks", "60", {}},
        {"--campaign", "Arm Campaign", {"--mission", "0"}},
        {"--mission", "0", {"--campaign", "Arm Campaign"}},
        {"--restart-at", "30", {"--campaign", "Arm Campaign", "--mission", "0"}},
        {"--combat", "4", {}},
        {"--stage", "s.stage", {"--headless-check", "--match-ticks", "60"}},
        {"--weapon-fire-check", "WIDE", {"--headless-check", "--match-ticks", "60"}},
        {"--save-after", "30", {}},
        {"--save-file", "a.sav", {}},
        {"--load", "a.sav", {}},
        {"--zoom", "2", {}},
        {"--camera", "10,20", {}},
        {"--seed", "5", {}},
        {"--brain-match",
         "builtin,builtin",
         {"--headless-check", "--match-ticks", "60", "--brain-map", "Ashap Plateau"}},
        {"--brain-levels",
         "easy,hard",
         {"--headless-check",
          "--match-ticks",
          "60",
          "--brain-match",
          "builtin,builtin",
          "--brain-map",
          "Ashap Plateau"}},
        {"--brain-sides",
         "1,0",
         {"--headless-check",
          "--match-ticks",
          "60",
          "--brain-match",
          "builtin,builtin",
          "--brain-map",
          "Ashap Plateau"}},
        {"--brain-map",
         "Ashap Plateau",
         {"--headless-check", "--match-ticks", "60", "--brain-match", "builtin,builtin"}},
        {"--brain-match-millis",
         "10000",
         {"--headless-check",
          "--match-ticks",
          "60",
          "--brain-match",
          "builtin,builtin",
          "--brain-map",
          "Ashap Plateau"}},
        {"--world-shots",
         "shots",
         {"--headless-check",
          "--match-ticks",
          "60",
          "--brain-match",
          "builtin,builtin",
          "--brain-map",
          "Ashap Plateau"}},
        {"--world-shot-ticks",
         "18000",
         {"--headless-check",
          "--match-ticks",
          "60",
          "--brain-match",
          "builtin,builtin",
          "--brain-map",
          "Ashap Plateau",
          "--world-shots",
          "shots"}},
        {"--world-shot-scale",
         "4",
         {"--headless-check",
          "--match-ticks",
          "60",
          "--brain-match",
          "builtin,builtin",
          "--brain-map",
          "Ashap Plateau",
          "--world-shots",
          "shots"}},
        {"--brain-lab", "lab.yaml", {}},
        {"--brain-record", "records.txt", {"--headless-check", "--match-ticks", "60"}},
        {"--order-log", "orders.jsonl", {"--headless-check", "--match-ticks", "60"}},
        {"--brain-shadow", "steady-commander", {}},
        {"--brain-shadow-log", "shadow-logs", {"--brain-shadow", "steady-commander"}},
        {"--brain-shadow-sections", "build,attack", {"--brain-shadow", "steady-commander"}},
        {"--brain-trace", "log.txt", {"--headless-check", "--match-ticks", "60"}},
        {"--minimap-movie", "movie.png", {"--headless-check"}},
        {"--minimap-track", "track.jsonl", {"--headless-check"}},
        {"--minimap-movie-speed", "2.5", {"--headless-check", "--minimap-movie", "movie.png"}},
        {"--minimap-movie-fps", "12", {"--headless-check", "--minimap-movie", "movie.png"}},
        {"--minimap-movie-scale", "3", {"--headless-check", "--minimap-track", "track.jsonl"}},
        {"--render-fault", "present", {"--check-renderer-ladder"}},
        {"--check-unit-pages", "whole:ARMCOM", {}},
        {"--check-key-table", "table.tsv", {}},
        {"--check-render-corpus", "digests.tsv", {}},
        {"--check-unit-language", "fr", {}},
        {"--check-language", "uk", {"--check-text-fit"}},
        {"--game-files-route", "demo", {"--check-game-files"}},
        {"--game-files-expect", "resumed", {"--check-game-files"}},
        {"--game-files-source", "folder", {"--check-game-files"}},
        {"--game-files-free-bytes", "5", {"--check-game-files"}},
        {"--game-files-copy-rate", "5", {"--check-game-files"}},
        {"--game-files-stop-after", "5", {"--check-game-files"}},
        {"--check-content-copy", "docs", {}},
        {"--check-installer", "setup.bin", {}},
        {"--generate-script", "game.rec", {}},
        {"--replay-index", "game.rec", {"--output", "game.json"}},
        {"--replay-map-pack", "kept", {"--replay-index", "game.rec", "--output", "game.json"}},
        {"--check-library-replay", "default/game.oademo", {}},
        {"--render-script", "game.oascript", {}},
        {"--output", "out", {"--render-script", "game.oascript"}},
        {"--chunks", "1", {"--render-script", "game.oascript"}},
        {"--stills", "1", {"--render-script", "game.oascript"}},
        {"--frame-times", "times.txt", {"--render-script", "game.oascript"}},
        {"--trace-lookups", "lookups.txt", {}},
        {"--trace-digest", "run.trace", {}},
        {"--trace-units", "run.units", {"--trace-digest", "run.trace"}},
        {"--capture-video", "game.mp4", {}},
        {"--showcase", "arm-first-mission", {}},
        {"--showcase-seconds", "150", {"--showcase", "skirmish-battle", "--stage", "battle.stage"}},
        {"--showcase-tour",
         "tour.txt",
         {"--showcase", "skirmish-battle", "--stage", "battle.stage"}},
        {"--update-feed", "http://127.0.0.1:9/v1/engine/stable.json", {}},
        {"--update-key",
         "test-key=ed25519:11qYAYKxCrfVS/7TyWQHOg7hcvPapiMlrwIaaPcHURo=",
         {"--update-feed", "http://127.0.0.1:9/v1/engine/stable.json"}},
        {"--update-channel", "testing", {}},
        {"--updated-from", "0.8.7", {}},
        {"--rolled-back-from", "0.8.4", {"--roll-back-reason", "player"}},
        {"--roll-back-reason", "failed-starts", {"--rolled-back-from", "0.8.4"}},
        {"--roll-back-case", "guard", {"--check-update-roll-back"}},
        {"--update-install-folder",
         "install",
         {"--update-feed", "http://127.0.0.1:9/v1/engine/stable.json"}},
        {"--update-download-case", "resume", {"--check-update-download"}},
    };
    return cases;
}

// The other options: --check-navigation and --check-photo, which take a
// group's name when one follows them, and the renderer flags, which must
// agree.
constexpr const char* kOtherOptions[] = {
    "--enhanced-mode",
    "--no-enhanced-mode",
    "--version",
    "--check-navigation",
    "--check-photo",
    "--renderer",
    "--hardware-acceleration",
    "--no-hardware-acceleration",
};

// An extension that takes every option it is offered, as a flag, and
// counts them.
oa::app::ShellExtension greedy_extension(int& offered) {
    oa::app::ShellExtension table{};
    table.context = &offered;
    table.take_option = [](void* context, const char*, const oa::app::OptionValues&, uint32_t&) {
        ++*static_cast<int*>(context);
        return true;
    };
    return table;
}

// Every option by its name: one that only turns on its member turns on that
// member, and one that takes a value takes one and refuses to go without.
// The engine reads its own options first: an extension is offered none of
// them, nor a value one of them takes.
void options_by_name() {
    int offered = 0;
    const auto greedy = greedy_extension(offered);
    for (const auto& [name, member, beside] : flag_cases()) {
        auto line = beside;
        line.push_back(name);
        const std::string refused = rejection(line);
        expect(refused.empty(), (std::string(name) + " is taken: " + refused).c_str());
        if (!refused.empty())
            continue;
        expect(parse(line).*member, (std::string(name) + " turns on its member").c_str());
        // OA_DEBUG_ORDER_LINES turns on the order lines without the flag.
        if (member != &oa::app::Options::debug_order_lines)
            expect(!(parse(beside).*member), (std::string(name) + " is off without it").c_str());
        expect(rejection(line, greedy).empty(), name);
    }
    for (const auto& [name, value, beside] : value_cases()) {
        auto line = beside;
        line.push_back(name);
        line.push_back(value);
        const std::string refused = rejection(line);
        expect(
            refused.empty(), (std::string(name) + " " + value + " is taken: " + refused).c_str()
        );
        expect(
            rejection({name}) == std::string(name) + " requires a value",
            (std::string(name) + " requires a value").c_str()
        );
        expect(rejection(line, greedy).empty(), name);
    }
    expect(
        rejection({"--check-navigation", "zoom", "--hardware-acceleration=full"}, greedy).empty() &&
            rejection({"--hardware-acceleration", "--no-hardware-acceleration"}, greedy) ==
                "--hardware-acceleration and --no-hardware-acceleration cannot be used together",
        "the other options are the engine's"
    );
    expect(parse({}).game.empty(), "no --game leaves the game unnamed");
    expect(parse({"--game", "totala"}).game == "totala", "--game totala names this game");
    expect(
        parse({"--game", "another"}).game == "another",
        "--game keeps any word for main() to check against the games the build holds"
    );
    expect(rejection({"--game"}) == "--game requires a value", "--game needs a word");
    expect(parse({}).command_words.empty(), "no options give no command words");
    expect(
        parse({"--game", "another", "--game-dir", "ta", "--skip-intro", "--mute"}).command_words ==
            std::vector<std::string>{"--game", "--game-dir", "--skip-intro", "--mute"},
        "the command words are the options given, in order, without their values"
    );
    expect(
        parse({"--seed", "7", "--match-ticks", "300", "--headless-check"}).command_words ==
            std::vector<std::string>{"--seed", "--match-ticks", "--headless-check"},
        "a match's options are command words too"
    );
    expect(
        parse({"--language", "Pseudo"}).command_words ==
            std::vector<std::string>{"--language", "Pseudo"},
        "--language keeps its word for the game to read"
    );
    expect(offered == 0, "an extension is offered none of the engine's options");
    expect(
        rejection({"--extension-only", "--mute"}, greedy).empty() && offered == 1,
        "an extension is offered an option the engine does not take"
    );
    // An option's value is taken as given, even when it looks like an option.
    const auto named_like_an_option = parse({"--campaign", "--mute", "--mission", "0"});
    expect(
        named_like_an_option.campaign == "--mute" && !named_like_an_option.mute,
        "a value is not read as an option"
    );
    // A file to open is a bare argument; one that starts with -- is an option.
    expect(
        rejection({"--a.oamod"}) == "unknown option: --a.oamod",
        "an argument that starts with -- is an option, whatever its extension"
    );
}

/// Checks the optional duration and camera file of a staged battle showcase.
void showcase_tour_options() {
    const std::vector<const char*> staged{
        "--showcase", "skirmish-battle", "--stage", "battle.stage"
    };
    const auto with = [&](const std::vector<const char*>& extra) {
        auto arguments = staged;
        arguments.insert(arguments.end(), extra.begin(), extra.end());
        return parse(arguments);
    };
    const auto plain = parse({});
    const auto defaults = parse(staged);
    expect(
        !plain.showcase_seconds && plain.showcase_tour.empty() && !defaults.showcase_seconds &&
            defaults.showcase_tour.empty() && !defaults.fixed_clock,
        "a normal launch and a staged battle leave duration and camera tour unspecified"
    );
    const char* tour_path = "tour camera/橋.txt";
    const auto chosen = parse(
        {"--showcase-tour",
         tour_path,
         "--showcase-seconds",
         "150",
         "--capture-video",
         "battle.mp4",
         "--stage",
         "battle.stage",
         "--showcase",
         "skirmish-battle"}
    );
    expect(
        chosen.showcase_seconds == 150u &&
            chosen.showcase_tour == oa::app::path_from_utf8(tour_path) &&
            chosen.capture_video == oa::app::path_from_utf8("battle.mp4") &&
            chosen.stage_file == defaults.stage_file && chosen.showcase == defaults.showcase &&
            chosen.unattended && !chosen.fixed_clock && !chosen.headless_check &&
            !chosen.match_ticks,
        "duration and an opaque UTF-8 tour path accompany a captured normal staged battle"
    );
    const auto tour_only = with({"--showcase-tour", tour_path});
    expect(
        tour_only.showcase_tour == chosen.showcase_tour && !tour_only.showcase_seconds,
        "a camera tour does not require an explicit duration"
    );
    for (const auto& [text, seconds] :
         std::vector<std::pair<const char*, uint32_t>>{{"1", 1}, {"600", 600}}) {
        const auto bounded = with({"--showcase-seconds", text});
        expect(
            bounded.showcase_seconds == seconds && bounded.showcase_tour.empty() &&
                !bounded.fixed_clock,
            "the staged duration accepts both whole-second limits without requiring a tour"
        );
    }
    for (const char* seconds : {"0", "601", "-1", "+1", "1.5", "60x", "4294967296"}) {
        auto arguments = staged;
        arguments.insert(arguments.end(), {"--showcase-seconds", seconds});
        expect(
            rejection(arguments) == "--showcase-seconds expects whole seconds from 1 through 600",
            "a staged duration rejects zero, out-of-range and non-whole values"
        );
    }
    const std::vector<std::vector<const char*>> companions{
        {},
        {"--showcase", "skirmish-battle"},
        {"--showcase", "arm-first-mission"},
        {"--showcase", "base-construction"},
        {"--match-ticks", "60", "--stage", "battle.stage"},
        {"--headless-check", "--match-ticks", "60", "--stage", "battle.stage"},
        {"--bench", "low.bench"},
    };
    for (const auto& option : std::vector<std::vector<const char*>>{
             {"--showcase-seconds", "150"}, {"--showcase-tour", tour_path}
         }) {
        for (const auto& companion : companions) {
            auto arguments = companion;
            arguments.insert(arguments.end(), option.begin(), option.end());
            expect(
                rejection(arguments) ==
                    "--showcase-seconds and --showcase-tour need --showcase skirmish-battle "
                    "--stage in the normal game window",
                "duration and tour options require the explicit normal staged battle showcase"
            );
        }
        for (const auto& conflict : std::vector<std::vector<const char*>>{
                 {"--headless-check"},
                 {"--check-navigation"},
                 {"--check-engine-feed"},
                 {"--bench", "low.bench"},
                 {"--print-profile"},
                 {"--check-content-copy", "copy"},
                 {"--check-installer", "installer"},
             }) {
            auto arguments = staged;
            arguments.insert(arguments.end(), option.begin(), option.end());
            arguments.insert(arguments.end(), conflict.begin(), conflict.end());
            expect(
                !rejection(arguments).empty(),
                "duration and tour options refuse checks and other application run modes"
            );
        }
    }
}

/// Keeps the root-prefix request independent of renderer and new-game choices.
void prototype_root_prefix_options() {
    const auto plain = parse({});
    const auto requested = parse({"--prototype-root-prefix"});
    expect(!plain.prototype_root_prefix, "root-prefix rendering stays unrequested by default");
    expect(requested.prototype_root_prefix, "the root-prefix flag requests its prototype");
    expect(
        requested.hardware_acceleration == plain.hardware_acceleration &&
            requested.enhanced_mode == plain.enhanced_mode &&
            requested.enhanced_revision == plain.enhanced_revision &&
            requested.experimental_3d == plain.experimental_3d,
        "the root-prefix request leaves renderer, camera and game-rule choices unchanged"
    );
    expect(
        requested.headless_check == plain.headless_check &&
            requested.fixed_clock == plain.fixed_clock &&
            requested.unattended == plain.unattended && requested.skip_intro == plain.skip_intro,
        "the root-prefix request keeps the ordinary launch"
    );
    const auto disabled =
        parse({"--prototype-root-prefix", "--hardware-acceleration=off", "--no-enhanced-mode"});
    expect(
        disabled.prototype_root_prefix &&
            disabled.hardware_acceleration == oa::ui::engine_settings::HardwareAcceleration::off &&
            disabled.enhanced_mode == false && !disabled.enhanced_revision,
        "an unqualified renderer or game mode does not change the prototype request"
    );
    const auto enabled = parse(
        {"--prototype-root-prefix", "--hardware-acceleration=full", "--enhanced-revision", "1"}
    );
    expect(
        enabled.prototype_root_prefix &&
            enabled.hardware_acceleration == oa::ui::engine_settings::HardwareAcceleration::full &&
            enabled.enhanced_mode == true && enabled.enhanced_revision == 1u,
        "the prototype request accompanies separately selected Full and Enhanced Mode"
    );
}

/// An extension that accepts the battle-room flags, so the engine can refuse
/// a feature list beside them. --join and --net-loopback-check take a value.
oa::app::ShellExtension battle_room_flags() {
    oa::app::ShellExtension table{};
    table.take_option =
        [](void*, const char* name, const oa::app::OptionValues& values, uint32_t&) {
            const std::string_view option(name);
            if (option == "--host")
                return true;
            if (option == "--join" || option == "--net-loopback-check") {
                (void)values.next(values.arguments);
                return true;
            }
            return false;
        };
    return table;
}

/// The feature names a refusal lists, in the table's order.
std::string known_feature_names() {
    std::string names;
    for (const auto& row : oa::data::enhanced_mode::feature_table()) {
        if (!names.empty())
            names += ", ";
        names.append(row.name);
    }
    return names;
}

/// --enhanced-revision and --enhanced-features choose a skirmish's set.
/// A battle room plays a revision.
void enhanced_revision_options() {
    expect(!parse({}).enhanced_revision, "normal play keeps the stored new-game choice");
    const auto revision = parse({"--enhanced-revision", "1"});
    expect(
        revision.enhanced_mode == true && revision.enhanced_revision == 1u &&
            !revision.enhanced_features && !revision.benchmark_options_named,
        "a revision turns Enhanced Mode on"
    );
    expect(
        !revision.headless_check && !revision.fixed_clock && !revision.unattended &&
            revision.battle_benchmark_report.empty() && revision.bench_file.empty(),
        "a chosen revision still opens the ordinary game"
    );
    for (const char* acceleration :
         {"--hardware-acceleration=off", "--hardware-acceleration=full"}) {
        const auto chosen = parse({"--enhanced-revision", "1", acceleration});
        expect(chosen.enhanced_revision == 1u, "graphics leave the chosen revision unchanged");
    }
    const auto view = parse({"--enhanced-revision", "1", "--bench", "gameplay.bench"});
    expect(
        view.enhanced_revision == 1u && view.bench_file == "gameplay.bench",
        "a benchmark view keeps its separate session rules request"
    );
    const auto features = parse({"--enhanced-features", "capacity"});
    expect(
        features.enhanced_mode == true && features.enhanced_features == "capacity",
        "an absolute feature list turns Enhanced Mode on"
    );
    const auto added = parse(
        {"--enhanced-revision", "1", "--enhanced-features", "-idle_goal_skip,+idle_goal_skip"}
    );
    expect(
        added.enhanced_revision == 1u &&
            added.enhanced_features == "-idle_goal_skip,+idle_goal_skip",
        "a plus adds a feature to the revision"
    );
    const auto removed = parse({"--enhanced-features", "-counterflow_queue_escape"});
    expect(removed.enhanced_mode == true, "removing a feature the revision holds is accepted");
    const auto absent = parse({"--enhanced-features", "-cardinal_queue_escape"});
    expect(
        absent.enhanced_mode == true && absent.enhanced_features == "-cardinal_queue_escape",
        "removing a feature the revision does not hold is accepted"
    );
    expect(
        parse({"--enhanced-revision", "1", "--enhanced-revision", "1"}).enhanced_revision == 1u,
        "repeating the same revision is allowed"
    );
    expect(
        parse({"--enhanced-mode", "--enhanced-revision", "1"}).enhanced_mode == true,
        "a revision agrees with an explicit On"
    );
    const auto benchmark = parse(
        {"--battle-benchmark",
         "report.json",
         "--enhanced-revision",
         "1",
         "--enhanced-features",
         "capacity"}
    );
    expect(
        benchmark.enhanced_revision == 1u && benchmark.enhanced_features == "capacity" &&
            !benchmark.benchmark_options_named,
        "a battle benchmark takes the same two flags"
    );
    const auto room = battle_room_flags();
    const auto hosted = parse({"--host", "--enhanced-revision", "2"}, room);
    expect(
        hosted.enhanced_revision == 2u && hosted.enhanced_mode == true,
        "the highest revision is allowed in a battle room"
    );

    expect(
        rejection({"--host", "--enhanced-revision", "1"}, room)
                .find("--enhanced-revision below the highest") == 0,
        "a battle room refuses an earlier revision"
    );

    expect(
        rejection({"--enhanced-revision", "0"}) ==
            "--enhanced-revision takes a revision this build plays",
        "revision 0 is refused"
    );
    expect(
        rejection({"--enhanced-revision", "3"}) ==
            "--enhanced-revision takes a revision this build plays",
        "a revision this build does not play is refused"
    );
    expect(
        rejection({"--enhanced-revision"}) == "--enhanced-revision requires a value",
        "a revision needs its number"
    );
    expect(
        rejection({"--no-enhanced-mode", "--enhanced-revision", "1"}) ==
            "--enhanced-revision cannot be used when Enhanced Mode is off",
        "a revision is refused when Enhanced Mode is off"
    );
    expect(
        rejection({"--enhanced-mode=off", "--enhanced-features", "capacity"}) ==
            "--enhanced-features cannot be used when Enhanced Mode is off",
        "a feature list is refused when Enhanced Mode is off"
    );
    expect(
        rejection({"--enhanced-mode=off", "--enhanced-features", "not_a_feature"}) ==
            "--enhanced-features cannot be used when Enhanced Mode is off",
        "Enhanced Mode off is reported before a bad list"
    );
    expect(
        rejection({"--enhanced-features", "-local_flow"}) ==
            "--enhanced-features cannot remove local_flow: routes_fine_regions needs it",
        "a removal that closing would undo names the feature that needs it"
    );
    expect(
        rejection({"--enhanced-features", "not_a_feature"}) ==
            "--enhanced-features: unknown feature not_a_feature; known features: " +
                known_feature_names(),
        "an unknown feature names the known ones"
    );
    expect(
        rejection({"--enhanced-features", "capacity,+local_flow"}) ==
            "--enhanced-features is a list of names, or every item starts with + or -",
        "a mixed list is refused"
    );
    expect(
        rejection({"--enhanced-features", ","}) == "--enhanced-features needs a feature name",
        "an empty list is refused"
    );
    expect(
        rejection({"--enhanced-features", "capacity,route_corner_advance"}) ==
            "route_corner_advance needs local_flow",
        "a set that is not closed is refused with the reason"
    );
    for (const char* list : {"+swept_ground_steps", "capacity,local_flow,route_queue"})
        expect(
            rejection({"--enhanced-features", list}).ends_with("is withdrawn; no release plays it"),
            "a feature no release plays is refused, named"
        );
    expect(
        rejection({"--enhanced-features", "+swept_ground_steps"}) ==
            "swept_ground_steps is withdrawn; no release plays it",
        "an added withdrawn feature is named"
    );
    expect(
        rejection({"--enhanced-features", "capacity", "--enhanced-features", "local_flow"}) ==
            "--enhanced-features cannot name different feature lists",
        "two different lists are refused"
    );
    const char* room_sentence =
        "--enhanced-features is for skirmishes, campaigns and benchmarks; a battle room plays "
        "a revision";
    expect(
        rejection({"--host", "--enhanced-features", "capacity"}, room) == room_sentence, "--host"
    );
    expect(
        rejection({"--join", "127.0.0.1", "--enhanced-features", "capacity"}, room) ==
            room_sentence,
        "--join"
    );
    expect(
        rejection({"--net-loopback-check", "1", "--enhanced-features", "not_a_feature"}, room) ==
            room_sentence,
        "--net-loopback-check reports the battle room before a bad list"
    );
}

// Enhanced rules are independent of graphics; battle benchmarks choose a
// fixed simulation workload and refuse options belonging to other run modes.
// --benchmark-suite names a suite or scenes and a result file; it plays its
// runs in child processes, so it takes no option that sets up a run.
void benchmark_suite_options() {
    const auto quick = parse({"--benchmark-suite", "quick", "--benchmark-out", "quick.json"});
    expect(
        quick.benchmark_suite == "quick" && quick.benchmark_out == "quick.json" &&
            quick.benchmark_runs == 0 && !quick.benchmark_check && !quick.headless_check,
        "--benchmark-suite quick names the suite and its result file"
    );
    const auto scenes = parse(
        {"--benchmark-suite",
         "idle",
         "--benchmark-suite",
         "overview-2000-r1,flyover-2000-r1",
         "--benchmark-out",
         "scenes.json",
         "--benchmark-runs",
         "5",
         "--benchmark-check",
         "--game-dir",
         "ta"}
    );
    expect(
        scenes.benchmark_suite == "idle,overview-2000-r1,flyover-2000-r1" &&
            scenes.benchmark_runs == 5 && scenes.benchmark_check,
        "--benchmark-suite given twice names the scenes of both"
    );
    expect(
        rejection({"--benchmark-suite", "quick"}) == "--benchmark-suite needs --benchmark-out FILE",
        "a suite needs its result file"
    );
    expect(
        rejection({"--benchmark-suite", "overview-3000-r1", "--benchmark-out", "q.json"})
            .starts_with(
                "--benchmark-suite takes quick, battle, full or scenes separated by commas, "
                "not overview-3000-r1; the scenes are ticks-2000-off"
            ),
        "a scene the suite does not have is refused with the scenes it has"
    );
    expect(
        rejection({"--benchmark-out", "q.json"}) ==
            "--benchmark-out, --benchmark-runs, --benchmark-resolution, --benchmark-shots, "
            "--benchmark-offscreen and --benchmark-check need --benchmark-suite",
        "--benchmark-out needs a suite"
    );
    expect(
        parse({"--benchmark-suite",
               "quick",
               "--benchmark-out",
               "q.json",
               "--benchmark-resolution",
               "1280x720"})
                .benchmark_resolution == "1280x720",
        "--benchmark-resolution names the drawn scenes' window"
    );
    expect(
        parse({"--benchmark-suite",
               "quick",
               "--benchmark-out",
               "q.json",
               "--benchmark-shots",
               "shots"})
                .benchmark_shots == std::filesystem::path("shots"),
        "--benchmark-shots names the screenshots' folder"
    );
    expect(
        rejection({"--bench-shot", "shot.png"}) == "--bench-shot needs --bench",
        "a bench's screenshot needs a bench"
    );
    expect(
        rejection({"--benchmark-suite",
                   "quick",
                   "--benchmark-out",
                   "q.json",
                   "--benchmark-resolution",
                   "320x200"})
            .starts_with("--benchmark-resolution expects a width from 640"),
        "a suite's window is at least 640x480"
    );
    expect(
        rejection(
            {"--benchmark-suite",
             "quick",
             "--benchmark-out",
             "q.json",
             "--benchmark-resolution",
             "1280"}
        ) == "--benchmark-resolution expects WIDTHxHEIGHT",
        "a suite's window names its width and height"
    );
    expect(
        rejection(
            {"--benchmark-suite", "quick", "--benchmark-out", "q.json", "--benchmark-runs", "0"}
        ) == "--benchmark-runs expects 1 through 100 runs",
        "a suite plays each scene at least once"
    );
    for (const auto& [extra, named] : std::vector<std::pair<std::vector<const char*>, std::string>>{
             {{"--seed", "3"}, "--seed"},
             {{"--headless-check"}, "--headless-check"},
             {{"--bench", "low.bench"}, "--bench"},
             {{"--battle-benchmark", "r.json"}, "--battle-benchmark"},
             {{"--stage", "s.stage"}, "--stage"}
         }) {
        std::vector<const char*> line{"--benchmark-suite", "quick", "--benchmark-out", "q.json"};
        line.insert(line.end(), extra.begin(), extra.end());
        expect(
            rejection(line) == "--benchmark-suite cannot be used with " + named,
            ("--benchmark-suite refuses " + named).c_str()
        );
    }
}

void enhanced_benchmark_options() {
    expect(!parse({}).enhanced_mode.has_value(), "Enhanced Mode defaults to the stored choice");
    expect(parse({"--enhanced-mode"}).enhanced_mode == true, "the bare flag enables Enhanced Mode");
    expect(
        parse({"--enhanced-mode=off"}).enhanced_mode == false, "the value disables Enhanced Mode"
    );
    expect(
        parse({"--no-enhanced-mode"}).enhanced_mode == false,
        "the negative flag disables Enhanced Mode"
    );
    expect(
        rejection({"--enhanced-mode=yes"}) == "--enhanced-mode takes on or off",
        "unknown Enhanced Mode values are refused"
    );
    const auto both = parse({"--enhanced-mode", "--hardware-acceleration=off"});
    expect(
        both.enhanced_mode == true &&
            both.hardware_acceleration == oa::ui::engine_settings::HardwareAcceleration::off,
        "Enhanced Mode does not select a renderer"
    );
    const auto defaults = parse({"--battle-benchmark", "report.json"});
    expect(
        defaults.headless_check && defaults.fixed_clock && defaults.unattended && defaults.seed &&
            defaults.match_ticks == 300u && defaults.benchmark_units == 128 &&
            defaults.benchmark_warmup == 30 && defaults.benchmark_scenario == "combat" &&
            !defaults.enhanced_revision && !defaults.enhanced_features,
        "battle benchmarks select a repeatable headless workload"
    );
    const auto chosen = parse(
        {"--battle-benchmark",
         "report.json",
         "--benchmark-units",
         "500",
         "--benchmark-warmup",
         "0",
         "--benchmark-scenario",
         "march",
         "--benchmark-map",
         "Test Map",
         "--match-ticks",
         "60",
         "--seed",
         "7"}
    );
    expect(
        chosen.benchmark_units == 500 && chosen.benchmark_warmup == 0 &&
            chosen.benchmark_scenario == "march" && chosen.benchmark_map == "Test Map" &&
            chosen.match_ticks == 60u && chosen.seed == 7u,
        "battle benchmark options preserve the chosen scenario and counts"
    );
    expect(
        parse({"--battle-benchmark", "report.json", "--benchmark-units", "10000"})
                .benchmark_units == 10000,
        "the enhanced battle population parses before runtime mode validation"
    );
    const auto group = parse(
        {"--battle-benchmark",
         "report.json",
         "--enhanced-revision",
         "1",
         "--enhanced-features",
         "-idle_goal_skip",
         "--benchmark-scenario",
         "group-march"}
    );
    expect(
        group.benchmark_scenario == "group-march" && group.enhanced_revision == 1u &&
            group.enhanced_features == "-idle_goal_skip",
        "group movement can compare a revision with a feature list"
    );
    for (const char* value : {"0", "10001", "65536"})
        expect(
            rejection({"--battle-benchmark", "report.json", "--benchmark-units", value}) ==
                "--benchmark-units expects 1 through 10000 units per side",
            "unsupported populations are refused"
        );
    expect(
        rejection({"--battle-benchmark", "report.json", "--benchmark-scenario", "unknown"}) ==
            "--benchmark-scenario takes idle, march, group-march, combat or stage",
        "unknown workloads are refused"
    );
    const auto staged = parse(
        {"--battle-benchmark",
         "report.json",
         "--benchmark-scenario",
         "stage",
         "--stage",
         "battle.stage",
         "--benchmark-crossing",
         "north=5120,4800,5120,5000",
         "--benchmark-crossing",
         "south=5120,5300,5120,5500",
         "--benchmark-warmup",
         "0",
         "--match-ticks",
         "9000"}
    );
    expect(
        staged.benchmark_scenario == "stage" &&
            staged.stage_file == oa::app::path_from_utf8("battle.stage") &&
            staged.benchmark_crossings.size() == 2 &&
            staged.benchmark_crossings[1] == "south=5120,5300,5120,5500" &&
            staged.match_ticks == 9000u && staged.headless_check,
        "the stage scenario measures the preferences' skirmish and a stage, with its lines"
    );
    expect(
        rejection({"--battle-benchmark", "report.json", "--benchmark-scenario", "stage"}) ==
            "--benchmark-scenario stage needs --stage",
        "the stage scenario needs its stage"
    );
    expect(
        rejection(
            {"--battle-benchmark",
             "report.json",
             "--benchmark-scenario",
             "stage",
             "--stage",
             "s.stage",
             "--benchmark-units",
             "100"}
        ) == "--benchmark-scenario stage cannot be used with --benchmark-units or --benchmark-map",
        "a stage places its own armies"
    );
    expect(
        rejection({"--battle-benchmark", "report.json", "--stage", "s.stage"}) ==
            "--battle-benchmark cannot be used with --stage",
        "only the stage scenario plays a stage"
    );
    expect(
        rejection({"--battle-benchmark", "report.json", "--benchmark-crossing", "a=1,2,3,4"}) ==
            "--benchmark-crossing needs --benchmark-scenario stage",
        "crossing lines belong to staged battles"
    );
    expect(
        rejection({"--battle-benchmark", "report.json", "--benchmark-crossing", "a"}) ==
            "--benchmark-crossing expects NAME=X0,Z0,X1,Z1",
        "a crossing line names its two ends"
    );
    expect(
        rejection({"--battle-benchmark", "report.json", "--match-ticks", "0"}) ==
            "--battle-benchmark needs at least one measured tick",
        "an empty benchmark is refused"
    );
    expect(
        rejection({"--battle-benchmark", "report.json", "--combat", "4"}) ==
            "--battle-benchmark cannot be used with --combat",
        "legacy placement cannot replace a benchmark scenario"
    );
    expect(
        !rejection({"--benchmark-units", "500"}).empty(),
        "benchmark companions require the run option"
    );
    expect(
        rejection({"--benchmark-scenario", "march"}) ==
            "--benchmark-units, --benchmark-warmup, --benchmark-scenario, --benchmark-map and "
            "--benchmark-crossing need --battle-benchmark",
        "a benchmark scenario requires the run option"
    );
}

// A sample of the options that take a value, from every part of the
// command line, and what they refuse.
void value_options() {
    using oa::app::path_from_utf8;
    const auto files = parse(
        {"--archive", "a.hpi", "--archive", "b.hpi", "--snapshot", "frame.ppm", "--mod-dir", "m"}
    );
    expect(
        files.archives.size() == 2 && files.archives[0] == path_from_utf8("a.hpi") &&
            files.archives[1] == path_from_utf8("b.hpi") &&
            files.snapshot == path_from_utf8("frame.ppm") && files.mod_dir == path_from_utf8("m"),
        "--archive adds each archive in order, and --snapshot and --mod-dir take their paths"
    );
    expect(
        parse({"--terrain", "Sea Dragon Spine"}).terrain_map == "Sea Dragon Spine" &&
            parse({}).terrain_map.empty() &&
            rejection({"--terrain", ""}) == "--terrain requires a value",
        "--terrain takes a nonempty map name"
    );
    expect(
        parse({"--input-events", "steps.json"}).input_events == path_from_utf8("steps.json") &&
            parse({"--snapshot", "frame.ppm"}).input_events.empty(),
        "--input-events takes its path, and is empty when not given"
    );
    const auto lengths = parse({"--frames", "10", "--benchmark", "60", "--draw-threads", "3"});
    expect(
        lengths.frame_limit == 10u && lengths.benchmark_frames == 60u && lengths.draw_threads == 3u,
        "--frames, --benchmark and --draw-threads take their counts"
    );
    for (const char* frames : {"10000001", "x", "-1", "5 "})
        expect(
            rejection({"--frames", frames}) ==
                "frame counts must be integers from 0 through 10,000,000",
            frames
        );
    expect(
        rejection({"--resolution", "640"}) == "--resolution expects WIDTHxHEIGHT",
        "--resolution needs both sides"
    );
    const auto mission = parse(
        {"--campaign", "Arm Campaign", "--mission", "2", "--restart-at", "90", "--past-outcome"}
    );
    expect(
        mission.campaign == "Arm Campaign" && mission.campaign_mission == 2u &&
            mission.campaign_restart_tick == 90u && mission.campaign_past_outcome,
        "--campaign, --mission and --restart-at take their mission and tick"
    );
    expect(
        rejection({"--campaign", "Arm Campaign"}) == "--campaign and --mission are used together",
        "--campaign needs --mission"
    );
    expect(
        rejection({"--restart-at", "90"}) == "--restart-at needs --campaign and --mission",
        "--restart-at needs a mission"
    );
    const auto match = parse(
        {"--match-ticks",
         "60",
         "--combat",
         "4",
         "--zoom",
         "1.5",
         "--camera",
         "10,20",
         "--save-after",
         "30",
         "--save-file",
         "a.sav"}
    );
    expect(
        match.match_ticks == 60u && match.combat_units == 4 && match.match_zoom == 1.5F &&
            match.camera == std::pair<int, int>{10, 20} && match.save_after == 30u &&
            match.save_file == path_from_utf8("a.sav"),
        "the match's options take their values"
    );
    expect(
        parse({"--load", "a.sav"}).load_file == path_from_utf8("a.sav"), "--load takes its save"
    );
    for (const char* zoom : {"0", "-1", "x", "2x"})
        expect(rejection({"--zoom", zoom}) == "--zoom expects a positive number", zoom);
    expect(rejection({"--camera", "10"}) == "--camera expects X,Z", "--camera needs both axes");
    const auto unit_checks =
        parse({"--check-unit-pages", "whole:ARMCOM,CORCOM", "--check-unit-language", "fr"});
    expect(
        unit_checks.check_unit_pages == "whole:ARMCOM,CORCOM" &&
            unit_checks.check_unit_language == "fr" && unit_checks.fixed_clock,
        "--check-unit-pages and --check-unit-language take their pages and language"
    );
    const auto key_table = parse({"--check-key-table", "table.tsv"});
    expect(
        key_table.check_key_table == "table.tsv" && key_table.fixed_clock,
        "--check-key-table takes its file"
    );
    const auto render_corpus = parse({"--check-render-corpus", "digests.tsv"});
    expect(
        render_corpus.check_render_corpus == "digests.tsv" && render_corpus.fixed_clock &&
            render_corpus.unattended,
        "--check-render-corpus takes its manifest file"
    );
    expect(
        rejection({"--check-render-corpus", "digests.tsv", "--headless-check"}) ==
            "--check-render-corpus draws in a window and cannot be used with --headless-check",
        "--check-render-corpus is refused with --headless-check"
    );
    // The text-fit and language switch checks take the languages they check,
    // such as an installed pack's, in place of their own.
    const auto fit =
        parse({"--check-text-fit", "--check-language", "uk", "--check-language", "de"});
    expect(
        fit.check_text_fit && fit.check_languages == std::vector<std::string>({"uk", "de"}),
        "--check-text-fit takes each --check-language"
    );
    const auto switched = parse({"--check-language", "uk", "--check-language-switch"});
    expect(
        switched.check_language_switch &&
            switched.check_languages == std::vector<std::string>({"uk"}),
        "--check-language-switch takes --check-language"
    );
    expect(parse({"--check-text-fit"}).check_languages.empty(), "the checks keep their own");
    expect(
        rejection({"--check-language", "uk"}) ==
            "--check-language needs --check-text-fit or --check-language-switch",
        "--check-language alone is refused"
    );
    expect(
        rejection(
            {"--check-language-switch", "--check-language", "uk", "--check-language", "de"}
        ) == "--check-language-switch takes one --check-language",
        "the switch starts in one language"
    );
    expect(
        parse({"--trace-lookups", "lookups.txt"}).trace_lookups == path_from_utf8("lookups.txt"),
        "--trace-lookups takes its file"
    );
}

// --help, captured from the standard output, which it ends the program
// after writing.
std::ostringstream& help_text() {
    static std::ostringstream text;
    return text;
}

// Returns every option --help's text names: each word that starts with --.
std::set<std::string> options_listed(std::string_view text) {
    const auto in_name = [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
               letter == '-';
    };
    std::set<std::string> names;
    for (std::size_t at = 0; at < text.size(); ++at) {
        if (!text.substr(at).starts_with("--") || (at > 0 && in_name(text[at - 1])))
            continue;
        std::size_t end = at + 2;
        while (end < text.size() && in_name(text[end]))
            ++end;
        names.emplace(text.substr(at, end - at));
        at = end;
    }
    return names;
}

// Reads the captured --help as the program ends, and ends it with the
// status of every check.
void check_help_at_exit() {
    const std::string text = help_text().str();
    const auto at = [&text](std::string_view part) { return text.find(part); };
    const auto absent = std::string::npos;
    expect(at("usage: open-annihilation") == 0, "--help writes the usage");
    expect(
        at("[--check-touch-controls] [--check-game-files] ") != absent,
        "--help lists --check-game-files with the other checks, after --check-touch-controls"
    );
    expect(
        at("[--check-pointer-interfaces] [--check-pad-controls] [--check-touch-controls] ") !=
            absent,
        "--help lists --check-pad-controls between the pointer and touch checks"
    );
    expect(
        at("[--check-unit-playout] [--check-running-while-inactive] ") != absent,
        "--help lists --check-running-while-inactive after --check-unit-playout"
    );
    expect(
        at("[--touch-controls] [--game-files-route folder|demo|copy-yourself|manage] "
           "[--game-files-expect main-menu|stopped-kept|resumed|not-a-game|short-space|"
           "next-start] [--game-files-source PATH] [--game-files-free-bytes N] "
           "[--game-files-copy-rate BYTES] [--game-files-stop-after BYTES] "
           "[--no-game-files-screen] ") != absent,
        "--help lists the check's companions and --no-game-files-screen after --touch-controls"
    );
    // Every option is listed, and every option listed is one of this test's,
    // so that an option added to the command line is added to both.
    const std::set<std::string> listed = options_listed(text);
    std::set<std::string> known(std::begin(kOtherOptions), std::end(kOtherOptions));
    for (const auto& flag : flag_cases())
        known.insert(flag.name);
    for (const auto& option : value_cases())
        known.insert(option.name);
    for (const auto& name : known)
        expect(listed.contains(name), (name + " is listed by --help").c_str());
    for (const auto& name : listed)
        expect(known.contains(name), (name + ", listed by --help, is one of the test's").c_str());
    std::cout.rdbuf(nullptr);
    std::_Exit(failures == 0 ? 0 : 1);
}

// The version line names the game, the release's platform, the running
// architecture and the commit, and --version is recognised beside other
// options so those options are not parsed.
void version_line_stands_alone() {
    const std::string line = oa::app::running_engine_version_line();
    expect(line.starts_with("Open Annihilation "), "the version line names the game");
    expect(line.find('\n') == std::string::npos, "the version line is a single line");
    const auto open = line.find('(');
    const auto comma = line.find(", ", open == std::string::npos ? 0 : open);
    const auto close = line.rfind(')');
    expect(
        open != std::string::npos && comma != std::string::npos && close == line.size() - 1 &&
            line.find(' ', open) < comma,
        "the version line names the platform build and the commit"
    );
    const std::string commit = line.substr(comma + 2, close - (comma + 2));
    bool hex = commit.size() == 8;
    for (const char digit : commit)
        hex = hex && digit >= '0' && (digit <= '9' || (digit >= 'a' && digit <= 'f'));
    expect(hex || commit == "unknown", "the commit is eight hex digits, or unknown");
    const char* argv[] = {"open-annihilation", "--mute", "--version", "--game-dir", "ta"};
    char* mutable_argv[] = {
        const_cast<char*>(argv[0]),
        const_cast<char*>(argv[1]),
        const_cast<char*>(argv[2]),
        const_cast<char*>(argv[3]),
        const_cast<char*>(argv[4]),
    };
    expect(
        oa::app::version_argument_present(5, mutable_argv),
        "--version is seen beside other options, which are then not parsed"
    );
    expect(
        !oa::app::version_argument_present(2, mutable_argv), "a line without --version is parsed"
    );
}

// Writes --help into help_text and ends the program there, which
// check_help_at_exit reads.
[[noreturn]] void help_lists_every_option() {
    // What check_help_at_exit reads is made before it is registered, so
    // that it is still there when the program ends.
    std::ignore = help_text();
    std::ignore = flag_cases();
    std::ignore = value_cases();
    std::cout.rdbuf(help_text().rdbuf());
    if (std::atexit(check_help_at_exit) != 0) {
        std::fputs("FAILED: the --help check could not be registered\n", stderr);
        std::_Exit(1);
    }
    // -h with nothing after it is the help flag, as --help is.
    std::ignore = parse({"-h"});
    std::fputs("FAILED: -h did not end the program\n", stderr);
    std::_Exit(1);
}

} // namespace

// --open, --install-mod, bare files of the seven types the game installs or
// adds, macOS's process serial number and --check-mod-install.
void mod_install_options() {
    namespace fs = std::filesystem;
    const auto opened = parse(
        {"a.oalang",
         "B.OAMAP",
         "c.oareg",
         "F.OAMUT",
         "--open",
         "d.oamod",
         "--install-mod",
         "e.oamod",
         "--open",
         "g.oamut",
         "h.OABRAIN",
         "i.OAKEYS",
         "-psn_0_123",
         "german"}
    );
    expect(opened.open_files.size() == 9, "--open, --install-mod and bare files are all opened");
    expect(
        opened.open_files.size() == 9 && opened.open_files[0].is_absolute() &&
            opened.open_files[0].filename() == "a.oalang" &&
            opened.open_files[1].filename() == "B.OAMAP" &&
            opened.open_files[2].filename() == "c.oareg" &&
            opened.open_files[3].filename() == "F.OAMUT" &&
            opened.open_files[4].filename() == "d.oamod" &&
            opened.open_files[5].filename() == "e.oamod" &&
            opened.open_files[6].filename() == "g.oamut" &&
            opened.open_files[7].filename() == "h.OABRAIN" &&
            opened.open_files[8].filename() == "i.OAKEYS",
        "the files are absolute, in the order given, and --install-mod still opens one"
    );
    expect(opened.skip_intro, "a file opened with the game skips the movies");
    expect(
        std::string_view(opened.launch.language) == "german",
        "a bare word is still the language, and neither -psn_ nor a file joins it"
    );
    expect(!opened.check_mod_install && !opened.unattended, "a file opened is played");
    expect(
        rejection({"--open", "a.oamod", "--headless-check"}).find("needs the game's window") !=
            std::string::npos,
        "--open needs the window"
    );
    expect(
        rejection({"--install-mod", "a.oamod", "--headless-check"})
                .find("needs the game's window") != std::string::npos,
        "--install-mod needs the window"
    );
    expect(
        rejection({"x.oamod", "--headless-check"})
                .find(
                    "a file to open (.oamod, .oalang, .oamap, .oamut, .oabrain, .oakeys, "
                    ".oareg, .oademo, "
                    ".tad or .tkd), after "
                    "--open or "
                    "on "
                    "its own,"
                ) != std::string::npos,
        "a bare file's refusal names both ways of giving it"
    );
    expect(
        rejection({"x.oamod", "--frames", "10"}).find("is asked about before it installs") !=
            std::string::npos,
        "a file in a run nobody watches is refused"
    );
    expect(
        rejection({"--open", "a.oalang", "--check-game-files"}).find("--open") != std::string::npos,
        "the options that refuse each other name --open"
    );
    {
        // A windowed run nobody watches (SDL's dummy driver, CI) refuses a
        // file it would ask about, naming it, instead of leaving it waiting.
        const auto unanswered = [](const oa::app::Options& options, bool nobody_watches) {
            try {
                oa::app::package_install::refuse_files_nobody_answers(options, nobody_watches);
            } catch (const std::runtime_error& error) {
                return std::string(error.what());
            }
            return std::string();
        };
        const auto brain = parse({"--open", "lab.oabrain"});
        expect(
            unanswered(brain, true).starts_with("lab.oabrain: a file to open") &&
                unanswered(brain, true).find("never shows") != std::string::npos,
            "an .oabrain opened where nobody watches is refused by name"
        );
        expect(unanswered(brain, false).empty(), "an .oabrain opened in a watched window waits");
        expect(
            unanswered(parse({"x.oamod"}), true).starts_with("x.oamod: "),
            "an .oamod named on its own is refused the same way"
        );
        expect(
            unanswered(parse({"--open", "game.oademo", "--open", "k.oakeys"}), true)
                .starts_with("k.oakeys: "),
            "a replay asks nothing and is let through; the file after it is named"
        );
        expect(
            unanswered(parse({"--open", "game.oademo"}), true).empty(),
            "a replay alone opens where nobody watches"
        );
        expect(unanswered(parse({}), true).empty(), "a run that opens nothing is not refused");
    }
    const auto check = parse({"--check-mod-install", "--install-mod", "missing.oamod"});
    expect(
        check.check_mod_install && check.fixed_clock && check.unattended &&
            check.open_files.size() == 1,
        "--check-mod-install answers the questions itself"
    );
    expect(
        rejection({"--check-mod-install", "--check-game-files"}).find("--check-mod-install") !=
            std::string::npos,
        "--check-game-files runs alone"
    );
}

// Each argument is one word of the game's switches, spaces and all: a file
// whose path has a space in it reaches -c whole, however -c is written, a
// word after it is still the language, and the line's limit counts the
// words and one separator between each.
void switch_words_keep_their_spaces() {
    namespace cl = oa::app::command_line;
    std::vector<std::string> files;
    cl::SwitchHandler handler{};
    handler.context = &files;
    handler.take = [](void* context, char letter, const cl::SwitchArguments* arguments, uint32_t*) {
        if (letter != 'c')
            return 0;
        const char* file = *arguments->attached != '\0' ? arguments->attached
                                                        : arguments->next_token(arguments->tokens);
        static_cast<std::vector<std::string>*>(context)->emplace_back(
            file != nullptr ? file : "(none)"
        );
        return 1;
    };
    oa::app::ShellExtension table{};
    table.context = &handler;
    table.switch_handler = [](void* context) -> const cl::SwitchHandler* {
        return static_cast<const cl::SwitchHandler*>(context);
    };
    const std::string spaced_launch = "/Users/me/Launch Files/host.oalaunch";
    const std::string spaced_settings = "C:\\Program Files\\Some Launcher\\totala.ini";
    const auto took = [&](const std::vector<const char*>& arguments, const std::string& file) {
        files.clear();
        try {
            const auto options = parse(arguments, table);
            return files == std::vector<std::string>{file} && options.launch.language[0] == '\0';
        } catch (const std::runtime_error& error) {
            std::fprintf(stderr, "refused: %s\n", error.what());
            return false;
        }
    };
    for (const char* letter : {"-c", "-C", "/c", "/C"}) {
        const std::string attached = letter + spaced_launch;
        expect(
            took({letter, spaced_launch.c_str()}, spaced_launch) &&
                took({letter, spaced_settings.c_str()}, spaced_settings) &&
                took({attached.c_str()}, spaced_launch),
            (std::string(letter) + " takes a path with a space in it whole, apart or attached")
                .c_str()
        );
    }
    files.clear();
    const auto with_language = parse({"-s", "-c", spaced_launch.c_str(), "german", "-w"}, table);
    expect(
        files == std::vector<std::string>{spaced_launch} &&
            std::string_view(with_language.launch.language) == "german" &&
            with_language.launch.system_sound == 1,
        "the word after a spaced path is the language, and the switches around it apply"
    );
    files.clear();
    const auto tabbed = parse({"-c", "Launch\tFiles/host.oalaunch"}, table);
    expect(
        files == std::vector<std::string>{"Launch\tFiles/host.oalaunch"} &&
            tabbed.launch.language[0] == '\0',
        "a tab inside an argument does not split it either"
    );
    // A switch line of 4095 characters is read; one of 4096 is refused.
    const std::string half(2047, 'a');
    const std::string longer(2048, 'a');
    expect(rejection({half.c_str(), half.c_str()}, table).empty(), "a line just under the limit");
    expect(
        rejection({half.c_str(), longer.c_str()}, table) ==
            "the game switches exceed the command-line limit",
        "the limit counts each word and the separator between them"
    );
}

// Two --mutator values stay in the order given, and a malformed value is
// refused before the game starts.
void mutator_options() {
    const auto options =
        parse({"--mutator", "ridge-swift", "--mutator", "packages/ridge-tough:health=2000"});
    expect(
        options.mutators.size() == 2 && options.mutators[0] == "ridge-swift" &&
            options.mutators[1] == "packages/ridge-tough:health=2000",
        "two --mutator values stay in order"
    );
    const std::string refused = rejection({"--mutator", "ridge-swift:factor="});
    expect(refused.starts_with("--mutator: "), "a malformed --mutator names the option");
}

// --keys takes an id or a path, --keys-reset is a flag, and the two together
// are refused.
void key_layout_options() {
    const auto chosen = parse({"--keys", "ridge-grid"});
    expect(chosen.keys == "ridge-grid" && !chosen.keys_reset, "--keys takes the layout");
    const auto path = parse({"--keys", "layouts/ridge/oakeys.yaml"});
    expect(path.keys == "layouts/ridge/oakeys.yaml", "--keys takes a path");
    const auto reset = parse({"--keys-reset"});
    expect(reset.keys.empty() && reset.keys_reset, "--keys-reset is a flag");
    expect(
        rejection({"--keys", "ridge-grid", "--keys-reset"}) ==
            "--keys and --keys-reset cannot be used together",
        "--keys and --keys-reset are refused together"
    );
}

// --update-channel is taken in every build, as stable or testing, and
// leaves the setting to decide when it is not given.
void update_channel_option() {
    expect(parse({}).update_channel.empty(), "no --update-channel leaves the setting to decide");
    expect(parse({"--update-channel", "testing"}).update_channel == "testing", "testing is taken");
    expect(parse({"--update-channel", "stable"}).update_channel == "stable", "stable is taken");
    for (const char* refused : {"Testing", "preview"})
        expect(
            rejection({"--update-channel", refused}) ==
                "--update-channel must be stable or testing",
            "--update-channel must be stable or testing"
        );
}

// --update-feed and --update-key are self-checks. A key needs a feed, and
// the key's text has to be an ed25519 public key. --check-engine-feed draws
// in a window on the fixed clock.
void update_feed_options() {
    constexpr const char* kUrl = "http://127.0.0.1:9/v1/engine/stable-2.json";
    constexpr const char* kKey = "test-key=ed25519:11qYAYKxCrfVS/7TyWQHOg7hcvPapiMlrwIaaPcHURo=";
    constexpr const char* kOther = "other-key=ed25519:11qYAYKxCrfVS/7TyWQHOg7hcvPapiMlrwIaaPcHURo=";
    if constexpr (oa::app::self_checks_built) {
        expect(
            rejection({"--update-key", kKey}) == "--update-key needs --update-feed",
            "--update-key needs --update-feed"
        );
        expect(
            rejection({"--update-key", "test-key=ed25519:not-a-key"}) ==
                "--update-key must be ID=ed25519:KEY",
            "a malformed --update-key is refused"
        );
        expect(
            rejection({"--update-key", "not a key"}) == "--update-key must be ID=ed25519:KEY",
            "--update-key must be ID=ed25519:KEY"
        );
        const auto ordered = parse({"--update-key", kKey, "--update-feed", kUrl});
        expect(
            ordered.update_feed && *ordered.update_feed == kUrl &&
                ordered.update_keys.size() == 1 && ordered.update_keys[0] == kKey,
            "--update-key before --update-feed is taken"
        );
        const auto two =
            parse({"--update-feed", kUrl, "--update-key", kKey, "--update-key", kOther});
        expect(
            two.update_keys.size() == 2 && two.update_keys[0] == kKey &&
                two.update_keys[1] == kOther,
            "two --update-key values stay in order"
        );
        const auto check = parse({"--check-engine-feed"});
        expect(
            check.check_engine_feed && check.fixed_clock && check.unattended &&
                !check.headless_check,
            "--check-engine-feed is a windowed, fixed-clock and unattended run"
        );
        expect(
            rejection({"--check-engine-feed", "--headless-check"}) ==
                "--check-engine-feed draws in a window and cannot be used with --headless-check",
            "--check-engine-feed is not headless"
        );
        const auto offer = parse({"--check-update-offer"});
        expect(
            offer.check_update_offer && offer.fixed_clock && offer.unattended &&
                !offer.headless_check,
            "--check-update-offer is a windowed, fixed-clock and unattended run"
        );
        expect(
            rejection({"--check-update-offer", "--headless-check"}) ==
                "--check-update-offer draws in a window and cannot be used with --headless-check",
            "--check-update-offer is not headless"
        );
        expect(
            rejection({"--update-install-folder", "install"}) ==
                "--update-install-folder needs --update-feed",
            "--update-install-folder needs --update-feed"
        );
        expect(
            rejection({"--update-and-quit"}) == "--update-and-quit needs --update-feed",
            "--update-and-quit needs --update-feed"
        );
        expect(
            rejection({"--update-download-case", "resume"}) ==
                "--update-download-case needs --check-update-download",
            "--update-download-case needs --check-update-download"
        );
        const auto download = parse({"--check-update-download"});
        expect(
            download.check_update_download && download.fixed_clock && download.unattended &&
                !download.headless_check,
            "--check-update-download is a windowed, fixed-clock and unattended run"
        );
        expect(
            rejection({"--check-update-download", "--headless-check"}) ==
                "--check-update-download draws in a window and cannot be used with "
                "--headless-check",
            "--check-update-download is not headless"
        );
        const auto roll_back = parse({"--check-update-roll-back", "--roll-back-case", "confirm"});
        expect(
            roll_back.check_update_roll_back && roll_back.roll_back_case == "confirm" &&
                roll_back.fixed_clock && roll_back.unattended && !roll_back.headless_check,
            "--check-update-roll-back is a windowed, fixed-clock and unattended run"
        );
        expect(
            rejection({"--check-update-roll-back", "--headless-check"}) ==
                "--check-update-roll-back draws in a window and cannot be used with "
                "--headless-check",
            "--check-update-roll-back is not headless"
        );
        expect(
            rejection({"--roll-back-case", "guard"}) ==
                "--roll-back-case needs --check-update-roll-back",
            "--roll-back-case needs --check-update-roll-back"
        );
        const auto folder = parse(
            {"--update-feed", kUrl, "--update-install-folder", "install", "--update-and-quit"}
        );
        expect(
            folder.update_install_folder &&
                *folder.update_install_folder == oa::app::path_from_utf8("install") &&
                folder.update_and_quit,
            "--update-install-folder and --update-and-quit are taken with a feed"
        );
    } else {
        const std::string feed = rejection({"--update-feed", kUrl});
        expect(feed.find("self-check") != std::string::npos, "--update-feed needs the self-checks");
        const std::string keyed = rejection({"--update-feed", kUrl, "--update-key", kKey});
        expect(keyed.find("self-check") != std::string::npos, "--update-key needs the self-checks");
        const std::string flag = rejection({"--check-engine-feed"});
        expect(
            flag.find("self-check") != std::string::npos,
            "--check-engine-feed needs the self-checks"
        );
        const std::string offer = rejection({"--check-update-offer"});
        expect(
            offer.find("self-check") != std::string::npos,
            "--check-update-offer needs the self-checks"
        );
        const std::string download = rejection({"--check-update-download"});
        expect(
            download.find("self-check") != std::string::npos,
            "--check-update-download needs the self-checks"
        );
        const std::string folder =
            rejection({"--update-feed", kUrl, "--update-install-folder", "install"});
        expect(
            folder.find("self-check") != std::string::npos,
            "--update-install-folder needs the self-checks"
        );
        const std::string quit = rejection({"--update-feed", kUrl, "--update-and-quit"});
        expect(
            quit.find("self-check") != std::string::npos, "--update-and-quit needs the self-checks"
        );
        const std::string named =
            rejection({"--check-update-download", "--update-download-case", "resume"});
        expect(
            named.find("self-check") != std::string::npos,
            "--update-download-case needs the self-checks"
        );
        const std::string roll = rejection({"--check-update-roll-back"});
        expect(
            roll.find("self-check") != std::string::npos,
            "--check-update-roll-back needs the self-checks"
        );
        const std::string roll_case =
            rejection({"--check-update-roll-back", "--roll-back-case", "guard"});
        expect(
            roll_case.find("self-check") != std::string::npos,
            "--roll-back-case needs the self-checks"
        );
    }
    for (const char* bad : {"nope", "1.2"}) {
        const std::string refused = rejection({"--updated-from", bad});
        expect(
            refused == "--updated-from must be a version such as 0.8.7",
            "--updated-from refuses a version that is not whole"
        );
    }
    const auto from = parse({"--updated-from", "0.8.7"});
    expect(from.updated_from && *from.updated_from == "0.8.7", "--updated-from takes a version");
    expect(
        rejection({"--rolled-back-from", "0.8.4"}) ==
            "--rolled-back-from and --roll-back-reason are used together",
        "--rolled-back-from needs --roll-back-reason"
    );
    expect(
        rejection({"--roll-back-reason", "player"}) ==
            "--rolled-back-from and --roll-back-reason are used together",
        "--roll-back-reason needs --rolled-back-from"
    );
    expect(
        rejection({"--rolled-back-from", "nope", "--roll-back-reason", "player"}) ==
            "--rolled-back-from must be a version such as 0.8.7",
        "--rolled-back-from refuses a version that is not whole"
    );
    expect(
        rejection({"--rolled-back-from", "0.8.4", "--roll-back-reason", "later"}) ==
            "--roll-back-reason must be failed-starts or player",
        "--roll-back-reason refuses an unknown reason"
    );
    const auto back = parse({"--rolled-back-from", "0.8.4", "--roll-back-reason", "failed-starts"});
    expect(
        back.rolled_back_from && *back.rolled_back_from == "0.8.4" &&
            back.roll_back_reason == "failed-starts",
        "--rolled-back-from and --roll-back-reason are taken together"
    );
}

// The minimap movie's options: the files need a headless run, the speed is
// times real time in hundredths, and the speed, frame rate and scale need a
// movie or a track.
void minimap_movie_options() {
    const auto movie = parse(
        {"--headless-check",
         "--match-ticks",
         "60",
         "--minimap-movie",
         "movie.png",
         "--minimap-track",
         "track.jsonl",
         "--minimap-movie-speed",
         "2.5",
         "--minimap-movie-fps",
         "12",
         "--minimap-movie-scale",
         "3"}
    );
    expect(
        movie.minimap_movie == "movie.png" && movie.minimap_track == "track.jsonl" &&
            movie.minimap_movie_speed == 250u && movie.minimap_movie_fps == 12u &&
            movie.minimap_movie_scale == 3u,
        "the movie's options are stored, the speed in hundredths"
    );
    const auto plain = parse({"--headless-check"});
    expect(
        plain.minimap_movie.empty() && plain.minimap_track.empty() && !plain.minimap_movie_speed &&
            !plain.minimap_movie_fps && !plain.minimap_movie_scale,
        "no movie without the options"
    );
    const auto speed = [](const char* text) {
        return parse(
                   {"--headless-check", "--minimap-movie", "m.png", "--minimap-movie-speed", text}
        )
            .minimap_movie_speed.value_or(0);
    };
    expect(speed("5") == 500 && speed("0.1") == 10 && speed("1000") == 100000, "whole and least");
    expect(speed(".25") == 25 && speed("12.05") == 1205 && speed("3.5") == 350, "decimals");
    const std::string speed_refusal =
        "--minimap-movie-speed takes times real time from 0.1 through 1000, such as 5 or 2.5";
    for (const char* refused :
         {"0", "0.09", "1000.01", "1001", "2.", "2.555", "x", "-5", "5x", ""}) {
        if (std::string_view(refused).empty())
            continue;
        expect(
            rejection(
                {"--headless-check", "--minimap-movie", "m.png", "--minimap-movie-speed", refused}
            ) == speed_refusal,
            refused
        );
    }
    expect(
        rejection({"--minimap-movie", "movie.png"}) == "--minimap-movie needs --headless-check",
        "--minimap-movie needs --headless-check"
    );
    expect(
        rejection({"--minimap-track", "track.jsonl"}) == "--minimap-track needs --headless-check",
        "--minimap-track needs --headless-check"
    );
    expect(
        rejection({"--headless-check", "--minimap-movie-speed", "5"}) ==
            "--minimap-movie-speed needs --minimap-movie or --minimap-track",
        "the speed needs a movie or a track"
    );
    expect(
        rejection({"--headless-check", "--minimap-movie-fps", "5"}) ==
            "--minimap-movie-fps needs --minimap-movie or --minimap-track",
        "the frame rate needs a movie or a track"
    );
    expect(
        rejection({"--headless-check", "--minimap-movie-scale", "1"}) ==
            "--minimap-movie-scale needs --minimap-movie or --minimap-track",
        "the scale needs a movie or a track"
    );
    expect(
        rejection({"--headless-check", "--minimap-movie", "m.png", "--minimap-movie-fps", "61"}) ==
            "--minimap-movie-fps takes a whole number from 1 through 60",
        "the frame rate is 1 through 60"
    );
    expect(
        rejection({"--headless-check", "--minimap-movie", "m.png", "--minimap-movie-scale", "0"}) ==
            "--minimap-movie-scale takes a whole number from 1 through 8",
        "the scale is 1 through 8"
    );
    expect(
        rejection({"--minimap-movie", ""}) == "--minimap-movie requires a value",
        "an empty movie path is refused"
    );
}

int main() {
    minimap_movie_options();
    renderer_ladder_options();
    game_files_options();
    mod_install_options();
    switch_words_keep_their_spaces();
    options_by_name();
    update_channel_option();
    update_feed_options();
    value_options();
    showcase_tour_options();
    prototype_root_prefix_options();
    enhanced_revision_options();
    enhanced_benchmark_options();
    benchmark_suite_options();
    mutator_options();
    key_layout_options();
    const auto plain = parse({"--headless-check"});
    expect(plain.trace_digest.empty() && plain.trace_units.empty(), "no trace without the flag");
    expect(!plain.seed, "no fixed seed without the flag");

    const auto traced =
        parse({"--trace-digest", "run.trace", "--trace-units", "run.units", "--seed", "1234567"});
    expect(traced.trace_digest == "run.trace", "--trace-digest takes its file");
    expect(traced.trace_units == "run.units", "--trace-units takes its file");
    expect(traced.seed && *traced.seed == 1234567u, "--seed takes its value");

    // The frame rate the loop keeps, and the headless run drawn frame by frame.
    expect(
        plain.max_frames_per_second == oa::app::kDefaultMaxFramesPerSecond,
        "120 frames a second unless --max-fps says otherwise"
    );
    expect(parse({"--max-fps", "60"}).max_frames_per_second == 60, "--max-fps takes its rate");
    expect(!plain.max_frames_per_second_given, "no --max-fps, none given");
    expect(
        parse({"--max-fps", "120"}).max_frames_per_second_given,
        "--max-fps at the default rate is given all the same"
    );
    expect(parse({"--max-fps", "0"}).max_frames_per_second == 0, "--max-fps 0 is no limit");

    // The renderer flags decide the renderer for the run: --renderer names
    // one; the hardware acceleration flags stay as its older forms, a level
    // named as the renderer it stood for, Full 3D for the bare flag,
    // Software for --no-hardware-acceleration. Each sets the level the
    // renderer presents with beside it.
    using oa::ui::engine_settings::HardwareAcceleration;
    using oa::ui::engine_settings::Renderer;
    const auto asks =
        [](std::initializer_list<const char*> line, Renderer renderer, HardwareAcceleration level) {
            const auto options = parse(line);
            return options.renderer == renderer && options.hardware_acceleration == level;
        };
    expect(!plain.renderer && !plain.hardware_acceleration, "no renderer flag, none given");
    expect(
        asks({"--renderer=software"}, Renderer::software, HardwareAcceleration::off) &&
            asks({"--renderer=hardware-2d"}, Renderer::hardware_2d, HardwareAcceleration::basic) &&
            asks({"--renderer=full-3d"}, Renderer::full_3d, HardwareAcceleration::full),
        "--renderer names each renderer, at the level it presents with"
    );
    // Legacy 3D is no longer a renderer. Its two flags still start the game,
    // as Full 3D, and the start says so on the terminal.
    expect(
        asks({"--renderer=legacy-3d"}, Renderer::full_3d, HardwareAcceleration::full) &&
            parse({"--renderer=legacy-3d"}).legacy_3d,
        "--renderer=legacy-3d asks for Full 3D"
    );
    expect(
        !parse({"--legacy-3d"}).renderer && !parse({"--legacy-3d"}).hardware_acceleration &&
            parse({"--legacy-3d"}).legacy_3d,
        "--legacy-3d names no renderer of its own"
    );
    expect(
        asks(
            {"--renderer=full-3d", "--legacy-3d"}, Renderer::full_3d, HardwareAcceleration::full
        ) &&
            asks(
                {"--renderer=hardware-2d", "--legacy-3d"},
                Renderer::hardware_2d,
                HardwareAcceleration::basic
            ),
        "--legacy-3d leaves the renderer another flag names"
    );
    const std::string_view retired_warning =
        "open-annihilation: --legacy-3d and --renderer=legacy-3d now run as Full 3D "
        "(--renderer=full-3d): Legacy 3D is no longer a renderer, and a later release refuses "
        "both flags";
    expect(
        oa::app::retired_renderer_warning(parse({"--renderer=legacy-3d"})) == retired_warning &&
            oa::app::retired_renderer_warning(parse({"--legacy-3d"})) == retired_warning &&
            oa::app::retired_renderer_warning(parse({"--headless-check", "--legacy-3d"})) ==
                retired_warning,
        "either Legacy 3D flag is answered with the warning that names the change"
    );
    expect(
        oa::app::retired_renderer_warning(plain).empty() &&
            oa::app::retired_renderer_warning(parse({"--renderer=full-3d"})).empty() &&
            oa::app::retired_renderer_warning(parse({"--hardware-acceleration"})).empty(),
        "no warning without a Legacy 3D flag"
    );
    expect(
        asks({"--hardware-acceleration"}, Renderer::full_3d, HardwareAcceleration::full),
        "--hardware-acceleration asks for Full 3D"
    );
    expect(
        asks({"--hardware-acceleration=full"}, Renderer::full_3d, HardwareAcceleration::full),
        "--hardware-acceleration=full asks for Full 3D"
    );
    expect(
        asks({"--hardware-acceleration=basic"}, Renderer::hardware_2d, HardwareAcceleration::basic),
        "--hardware-acceleration=basic asks for Hardware 2D"
    );
    expect(
        asks({"--hardware-acceleration=off"}, Renderer::software, HardwareAcceleration::off),
        "--hardware-acceleration=off asks for Software"
    );
    expect(
        asks({"--no-hardware-acceleration"}, Renderer::software, HardwareAcceleration::off),
        "--no-hardware-acceleration asks for Software"
    );
    expect(
        rejection({"--renderer=3d"}) == "--renderer takes software, hardware-2d or full-3d" &&
            rejection({"--renderer="}) == "--renderer takes software, hardware-2d or full-3d" &&
            rejection({"--renderer"}) == "--renderer takes software, hardware-2d or full-3d" &&
            rejection({"--renderer=Full-3D"}) ==
                "--renderer takes software, hardware-2d or full-3d",
        "a renderer that is not one of the three is refused"
    );
    expect(
        rejection({"--hardware-acceleration=high"}) ==
                "--hardware-acceleration takes off, basic or full" &&
            rejection({"--hardware-acceleration="}) ==
                "--hardware-acceleration takes off, basic or full" &&
            rejection({"--hardware-acceleration=Basic"}) ==
                "--hardware-acceleration takes off, basic or full",
        "a level that is not off, basic or full is refused"
    );
    expect(
        rejection({"--hardware-acceleration", "--no-hardware-acceleration"}) ==
                "--hardware-acceleration and --no-hardware-acceleration cannot be used together" &&
            rejection({"--no-hardware-acceleration", "--skip-intro", "--hardware-acceleration"}) ==
                "--hardware-acceleration and --no-hardware-acceleration cannot be used together",
        "both acceleration flags are refused, in either order"
    );
    expect(
        rejection({"--hardware-acceleration=basic", "--hardware-acceleration=full"}) ==
                "--hardware-acceleration=basic and --hardware-acceleration=full cannot be used "
                "together" &&
            rejection({"--hardware-acceleration=basic", "--hardware-acceleration"}) ==
                "--hardware-acceleration and --hardware-acceleration=basic cannot be used "
                "together" &&
            rejection({"--no-hardware-acceleration", "--hardware-acceleration=basic"}) ==
                "--hardware-acceleration=basic and --no-hardware-acceleration cannot be used "
                "together",
        "flags that name different levels are refused"
    );
    expect(
        rejection({"--renderer=legacy-3d", "--hardware-acceleration=basic"}) ==
                "--hardware-acceleration=basic and --renderer=legacy-3d cannot be used "
                "together" &&
            rejection({"--renderer=software", "--renderer=legacy-3d"}) ==
                "--renderer=legacy-3d and --renderer=software cannot be used together" &&
            rejection({"--no-hardware-acceleration", "--renderer=hardware-2d"}) ==
                "--no-hardware-acceleration and --renderer=hardware-2d cannot be used together",
        "flags that name different renderers are refused"
    );
    expect(
        parse({"--hardware-acceleration", "--hardware-acceleration"}).renderer ==
                Renderer::full_3d &&
            parse({"--hardware-acceleration=off", "--no-hardware-acceleration"}).renderer ==
                Renderer::software &&
            parse({"--hardware-acceleration", "--hardware-acceleration=full"}).renderer ==
                Renderer::full_3d &&
            parse({"--renderer=full-3d", "--hardware-acceleration"}).renderer ==
                Renderer::full_3d &&
            parse({"--hardware-acceleration=basic", "--renderer=hardware-2d"}).renderer ==
                Renderer::hardware_2d &&
            parse({"--renderer=legacy-3d", "--hardware-acceleration=full"}).renderer ==
                Renderer::full_3d &&
            parse({"--renderer=full-3d", "--renderer=legacy-3d"}).renderer == Renderer::full_3d,
        "flags that name one renderer are taken"
    );
    expect(
        parse({"--headless-check", "--no-hardware-acceleration"}).renderer == Renderer::software &&
            parse({"--headless-check", "--hardware-acceleration"}).headless_check &&
            parse({"--headless-check", "--renderer=legacy-3d"}).renderer == Renderer::full_3d,
        "a headless run takes any renderer flag"
    );
    expect(
        oa::app::hardware_acceleration_asked(plain, HardwareAcceleration::basic) ==
                HardwareAcceleration::basic &&
            oa::app::hardware_acceleration_asked(plain, HardwareAcceleration::off) ==
                HardwareAcceleration::off &&
            oa::app::renderer_asked(plain, Renderer::hardware_2d) == Renderer::hardware_2d,
        "without a flag the setting decides"
    );
    expect(
        oa::app::hardware_acceleration_asked(
            parse({"--hardware-acceleration"}), HardwareAcceleration::off
        ) == HardwareAcceleration::full &&
            oa::app::hardware_acceleration_asked(
                parse({"--hardware-acceleration=basic"}), HardwareAcceleration::off
            ) == HardwareAcceleration::basic &&
            oa::app::hardware_acceleration_asked(
                parse({"--no-hardware-acceleration"}), HardwareAcceleration::full
            ) == HardwareAcceleration::off &&
            oa::app::renderer_asked(parse({"--renderer=legacy-3d"}), Renderer::software) ==
                Renderer::full_3d &&
            oa::app::renderer_asked(parse({"--legacy-3d"}), Renderer::software) ==
                Renderer::software &&
            oa::app::renderer_asked(parse({"--hardware-acceleration"}), Renderer::software) ==
                Renderer::full_3d,
        "a flag decides over the setting"
    );
    expect(!plain.force_capable, "no --force-capable, none given");
    expect(
        parse({"--check-engine-settings", "--force-capable"}).force_capable,
        "--force-capable goes with --check-engine-settings"
    );
    expect(
        parse({"--check-kill-board", "--force-capable"}).force_capable,
        "--force-capable goes with --check-kill-board"
    );
    expect(
        parse({"--check-build-preview", "--force-capable"}).force_capable,
        "--force-capable goes with --check-build-preview"
    );
    expect(
        parse({"--check-dialog-backdrop", "--force-capable"}).force_capable,
        "--force-capable goes with --check-dialog-backdrop"
    );
    expect(
        parse({"--check-render-corpus", "digests.tsv", "--force-capable"}).force_capable,
        "--force-capable goes with --check-render-corpus"
    );
    expect(
        parse({"--check-underwater-features", "--force-capable"}).force_capable,
        "--force-capable goes with --check-underwater-features"
    );
    expect(
        parse({"--check-photo", "--force-capable"}).force_capable,
        "--force-capable goes with --check-photo"
    );
    expect(
        parse({"--check-largest-map", "--force-capable"}).force_capable,
        "--force-capable goes with --check-largest-map"
    );
    expect(
        parse({"--game", "kingdoms", "--input-events", "steps.json", "--force-capable"})
            .force_capable,
        "--force-capable goes with a Kingdoms run of scripted input"
    );
    expect(
        rejection({"--force-capable"}) ==
                "--force-capable is accepted only with --bench, --check-render-tiers, "
                "--check-build-preview, --check-dialog-backdrop, --check-render-corpus, "
                "--check-engine-settings, --check-kill-board, --check-photo, "
                "--check-underwater-features and --check-largest-map, and with "
                "--input-events in Kingdoms" &&
            rejection({"--force-capable", "--check-navigation"}) ==
                "--force-capable is accepted only with --bench, --check-render-tiers, "
                "--check-build-preview, --check-dialog-backdrop, --check-render-corpus, "
                "--check-engine-settings, --check-kill-board, --check-photo, "
                "--check-underwater-features and --check-largest-map, and with "
                "--input-events in Kingdoms",
        "--force-capable is refused without a check that takes it"
    );
    // A made-up monitor for checks: kept as named, for unattended runs only.
    expect(plain.display_modes.empty(), "no --display-modes, the display's own");
    expect(
        parse({"--check-frontend-controls", "--display-modes", "3840x2160@60,2560x1440@60"})
                    .display_modes == "3840x2160@60,2560x1440@60" &&
            parse({"--snapshot", "menu.ppm", "--display-modes", "none"}).display_modes == "none",
        "--display-modes names a made-up monitor for a check or a snapshot"
    );
    expect(
        rejection({"--display-modes", "3840x2160"}) ==
            "--display-modes is accepted only with checks, snapshots, benchmarks and frame "
            "limits",
        "--display-modes is refused for a player's run"
    );
    expect(
        rejection({"--check-frontend-controls", "--display-modes", "3840X2160"}) ==
            "--display-modes expects WIDTHxHEIGHT[@RATE][/DENSITY] modes separated by commas, "
            "or none",
        "--display-modes refuses a mode it cannot read"
    );
    expect(
        rejection({"--max-fps", "1001"}) ==
            "--max-fps expects 0 for no limit, or frames a second from 30 through 1000",
        "--max-fps refuses a rate above 1000"
    );
    expect(
        rejection({"--max-fps", "29"}) ==
            "--max-fps expects 0 for no limit, or frames a second from 30 through 1000",
        "--max-fps refuses a rate at which a frame may run two ticks"
    );
    expect(oa::app::kLowestMaxFramesPerSecond == 30, "the lowest rate is the tick rate");
    expect(
        parse({"--max-fps", "30"}).max_frames_per_second == oa::app::kLowestMaxFramesPerSecond,
        "--max-fps takes its lowest rate, a frame a tick"
    );
    const auto framed = parse(
        {"--headless-check",
         "--match-ticks",
         "60",
         "--frame-rate",
         "120",
         "--frame-log",
         "run.frames",
         "--scroll-camera",
         "--march",
         "--follow",
         "--frame-clock",
         "4294965296"}
    );
    expect(framed.frame_rate && *framed.frame_rate == 120, "--frame-rate takes its rate");
    expect(
        framed.frame_log == "run.frames" && framed.scroll_camera && framed.march && framed.follow &&
            framed.frame_clock_ms == 4294965296U,
        "--frame-log, --scroll-camera, --march, --follow and --frame-clock go with --frame-rate"
    );
    expect(
        !plain.frame_rate && plain.frame_log.empty() && !plain.scroll_camera && !plain.march &&
            !plain.follow && !plain.frame_clock_ms,
        "no frame-by-frame run without the flags"
    );
    expect(
        rejection(
            {"--headless-check", "--match-ticks", "60", "--frame-rate", "30", "--frame-clock", "-1"}
        ) == "--frame-clock expects milliseconds from 0 through 1000000000000",
        "--frame-clock refuses a negative time"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--frame-rate",
             "30",
             "--frame-clock",
             "1000000000001"}
        ) == "--frame-clock expects milliseconds from 0 through 1000000000000",
        "--frame-clock refuses a time past its latest"
    );
    expect(
        rejection({"--headless-check", "--match-ticks", "60", "--frame-rate", "0"}) ==
            "--frame-rate expects frames a second from 1 through 1000",
        "--frame-rate refuses 0"
    );
    expect(
        rejection({"--headless-check", "--frame-rate", "60"}) ==
            "--frame-rate draws a headless skirmish of --match-ticks ticks",
        "--frame-rate needs --match-ticks"
    );
    expect(
        parse({"--headless-check", "--match-ticks", "60", "--combat", "4", "--busy-combat"})
                .busy_combat &&
            !plain.busy_combat,
        "--busy-combat goes with --combat"
    );
    expect(
        rejection({"--headless-check", "--match-ticks", "60", "--busy-combat"}) ==
            "--busy-combat needs --combat",
        "--busy-combat needs --combat"
    );
    const auto staged_headless =
        parse({"--headless-check", "--match-ticks", "60", "--stage", "s.stage"});
    expect(
        staged_headless.stage_file == oa::app::fs::path("s.stage") &&
            staged_headless.headless_check && staged_headless.fixed_clock &&
            staged_headless.match_ticks == 60u && plain.stage_file.empty(),
        "--stage names the file a headless skirmish stages"
    );
    const auto staged_ticks = parse({"--match-ticks", "60", "--stage", "s.stage"});
    expect(
        staged_ticks.stage_file == staged_headless.stage_file && staged_ticks.match_ticks == 60u &&
            !staged_ticks.headless_check,
        "--stage preserves the staged --match-ticks launch without an explicit headless flag"
    );
    expect(
        rejection({"--headless-check", "--stage", "s.stage"}) ==
            "--stage needs a headless --match-ticks skirmish or --showcase skirmish-battle",
        "--stage needs --match-ticks"
    );
    expect(
        rejection(
            {"--headless-check", "--match-ticks", "60", "--load", "a.sav", "--stage", "s.stage"}
        ) == "--stage needs a headless --match-ticks skirmish or --showcase skirmish-battle",
        "--stage does not stage a loaded game"
    );
    for (const auto& arguments : std::vector<std::vector<const char*>>{
             {"--stage", "s.stage"},
             {"--bench", "low.bench", "--stage", "s.stage"},
             {"--showcase", "arm-first-mission", "--stage", "s.stage"},
             {"--showcase", "base-construction", "--stage", "s.stage"},
             {"--showcase", "skirmish-battle", "--stage", "s.stage", "--headless-check"},
             {"--showcase", "skirmish-battle", "--stage", "s.stage", "--load", "a.sav"},
             {"--showcase",
              "skirmish-battle",
              "--stage",
              "s.stage",
              "--campaign",
              "Arm Campaign",
              "--mission",
              "0"},
         })
        expect(
            rejection(arguments) ==
                "--stage needs a headless --match-ticks skirmish or --showcase skirmish-battle",
            "--stage refuses other launches and conflicting showcase options"
        );
    expect(
        parse({"--headless-check", "--match-ticks", "60", "--weapon-fire-check", "WIDE"})
                .weapon_fire_check == "WIDE",
        "--weapon-fire-check names the type"
    );
    expect(
        rejection({"--headless-check", "--weapon-fire-check", "WIDE"}) ==
            "--weapon-fire-check fires in a headless skirmish of --match-ticks ticks",
        "--weapon-fire-check needs --match-ticks"
    );
    expect(
        rejection({"--match-ticks", "60", "--weapon-fire-check", "WIDE"}) ==
            "--weapon-fire-check fires in a headless skirmish of --match-ticks ticks",
        "--weapon-fire-check needs --headless-check"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--load",
             "a.sav",
             "--weapon-fire-check",
             "WIDE"}
        ) == "--weapon-fire-check fires in a headless skirmish of --match-ticks ticks",
        "--weapon-fire-check does not fire a loaded game"
    );
    expect(
        rejection({"--headless-check", "--match-ticks", "60", "--march"}) ==
            "--frame-log, --scroll-camera, --march, --follow and --frame-clock need --frame-rate",
        "--march needs --frame-rate"
    );
    expect(
        rejection({"--headless-check", "--match-ticks", "60", "--follow"}) ==
            "--frame-log, --scroll-camera, --march, --follow and --frame-clock need --frame-rate",
        "--follow needs --frame-rate"
    );
    expect(
        rejection({"--headless-check", "--match-ticks", "60", "--frame-clock", "0"}) ==
            "--frame-log, --scroll-camera, --march, --follow and --frame-clock need --frame-rate",
        "--frame-clock needs --frame-rate"
    );
    const auto brain_match = parse(
        {"--headless-check",
         "--match-ticks",
         "60",
         "--brain-match",
         "builtin,builtin",
         "--brain-levels",
         "easy,hard",
         "--brain-map",
         "Ashap Plateau"}
    );
    expect(
        brain_match.brain_match == "builtin,builtin" && brain_match.brain_levels == "easy,hard" &&
            brain_match.brain_map == "Ashap Plateau",
        "a brain match stores its three options"
    );
    expect(
        rejection({"--brain-levels", "easy,hard"}) == "--brain-levels needs --brain-match",
        "--brain-levels needs --brain-match"
    );
    const auto sided_match = [](const char* sides) {
        return std::vector<const char*>{
            "--headless-check",
            "--match-ticks",
            "60",
            "--brain-match",
            "builtin,builtin",
            "--brain-map",
            "Ashap Plateau",
            "--brain-sides",
            sides
        };
    };
    expect(
        parse(sided_match("2,2")).brain_sides == "2,2" && brain_match.brain_sides.empty(),
        "--brain-sides stores the seats' sides, and is empty without it"
    );
    expect(
        rejection({"--brain-sides", "1,0"}) == "--brain-sides needs --brain-match" &&
            rejection(sided_match("1")) == "--brain-sides expects two sides" &&
            rejection(sided_match("1,core")) ==
                "--brain-sides: a side is a whole number from 0 through 255",
        "--brain-sides needs a brain match and two side numbers"
    );
    const auto timed_match = parse(
        {"--headless-check",
         "--match-ticks",
         "60",
         "--brain-match",
         "builtin,builtin",
         "--brain-map",
         "Ashap Plateau",
         "--brain-match-millis",
         "10000"}
    );
    expect(
        timed_match.brain_match_millis == 10000u && !brain_match.brain_match_millis,
        "--brain-match-millis stores the brain match seats' turn limit, and is unset without it"
    );
    expect(
        rejection({"--brain-match-millis", "10000"}) ==
                "--brain-match-millis needs --brain-match" &&
            rejection(
                {"--headless-check",
                 "--match-ticks",
                 "60",
                 "--brain-match",
                 "builtin,builtin",
                 "--brain-map",
                 "Ashap Plateau",
                 "--brain-match-millis",
                 "0"}
            ) == "--brain-match-millis takes a number of milliseconds from 1 through 10000" &&
            rejection(
                {"--headless-check",
                 "--match-ticks",
                 "60",
                 "--brain-match",
                 "builtin,builtin",
                 "--brain-map",
                 "Ashap Plateau",
                 "--brain-match-millis",
                 "10001"}
            ) == "--brain-match-millis takes a number of milliseconds from 1 through 10000" &&
            rejection(
                {"--headless-check",
                 "--match-ticks",
                 "60",
                 "--brain-match",
                 "builtin,builtin",
                 "--brain-map",
                 "Ashap Plateau",
                 "--brain-match-millis"}
            ) == "--brain-match-millis requires a value",
        "--brain-match-millis needs a brain match and a limit from 1 through 10 seconds"
    );
    const auto shot_match = [](const std::vector<const char*>& more) {
        std::vector<const char*> line{
            "--headless-check",
            "--match-ticks",
            "60",
            "--brain-match",
            "builtin,builtin",
            "--brain-map",
            "Ashap Plateau"
        };
        line.insert(line.end(), more.begin(), more.end());
        return line;
    };
    const auto world_shots = parse(shot_match(
        {"--world-shots", "shots", "--world-shot-ticks", "18000", "--world-shot-scale", "4"}
    ));
    expect(
        world_shots.world_shots == std::filesystem::path("shots") &&
            world_shots.world_shot_ticks == 18000u && world_shots.world_shot_scale == 4 &&
            brain_match.world_shots.empty() && !brain_match.world_shot_ticks &&
            !brain_match.world_shot_scale,
        "--world-shots stores its folder, spacing and scale, and all are unset without it"
    );
    expect(
        rejection({"--headless-check", "--match-ticks", "60", "--world-shots", "shots"}) ==
                "--world-shots needs --brain-match" &&
            rejection(shot_match({"--world-shot-ticks", "18000"})) ==
                "--world-shot-ticks needs --world-shots" &&
            rejection(shot_match({"--world-shot-scale", "2"})) ==
                "--world-shot-scale needs --world-shots",
        "--world-shots needs a brain match, and its companions need it"
    );
    expect(
        rejection(shot_match({"--world-shots", "shots", "--world-shot-ticks", "0"})) ==
                "--world-shot-ticks takes a number of ticks from 1 through 4294967295" &&
            rejection(shot_match({"--world-shots", "shots", "--world-shot-ticks", "4294967296"})) ==
                "--world-shot-ticks takes a number of ticks from 1 through 4294967295" &&
            rejection(shot_match({"--world-shots", "shots", "--world-shot-scale", "3"})) ==
                "--world-shot-scale takes 1, 2, 4 or 8" &&
            rejection(shot_match({"--world-shots", "shots", "--world-shot-scale", "16"})) ==
                "--world-shot-scale takes 1, 2, 4 or 8",
        "--world-shot-ticks takes a spacing of at least one tick, and --world-shot-scale 1, 2, 4 "
        "or 8"
    );
    expect(parse({"--brain-lab", "lab.yaml"}).brain_lab == "lab.yaml", "--brain-lab in a window");
    expect(
        parse({"--headless-check", "--match-ticks", "60", "--brain-lab", "lab.yaml"}).brain_lab ==
            "lab.yaml",
        "--brain-lab headless"
    );
    expect(
        rejection({"--headless-check", "--brain-lab", "lab.yaml"}) ==
            "--brain-lab needs --match-ticks with --headless-check",
        "a headless --brain-lab needs --match-ticks"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--brain-lab",
             "lab.yaml",
             "--brain-match",
             "builtin,builtin",
             "--brain-map",
             "Ashap Plateau"}
        ) == "--brain-lab cannot be used with --brain-match",
        "--brain-lab and --brain-match"
    );
    expect(
        rejection({"--brain-lab", "lab.yaml", "--load", "a.sav"}) ==
            "--brain-lab cannot be used with --load",
        "--brain-lab and --load"
    );
    expect(
        rejection({"--brain-map", "Ashap Plateau"}) == "--brain-map needs --brain-match",
        "--brain-map needs --brain-match"
    );
    expect(
        rejection({"--brain-shadow-sections", "build,attack"}) ==
            "--brain-shadow-sections needs --brain-shadow",
        "--brain-shadow-sections needs --brain-shadow"
    );
    expect(
        rejection({"--brain-shadow-log", "shadow-logs"}) ==
            "--brain-shadow-log needs --brain-shadow",
        "--brain-shadow-log needs --brain-shadow"
    );
    expect(
        rejection({"--brain-shadow", ""}) == "--brain-shadow requires a value",
        "an empty shadow brain is refused"
    );
    expect(
        rejection({"--brain-shadow-sections", ""}) == "--brain-shadow-sections requires a value",
        "an empty shadow section list is refused"
    );
    expect(
        rejection({"--brain-shadow-log", ""}) == "--brain-shadow-log requires a value",
        "an empty shadow log folder is refused"
    );
    {
        const auto shadow = parse(
            {"--brain-shadow",
             "steady-commander",
             "--brain-shadow-sections",
             "build,attack",
             "--brain-shadow-log",
             "shadow-logs"}
        );
        expect(
            shadow.brain_shadow == "steady-commander" &&
                shadow.brain_shadow_sections == "build,attack" &&
                shadow.brain_shadow_log == "shadow-logs",
            "a shadow run stores its three options"
        );
    }
    expect(
        rejection({"--brain-trace", "log.txt"}) == "--brain-trace needs --headless-check",
        "--brain-trace needs --headless-check"
    );
    expect(
        rejection({"--headless-check", "--brain-trace", "log.txt"}) ==
            "--brain-trace needs --match-ticks",
        "--brain-trace needs --match-ticks"
    );
    expect(
        rejection({"--brain-record", "records.txt"}) == "--brain-record needs --headless-check",
        "--brain-record needs --headless-check"
    );
    expect(
        rejection({"--headless-check", "--brain-record", "records.txt"}) ==
            "--brain-record needs --match-ticks",
        "--brain-record needs --match-ticks"
    );
    expect(
        rejection({"--brain-trace"}) == "--brain-trace requires a value",
        "--brain-trace requires a value"
    );
    expect(
        rejection({"--brain-trace", ""}) == "--brain-trace requires a value",
        "an empty brain log path is refused"
    );
    expect(
        rejection({"--brain-record"}) == "--brain-record requires a value",
        "--brain-record requires a value"
    );
    expect(
        rejection({"--brain-record", ""}) == "--brain-record requires a value",
        "an empty record path is refused"
    );
    expect(
        rejection({"--brain-turn-times"}) == "--brain-turn-times needs --brain-record",
        "--brain-turn-times needs --brain-record"
    );
    expect(
        rejection({"--order-log", "orders.jsonl"}) == "--order-log needs --headless-check",
        "--order-log needs --headless-check"
    );
    expect(
        rejection({"--headless-check", "--order-log", "orders.jsonl"}) ==
            "--order-log needs --match-ticks",
        "--order-log needs --match-ticks"
    );
    expect(
        rejection({"--order-log"}) == "--order-log requires a value", "--order-log requires a value"
    );
    expect(
        rejection({"--order-log", ""}) == "--order-log requires a value",
        "an empty order log path is refused"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--order-log",
             "orders.jsonl",
             "--load",
             "a.sav"}
        ) == "--order-log cannot be used with --load",
        "--order-log and --load"
    );
    {
        const auto logged = parse(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--brain-trace",
             "log.txt",
             "--brain-record",
             "records.txt",
             "--brain-turn-times",
             "--order-log",
             "orders.jsonl"}
        );
        expect(
            logged.brain_trace == "log.txt" && logged.brain_record == "records.txt" &&
                logged.brain_turn_times && logged.order_log == "orders.jsonl",
            "the brain log, the record file and the order log are stored"
        );
    }
    expect(
        rejection({"--brain-match", "x,y"}) == "--brain-match needs --headless-check",
        "--brain-match needs --headless-check"
    );
    expect(
        rejection({"--headless-check", "--brain-match", "x,y", "--brain-map", "Ashap Plateau"}) ==
            "--brain-match needs --match-ticks",
        "--brain-match needs --match-ticks"
    );
    expect(
        rejection({"--headless-check", "--match-ticks", "60", "--brain-match", "x,y"}) ==
            "--brain-match needs --brain-map",
        "--brain-match needs --brain-map"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin"}
        ) == "--brain-match expects two seats",
        "--brain-match expects two seats"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin",
             "--brain-levels",
             "silly,hard"}
        ) == "--brain-levels: a built-in level is easy, medium or hard",
        "a built-in level is easy, medium or hard"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--stage",
             "s.stage",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin"}
        ) == "--brain-match cannot be used with --stage",
        "--brain-match cannot be used with --stage"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--combat",
             "4",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin"}
        ) == "--brain-match cannot be used with --combat",
        "--brain-match cannot be used with --combat"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--load",
             "a.sav",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin"}
        ) == "--brain-match cannot be used with --load",
        "--brain-match cannot be used with --load"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--save-after",
             "30",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin"}
        ) == "--brain-match cannot be used with --save-after",
        "--brain-match cannot be used with --save-after"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--campaign",
             "Arm Campaign",
             "--mission",
             "0",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin"}
        ) == "--brain-match cannot be used with --campaign",
        "--brain-match cannot be used with --campaign"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--frame-rate",
             "30",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin"}
        ) == "--brain-match cannot be used with --frame-rate",
        "--brain-match cannot be used with --frame-rate"
    );
    expect(
        rejection(
            {"--headless-check",
             "--match-ticks",
             "60",
             "--benchmark",
             "10",
             "--brain-map",
             "Ashap Plateau",
             "--brain-match",
             "builtin,builtin"}
        ) == "--brain-match cannot be used with --benchmark",
        "--brain-match cannot be used with --benchmark"
    );

    // Without an extension the engine knows none of an extension's options.
    for (const char* flag : {"--extra", "--quiet-extra", "--not-an-option"})
        expect(rejection({flag}) == std::string("unknown option: ") + flag, flag);
    expect(
        parse({"--check-multiplayer-menu"}).check_multiplayer_menu,
        "the multiplayer menu check is still an option"
    );
    // Nor the game's reserved switches: the first one stops the start.
    for (const char* flag : {"-n1", "-hHost", "-y", "-t60", "-e5", "-p12", "-c"})
        expect(
            rejection({"-s", flag}) == std::string("-") + flag[1] + " is not handled by this build",
            flag
        );
    expect(parse({"-s", "-w"}).launch.system_sound == 1, "the other game switches still apply");
    // -h with a word after it is the game's -h NAME, not the help flag.
    expect(
        rejection({"-h", "Name"}) == "-h is not handled by this build", "-h NAME is a game switch"
    );
    // A language word of any length starts the game with its first 63
    // characters; the switches after it still apply.
    const std::string language(80, 'l');
    const auto long_word = parse({language.c_str(), "-s"});
    expect(
        std::string_view(long_word.launch.language).size() == 63 &&
            long_word.launch.playback_suppressed == 1,
        "a long language word is not refused"
    );

    // An extension's options take their values and imply engine options.
    {
        TestExtension state;
        const auto table = test_extension(state);
        const auto extra = parse({"--extra", "value", "--seed", "3"}, table);
        expect(
            state.extra == "value" && extra.seed == 3u, "the extension takes its option's value"
        );
        expect(
            extra.headless_check && extra.fixed_clock && extra.unattended,
            "an extension option implies --headless-check and an unattended run"
        );
        expect(
            rejection({"--extra"}, table) == "--extra requires a value", "its value is required"
        );
    }
    {
        TestExtension state;
        const auto table = test_extension(state);
        const auto quiet = parse({"--quiet-extra"}, table);
        expect(
            state.quiet && quiet.skip_intro && !quiet.headless_check && !quiet.unattended,
            "an extension option implies --skip-intro alone"
        );
        expect(
            rejection({"--unknown"}, table) == "unknown option: --unknown",
            "options neither knows are refused"
        );
    }
    {
        TestExtension state;
        const auto table = test_extension(state);
        expect(
            rejection({"--quiet-extra", "--extra", "x"}, table) ==
                "--extra and --quiet-extra are used apart",
            "the extension checks its options after the engine's"
        );
    }
    {
        // The switches it takes run and skip the intro; the ones it does not
        // are still refused, and -r gives its reason.
        TestExtension state;
        const auto table = test_extension(state);
        const auto switched = parse({"-y"}, table);
        expect(
            state.switches_taken == 1 && switched.launch.skip_intro != 0,
            "the extension takes -y and asks for the intro skip"
        );
        expect(
            rejection({"-t60"}, table) == "-t is not handled by this build",
            "a reserved switch the extension leaves is refused"
        );
    }

    expect(parse({"--draw-threads", "1"}).draw_threads == 1u, "--draw-threads takes one thread");
    expect(parse({"--draw-threads", "32"}).draw_threads == 32u, "--draw-threads takes 32 threads");
    expect(
        rejection({"--draw-threads", "0"}).find("--draw-threads") == 0,
        "no drawing threads at all is refused"
    );
    expect(
        rejection({"--draw-threads", "33"}).find("--draw-threads") == 0,
        "more drawing threads than the pool runs is refused"
    );
    expect(
        rejection({"--draw-threads", "4x"}).find("--draw-threads") == 0,
        "trailing text after a thread count is refused"
    );
    expect(parse({"--seed", "0"}).seed == 0u, "a zero seed is a seed");
    expect(parse({"--seed", "4294967295"}).seed == 4294967295u, "the widest seed fits");
    expect(
        rejection({"--seed", "4294967296"}).find("--seed") == 0, "a seed past 32 bits is refused"
    );
    expect(rejection({"--seed", "-1"}).find("--seed") == 0, "a negative seed is refused");
    expect(
        rejection({"--seed", "12x"}).find("--seed") == 0, "trailing text after a seed is refused"
    );
    expect(
        rejection({"--trace-digest"}) == "--trace-digest requires a value",
        "the stream needs a file"
    );
    expect(
        rejection({"--trace-digest", ""}) == "--trace-digest requires a value",
        "an empty file name is refused"
    );
    expect(
        rejection({"--trace-units", "run.units"}) == "--trace-units needs --trace-digest",
        "a unit dump needs the stream"
    );

    expect(
        parse({}).game_dir.empty() && !parse({}).choose_game_dir,
        "no game directory until one is passed"
    );
    expect(
        parse({"--game-dir", "Jeux vid\xc3\xa9o"}).game_dir ==
            oa::app::path_from_utf8("Jeux vid\xc3\xa9o"),
        "--game-dir takes a UTF-8 path"
    );
    expect(parse({"--choose-game-dir"}).choose_game_dir, "--choose-game-dir asks for the folder");
    expect(
        parse({}).mod_file.empty() && !parse({}).print_profile &&
            !parse({}).accept_unimplemented_hacks,
        "no mod profile until one is passed"
    );
    expect(
        parse({"--mod", "mods/x/oamod.yaml"}).mod_file ==
            oa::app::path_from_utf8("mods/x/oamod.yaml"),
        "--mod takes a profile file"
    );
    expect(
        parse({"--mod", "a.oamod", "--print-profile", "--accept-unimplemented-hacks"})
            .print_profile,
        "--print-profile prints the --mod profile"
    );
    expect(
        parse({"--game-dir", "ta", "--print-profile"}).print_profile,
        "--print-profile prints the game folder's profile"
    );
    expect(
        rejection({"--print-profile"}) ==
            "--print-profile needs --mod FILE, --mod-dir PATH or --game-dir PATH",
        "--print-profile needs a profile to print"
    );
    expect(
        rejection({"--accept-unimplemented-hacks"}) ==
            "--accept-unimplemented-hacks needs a mod: --mod, --mod-dir, --game-dir or "
            "--print-profile",
        "--accept-unimplemented-hacks needs a profile"
    );
    expect(rejection({"--mod"}) == "--mod requires a value", "--mod needs a file");
    expect(
        parse({"--mod-dir", "mods/x"}).mod_dir == oa::app::path_from_utf8("mods/x"),
        "--mod-dir takes a mod folder"
    );
    expect(parse({"--base-game"}).base_game, "--base-game plays without the remembered mod");
    expect(
        parse({"--content", "totala:campaign,core-contingency"}).content ==
            "totala:campaign,core-contingency",
        "--content names a base game and its expansions for the run"
    );
    expect(parse({"--content", "totala"}).content == "totala", "--content names a base game alone");
    expect(
        rejection({"--content", "totala:ridge"}) == "--content names an unknown expansion: ridge",
        "--content refuses an unknown expansion"
    );
    expect(
        rejection({"--content", "campaign"}) ==
            "--content names an expansion as the base game: campaign",
        "--content refuses an expansion as the base game"
    );
    expect(
        rejection({"--content", "totala-demo:music"}) ==
            "--content: music does not extend totala-demo",
        "--content refuses an expansion the base game does not take"
    );
    expect(
        rejection({"--base-game", "--mod-dir", "mods/x"}) ==
            "--base-game and --mod-dir cannot be used together",
        "--base-game and --mod-dir exclude each other"
    );
    const char* data_folder = "Donn\xc3\xa9"
                              "es";
    expect(
        !parse({}).data_dir &&
            parse({"--data-dir", data_folder}).data_dir == oa::app::path_from_utf8(data_folder),
        "--data-dir takes a UTF-8 path; without it the platform's data folder is used"
    );
    expect(rejection({"--data-dir"}) == "--data-dir requires a value", "--data-dir needs a folder");
    const char* own_folder = "Mes jeux \xc3\xa0 moi";
    expect(
        !parse({}).user_folder &&
            parse({"--user-folder", own_folder}).user_folder == oa::app::path_from_utf8(own_folder),
        "--user-folder takes a UTF-8 path; without it the preferences or Documents decide"
    );
    expect(
        rejection({"--user-folder"}) == "--user-folder requires a value",
        "--user-folder needs a folder"
    );
    expect(
        rejection({"--choose-game-dir", "--game-dir", "ta"}) ==
            "--choose-game-dir and --game-dir cannot be used together",
        "--choose-game-dir does not take a folder"
    );
    expect(
        !parse({}).unattended && !parse({"--skip-intro", "--mute"}).unattended,
        "an interactive start may ask for the folder"
    );
#ifdef _WIN32
    expect(
        parse({}).start_full_screen && parse({"--skip-intro", "--mute"}).start_full_screen,
        "a player's run on Windows starts full screen"
    );
#else
    expect(!parse({}).start_full_screen, "a player's run elsewhere starts in a window");
#endif
    expect(
        !parse({"-d"}).start_full_screen && !parse({"-dx"}).start_full_screen,
        "-d keeps a player's run in a window"
    );
    expect(
        parse({"-df"}).start_full_screen && parse({"/DF"}).start_full_screen,
        "-df starts a player's run full screen on every system"
    );
    expect(
        parse({"-d"}).skip_intro && !parse({"-df"}).skip_intro && !parse({}).skip_intro,
        "-d skips the intro, as 3.1c's window does; -df plays it"
    );
    expect(
        !parse({"--headless-check"}).start_full_screen &&
            !parse({"--frames", "10"}).start_full_screen &&
            !parse({"-df", "--frames", "10"}).start_full_screen,
        "an unattended run keeps a window"
    );
    std::vector<std::vector<const char*>> scripted_runs{
        {"--headless-check"},        {"--check-navigation"},        {"--check-multiplayer-menu"},
        {"--check-load-save"},       {"--check-frontend-controls"}, {"--check-scroll-bars"},
        {"--check-engine-settings"}, {"--check-registered-kit"},    {"--check-kit-gallery"},
        {"--check-simulation-hash"}, {"--check-user-folder"},       {"--check-mod-switch"},
        {"--check-mod-warning"},     {"--check-renderer-ladder"},   {"--check-briefing-narration"},
        {"--check-render-tiers"},    {"--benchmark", "60"},         {"--frames", "120"},
        {"--snapshot", "frame.ppm"}, {"--bench", "low.bench"},
    };
    for (auto scripted : scripted_runs) {
        expect(parse(scripted).unattended, scripted.front());
        scripted.push_back("--choose-game-dir");
        expect(rejection(scripted).find("--choose-game-dir opens a dialog") == 0, scripted.front());
    }

    const auto inspection = parse({"--experimental-3d"});
    expect(
        inspection.experimental_3d && !inspection.headless_check && !inspection.fixed_clock &&
            !inspection.unattended && !inspection.skip_intro,
        "--experimental-3d keeps the ordinary interactive launch"
    );
    expect(
        rejection({"--experimental-3d", "--choose-game-dir"}).empty(),
        "the experimental camera allows the player's folder chooser"
    );

    const auto live = parse({"--check-live-renderer"});
    expect(
        live.check_live_renderer && live.experimental_3d && live.headless_check &&
            live.fixed_clock && live.unattended && live.skip_intro,
        "--check-live-renderer exercises the experimental renderer offscreen"
    );
    expect(
        rejection({"--render-script", "film.oascript", "--check-live-renderer"}) ==
            "--render-script cannot be used with --check-live-renderer",
        "the live renderer check cannot be combined with a director render"
    );

    const auto proof = parse({"--check-renderer-proof", "--snapshot", "local/proof"});
    expect(
        proof.check_renderer_proof && proof.headless_check && proof.fixed_clock &&
            proof.unattended && proof.skip_intro && proof.snapshot == "local/proof",
        "--check-renderer-proof is an offscreen, fixed-clock and unattended run"
    );
    expect(
        rejection({"--render-script", "film.oascript", "--check-renderer-proof"}) ==
            "--render-script cannot be used with --check-renderer-proof",
        "the renderer proof cannot be combined with a director render"
    );
    // The render tiers check draws in a window on the fixed clock, with
    // nobody there; --force-capable goes with it alone.
    const auto tiers = parse({"--check-render-tiers"});
    expect(
        tiers.check_render_tiers && tiers.fixed_clock && tiers.unattended &&
            !tiers.headless_check && !tiers.force_capable,
        "--check-render-tiers is a windowed, fixed-clock and unattended run"
    );
    // The pad controls check plays in a window on the fixed clock, with
    // nobody there.
    const auto pads = parse({"--check-pad-controls"});
    expect(
        pads.check_pad_controls && pads.fixed_clock && pads.unattended && !pads.headless_check,
        "--check-pad-controls is a windowed, fixed-clock and unattended run"
    );
    const auto inactive_loop = parse({"--check-running-while-inactive"});
    expect(
        inactive_loop.check_running_while_inactive && inactive_loop.fixed_clock &&
            inactive_loop.unattended && !inactive_loop.headless_check,
        "--check-running-while-inactive is a windowed, fixed-clock and unattended run"
    );
    expect(
        rejection({"--check-running-while-inactive", "--headless-check"}) ==
            "--check-running-while-inactive keeps a window and cannot be used with "
            "--headless-check",
        "--check-running-while-inactive keeps a window"
    );
    expect(
        parse({"--check-render-tiers", "--force-capable"}).force_capable,
        "--force-capable takes the renderer as capable for the render tiers check"
    );
    const auto tiers_mission = parse(
        {"--check-render-tiers", "--force-capable", "--campaign", "Arm Campaign", "--mission", "0"}
    );
    expect(
        tiers_mission.check_render_tiers && !tiers_mission.headless_check &&
            tiers_mission.campaign == "Arm Campaign" && tiers_mission.campaign_mission == 0U,
        "the render tiers check takes a campaign mission for data with no skirmish map"
    );
    expect(
        !parse({"--check-match-layers"}).check_render_tiers && !parse({}).force_capable,
        "no render tiers check and no forced renderer unasked"
    );
    expect(
        rejection({"--check-render-tiers", "--headless-check"}) ==
            "--check-render-tiers draws in a window and cannot be used with --headless-check",
        "the render tiers check is not headless"
    );
    expect(
        rejection({"--force-capable"}) ==
            "--force-capable is accepted only with --bench, --check-render-tiers, "
            "--check-build-preview, --check-dialog-backdrop, --check-render-corpus, "
            "--check-engine-settings, --check-kill-board, --check-photo, "
            "--check-underwater-features and --check-largest-map, and with "
            "--input-events in Kingdoms",
        "--force-capable alone is refused"
    );
    expect(
        rejection({"--check-match-layers", "--force-capable"}) ==
            "--force-capable is accepted only with --bench, --check-render-tiers, "
            "--check-build-preview, --check-dialog-backdrop, --check-render-corpus, "
            "--check-engine-settings, --check-kill-board, --check-photo, "
            "--check-underwater-features and --check-largest-map, and with "
            "--input-events in Kingdoms",
        "--force-capable with another check is refused"
    );
    // --native-density opens the window at the display's own density for
    // one run, whatever the setting says; with the render tiers check it
    // runs that check's density case.
    const auto density = parse(
        {"--check-render-tiers", "--hardware-acceleration", "--force-capable", "--native-density"}
    );
    expect(
        density.native_density && density.check_render_tiers && density.unattended,
        "--native-density goes with the render tiers check"
    );
    expect(
        !tiers.native_density && !parse({}).native_density &&
            !parse({"--hardware-acceleration"}).native_density,
        "no native density unasked"
    );
    const auto played = parse({"--native-density"});
    expect(
        played.native_density && !played.check_render_tiers && !played.unattended,
        "--native-density alone is a player's run at native density"
    );
    for (const auto& other : std::vector<std::vector<const char*>>{
             {"--check-engine-settings", "--native-density"},
             {"--hardware-acceleration", "--native-density"},
             {"--no-hardware-acceleration", "--native-density"},
         })
        expect(parse(other).native_density, "--native-density goes with another run");
    // The platform's density is main's to set, never the command line's.
    expect(!parse({"--native-density"}).native_density_windows, "no platform density parsed");

    // The director view check runs headless on the fixed clock, past the
    // intro, with nobody there.
    const auto director_view = parse({"--check-director-view"});
    expect(
        director_view.check_director_view && director_view.headless_check &&
            director_view.skip_intro && director_view.fixed_clock && director_view.unattended,
        "--check-director-view is a headless, fixed-clock and unattended run"
    );
    expect(!parse({"--headless-check"}).check_director_view, "no director view check unasked");

    // The photo check opens a window on the fixed clock, past the intro, with
    // nobody there. A group's name may follow; any other word is read as before.
    const auto photo = parse({"--check-photo"});
    expect(
        photo.check_photo && !photo.headless_check && photo.skip_intro && photo.fixed_clock &&
            photo.unattended && photo.photo_group == oa::app::PhotoGroup::mode,
        "--check-photo is a fixed-clock and unattended run that opens a window"
    );
    const auto photo_mode = parse({"--check-photo", "mode"});
    expect(
        photo_mode.check_photo && photo_mode.photo_group == oa::app::PhotoGroup::mode,
        "--check-photo mode names the mode group"
    );
    const auto photo_time = parse({"--check-photo", "time"});
    expect(
        photo_time.check_photo && photo_time.photo_group == oa::app::PhotoGroup::time,
        "--check-photo time names the time group"
    );
    const auto photo_camera = parse({"--check-photo", "camera"});
    expect(
        photo_camera.check_photo && photo_camera.photo_group == oa::app::PhotoGroup::camera,
        "--check-photo camera names the camera group"
    );
    const auto photo_capture = parse({"--check-photo", "capture"});
    expect(
        photo_capture.check_photo && photo_capture.photo_group == oa::app::PhotoGroup::capture,
        "--check-photo capture names the capture group"
    );
    const auto photo_live = parse({"--check-photo", "live"});
    expect(
        photo_live.check_photo && photo_live.photo_group == oa::app::PhotoGroup::live,
        "--check-photo live names the live group"
    );
    const auto photo_panel = parse({"--check-photo", "panel"});
    expect(
        photo_panel.check_photo && photo_panel.photo_group == oa::app::PhotoGroup::panel,
        "--check-photo panel names the panel group"
    );
    const auto photo_sizes = parse({"--check-photo", "sizes"});
    expect(
        photo_sizes.check_photo && photo_sizes.photo_group == oa::app::PhotoGroup::sizes,
        "--check-photo sizes names the sizes group"
    );
    const auto photo_pad_touch = parse({"--check-photo", "pad-touch"});
    expect(
        photo_pad_touch.check_photo &&
            photo_pad_touch.photo_group == oa::app::PhotoGroup::pad_touch,
        "--check-photo pad-touch names the controller and touch group"
    );
    const auto photo_replay = parse({"--check-photo", "replay"});
    expect(
        photo_replay.check_photo && photo_replay.photo_group == oa::app::PhotoGroup::replay,
        "--check-photo replay names the replay group"
    );
    const auto photo_tiles = parse({"--check-photo", "tiles"});
    expect(
        photo_tiles.check_photo && photo_tiles.photo_group == oa::app::PhotoGroup::tiles,
        "--check-photo tiles names the tiles group"
    );
    const auto photo_tiles_live = parse({"--check-photo", "tiles-live"});
    expect(
        photo_tiles_live.check_photo &&
            photo_tiles_live.photo_group == oa::app::PhotoGroup::tiles_live,
        "--check-photo tiles-live names the turned-view tiles group"
    );
    const auto photo_depth_live = parse({"--check-photo", "depth-live"});
    expect(
        photo_depth_live.check_photo &&
            photo_depth_live.photo_group == oa::app::PhotoGroup::depth_live,
        "--check-photo depth-live names the depth group"
    );
    const auto photo_poster = parse({"--check-photo", "poster"});
    expect(
        photo_poster.check_photo && photo_poster.photo_group == oa::app::PhotoGroup::poster,
        "--check-photo poster names the poster group"
    );
    const auto photo_close = parse({"--check-photo", "close"});
    expect(
        photo_close.check_photo && photo_close.photo_group == oa::app::PhotoGroup::close,
        "--check-photo close names the close group"
    );
    expect(
        parse({"--check-photo", "capture", "--force-capable"}).force_capable,
        "--force-capable goes with --check-photo"
    );
    const auto photo_language = parse({"--check-photo", "german"});
    expect(
        photo_language.check_photo && photo_language.photo_group == oa::app::PhotoGroup::mode &&
            std::string_view(photo_language.launch.language) == "german",
        "a word after --check-photo that names no group is still the language"
    );
    expect(!parse({"--headless-check"}).check_photo, "no photo check unasked");
    expect(
        rejection({"--check-director-view", "--capture-video", "view.mp4"}) ==
            "--capture-video captures the game or a --showcase, not a check or benchmark",
        "the director view check is not captured"
    );

    // The director render check runs headless on the fixed clock too.
    const auto director_render = parse({"--check-director-render"});
    expect(
        director_render.check_director_render && director_render.headless_check &&
            director_render.skip_intro && director_render.fixed_clock && director_render.unattended,
        "--check-director-render is a headless, fixed-clock and unattended run"
    );
    // So does the check of frames drawn between ticks.
    const auto interpolation = parse({"--check-interpolation"});
    expect(
        interpolation.check_interpolation && interpolation.headless_check &&
            interpolation.skip_intro && interpolation.fixed_clock && interpolation.unattended,
        "--check-interpolation is a headless, fixed-clock and unattended run"
    );
    // So does the check of the units of players this machine does not simulate.
    const auto playout = parse({"--check-unit-playout"});
    expect(
        playout.check_unit_playout && playout.headless_check && playout.skip_intro &&
            playout.fixed_clock && playout.unattended,
        "--check-unit-playout is a headless, fixed-clock and unattended run"
    );

    // --generate-script and --render-script run headless on the fixed clock
    // and seed, with nobody there.
    const auto generate = parse({"--generate-script", "game.rec", "--output", "game.oamovie"});
    expect(
        generate.generate_script == oa::app::path_from_utf8("game.rec") &&
            generate.director_output == oa::app::path_from_utf8("game.oamovie") &&
            generate.headless_check && generate.skip_intro && generate.fixed_clock &&
            generate.unattended && !generate.seed && generate.render_script.empty(),
        "--generate-script takes its recording and output and runs headless"
    );
    const auto generate_sized =
        parse({"--generate-script", "game.rec", "--resolution", "3840x2160"});
    expect(
        generate_sized.match_width == 3840 && generate_sized.match_height == 2160 &&
            generate_sized.window_resolution,
        "--resolution sets the size a generated script plans for"
    );
    // --replay-index writes its index where --output says, and runs headless
    // on the fixed clock as well.
    const auto indexed = parse({"--replay-index", "game.tad", "--output", "game.json"});
    expect(
        indexed.replay_index == oa::app::path_from_utf8("game.tad") &&
            indexed.director_output == oa::app::path_from_utf8("game.json") &&
            indexed.headless_check && indexed.skip_intro && indexed.fixed_clock &&
            indexed.unattended && !indexed.seed && indexed.generate_script.empty() &&
            indexed.render_script.empty(),
        "--replay-index takes its recording and output and runs headless"
    );
    const auto indexed_pack =
        parse({"--replay-index", "game.tad", "--output", "game.json", "--replay-map-pack", "kept"});
    expect(
        indexed_pack.replay_map_pack == oa::app::path_from_utf8("kept"),
        "--replay-map-pack names the kept pack the index pass mounts"
    );
    const auto render = parse({"--render-script", "game.oascript", "--chunks", "2-5"});
    expect(
        render.render_script == oa::app::path_from_utf8("game.oascript") &&
            render.director_chunks == std::pair<uint32_t, uint32_t>{2, 5} &&
            render.director_output.empty() && render.headless_check && render.fixed_clock &&
            render.unattended,
        "--render-script takes its script and chunks and runs headless"
    );
    expect(
        parse({"--render-script", "game.oamovie", "--chunks", "7", "--output", "out"})
                .director_chunks == std::pair<uint32_t, uint32_t>{7, 7},
        "--chunks takes one chunk"
    );
    expect(!parse({}).director_chunks, "every chunk unless --chunks says otherwise");
    expect(
        parse({"--render-script", "game.oascript", "--stills", "0,120,7199"}).director_stills ==
            std::vector<uint64_t>{0, 120, 7199},
        "--stills takes the frames to write as pictures"
    );
    expect(parse({}).director_stills.empty(), "no stills unless --stills asks");
    for (const auto* stills : {"5,5", "9,3", "1,,2", "a", "-1", "1,", ",1", "18446744073709551616"})
        expect(
            rejection({"--render-script", "game.oascript", "--stills", stills}) ==
                "--stills expects frame numbers from 0, in increasing order, separated by commas",
            stills
        );
    expect(
        rejection({"--stills", "1"}) == "--stills needs --render-script" &&
            rejection({"--generate-script", "game.rec", "--stills", "1"}) ==
                "--stills needs --render-script",
        "--stills belongs to a render"
    );
    expect(
        parse({"--render-script", "game.oascript", "--frame-times", "out/times.txt"})
                .director_frame_times == oa::app::fs::path("out/times.txt"),
        "--frame-times names the file of a render's frame times"
    );
    expect(parse({}).director_frame_times.empty(), "no frame times unless --frame-times asks");
    expect(
        rejection({"--frame-times", "times.txt"}) == "--frame-times needs --render-script" &&
            rejection({"--generate-script", "game.rec", "--frame-times", "times.txt"}) ==
                "--frame-times needs --render-script",
        "--frame-times belongs to a render"
    );
    expect(
        parse({"--render-script", "game.oascript", "--mute", "--preferences-file", "p.conf"}).mute,
        "a render can be silent"
    );
    // A file named in Chinese (U+5B58 U+6863) is read by its UTF-8 name.
    expect(
        parse({"--preferences-file", "\xe5\xad\x98\xe6\xa1\xa3.conf"})
                .preferences_file->u8string() == u8"\u5b58\u6863.conf",
        "--preferences-file reads UTF-8"
    );
    // The restart after an update names the player's own preferences file:
    // one file however it is spelled, and that start is the player's own.
    expect(
        oa::app::names_same_file("prefs/../folder/p.conf", "folder/./p.conf") &&
            !oa::app::names_same_file("folder/p.conf", "folder/q.conf"),
        "a path names the same file however it is spelled"
    );
    {
        oa::app::Options other_file;
        other_file.preferences_file = std::filesystem::path("scratch/p.conf");
        oa::app::forget_own_preferences_file(other_file);
        expect(
            other_file.preferences_file.has_value(), "a played start keeps another preferences file"
        );
        oa::app::Options check = parse({"--preferences-file", "p.conf", "--headless-check"});
        oa::app::forget_own_preferences_file(check);
        expect(check.preferences_file.has_value(), "a headless check keeps its preferences file");
        std::optional<std::filesystem::path> own;
        try {
            own = oa::platform::preferences::default_file();
        } catch (const std::exception&) {
            // No player's file to name on this machine.
        }
        if (own) {
            oa::app::Options restarted;
            restarted.preferences_file = *own;
            oa::app::forget_own_preferences_file(restarted);
            expect(
                !restarted.preferences_file,
                "a played start that names the player's own preferences file is the player's own"
            );
        }
    }
    expect(
        parse({"--log-dir", "logs", "--headless-check"}).log_dir == std::filesystem::path("logs") &&
            !parse({"--headless-check"}).log_dir,
        "--log-dir names the log's folder, and without it there is none"
    );
    for (const auto* chunks : {"3-2", "-1", "a-b", "1-", "4294967296", "1-2-3", ""})
        expect(
            rejection({"--render-script", "game.oascript", "--chunks", chunks}).find("--chunks") ==
                0,
            chunks
        );
    expect(
        rejection({"--generate-script", "game.rec", "--render-script", "game.oascript"}) ==
            "--generate-script and --render-script cannot be used together",
        "one director run at a time"
    );
    expect(
        rejection({"--replay-index", "game.tad", "--render-script", "game.oascript"}) ==
                "--render-script and --replay-index cannot be used together" &&
            rejection({"--generate-script", "game.tad", "--replay-index", "game.tad"}) ==
                "--generate-script and --replay-index cannot be used together",
        "the index pass is a director run of its own"
    );
    expect(
        rejection({"--output", "out"}) ==
            "--output needs --generate-script, --render-script or --replay-index",
        "--output belongs to a director run"
    );
    expect(
        rejection({"--replay-map-pack", "kept"}) == "--replay-map-pack needs --replay-index" &&
            rejection({"--replay-index", "game.tad"}) == "--replay-index needs --output" &&
            rejection(
                {"--replay-index", "game.tad", "--output", "out", "--resolution", "640x360"}
            ) == "--replay-index draws nothing, so it takes no --resolution" &&
            rejection({"--replay-index", "game.tad", "--output", "out", "--chunks", "1"}) ==
                "--chunks needs --render-script",
        "the index pass takes an output, and nothing of a render"
    );
    expect(
        rejection({"--chunks", "1"}) == "--chunks needs --render-script" &&
            rejection({"--generate-script", "game.rec", "--chunks", "1"}) ==
                "--chunks needs --render-script",
        "--chunks belongs to a render"
    );
    expect(
        rejection({"--render-script", "game.oascript", "--resolution", "640x360"}) ==
            "--render-script takes the frame size from the script, not from --resolution",
        "a render's size is the script's"
    );
    // A render draws its frames on the processor or with a renderer that
    // draws the battlefield on the graphics card; Hardware 2D draws none of
    // its own, by either flag.
    for (const char* flag : {"--hardware-acceleration=basic", "--renderer=hardware-2d"})
        expect(
            rejection({"--render-script", "game.oascript", flag}) ==
                "--render-script draws its frames on the processor, or on the graphics card "
                "with --renderer=full-3d (--hardware-acceleration=full); Hardware 2D draws no "
                "frames of its own, and is rendered only for --frame-times",
            "a render is not drawn by Hardware 2D"
        );
    expect(
        rejection({"--render-script",
                   "game.oascript",
                   "--hardware-acceleration=basic",
                   "--frame-times",
                   "times.txt"})
            .empty(),
        "a render for its frame times presents through Hardware 2D"
    );
    expect(
        rejection({"--render-script", "game.oascript", "--renderer=legacy-3d"}).empty(),
        "a render asked for with Legacy 3D's flag is drawn by Full 3D"
    );
    expect(
        parse({"--render-script", "game.oascript", "--hardware-acceleration=full"})
                    .hardware_acceleration == oa::ui::engine_settings::HardwareAcceleration::full &&
            parse({"--render-script", "game.oascript", "--hardware-acceleration"})
                    .hardware_acceleration == oa::ui::engine_settings::HardwareAcceleration::full &&
            parse({"--render-script", "game.oascript", "--no-hardware-acceleration"})
                    .hardware_acceleration == oa::ui::engine_settings::HardwareAcceleration::off,
        "a render is drawn by the card's Full tier or by the processor"
    );
    // --effect sets an effect's percent for a render, once for each effect.
    {
        const auto effects = parse({"--render-script",
                                    "game.oascript",
                                    "--effect",
                                    "heat-distortion=0",
                                    "--effect",
                                    "water-ripples=150"})
                                 .director_effects;
        std::size_t set = 0;
        for (std::size_t index = 0; index < effects.size(); ++index) {
            const auto name = oa::ui::engine_settings::effect_sliders[index].name;
            if (name == "heat-distortion")
                expect(effects[index] == 0U, "--effect heat-distortion=0 sets 0%");
            else if (name == "water-ripples")
                expect(effects[index] == 150U, "--effect water-ripples=150 sets 150%");
            else
                expect(!effects[index], "--effect leaves the effects it does not name");
            set += effects[index] ? 1 : 0;
        }
        expect(set == 2, "--effect sets the two effects named");
    }
    for (const auto* value :
         {"heat-distortion",
          "heat-distortion=",
          "heat-distortion=210",
          "heat-distortion=15",
          "heat-distortion=-10",
          "sparkles=100",
          "=100",
          "heat-distortion=1e2"})
        expect(
            rejection({"--render-script", "game.oascript", "--effect", value})
                .starts_with("--effect expects NAME=PERCENT: NAME one of weapon-lighting, "),
            value
        );
    expect(
        rejection(
            {"--render-script",
             "game.oascript",
             "--effect",
             "wreck-glow=50",
             "--effect",
             "wreck-glow=60"}
        ) == "--effect names wreck-glow twice",
        "an effect is set once"
    );
    expect(
        rejection({"--effect", "wreck-glow=50"}) == "--effect needs --render-script" &&
            rejection({"--generate-script", "game.rec", "--effect", "wreck-glow=50"}) ==
                "--effect needs --render-script",
        "--effect belongs to a render"
    );
    const std::vector<std::vector<const char*>> refused_with_scripts{
        {"--seed", "5"},
        {"--capture-video", "game.mp4"},
        {"--showcase", "arm-first-mission"},
        {"--benchmark", "60"},
        {"--bench", "low.bench"},
        {"--frames", "60"},
        {"--snapshot", "frame.ppm"},
        {"--match-ticks", "60"},
        {"--campaign", "Arm Campaign", "--mission", "0"},
        {"--load", "game.sav"},
        {"--save-after", "30"},
        {"--camera", "10,20"},
        {"--zoom", "2"},
        {"--combat", "4"},
        {"--busy-combat"},
        {"--check-navigation"},
        {"--check-match-layers"},
        {"--check-render-tiers"},
        {"--check-director-view"},
        {"--check-director-render"},
        {"--check-interpolation"},
        {"--check-unit-playout"},
    };
    for (const auto* run : {"--generate-script", "--render-script", "--replay-index"})
        for (const auto& other : refused_with_scripts) {
            std::vector<const char*> arguments{run, "game.file"};
            if (std::string(run) == "--replay-index") {
                arguments.push_back("--output");
                arguments.push_back("game.json");
            }
            arguments.insert(arguments.end(), other.begin(), other.end());
            expect(
                rejection(arguments) == std::string(run) + " cannot be used with " + other.front(),
                other.front()
            );
        }

    // --resolution sizes the window of a run that opens one.
    expect(!parse({}).window_resolution, "the window keeps its default size");
    const auto sized = parse({"--resolution", "1280x1024"});
    expect(
        sized.window_resolution && sized.match_width == 1280 && sized.match_height == 1024,
        "--resolution sizes the window"
    );
    expect(
        rejection({"--resolution", "0x480"}) == "--resolution expects a width and height above 0",
        "a window has a size"
    );

    // A capture and a showcase run in the game's window; a showcase is
    // unattended and seeded the same way each time.
    const auto captured = parse({"--capture-video", "showcase.mp4"});
    expect(
        captured.capture_video == oa::app::path_from_utf8("showcase.mp4") && !captured.unattended,
        "--capture-video takes its file and leaves the game to the player"
    );
    const auto showcase = parse({"--showcase", "arm-first-mission"});
    expect(
        showcase.showcase == oa::app::Showcase::arm_first_mission && showcase.unattended &&
            showcase.seed == oa::app::kFixedRandomSeed && !showcase.fixed_clock,
        "--showcase plays the first Arm mission, unattended, on the real clock"
    );
    expect(
        parse({"--showcase", "arm-first-mission", "--seed", "9"}).seed == 9u,
        "--seed chooses a showcase's seed"
    );
    const auto construction = parse({"--showcase", "base-construction"});
    expect(
        construction.showcase == oa::app::Showcase::base_construction && construction.unattended,
        "base construction showcase runs unattended"
    );
    const auto battle = parse({"--showcase", "skirmish-battle", "--combat", "40"});
    expect(
        battle.showcase == oa::app::Showcase::skirmish_battle && battle.unattended &&
            battle.combat_units == 40 && !battle.fixed_clock,
        "--showcase skirmish-battle plays a battle of --combat's armies on the real clock"
    );
    const auto staged_battle = parse({"--showcase", "skirmish-battle", "--stage", "battle.stage"});
    expect(
        staged_battle.showcase == oa::app::Showcase::skirmish_battle &&
            staged_battle.stage_file == oa::app::path_from_utf8("battle.stage") &&
            staged_battle.unattended && staged_battle.seed == oa::app::kFixedRandomSeed &&
            !staged_battle.headless_check && !staged_battle.fixed_clock &&
            !staged_battle.match_ticks,
        "a staged battle showcase keeps the normal application clock and window"
    );
    const auto captured_staged_battle = parse(
        {"--stage",
         "battle.stage",
         "--capture-video",
         "battle.mp4",
         "--showcase",
         "skirmish-battle"}
    );
    expect(
        captured_staged_battle.stage_file == staged_battle.stage_file &&
            captured_staged_battle.showcase == staged_battle.showcase &&
            captured_staged_battle.capture_video == oa::app::path_from_utf8("battle.mp4") &&
            !captured_staged_battle.headless_check && !captured_staged_battle.fixed_clock,
        "a staged battle showcase can record video without becoming headless"
    );
    for (const auto& other :
         std::vector<std::vector<const char*>>{{"--benchmark", "60"}, {"--check-navigation"}}) {
        std::vector<const char*> arguments{
            "--showcase", "skirmish-battle", "--stage", "battle.stage"
        };
        arguments.insert(arguments.end(), other.begin(), other.end());
        expect(
            rejection(arguments) == "--showcase plays in a window; it is not a check or benchmark",
            "a staged battle showcase refuses checks and benchmarks"
        );
    }
    expect(
        rejection(
            {"--showcase",
             "skirmish-battle",
             "--stage",
             "battle.stage",
             "--headless-check",
             "--match-ticks",
             "60"}
        ) == "--showcase plays in a window; it is not a check or benchmark",
        "the headless stage allowance does not admit a showcase"
    );
    expect(
        rejection(
            {"--battle-benchmark",
             "report.json",
             "--showcase",
             "skirmish-battle",
             "--stage",
             "battle.stage"}
        ) == "--battle-benchmark cannot be used with --stage",
        "a staged showcase cannot bypass the battle benchmark's stage refusal"
    );
    for (const bool staged : {false, true}) {
        std::vector<const char*> arguments{"--showcase", "skirmish-battle", "--match-ticks", "60"};
        if (staged)
            arguments.insert(arguments.end(), {"--stage", "battle.stage"});
        expect(
            rejection(arguments) == "--showcase cannot be used with --match-ticks",
            "a showcase refuses a separate tick limit with or without a stage"
        );
    }
    expect(
        rejection({"--showcase", "skirmish"}) ==
            "--showcase knows arm-first-mission, skirmish-battle and base-construction",
        "an unknown showcase is refused"
    );
    expect(
        rejection({"--capture-video", "check.mp4", "--headless-check"}) ==
            "--capture-video captures the game or a --showcase, not a check or benchmark",
        "a headless run cannot be captured"
    );
    expect(
        rejection({"--showcase", "arm-first-mission", "--check-navigation"}) ==
            "--showcase plays in a window; it is not a check or benchmark",
        "a showcase is not a check"
    );
    // A bench plays in the game's window, unattended and seeded as a
    // showcase is, on the real clock.
    const auto bench = parse({"--bench", "views/low.bench"});
    expect(
        bench.bench_file == oa::app::path_from_utf8("views/low.bench") && bench.unattended &&
            bench.seed == oa::app::kFixedRandomSeed && !bench.fixed_clock &&
            !bench.headless_check && bench.showcase == oa::app::Showcase::none,
        "--bench plays its view file's run, unattended and seeded, on the real clock"
    );
    expect(
        parse({"--bench", "low.bench", "--force-capable"}).force_capable,
        "a bench can use the Full tier on an offscreen display"
    );
    expect(parse({}).bench_file.empty(), "a run is no bench unless --bench names a file");
    expect(
        parse({"--bench", "low.bench", "--seed", "9"}).seed == 9u, "--seed chooses a bench's seed"
    );
    expect(
        rejection({"--bench", "low.bench", "--headless-check"}) ==
                "--bench plays in a window; it is not a check or benchmark" &&
            rejection({"--bench", "low.bench", "--benchmark", "60"}) ==
                "--bench plays in a window; it is not a check or benchmark" &&
            rejection({"--check-navigation", "--bench", "low.bench"}) ==
                "--bench plays in a window; it is not a check or benchmark",
        "a bench is not a check, a headless run or a benchmark"
    );
    expect(
        rejection({"--bench", "low.bench", "--showcase", "skirmish-battle"}) ==
            "--bench cannot be used with --showcase",
        "a bench is not a showcase"
    );
    expect(
        rejection({"--bench", "low.bench", "--capture-video", "bench.mp4"}) ==
            "--bench cannot be used with --capture-video, whose encoding it would time",
        "a bench is not captured"
    );
    // --check-navigation runs every group, or the one whose name follows it.
    const auto navigation = parse({"--check-navigation"});
    expect(
        navigation.check_navigation && navigation.navigation_group == oa::app::NavigationGroup::all,
        "--check-navigation alone runs every group"
    );
    const auto zoom_group = parse({"--check-navigation", "zoom-2560x1440", "--mute"});
    expect(
        zoom_group.check_navigation && zoom_group.mute &&
            zoom_group.navigation_group == oa::app::NavigationGroup::zoom_2560x1440,
        "--check-navigation takes the group named after it"
    );
    const auto campaign_group = parse({"--mute", "--check-navigation", "campaign"});
    expect(
        campaign_group.navigation_group == oa::app::NavigationGroup::campaign,
        "--check-navigation takes a group as the last argument"
    );
    const auto language_after = parse({"--check-navigation", "german"});
    expect(
        language_after.navigation_group == oa::app::NavigationGroup::all &&
            std::string_view(language_after.launch.language) == "german",
        "a word after --check-navigation that names no group is still the language"
    );
    // --version's line, then --help, which ends the program.
    version_line_stands_alone();
    help_lists_every_option();
}
