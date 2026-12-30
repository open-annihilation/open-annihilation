// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drive both native startup loops through the controls they painted.
#include "demo_registry.hpp"
#include "oa/app/startup/game_files_paint.hpp"
#include "oa/app/startup/game_files_screen.hpp"
#include "oa/app/startup/library_demo_download.hpp"
#include "startup_stand_ins.hpp"
#include "oa/app/startup/setup_before_game.hpp"
#include "oa/app/shell/game_files_hooks.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
namespace setup = oa::ui::first_run;
namespace kit = oa::ui::kit;
namespace words = oa::ui::library::words;
using Button = screen::ControlKind;

enum class Route { totala, kingdoms, desktop };
enum class Visit {
    install,
    copy,
    off,
    offline,
    skip,
    escape,
    no_cache,
    manage,
    unattended,
    headless,
    ordinary_check,
    located
};
enum class Stage { offer, challenge, after_escape, cancelled, corrupt, retry, play, local, leave };

/// Pushes a mouse click at the centre of a setup control.
void click(const setup::Scene& scene, const kit::Frame& frame, kit::ControlId id) {
    const auto* control = kit::control_of(scene.list, id);
    OA_CHECK(control && control->enabled);
    if (!control || !control->enabled)
        return;
    auto rect = control->rect;
    rect.x += frame.area.x;
    rect.y += frame.area.y;
    rect = kit::to_canvas(rect, frame.scale_percent);
    for (const auto type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
        SDL_Event event{};
        event.type = type;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.x = static_cast<float>(rect.x + rect.width / 2);
        event.button.y = static_cast<float>(rect.y + rect.height / 2);
        OA_CHECK(SDL_PushEvent(&event));
    }
}

/// Checks both layouts against the same transfers, using a challenge to
/// keep cancellation independent of the speed of a loopback download.
struct Walk {
    Registry& site;
    const Demo& demo;
    Visit visit{Visit::install};
    fs::path folder;
    std::atomic<bool> progress_shown{false};
    bool again{}; ///< the skipping player pressed the demo a second time
    Stage stage{Stage::offer};
    std::vector<PickKind> picks{};
    std::vector<fs::path> answers{}; ///< what each picker is answered with, else a cancel
    uint64_t deadline{SDL_GetTicks() + 15000};
    int32_t scale_percent{133}; ///< the scale the setup's window is drawn at

    /// Takes the next action only after the worker's change made it to the window.
    void step(const auto& model, const kit::DisplayList& list, auto press, auto leave) {
        if (SDL_GetTicks() >= deadline) {
            std::fprintf(
                stderr,
                "Demo walk stopped at stage %d: %s\n",
                static_cast<int>(stage),
                model.demo_download_status.c_str()
            );
            OA_CHECK(false);
            leave();
            return;
        }
        const auto& status = model.demo_download_status;
        const auto shown = [&](std::string_view text) {
            for (const auto& item : list.items) {
                if (item.text.find(text) != std::string::npos)
                    return true;
                for (const auto& line : item.lines)
                    if (line.find(text) != std::string::npos)
                        return true;
            }
            return false;
        };
        if (visit != Visit::install && visit != Visit::skip && visit != Visit::escape) {
            OA_CHECK(!model.offers_demo_download && !model.downloading_demo);
            if (visit == Visit::offline && status.find("could not be reached") == std::string::npos)
                return;
            if (stage == Stage::offer) {
                press(Button::choose_folder);
                stage = Stage::local;
            } else if (stage == Stage::local && picks.size() == 1) {
                OA_CHECK(picks.front() == PickKind::game_folder);
                press(Button::choose_installer);
                stage = Stage::leave;
            } else if (stage == Stage::leave && picks.size() == 2) {
                OA_CHECK(picks.back() == PickKind::demo_installer);
                leave();
            }
            return;
        }
        OA_CHECK(picks.empty());
        switch (stage) {
        case Stage::offer:
            if (!model.offers_demo_download)
                return;
            OA_CHECK(site.bodies("/api/v1/downloads").empty());
            press(Button::download_demo);
            stage = Stage::challenge;
            return;
        case Stage::challenge:
            if (status.find(" / ") != std::string::npos) {
                OA_CHECK(shown(status));
                progress_shown.store(true);
            }
            if (status.find("HXQ7-4KP2") == std::string::npos)
                return;
            OA_CHECK(progress_shown.load());
            OA_CHECK(model.downloading_demo && !model.offers_demo_download);
            OA_CHECK(shown("HXQ7-4KP2"));
            if (visit == Visit::skip) {
                stage = Stage::leave;
                leave();
            } else {
                press(Button::cancel_download);
                stage = Stage::cancelled;
            }
            return;
        case Stage::cancelled: {
            if (!model.offers_demo_download)
                return;
            OA_CHECK(!model.downloading_demo);
            OA_CHECK(status.empty() || status.starts_with("Total Annihilation demo"));
            OA_CHECK(site.bodies(demo.path).empty() && !fs::exists(folder));
            if (visit == Visit::escape) {
                stage = Stage::leave;
                leave();
                return;
            }
            site.issue(demo);
            fixture::Reply bad;
            bad.body = demo.installer;
            bad.body.back() ^= 1;
            site.server.override_next(demo.path, std::move(bad), 2);
            press(Button::download_demo);
            stage = Stage::corrupt;
            return;
        }
        case Stage::corrupt:
            if (!model.offers_demo_download)
                return;
            OA_CHECK(status.find("promised") != std::string::npos);
            OA_CHECK(site.bodies(demo.path).size() == 2 && !fs::exists(folder));
            press(Button::download_demo);
            stage = Stage::retry;
            return;
        default:
            return;
        }
    }

