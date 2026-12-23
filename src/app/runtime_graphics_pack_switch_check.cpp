// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One windowless match with the example graphics pack installed, drawn by
// Full 3D with its camera turned, or by Software. Settings is opened with its shortcut and
// worked with keys: the pack's row under Graphics packs turns the pack off
// and on, and the frame after OK draws the commander from the game's own
// model or from the pack's. A second start finds the pack still off.
#include "oa/app/runtime.hpp"

#include "match_models.hpp"
#include "oa/app/package_install/oagfx.hpp"
#include "oa/app/shell/live_picture_replacements.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/materials.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/kit/input.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace settings = oa::ui::engine_settings;

/// The example pack's id, name and version, as its manifest gives them.
constexpr std::string_view pack_id = "example-units";
constexpr std::string_view pack_name = "Example units";
constexpr std::string_view pack_version = "1.0";

/// The modifier of the shortcut that opens the settings.
#ifdef SDL_PLATFORM_MACOS
constexpr SDL_Keymod shortcut_modifier = SDL_KMOD_GUI;
#else
constexpr SDL_Keymod shortcut_modifier = SDL_KMOD_CTRL;
#endif

/// More presses of Tab than the dialog has controls.
constexpr int most_tab_presses = 400;

/// Fails the check with a message.
///
/// @param condition what must hold
/// @param message what failed
void require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error("pack switch: " + message);
}

} // namespace

