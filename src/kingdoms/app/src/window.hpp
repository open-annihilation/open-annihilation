// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window: opened through the shell's renderer host, its frame
// uploaded into a texture of the host's format and drawn over the window as
// the other game's 640x480 screens are, Open Annihilation's screens over it
// in the window's own pixels, and its events taken until it is asked to
// close.
#pragma once

#include "oa/kingdoms/app/menu_input.hpp"

#include "input_events.hpp"
#include "match_card.hpp"

#include "oa/app/shell/frame_policy.hpp"
#include "oa/app/shell/battle_renderer.hpp"
#include "oa/app/shell/records_place.hpp"
#include "oa/app/shell/web_address_opener.hpp"

#include "oa/app/shell/frame_pacing.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/platform/display_modes.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/settings/settings.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace oa::ui::key_bindings {
struct KeyboardMap;
}

namespace oa::ui::kit {
struct DisplayList;
}

struct SDL_FRect;

namespace oa::ui::frontend_renderer {
struct Surface;
}

namespace oa::app {
class GameWindow;
struct FolderOpenerHooks;
struct HardwareCursorPicture;
struct InputEvent;
} // namespace oa::app

namespace oa::kingdoms::app {

/// The menu's event for a translated input, live or scripted. An input
/// without a frame point leaves the pointer where `made` had it, and the
/// keyboard focus stays as `made` had it; every other field is written.
///
/// @param input the translated event
/// @param[in,out] made the menu's event
/// @return false for an event the menu does not take
[[nodiscard]] bool menu_from_input(const oa::app::InputEvent& input, MenuEvent& made);

/// What draws over the frame in the window's own pixels: Open Annihilation's
/// screens (runtime_game_surface.hpp).
struct WindowLayer {
    void* context{}; ///< given to both functions
    /// Draws it, with the frame's presentation set aside. The rectangle is
    /// where the frame lies in the window.
    void (*present)(void* context, const SDL_FRect& frame){};
    /// Drops its textures, before the renderer they are on goes.
    void (*drop)(void* context) noexcept {};
};

/// Where the frame last presented lies in the window, in the window's pixels.
struct PresentedFrame {
    float x{};          ///< its left edge
    float y{};          ///< its top edge
    float width{};      ///< its width; 0 before the first frame
    float height{};     ///< its height; 0 before the first frame
    int frame_width{};  ///< the frame's own width
    int frame_height{}; ///< the frame's own height
};

/// The game's cursor over what the window's layer draws.
struct CursorOver {
    /// The cursor, its hotspot at the centre, drawn at the frame's scale;
    /// null when the system draws the pointer.
    const oa::kingdoms::present::surface::Frame* cursor{};
    /// The pointer in the frame, for a window that has had no pointer event.
    oa::ui::kit::Point pointer{};
};

/// What the system says of its pointer over the window.
struct SystemPointer {
    bool shown{};       ///< the system draws its pointer
    bool game_cursor{}; ///< its cursor is one made from a game cursor, not the system's own
};

/// What the window opens with, beside its title and the game's own size.
struct WindowSettings {
    /// The preferences file that remembers the window's place; empty
    /// remembers none.
    std::filesystem::path preferences{};
    /// The size --resolution names for this run; zero by zero for none.
    oa::platform::display_modes::Size resolution{};
    /// The stored Screen size; Desktop for none.
    oa::ui::engine_settings::ScreenSize stored{};
    /// This run keeps the window's place for the next start.
    bool remember{};
    /// The renderer the battle is drawn with, borrowed while the window is
    /// open. Null draws with the game's default.
    const oa::app::BattleRendererChoice* battle_renderer{};
    /// Where the renderer's failures are remembered.
    oa::app::RecordsPlace records{};
    /// What the command line asks of the window's pixel density.
    oa::ui::game_switch::WindowDensity density{};
    /// The Hardware acceleration setting.
    oa::ui::engine_settings::HardwareAcceleration acceleration{
        oa::ui::engine_settings::HardwareAcceleration::off
    };
    /// Whether a screen reader reads the window (the Screen reader setting).
    oa::platform::screen_reader::Preference reader{
        oa::platform::screen_reader::Preference::automatic
    };
    /// The game's frame policy, which plans how the window opens.
    oa::app::FramePolicy policy{};
    /// The MP4 a capture of the window makes (oa::app::VideoCapture); empty
    /// for none.
    std::filesystem::path capture{};
};

/// The adapter behind the window's renderer, for the performance statistics.
struct RenderAdapter {
    std::string driver{};                             ///< SDL's name for the render driver
    std::string adapter{};                            ///< its name; empty where none was read
    oa::app::frame_pacing::FrameStatsMemory memory{}; ///< its memory, where it was read
};

/// Returns what the player's keys print, with Shift and without: a US keyboard
/// in a build without the platform layer.
[[nodiscard]] oa::ui::key_bindings::KeyboardMap player_keyboard();

/// The game's window, its renderer and the texture its frame is drawn from.
class Window {
  public:

