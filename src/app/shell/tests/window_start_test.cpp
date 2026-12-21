// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the game's window opens: the game's own size with nothing stored, the
// stored Screen size, a remembered window's place, --resolution and full
// screen named for the run; a first start's place, saved at once or held
// until the player changes it, as the window settles, once it has and by a
// size chosen at once; and the size the game shows at. The windows are of
// SDL's dummy video driver, whose display is 1024x768.
#include "oa/app/shell/screen_size.hpp"

#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

namespace {

namespace app = oa::app;
namespace preferences = oa::platform::preferences;
namespace settings = oa::ui::engine_settings;

using Window = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;

/// The place of an 800x600 window on the dummy driver's display.
constexpr const char* left_place = "window 800x600 at 40,30 on 0,0,1024,768";

/// A preferences file in a scratch folder of its own, removed at the end.
struct Profile {
    std::filesystem::path folder{oa::test::make_scratch_directory("oa-window-start")};
    std::filesystem::path file{folder / "preferences.json"};

    ~Profile() {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    }

    /// Stores a window's place in the file.
    ///
    /// @param text the place's text
    void store(const char* text) const {
        preferences::save(file, {{std::string(app::window_place_key), text}});
    }

    /// Returns the place's text in the file.
    ///
    /// @return the text; nothing without the key
    std::optional<std::string> stored() const {
        const auto values = preferences::load(file);
        const auto found = values.find(std::string(app::window_place_key));
        if (found == values.end())
            return std::nullopt;
        return found->second;
    }
};

/// Returns a start with a 640x480 window of the game's own and nothing
/// stored.
///
/// @param profile the preferences file
/// @return the request
app::WindowStartRequest plain_start(const Profile& profile) {
    app::WindowStartRequest request;
    request.preferences = profile.file;
    request.fallback = {640, 480};
    return request;
}

/// Opens a window of a size on the dummy driver.
///
/// @param width the contents' width
/// @param height the contents' height
/// @return the window
Window open_window(int width, int height) {
    return {
        app::create_game_window("test", width, height, SDL_WINDOW_RESIZABLE, 40, 30),
        SDL_DestroyWindow
    };
}

/// Returns a window's place on the dummy driver's display.
///
/// @param x the contents' left
/// @param y the contents' top
/// @return the place of an 800x600 window there
app::SavedWindow place_at(int32_t x, int32_t y) {
    app::SavedWindow place;
    place.has_window = true;
    place.window = {x, y, 800, 600};
    place.display_width = 1024;
    place.display_height = 768;
    return place;
}

void test_window_opens() {
    const Profile profile;
    app::WindowStartRequest request = plain_start(profile);

    const app::WindowStart first = app::plan_window_start(request);
    OA_CHECK(first.width == 640 && first.height == 480);
    OA_CHECK(!first.full_screen && !first.x && !first.y && !first.keeps_window);

    request.screen = {1024, 768};
    const app::WindowStart sized = app::plan_window_start(request);
    OA_CHECK(sized.width == 1024 && sized.height == 768 && !sized.keeps_window);
    // A set size opens as a window, which then takes full screen at the size.
    request.start_full_screen = true;
    OA_CHECK(!app::plan_window_start(request).full_screen);
    request.screen = {};
    OA_CHECK(app::plan_window_start(request).full_screen);

    // The window the player left wins over the stored size and the platform's
    // full-screen first start.
    profile.store(left_place);
    request.screen = {1024, 768};
    const app::WindowStart left = app::plan_window_start(request);
    OA_CHECK(left.width == 800 && left.height == 600 && left.keeps_window);
    OA_CHECK(left.x == 40 && left.y == 30 && !left.full_screen);

    // Full screen named for the run wins over that window.
    request.command_line = app::PlaceOverride::full_screen;
    OA_CHECK(app::plan_window_start(request).full_screen);
    request.command_line = app::PlaceOverride::none;
    request.start_full_screen = false;

    // --resolution names the size and leaves the placing to the system.
    request.screen = {};
    request.resolution = {1280, 960};
    const app::WindowStart named = app::plan_window_start(request);
    OA_CHECK(named.width == 1280 && named.height == 960 && !named.keeps_window);
    OA_CHECK(!named.x && !named.y);

    // Without a preferences file nothing is remembered.
    request.resolution.reset();
    request.preferences.clear();
    OA_CHECK(app::plan_window_start(request).width == 640);
}

void test_start_screen() {
    const Profile profile;
    app::WindowStartRequest request = plain_start(profile);
    const Window window = open_window(800, 600);
    app::FullScreenSwitch full_screen;
    app::take_start_screen(window.get(), full_screen, request, app::plan_window_start(request));
    OA_CHECK(full_screen.screen_width == 0 && full_screen.screen_height == 0);
    request.screen = {1024, 768};
    app::take_start_screen(window.get(), full_screen, request, app::plan_window_start(request));
    OA_CHECK(full_screen.screen_width == 1024 && full_screen.screen_height == 768);
}

void test_place_held() {
    app::HeldPlace first;
    // A place that is not held is remembered.
    OA_CHECK(!app::holds_first_place(first, place_at(0, 0), 5000));

    // Before the window's events are read, however long the movies play, and
    // for two seconds after, the window system is still placing the window.
    first.held = true;
    OA_CHECK(app::holds_first_place(first, place_at(0, 0), 60000));
    OA_CHECK(first.place == place_at(0, 0));
    first.since_ms = 60000;
    OA_CHECK(app::holds_first_place(first, place_at(10, 40), 61000));
    OA_CHECK(first.place == place_at(10, 40));

    // After that the same place is still held, and the player's is saved.
    OA_CHECK(app::holds_first_place(first, place_at(10, 40), 63000));
    OA_CHECK(!app::holds_first_place(first, place_at(200, 40), 63000));
    OA_CHECK(!app::holds_first_place(first, place_at(10, 40), 63001));
}

void test_first_place_saved() {
    const Profile profile;
    const Window window = open_window(640, 480);
    app::bind_window_place(profile.file, true);
    app::remember_open_window(window.get());
    OA_CHECK(profile.stored() == "window 640x480 at 40,30 on 0,0,1024,768");
}

void test_first_place_held() {
    const Profile profile;
    const Window window = open_window(640, 480);
    app::FullScreenSwitch full_screen;
    app::bind_window_place(profile.file, true, app::FirstPlace::held);
    app::remember_open_window(window.get());
    app::start_first_place(window.get());
    app::remember_open_window(window.get());
    OA_CHECK(!profile.stored());

    // A size chosen in the first seconds is the player's own.
    app::apply_window_screen_size(window.get(), full_screen, {800, 600});
    OA_CHECK(profile.stored() == left_place);

    // A remembered place is never held.
    app::bind_window_place(profile.file, true, app::FirstPlace::held);
    OA_CHECK(SDL_SetWindowPosition(window.get(), 50, 60));
    OA_CHECK(SDL_SyncWindow(window.get()));
    app::remember_open_window(window.get());
    OA_CHECK(profile.stored() == "window 800x600 at 50,60 on 0,0,1024,768");

    // A run that remembers nothing holds nothing and writes nothing.
    const Profile other;
    app::bind_window_place(other.file, false, app::FirstPlace::held);
    app::start_first_place(window.get());
    app::release_first_place();
    app::remember_open_window(window.get());
    OA_CHECK(!other.stored());
}

void test_full_screen_keeps_first_window() {
    const Profile profile;
    const Window window = open_window(640, 480);
    app::bind_window_place(profile.file, true, app::FirstPlace::held);
    app::set_window_place_watcher(&app::remember_open_window);
    app::start_first_place(window.get());
    SDL_Event press{};
    press.type = SDL_EVENT_KEY_DOWN;
    press.key.scancode = SDL_SCANCODE_RETURN;
    press.key.key = SDLK_RETURN;
    press.key.mod = SDL_KMOD_LALT;
    app::FullScreenSwitch full_screen;
    OA_CHECK(app::take_full_screen_event(window.get(), full_screen, press));
    app::set_window_place_watcher(nullptr);
    OA_CHECK(profile.stored() == "full-screen on 0,0,1024,768 window 640x480 at 40,30");
}

void test_shown_size() {
    app::FullScreenSwitch full_screen;
    const Window window = open_window(800, 600);
    using Size = oa::platform::display_modes::Size;
    OA_CHECK(app::shown_frame_size(nullptr, full_screen) == Size{});
    OA_CHECK((app::shown_frame_size(window.get(), full_screen) == Size{800, 600}));

    // Full screen on the desktop's mode draws at the size applied.
    app::apply_window_screen_size(window.get(), full_screen, {640, 480});
    OA_CHECK((app::shown_frame_size(window.get(), full_screen) == Size{640, 480}));
    OA_CHECK(SDL_SetWindowFullscreen(window.get(), true));
    OA_CHECK(SDL_SyncWindow(window.get()));
    OA_CHECK((app::shown_frame_size(window.get(), full_screen) == Size{640, 480}));
    app::apply_window_screen_size(window.get(), full_screen, settings::desktop_screen_size);
    OA_CHECK((app::shown_frame_size(window.get(), full_screen) == Size{1024, 768}));
}

} // namespace

int main() {
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    test_window_opens();
    test_start_screen();
    test_place_held();
    test_first_place_saved();
    test_first_place_held();
    test_full_screen_keeps_first_window();
    test_shown_size();
    SDL_Quit();
    return oa::test::check_exit_status();
}
