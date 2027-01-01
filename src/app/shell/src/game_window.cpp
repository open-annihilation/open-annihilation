// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's SDL window: create, poll, present and close.

#include "oa/app/shell/game_window.hpp"

#include "input_events.hpp"

#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/kept_window.hpp"
#include "oa/app/shell/offscreen_window.hpp"
#include "oa/app/shell/window_errors.hpp"
#include "oa/app/shell/window_icon.hpp"
#include "oa/app/shell/window_surface.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::app {
namespace {

namespace keys = oa::ui::key_bindings;
namespace reader = oa::platform::screen_reader;
namespace automation = oa::app::automation;

/// The sign of one wheel axis, as one notch.
///
/// @param value the axis
/// @return 1, -1 or 0
int8_t notch_sign(float value) {
    if (value > 0.F)
        return 1;
    if (value < 0.F)
        return -1;
    return 0;
}

/// Keeps the player from dragging a window under the size the smallest layout
/// of Open Annihilation's dialogs needs, where their buttons would lie past
/// its edges. A window left smaller than that opens at it; a size
/// --resolution names, or a smaller one the game itself opens at, is kept.
///
/// @param window the game's window, just opened
/// @param request what the window's first size was worked out from
void hold_usable_size(SDL_Window* window, const WindowStartRequest& request) {
    const oa::platform::display_modes::Size own = request.resolution.value_or(
        oa::platform::display_modes::Size{request.fallback.width, request.fallback.height}
    );
    const oa::platform::display_modes::Size least{
        std::min(oa::ui::kit::compact_metrics.dialog_width, own.width),
        std::min(oa::ui::kit::compact_metrics.dialog_height, own.height)
    };
    // A window system that refuses leaves the window free to be any size.
    std::ignore = SDL_SetWindowMinimumSize(window, least.width, least.height);
}

/// Where a pointer event lies in the window's own pixels; none without a point.
///
/// @param event the SDL event
/// @param surface the window's drawing surface
/// @return the point
[[nodiscard]] std::optional<oa::ui::kit::Point>
window_point(const SDL_Event& event, const WindowSurface& surface) noexcept {
    SDL_FPoint at{};
    SDL_FPoint range{static_cast<float>(surface.sdl_width), static_cast<float>(surface.sdl_height)};
    switch (event.type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
        at = {event.tfinger.x, event.tfinger.y};
        range = {1.0F, 1.0F};
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        at = {event.wheel.mouse_x, event.wheel.mouse_y};
        break;
    case SDL_EVENT_MOUSE_MOTION:
        at = {event.motion.x, event.motion.y};
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        at = {event.button.x, event.button.y};
        break;
    default:
        return std::nullopt;
    }
    if (!(range.x > 0.0F) || !(range.y > 0.0F))
        return std::nullopt;
    return oa::ui::kit::Point{
        static_cast<int32_t>(std::floor(at.x * static_cast<float>(surface.pixel_width) / range.x)),
        static_cast<int32_t>(std::floor(at.y * static_cast<float>(surface.pixel_height) / range.y))
    };
}

/// The pointer in an event already converted onto the frame, cut to whole
/// pixels.
///
/// @param event the converted event
/// @return the point
[[nodiscard]] std::optional<oa::ui::kit::Point> frame_point(const SDL_Event& event) noexcept {
    switch (event.type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
        return oa::ui::kit::Point{
            static_cast<int32_t>(event.tfinger.x), static_cast<int32_t>(event.tfinger.y)
        };
    case SDL_EVENT_MOUSE_WHEEL:
        return oa::ui::kit::Point{
            static_cast<int32_t>(event.wheel.mouse_x), static_cast<int32_t>(event.wheel.mouse_y)
        };
    case SDL_EVENT_MOUSE_MOTION:
        return oa::ui::kit::Point{
            static_cast<int32_t>(event.motion.x), static_cast<int32_t>(event.motion.y)
        };
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return oa::ui::kit::Point{
            static_cast<int32_t>(event.button.x), static_cast<int32_t>(event.button.y)
        };
    default:
        return std::nullopt;
    }
}

/// Fills the extra fields of `input` from `event`, and the chord when it is a
/// key, a button or a wheel.
///
/// @param event the raw event
/// @param[out] input the translated event
void fill_input(const SDL_Event& event, InputEvent& input) {
    input = {};
    const uint8_t pointer_mods = physical_modifiers(SDL_GetModState());
    if (const auto chord = input_from_sdl(event, SDL_GetTicks(), pointer_mods))
        input.chord = *chord;
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
        input.kind = automation::InputKind::key_down;
        break;
    case SDL_EVENT_KEY_UP:
        input.kind = automation::InputKind::key_up;
        break;
    case SDL_EVENT_TEXT_INPUT:
        input.kind = automation::InputKind::text;
        if (event.text.text != nullptr)
            input.text = event.text.text;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        input.kind = automation::InputKind::pointer_move;
        input.from_touch_pointer = event.motion.which == SDL_TOUCH_MOUSEID;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        input.kind = automation::InputKind::button_down;
        input.from_touch_pointer = event.button.which == SDL_TOUCH_MOUSEID;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        input.kind = automation::InputKind::button_up;
        input.from_touch_pointer = event.button.which == SDL_TOUCH_MOUSEID;
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        input.kind = automation::InputKind::wheel;
        input.from_touch_pointer = event.wheel.which == SDL_TOUCH_MOUSEID;
        float away = event.wheel.y;
        if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
            away = -away;
        input.wheel_turn = away;
        break;
    }
    case SDL_EVENT_FINGER_DOWN:
        input.kind = automation::InputKind::finger_down;
        input.finger = true;
        input.finger_id = event.tfinger.fingerID;
        break;
    case SDL_EVENT_FINGER_MOTION:
        input.kind = automation::InputKind::finger_move;
        input.finger = true;
        input.finger_id = event.tfinger.fingerID;
        break;
    case SDL_EVENT_FINGER_UP:
        input.kind = automation::InputKind::finger_up;
        input.finger = true;
        input.finger_id = event.tfinger.fingerID;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        input.kind = automation::InputKind::pad_down;
        input.pad_button = event.gbutton.button;
        input.joystick_id = event.gbutton.which;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        input.kind = automation::InputKind::pad_up;
        input.pad_button = event.gbutton.button;
        input.joystick_id = event.gbutton.which;
        break;
    default:
        break;
    }
}