    /// Uses the Game files touch path, including a stale tap during startup.
    void game_files(GameFilesScreen& window) {
        const auto& model = window.model();
        if (visit == Visit::manage) {
            OA_CHECK(model.management && model.step == screen::Step::manage);
            OA_CHECK(!model.offers_demo_download && window.waits_for_events_only());
            stage = Stage::leave;
            window.request_quit();
            return;
        }
        if (stage == Stage::offer && visit == Visit::install && window.waits_for_events_only() &&
            !model.offers_demo_download) {
            OA_CHECK(model.offers_demo_download);
            window.request_quit();
            return;
        }
        if (model.downloading_demo)
            OA_CHECK(!window.waits_for_events_only());
        if (model.offers_demo_download)
            OA_CHECK(window.waits_for_events_only());
        if (model.step == screen::Step::ready_to_play) {
            OA_CHECK(stage == Stage::retry);
            OA_CHECK(model.demo && model.scroll_points == 0 && !model.downloading_demo);
            OA_CHECK(model.uses_bytes == demo.release.archive_size);
            stage = Stage::play;
            OA_CHECK(window.tap({Button::play}));
            return;
        }
        const auto press = [&](Button button) {
            OA_CHECK(window.tap({button}));
            if (button == Button::download_demo && stage == Stage::offer)
                OA_CHECK(window.tap({Button::choose_folder}));
        };
        step(model, window.layout().list, press, [&] { window.request_quit(); });
    }