    /// The session soundtrack follows the keyboard focus when present.
    GameSound* sound{};

    /// Tells whether a key's press switches full screen, by the player's layout.
    /// Without it Alt+Enter does.
    std::function<bool(const oa::ui::key_bindings::InputEvent&)> switches_full_screen{};

    /// Makes a window that is not open yet (open).
    Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    /// Closes the window (close).
    ~Window();

    /// Starts SDL's video, opens the window as the shell's frame policy
    /// plans it (oa::app::FramePolicy::window_start), at the display's own
    /// pixel density only where the shell's rule allows it
    /// (oa::app::decide_window_density), and makes its renderer
    /// through the shell's renderer host (oa::app::RendererHost::create),
    /// walking SDL's render drivers as the other game does, or taking
    /// SDL_RENDER_DRIVER's. The system's pointer is hidden over the window: the game draws its own.
    /// A window with a remembered place opens there, else at --resolution's
    /// size, the stored size or the size given. Its place is remembered
    /// for either game once the player has changed it
    /// (oa::app::FirstPlace::held).
    ///
    /// Throws std::runtime_error when SDL's video, the window or the
    /// renderer cannot be made, and in a build without the platform layer,
    /// which opens no window.
    ///
    /// @param title the window's title
    /// @param width the window's width when nothing is stored
    /// @param height the window's height when nothing is stored
    /// @param display window and presentation choices at startup
    /// @param settings the size and place asked for or remembered
    void open(
        const char* title,
        int32_t width,
        int32_t height,
        const oa::ui::settings::MenuDisplay& display = {},
        const WindowSettings& settings = {}
    );

    /// Has the menu's pointer start where the player's already is, when that
    /// is over the window (GameWindow::tell_pointer).
    void tell_pointer() noexcept;

    /// Applies the display choices that can change with the window open.
    void configure(const oa::ui::settings::MenuDisplay& display);

    /// Lists the sizes the display holding the window offers
    /// (oa::app::offered_screen_sizes).
    ///
    /// @return the sizes, narrower first
    [[nodiscard]] std::vector<oa::ui::engine_settings::ScreenSize> offered_sizes() const;
    /// The size the game shows at (oa::app::shown_frame_size): the window's,
    /// or in full screen the size drawn and scaled to it.
    ///
    /// @return the size, in display units
    [[nodiscard]] oa::platform::display_modes::Size size() const;
    /// Tells whether the window is in full screen.
    ///
    /// @return true in full screen
    [[nodiscard]] bool full_screen() const;
    /// Reports what the graphics card does for the renderer asked for, as
    /// the other game's settings do (oa::app::report_acceleration).
    ///
    /// @param asked the renderer the battle asks for
    /// @return the status Settings shows
    [[nodiscard]] oa::ui::engine_settings::AccelerationStatus
    acceleration(oa::ui::engine_settings::Renderer asked) const;
    /// Forgets which renderer drew the last battle frame, once another is chosen.
    void forget_drawn();
    /// Returns the largest texture edge the window's renderer makes, which
    /// holds the battle's frame.
    ///
    /// @return the edge in pixels; 0 for no limit
    [[nodiscard]] uint32_t texture_limit() const;
    /// Returns the card the battle is drawn on. Its `ready` asks the render
    /// tier and the renderer records, which hold a trial of the card's first
    /// use, and tests the card when it is new. A failure stops the card for
    /// the rest of the run, and is held against the driver when a call of
    /// its own failed; Software draws from the next frame on.
    ///
    /// @return the card, the window's own
    [[nodiscard]] CardPort card();
    /// The window's pixels, density and safe insets, which a dialog is laid out on.
    [[nodiscard]] oa::ui::kit::Viewport canvas() const;
    /// Applies a chosen Screen size at once and remembers it
    /// (oa::app::apply_window_screen_size). Desktop leaves the window at its
    /// own size.
    ///
    /// @param size the size
    void resize(oa::ui::engine_settings::ScreenSize size);
    /// Returns the shell's window, for what draws and types in it.
    ///
    /// @return the window; null in a build that opens none
    [[nodiscard]] oa::app::GameWindow* shell() const;
    /// Tells where the frame last presented lies in the window.
    ///
    /// @return the place; empty before the first frame
    [[nodiscard]] PresentedFrame presented() const;
    /// Sets what draws over the frame whenever present() is given a cursor
    /// to go over it. The one before drops its textures first.
    ///
    /// @param layer the layer; an empty one for none
    void draw_over(const WindowLayer& layer);
    /// Shows one cursor frame as the system pointer, or hides the pointer
    /// for software drawing (oa::app::set_hardware_cursor). The window keeps
    /// the system cursor it makes for an identity until it closes, so the
    /// same identity is the same system cursor again after a hide.
    ///
    /// @param identity the caller's name for the cursor frame
    /// @param picture the frame in 32-bit ARGB with its hot spot; its pixels
    ///     are not read when holds_cursor(identity) is true; null hides
    /// @return true when the system pointer shows the cursor
    bool show_cursor(uint64_t identity, const oa::app::HardwareCursorPicture* picture);
    /// Shows the system's own arrow over the window.
    ///
    /// @return true when the system shows it
    bool show_default_cursor();
    /// Tells whether the window already keeps a system cursor for an
    /// identity, so the caller need not draw that frame again.
    ///
    /// @param identity the caller's name for the cursor frame
    /// @return true when show_cursor() would reuse a kept cursor
    [[nodiscard]] bool holds_cursor(uint64_t identity) const;
    /// Asks the system whether it draws its pointer and with which cursor,
    /// for the run's cursor report.
    ///
    /// @return both answers; neither is true in a build that opens no window
    [[nodiscard]] SystemPointer system_pointer() const;