/// The glyph Shift produces, when it is a symbol rather than a letter.
///
/// A key event keeps the unshifted code and records Shift separately, so the
/// shortcut card's `?` is this glyph of the `/` key. A capital is the same
/// chord as its letter and is left unset.
///
/// @param scancode the position
/// @param printed the character the key prints with no modifier
/// @return the glyph, or 0
char32_t shifted_glyph(SDL_Scancode scancode, char32_t printed) {
    const SDL_Keycode shifted_code = SDL_GetKeyFromScancode(scancode, SDL_KMOD_SHIFT, false);
    if (shifted_code <= 0)
        return 0;
    const auto shifted_bits = static_cast<uint32_t>(shifted_code);
    if ((shifted_bits & keys::position_key_code_bit) != 0 || shifted_bits > 0x10FFFF)
        return 0;
    const auto shifted = static_cast<char32_t>(shifted_bits);
    if ((shifted >= U'A' && shifted <= U'Z') || (shifted >= U'a' && shifted <= U'z'))
        return 0;
    if (shifted == printed)
        return 0;
    return shifted;
}

} // namespace

keys::KeyboardMap keyboard_in_use() {
    keys::KeyboardMap map;
    const int limit =
        std::min(static_cast<int>(SDL_SCANCODE_COUNT), static_cast<int>(keys::scancode_limit));
    for (int index = 1; index < limit; ++index) {
        const auto scancode = static_cast<SDL_Scancode>(index);
        const SDL_Keycode event_code = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, true);
        const SDL_Keycode printed_code = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
        char32_t printed = 0;
        if (printed_code > 0) {
            const auto printed_bits = static_cast<uint32_t>(printed_code);
            if ((printed_bits & keys::position_key_code_bit) == 0)
                printed = static_cast<char32_t>(printed_bits);
        }
        map.set(
            static_cast<uint16_t>(index),
            static_cast<uint32_t>(event_code),
            printed,
            shifted_glyph(scancode, printed)
        );
    }
    return map;
}

