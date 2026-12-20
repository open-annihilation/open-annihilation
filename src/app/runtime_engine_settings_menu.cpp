// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's side of the OA layer's buttons
// (oa/ui/oa_layer/front_buttons.hpp), an overlay on the main menu under the
// extensions' overlays: where the OA button, which opens the Library over
// the darkened main menu (runtime_library.cpp), the Settings button beside
// it and the medallion in the other corner stand, what the OA button wears,
// and what opens when the layer answers a press.

#include "engine_settings_menu_host.hpp"
#include "engine_settings_state.hpp"
#include "library_host.hpp"
#include "oa_layer.hpp"

#include "oa/app/runtime.hpp"
#include "oa/ui/settings/settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/frontend_renderer/menu_buttons.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/library/library.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::app {

namespace settings = oa::ui::engine_settings;
namespace games = oa::ui::settings;
namespace artless = oa::ui::frontend_renderer;
namespace renderer = oa::ui::frontend_renderer;
namespace kit = oa::ui::kit;

namespace {

// The pair's places come from the renderer's table of the main menu's
// corners, which an overlay adding a button to the group reads too.
static_assert(renderer::menu_button_side == settings::menu_button_side);
static_assert(renderer::menu_picture_width == kCanvasWidth);
static_assert(renderer::menu_picture_height == kCanvasHeight);
/// The button overlay's z: under the extensions' overlays, which draw over
/// the button and see input before it.
constexpr int16_t kButtonOverlayZ = -100;
/// The front end's clock, in units a second (Runtime::match_clock_scale).
constexpr uint32_t kMenuClockHz = 30;
/// How long one place of the Library button's spinner stays lit, in those
/// units. Eight places are one turn of kit::refresh_revolution_ms, so the
/// rate follows the clock and not the frame rate.
constexpr uint32_t kSpinnerUnitsPerPlace = kit::refresh_revolution_ms * kMenuClockHz / 1000u /
                                           static_cast<uint32_t>(kit::oa_button_spinner_places);
static_assert(kSpinnerUnitsPerPlace == 6u);
/// The sound Settings plays as it opens on the main menu.
constexpr std::string_view kOpenSound = "Options";

/// Returns the corner the pair sits in, as 0.8.14 put it on every menu: the
/// bottom right, and the top right while an extension's overlay stands over
/// the main menu's bottom rows. No mod's profile moves it.
///
/// @param overlay_drawn an extension's overlay stands over the main menu
/// @return the corner
renderer::MenuCorner pair_corner(bool overlay_drawn) {
    return renderer::menu_group_corner(renderer::MenuCorner::bottom_right, overlay_drawn);
}

} // namespace

bool Runtime::EngineSettingsMenuHost::button_shown(Runtime& runtime) {
    return runtime.screen_ == Screen::main_menu && !runtime.frame_owned_by_package() &&
           runtime.surface_.width >= static_cast<uint32_t>(kCanvasWidth) &&
           runtime.surface_.height >= static_cast<uint32_t>(kCanvasHeight) &&
           runtime.engine_settings_fonts() != nullptr;
}

artless::SourceRect Runtime::EngineSettingsMenuHost::switch_rect(const Runtime& runtime) {
    const auto request = games::current_request();
    if (request.may_switch(games::GameShown::kingdoms) != games::SwitchRefusal::none)
        return {};
    const auto left =
        renderer::menu_group_corner(renderer::MenuCorner::bottom_left, runtime.main_menu_overlay_);
    return renderer::menu_pair_places(left).library;
}

artless::SourceRect Runtime::EngineSettingsMenuHost::button_rect(const Runtime& runtime) {
    const renderer::MenuCorner corner = pair_corner(runtime.main_menu_overlay_);
    return renderer::menu_pair_places(corner).library;
}

artless::SourceRect Runtime::EngineSettingsMenuHost::settings_button_rect(const Runtime& runtime) {
    const renderer::MenuCorner corner = pair_corner(runtime.main_menu_overlay_);
    return renderer::menu_pair_places(corner).settings;
}

artless::RgbaPicture Runtime::EngineSettingsMenuHost::settings_icon(Runtime& runtime) {
    return runtime.oa_layer().settings_icon();
}

artless::RgbaPicture Runtime::EngineSettingsMenuHost::mods_icon(Runtime& runtime) {
    return runtime.oa_layer().front_buttons().mods_icon();
}

int Runtime::EngineSettingsMenuHost::button_event(ScreenContext* context, void*) {
    auto& runtime = *static_cast<Runtime*>(context->host);
    switch (runtime.oa_layer().front_buttons().take_input(*context->input)) {
    case FrontButtonAnswer::none:
        return 0;
    case FrontButtonAnswer::taken:
        break;
    case FrontButtonAnswer::open_library:
        runtime.open_library(std::nullopt);
        break;
    case FrontButtonAnswer::open_settings:
        runtime.open_engine_settings_from_menu();
        break;
    }
    return 1;
}

kit::OaButtonMark Runtime::EngineSettingsMenuHost::library_mark(Runtime& runtime) {
    LibraryHost& shown = runtime.library_host();
    if (!shown.refreshed)
        shown.rebuild(runtime);
    // Every package the player has added: mods, map packs, language packs
    // and downloaded expansions. The base game and the built-in languages
    // are left out, and a map pack counts once.
    const std::size_t packages = oa::ui::library::added_package_count(shown.model.inputs);
    kit::OaButtonMark mark;
    mark.dot = runtime.library_update_count() > 0;
    // A fetch that has not yet produced a list has no number to show. Once
    // a list is in, a later fetch keeps that number: the spinner stops.
    const bool arriving = shown.model.inputs.checking && shown.model.inputs.list_age_seconds < 0;
    if (!shown.refreshed || arriving) {
        mark.corner = kit::OaButtonCorner::spinner;
        mark.turn = runtime.frontend_tick() / kSpinnerUnitsPerPlace;
        return mark;
    }
    mark.corner = kit::OaButtonCorner::count;
    mark.count = packages;
    return mark;
}