    /// Puts the system pointer on a point of the menu, and drops the mouse
    /// move that placement makes. A build with no window does nothing.
    ///
    /// @param x the column, in the menu's pixels
    /// @param y the row, in the menu's pixels
    void place_system_pointer(int32_t x, int32_t y);

    /// Takes typed text as text events while a field of the menu wants it, and stops after.
    /// @param on true while a field takes text
    void accept_text(bool on);

    /// Publishes the main menu buttons using the presented frame's coordinates.
    ///
    /// @param buttons the visible menu controls, empty while covered
    /// @param focus the focused button's index or -1 for none
    void read_menu(const oa::ui::kit::DisplayList& buttons, int focus);

    /// Takes the events that are waiting, waiting up to `wait_ms` for the
    /// first. Closing the window, or the system's request to quit, ends the
    /// run. Alt+Enter switches full screen, and a moved or resized window has
    /// its place kept (oa::app::take_full_screen_event). A lost graphics device makes the renderer and the texture again,
    /// and the next frame is uploaded whole.
    ///
    /// Throws std::runtime_error when the renderer cannot be made again.
    ///
    /// @param wait_ms the longest wait for the first event, in milliseconds
    /// @return false once the window was asked to close
    [[nodiscard]] bool pump(uint32_t wait_ms);

    /// Takes the events that are waiting as pump(uint32_t) does, and gives
    /// the pointer's moves, the left button's presses and releases, and the
    /// keys that have a character code (Enter, Escape, letters, digits) to
    /// `events`, the pointer placed in the frame's coordinates through the
    /// renderer's presentation (oa::app::convert_event_to_frame) and in the
    /// window's own pixels.
    ///
    /// @param wait_ms the longest wait for the first event, in milliseconds
    /// @param[out] events the menu's events, appended in order
    /// @param[out] close when supplied, a close or visible window's quit asks the battle
    /// @return false on termination or a request with no one to answer it
    [[nodiscard]] bool
    pump(uint32_t wait_ms, std::vector<MenuEvent>& events, bool* close = nullptr);

    /// Tells whether an event pump() took said that the system changed the
    /// keyboard's layout, so what the keys type is read again.
    ///
    /// @return true once for each change since the last call
    [[nodiscard]] bool take_keyboard_change();

    /// Tells whether an event pump() took said the window gained or lost the
    /// input focus.
    ///
    /// @param[out] focused true when the window gained the focus
    /// @return true once for each change since the last call
    [[nodiscard]] bool take_focus_change(bool& focused);

    /// Confines the pointer to the window, or lets it leave.
    ///
    /// A change of the window's state clears a grab, so the battle asks again
    /// every frame. Free, and anything that is not a windowed battlefield,
    /// lets the pointer leave.
    ///
    /// @param hold true to confine the pointer to the window
    void hold_pointer(bool hold);

    /// Where the pointer is in the window, and how far past the window the
    /// desktop pointer has gone.
    struct PointerPlace {
        bool valid{};
        float x{};
        float y{};
        float width{};
        float height{};
        /// Positive is past the right, negative past the left.
        float past_x{};
        /// Positive is past the bottom, negative past the top.
        float past_y{};
    };

    /// Reads the pointer in the window's own points.
    ///
    /// @return a place with valid false when the window has no size
    [[nodiscard]] PointerPlace pointer_place() const;

    /// @return true while the window has the input focus
    [[nodiscard]] bool input_focus() const;