uint8_t physical_modifiers(SDL_Keymod mods) {
    const auto value = static_cast<uint32_t>(mods);
    uint8_t bits = 0;
    if ((value & SDL_KMOD_CTRL) != 0)
        bits = static_cast<uint8_t>(bits | keys::ctrl);
    if ((value & SDL_KMOD_SHIFT) != 0)
        bits = static_cast<uint8_t>(bits | keys::shift);
    if ((value & SDL_KMOD_ALT) != 0)
        bits = static_cast<uint8_t>(bits | keys::alt);
    if ((value & SDL_KMOD_GUI) != 0)
        bits = static_cast<uint8_t>(bits | keys::meta);
    return bits;
}

std::optional<keys::InputEvent>
input_from_sdl(const SDL_Event& event, uint64_t time_ms, uint8_t pointer_modifiers) {
    keys::InputEvent input;
    input.time_ms = time_ms;
    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) {
        input.kind = keys::InputKind::key;
        input.down = event.key.down;
        input.repeat = event.key.repeat;
        const auto scan = static_cast<uint32_t>(event.key.scancode);
        input.scancode = scan < keys::scancode_limit ? static_cast<uint16_t>(scan) : uint16_t{0};
        input.key_code = static_cast<uint32_t>(event.key.key);
        input.modifiers = physical_modifiers(event.key.mod);
        return input;
    }
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        input.kind = keys::InputKind::button;
        input.down = event.button.down;
        input.button = event.button.button;
        input.clicks = event.button.clicks;
        input.modifiers = pointer_modifiers;
        return input;
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL) {
        float across = event.wheel.x;
        float away = event.wheel.y;
        if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
            across = -across;
            away = -away;
        }
        input.kind = keys::InputKind::wheel;
        input.down = true;
        input.wheel_x = notch_sign(across);
        input.wheel_y = notch_sign(away);
        input.modifiers = pointer_modifiers;
        return input;
    }
    return std::nullopt;
}

InputEvent input_from_script(const automation::InputEvent& event) {
    InputEvent input;
    input.kind = event.kind;
    switch (event.kind) {
    case automation::InputKind::key_down:
    case automation::InputKind::key_up:
        input.chord.kind = keys::InputKind::key;
        input.chord.down = event.kind == automation::InputKind::key_down;
        input.chord.scancode = event.scancode < keys::scancode_limit
                                   ? static_cast<uint16_t>(event.scancode)
                                   : uint16_t{0};
        input.chord.key_code = event.keycode;
        break;
    case automation::InputKind::text:
        input.text = event.text;
        break;
    case automation::InputKind::pointer_move:
        break;
    case automation::InputKind::button_down:
    case automation::InputKind::button_up:
        input.chord.kind = keys::InputKind::button;
        input.chord.down = event.kind == automation::InputKind::button_down;
        input.chord.clicks = event.clicks;
        if (event.button == automation::PointerButton::right)
            input.chord.button = SDL_BUTTON_RIGHT;
        else if (event.button == automation::PointerButton::middle)
            input.chord.button = SDL_BUTTON_MIDDLE;
        else
            input.chord.button = SDL_BUTTON_LEFT;
        break;
    case automation::InputKind::wheel:
        input.chord.kind = keys::InputKind::wheel;
        input.chord.down = true;
        input.chord.wheel_x = notch_sign(static_cast<float>(event.wheel_x));
        input.chord.wheel_y = notch_sign(static_cast<float>(event.wheel_y));
        input.wheel_turn = static_cast<float>(event.wheel_y);
        break;
    case automation::InputKind::pad_down:
    case automation::InputKind::pad_up:
        input.chord.kind = keys::InputKind::pad;
        input.chord.down = event.kind == automation::InputKind::pad_down;
        input.pad_button = static_cast<uint8_t>(event.pad);
        break;
    case automation::InputKind::finger_down:
    case automation::InputKind::finger_move:
    case automation::InputKind::finger_up:
        input.finger = true;
        input.finger_id = event.finger;
        break;
    case automation::InputKind::pad_stick:
        break;
    }
    if (event.has_point)
        input.frame = oa::ui::kit::Point{event.x, event.y};
    return input;
}

bool screen_reader_hides_window(reader::Preference mode) {
    if (mode == reader::Preference::off)
        return false;
    return mode == reader::Preference::on || reader::reader_running();
}

void attach_screen_reader_and_show(SDL_Window* window, reader::Preference mode) {
    if (window == nullptr || (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) == 0)
        return;
    reader::set_preference(mode);
    reader::note_attach_finished(window, reader::attach(window));
    SDL_ShowWindow(window);
}