void Runtime::EngineSettingsMenuHost::button_draw(ScreenContext* context, void*) {
    static_cast<Runtime*>(context->host)->oa_layer().front_buttons().draw(context->surface);
}

bool Runtime::replace_menu_button_pixels(std::vector<uint8_t>& frame) {
    return oa_layer_ && oa_layer_->front_buttons().replace_scaled(surface_, frame);
}

void Runtime::present_menu_icon_buttons() {
    if (oa_layer_)
        oa_layer_->front_buttons().draw_sharp();
}

void Runtime::clear_menu_button_cursor_hold() noexcept {
    if (oa_layer_)
        oa_layer_->front_buttons().cursor_above = false;
}

bool Runtime::menu_button_cursor_held() const noexcept {
    return oa_layer_ && oa_layer_->front_buttons().cursor_above;
}

bool Runtime::hold_menu_button_cursor() {
    if (!oa_layer_ || sdl_.renderer == nullptr || cursor_image_ == nullptr ||
        surface_.rgb.empty() || !EngineSettingsMenuHost::button_shown(*this))
        return false;
    float cursor_x = pointer_x_;
    float cursor_y = pointer_y_;
    if (const TouchCursor touch = touch_cursor(); touch.replaces_pointer) {
        if (!touch.visible)
            return false;
        cursor_x = touch.x;
        cursor_y = touch.y;
    } else if (!pointer_shows_cursor()) {
        return false;
    }
    const oa::formats::gaf::RenderResult rendered = oa::formats::gaf::render_normal(*cursor_image_);
    if (!rendered.ok() || !rendered.frame)
        return false;
    const oa::formats::gaf::RenderedFrame& sprite = *rendered.frame;
    const artless::SourceRect cursor{
        static_cast<int32_t>(cursor_x) - sprite.origin_x,
        static_cast<int32_t>(cursor_y) - sprite.origin_y,
        static_cast<int32_t>(sprite.width),
        static_cast<int32_t>(sprite.height),
    };
    return oa_layer_->front_buttons().hold_cursor(cursor);
}

void Runtime::register_engine_settings_button() {
    OverlayDesc button{};
    button.name = "engine_settings_button";
    button.screen = screen_id(Screen::main_menu);
    button.z = kButtonOverlayZ;
    button.event = EngineSettingsMenuHost::button_event;
    button.draw = EngineSettingsMenuHost::button_draw;
    // A refused overlay is recorded in the registry, and register_screens
    // reports it once every screen and overlay is in.
    overlay_register(&screens_, &button);
}

void Runtime::open_engine_settings_from_menu() {
    // Nothing opens over a message box, over a frame a package owns, or a
    // second time.
    if (screen_ != Screen::main_menu || frame_owned_by_package() ||
        oa::ui::frontend_dialogs::dialog_count() != 0 || engine_settings_dialog() != nullptr ||
        saves_notice_shown() || engine_settings_fonts() == nullptr)
        return;
    // The dialog is drawn and fed from engine_settings_dialog(), as the OA
    // layer's settings screen, over every other screen of the layer. A
    // settings screen whose dialog closed outside its events goes first.
    if (oa_layer().find("settings") != nullptr) {
        oa_layer().close_above("settings");
        oa_layer().close_top();
    }
    open_engine_settings_dialog();
    push_settings_screen(false);
    FrontButtons& buttons = oa_layer().front_buttons();
    buttons.button_hovered = false;
    buttons.button_pressed = false;
    buttons.settings_hovered = false;
    buttons.settings_pressed = false;
    play_ui_sound(kOpenSound, 0);
}

bool Runtime::engine_settings_shortcut(uint32_t key, uint16_t modifiers) noexcept {
#ifdef SDL_PLATFORM_MACOS
    constexpr uint16_t kShortcutModifier = SDL_KMOD_GUI;
#else
    constexpr uint16_t kShortcutModifier = SDL_KMOD_CTRL;
#endif
    return key == SDLK_COMMA && (modifiers & kShortcutModifier) != 0;
}

void Runtime::request_engine_settings() {
    if (screen_ == Screen::main_menu)
        open_engine_settings_from_menu();
    else if (screen_ == Screen::match)
        open_engine_settings_in_match();
}

bool Runtime::take_settings_action() {
    const auto* settings_action = fired_action("ui.settings");
    if (settings_action == nullptr ||
        settings_action->phase != oa::ui::key_bindings::Phase::pressed)
        return false;
    // The Library open over Settings goes back to Settings itself. Every
    // other screen opens Settings, and the key reaches no screen after that.
    if (oa_layer_ != nullptr) {
        const LayerScreen* shown = oa_layer_->top();
        if (shown != nullptr && shown->name() == library_screen_name &&
            oa_layer_->find("settings") != nullptr)
            return false;
    }
    request_engine_settings();
    return true;
}

bool Runtime::take_engine_settings_request(const SDL_Event& event) {
    // Whether the pointer event the screens are about to see is a finger's.
    EngineSettingsState::note_pointer_source(*this, event);
    if (!is_engine_settings_menu_event(event))
        return false;
    request_engine_settings();
    return true;
}

} // namespace oa::app