    /// Pushes device events onto SDL's event queue as the window's own, as
    /// the automation endpoint pushes an input request's
    /// (oa/app/automation device_events.hpp): a point in the game's space is
    /// placed in the window through the renderer. The next pump takes them.
    ///
    /// @param events the events, in order
    /// @return empty when every event was pushed; otherwise why not
    [[nodiscard]] std::string push(const std::vector<oa::app::automation::InputEvent>& events);

    /// Presents a frame. The texture, in the format the host gives the
    /// opaque layers (32-bit, or 5-6-5 on a 16-bit window), is made at the
    /// frame's size when it does not match, and filled from the frame when
    /// it was made or `changed` says the frame changed. The renderer's
    /// logical presentation holds the frame as the Menu scaling setting
    /// asks (oa::app::set_frame_presentation). The bars beside it are black. The frame is
    /// drawn with the filter the render policy picks for a 640x480 screen
    /// in the standard tier (render_policy::frame_filter). The layer
    /// (draw_over) is drawn over it, then the window is shown.
    ///
    /// A capture takes the frame as the window shows it. Throws
    /// oa::app::PresentError when SDL refuses a step, oa::app::CaptureError
    /// when the capture cannot go on, and std::runtime_error when the snapshot
    /// cannot be read back or written.
    ///
    /// @param frame the frame
    /// @param changed true when the frame changed since the last present
    /// @param snapshot where the drawn window, read back from the renderer in
    ///     the window's own pixels before it is shown, is written as a binary
    ///     PPM; null for none
    /// @param over the cursor over the layer; null leaves the layer out
    /// @param battle how the battle in the frame was drawn; null for a frame
    ///     without one. The card's picture is drawn under the frame.
    void present(
        const oa::kingdoms::present::surface::Frame& frame,
        bool changed,
        const std::filesystem::path* snapshot,
        const CursorOver* over = nullptr,
        const BattleShown* battle = nullptr
    );

    /// Has present() copy each frame it shows into a surface, as the window
    /// shows it without the bars beside it: RGB, rows from the top, cursor
    /// and layer included.
    ///
    /// @param[out] into the surface, which lives until stop_copying
    /// @return false, and nothing changed, when frames are copied elsewhere
    bool start_copying(oa::ui::frontend_renderer::Surface* into);
    /// Stops the copying start_copying began into a surface.
    ///
    /// @param into the surface it was given
    void stop_copying(const oa::ui::frontend_renderer::Surface* into);

    /// @return whether the window has the keyboard; true without a window
    [[nodiscard]] bool has_keyboard() const noexcept;

    /// Returns how long the last present waited for the frame to be due.
    ///
    /// @return nanoseconds; 0 for a frame that was late
    [[nodiscard]] uint64_t present_wait_ns() const noexcept;
    /// Returns the most frames a second the window shows.
    ///
    /// @return the rate (MenuDisplay::frame_rate)
    [[nodiscard]] uint32_t frame_rate() const noexcept;
    /// Names the renderer's driver and adapter and reads the adapter's memory.
    /// A caller asks now and then, as once a second.
    ///
    /// @return the adapter; empty in a build that opens no window
    [[nodiscard]] RenderAdapter render_adapter() const;
    /// Fills how the window shows the screen and the display it is on
    /// (oa::app::read_window_display).
    ///
    /// @param[in,out] display the statistics' display row
    void read_display(oa::app::frame_pacing::FrameStatsDisplay& display) const;

    /// Ends the window's capture, if there is one, and makes its video.
    ///
    /// Throws oa::app::CaptureError when the video cannot be made.
    void finish_capture();

    /// Destroys the texture, the renderer and the window, and stops SDL's
    /// video. Finishes SDL once no other subsystem of this session remains
    /// initialised; a later call after SDL has finished does nothing.
    void close() noexcept;
    /// Shows the discovered game folder in the system file manager.
    void show_folder(const std::filesystem::path& folder, const oa::app::FolderOpenerHooks* opener);

    /// Installs how this run opens web addresses
    /// (oa::app::install_run_web_links): the player's browser, or a record
    /// of the requests when nobody watches the run. A build without the
    /// platform layer installs nothing.
    ///
    /// @param unwatched true when nobody watches the run
    /// @param[in,out] requests receives the recorded addresses; it must
    ///     outlive the installed opener
    /// @return the opener installed, for oa::app::uninstall_web_address_opener
    static oa::app::WebAddressOpener
    install_web_links(bool unwatched, std::vector<std::string>& requests);

    /// Releases mouse capture before leaving the front end.
    static void release_pointer();

  private:

    struct Parts;
    std::unique_ptr<Parts> parts_;
};

} // namespace oa::kingdoms::app
