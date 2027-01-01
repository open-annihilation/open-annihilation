// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms behind the shell's game hooks. The start refuses an option it
// cannot honour, mounts the archives, opens the main menu, draws its
// background picture, its controls and the pointer's cursor into the 16-bit
// frame and presents that frame in a window through the shell's renderer
// host, frame after frame, until the window closes, Exit is clicked or the
// frames asked for are drawn; without a window it draws one frame, or the
// frames asked for. The pointer and keys reach the menu from the window, or
// from the file --input-events names. It says what it cannot do yet.
//
// This file holds the runtime itself: its construction, the game hooks it
// hands the shell, the options the battle controls share, the mod profile a
// run plays, and the start that sets the run up from its launch and drives
// its session. The runtime's other jobs are in the runtime_*.cpp files.

#include "language_fonts.hpp"
#include "match_setup.hpp"
#include "runtime_calls.hpp"
#include "runtime_camera.hpp"
#include "text_report.hpp"

#include "oa/kingdoms/app/hook_call.hpp"
#include "oa/app/package_install/named_layout.hpp"
#include "oa/app/package_install/oagfx.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/key_library/library.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

namespace oa::kingdoms::app {

namespace runtime_calls {

void fail(Runtime& runtime, std::string problem) {
    runtime.problem = std::move(problem);
}

std::string played_mod(const Runtime& runtime) {
    if (runtime.launch && !runtime.launch->mod_id.empty())
        return runtime.launch->mod_id;
    return runtime.profile ? runtime.profile->id : std::string{};
}

std::filesystem::path packages_folder(const Runtime& runtime) {
    namespace prefs = oa::platform::preferences;
    const std::optional<std::filesystem::path> none;
    const auto& named = runtime.launch ? runtime.launch->preferences_file : none;
    const auto& read = named ? named : runtime.preferences_file;
    const auto file = read ? *read : prefs::default_file();
    std::string note;
    return oa::app::own_user_folder(
        runtime.launch ? runtime.launch->user_folder : none, named, file, prefs::load(file), note
    );
}

std::vector<std::filesystem::path> mod_folders(const Runtime& runtime) {
    const auto packages = packages_folder(runtime);
    std::vector<std::filesystem::path> folders;
    // The Library's folder, the one Open Mods folder opens, and that of the
    // run's own files, which is another when the player chose their folder.
    for (const auto& files : {packages, packages / "Kingdoms", runtime.user_folder})
        std::ranges::move(
            oa::app::list_mods_in(files / std::string(oa::app::user_mods_folder_name)),
            std::back_inserter(folders)
        );
    // Of two copies of one mod the first is listed. That is the one in play.
    std::ranges::stable_partition(folders, [&](const std::filesystem::path& folder) {
        return folder.lexically_normal() == runtime.mod_folder;
    });
    return folders;
}

void list_mods(Runtime& runtime) {
    const auto installed = oa::kingdoms::data::mods::publish_installed(mod_folders(runtime));
    runtime.oa_screens->details.mods = {
        installed.ids, installed.names, installed.details, installed.folders
    };
}

std::filesystem::path keys_folder(const Runtime& runtime) {
    return packages_folder(runtime) / std::string(oa::data::key_library::keys_folder_name);
}

std::string open_run_keys(Runtime& runtime) {
    runtime.run_keys = {};
    if (!runtime.launch)
        return {};
    runtime.run_keys.reset = runtime.launch->keys_reset;
    runtime.run_keys.asked = runtime.launch->keys;
    if (runtime.run_keys.reset || runtime.run_keys.asked.empty())
        return {};
    auto named = oa::app::package_install::oakeys::open_named_layout(runtime.run_keys.asked);
    auto lines = std::move(named.lines);
    if (named.refusal.empty()) {
        runtime.run_keys.opened = std::move(named.manifest);
        const auto loaded =
            read_camera_choices(std::nullopt, keys_folder(runtime), {}, runtime.run_keys).keys;
        if (loaded.refusal.empty())
            return {};
        lines = loaded.log;
    } else {
        lines.push_back(std::move(named.refusal));
    }
    std::string problem;
    for (const auto& line : lines)
        problem.append("open-annihilation: keys: ").append(line).append("\n");
    return problem;
}

} // namespace runtime_calls

Runtime::Runtime(oa::ui::game_switch::GameServices& run_services)
    : services(run_services), skirmish_rules(skirmish_settings()) {
    oa_screens = std::make_unique<OaScreens>(*this);
    photo = std::make_unique<PhotoMode>(*this);
}

Runtime::~Runtime() {
    forget_language_hooks();
    ui::language::bind_files(nullptr);
}

const oa::data::limits::MapSide* Runtime::played_side() const {
    return played_side_of(profile.get());
}

namespace {

using oa::app::ShellExtension;

/// Runs one stage of the frame for the automation endpoint and the extensions.
void serve_frame(void* context, oa::app::FrameStage stage) {
    auto& runtime = *static_cast<Runtime*>(context);
    serve_endpoint(runtime, stage);
    call_hook_or_raise<&ShellExtension::frame>(runtime.shell, &runtime.shell_session, stage);
}

} // namespace

oa::app::GameHooks Runtime::game_hooks() {
    oa::app::GameHooks hooks;
    hooks.context = this;
    hooks.create = create_game;
    // The automation endpoint and the extensions are served at each stage of the frame.
    hooks.receive_input = [](void* context) {
        serve_frame(context, oa::app::FrameStage::pump);
        return receive_input(context);
    };
    hooks.step = [](void* context) {
        serve_frame(context, oa::app::FrameStage::after_pump);
        return step_game(context);
    };
    hooks.produce_frame = [](void* context) {
        produce_frame(context);
        serve_frame(context, oa::app::FrameStage::presented);
    };
    hooks.shutdown = shutdown_game;
    return hooks;
}

namespace {

/// Has the extensions release what they keep for the run's session when the
/// run is over, also after an error.
struct SessionRelease {
    Runtime& runtime;