int Runtime::check_graphics_pack_switch(
    const fs::path& example, bool kept, settings::Renderer renderer
) {
    const bool software = renderer == settings::Renderer::software;
    require(!user_folder().empty(), "the run has no player folder");
    require(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    const std::string key = std::string(settings::key::graphics_pack_prefix) + std::string(pack_id);
    // The switch as the start read it: On at a first start, and Off at the
    // start after the pack was left off.
    require(
        settings::graphics_pack_on(engine_settings(), pack_id) == !kept,
        kept ? "the pack left off is on after a restart" : "the pack does not start on"
    );
    require(
        preference_values_.contains(key) == kept,
        kept ? "the restart did not find the pack's key" : "a first start holds the pack's key"
    );
    {
        auto chosen = engine_settings();
        chosen.allow_full_3d = true;
        chosen.set_renderer(renderer);
        apply_engine_settings(chosen);
    }
    // Puts the example pack in the player's Graphics folder, as it is installed.
    const fs::path installed = user_folder() /
                               fs::path(std::string(package_install::oagfx::graphics_folder_name)) /
                               std::string(pack_id);
    const auto install = [&] {
        std::error_code failed;
        fs::create_directories(installed, failed);
        fs::copy(
            example,
            installed,
            fs::copy_options::recursive | fs::copy_options::overwrite_existing,
            failed
        );
        require(!failed, "the example pack was not copied");
        forget_live_picture_replacements();
    };
    if (kept)
        install();
    load(Screen::main_menu);
    start_benchmark_skirmish();
    require(match_ != nullptr, "the match did not start");
    select_local_commander();
    require(selected_match_unit_ != 0, "the match has no commander");
    match_layout_ = lay_out_match(640, 480);
    match_zoom_ = match_zoom_target_ = 1.0F;
    set_live_renderer_legacy(false);

    // Software's battlefield as it was first drawn without the pack's model,
    // and with it; no tick passes between the frames.
    std::array<std::vector<uint8_t>, 2> battlefields;
    // One frame of Full 3D's turned view, or of Software's. Software's shows
    // the same pixels each time the pack is off, those of the match before
    // the pack was installed, and others each time it is on.
    const auto next_frame = [&](bool on) {
        require(software || turn_live_camera(20.0F, -53.0F), "the camera did not turn");
        center_camera_on_unit(selected_match_unit_);
        render_match_surface();
        if (!software)
            return;
        require(active_renderer() == renderer, "the frame was not drawn by Software");
        const auto& drawn = match_world_cpu_.rgb;
        require(!drawn.empty(), "Software drew no battlefield");
        auto& same = battlefields[on ? 1 : 0];
        if (same.empty())
            same.assign(drawn.begin(), drawn.end());
        require(
            std::equal(same.begin(), same.end(), drawn.begin(), drawn.end()),
            on ? "Software's frame with the pack on again is another one"
               : "Software's frame with the pack off again is another one"
        );
        require(battlefields[0] != battlefields[1], "the pack changes nothing Software draws");
    };
    // Whether the frame drawn last drew the commander from the pack's model
    // and not from the match's own.
    const auto drawn_from_pack = [this] {
        const auto& world = match_->world().record;
        const oa::formats::objects3d::Model* shipped = nullptr;
        for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot)
            if (world.units[slot].id == selected_match_unit_) {
                const auto& unit = match_->runtime_state(static_cast<uint16_t>(slot));
                require(unit.instance != nullptr, "the commander has no model instance");
                shipped = &unit.instance->model().model();
            }
        require(shipped != nullptr, "the commander has no slot");
        if (const MatchModels* models = drawn_match_models())
            for (const ModelDraw& draw : models->draws.models)
                if (draw.stand_in < 0 && draw.model.unit != nullptr &&
                    draw.model.unit->id == selected_match_unit_ && draw.model.instance != nullptr)
                    return &draw.model.instance->model() != shipped;
        throw std::runtime_error("pack switch: the commander was not drawn");
    };
    // Whether the lookup the next frame draws from holds a model.
    const auto model_bound = [] {
        const auto* lookup = oa::present::gpu_world::bound_model_replacements();
        return lookup != nullptr && lookup->model_count() > 0;
    };

    // The input: a key's press and release, as the window sends them.
    const auto tap = [this](SDL_Keycode code, SDL_Keymod modifiers = SDL_KMOD_NONE) {
        bool running = true;
        for (const bool down : {true, false}) {
            SDL_Event event{};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.windowID = sdl_.window != nullptr ? SDL_GetWindowID(sdl_.window) : 0;
            event.key.key = code;
            event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
            event.key.mod = modifiers;
            event.key.down = down;
            dispatch_event(event, running);
        }
        require(running, "a key ended the run");
    };
    // Moves the keyboard focus onto a control with Tab. The section list is
    // one stop of that order: Home goes to its first entry and Down along
    // it, to the entry wanted.
    const auto focus = [&](int32_t control, std::string_view what) {
        const auto in_list = [](int32_t focused) {
            return focused >= settings::first_page_control && focused < settings::restore_control;
        };
        const auto shown = [&] {
            auto* dialog = engine_settings_dialog();
            require(dialog != nullptr, "the dialog closed before " + std::string(what));
            return dialog->focus_shown ? dialog->focused : settings::no_control;
        };
        for (int presses = 0; presses < most_tab_presses; ++presses) {
            const int32_t focused = shown();
            if (focused == control)
                return;
            if (in_list(control) && in_list(focused))
                break;
            tap(SDLK_TAB);
        }
        require(
            in_list(control) && in_list(shown()),
            "Tab never reached " + std::string(what) + ": the focus is on control " +
                std::to_string(engine_settings_dialog()->focused) +
                (engine_settings_dialog()->focus_shown ? ", shown" : ", not shown")
        );
        tap(SDLK_HOME);
        for (int32_t entries = 0; entries < settings::restore_control; ++entries) {
            const int32_t focused = shown();
            if (focused == control)
                return;
            tap(SDLK_DOWN);
            require(
                in_list(shown()) && shown() != focused,
                "Down does not move along the sections to " + std::string(what)
            );
        }
        require(false, "the sections do not list " + std::string(what));
    };
    // Opens Settings with its shortcut, shows Graphics and returns the
    // pack's row, which shows the pack's name and version and no other pack.
    const auto open_on_row = [&](bool on) {
        require(engine_settings_dialog() == nullptr, "Settings is already open");
        tap(SDLK_COMMA, shortcut_modifier);
        auto* dialog = engine_settings_dialog();
        require(dialog != nullptr, "the shortcut did not open Settings in the match");
        require(
            dialog->graphics_packs.size() == 1 && dialog->graphics_packs.front().id == pack_id &&
                dialog->graphics_packs.front().name == pack_name &&
                dialog->graphics_packs.front().version == pack_version,
            "Settings does not list the example pack alone, by its name and version"
        );
        focus(settings::page_control(settings::Page::graphics), "Graphics' entry");
        tap(SDLK_SPACE);
        require(dialog->page == settings::Page::graphics, "Space did not show Graphics");
        const oa::ui::kit::DisplayList list = settings::geometry::dialog_list(*dialog, nullptr);
        const int32_t row = oa::ui::kit::control_named(list, "settings.graphics-pack-1");
        require(row != oa::ui::kit::no_control, "Graphics has no row for the pack");
        require(
            oa::ui::kit::control_named(list, "settings.graphics-pack-2") == oa::ui::kit::no_control,
            "Graphics has a row for a second pack"
        );
        require(
            settings::graphics_pack_on(dialog->chosen, pack_id) == on,
            on ? "the row does not show the pack on" : "the row does not show the pack off"
        );
        focus(row, "the pack's row");
        return dialog;
    };
    // Turns the pack off or on with the row and presses OK.
    const auto choose = [&](bool on) {
        auto* dialog = open_on_row(!on);
        const auto before = preference_values_.find(key);
        const bool had = before != preference_values_.end();
        const std::string held = had ? before->second : std::string{};
        tap(on ? SDLK_RIGHT : SDLK_LEFT);
        require(
            settings::graphics_pack_on(dialog->chosen, pack_id) == on,
            "the key did not move the pack's switch"
        );
        // Nothing is stored before OK.
        const auto unsaved = preference_values_.find(key);
        require(
            had ? unsaved != preference_values_.end() && unsaved->second == held
                : unsaved == preference_values_.end(),
            "the switch was stored before OK"
        );
        // The key brought the row into view: it shows the pack's name, and
        // its version under it.
        bool named = false;
        bool versioned = false;
        for (const auto& part : settings::dialog_layout(*dialog)) {
            named = named || part.text == pack_name;
            versioned = versioned || part.text == "Version " + std::string(pack_version);
        }
        require(named && versioned, "the row does not show the pack's name and version");
        focus(settings::ok_control, "OK");
        tap(SDLK_SPACE);
        require(engine_settings_dialog() == nullptr, "OK did not close Settings");
        require(
            settings::graphics_pack_on(engine_settings(), pack_id) == on,
            "OK did not keep the pack's switch"
        );
        // Only the choice is stored: 0 for Off, and 1 for a pack turned on
        // again.
        const auto stored = preference_values_.find(key);
        require(
            stored != preference_values_.end() && stored->second == (on ? "1" : "0"),
            on ? "the pack turned on is not stored as 1" : "the pack turned off is not stored as 0"
        );
    };

    if (kept) {
        next_frame(false);
        // The pack is installed and was left off: the first frames draw the
        // game's own model.
        require(!drawn_from_pack(), "the pack left off draws its model after a restart");
        next_frame(false);
        require(!drawn_from_pack(), "the pack left off draws its model in a later frame");
        std::cout << "pack switch: after a restart the pack is off and the game's own model is "
                     "drawn\n";
        choose(true);
        next_frame(true);
        require(drawn_from_pack(), "the frame after OK does not draw the pack's model");
        std::cout << "pack switch: on, the next frame draws the pack's model\n";
        return 0;
    }
    // The match before the pack is installed. Settings has no row for it,
    // and is opened first because a match it was open over shows it is
    // paused, in this frame as in the ones after OK.
    tap(SDLK_COMMA, shortcut_modifier);
    require(engine_settings_dialog() != nullptr, "the shortcut did not open Settings in the match");
    require(
        engine_settings_dialog()->graphics_packs.empty(), "Settings lists a pack not installed"
    );
    tap(SDLK_ESCAPE);
    require(engine_settings_dialog() == nullptr, "Escape did not close Settings");
    next_frame(false);
    require(!drawn_from_pack(), "a pack's model is drawn with no pack installed");
    install();
    next_frame(true);
    require(drawn_from_pack(), "the installed pack's model is not drawn");
    require(model_bound(), "the installed pack's model is not bound");
    choose(false);
    next_frame(false);
    require(!drawn_from_pack(), "the frame after OK still draws the pack's model");
    std::cout << "pack switch: off, the next frame draws the game's own model\n";
    choose(true);
    next_frame(true);
    require(drawn_from_pack(), "the frame after OK does not draw the pack's model again");
    std::cout << "pack switch: on, the next frame draws the pack's model\n";
    if (!software) {
        // The processor draws Full 3D's view while the camera is not turned
        // and there is no window, as it draws the view zoomed far out. The
        // units of such a frame follow the switch too.
        const auto processor_frame = [&] {
            std::ignore = turn_live_camera(0.0F, 0.0F);
            require(!live_renderer_active(), "the camera is still turned");
            center_camera_on_unit(selected_match_unit_);
            render_match_surface();
        };
        processor_frame();
        require(drawn_from_pack(), "the processor's frame does not draw the pack's model");
        choose(false);
        processor_frame();
        require(!drawn_from_pack(), "the processor's frame after OK still draws the pack's model");
        choose(true);
        processor_frame();
        require(drawn_from_pack(), "the processor's frame after OK leaves the pack's model out");
    }
    choose(false);
    next_frame(false);
    require(!drawn_from_pack(), "the pack turned off a second time is drawn");
    std::cout << "pack switch: left off\n";
    return 0;
}

} // namespace oa::app
