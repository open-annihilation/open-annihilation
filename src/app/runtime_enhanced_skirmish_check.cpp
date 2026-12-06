// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-enhanced-skirmish: the skirmish setup's Enhanced Mode switch, at
// 640x480, 1280x720 and 2560x1440. The label "Enhanced Mode" stands over the
// switch, right of SKIRMISH SETUP, above every gadget of the setup; the
// switch is as large as the rules column's buttons, its edges Commander's,
// and neither it, its focus marker nor its label meets a gadget or another
// part of the layer. Fresh preferences start it Off, its lamp red; a press
// turns Settings › Engine Limits › Enhanced Mode On, its lamp green, and
// saves it, and Settings opened from the main menu shows On; Off chosen
// there shows on the switch. Tab reaches it from Previous Menu and leaves it
// for Commander, Shift+Tab goes back, Up from Commander reaches it, Return
// and Space turn it, the pad's A turns it, and a finger turns it. Resting
// the pointer on it shows its card. A skirmish started with it On records
// Enhanced Mode's highest revision, with its features, and one started
// with it Off records 3.1c's rules. With --enhanced-mode or
// --no-enhanced-mode the switch shows the run's choice, grayed, a press and
// Return change nothing and show the card with Settings' lock words, the
// description says them, the preferences file keeps no choice, and a
// skirmish plays the run's choice. Each state's frame is written as
// enhanced-skirmish-<state>-<w>x<h>.png.

#include "brain_seats_room.hpp"
#include "engine_settings_state.hpp"
#include "oa_layer.hpp"
#include "oa_layer_check.hpp"
#include "pad_state.hpp"
#include "touch_state.hpp"

#include "oa/app/enhanced_mode.hpp"
#include "oa/app/runtime.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/png.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/gui_input/tab_order.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/pad_controls.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace kit = oa::ui::kit;
namespace dialogs = oa::ui::frontend_dialogs;
namespace layout = oa::ui::display_layout;
namespace first_run = oa::ui::first_run;
namespace gui = oa::ui::gui_layout;
namespace mode = oa::data::enhanced_mode;
namespace settings = oa::ui::engine_settings;
namespace pad = oa::ui::pad_controls;

/// One window the check opens the setup in.
struct CheckWindow {
    int32_t width{};  ///< the window's width, in pixels
    int32_t height{}; ///< its height
    bool picture{};   ///< its frames are written as pictures
};

/// The windows, in the order the check opens them.
constexpr CheckWindow kWindows[] = {{640, 480, true}, {1280, 720, true}, {2560, 1440, false}};

/// The switch's automation name, as the endpoint lists it.
constexpr std::string_view kSwitch = "oa.enhanced-mode";

/// The switch's screen on the layer.
constexpr std::string_view kScreen = "enhanced-skirmish";

/// The frame pixels the switch's focus marker takes round it.
constexpr int32_t kMarker = room_focus_margin;

/// The modifier the settings' shortcut takes on this platform.
#ifdef SDL_PLATFORM_MACOS
constexpr SDL_Keymod kShortcutModifier = SDL_KMOD_GUI;
#else
constexpr SDL_Keymod kShortcutModifier = SDL_KMOD_CTRL;
#endif

/// Stops the check.
///
/// @param ok the step held
/// @param what what failed
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("enhanced skirmish check: " + std::string(what));
}

/// Writes a frame as a PNG file in the working folder.
///
/// @param file the file
/// @param frame the frame
void write_png(const fs::path& file, const renderer::Surface& frame) {
    std::vector<uint8_t> bytes;
    const oa::formats::png::Header header{
        frame.width, frame.height, 8, oa::formats::png::ColorType::rgb, {}
    };
    require(
        oa::formats::png::write(oa::formats::png::Image{header, {}, frame.rgb}, &bytes),
        "could not encode " + oa::platform::path_to_utf8(file)
    );
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    require(static_cast<bool>(out), "could not write " + oa::platform::path_to_utf8(file));
}

/// Tells whether two window rectangles share more than a pixel.
///
/// @param first a rectangle
/// @param second another
/// @return true when they overlap
bool overlaps(const kit::Rect& first, const kit::Rect& second) noexcept {
    const int32_t near_edge = std::max(first.x, second.x);
    const int32_t far_edge = std::min(first.x + first.width, second.x + second.width);
    const int32_t top = std::max(first.y, second.y);
    const int32_t bottom = std::min(first.y + first.height, second.y + second.height);
    return far_edge - near_edge > 1 && bottom - top > 1;
}

