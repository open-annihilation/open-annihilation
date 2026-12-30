// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's SDL window: both games open, poll, present and close through
// one host. The caller plans the start (plan_window_start) and passes the
// flags, the screen-reader preference, whether to set the icon, an optional
// place binding and an optional renderer host. A null host makes SDL's own
// renderer. Events become a key-bindings chord plus the pointer's points,
// typed text, a finger, a pad and the wheel's turn.
#pragma once

#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/kept_window.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/app/shell/screen_size.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/kit/layout.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace oa::app::automation {
enum class InputKind : uint8_t;
struct InputEvent;
} // namespace oa::app::automation

namespace oa::app {

/// A key, button or wheel chord plus the pointer, text, finger and pad.
struct InputEvent {
    oa::ui::key_bindings::InputEvent chord{};   ///< key, button or wheel; empty otherwise
    std::optional<oa::ui::kit::Point> frame{};  ///< in the presented frame; unset from poll
    std::optional<oa::ui::kit::Point> window{}; ///< in the window's own pixels; unset from poll
    std::string text{};                         ///< UTF-8 of a text event
    bool finger{};                              ///< the pointer event came from a finger
    uint64_t finger_id{};                       ///< which finger, as SDL or the script numbers it
    uint8_t pad_button{};                       ///< SDL gamepad button
    SDL_JoystickID joystick_id{};               ///< the pad or joystick the event names
    bool from_touch_pointer{};                  ///< a mouse event SDL synthesised from a finger
    float wheel_turn{}; ///< vertical wheel, flipped; the chord holds notches
    /// What happened, so a scripted event and a polled one take the same path;
    /// empty for an event this record does not carry.
    std::optional<oa::app::automation::InputKind> kind{};
};

/// How open remembers the window's place and applies the stored Screen size.
struct PlaceBinding {
    std::filesystem::path preferences{}; ///< the file that remembers the place; empty for none
    bool remember{};                     ///< this run keeps a change
    FirstPlace first{FirstPlace::saved}; ///< a first start's place, saved or held
    WindowStartRequest request{};        ///< what take_start_screen needs besides the start
    FullScreenSwitch* full_screen{};     ///< the switch take_start_screen writes
    oa::ui::engine_settings::ScreenSize desktop{}; ///< the size report_window_size logs
    bool steam_game_mode{};                        ///< Steam's Game Mode, for that report
};

/// What differs from one open to the next, besides the planned start.
struct OpenRequest {
    SDL_WindowFlags flags{}; ///< game_window_flags, then the reader's hide flag, then borderless
    oa::platform::screen_reader::Preference reader{
        oa::platform::screen_reader::Preference::automatic
    };
    bool set_icon{};                       ///< true asks open to call set_window_icon
    std::optional<PlaceBinding> place{};   ///< empty skips take_start_screen and the place calls
    RendererHost* host{};                  ///< creates the renderer; null uses SDL_CreateRenderer
    RenderFaultHooks host_faults{};        ///< passed to host->create; unused with a null host
    std::optional<RecordsPlace> records{}; ///< passed to host->create; unused with a null host
};

/// The one SDL window both games use.
class GameWindow {
  public:

    GameWindow() = default;
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
    GameWindow(GameWindow&&) = delete;
    GameWindow& operator=(GameWindow&&) = delete;

    /// Closes the window if it is still open.
    ~GameWindow() { close(); }

    /// Opens the window as `start` and `request` say. SDL's video must already
    /// be running. A place binding also takes the start screen, binds the
    /// place, watches it, holds the window to the smallest size OA's dialogs
    /// fit and reports the size. A host creates the renderer;
    /// a null host uses SDL_CreateRenderer. apply_asked_pixel_density runs
    /// once the renderer exists.
    ///
    /// A window the part before this one left open (keep_window) is taken over
    /// as it stands: its size, its place and full screen stay, and the picture
    /// of the wait is drawn as soon as the renderer exists. One that cannot be
    /// used closes once the new window is there.
    ///
    /// Throws std::runtime_error when the window or the renderer cannot be
    /// made.
    ///
    /// @param title the window's title
    /// @param start how the window opens
    /// @param request flags, reader, icon, place and renderer
    void open(const char* title, const WindowStart& start, const OpenRequest& request);

