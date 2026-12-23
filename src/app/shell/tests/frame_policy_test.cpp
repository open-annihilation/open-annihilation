// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The frame policy over two games' traits: one that draws a battle at any
// size, and one whose battle is at least 640x480, at most 2048 on a side and
// keeps a phone's size. The battle's frame for the sizes a window shows, for
// --resolution, for a phone and for a window the player resized; the two
// ranges --resolution is held to; and how the window opens from the stored
// size, the remembered place and --resolution, which stores nothing. The
// windows are of SDL's dummy video driver, whose display is 1024x768.
#include "oa/app/shell/frame_policy.hpp"

#include "window_fixtures.hpp"

#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <optional>

namespace {

namespace app = oa::app;
namespace settings = oa::ui::engine_settings;

using app::window_fixtures::Profile;
using app::window_fixtures::Window;
using Size = oa::platform::display_modes::Size;

/// A game that draws its battle at any size.
constexpr app::FramePolicy any_size{{.menu_canvas = {640, 480}}};

/// A game whose battle is 640x480 art placed in a larger frame, drawn into
/// one texture of at most 2048 a side, and played on phones.
constexpr app::FramePolicy held{{
    .menu_canvas = {640, 480},
    .min_frame = Size{640, 480},
    .longest_side = 2048,
    .phone_sizes_allowed = true,
}};

/// The place of an 800x600 window on the dummy driver's display.
constexpr const char* left_place = "window 800x600 at 40,30 on 0,0,1024,768";

/// Returns a display that offers four modes on a 1920x1080 desktop.
///
/// @return the report
oa::platform::display_modes::DisplayReport wide_display() {
    oa::platform::display_modes::DisplayReport report;
    for (const Size size : {Size{640, 480}, Size{800, 600}, Size{1024, 768}, Size{1920, 1080}})
        report.modes.push_back({size, 1.0F, 60.0F});
    report.desktop = {{1920, 1080}, 1.0F, 60.0F};
    return report;
}

/// Returns a start that remembers its place in a profile's file.
///
/// @param profile the preferences file
/// @return the inputs, with nothing stored
app::FrameStartInputs start_in(const Profile& profile) {
    app::FrameStartInputs inputs;
    inputs.preferences = profile.file;
    return inputs;
}

void test_battle_frame() {
    // The sizes a window shows are the battle's own.
    OA_CHECK((held.battle_frame({640, 480}, {}, {}) == Size{640, 480}));
    OA_CHECK((held.battle_frame({1024, 768}, {}, {}) == Size{1024, 768}));
    OA_CHECK((held.battle_frame({1920, 1080}, {}, {}) == Size{1920, 1080}));
    // Past the longest side the frame keeps its shape.
    OA_CHECK((held.battle_frame({2560, 1440}, {}, {}) == Size{2048, 1152}));
    OA_CHECK((held.battle_frame({3840, 2160}, {}, {}) == Size{2048, 1152}));
    OA_CHECK((held.battle_frame({1440, 2560}, {}, {}) == Size{1152, 2048}));
    // A smaller window still draws the smallest frame, a side at a time.
    OA_CHECK((held.battle_frame({500, 400}, {}, {}) == Size{640, 480}));
    OA_CHECK((held.battle_frame({800, 400}, {}, {}) == Size{800, 480}));
    // No window and nothing stored is the smallest frame.
    OA_CHECK((held.battle_frame({}, {}, {}) == Size{640, 480}));

    // A game without limits draws at the size it is given.
    OA_CHECK((any_size.battle_frame({2560, 1440}, {}, {}) == Size{2560, 1440}));
    OA_CHECK((any_size.battle_frame({500, 400}, {}, {}) == Size{500, 400}));
    OA_CHECK((any_size.battle_frame({}, {}, {}) == Size{}));
    OA_CHECK((any_size.battle_frame({852, 393}, Size{852, 393}, {}) == Size{852, 393}));

    // --resolution wins over the size shown, and is held as any other.
    OA_CHECK((held.battle_frame({1024, 768}, {}, Size{800, 600}) == Size{800, 600}));
    OA_CHECK((held.battle_frame({1024, 768}, {}, Size{3840, 2160}) == Size{2048, 1152}));
    OA_CHECK((any_size.battle_frame({1024, 768}, {}, Size{800, 600}) == Size{800, 600}));

    // A battle launched at a phone's size keeps it, whatever the window is.
    OA_CHECK((held.battle_frame({852, 393}, Size{852, 393}, {}) == Size{852, 393}));
    OA_CHECK((held.battle_frame({1024, 768}, Size{852, 393}, {}) == Size{852, 393}));
    OA_CHECK((held.battle_frame({640, 480}, Size{393, 852}, {}) == Size{393, 852}));
    // 800x479 is no phone's, and a launch that names no size is none.
    OA_CHECK((held.battle_frame({800, 479}, Size{800, 479}, {}) == Size{800, 480}));
    OA_CHECK((held.battle_frame({1024, 768}, Size{}, {}) == Size{1024, 768}));
    // Without the phone exception the smallest frame holds.
    app::FramePolicy tablet = held;
    tablet.traits.phone_sizes_allowed = false;
    OA_CHECK((tablet.battle_frame({852, 393}, Size{852, 393}, {}) == Size{852, 480}));
}

void test_phone_sizes() {
    OA_CHECK(app::phone_battle_size(852, 393));
    OA_CHECK(app::phone_battle_size(393, 852));
    OA_CHECK(app::phone_battle_size(786, 393));
    OA_CHECK(app::phone_battle_size(932, 430));
    // Under twice as long as it is short.
    OA_CHECK(!app::phone_battle_size(785, 393));
    // Too short, and a tablet's short side.
    OA_CHECK(!app::phone_battle_size(852, 392));
    OA_CHECK(!app::phone_battle_size(800, 479));
    OA_CHECK(!app::phone_battle_size(640, 480));
    OA_CHECK(!app::phone_battle_size(1024, 460));
}

void test_resolution_ranges() {
    // The window: held, never refused.
    OA_CHECK((app::window_resolution_limit({1024, 768}) == Size{1024, 768}));
    OA_CHECK((app::window_resolution_limit({320, 200}) == Size{640, 480}));
    OA_CHECK((app::window_resolution_limit({3840, 2160}) == Size{3840, 2160}));
    OA_CHECK((app::window_resolution_limit({10000, 300}) == Size{7680, 480}));
    OA_CHECK((app::window_resolution_limit({800, 5000}) == Size{800, 4320}));

    // A scripted battle: drawn at exactly the size, or refused.
    OA_CHECK(held.scripted_battle_allowed(640, 480));
    OA_CHECK(held.scripted_battle_allowed(1920, 1080));
    OA_CHECK(held.scripted_battle_allowed(2048, 2048));
    OA_CHECK(!held.scripted_battle_allowed(2049, 480));
    OA_CHECK(!held.scripted_battle_allowed(640, 2049));
    OA_CHECK(!held.scripted_battle_allowed(639, 480));
    OA_CHECK(!held.scripted_battle_allowed(640, 479));
    OA_CHECK(held.scripted_battle_allowed(852, 393));
    OA_CHECK(!held.scripted_battle_allowed(800, 479));
    OA_CHECK(!held.scripted_battle_allowed(700, 450));
    OA_CHECK(!held.scripted_battle_allowed(0, 480));
    OA_CHECK(any_size.scripted_battle_allowed(320, 200));
    OA_CHECK(any_size.scripted_battle_allowed(3840, 2160));
    OA_CHECK(!any_size.scripted_battle_allowed(0, 0));
}

void test_window_start() {
    const Profile profile;
    const auto display = wide_display();
    app::FrameStartInputs inputs = start_in(profile);
    app::WindowStartRequest request;

    // Nothing stored: the menu canvas, or the size the game names.
    const app::WindowStart canvas = held.window_start(inputs, display, request);
    OA_CHECK(canvas.width == 640 && canvas.height == 480);
    OA_CHECK(!canvas.full_screen && !canvas.x && !canvas.y && !canvas.keeps_window);
    OA_CHECK(request.screen == settings::desktop_screen_size);
    OA_CHECK((request.fallback == settings::ScreenSize{640, 480}));
    OA_CHECK(request.preferences == profile.file);
    inputs.fallback = {1024, 768};
    const app::WindowStart named = any_size.window_start(inputs, display, request);
    OA_CHECK(named.width == 1024 && named.height == 768);
    inputs.fallback = {};

    // The stored size, where the display shows it.
    inputs.stored = {800, 600};
    const app::WindowStart sized = held.window_start(inputs, display, request);
    OA_CHECK(sized.width == 800 && sized.height == 600 && !sized.keeps_window);
    OA_CHECK((request.screen == settings::ScreenSize{800, 600}));
    inputs.stored = {2560, 1440};
    const app::WindowStart unshown = held.window_start(inputs, display, request);
    OA_CHECK(unshown.width == 640 && unshown.height == 480);
    OA_CHECK(request.screen == settings::desktop_screen_size);

    // A set size opens as a window, which then takes full screen at it;
    // with none set the start's full screen opens so.
    inputs.stored = {800, 600};
    inputs.start_full_screen = true;
    OA_CHECK(!held.window_start(inputs, display, request).full_screen);
    OA_CHECK(request.start_full_screen);
    inputs.stored = {};
    OA_CHECK(held.window_start(inputs, display, request).full_screen);
    inputs.start_full_screen = false;

    // The window the player left wins over the stored size.
    profile.store(left_place);
    inputs.stored = {1024, 768};
    const app::WindowStart left = held.window_start(inputs, display, request);
    OA_CHECK(left.width == 800 && left.height == 600 && left.keeps_window);
    OA_CHECK(left.x == 40 && left.y == 30 && !left.full_screen);

    // Full screen named for the run wins over that window.
    inputs.command_line = app::PlaceOverride::full_screen;
    OA_CHECK(held.window_start(inputs, display, request).full_screen);
    OA_CHECK(request.command_line == app::PlaceOverride::full_screen);
    inputs.command_line = app::PlaceOverride::none;
}

void test_resolution_stores_nothing() {
    const Profile profile;
    const auto display = wide_display();
    app::FrameStartInputs inputs = start_in(profile);
    inputs.stored = {1024, 768};
    app::WindowStartRequest request;

    // The stored size opens the window and is what full screen shows.
    const app::WindowStart stored = held.window_start(inputs, display, request);
    OA_CHECK(stored.width == 1024 && stored.height == 768);
    {
        const Window window = app::window_fixtures::open_window(stored.width, stored.height);
        app::FullScreenSwitch full_screen;
        app::take_start_screen(window.get(), full_screen, request, stored);
        OA_CHECK(full_screen.screen_width == 1024 && full_screen.screen_height == 768);
    }

    // --resolution names the window's size for the run; the run takes no
    // stored size, the place is the window system's, and nothing is written.
    profile.store(left_place);
    inputs.resolution = Size{800, 500};
    const app::WindowStart run = held.window_start(inputs, display, request);
    OA_CHECK(run.width == 800 && run.height == 500 && !run.keeps_window);
    OA_CHECK(!run.x && !run.y && !run.full_screen);
    OA_CHECK(request.screen == settings::desktop_screen_size);
    OA_CHECK((request.resolution == Size{800, 500}));
    const Window window = app::window_fixtures::open_window(run.width, run.height);
    app::FullScreenSwitch full_screen;
    app::take_start_screen(window.get(), full_screen, request, run);
    OA_CHECK(full_screen.screen_width == 0 && full_screen.screen_height == 0);
    OA_CHECK(profile.stored() == left_place);
    OA_CHECK(inputs.stored == (settings::ScreenSize{1024, 768}));

    // The battle is drawn at that size, though the window is resized.
    const Size shown = app::shown_frame_size(window.get(), full_screen);
    OA_CHECK((shown == Size{800, 500}));
    OA_CHECK((held.battle_frame(shown, {}, inputs.resolution) == Size{800, 500}));
    OA_CHECK(SDL_SetWindowSize(window.get(), 900, 700));
    OA_CHECK(SDL_SyncWindow(window.get()));
    OA_CHECK(
        (held.battle_frame(
             app::shown_frame_size(window.get(), full_screen), {}, inputs.resolution
         ) == Size{800, 500})
    );
}

void test_resized_window() {
    const Profile profile;
    const auto display = wide_display();
    app::FrameStartInputs inputs = start_in(profile);
    inputs.stored = {800, 600};
    app::WindowStartRequest request;
    const app::WindowStart start = held.window_start(inputs, display, request);
    const Window window = app::window_fixtures::open_window(start.width, start.height);
    app::FullScreenSwitch full_screen;
    app::take_start_screen(window.get(), full_screen, request, start);
    OA_CHECK(
        (held.battle_frame(app::shown_frame_size(window.get(), full_screen), {}, {}) ==
         Size{800, 600})
    );

    // The size the window has now wins over the size stored.
    OA_CHECK(SDL_SetWindowSize(window.get(), 900, 700));
    OA_CHECK(SDL_SyncWindow(window.get()));
    const Size shown = app::shown_frame_size(window.get(), full_screen);
    OA_CHECK((held.battle_frame(shown, {}, {}) == Size{900, 700}));
    OA_CHECK((any_size.battle_frame(shown, {}, {}) == Size{900, 700}));
}

} // namespace

int main() {
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    test_battle_frame();
    test_phone_sizes();
    test_resolution_ranges();
    test_window_start();
    test_resolution_stores_nothing();
    test_resized_window();
    SDL_Quit();
    return oa::test::check_exit_status();
}
