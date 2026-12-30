// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/game_picker_window.hpp"

#include "device_events.hpp"
#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/window_surface.hpp"
#include "oa/app/startup/game_files_paint.hpp"
#include "oa/app/startup/game_files_screen.hpp"
#include "oa/app/startup/host_display.hpp"
#include "oa/app/startup/setup_before_game.hpp"
#include "oa/app/startup/window_handover.hpp"
#include "oa/app/startup/window_pixels.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/kit/first_run.hpp"
#include "oa/ui/paint/painter.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <tuple>

namespace oa::app {

namespace {

namespace picker = oa::ui::game_picker;

/// Whether a window opens at the display's own pixel density by itself.
constexpr bool kNativeDensityWindows = OA_NATIVE_DENSITY_WINDOWS != 0;
/// Whether the build's touch controls are on from the start.
constexpr bool kTouchFirst = OA_TOUCH_FIRST != 0;

/// Routes live and scripted presses through the same picker controls.
picker::Action picker_input(
    picker::Screen& screen,
    const SDL_Event& event,
    const WindowSurface& surface,
    const oa::ui::kit::Frame& frame
) {
    const auto across = [&](float x, int sdl_span) {
        return picker_layout_point(
            x, sdl_span, surface.pixel_width, frame.scale_percent, frame.area.x
        );
    };
    const auto down = [&](float y, int sdl_span) {
        return picker_layout_point(
            y, sdl_span, surface.pixel_height, frame.scale_percent, frame.area.y
        );
    };
    switch (event.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return picker::Action::cancel;
    case SDL_EVENT_KEY_DOWN:
        switch (event.key.scancode) {
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE:
            return picker::press_key(screen, picker::Key::enter);
        case SDL_SCANCODE_ESCAPE:
            return picker::press_key(screen, picker::Key::escape);
        case SDL_SCANCODE_TAB:
            return picker::press_key(
                screen, (event.key.mod & SDL_KMOD_SHIFT) ? picker::Key::back_tab : picker::Key::tab
            );
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_RIGHT:
            return picker::press_key(screen, picker::Key::right);
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_LEFT:
            return picker::press_key(screen, picker::Key::left);
        default:
            break;
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (event.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            return picker::press_pad(screen, picker::PadButton::left);
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return picker::press_pad(screen, picker::PadButton::right);
        case SDL_GAMEPAD_BUTTON_SOUTH:
            return picker::press_pad(screen, picker::PadButton::accept);
        case SDL_GAMEPAD_BUTTON_EAST:
            return picker::press_pad(screen, picker::PadButton::cancel);
        default:
            break;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (event.motion.which != SDL_TOUCH_MOUSEID)
            static_cast<void>(picker::hover_pointer(
                screen,
                across(event.motion.x, surface.sdl_width),
                down(event.motion.y, surface.sdl_height)
            ));
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.which != SDL_TOUCH_MOUSEID && event.button.button == SDL_BUTTON_LEFT)
            return picker::press_pointer(
                screen,
                across(event.button.x, surface.sdl_width),
                down(event.button.y, surface.sdl_height)
            );
        break;
    case SDL_EVENT_FINGER_UP:
        return picker::press_touch(screen, across(event.tfinger.x, 1), down(event.tfinger.y, 1));
    default:
        break;
    }
    return picker::Action::none;
}

} // namespace

std::optional<ChosenStart> pick_game(
    const StartOptions& options,
    const FramePolicy& policy,
    const GameFolders& folders,
    const std::vector<automation::InputEvent>& events,
    bool after_setup
) {
    apply_stored_interface_language(options);
    StartOptions picker_options = options;
    picker_options.native_density_windows = kNativeDensityWindows;
    HostDisplay display(policy);
    display.initialize(picker_options);
    auto* renderer = display.renderer_host.renderer();
    RenderState render_state(renderer);
    render_state.use_window_pixels();
    WindowFrame window_frame(renderer, "the game picker");

    WindowSurface surface = window_surface(display.window, renderer);
    if (surface.pixel_width <= 0 || surface.pixel_height <= 0) {
        surface.points_width = picker::default_width;
        surface.points_height = picker::default_height;
        surface.pixel_width = picker::default_width;
        surface.pixel_height = picker::default_height;
        surface.sdl_width = picker::default_width;
        surface.sdl_height = picker::default_height;
        surface.density = 1.0F;
    }
    const int32_t interface_percent = setup_interface_percent(options.preferences_file);
    // The safe room at the setup's scale, so the two look alike.
    const auto room_of = [&] {
        oa::ui::game_files::Viewport viewport;
        viewport.width = surface.pixel_width;
        viewport.height = surface.pixel_height;
        viewport.px_per_point = surface.density;
        std::ignore = read_window_viewport(display.window, renderer, viewport);
        absorb_render_safe(renderer, viewport);
        return setup_window_frame(viewport, interface_percent);
    };
    oa::ui::kit::Frame frame = room_of();

    std::array<PickerInstall, game_count> found;
    for (const GameId game : all_games) {
        const GameRow& row = game_row(game);
        found[static_cast<std::size_t>(game)] = {folders[row.full()], !folders[row.demo()].empty()};
    }
    const PickerPlaces places{
        oa::platform::game_installs::home_folder(), oa::platform::preferences::documents_directory()
    };
    const picker::Installs installs = installs_present(found, places, kTouchFirst);
    auto screen = open_game_picker(installs, frame.area.width, frame.area.height);
    if (after_setup) {
        namespace first_run = oa::ui::first_run;
        const auto place = first_run::step_place(first_run::Step::game, first_run::Walk::setup);
        screen.step.name = oa::data::languages::interface_text("THE GAMES");
        screen.step.pattern = oa::data::languages::interface_text(oa::ui::kit::step_line_pattern);
        screen.step.index = place.index;
        screen.step.count = place.count;
    }

    namespace text = oa::platform::text_font;
    auto fonts = text::FontStack::open(text::bundled_font_directory());
    oa::ui::kit::Fonts type;
    type.modern = fonts.get();
    type.size_class = screen.size_class;

    auto pixels = oa::ui::paint::make_canvas(surface.pixel_width, surface.pixel_height);

    const automation::WindowPlacement placement{
        display.window, renderer, SDL_GetWindowID(display.window), surface.density
    };
    automation::StepMaker script(placement, {}, 0, 0);
    for (const auto& event : events)
        if (!script.make(event, 1, false))
            throw std::runtime_error("Cannot place a game choice event");
    note_the_picker( // before the window waits for a choice
        std::cout,
        screen,
        events.empty());
    std::size_t next = 0;
    for (;;) {
        if (pixels.width != surface.pixel_width || pixels.height != surface.pixel_height)
            pixels = oa::ui::paint::make_canvas(surface.pixel_width, surface.pixel_height);
        type.size_class = screen.size_class;
        // The window's own title bar names the program; full screen has none.
        screen.windowed = (SDL_GetWindowFlags(display.window) & SDL_WINDOW_FULLSCREEN) == 0;
        oa::ui::paint::Painter painter(pixels);
        oa::ui::kit::Canvas canvas;
        canvas.tones = &picker_tones;
        painter.fill_rect({0, 0, pixels.width, pixels.height}, canvas.tones->panel);
        canvas.fonts = &type;
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = fonts.get();
        canvas.smooth.scale_percent = frame.scale_percent;
        canvas.smooth.origin = {frame.area.x, frame.area.y};
        show_the_picker( // each frame, before it is presented
            screen,
            canvas);
        if (!window_frame.show(pixels, render_state, &display.renderer_host))
            throw std::runtime_error(SDL_GetError());
        SDL_Event event;
        if (!events.empty()) {
            if (next == script.steps().size())
                throw std::runtime_error("No game chosen by the input events");
            event = script.steps()[next++].event;
        } else {
            InputEvent input;
            if (!display.game.poll(event, input, -1))
                throw std::runtime_error(SDL_GetError());
        }
        if (event.type == SDL_EVENT_GAMEPAD_ADDED)
            display.game.open_pad(event.gdevice.which);
        if (event.type == SDL_EVENT_WINDOW_RESIZED ||
            event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
            event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
            event.type == SDL_EVENT_RENDER_DEVICE_RESET ||
            event.type == SDL_EVENT_RENDER_TARGETS_RESET) {
            if (event.type == SDL_EVENT_RENDER_DEVICE_RESET)
                window_frame.drop_texture();
            const WindowSurface updated = window_surface(display.window, renderer);
            if (updated.pixel_width > 0 && updated.pixel_height > 0 && updated.points_width > 0 &&
                updated.points_height > 0) {
                surface = updated;
                frame = room_of();
                picker::layout(screen, frame.area.width, frame.area.height);
            }
            continue;
        }
        const auto choice = choice_from(launch_for(picker_input(screen, event, surface, frame)));
        if (choice.stays())
            continue;
        if (choice.leaves()) {
            if (!options.snapshot.empty()) {
                std::string error;
                if (!write_game_files_png(options.snapshot, pixels, &error))
                    throw std::runtime_error(error);
            }
            return std::nullopt;
        }
        if (choice.start.files || choice.start.installer)
            keep_window_for_next_screen();
        else
            keep_window_for_game(choice.start.game);
        return choice.start;
    }
}

} // namespace oa::app