    /// Uses the game step's ways, whose demo button changes to Cancel and back.
    void desktop(const setup::Model& model, const setup::Scene& scene, const kit::Frame& frame) {
        OA_CHECK(frame.scale_percent == scale_percent);
        if (model.step == setup::Step::language) {
            if (visit == Visit::escape) {
                if (model.catalogue == setup::CatalogueNote::reading && SDL_GetTicks() < deadline)
                    return;
                OA_CHECK(model.catalogue == setup::CatalogueNote::none);
                const auto card = std::ranges::find(model.cards, "en-xk", &setup::Card::tag);
                OA_CHECK(
                    card != model.cards.end() && card->kind == setup::CardKind::pack &&
                    card->pack == setup::PackState::ready
                );
            }
            click(scene, frame, setup::next_id);
            return;
        }
        const auto& game = model.games.front();
        if (visit == Visit::copy || visit == Visit::ordinary_check) {
            OA_CHECK(!game.demo_downloading);
            if (stage == Stage::offer) {
                OA_CHECK(model.step == setup::Step::game && game.sources.size() == 1);
                click(scene, frame, setup::next_id);
                stage = Stage::local;
            } else if (model.step != setup::Step::copying || SDL_GetTicks() >= deadline) {
                OA_CHECK(model.step == setup::Step::copying && model.copy.checked);
                click(scene, frame, setup::skip_id);
            } else if (model.copy.checked) {
                stage = Stage::play;
                click(scene, frame, setup::next_id);
            }
            return;
        }
        OA_CHECK(model.step == setup::Step::game && game.demo_offered);
        if (SDL_GetTicks() >= deadline) {
            std::fprintf(
                stderr,
                "Setup walk stopped at stage %d: %s\n",
                static_cast<int>(stage),
                game.demo_line.c_str()
            );
            OA_CHECK(false);
            // A question covers the step's Quit button.
            SDL_Event quit{};
            quit.type = SDL_EVENT_QUIT;
            OA_CHECK(SDL_PushEvent(&quit));
            return;
        }
        const auto press = [](SDL_Keycode key) {
            SDL_Event event{};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = key;
            event.key.down = true;
            OA_CHECK(SDL_PushEvent(&event));
        };
        const auto way = [&](setup::How how) { click(scene, frame, setup::way_control(0, how)); };
        const auto* next = kit::control_of(scene.list, setup::next_id);
        // A check over the step leaves only its own buttons to press.
        if (model.check)
            OA_CHECK(next == nullptr);
        else
            OA_CHECK(next && next->enabled == setup::games_ready(model));
        if (visit != Visit::install && visit != Visit::skip && visit != Visit::escape) {
            refused(model, scene, frame, way);
            return;
        }
        OA_CHECK(picks.empty());
        const std::string& line = game.demo_line;
        switch (stage) {
        case Stage::offer:
            OA_CHECK(site.bodies("/api/v1/downloads").empty());
            way(setup::How::demo);
            stage = Stage::challenge;
            return;
        case Stage::challenge:
            if (line.ends_with('%'))
                progress_shown.store(true);
            if (line.find("HXQ7-4KP2") == std::string::npos)
                return;
            OA_CHECK(progress_shown.load() && game.demo_downloading && !game.demo_ready);
            // The check stands over the step, with its code and a button that opens its page.
            OA_CHECK(model.check.has_value());
            if (!model.check)
                return;
            OA_CHECK(scene.code_text == "HXQ7-4KP2");
            OA_CHECK(kit::control_of(scene.list, setup::next_id) == nullptr);
            if (visit == Visit::escape) {
                stage = Stage::after_escape;
                press(SDLK_ESCAPE);
            } else {
                stage = Stage::cancelled;
                click(scene, frame, setup::check_id + model.check->cancel_button);
            }
            return;
        case Stage::after_escape:
            // Escape leaves the check open. Space presses the marked Cancel.
            OA_CHECK(model.check && game.demo_downloading && scene.code_text == "HXQ7-4KP2");
            stage = Stage::cancelled;
            if (model.check)
                press(SDLK_SPACE);
            return;
        case Stage::cancelled: {
            if (visit == Visit::skip && again && game.demo_downloading && !model.check) {
                // Skip stops a demo that is arriving.
                stage = Stage::leave;
                click(scene, frame, setup::skip_id);
                return;
            }
            if (visit == Visit::skip && model.check) {
                click(scene, frame, setup::check_id + model.check->cancel_button);
                again = false;
                return;
            }
            if (game.demo_downloading)
                return;
            OA_CHECK(!model.check);
            if (visit == Visit::skip) {
                if (!again)
                    way(setup::How::demo);
                again = true;
                return;
            }
            OA_CHECK(site.bodies(demo.path).empty() && !fs::exists(folder));
            if (visit == Visit::escape) {
                stage = Stage::leave;
                click(scene, frame, setup::skip_id);
                return;
            }
            site.issue(demo);
            fixture::Reply bad;
            bad.body = demo.installer;
            bad.body.back() ^= 1;
            site.server.override_next(demo.path, std::move(bad), 2);
            way(setup::How::demo);
            stage = Stage::corrupt;
            return;
        }
        case Stage::corrupt:
            if (line != words::game_verification_failed)
                return;
            OA_CHECK(!game.demo_downloading);
            OA_CHECK(site.bodies(demo.path).size() == 2 && !fs::exists(folder));
            way(setup::How::demo);
            stage = Stage::retry;
            return;
        case Stage::retry:
            if (!game.demo_ready)
                return;
            click(scene, frame, setup::next_id);
            stage = Stage::play;
            return;
        default:
            return;
        }
    }

