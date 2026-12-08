// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-brain-lab: a Brain Lab match started from the menus. The Library's
// Brains tab opens the setup from the built-in player's OPEN IN BRAIN LAB,
// a third seat and a team are set, and START starts the match once the main
// menu is free. The match is watched: the whole map shows, every unit is a
// radar contact, Tab, Shift+Tab and Q step the views, and no click, box,
// key or start selects a seat's unit. Restart plays the setup again.

#include "oa/app/runtime.hpp"

#include "brain_lab_state.hpp"
#include "oa/app/brain_lab.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/library/library.hpp"
#include "oa_layer.hpp"
#include "oa_layer_check.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
namespace {

namespace layout = oa::ui::display_layout;
namespace renderer = oa::ui::frontend_renderer;

/// The frames the check waits for the match to start after START.
constexpr int kStartFrames = 240;

/// Throws when a step of the check failed.
///
/// @param ok the step held
/// @param what the step
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("brain lab check: " + std::string(what));
}

} // namespace

void Runtime::check_brain_lab() {
    require(sdl_.window != nullptr, "the check needs the SDL presenter");
    bool running = true;
    const auto frame = [&] {
        run_frame(running);
        require(running, "a frame ended the run");
    };
    const auto frames = [&](int count) {
        for (int index = 0; index < count; ++index)
            frame();
    };
    const auto tap = [this](SDL_Keycode code, SDL_Keymod modifiers = SDL_KMOD_NONE) {
        bool going = true;
        for (const bool down : {true, false}) {
            SDL_Event event{};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.windowID = SDL_GetWindowID(sdl_.window);
            event.key.key = code;
            event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
            event.key.mod = modifiers;
            event.key.down = down;
            dispatch_event(event, going);
        }
        require(going, "a key ended the run");
    };
    const auto named = [this](std::string_view name) -> std::optional<AutomationControl> {
        std::vector<AutomationControl> controls;
        oa_layer().automation_controls(controls);
        for (const AutomationControl& control : controls)
            if (control.name == name && control.visible && control.window_width > 0 &&
                control.window_height > 0)
                return control;
        return std::nullopt;
    };
    const auto click_at = [this](layout::Point pixel) {
        for (const SDL_EventType type :
             {SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event event = window_pointer_event(
                sdl_.window,
                sdl_.renderer,
                type,
                pixel,
                type == SDL_EVENT_MOUSE_MOTION ? 0 : SDL_BUTTON_LEFT
            );
            bool going = true;
            dispatch_event(event, going);
            require(going, "a click ended the run");
        }
    };
    const auto click_named = [&](std::string_view name) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), std::string(name) + " is not shown");
        click_at(
            {control->window_x + control->window_width / 2,
             control->window_y + control->window_height / 2}
        );
        frame();
    };
    const auto top_is = [this](std::string_view name) {
        const LayerScreen* top = oa_layer().top();
        return top != nullptr && top->name() == name;
    };
    // The window's frame, as --snapshot keeps it: the stem, a word, .ppm.
    const auto snapshot = [&](std::string_view word) {
        if (options_.snapshot.empty())
            return;
        renderer::Surface presented;
        capture_frame_ = &presented;
        render();
        capture_frame_ = nullptr;
        const fs::path stem = options_.snapshot.parent_path() / options_.snapshot.stem();
        write_ppm(fs::path(stem) += "-" + std::string(word) + ".ppm", presented);
    };
    const auto window_of = [&](int width, int height) {
        require(
            SDL_SetWindowSize(sdl_.window, width, height) && SDL_SyncWindow(sdl_.window),
            "the window did not take " + std::to_string(width) + 'x' + std::to_string(height)
        );
        apply_output_mode();
        frames(2);
    };
    // Every control of the setup lies inside it, and no two meet.
    const auto laid_out_whole = [&](std::string_view size) {
        const LayerScreen* setup = oa_layer().find("brain-lab");
        require(setup != nullptr, "the setup is not open");
        const LayerPlacement placed = setup->placement(oa_layer().view());
        require(placed.points_width > 0 && placed.points_height > 0, "the setup is not placed");
        const oa::ui::kit::DisplayList list = setup->display_list();
        for (const oa::ui::kit::Control& control : list.controls) {
            const oa::ui::kit::Rect& rect = control.rect;
            require(
                rect.x >= 0 && rect.y >= 0 && rect.x + rect.width <= placed.points_width &&
                    rect.y + rect.height <= placed.points_height,
                control.name + " lies outside the setup at " + std::string(size)
            );
            for (const oa::ui::kit::Control& other : list.controls) {
                if (&other == &control)
                    continue;
                const oa::ui::kit::Rect& with = other.rect;
                const bool meet = rect.x < with.x + with.width && with.x < rect.x + rect.width &&
                                  rect.y < with.y + with.height && with.y < rect.y + rect.height;
                require(!meet, control.name + " meets " + other.name + " at " + std::string(size));
            }
        }
        snapshot("setup-" + std::string(size));
    };

    load(Screen::main_menu);
    frames(4);
    require(screen_ == Screen::main_menu, "the main menu did not open");

    // Library › Brains › the built-in player › OPEN IN BRAIN LAB.
    open_library(oa::ui::library::Tab::brains);
    frames(2);
    require(top_is("library"), "the Library did not open on Brains");
    click_named("oa.library.row.built-in");
    if (!named("oa.library.action.open-in-brain-lab") && named("oa.library.action"))
        click_named("oa.library.action");
    click_named("oa.library.action.open-in-brain-lab");
    require(top_is("brain-lab"), "OPEN IN BRAIN LAB did not open the setup");
    std::cout << "brain lab check: the setup opened from the Library\n";

    // A third seat, and the second seat on team 1.
    const BrainLabSetup& shown = brain_lab_state().setup;
    require(shown.seats.size() == 2, "the setup did not open on two seats");
    require(brain_lab_seat_builtin(shown.seats[0].brain), "seat 1 is not the built-in player");
    click_named("oa.brain-lab.seats.more");
    require(shown.seats.size() == 3, "MORE did not add a seat");
    click_named("oa.brain-lab.seat.2.team");
    require(shown.seats[1].team == 1, "the second seat's team did not step to 1");
    require(named("oa.brain-lab.seat.3.player").has_value(), "the third seat is not shown");
    require(!named("oa.brain-lab.problem").has_value(), "the setup says START is off");
    std::cout << "brain lab check: three seats, the second on team 1\n";
    // Ten seats fit the window at each size, and the setup comes back to three.
    for (int more = 0; more < 7; ++more)
        click_named("oa.brain-lab.seats.more");
    require(shown.seats.size() == 10, "MORE did not reach ten seats");
    require(
        !named("oa.brain-lab.seats.more").has_value() || !named("oa.brain-lab.seats.more")->enabled,
        "MORE stays on at ten seats"
    );
    window_of(1920, 1080);
    laid_out_whole("1920x1080");
    window_of(1280, 720);
    laid_out_whole("1280x720");
    window_of(kCanvasWidth, kCanvasHeight);
    laid_out_whole("640x480");
    for (int fewer = 0; fewer < 7; ++fewer)
        click_named("oa.brain-lab.seats.fewer");
    require(shown.seats.size() == 3, "FEWER did not come back to three seats");
    std::cout << "brain lab check: ten seats fit the setup at three window sizes\n";

    click_named("oa.brain-lab.start");
    require(
        oa_layer().find("brain-lab") == nullptr && oa_layer().find("library") == nullptr,
        "START did not close the setup and the Library"
    );
    for (int index = 0; index < kStartFrames && !brain_lab_running(); ++index)
        frame();
    require(brain_lab_running() && screen_ == Screen::match, "the match did not start");
    std::cout << "brain lab check: the match started\n";

    // The watcher's view: the whole map, every unit a contact, no seat's.
    require(
        match_->slotless_viewer() == oa::sim::match_runtime::SlotlessViewer::watcher &&
            match_->slotless_full_radar() && local_player_watches(),
        "the match is not watched"
    );
    require(
        watched_player_ == OA_PLAYER_COUNT && watched_sight_ == WatchedSight::whole_map,
        "the match does not open on the whole map"
    );
    require(!has_local_selection(), "the first seat's commander is selected");
    snapshot("match-whole-map");
    for (uint8_t player = 0; player < 3; ++player)
        require(
            match_->state().game.players[player].status == OA_PLAYER_STATUS_COMPUTER,
            "a seat is not a computer player"
        );
    require(
        match_->state().game.players[3].in_use == 0 ||
            match_->state().game.players[3].status != OA_PLAYER_STATUS_COMPUTER,
        "a fourth seat plays"
    );

    // No click, box or key selects a seat's unit.
    const int32_t middle_x = kBattlefieldLeft + kBattlefieldWidth / 2;
    const int32_t middle_y = kBattlefieldTop + 200;
    handle_match_left_click(static_cast<float>(middle_x), static_cast<float>(middle_y), 1);
    box_select_units(kBattlefieldLeft, kBattlefieldTop, kCanvasWidth, kCanvasHeight, false);
    select_match_unit(static_cast<float>(middle_x), static_cast<float>(middle_y), 1);
    tap(SDLK_A, SDL_KMOD_CTRL);
    tap(SDLK_C, SDL_KMOD_CTRL);
    frame();
    require(!has_local_selection(), "a click, a box or a key selected a seat's unit");
    std::cout << "brain lab check: nothing selects a seat's unit\n";

    // Tab and Shift+Tab step the seats' views, and Q shows the whole map.
    tap(SDLK_TAB);
    snapshot("match-seat-1");
    require(
        watched_player_ == 0 && match_->state().game.viewpoint_player == 0 &&
            watched_sight_ == WatchedSight::player && !match_->slotless_full_radar(),
        "Tab did not show seat 1's view"
    );
    tap(SDLK_TAB);
    require(watched_player_ == 1, "Tab did not show seat 2's view");
    tap(SDLK_TAB, SDL_KMOD_SHIFT);
    require(watched_player_ == 0, "Shift+Tab did not show seat 1's view");
    tap(SDLK_TAB);
    tap(SDLK_TAB);
    tap(SDLK_TAB);
    require(watched_player_ == OA_PLAYER_COUNT, "Tab past the last seat did not show the map");
    tap(SDLK_TAB);
    tap(SDLK_Q);
    require(
        watched_player_ == OA_PLAYER_COUNT && watched_sight_ == WatchedSight::whole_map &&
            match_->slotless_full_radar(),
        "Q did not show the whole map"
    );
    std::cout << "brain lab check: the views step and the whole map comes back\n";

    // The match plays.
    const uint32_t before = match_->state().game.tick;
    const GrantedTicks played = run_granted_ticks(60, false);
    require(played.ran > 0 && match_->state().game.tick > before, "the match did not play");
    require(!has_local_selection(), "a tick selected a seat's unit");
    std::cout << "brain lab check: the match played to tick " << match_->state().game.tick << '\n';

    // Restart plays the setup again from its start.
    restart_match();
    require(
        brain_lab_running() && match_ != nullptr && match_->state().game.tick < before + 60 &&
            match_->slotless_viewer() == oa::sim::match_runtime::SlotlessViewer::watcher,
        "Restart did not play the setup again"
    );
    require(brain_lab_state().setup.seats.size() == 3, "Restart lost the setup's seats");
    std::cout << "brain lab check: Restart played the setup again\n";
    leave_match();
    std::cout << "brain lab check: passed\n";
}

} // namespace oa::app