    /// Destroys the window, closes pads this window still holds, and destroys
    /// a renderer open made with SDL_CreateRenderer. A host's renderer is
    /// already gone after host.close. After keep_window the window itself
    /// stays on the screen for the next open. Leaves SDL to the caller
    /// (quit_sdl).
    void close() noexcept;

    /// Draws the picture keep_window named, for a window about to close. It is
    /// called while the renderer is still there; without a picture the last
    /// frame stays.
    void show_next_wait() noexcept;

    /// Tells whether open took over a window the part before this one left.
    [[nodiscard]] bool took_over() const noexcept { return took_over_; }

    /// Draws the picture of the wait again, on a window taken over with one.
    void redraw_wait();

    /// Tells whether open has a live window.
    [[nodiscard]] bool is_open() const noexcept { return window_ != nullptr; }

    /// The SDL window; null when not open.
    [[nodiscard]] SDL_Window* window() const noexcept { return window_; }

    /// The renderer: the host's, or the one open made; null when not open.
    [[nodiscard]] SDL_Renderer* renderer() const noexcept;

    /// The host passed to open; null when open made the renderer itself.
    [[nodiscard]] RendererHost* host() const noexcept { return host_; }

    /// Waits for one SDL event. A negative timeout is SDL_WaitEvent, zero is
    /// SDL_PollEvent, a positive timeout is SDL_WaitEventTimeout for that many
    /// milliseconds. Fills `event` in the coordinates SDL gave it, and `input`
    /// from the same event: the chord through input_from_sdl, then text, the
    /// finger, the pad, from_touch_pointer and the wheel's turn. Both points
    /// stay unset. A window that is not open returns false and does not read
    /// SDL's queue.
    ///
    /// @param[out] event the raw event
    /// @param[out] input the translated event
    /// @param timeout_ms how long to wait
    /// @return true when an event arrived
    [[nodiscard]] bool poll(SDL_Event& event, InputEvent& input, int timeout_ms);

    /// Tells a game that starts where the pointer already is: a move to it is
    /// queued as the first the game reads, so its own pointer starts under the
    /// player's hand. Nothing is queued while the pointer is not over the
    /// window, or for a window that is not open.
    void tell_pointer() noexcept;

    /// Writes the window-pixel point, then converts `event` onto the frame
    /// and writes the frame point, cut to whole pixels. An event without a
    /// pointer converts and gets neither point.
    ///
    /// @param[in,out] input the event poll filled
    /// @param[in,out] event the raw event poll returned
    /// @return false when the window is not open or SDL refused to convert
    ///     the event; the frame point is then unset
    [[nodiscard]] bool place_points(InputEvent& input, SDL_Event& event);

    /// Sets the logical presentation for a frame of `width` by `height`.
    ///
    /// @param scaling the Menu scaling setting
    /// @param width the frame's width
    /// @param height the frame's height
    /// @return false when SDL refused
    [[nodiscard]] bool
    set_presented_frame(render_policy::MenuScaling scaling, int width, int height);

    /// Clears the window black, then draws `frame` into `destination` when
    /// `draw` is true.
    ///
    /// @param frame the presented picture
    /// @param scale_mode the filter for this draw
    /// @param destination where to draw, in window pixels; null uses the
    ///     logical presentation
    /// @param draw false clears only, as the accelerated path does before its
    ///     own draw
    void draw_presented_frame(
        TiledTexture& frame, SDL_ScaleMode scale_mode, const SDL_FRect* destination, bool draw
    );

    /// Reads the whole window as 32-bit words. The logical presentation is
    /// set aside for the read, and put back after it.
    ///
    /// Throws std::runtime_error when SDL refuses the read or the conversion.
    ///
    /// @return the surface; the caller destroys it
    [[nodiscard]] std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> read_back();