SDL_WindowFlags screen_reader_window_flags(SDL_WindowFlags flags, bool hide_until_attached) {
#if defined(_WIN32)
    if (hide_until_attached)
        return flags | SDL_WINDOW_HIDDEN;
#else
    (void)hide_until_attached;
#endif
    return flags;
}

void set_window_icon(SDL_Window* window) {
    WindowIcon icon;
    std::string error;
    if (!decode_window_icon(window_icon_png(), icon, error)) {
        std::cerr << "open-annihilation: window icon: " << error << '\n';
        return;
    }
    SDL_Surface* surface = SDL_CreateSurfaceFrom(
        static_cast<int>(icon.width),
        static_cast<int>(icon.height),
        SDL_PIXELFORMAT_RGBA32,
        icon.pixels.data(),
        static_cast<int>(icon.width * window_icon_pixel_bytes)
    );
    if (surface == nullptr) {
        std::cerr << "open-annihilation: window icon: " << SDL_GetError() << '\n';
        return;
    }
    std::ignore = SDL_SetWindowIcon(window, surface);
    SDL_DestroySurface(surface);
}

void GameWindow::open(const char* title, const WindowStart& start, const OpenRequest& request) {
    if (const char* const driver = SDL_GetCurrentVideoDriver(); driver != nullptr)
        (void)survive_gone_windows(driver);
    // The window the part before this one left open, with the picture of the
    // wait on it; else a new one.
    const SDL_WindowFlags flags =
        windows_offscreen() ? request.flags | SDL_WINDOW_HIDDEN : request.flags;
    window_ = take_parked_window(title, flags);
    took_over_ = window_ != nullptr;
    WindowStart opened = start;
    if (took_over_) {
        opened.keeps_window = true;
    } else {
        window_ = create_game_window(title, start.width, start.height, flags, start.x, start.y);
        if (window_ == nullptr)
            throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
    }
    // One that could not be used stays under the new one until that is there.
    const WaitingPicture waiting = waiting_picture();
    drop_parked_window();
    waiting_ = waiting;
    if (!windows_offscreen())
        attach_screen_reader_and_show(window_, request.reader);
    if (request.place) {
        const PlaceBinding& place = *request.place;
        if (place.full_screen != nullptr)
            take_start_screen(window_, *place.full_screen, place.request, opened);
        bind_window_place(place.preferences, place.remember, place.first);
        set_window_place_watcher(&remember_open_window);
        hold_usable_size(window_, place.request);
        report_window_size(window_, place.desktop, place.steam_game_mode);
    }
    if (request.set_icon)
        set_window_icon(window_);
    host_ = request.host;
    if (host_ != nullptr) {
        host_->create(window_, request.host_faults, request.records);
    } else {
        owned_renderer_ = SDL_CreateRenderer(window_, nullptr);
        if (owned_renderer_ == nullptr)
            throw std::runtime_error(std::string("SDL_CreateRenderer: ") + SDL_GetError());
    }
    apply_asked_pixel_density(window_);
    redraw_wait();
}

void GameWindow::redraw_wait() {
    if (window_ != nullptr && renderer() != nullptr && waiting_)
        waiting_(window_, renderer(), host_);
}

void GameWindow::show_next_wait() noexcept {
    try {
        if (window_ != nullptr && renderer() != nullptr && waiting_picture())
            waiting_picture()(window_, renderer(), host_);
    } catch (const std::exception& error) {
        // The last picture stays on the window instead.
        std::cerr << "open-annihilation: the next part's picture was not drawn: " << error.what()
                  << '\n';
    }
}