    ~SessionRelease() {
        call_hook_or_report<&ShellExtension::release_runtime>(
            runtime.shell,
            [](const char* hook, const char* message) {
                std::fprintf(stderr, "open-annihilation: extension hook %s: %s\n", hook, message);
            },
            &runtime.shell_session
        );
    }
};

void drive_game(Runtime& runtime) {
    oa::app::GameSession session;
    if (!session.start(runtime.game_hooks()))
        return;
    call_hook_or_raise<&ShellExtension::ready>(runtime.shell, &runtime.shell_session);
    session.drive();
}

/// Use the same profile sections as the mixer and battle controls.
void read_game_options(
    const prefs::Values& values, oa::ui::engine_settings::EngineSettings& target
) {
    platform::Options options;
    options.restore(values);
    target.effects_volume = options.flag("SoundOptions", "SoundMode", true)
                                ? options.clamped_dword("SoundOptions", "SoundVolume", 0, 64, 32)
                                : 0;
    target.music_volume = options.clamped_dword("MusicOptions", "MusicVolume", 0, 127, 64);
    target.music_enabled = options.flag("MusicOptions", "MusicOn", true);
    target.unit_speech = options.flag("SoundOptions", "SpeechFXOn", true);
    target.left_click_orders = options.flag("InterfaceOptions", "UseLeftClickIface", true);
    target.hardware_cursor =
        options.flag("RendererOptions", "UseHardwareCursor", platform::default_hardware_cursor);
}

// The same text as oa::app::kingdoms_mod_directory_preference. Settings and
// the start both use this preference; this file does not include that header.
static_assert(
    oa::kingdoms::data::mods::folder_preference == oa::platform::kingdoms().mod_folder_preference
);

/// How the resolver ends the warning about a change of a hack it does not apply.
constexpr std::string_view override_left_out = "the override is left out";

/// Resolves the mod profile for this Kingdoms run, as the shared start does.
///
/// Called from started on a full installation. The folder is the one
/// --mod-dir named, or the folder the stored preference names. Nothing here
/// writes a profile file.
void bind_played_profile(Runtime& runtime) {
    if (runtime.mod_folder.empty() && runtime.mod_file.empty())
        return;
    std::vector<std::filesystem::path> folders;
    if (!runtime.mod_folder.empty())
        folders.push_back(runtime.mod_folder);
    folders.push_back(runtime.folder);
    oa::platform::preferences::Values loaded;
    const oa::platform::preferences::Values* preferences = nullptr;
    if (runtime.preferences_file) {
        // A missing file loads no entries, the same as passing none.
        loaded = oa::platform::preferences::load(*runtime.preferences_file);
        preferences = &loaded;
    }
    const oa::app::ModChoice choice{
        runtime.mod_folder,
        runtime.mod_file,
        false,
        preferences,
        std::string(oa::data::mod_profile::kingdoms_base_game_id),
    };
    const oa::app::FolderProfile resolved = oa::app::resolve_folder_profile(folders, choice);
    if (!resolved.errors.empty()) {
        std::string message = "the mod profile cannot be used:";
        for (const auto& error : resolved.errors)
            message += "\n  " + error;
        throw std::runtime_error(message);
    }
    if (resolved.profile) {
        oa::app::report_mod_profile(*resolved.profile, resolved.warnings, std::cout);
        runtime.profile = resolved.profile;
        runtime.profile_file = resolved.file;
        if (const auto* units = profile_unit_limits(resolved.profile.get())) {
            runtime.skirmish_rules.unit_modulus = units->default_limit;
            runtime.skirmish_rules.favorite_units = units->default_limit;
        }
        // Settings lists each hack as the profile alone resolves it.
        if (const auto source = oa::app::folder_profile_source(folders, choice)) {
            auto reading = source->options;
            reading.game = oa::data::mod_profile::kingdoms_base_game_id;
            runtime.profile_source = source;
            const auto shipped =
                oa::data::mod_profile::resolve_profile(source->text, source->name, reading);
            if (shipped.resolution)
                runtime.profile_hacks =
                    oa::data::mod_profile::hack_states(shipped.resolution->effective);
        }
    } else if (!runtime.mod_folder.empty()) {
        std::cout << "Kingdoms: the mod folder " << oa::platform::path_to_utf8(runtime.mod_folder)
                  << " holds no oamod.yaml; its files are layered over the game folder.\n";
    }
}

} // namespace

namespace runtime_calls {

void share_game_options(
    const oa::ui::game_switch::GameServices& services, std::string_view profile_id
) {
    if (services.settings == nullptr || services.request.profile == nullptr)
        return;
    const auto stored = prefs::load(*services.request.profile);
    auto& shown = services.settings->current;
    read_game_options(stored, shown);
    // The game knows which profile it plays only once it has started.
    shown.hack_overrides =
        settings::read_profile_settings(stored, {.profile_id = profile_id}).current.hack_overrides;
}

void write_game_options(
    prefs::Values& values, const oa::ui::engine_settings::EngineSettings& chosen
) {
    platform::Options options;
    options.restore(values);
    set_game_options(options, chosen);
    values = options.preference_entries();
}

std::string overrides_profile_id(const Runtime& runtime) {
    if (runtime.profile)
        return runtime.profile->id;
    if (!runtime.mod_folder.empty())
        return oa::app::folder_overrides_id(runtime.mod_folder);
    return std::string(oa::data::mod_profile::kingdoms_base_game_id);
}

void apply_hack_overrides(
    Runtime& runtime, const oa::ui::engine_settings::EngineSettings& settings
) {
    namespace profiles = oa::data::mod_profile;
    runtime.latest_profile = runtime.profile;
    runtime.ui_rules = runtime.profile ? runtime.profile->ui : profiles::UiRules{};
    std::vector<std::string> refused;
    if (settings.developer_mode && !settings.hack_overrides.empty()) {
        constexpr auto game = profiles::kingdoms_base_game_id;
        auto source = runtime.profile_source.value_or(oa::app::ProfileSource{});
        if (!runtime.profile_source) {
            const auto text = profiles::base_game_profile_text(game);
            source.text.assign(text.begin(), text.end());
            source.name = game;
        }
        auto options = source.options;
        options.game = game;
        const auto plain = profiles::resolve_profile(source.text, source.name, options);
        options.overrides = settings.hack_overrides;
        auto changed = profiles::resolve_profile(source.text, source.name, options);
        // The profile's own warnings were told as the game started.
        for (const auto& warning : changed.warnings)
            if (warning.message.find(override_left_out) != std::string::npos)
                refused.push_back(profiles::format_diagnostic(warning));
        for (const auto& error : changed.errors)
            refused.push_back(profiles::format_diagnostic(error));
        if (changed.resolution) {
            auto& profile = changed.resolution->profile;
            runtime.ui_rules = profile.ui;
            // Changes of the view alone leave a battle playing by the rules it had.
            if (!plain.resolution || plain.resolution->profile.sim_hash != profile.sim_hash)
                runtime.latest_profile =
                    std::make_shared<const profiles::ModProfile>(std::move(profile));
        }
    }
    if (refused != runtime.refused_overrides) {
        for (const auto& line : refused)
            std::cerr << "open-annihilation: developer mode: " << line << '\n';
        runtime.refused_overrides = std::move(refused);
    }
    if (runtime.battle)
        set_battle_hacks(*runtime.battle, runtime.ui_rules);
}

void play_latest_profile(Runtime& runtime) {
    runtime.played_profile = runtime.latest_profile;
}

std::string computer_name_format(const Runtime& runtime) {
    if (!runtime.latest_profile)
        return {};
    const auto& rule = runtime.latest_profile->rules.setup.ai_player_name_format;
    return rule.enabled ? std::string(rule.format.view()) : std::string();
}

std::shared_ptr<LiveBattle> begin_played_battle(Runtime& runtime, bool external_saves) {
    play_latest_profile(runtime);
    return begin_room_battle(runtime, external_saves);
}

std::shared_ptr<LiveBattle> begin_room_battle(Runtime& runtime, bool external_saves) {
    auto battle =
        begin_battle(runtime.options, external_saves, live_pace(runtime), runtime.ui_rules);
    battle->played_profile = runtime.played_profile;
    return battle;
}

namespace {

/// Reads the player's overrides of the played profile's hacks and puts the hacks in effect.
void follow_played_profile(Runtime& runtime) {
    const std::string id = overrides_profile_id(runtime);
    share_game_options(runtime.services, id);
    apply_hack_overrides(
        runtime,
        settings::active_settings(
            runtime.services, {.units_per_player = unit_limits, .profile_id = id}
        )
    );
}

} // namespace

int started(
    const Launch& launch,
    oa::ui::game_switch::GameServices& services,
    const ExtensionList* active_extensions
) {
    if (launch.check_map_side && (!launch.headless || launch.mod_folder.empty())) {
        write_problem(
            "Kingdoms takes --check-map-side with --headless-check and a mod folder (--mod-dir)."
        );
        return 2;
    }
    if (const auto* finish = launch.finish;
        finish && (!finish->desktop || !finish->resolve || finish->game.finish_clock >= 0)) {
        write_problem("The skirmish needs its active desktop, players and a fresh finish wait.");
        return 2;
    }
    share_game_options(services, {});
    const bool single_view = launch.headless && launch.frame_limit.value_or(1) == 1;
    if (launch.give_orders && !launch.match_ticks.value_or(0)) {
        write_problem("--give-orders requires a positive --match-ticks count.");
        return 2;
    }
    // A recording names its own map, so it needs no --terrain.
    const bool watched_ticks = launch.match_ticks && !launch.play_demo.empty();
    const bool scripted_match = launch.headless && launch.terrain_map.empty() &&
                                !launch.input_events.empty() && !watched_ticks;
    const bool played_bench = launch.battle_renderer != nullptr && launch.battle_renderer->bench &&
                              !launch.battle_renderer->bench->map.empty();
    if (!launch.match_ticks && !scripted_match && !played_bench &&
        (launch.seed || !launch.trace_digest.empty())) {
        write_problem("--seed and --trace-digest require --match-ticks.");
        return 2;
    }
    if (launch.match_ticks && !scripted_match &&
        ((launch.terrain_map.empty() && !watched_ticks) || !single_view)) {
        write_problem(
            "--match-ticks needs --headless-check with either --terrain and one frame "
            "or menu --input-events."
        );
        return 2;
    }
    if (!launch.terrain_map.empty()) {
        if (!launch.match_ticks &&
            (!single_view || launch.snapshot.empty() || !launch.input_events.empty())) {
            write_problem(
                "--terrain needs --headless-check and --snapshot, one frame and no --input-events."
            );
            return 2;
        }
        if (launch.terrain_map.find_first_of("/\\:") != std::string::npos) {
            write_problem("--terrain takes a map name without a path.");
            return 2;
        }
    }
    Runtime runtime(services);
    runtime.opener = launch.opener;
    runtime.launch = &launch;
    if (launch.battle_menus)
        runtime.binding.emplace(*launch.battle_menus);
    if (launch.multiplayer)
        runtime.session = *launch.multiplayer;
    else
        bind_lan(runtime);
    if (!launch.player_name.empty() || !launch.game_name.empty() || !launch.game_password.empty()) {
        ui::multiplayer::HostCommand command;
        const auto refused = ui::multiplayer::accept_host_texts(
            launch.player_name, launch.game_name, launch.game_password, command
        );
        if (!refused.empty()) {
            write_problem(refused);
            return 2;
        }
        runtime.session.command = command;
        std::cout << "Host form " << runtime.session.command.player << ' '
                  << runtime.session.command.game << ' ' << runtime.session.command.password
                  << '\n';
    }
    runtime.session.chat_font = [&runtime](const char* name) {
        auto& cache = runtime.pictures;
        const auto slot = cache.load_face(*runtime.store, *runtime.frame, name);
        return multiplayer::ChatFont{cache.font_handler(), cache.font_store(), slot};
    };
    runtime.session.fits_labels = []() noexcept { return shown_writing().whole; };
    runtime.session.text_width = [&runtime](const char* font, const std::string& text) {
        present::surface::Frame frame(1, 1);
        return runtime.pictures.text_width(*runtime.store, frame, font, text);
    };
    runtime.session.text_height =
        [&runtime](const char* font, const std::string& text, int32_t width) {
            present::surface::Frame frame(1, 1);
            return runtime.pictures.text_height(*runtime.store, frame, font, text, width);
        };
    runtime.session.picture_frames = [&runtime](const multiplayer::DialogueIcon& icon) {
        formats::gui::Frame named;
        named.gaf.text = icon.file;
        named.sequence.text = icon.sequence;
        return picture_count(*runtime.store, runtime.pictures, named);
    };
    const auto folder = !launch.user_folder || launch.user_folder->empty()
                            ? unnamed_user_folder(launch.preferences_file) / "Kingdoms"
                            : *launch.user_folder;
    // The Library installs every game's packages there.
    const auto packages = packages_folder(runtime);
    // This directory holds Keys.tdf alone, so a loose root here cannot shadow a save.
    runtime.custom_keys = folder / "keys" / "Keys.tdf";
    if (runtime.session.context == &runtime)
        runtime.session.open_recordings = open_recordings_library;
    CommandMutators command_mutators = resolve_command_mutators(launch, packages);
    if (!command_mutators.error.empty()) {
        write_problem(command_mutators.error);
        return 2;
    }
    if (!command_mutators.refused.empty())
        write_problem(command_mutators.refused);
    runtime.mutators = std::move(command_mutators.chosen);
    if (const auto refused = open_run_keys(runtime); !refused.empty()) {
        write_problem(refused);
        return 2;
    }
    runtime.ground.run_keys = &runtime.run_keys;
    runtime.user_folder = folder;
    runtime.ground.graphics = packages / oa::app::package_install::oagfx::graphics_folder_name;
    runtime.mutators_folder =
        packages / std::string(oa::data::mutator_library::mutators_folder_name);
    if (launch.no_mutators)
        runtime.no_mutators = true;
    runtime.saves = launch.saves;
    runtime.finish = launch.finish;
    runtime.messages = launch.messages;
    if (launch.match_width || launch.match_height) {
        ui::hud::HudSize art{};
        ui::hud::reset_hud_size(art);
        // The largest battle a check asks for, whatever a card could take.
        constexpr int32_t largest_scripted_side = 2048;
        const oa::app::FramePolicy policy = kingdoms_frame_policy(
            {static_cast<int32_t>(art.width), static_cast<int32_t>(art.height)},
            largest_scripted_side
        );
        if (!launch.match_ticks ||
            !policy.scripted_battle_allowed(launch.match_width, launch.match_height)) {
            write_problem("A skirmish takes --resolution from 640x480 to 2048x2048.");
            return 2;
        }
        runtime.frame.emplace(launch.match_width, launch.match_height);
    }
    runtime.terrain_map = launch.terrain_map;
    runtime.match_ticks = launch.match_ticks;
    runtime.seed = launch.seed;
    runtime.trace_digest = launch.trace_digest;
    runtime.give_orders = launch.give_orders;
    runtime.ground.choice = launch.battle_renderer;
    runtime.ground.brain_shadow = {
        launch.brain_shadow, launch.brain_shadow_sections, launch.brain_shadow_logs
    };
    runtime.renderer_records = launch.renderer_records;
    if (launch.headless)
        runtime.ground.card = offscreen_port(runtime.windowless_card);
    runtime.play_demo = launch.play_demo;
    runtime.recording_seeks = launch.recording_seeks;
    // headless is copied onto the runtime below. The seek is refused from the
    // launch, which already holds the flag this command asked for.
    if (!runtime.recording_seeks.empty() &&
        (runtime.play_demo.empty() || !launch.headless || !runtime.match_ticks)) {
        write_problem("--replay-seek needs --play-demo, --headless-check and --match-ticks.");
        return 2;
    }
    for (const auto& seek : runtime.recording_seeks) {
        if (runtime.match_ticks && seek.from > *runtime.match_ticks) {
            write_problem("--replay-seek starts after --match-ticks.");
            return 2;
        }
    }
    runtime.net_record = launch.net_record;
    runtime.folder = launch.folder;
    runtime.mod_file = launch.mod_file;
    runtime.check_map_side = launch.check_map_side;
    if (!launch.mod_folder.empty()) {
        std::error_code absolute_error;
        const auto absolute = std::filesystem::absolute(launch.mod_folder, absolute_error);
        runtime.mod_folder = (absolute_error ? launch.mod_folder : absolute).lexically_normal();
    }
    runtime.profiles = launch.profiles;
    if (launch.clock_ms)
        runtime.clock_ms = launch.clock_ms;
    runtime.preferences_file = launch.preferences_file;
    runtime.interface_language = launch.interface_language;
    runtime.headless = launch.headless;
    runtime.campaign_walk = launch.campaign_walk;
    runtime.campaign_chapters = launch.campaign_chapters;
    runtime.campaign_defeat = launch.campaign_defeat;
    runtime.campaign_revisit = launch.campaign_revisit;
    runtime.campaign_open_only = launch.campaign_open_only;
    runtime.campaign_iron = launch.campaign_iron;
    runtime.campaign_final = launch.campaign_final;
    runtime.skip_intro = launch.skip_intro;
    runtime.tour.facts = tour_facts(launch);
    runtime.cinema.muted = launch.mute;
    runtime.snapshot = launch.snapshot;
    runtime.frame_limit = launch.frame_limit;
    if (!launch.input_events.empty()) {
        std::ifstream file(launch.input_events, std::ios::binary);
        if (!file) {
            write_problem(
                "The input file " + oa::platform::path_to_utf8(launch.input_events) +
                " could not be read."
            );
            return 1;
        }
        const std::string text{
            std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()
        };
        runtime.script = read_input_script(text);
        if (!runtime.script.problem.empty()) {
            write_problem(runtime.script.problem);
            return 1;
        }
        if (runtime.script.list_texts)
            list_drawn_texts();
        if ((runtime.script.sides || runtime.script.random_start_locations) &&
            launch.terrain_map.empty()) {
            write_problem("Skirmish settings need --terrain and --match-ticks.");
            return 2;
        }
        if (!runtime.script.moves.empty() &&
            ((!scripted_match && launch.terrain_map.empty()) || launch.give_orders ||
             runtime.script.moves.back().tick >= launch.match_ticks.value_or(0))) {
            write_problem(
                "Match moves need headless ticks after the last order and no --give-orders."
            );
            return 2;
        }
    }
    if ((runtime.script.view_unit || runtime.script.show_damage || runtime.script.tile_edges ||
         runtime.script.from_above || runtime.script.full_turn || runtime.script.select_visible) &&
        (!launch.match_ticks || launch.snapshot.empty())) {
        write_problem("Battle display settings need --match-ticks and --snapshot.");
        return 2;
    }
    if (runtime.script.play_past_end && !launch.match_ticks) {
        write_problem("Playing past the end of a match needs --match-ticks.");
        return 2;
    }
    runtime.ground.moves = runtime.script.moves;
    runtime.ground.play_past_end = runtime.script.play_past_end;
    runtime.ground.view_unit = runtime.script.view_unit;
    runtime.ground.show_damage = runtime.script.show_damage;
    runtime.ground.tile_edges = runtime.script.tile_edges;
    runtime.ground.view_places = runtime.script.view_places;
    runtime.ground.from_above = runtime.script.from_above;
    runtime.ground.full_turn = runtime.script.full_turn;
    runtime.ground.camera_stops = runtime.script.camera_stops;
    runtime.ground.select_visible = runtime.script.select_visible;
    if (launch.match_ticks && scripted_match) {
        // Battle steps reach the match the menus start, at their ticks.
        MenuEvent point{};
        for (const auto& step : runtime.script.battle) {
            if (step.frame > *launch.match_ticks) {
                write_problem("A battle step is after the requested match.");
                return 2;
            }
            for (const auto& event : step.events) {
                if (!headless_event(runtime, event, point) || point.kind == MenuEvent::Kind::pad ||
                    point.kind == MenuEvent::Kind::wheel) {
                    write_problem("A battle step takes a mouse or keyboard event in game space.");
                    return 2;
                }
                runtime.ground.input.emplace_back(step.frame, point);
            }
        }
    }
    if (launch.match_ticks && !scripted_match && !launch.input_events.empty()) {
        const bool setup = runtime.script.sides || runtime.script.random_start_locations ||
                           runtime.script.play_past_end;
        if ((!setup || !runtime.script.steps.empty() || !runtime.script.moves.empty()) &&
            (!runtime.frame || launch.snapshot.empty())) {
            write_problem("Skirmish input needs --resolution and --snapshot.");
            return 2;
        }
        MenuEvent point{};
        for (const auto& step : runtime.script.steps) {
            if (step.frame > 1 && step.frame > *launch.match_ticks) {
                write_problem("The input frame is after the requested skirmish.");
                return 2;
            }
            for (const auto& event : step.events) {
                if (step.frame > 1) {
                    const bool accepted = headless_event(runtime, event, point);
                    const bool taken = point.kind != MenuEvent::Kind::pad;
                    const bool rejected = !accepted || !taken;
                    if (rejected)
                        write_problem(
                            "A battle frame takes a mouse, keyboard or wheel event in game space."
                        );
                    if (rejected)
                        return 2;
                    runtime.ground.input.emplace_back(step.frame, point);
                    if (point.kind == MenuEvent::Kind::move || event.has_point)
                        runtime.ground.pointer.emplace(point.x, point.y);
                    continue;
                }
                using oa::app::automation::InputKind;
                if (!launch.play_demo.empty()) {
                    const bool typed = event.kind == InputKind::key_down;
                    const bool pointed = event.kind == InputKind::button_down ||
                                         event.kind == InputKind::button_up ||
                                         event.kind == InputKind::pointer_move;
                    if (typed) {
                        if (!headless_event(runtime, event, point) || point.key != menu_keys::f1) {
                            write_problem("A playback picture takes F1 to open the playback menu.");
                            return 2;
                        }
                        continue;
                    }
                    if (!pointed || !event.has_point || !headless_event(runtime, event, point) ||
                        point.right || point.x < 0 || point.y < 0 ||
                        point.x >= runtime.frame->width() || point.y >= runtime.frame->height()) {
                        write_problem("A playback picture takes F1 and clicks inside the picture.");
                        return 2;
                    }
                    continue;
                }
                const bool press = event.kind == InputKind::button_down;
                if ((!press && event.kind != InputKind::pointer_move) || !event.has_point ||
                    !headless_event(runtime, event, point) ||
                    (press && (point.right || runtime.ground.drag_start))) {
                    write_problem(
                        "A skirmish snapshot takes pointer moves and one held left press in game "
                        "space."
                    );
                    return 2;
                }
                if (press)
                    runtime.ground.drag_start.emplace(point.x, point.y);
                if (point.x < 0 || point.y < 0 || point.x >= runtime.frame->width() ||
                    point.y >= runtime.frame->height()) {
                    write_problem("The pointer is outside the skirmish desktop.");
                    return 2;
                }
                runtime.ground.pointer.emplace(point.x, point.y);
            }
        }
    }
    if (runtime.folder.empty()) {
        if (const auto named = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR"))
            runtime.folder = *named;
    }
    oa::kingdoms::session::recording::check_against(runtime.folder);
    if (runtime.folder.empty())
        runtime.problem =
            "Kingdoms needs a game folder. Pass --game-dir, or set OA_KINGDOMS_GAME_DIR.";
    else if (!std::filesystem::exists(runtime.folder))
        runtime.problem =
            "The folder " + oa::platform::path_to_utf8(runtime.folder) + " does not exist.";
    else if (!oa::inspect_kingdoms_install(runtime.folder).present) {
        if (runtime.check_map_side)
            runtime.problem = "The map side check needs the full Kingdoms installation.";
        else {
            runtime.demo = true;
            follow_played_profile(runtime);
            drive_game(runtime);
        }
    } else {
        // Active for this run. An empty registration leaves the printed report unchanged.
        std::optional<ExtensionList> own_extensions;
        const ExtensionList& extensions =
            active_extensions != nullptr ? *active_extensions
                                         : own_extensions.emplace(registered_extensions(), true);
        if (const WarRoomHooks* war_room = extensions.table().war_room)
            runtime.war_room = *war_room;
        const std::string install_utf8 = oa::platform::path_to_utf8(runtime.folder);
        const std::string player_utf8 = oa::platform::path_to_utf8(folder);
        RunPaths paths{install_utf8.c_str(), player_utf8.c_str()};
        paths.loadout.context = &runtime;
        paths.loadout.read = [](void* context, bool& mod, uint32_t& mutators) {
            const auto& run = *static_cast<const Runtime*>(context);
            mod = !played_mod(run).empty() || !run.mod_folder.empty() || !run.mod_file.empty();
            // A guest plays the host's agreed list once the room is open.
            mutators = static_cast<uint32_t>(
                run.war_room_launch_active && run.lan ? run.lan->match_mutators().size()
                                                      : run.launched_mutators().size()
            );
        };
        paths.files.context = &runtime;
        paths.files.store = [](void* context) -> const oa::AssetStore* {
            return static_cast<const Runtime*>(context)->store.get();
        };
        paths.follow_language_fonts = follow_language_fonts;
        paths.services = &runtime.services;
        runtime.shell = oa::app::shell_extensions();
        runtime.shell_session = {&oa::platform::kingdoms(), &paths};
        const SessionRelease release{runtime};
        call_hook_or_raise<&ShellExtension::startup>(runtime.shell, &runtime.shell_session);
        list_mods(runtime);
        bind_played_profile(runtime);
        follow_played_profile(runtime);
        drive_game(runtime);
    }
    if (!runtime.reported || runtime.failed) {
        write_problem(
            runtime.problem.empty() ? "Kingdoms did not reach the main menu." : runtime.problem
        );
        return 1;
    }
    return launch.match_ticks && !runtime.match_completed ? 2 : 0;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