    /// A demo that cannot come says why, and a folder can be located instead.
    void refused(
        const setup::Model& model, const setup::Scene& scene, const kit::Frame& frame, auto way
    ) {
        const auto& game = model.games.front();
        if (visit == Visit::located) {
            if (stage == Stage::offer) {
                way(setup::How::locate);
                stage = Stage::local;
            } else if (stage == Stage::local && picks.size() == 1) {
                OA_CHECK(!game.problem.empty() && game.folder.empty());
                way(setup::How::locate);
                stage = Stage::retry;
            } else if (stage == Stage::retry && picks.size() == 2) {
                OA_CHECK(game.problem.empty() && game.how == setup::How::locate);
                OA_CHECK(setup::games_ready(model));
                click(scene, frame, setup::next_id);
                stage = Stage::play;
            }
            return;
        }
        if (stage == Stage::offer) {
            way(setup::How::demo);
            stage = Stage::challenge;
        } else if (stage == Stage::challenge) {
            const auto reason =
                visit == Visit::offline ? words::game_unavailable : words::game_downloads_off;
            if (game.demo_line != reason)
                return;
            OA_CHECK(!game.demo_downloading && !setup::games_ready(model));
            way(setup::How::locate);
            stage = Stage::local;
        } else if (stage == Stage::local && picks.size() == 1) {
            // The closed picker changes nothing.
            OA_CHECK(picks.front() == PickKind::game_folder && game.how == setup::How::demo);
            stage = Stage::leave;
            click(scene, frame, setup::skip_id);
        }
    }
};

/// Makes a folder that holds the archive and the files Total Annihilation needs.
fs::path playable_folder(const fs::path& folder) {
    std::vector<oa::HpiWriteFile> files;
    for (const auto& needed : oa::platform::total_annihilation().required_files) {
        const std::string folder_name(needed.directory);
        files.push_back(
            {(folder_name.empty() ? "" : folder_name + "/") + std::string(needed.name), {'a'}}
        );
    }
    const auto archive = oa::write_hpi(files);
    fs::create_directories(folder);
    std::ofstream(folder / "totala1.hpi", std::ios::binary)
        .write(
            reinterpret_cast<const char*>(archive.data()),
            static_cast<std::streamsize>(archive.size())
        );
    return folder;
}

/// Records every file of the base game as copied, as a finished copy does.
void write_whole_copy(const fs::path& player) {
    const auto* base = oa::data::content_bundles::find_bundle("totala");
    OA_CHECK(base != nullptr);
    ContentRecord record;
    record.bundle_id = base->id;
    for (const auto& file : base->files)
        record.files.push_back({.copy_name = std::string(file.copy_name), .size = file.size});
    const auto place =
        bundle_folder(player, *base) / oa::data::content_bundles::content_record_name;
    OA_CHECK(write_content_record(place, record, nullptr));
}

/// Asks whether a player's own start opens the setup, away from the
/// driver this test draws with.
bool starts_with_setup(const StartOptions& options) {
    const char* ci = SDL_getenv("CI");
    const std::string kept = ci ? ci : "";
    SDL_unsetenv_unsafe("CI");
    OA_CHECK(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "x11", SDL_HINT_OVERRIDE));
    const bool due = setup_before_game_due(options, true);
    OA_CHECK(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
    if (ci)
        SDL_setenv_unsafe("CI", kept.c_str(), 1);
    return due;
}