/// Tells whether a window rectangle lies inside another, allowing one pixel.
///
/// @param inner the rectangle
/// @param outer the room
/// @return true when it does
bool inside_window(const kit::Rect& inner, const kit::Rect& outer) noexcept {
    return inner.x >= outer.x - 1 && inner.y >= outer.y - 1 &&
           inner.x + inner.width <= outer.x + outer.width + 1 &&
           inner.y + inner.height <= outer.y + outer.height + 1;
}

kit::Rect window_rect(const AutomationControl& control) noexcept {
    return {control.window_x, control.window_y, control.window_width, control.window_height};
}

/// The distance between two edges.
///
/// @param one one edge
/// @param other the other
/// @return how far apart they are
int32_t apart(int32_t one, int32_t other) noexcept {
    return one > other ? one - other : other - one;
}

/// The switch's text for automation, in the language shown.
///
/// @param on Settings' choice is On
/// @return "Enhanced Mode · Revision N" for the highest revision N, or
///     "Enhanced Mode · off"
std::string switch_text(bool on) {
    if (!on)
        return std::string(oa::data::languages::interface_text("Enhanced Mode · off"));
    std::string text(oa::data::languages::interface_text("Enhanced Mode · Revision {n}"));
    if (const std::size_t at = text.find("{n}"); at != std::string::npos)
        text.replace(at, 3, std::to_string(mode::highest_revision));
    return text;
}

} // namespace