    /// Asks the renderer to wait for the display, or not.
    ///
    /// @param on true waits
    /// @return false when SDL refused
    bool set_vsync(bool on);

    /// Starts or stops typed text on this window.
    ///
    /// @param on true while a field takes text
    void text_input(bool on);

    /// Hands a render event to the host, when there is one.
    ///
    /// @param event any event
    /// @return what RendererHost::take_event returns; false with no host
    bool take_render(const SDL_Event& event);

    /// Opens the pad `id`, or returns the handle this window already holds
    /// for it.
    ///
    /// @param id the joystick id
    /// @return the pad, or null when SDL refused
    SDL_Gamepad* open_pad(SDL_JoystickID id);

    /// Closes the pad `id` when this window holds it.
    ///
    /// @param id the joystick id
    void close_pad(SDL_JoystickID id);

    /// Attaches the screen reader, or refreshes it when it is already on this
    /// window, unless attach was skipped.
    void ensure_reader();

    /// Detaches the screen reader when it is on this window.
    void detach_reader();

  private:

    SDL_Window* window_{};
    SDL_Renderer* owned_renderer_{};
    RendererHost* host_{};
    WaitingPicture waiting_{}; ///< the wait's picture, on a window taken over with one
    bool took_over_{};         ///< the part before this one left the window open
    std::map<SDL_JoystickID, std::unique_ptr<SDL_Gamepad, decltype(&SDL_CloseGamepad)>> pads_{};
};

/// The player's keyboard as SDL reads it now: what events carry, what each key
/// prints, and the symbol Shift produces. It is a US keyboard until a window's
/// video driver has read the system's own.
///
/// @return the map
[[nodiscard]] oa::ui::key_bindings::KeyboardMap keyboard_in_use();

/// The physical modifier bits an event's modifiers carry. Never `primary`.
///
/// @param mods the SDL modifier bits
/// @return the binding bits
[[nodiscard]] uint8_t physical_modifiers(SDL_Keymod mods);

/// A key, button or wheel as the dispatcher reads it, or nothing for another
/// event. A key's modifiers come from the event. A mouse or a wheel has none
/// on the event, so the caller passes them already mapped (physical_modifiers).
/// The wheel is cut to whole notches.
///
/// @param event the SDL event
/// @param time_ms the time, from the same clock as the bindings' advance
/// @param pointer_modifiers the mapped bits for a mouse or a wheel
/// @return the input event
[[nodiscard]] std::optional<oa::ui::key_bindings::InputEvent>
input_from_sdl(const SDL_Event& event, uint64_t time_ms, uint8_t pointer_modifiers);

/// Turns one scripted device event into the same record poll fills.
///
/// @param event the scripted event
/// @return the translated event
[[nodiscard]] InputEvent input_from_script(const oa::app::automation::InputEvent& event);

/// Reports whether the game's window is created hidden so the screen reader
/// can attach before it first shows: under `on`, or under `auto` while the
/// system says a screen reader is running.
///
/// @param mode the preference
/// @return true when the window is to be created hidden
[[nodiscard]] bool screen_reader_hides_window(oa::platform::screen_reader::Preference mode);

/// Window flags so the screen reader can attach before the window is shown.
///
/// On Windows, when `hide_until_attached` is set, the window is created
/// hidden. Other platforms return `flags`.
///
/// @param flags the flags the window would have been created with
/// @param hide_until_attached what screen_reader_hides_window says
/// @return the flags to create the window with
[[nodiscard]] SDL_WindowFlags
screen_reader_window_flags(SDL_WindowFlags flags, bool hide_until_attached);

/// Attaches the screen reader to a window created hidden for it and shows the
/// window straight away. A window that is not hidden is left as it is.
///
/// @param window the game's window
/// @param mode the preference
void attach_screen_reader_and_show(
    SDL_Window* window, oa::platform::screen_reader::Preference mode
);

/// Gives the window the game's icon. A failure to decode is reported on
/// stderr; a video driver that has no window icons refuses it silently.
///
/// @param window the game's window
void set_window_icon(SDL_Window* window);

} // namespace oa::app
