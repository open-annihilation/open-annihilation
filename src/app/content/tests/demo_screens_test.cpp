// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drive both native startup loops through the controls they painted.
#include "demo_registry.hpp"
#include "game_files_screen.hpp"
#include "oa/app/setup_before_game.hpp"
#include "oa/app/shell/game_files_hooks.hpp"
#include "oa/ui/kit/layout.hpp"

#include <cstdio>

namespace oa::app {

/// The test has no launch pump to release.
void release_launch_window() {
}

/// A picker must go through the platform hooks, never a system dialog.
FolderPick pick_folder_with_dialog(
    const fs::path&, std::string_view, fs::path*, std::string*, SDL_Window*, bool
) {
    OA_CHECK(false);
    return FolderPick::unavailable;
}

} // namespace oa::app

namespace {
namespace setup = oa::ui::first_run;
namespace kit = oa::ui::kit;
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
    ordinary_check
};
enum class Stage { offer, challenge, cancelled, corrupt, retry, play, local, leave };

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
    Stage stage{Stage::offer};
    std::vector<PickKind> picks{};
    uint64_t deadline{SDL_GetTicks() + 15000};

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

    /// Uses the setup footer, which changes from Download to Cancel and back.
    void desktop(const setup::Model& model, const setup::Scene& scene, const kit::Frame& frame) {
        if (model.step == setup::Step::language) {
            click(scene, frame, setup::next_id);
            return;
        }
        if (visit == Visit::copy || visit == Visit::ordinary_check) {
            OA_CHECK(!model.offers_demo_download && !model.downloading_demo);
            if (stage == Stage::offer) {
                OA_CHECK(model.step == setup::Step::game && model.sources.size() == 1);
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
        OA_CHECK(model.step == setup::Step::game);
        if (stage == Stage::challenge && !model.downloading_demo) {
            OA_CHECK(model.downloading_demo);
            click(scene, frame, setup::skip_id);
            return;
        }
        const auto press = [&](Button button) {
            if (button == Button::choose_folder) {
                click(scene, frame, setup::locate_id);
                return;
            }
            if (button == Button::cancel_download && visit == Visit::escape) {
                SDL_Event event{};
                event.type = SDL_EVENT_KEY_DOWN;
                event.key.key = SDLK_ESCAPE;
                event.key.down = true;
                OA_CHECK(SDL_PushEvent(&event));
                return;
            }
            const auto* locate = kit::control_of(scene.list, setup::locate_id);
            OA_CHECK(locate && locate->enabled != model.downloading_demo);
            click(scene, frame, setup::next_id);
        };
        if (stage == Stage::local && picks.size() == 1) {
            OA_CHECK(picks.front() == PickKind::game_folder);
            stage = Stage::leave;
            click(scene, frame, setup::skip_id);
            return;
        }
        step(model, scene.list, press, [&] { click(scene, frame, setup::skip_id); });
    }
};

/// Opens a fresh window session without sharing the last visit's cache.
void visit_window(
    SDL_Window* window,
    SDL_Renderer* renderer,
    const Demo& ta,
    const Demo& kingdoms,
    Route route,
    Visit visit
) {
    Registry site(ta, kingdoms);
    const auto& demo = route == Route::kingdoms ? kingdoms : ta;
    content::DemoSource source{
        site.options.builtin_folder, "ridge", now, ta.release, kingdoms.release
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
        static_cast<Walk*>(context)->picks.push_back(kind);
        done(data, {}, false, nullptr);
    };
    set_game_files_hooks(hooks);
    const auto* local = visit == Visit::ordinary_check ? nullptr : &source;
    if (route == Route::desktop) {
        Options options;
        options.check_setup_window = true;
        options.unattended = visit == Visit::unattended;
        options.headless_check = visit == Visit::headless;
        options.skip_intro = options.mute = true;
        options.preferences_file = site.preferences;
        options.user_folder = site.player;
        options.data_dir = site.data;
        SetupDisplay display{window, renderer};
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
        if (visit == Visit::copy || visit == Visit::ordinary_check) {
            OA_CHECK(end == SetupBefore::copied && setup_copied_this_start());
            OA_CHECK(walk.stage == Stage::play);
        } else if (visit == Visit::install) {
            OA_CHECK(end == SetupBefore::copied && setup_copied_this_start());
            OA_CHECK(setup_menu_step() == setup::Step::online && walk.stage == Stage::retry);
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
} // namespace

int main(int argc, char** argv) {
    const Demo ta(demo_1997, argc >= 2 ? argv[1] : nullptr);
    const Demo kingdoms(kingdoms_demo, argc == 3 ? argv[2] : nullptr);
    OA_CHECK(!ta.installer.empty() && !kingdoms.installer.empty());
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