/// Opens a fresh window session without sharing the last visit's cache.
void visit_window(
    SDL_Window* window,
    SDL_Renderer* renderer,
    const Demo& ta,
    const Demo& kingdoms,
    Route route,
    Visit visit
) {
    // Before choosing a game the player can also get a Kingdoms-only language.
    const std::string pack =
        R"(,{"kind":"oalang","id":"en-xk","name":"Pseudo","release":1,"size":1,)"
        R"("supportedGames":["kingdoms"],"needs":"game-fonts","sha256":")" +
        kingdoms.hex + R"(","file":"/v1/p/)" + kingdoms.hex + R"(.oalang"})";
    Registry site(ta, kingdoms, visit == Visit::escape ? pack : "");
    const auto& demo = route == Route::kingdoms ? kingdoms : ta;
    content::DemoSource source{
        site.options.builtin_folder, "ridge", now, {ta.release, kingdoms.release}
    };
    const auto folder =
        site.player / "Games" / (route == Route::kingdoms ? "kingdoms-demo" : "totala-demo");
    Walk walk{site, demo, visit, folder};
    site.server.handle("POST", "/api/v1/downloads", [&walk](const auto&) {
        if (!until([&] { return walk.progress_shown.load(); }))
            return json(503, "");
        return json(
            428,
            R"({"error":"challenge_required","message":"confirm you are a person",)"
            R"("challenge":{"code":"HXQ7-4KP2","verify":"https://downloads.example.net/verify?c=HXQ7-4KP2",)"
            R"("expires":"2026-02-01T00:00:00Z","poll":3}})"
        );
    });
    prefs::Values values;
    if (visit == Visit::off)
        content::turn_install_id_off(values, "ridge");
    if (visit == Visit::skip)
        values[std::string(setup::preference_key)] = setup::preference_done;
    // A chosen Interface size is the setup's from its first step, as it is over the menu.
    // Auto fits the window instead.
    if (route == Route::desktop && (visit == Visit::escape || visit == Visit::copy)) {
        walk.scale_percent = visit == Visit::escape ? 200 : 100;
        values["open-annihilation.interface-size"] = std::to_string(walk.scale_percent);
    }
    prefs::save(site.preferences, values);
    if (visit == Visit::offline)
        site.server.stop();

    if (visit == Visit::headless) {
        // Even a cached installer must stay out of an automated check.
        content::Service cached(site.options);
        cached.start();
        OA_CHECK(until([&] { return !cached.snapshot()->entries.empty(); }));
    }

    site.server.clear_log();
    GameFilesHooks hooks;
    hooks.context = &walk;
    hooks.capabilities = [](void*) {
        return static_cast<uint32_t>(GameFilesCapability::pick_folder) |
               static_cast<uint32_t>(GameFilesCapability::pick_files) |
               static_cast<uint32_t>(GameFilesCapability::shared_documents);
    };
    hooks.show_picker = [](void* context, PickKind kind, PickerDone done, void* data) {
        auto& visited = *static_cast<Walk*>(context);
        std::vector<std::string> paths;
        if (visited.picks.size() < visited.answers.size())
            paths.push_back(oa::platform::path_to_utf8(visited.answers[visited.picks.size()]));
        visited.picks.push_back(kind);
        done(data, paths, false, nullptr);
    };
    set_game_files_hooks(hooks);
    const auto* local = visit == Visit::ordinary_check ? nullptr : &source;
    if (route == Route::desktop) {
        StartOptions options;
        options.check_setup_window = true;
        options.unattended = visit == Visit::unattended;
        options.headless_check = visit == Visit::headless;
        options.skip_intro = options.mute = true;
        options.preferences_file = site.preferences;
        options.user_folder = site.player;
        options.data_dir = site.data;
        // An automated start is given no local registry, so its demo stays off.
        LibraryDemoDownload demos(
            options, options.unattended || options.headless_check ? nullptr : local
        );
        SetupDisplay display{window, renderer};
        display.demos = &demos;
        if (visit == Visit::escape) {
            display.entry = SetupEntry::first_start;
            options.check_first_run = true; // Allow Ridge's language catalogue.
        }
        if (visit == Visit::located) {
            options.check_setup_window = false;
            display.entry = SetupEntry::first_start;
            walk.answers = {site.root, playable_folder(site.root / "installed")};
            OA_CHECK(starts_with_setup(options));
        }
        display.check = {
            &walk,
            [](void* context,
               const setup::Model& model,
               const setup::Scene& scene,
               const kit::Frame& frame) {
                static_cast<Walk*>(context)->desktop(model, scene, frame);
            },
            local,
            visit != Visit::copy && visit != Visit::ordinary_check
        };
        const auto end = run_setup_before_game(options, display, true, {});
        if (options.unattended || options.headless_check || visit == Visit::ordinary_check)
            OA_CHECK(site.server.requests().empty());
        if (visit == Visit::located) {
            // Its own start then plays the folder, and goes on at online features.
            OA_CHECK(end == SetupBefore::located && walk.stage == Stage::play);
            OA_CHECK(!setup_copied_this_start() && !starts_with_setup(options));
            OA_CHECK(setup_menu_step() == setup::Step::online);
            OA_CHECK(setup_menu_walk() == setup::Walk::located);
            // A window closed over the Library's setup closes the game under it.
            display.entry = SetupEntry::install;
            SDL_Event close{};
            close.type = SDL_EVENT_QUIT;
            OA_CHECK(SDL_PushEvent(&close));
            OA_CHECK(run_setup_before_game(options, display, true, {}) == SetupBefore::quit);
            OA_CHECK(SDL_HasEvent(SDL_EVENT_QUIT));
            SDL_FlushEvent(SDL_EVENT_QUIT);
        } else if (visit == Visit::copy || visit == Visit::ordinary_check) {
            OA_CHECK(end == SetupBefore::copied && setup_copied_this_start());
            OA_CHECK(walk.stage == Stage::play);
            // The game's own start finds the copy, and shows nothing.
            display.check = {};
            display.entry = SetupEntry::game_start;
            write_whole_copy(site.player);
            OA_CHECK(run_setup_before_game(options, display, true, {}) == SetupBefore::not_run);
            OA_CHECK(setup_menu_step() == setup::Step::online);
            OA_CHECK(setup_menu_walk() == setup::Walk::setup);
        } else if (visit == Visit::install) {
            OA_CHECK(end == SetupBefore::copied && setup_copied_this_start());
            OA_CHECK(setup_menu_step() == setup::Step::online && walk.stage == Stage::play);
        } else {
            OA_CHECK(end == (visit == Visit::skip ? SetupBefore::skipped : SetupBefore::quit));
            OA_CHECK(!setup_copied_this_start() && walk.stage == Stage::leave);
        }
    } else {
        game_files::LocatedInstall selected;
        GameFilesScreenRequest request;
        if (visit == Visit::manage)
            request.entry = GameFilesEntry::manage;
        request.window = window;
        request.renderer = renderer;
        request.paths = game_files::import_paths(
            site.player / "game", visit == Visit::no_cache ? fs::path{} : site.data
        );
        request.user_folder = site.player;
        request.preferences_file = site.preferences;
        request.selection = route == Route::kingdoms ? &selected : nullptr;
        request.check = {
            &walk,
            [](void* context, GameFilesScreen& screen_view) {
                static_cast<Walk*>(context)->game_files(screen_view);
            },
            local
        };
        const auto end = run_game_files_screen(request);
        if (visit == Visit::install) {
            OA_CHECK(end == GameFilesEnd::play && walk.stage == Stage::play);
            if (route == Route::kingdoms)
                OA_CHECK(selected.folder == folder && selected.game_id == "kingdoms");
        } else {
            OA_CHECK(end == GameFilesEnd::quit && walk.stage == Stage::leave);
            OA_CHECK(walk.picks.size() == (visit == Visit::manage ? 0u : 2u));
            if (visit != Visit::offline)
                OA_CHECK(site.server.requests().empty());
        }
    }
    set_game_files_hooks({});
    site.server.stop();
    if (visit == Visit::install) {
        OA_CHECK(site.bodies(demo.path).size() == 3);
        OA_CHECK(archive_matches(folder / demo.release.archive_name, demo.release));
        const auto record = read_content_record(folder / ".oa-content", nullptr);
        OA_CHECK(record.bundle_id == demo.release.folder_name && record.files.size() == 1);
        OA_CHECK(
            read_bytes(content::downloads_folder(site.data) / (demo.hex + ".installer")) ==
            demo.installer
        );
    } else {
        OA_CHECK(!fs::exists(folder));
        if (visit != Visit::skip && visit != Visit::escape)
            OA_CHECK(site.bodies("/api/v1/downloads").empty());
    }
}