void GameWindow::close() noexcept {
    pads_.clear();
    if (owned_renderer_ != nullptr) {
        SDL_DestroyRenderer(owned_renderer_);
        owned_renderer_ = nullptr;
    }
    host_ = nullptr;
    waiting_ = nullptr;
    took_over_ = false;
    if (window_ != nullptr) {
        if (!park_window(window_))
            SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
}

SDL_Renderer* GameWindow::renderer() const noexcept {
    if (host_ != nullptr)
        return host_->renderer();
    return owned_renderer_;
}

bool GameWindow::poll(SDL_Event& event, InputEvent& input, int timeout_ms) {
    input = {};
    if (window_ == nullptr)
        return false;
    bool arrived = false;
    if (timeout_ms < 0)
        arrived = SDL_WaitEvent(&event);
    else if (timeout_ms == 0)
        arrived = SDL_PollEvent(&event);
    else
        arrived = SDL_WaitEventTimeout(&event, timeout_ms);
    if (!arrived)
        return false;
    fill_input(event, input);
    return true;
}

void GameWindow::tell_pointer() noexcept {
    // The window system may only now say that the pointer is over the window.
    SDL_PumpEvents();
    if (window_ == nullptr || SDL_GetMouseFocus() != window_)
        return;
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.windowID = SDL_GetWindowID(window_);
    move.motion.state = SDL_GetMouseState(&move.motion.x, &move.motion.y);
    std::ignore = SDL_PushEvent(&move);
}

bool GameWindow::place_points(InputEvent& input, SDL_Event& event) {
    if (window_ == nullptr)
        return false;
    input.window = window_point(event, window_surface(window_, renderer()));
    if (!convert_event_to_frame(renderer(), event))
        return false;
    input.frame = frame_point(event);
    return true;
}

bool GameWindow::set_presented_frame(render_policy::MenuScaling scaling, int width, int height) {
    return set_frame_presentation(renderer(), scaling, width, height);
}

void GameWindow::draw_presented_frame(
    TiledTexture& frame, SDL_ScaleMode scale_mode, const SDL_FRect* destination, bool draw
) {
    SDL_Renderer* const drawn = renderer();
    if (!SDL_SetRenderDrawColor(drawn, 0, 0, 0, 255) || !SDL_RenderClear(drawn))
        throw_present_error("SDL render");
    if (draw)
        draw_frame(drawn, frame, scale_mode, destination);
}

std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> GameWindow::read_back() {
    SDL_Renderer* const drawn = renderer();
    int width = 0;
    int height = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    if (!SDL_GetRenderLogicalPresentation(drawn, &width, &height, &mode) ||
        !SDL_SetRenderLogicalPresentation(drawn, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED))
        throw std::runtime_error(std::string("SDL logical presentation: ") + SDL_GetError());
    SDL_Surface* pixels = SDL_RenderReadPixels(drawn, nullptr);
    if (pixels == nullptr)
        throw std::runtime_error(std::string("SDL_RenderReadPixels: ") + SDL_GetError());
    // The events that follow are placed through the frame's presentation.
    if (!SDL_SetRenderLogicalPresentation(drawn, width, height, mode)) {
        SDL_DestroySurface(pixels);
        throw std::runtime_error(std::string("SDL logical presentation: ") + SDL_GetError());
    }
    SDL_Surface* words = SDL_ConvertSurface(pixels, SDL_PIXELFORMAT_XRGB8888);
    SDL_DestroySurface(pixels);
    if (words == nullptr)
        throw std::runtime_error(std::string("SDL_ConvertSurface: ") + SDL_GetError());
    return {words, SDL_DestroySurface};
}

bool GameWindow::set_vsync(bool on) {
    SDL_Renderer* const drawn = renderer();
    if (drawn == nullptr)
        return false;
    return SDL_SetRenderVSync(drawn, on ? 1 : 0);
}

void GameWindow::text_input(bool on) {
    if (window_ == nullptr)
        return;
    if (on == SDL_TextInputActive(window_))
        return;
    if (on)
        (void)SDL_StartTextInput(window_);
    else
        (void)SDL_StopTextInput(window_);
}

bool GameWindow::take_render(const SDL_Event& event) {
    if (host_ == nullptr)
        return false;
    return host_->take_event(event);
}

SDL_Gamepad* GameWindow::open_pad(SDL_JoystickID id) {
    const auto found = pads_.find(id);
    if (found != pads_.end())
        return found->second.get();
    SDL_Gamepad* pad = SDL_OpenGamepad(id);
    if (pad == nullptr)
        return nullptr;
    pads_.emplace(
        id, std::unique_ptr<SDL_Gamepad, decltype(&SDL_CloseGamepad)>(pad, SDL_CloseGamepad)
    );
    return pad;
}

void GameWindow::close_pad(SDL_JoystickID id) {
    pads_.erase(id);
}

void GameWindow::ensure_reader() {
    if (window_ == nullptr)
        return;
    if (reader::attached_to(window_)) {
        reader::refresh_window(window_);
        return;
    }
    if (reader::attach_skipped(window_))
        return;
    reader::note_attach_finished(window_, reader::attach(window_));
}

void GameWindow::detach_reader() {
    if (window_ != nullptr && reader::attached_to(window_))
        reader::detach();
}

} // namespace oa::app