void Runtime::check_enhanced_skirmish() {
    require(sdl_.window != nullptr && sdl_.renderer != nullptr, "needs the SDL presenter");
    require(
        options_.user_folder && !options_.user_folder->empty() && !user_folder_.empty(),
        "the run has no folder of the player's own (--user-folder)"
    );
    require(static_cast<bool>(options_.preferences_file), "needs --preferences-file");
    preference_values_[std::string(first_run::preference_key)] =
        std::string(first_run::preference_done);
    preferences_dirty_ = true;
    save_preferences();
    touch_state().hud.pad.badges = false;
    // --enhanced-mode or --no-enhanced-mode decides the run's choice and
    // locks the switch.
    const std::optional<bool> flagged = options_.enhanced_mode;
    const std::string mode_key(settings::key::enhanced_mode);
    const mode::Choice highest_choice{
        mode::highest_revision, mode::revision_features(mode::highest_revision)
    };

    bool running = true;
    const auto frames = [&](int32_t count) {
        for (int32_t frame = 0; frame < count; ++frame) {
            run_frame(running);
            require(running, "a frame ended the run");
        }
    };
    const auto controls_of = [this] {
        std::vector<AutomationControl> controls;
        oa_layer().automation_controls(controls);
        return controls;
    };
    const auto named = [&](std::string_view name) -> std::optional<AutomationControl> {
        for (const AutomationControl& control : controls_of())
            if (control.name == name && control.visible && control.window_width > 0 &&
                control.window_height > 0)
                return control;
        return std::nullopt;
    };
    const auto require_named = [&](std::string_view name, std::string_view why) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), why);
        return *control;
    };
    const auto pointer_at = [&](layout::Point pixel, SDL_EventType type, uint8_t button) {
        SDL_Event event = window_pointer_event(sdl_.window, sdl_.renderer, type, pixel, button);
        dispatch_event(event, running);
        require(running, "a pointer event ended the run");
    };
    const auto click_named = [&](std::string_view name) {
        const AutomationControl control = require_named(name, std::string(name) + " is not shown");
        const layout::Point pixel{
            control.window_x + control.window_width / 2,
            control.window_y + control.window_height / 2
        };
        pointer_at(pixel, SDL_EVENT_MOUSE_MOTION, 0);
        pointer_at(pixel, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
        pointer_at(pixel, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
        frames(2);
    };
    // The pointer leaves the switch, so its card does not open over the
    // pictures by resting there.
    const auto move_away = [&] {
        pointer_at(layout::Point{2, 2}, SDL_EVENT_MOUSE_MOTION, 0);
        frames(1);
    };
    const auto press_key = [&](SDL_Keycode key, SDL_Scancode scancode, SDL_Keymod held) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = key;
        event.key.scancode = scancode;
        event.key.mod = held;
        event.key.down = true;
        dispatch_event(event, running);
        require(running, "a key ended the run");
        frames(2);
    };
    const auto card_lines = [&] {
        std::vector<std::string> lines;
        for (const AutomationControl& control : controls_of())
            if (control.name.starts_with("oa.battleroom.tip.line.") && control.visible)
                lines.push_back(control.text);
        return lines;
    };
    const auto card_says = [&](std::string_view words) {
        const std::vector<std::string> lines = card_lines();
        return std::find(lines.begin(), lines.end(), std::string(words)) != lines.end();
    };
    const auto close_covering = [&] {
        dialogs::reset_dialogs();
        if (LayerScreen* notice = oa_layer().find(NoticeScreen::screen_name))
            oa_layer().close(notice);
        if (LayerScreen* question = oa_layer().find(QuestionScreen::screen_name))
            oa_layer().close(question);
        if (LayerScreen* welcome = oa_layer().find("first-run"))
            oa_layer().close(welcome);
        frames(1);
    };
    const auto gadget_index = [this](std::string_view name) {
        const auto& gadgets = resources_.layout.gadgets;
        for (std::size_t index = 1; index < gadgets.size(); ++index)
            if (tdf_names_equal(gadgets[index].common.name, name))
                return static_cast<int32_t>(index);
        return int32_t{-1};
    };
    const auto focused_name = [this] {
        const int32_t focus = frontend_focus();
        if (focus < 0 || static_cast<std::size_t>(focus) >= resources_.layout.gadgets.size())
            return std::string();
        return resources_.layout.gadgets[static_cast<std::size_t>(focus)].common.name;
    };
    const auto switch_focused = [&] {
        LayerScreen* screen = oa_layer().find(kScreen);
        return screen != nullptr && screen->interaction().focused != kit::no_control &&
               frontend_focus() < 0;
    };
    // What the preferences file on disk holds for Enhanced Mode.
    const auto filed = [&]() -> std::optional<std::string> {
        const auto values = oa::platform::preferences::load(preference_path_);
        const auto found = values.find(mode_key);
        if (found == values.end())
            return std::nullopt;
        return found->second;
    };
    const auto open_skirmish = [&] {
        if (screen_ != Screen::main_menu)
            load(Screen::main_menu);
        frames(2);
        close_covering();
        exercise_click(menu::resource_name(menu::Button::single_player));
        frames(1);
        exercise_click(entry::resource_name(entry::Button::skirmish));
        frames(2);
        close_covering();
        require(screen_ == Screen::skirmish, "SKIRMISH did not open");
        for (int32_t frame = 0; frame < 30 && !named(kSwitch); ++frame)
            frames(1);
        require(named(kSwitch).has_value(), "SKIRMISH shows no Enhanced Mode switch");
        move_away();
    };
    // The switch as it shows: its words, whether it is checked and enabled,
    // and Settings' choice behind it.
    const auto require_switch = [&](bool on, bool enabled, std::string_view where) {
        const std::string place(where);
        const AutomationControl control =
            require_named(kSwitch, std::string(kSwitch) + " is not shown" + place);
        require(
            control.text == switch_text(on),
            "the switch reads " + control.text + ", not " + switch_text(on) + place
        );
        require(control.checked == on, "the switch's checked state is wrong" + place);
        require(control.enabled == enabled, "the switch's enabled state is wrong" + place);
        require(
            control.label == oa::data::languages::interface_text("Enhanced Mode"),
            "the switch is not named Enhanced Mode for the screen reader" + place
        );
        require(
            engine_settings().enhanced_mode == on, "Settings' choice is not the switch's" + place
        );
        require(
            enhanced_mode_choice(*this) == (on ? highest_choice : mode::Choice{}),
            "the next game does not play the switch's choice" + place
        );
    };
    const auto capture = [&](const std::string& picture, bool keep) {
        oa_layer().read_whole_window(true);
        renderer::Surface presented;
        capture_frame_ = &presented;
        render();
        capture_frame_ = nullptr;
        oa_layer().read_whole_window(false);
        if (keep) {
            write_png(fs::path(picture), presented);
            std::cout << "enhanced skirmish check: wrote " << picture << std::endl;
        }
        return presented;
    };
    const auto set_window = [&](const CheckWindow& window) {
        const std::string size = std::to_string(window.width) + 'x' + std::to_string(window.height);
        require(
            SDL_SetWindowSize(sdl_.window, window.width, window.height) &&
                SDL_SyncWindow(sdl_.window),
            "the window did not take " + size
        );
        apply_output_mode();
        frames(2);
        require(screen_ == Screen::skirmish, "the setup left on the " + size + " window");
        return size;
    };

    // Places the switch on one window and checks it against the setup: the
    // label over the switch, right of SKIRMISH SETUP and above every gadget;
    // the switch as large as Commander's, its edges Commander's; neither it,
    // its focus marker nor its label meeting a gadget or another part of the
    // layer. Writes the state's picture and reads its lamp back.
    const auto check_window = [&](const CheckWindow& window,
                                  std::string_view state,
                                  std::optional<renderer::RoomLamp> lamp) {
        const std::string size = set_window(window);
        const std::string on = " on the " + size + " window";
        const AutomationControl button = require_named(kSwitch, "the switch is not shown" + on);
        const AutomationControl label =
            require_named("oa.enhanced-mode.label", "the switch's label is not shown" + on);
        require(
            label.text == oa::data::languages::interface_text("Enhanced Mode"),
            "the label reads " + label.text + on
        );
        const LayerView placed = oa_layer().view();
        const int32_t percent = std::max(placed.scale_percent, int32_t{100});
        const auto origin = panel_origin();
        const auto to_window = [&](int32_t x, int32_t y, int32_t width, int32_t height) {
            return kit::to_canvas(frame_to_points(placed, {x, y, width, height}), percent);
        };
        const int32_t slack = percent / 50 + 1;
        const kit::Rect button_window = window_rect(button);
        const kit::Rect label_window = window_rect(label);
        const kit::Rect picture{
            placed.picture.x, placed.picture.y, placed.picture.width, placed.picture.height
        };
        // The focus marker's place round the switch, in the window.
        const int32_t marker = to_window(0, 0, kMarker, kMarker).width;
        const kit::Rect marked{
            button_window.x - marker,
            button_window.y - marker,
            button_window.width + 2 * marker,
            button_window.height + 2 * marker
        };
        const int32_t commander = gadget_index("CommanderDeath");
        require(commander > 0, "SKIRMISH has no CommanderDeath" + on);
        const gui::CommonFields& column =
            resources_.layout.gadgets[static_cast<std::size_t>(commander)].common;
        const kit::Rect column_window = to_window(
            static_cast<int32_t>(origin.x) + column.x,
            static_cast<int32_t>(origin.y) + column.y,
            static_cast<int32_t>(column.width),
            static_cast<int32_t>(column.height)
        );
        require(
            apart(button_window.x, column_window.x) <= slack &&
                apart(
                    button_window.x + button_window.width, column_window.x + column_window.width
                ) <= slack,
            "the switch's edges are not Commander's (" + std::to_string(button_window.x) + " to " +
                std::to_string(button_window.x + button_window.width) + ", not " +
                std::to_string(column_window.x) + " to " +
                std::to_string(column_window.x + column_window.width) + ")" + on
        );
        require(
            apart(button_window.height, column_window.height) <= slack,
            "the switch is not as large as Commander's" + on
        );
        require(
            label_window.y + label_window.height <= button_window.y + slack &&
                apart(label_window.x, button_window.x) <= slack,
            "the label is not over the switch" + on
        );
        require(
            inside_window(marked, picture) && inside_window(label_window, picture),
            "the switch leaves the setup's picture" + on
        );
        const auto& gadgets = resources_.layout.gadgets;
        int32_t highest = picture.y + picture.height;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const gui::CommonFields& common = gadgets[index].common;
            if (common.width <= 0 || common.height <= 0)
                continue;
            const kit::Rect gadget_window = to_window(
                static_cast<int32_t>(origin.x) + common.x,
                static_cast<int32_t>(origin.y) + common.y,
                static_cast<int32_t>(common.width),
                static_cast<int32_t>(common.height)
            );
            highest = std::min(highest, gadget_window.y);
            require(
                !overlaps(marked, gadget_window) && !overlaps(label_window, gadget_window),
                "the switch meets " + common.name + on
            );
        }
        // Right of SKIRMISH SETUP, in the title's strip: above every gadget.
        require(
            marked.y + marked.height <= highest + slack,
            "the switch does not stand above the setup's gadgets" + on
        );
        // Every other part of the layer: Mutators, a computer seat's brain.
        for (const AutomationControl& other : controls_of()) {
            if (other.dialog == "oa." + std::string(kScreen) || !other.visible ||
                other.window_width <= 0 || other.window_height <= 0)
                continue;
            require(
                !overlaps(marked, window_rect(other)) &&
                    !overlaps(label_window, window_rect(other)),
                "the switch meets " + other.name + on
            );
        }
        const renderer::Surface presented = capture(
            "enhanced-skirmish-" + std::string(state) + "-" + size + ".png", window.picture
        );
        require(
            presented.width == static_cast<uint32_t>(window.width) &&
                presented.height == static_cast<uint32_t>(window.height),
            "the frame is not the window's size" + on
        );
        if (lamp) {
            const renderer::RoomLamp seen =
                mutators_lamp_seen(*this, oa_layer().view(), button_window, false, presented);
            require(
                seen == *lamp,
                "the lamp reads " + std::to_string(static_cast<int32_t>(seen)) + ", not " +
                    std::to_string(static_cast<int32_t>(*lamp)) + on
            );
        }
        std::cout << "enhanced skirmish check: " << size << " " << state << ": " << button.text
                  << ", right of SKIRMISH SETUP over Commander's column, meeting no gadget"
                  << std::endl;
    };
    const auto check_windows = [&](std::string_view state, std::optional<renderer::RoomLamp> lamp) {
        for (const CheckWindow& window : kWindows)
            check_window(window, state, lamp);
        set_window(kWindows[0]);
    };
    // Starts a skirmish from the setup and reads the rules the match records.
    const auto start_and_read = [&](bool on, std::string_view where) {
        const std::string place(where);
        exercise_click(skirmish::resource_name(skirmish::Button::start));
        require(screen_ == Screen::match && match_ != nullptr, "START did not start" + place);
        const auto& recorded = match_->rules().setup.enhanced_mode;
        if (on) {
            require(recorded.enabled, "the match records Enhanced Mode off" + place);
            require(
                recorded.revision == static_cast<int32_t>(mode::highest_revision),
                "the match records Revision " + std::to_string(recorded.revision) + place
            );
            require(
                match_->enhanced_features() == highest_choice.features,
                "the match plays features that are not the highest revision's" + place
            );
        } else {
            require(!recorded.enabled, "the match records Enhanced Mode on" + place);
            require(
                match_->enhanced_features() == mode::FeatureSet{},
                "the match plays Enhanced Mode features" + place
            );
        }
        require(
            enhanced_mode_choice(*this) == (on ? highest_choice : mode::Choice{}),
            "the match plays another choice" + place
        );
        std::cout << "enhanced skirmish check: a skirmish started " << (on ? "On" : "Off")
                  << " records "
                  << (on ? "Revision " + std::to_string(mode::highest_revision) : "3.1c's rules")
                  << place << std::endl;
        leave_match();
        load(Screen::main_menu);
        frames(2);
    };

    if (flagged) {
        // The run's choice, locked as Settings locks it.
        const bool run = *flagged;
        const std::string lock_words(
            oa::data::languages::interface_text(settings::lock_words(settings::Lock::command_line))
        );
        require(
            engine_settings_locks().enhanced_mode == settings::Lock::command_line,
            "Settings does not lock Enhanced Mode for the command line"
        );
        open_skirmish();
        require_switch(run, false, " under the flag");
        const AutomationControl locked = require_named(kSwitch, "the locked switch is not shown");
        require(locked.description == lock_words, "the locked switch does not say why");
        check_windows("locked", std::nullopt);
        // A press and Return change nothing; each shows the card with the lock.
        click_named(kSwitch);
        require_switch(run, false, " after a press on the locked switch");
        require(card_says(lock_words), "the locked switch's card does not say why");
        capture("enhanced-skirmish-locked-card-640x480.png", true);
        move_away();
        const int32_t previous = gadget_index("PrevMenu");
        require(previous > 0, "SKIRMISH has no PrevMenu");
        set_frontend_focus(previous);
        frames(1);
        press_key(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_NONE);
        require(switch_focused(), "Tab from Previous Menu did not reach the locked switch");
        press_key(SDLK_RETURN, SDL_SCANCODE_RETURN, SDL_KMOD_NONE);
        require_switch(run, false, " after Return on the locked switch");
        require(screen_ == Screen::skirmish, "Return on the locked switch left the setup");
        require(card_says(lock_words), "Return on the locked switch did not show its card");
        require(!choose_enhanced_mode(!run), "the locked choice changed");
        require(!filed().has_value(), "the run's choice was written to the preferences file");
        std::cout << "enhanced skirmish check: the flag locks the switch on the run's choice, "
                  << (run ? "Revision " + std::to_string(mode::highest_revision) : "Off")
                  << ", saying \"" << lock_words << "\"" << std::endl;
        move_away();
        start_and_read(run, " under the flag");
        std::cout << "enhanced skirmish check: passed" << std::endl;
        return;
    }

    // Fresh preferences: Off, its lamp red.
    open_skirmish();
    require_switch(false, true, " as the setup opens");
    require(!filed().has_value(), "a fresh preferences file holds a choice");
    check_windows("off", renderer::RoomLamp::red);

    // A press turns Settings' choice On and saves it.
    click_named(kSwitch);
    move_away();
    require_switch(true, true, " after a press");
    require(filed() == std::optional<std::string>("1"), "the press did not save On");
    check_windows("on", renderer::RoomLamp::green);
    std::cout << "enhanced skirmish check: a press turns Settings' choice On and saves it"
              << std::endl;

    // Resting the pointer on it shows its card: the title, the revision and
    // what a press does.
    {
        const AutomationControl button = require_named(kSwitch, "the switch is not shown");
        pointer_at(
            {button.window_x + button.window_width / 2, button.window_y + button.window_height / 2},
            SDL_EVENT_MOUSE_MOTION,
            0
        );
        SDL_Delay(450);
        frames(4);
        require(
            card_says(std::string(oa::data::languages::interface_text("Click to change."))),
            "the card does not say what a press does"
        );
        capture("enhanced-skirmish-card-640x480.png", true);
        move_away();
        frames(2);
        require(card_lines().empty(), "the card stayed open");
        std::cout << "enhanced skirmish check: resting on it shows its card" << std::endl;
    }

    // Tab reaches it from Previous Menu and leaves it for Commander;
    // Shift+Tab goes back; Up from Commander reaches it; Return and Space turn it.
    {
        const std::vector<int32_t> order = oa::ui::gui_input::tab_order(resources_.layout.gadgets);
        const int32_t commander = gadget_index("CommanderDeath");
        const int32_t previous = gadget_index("PrevMenu");
        require(commander > 0 && previous > 0, "SKIRMISH has no CommanderDeath or PrevMenu");
        require(
            !order.empty() && order.front() == commander && order.back() == previous,
            "SKIRMISH's order does not run from Commander to Previous Menu"
        );
        set_frontend_focus(previous);
        frames(1);
        press_key(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_NONE);
        require(switch_focused(), "Tab from Previous Menu did not reach the switch");
        press_key(SDLK_RETURN, SDL_SCANCODE_RETURN, SDL_KMOD_NONE);
        require(screen_ == Screen::skirmish, "Return on the switch left the setup");
        require_switch(false, true, " after Return");
        require(filed() == std::optional<std::string>("0"), "Return did not save Off");
        press_key(SDLK_SPACE, SDL_SCANCODE_SPACE, SDL_KMOD_NONE);
        require_switch(true, true, " after Space");
        require(filed() == std::optional<std::string>("1"), "Space did not save On");
        press_key(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_NONE);
        require(!switch_focused(), "Tab did not leave the switch");
        require(
            frontend_focus() == commander,
            "Tab from the switch reached " + focused_name() + ", not CommanderDeath"
        );
        press_key(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_SHIFT);
        require(switch_focused(), "Shift+Tab from Commander did not return to the switch");
        press_key(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_SHIFT);
        require(
            frontend_focus() == previous,
            "Shift+Tab from the switch reached " + focused_name() + ", not PrevMenu"
        );
        set_frontend_focus(commander);
        frames(1);
        press_key(SDLK_UP, SDL_SCANCODE_UP, SDL_KMOD_NONE);
        require(switch_focused(), "Up from Commander did not reach the switch");
        capture("enhanced-skirmish-focus-640x480.png", true);
        // The pad's A turns it, and its Down leaves it for Commander.
        require(oa_layer().take_pad_action(pad::Action::press), "the pad's A was not taken");
        frames(2);
        require_switch(false, true, " after the pad's A");
        require(oa_layer().take_pad_action(pad::Action::press), "the pad's A was not taken");
        frames(2);
        require_switch(true, true, " after the pad's A again");
        require(
            oa_layer().take_pad_action(pad::Action::focus_down), "the pad's Down was not taken"
        );
        frames(2);
        require(
            frontend_focus() == commander,
            "the pad's Down from the switch reached " + focused_name() + ", not CommanderDeath"
        );
        // The setup's focus goes back to no record, so the pictures show none.
        set_frontend_focus(-1);
        frames(1);
        std::cout << "enhanced skirmish check: Tab reaches it after Previous Menu and leaves it "
                     "for Commander; Up, Return, Space and the pad's A work it"
                  << std::endl;
    }

    // A finger turns it.
    {
        const bool unregistered = touch_state().dispatch.accept_unregistered_touch;
        touch_state().dispatch.accept_unregistered_touch = true;
        constexpr SDL_TouchID kFingerDevice = 0x7519;
        const AutomationControl button = require_named(kSwitch, "the switch is not shown");
        const layout::Point centre{
            button.window_x + button.window_width / 2, button.window_y + button.window_height / 2
        };
        for (const SDL_EventType type : {SDL_EVENT_FINGER_DOWN, SDL_EVENT_FINGER_UP}) {
            SDL_Event event =
                window_finger_event(sdl_.window, sdl_.renderer, type, centre, kFingerDevice, 1);
            dispatch_event(event, running);
            require(running, "a finger ended the run");
        }
        frames(2);
        touch_state().dispatch.accept_unregistered_touch = unregistered;
        require_switch(false, true, " after a finger");
        require(filed() == std::optional<std::string>("0"), "the finger did not save Off");
        click_named(kSwitch);
        move_away();
        require_switch(true, true, " turned On again");
        std::cout << "enhanced skirmish check: a finger turns it" << std::endl;
    }

    // Settings shows the switch's choice, and Settings' choice shows on the switch.
    {
        load(Screen::main_menu);
        frames(2);
        close_covering();
        PadAccess::send_key(*this, SDLK_COMMA, kShortcutModifier);
        frames(2);
        require(
            engine_settings_dialog() != nullptr && oa_layer().find("settings") != nullptr,
            "Settings did not open"
        );
        click_named("oa.settings.nav.engine-limits");
        require(
            engine_settings_dialog()->page == settings::Page::common_tweaks,
            "Engine Limits did not show"
        );
        require(engine_settings_dialog()->chosen.enhanced_mode, "Settings opens on Off");
        require(
            require_named("oa.settings.enhanced-mode.on", "Settings shows no Enhanced Mode")
                .checked,
            "Settings' Enhanced Mode does not show On"
        );
        click_named("oa.settings.enhanced-mode.off");
        click_named("oa.settings.ok");
        require(engine_settings_dialog() == nullptr, "OK did not close Settings");
        require(filed() == std::optional<std::string>("0"), "Settings did not save Off");
        open_skirmish();
        require_switch(false, true, " after Settings chose Off");
        std::cout << "enhanced skirmish check: Settings shows the switch's On, and its Off shows "
                     "on the switch"
                  << std::endl;
    }

    // A skirmish started with it On plays the highest revision; one started Off plays
    // 3.1c's rules.
    click_named(kSwitch);
    move_away();
    require_switch(true, true, " before the start");
    start_and_read(true, " with the switch On");
    open_skirmish();
    require_switch(true, true, " back on the setup");
    click_named(kSwitch);
    move_away();
    require_switch(false, true, " before the start Off");
    start_and_read(false, " with the switch Off");
    std::cout << "enhanced skirmish check: passed" << std::endl;
}

} // namespace oa::app