/// Returns how light a colour is, 0 to 1, as the web's accessibility guidelines work it out.
double lightness(int red, int green, int blue) {
    const auto linear = [](int channel) {
        const double share = channel / 255.0;
        return share <= 0.04045 ? share / 12.92 : std::pow((share + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(red) + 0.7152 * linear(green) + 0.0722 * linear(blue);
}

/// The bars of the Game files screen and of the locator carry each colour set's own text, at
/// the contrast the guidelines ask of small text.
void bars_can_be_read() {
    namespace paint = oa::ui::paint;
    namespace gf = oa::ui::game_files;
    constexpr double least_contrast = 4.5;
    for (const auto* tones : {&kit::olive_tones, &kit::parchment_tones, &kit::grey_tones}) {
        for (const auto role : {kit::Role::header_bar, kit::Role::footer_band, kit::Role::banner}) {
            paint::Canvas canvas = paint::make_canvas(64, 32);
            kit::DisplayList parts;
            kit::plain_part(parts.items, role, {0, 0, 64, 32}, gf::line_colour);
            paint_game_files(canvas, parts, nullptr, 1.0F, {}, *tones);
            const paint::Rgba bar = paint::pixel_at(canvas, 32, 16);
            const double under = lightness(bar.r, bar.g, bar.b);
            for (const kit::Colour& ink :
                 {gf::text_colour, gf::dim_colour, gf::green_colour, gf::amber_colour}) {
                const paint::Rgba text = ink.in(*tones);
                const double over = lightness(text.r, text.g, text.b);
                OA_CHECK(
                    (std::max(over, under) + 0.05) / (std::min(over, under) + 0.05) >=
                    least_contrast
                );
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    const Demo ta(demo_1997, argc >= 2 ? argv[1] : nullptr);
    const Demo kingdoms(kingdoms_demo, argc == 3 ? argv[2] : nullptr);
    OA_CHECK(!ta.installer.empty() && !kingdoms.installer.empty());
    bars_can_be_read();
    OA_CHECK(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("Demo", 1280, 800, SDL_WINDOW_HIDDEN);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, "software") : nullptr;
    OA_CHECK(window && renderer);
    if (renderer && !ta.installer.empty() && !kingdoms.installer.empty()) {
        for (const auto route : {Route::totala, Route::kingdoms, Route::desktop}) {
            visit_window(window, renderer, ta, kingdoms, route, Visit::install);
            visit_window(window, renderer, ta, kingdoms, route, Visit::off);
            visit_window(window, renderer, ta, kingdoms, route, Visit::offline);
        }
        visit_window(window, renderer, ta, kingdoms, Route::desktop, Visit::copy);
        visit_window(window, renderer, ta, kingdoms, Route::desktop, Visit::ordinary_check);
        visit_window(window, renderer, ta, kingdoms, Route::desktop, Visit::located);
        visit_window(window, renderer, ta, kingdoms, Route::desktop, Visit::escape);
        visit_window(window, renderer, ta, kingdoms, Route::desktop, Visit::skip);
        visit_window(window, renderer, ta, kingdoms, Route::desktop, Visit::headless);
        visit_window(window, renderer, ta, kingdoms, Route::desktop, Visit::unattended);
        visit_window(window, renderer, ta, kingdoms, Route::totala, Visit::manage);
        visit_window(window, renderer, ta, kingdoms, Route::totala, Visit::no_cache);
        visit_window(window, renderer, ta, kingdoms, Route::totala, Visit::ordinary_check);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return oa::test::check_exit_status();
}
