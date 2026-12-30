// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation gives the OA layer: its GameSurface (where the
// player is, its menus, its match's layout, its rows of Settings) and, while
// the window is still the runtime's, the engine's EngineServices, whose
// Settings members are the servers every game shares
// (oa/app/shell/settings_services.hpp). docs/development/game-surface.md
// describes both records.
// The runtime's own ways to the layer are here too: making it, registering
// its overlay, and the settings dialog, which is the layer's.

#include "action_use.hpp"
#include "brain_seats_room.hpp"
#include "controls.hpp"
#include "device_events.hpp"
#include "engine_settings_menu_host.hpp"
#include "engine_settings_state.hpp"
#include "input.hpp"
#include "library_host.hpp"
#include "oa_layer.hpp"

#include "oa/app/automation/screen.hpp"
#include "oa/app/automation_host.hpp"
#include "oa/app/check_host.hpp"
#include "oa/app/shell/engine_services.hpp"
#include "oa/app/extension.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/graphics_packs.hpp"
#include "oa/app/shell/live_picture_replacements.hpp"
#include "oa/app/shell/settings_services.hpp"
#include "oa/app/shell/window_services.hpp"
#include "oa/app/mcp_badge.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/view_rules.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/platform/log_files.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/frontend/savegame_dialogs.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/frontend_renderer/room_parts.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"
#include "oa/ui/settings/settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {

namespace artless = oa::ui::frontend_renderer;
namespace layout = oa::ui::display_layout;
namespace mp = oa::ui::frontend_multiplayer;
namespace settings = oa::ui::engine_settings;

namespace {

/// The layer's overlay's z: over the extensions' overlays.
constexpr int16_t kLayerOverlayZ = 100;

/// The sound opening a screen of the layer and OK play.
constexpr std::string_view kOpenSound = "Options";
/// The sound Cancel plays.
constexpr std::string_view kCancelSound = "Previous";
/// The sound of a press inside such a screen, as the game's small buttons make it.
constexpr std::string_view kPressSound = "smlbutton";

/// Returns the runtime a record's context is.
///
/// @param context GameSurface::context or EngineServices::context
/// @return the runtime
Runtime& runtime_of(void* context) noexcept {
    return *static_cast<Runtime*>(context);
}

/// Scales a source length by the side column's scale.
///
/// @param value source pixels
/// @param scale the side column's scale
/// @return window pixels, at least 1
int32_t scaled_length(int32_t value, double scale) noexcept {
    return std::max(1, static_cast<int32_t>(std::lround(static_cast<double>(value) * scale)));
}

/// Returns the scale the side column is drawn at: the chrome's, or the
/// smaller one a side-column page taller than the window gives it
/// (display_layout::fit_side_column).
///
/// @param laid_out the match's layout
/// @return canvas pixels per source pixel of the side column
double column_scale(const layout::MatchLayout& laid_out) noexcept {
    return laid_out.column_narrowed() ? laid_out.column_scale : laid_out.scale;
}

/// Tells whether a source rectangle lies wholly in another.
///
/// @param inner the rectangle
/// @param outer the other
/// @return true when no part of it lies outside
bool source_holds(const layout::Rect& outer, const layout::Rect& inner) noexcept {
    return inner.x >= outer.x && inner.y >= outer.y &&
           inner.x + inner.width <= outer.x + outer.width &&
           inner.y + inner.height <= outer.y + outer.height;
}

/// Returns where a rectangle of the in-game menu's column shows on the
/// match's canvas, as Runtime::match_button_rect places the OA button.
///
/// @param match_layout the match's layout
/// @param source the rectangle, in source pixels
/// @param fit it fits the safe area (OaLayer::match_fits_safe_area)
/// @return the rectangle, in window pixels
layout::Rect column_rect(
    const layout::MatchLayout& match_layout, const layout::Rect& source, bool fit
) noexcept {
    const auto safe = OaLayer::match_safe_area(match_layout);
    if (fit && safe.width > 0 && safe.height > 0) {
        // Where a placed region shows that part of the side column, the
        // button stands on it.
        const std::size_t count =
            std::min<std::size_t>(match_layout.placed_count, layout::kMaxPlacedRegions);
        for (std::size_t index = count; index > 0; --index)
            if (source_holds(match_layout.placed[index - 1].source, source))
                return layout::source_rect_to_canvas(
                    match_layout, source.x, source.y, source.width, source.height
                );
        // Else the column as the 640x480 frame fitted to the safe area
        // places it, from the safe area's top left corner.
        const double scale = std::min(
            static_cast<double>(safe.width) / layout::kSourceWidth,
            static_cast<double>(safe.height) / layout::kSourceHeight
        );
        return {
            safe.x + static_cast<int>(std::lround(static_cast<double>(source.x) * scale)),
            safe.y + static_cast<int>(std::lround(static_cast<double>(source.y) * scale)),
            scaled_length(source.width, scale),
            scaled_length(source.height, scale)
        };
    }
    // The side column hangs from the window's top left corner at its own
    // scale, and the in-game menu in it with the button.
    const double scale = column_scale(match_layout);
    return {
        static_cast<int>(std::lround(static_cast<double>(source.x) * scale)),
        static_cast<int>(std::lround(static_cast<double>(source.y) * scale)),
        scaled_length(source.width, scale),
        scaled_length(source.height, scale)
    };
}

} // namespace

// ---------------------------------------------------------------------------------------------
// The layer and its overlay

void Runtime::destroy_oa_layer(OaLayer* layer) noexcept {
    if (layer != nullptr)
        mp::multiplayer_bind_layer_presence_badges(nullptr, nullptr);
    delete layer;
}

OaLayer& Runtime::oa_layer() {
    if (!oa_layer_)
        oa_layer_.reset(new OaLayer(game_surface(), engine_services()));
    return *oa_layer_;
}

void Runtime::register_oa_layer() {
    OverlayDesc layer{};
    layer.name = "oa_layer";
    // On every screen: a screen closes in its tick when the screen it was
    // opened on goes, and the key that closed one is latched wherever it is
    // released.
    layer.screen = kScreenAny;
    layer.z = kLayerOverlayZ;
    layer.event = OaLayer::overlay_event;
    layer.tick = OaLayer::overlay_tick;
    layer.draw = OaLayer::overlay_draw;
    // The layer lasts as long as the runtime, and so as the registry.
    layer.state = &oa_layer();
    // A refused overlay is recorded in the registry, and register_screens
    // reports it once every screen and overlay is in. The frame keeps its
    // own badge until the overlay is registered.
    if (overlay_register(&screens_, &layer)) {
        mp::multiplayer_bind_layer_presence_badges(&oa_layer(), [](void* context) -> bool {
            return context != nullptr && static_cast<OaLayer*>(context)->draws_presence_badges();
        });
    }
}

// ---------------------------------------------------------------------------------------------
// The settings dialog, which is the layer's

settings::Dialog& Runtime::open_engine_settings_dialog(settings::DialogKind kind) {
    return oa_layer().make_settings_dialog(kind);
}

settings::Dialog* Runtime::engine_settings_dialog() {
    // Asking does not make the layer: without one no dialog is open.
    return oa_layer_ != nullptr ? oa_layer_->settings_dialog() : nullptr;
}

bool Runtime::take_engine_settings_action(settings::DialogAction action) {
    return engine_settings_dialog() != nullptr && oa_layer_->take_settings_action(action);
}

const settings::DialogFonts* Runtime::engine_settings_fonts() {
    return oa_layer().shared_fonts();
}

artless::RgbaPicture Runtime::engine_settings_icon() {
    return oa_layer().app_icon();
}

void Runtime::push_settings_screen(bool in_match) {
    oa_layer().push_settings(in_match);
}

void Runtime::take_settings_screen_action(settings::DialogAction action) {
    oa_layer().take_settings_screen_action(action);
}

void Runtime::open_engine_settings_in_match(settings::DialogKind kind) {
    oa_layer().open_settings_in_match(kind);
}

// ---------------------------------------------------------------------------------------------
// The focus of the main menu's cross-family order

void Runtime::apply_menu_keyboard_focus(std::vector<AutomationControl>& controls) {
    if (oa_layer_ == nullptr)
        return;
    if (menu_keyboard_ == MenuKeyboardKind::reported || menu_keyboard_ == MenuKeyboardKind::gadget)
        return;
    if (menu_keyboard_screen_ != screen_)
        return;
    if (screen_ != Screen::main_menu && screen_ != Screen::map_selection)
        return;
    if (oa_layer_->modal_shown(false))
        return;
    const std::string library = std::string(OaLayer::automation_prefix) + "button";
    const std::string pill = std::string(OaLayer::automation_prefix) + "update-pill.open";
    const std::string more_maps = std::string(OaLayer::automation_prefix) + "more-maps";
    AutomationControl* hit = nullptr;
    for (AutomationControl& control : controls) {
        bool match = false;
        switch (menu_keyboard_) {
        case MenuKeyboardKind::extension:
            match =
                control.window == menu_keyboard_window_ && control.name == menu_keyboard_control_;
            break;
        case MenuKeyboardKind::library:
            match = control.window.empty() && control.name == library;
            break;
        case MenuKeyboardKind::settings:
            match = control.name == OaLayer::settings_button_name;
            break;
        case MenuKeyboardKind::pill:
            match = control.name == pill;
            break;
        case MenuKeyboardKind::more_maps:
            match = control.name == more_maps;
            break;
        case MenuKeyboardKind::reported:
        case MenuKeyboardKind::gadget:
            break;
        }
        if (match)
            hit = &control;
    }
    if (hit == nullptr)
        return;
    for (AutomationControl& control : controls) {
        if (&control == hit || control.modal)
            continue;
        // More maps… is drawn over the map list. That list is another dialog,
        // and it stays marked focused unless this stop clears it too. The
        // ring is still drawn only on More maps….
        if (menu_keyboard_ != MenuKeyboardKind::more_maps && !hit->dialog.empty() &&
            !control.dialog.empty() && control.dialog != hit->dialog)
            continue;
        control.focused = false;
        control.holds_focus = false;
        control.focus_shown = false;
    }
    hit->focused = true;
    hit->holds_focus = true;
}

void Runtime::stamp_family_focus_shown(std::vector<AutomationControl>& controls) {
    if (oa_layer_ == nullptr)
        return;
    apply_menu_keyboard_focus(controls);
    oa_layer_->mark_family_ring(controls);
}

// ---------------------------------------------------------------------------------------------
// The OA Settings button in the in-game menu's column

layout::Rect
Runtime::match_button_rect(const layout::MatchLayout& match_layout, bool fit) noexcept {
    return column_rect(
        match_layout,
        {match_button_source_x,
         match_button_source_y,
         match_button_source_width,
         match_button_source_height},
        fit
    );
}

void Runtime::make_room_for_match_button() {
    if (!match_hud_)
        return;
    // The buttons that share the OA Settings button's columns, from the top.
    std::vector<oa::ui::gui_layout::CommonFields*> column;
    for (auto& gadget : match_hud_->layout.gadgets) {
        auto& common = gadget.common;
        if (common.type == oa::ui::gui_layout::GadgetType::button && common.active != 0 &&
            common.x < match_button_source_x + match_button_source_width &&
            common.x + common.width > match_button_source_x)
            column.push_back(&common);
    }
    if (column.empty())
        return;
    std::sort(column.begin(), column.end(), [](const auto* first, const auto* second) {
        return first->y < second->y;
    });
    auto& last = *column.back();
    const int32_t top =
        match_button_source_y - match_button_frame_over - match_button_frame_under - last.height;
    if (last.y <= top)
        return;
    if (column.size() > 1) {
        const auto& above = *column[column.size() - 2];
        if (above.y + above.height + match_button_source_room > top)
            return;
    }
    // The picture's rows round the button, copied to both places before the
    // button leaves them.
    auto& picture = match_hud_->background;
    const int32_t left = std::max(0, last.x - match_button_frame_over);
    const int32_t right = std::min(
        static_cast<int32_t>(picture.width), last.x + last.width + match_button_frame_over
    );
    const int32_t from = last.y - match_button_frame_over;
    const int32_t rows = match_button_frame_over + last.height + match_button_frame_under;
    const int32_t under = match_button_source_y - match_button_frame_over;
    if (last.height == match_button_source_height && left < right && from >= 0 &&
        std::max(from, under) + rows <= static_cast<int32_t>(picture.height)) {
        const auto copy_frame = [&](std::vector<uint8_t>& pixels, std::size_t bytes) {
            const std::size_t pitch = picture.width * bytes;
            if (pixels.size() != pitch * picture.height)
                return;
            const auto row_at = [&](int32_t row) {
                return static_cast<std::ptrdiff_t>(
                    static_cast<std::size_t>(row) * pitch + static_cast<std::size_t>(left) * bytes
                );
            };
            const auto length =
                static_cast<std::ptrdiff_t>(static_cast<std::size_t>(right - left) * bytes);
            const std::vector<uint8_t> was = pixels;
            for (const int32_t to : {top - match_button_frame_over, under})
                for (int32_t row = 0; row < rows; ++row)
                    std::copy_n(
                        was.begin() + row_at(from + row), length, pixels.begin() + row_at(to + row)
                    );
        };
        copy_frame(picture.rgb, 3);
        copy_frame(picture.indices, 1);
    }
    last.y = static_cast<int16_t>(top);
}

char Runtime::match_button_key() const {
    if (!match_hud_)
        return '\0';
    const auto lower = [](char letter) { return std::tolower(static_cast<unsigned char>(letter)); };
    const auto& gadgets = match_hud_->layout.gadgets;
    for (const char letter : artless::room_text(OaLayer::match_button_words())) {
        // The keys that press a menu's buttons are the Latin letters.
        if (lower(letter) < 'a' || lower(letter) > 'z')
            continue;
        const bool taken = std::any_of(gadgets.begin(), gadgets.end(), [&](const auto& gadget) {
            const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
            return button != nullptr && gadget.common.active != 0 && button->quick_key != 0 &&
                   lower(static_cast<char>(button->quick_key)) == lower(letter);
        });
        if (!taken)
            return letter;
    }
    return '\0';
}

MatchButtonFace Runtime::match_button_face(const MatchButtonLook& look) const {
    // In the in-game menu's own art: the game's button plate, the OA stamp
    // that marks a part 3.1c does not have, and the menu's caption font.
    const artless::ScreenResources* resources = match_hud_ ? &*match_hud_ : nullptr;
    const artless::SourceRect rect{0, 0, match_button_source_width, match_button_source_height};
    artless::RoomArt art;
    art.resources = resources;
    if (resources != nullptr)
        art.palette = artless::room_palette(*resources);
    artless::RoomCanvas canvas = artless::room_canvas(rect, nullptr);
    const artless::SourceRect stamp = artless::room_stamp_rect(rect);
    const std::string caption = artless::room_text(look.caption);
    artless::RoomButtonLook button;
    button.rect = rect;
    button.caption = caption;
    button.inset_left = stamp.x - rect.x + stamp.width + 2;
    button.condition =
        look.pressed ? artless::ButtonCondition::pressed : artless::ButtonCondition::normal;
    button.narrower_font = true;
    button.quick_key = match_button_key();
    const bool stamped = artless::keep_room_stamp(art, button, rect.width - button.inset_left);
    artless::draw_room_button(canvas, art, button);
    if (stamped)
        artless::draw_room_stamp(canvas, art, stamp, room_stamp_icon());
    MatchButtonFace face;
    face.width = static_cast<uint32_t>(rect.width);
    face.height = static_cast<uint32_t>(rect.height);
    artless::room_canvas_rgba(canvas, face.rgba);
    return face;
}

// ---------------------------------------------------------------------------------------------
// The rows of Settings only this game has

void Runtime::fill_settings_facts(SettingsFacts& facts) const {
    // Zero is a setup that is not loaded yet.
    const int32_t players = skirmish_settings_.slot_count;
    if (players > 0 && static_cast<std::size_t>(players) <= skirmish_settings_.slots.size())
        facts.skirmish_players = players;
    facts.highest_unit_limit = settings::highest_offered_unit_limit(
        options_.mod_profile ? options_.mod_profile->limits.units_per_player
                             : oa::data::limits::Limits{}.units_per_player
    );
    if (engine_settings_ != nullptr)
        facts.profile_hacks = engine_settings_->profile_hacks;
    const uint32_t extension = current_extension_state();
    facts.shared_match = (extension & extension_state::shared_match) != 0;
    facts.replay = (extension & extension_state::replay) != 0;
    facts.enhanced_mode_lock = enhanced_mode_lock();
    if (match_)
        facts.match_enhanced_mode = match_->rules().setup.enhanced_mode.enabled;
    // Weapon types and sides: the profile's limits, and, in a match, how
    // many of each the match loaded. No profile is the base game.
    settings::ModLimitsShown& mod_shown = facts.mod_limits;
    mod_shown.mod = mod_profile() != nullptr;
    mod_shown.weapon_types = limits_.weapon_types.types;
    mod_shown.sides = limits_.sides.count;
    if (match_ != nullptr) {
        mod_shown.loaded_weapon_types = match_weapon_types_;
        mod_shown.loaded_sides = side_table_.count;
    }
}

void Runtime::take_game_settings_rows(
    const settings::EngineSettings& before,
    const settings::EngineSettings& chosen,
    SettingsStep step
) {
    auto& state = engine_settings_state();
    switch (step) {
    case SettingsStep::opened: {
        state.opened_zoom_target = match_zoom_target_;
        state.opened_run_unit_limit = frontend_game().max_units_setting;
        // The slider shows the count the setup has, and the settings in
        // effect take it with the dialog.
        const int32_t players = skirmish_settings_.slot_count;
        if (players > 0 && static_cast<std::size_t>(players) <= skirmish_settings_.slots.size())
            state.current.skirmish_players = players;
        // The count the dialog opens with, also while the setup is not loaded.
        state.opened_skirmish_players = state.current.skirmish_players;
        return;
    }
    case SettingsStep::closing:
        state.zoom_moved_at_close = match_ && match_zoom_target_ != state.opened_zoom_target;
        return;
    case SettingsStep::put_back:
        // The battlefield's zoom and the next game's unit limit go back to
        // what they were, a loaded game's limit included.
        if (state.zoom_moved_at_close)
            EngineSettingsState::ease_zoom_about_centre(*this, state.opened_zoom_target);
        frontend_game().max_units_setting = state.opened_run_unit_limit;
        return;
    case SettingsStep::changed:
    case SettingsStep::kept: {
        // ui.megamap's minimap picture follows the wheel zoom.
        if (before.wheel_zoom != chosen.wheel_zoom && match_)
            megamap_wheel_zoom_changed();
        // SwitchAlt, where the keys read it: the match's options and the
        // frontend's preferences, which the match's options go back into.
        const auto with_switch_alt = [&](uint16_t flags) {
            return static_cast<uint16_t>(
                (flags & ~init::preference_flags::switch_alt) |
                (chosen.switch_alt ? init::preference_flags::switch_alt : 0)
            );
        };
        preferences_.graphics_flags = with_switch_alt(preferences_.graphics_flags);
        if (match_)
            match_->state().game.graphics_flags =
                with_switch_alt(match_->state().game.graphics_flags);
        // The next new game plays at a changed limit; a running game keeps its own.
        if (chosen.unit_limit != before.unit_limit)
            frontend_game().max_units_setting = chosen.unit_limit;
        // OK stores the same NumSkirmishPlayers the setup's key codes store.
        // A slider that did not move leaves a stored count, including one
        // the stops do not offer, where it was.
        if (step == SettingsStep::kept && chosen.skirmish_players != state.opened_skirmish_players)
            init::set_skirmish_player_count(skirmish_settings_, chosen.skirmish_players, *this);
        return;
    }
    }
}

void Runtime::take_mod_options(const settings::ModOptions& options, SettingsStep step) {
    view_rules::apply_dialog_options(options, ui_rules(), view_settings_);
    if (step == SettingsStep::put_back) {
        restore_mod_option_keys();
        return;
    }
    take_mod_option_keys(options);
    if (step != SettingsStep::kept)
        return;
    close_mod_option_keys();
    save_view_settings();
}

fs::path Runtime::settings_folder(settings::FolderButton button) const {
    // Saves, which holds each mod's saved games; where screenshots go,
    // Screenshots, which holds each mod's, while no Image Output Directory
    // is set; or the player's Mods folder.
    switch (button) {
    case settings::FolderButton::saves:
        return user_folder_ / std::string(saves_folder_name);
    case settings::FolderButton::screenshots: {
        fs::path folder = game_file_path(
            preferences_.image_output_directory + "\\screenshots", ui::frontend::SavePathUse::write
        );
        if (folder == oa::app::screenshots_folder(user_folder_, files_mod_id()))
            folder = folder.parent_path();
        return folder;
    }
    case settings::FolderButton::mods:
        return user_folder_ / std::string(user_mods_folder_name);
    }
    return {};
}

// ---------------------------------------------------------------------------------------------
// The two records

GameSurface Runtime::game_surface() {
    GameSurface game{};
    game.context = this;
    game.tones = &oa::ui::kit::olive_tones;
    game.place = [](void* context) {
        switch (runtime_of(context).screen_) {
        case Screen::match:
            return GamePlace::match;
        case Screen::main_menu:
            return GamePlace::main_menu;
        default:
            return GamePlace::front_end;
        }
    };
    game.screen = [](void* context) { return screen_id(runtime_of(context).screen_); };
    game.screen_name = [](void* context) {
        return std::string(automation::screen_name(screen_id(runtime_of(context).screen_)));
    };
    game.match_panel_page = [](void* context) {
        const Runtime& runtime = runtime_of(context);
        return runtime.match_hud_ ? runtime.match_hud_panel_ : std::string();
    };
    game.match_loaded = [](void* context) { return runtime_of(context).match_ != nullptr; };
    game.match_finished = [](void* context) { return runtime_of(context).match_finished_; };
    game.match_running = [](void* context) { return runtime_of(context).match_running(); };
    game.clock_held = [](void* context) { return runtime_of(context).stepped_clock_holds(); };
    game.game_menu_shown = [](void* context) {
        return runtime_of(context).ingame_menu_column_shown();
    };
    game.game_modal_shown = [](void* /*context*/) {
        return oa::ui::frontend_dialogs::dialog_count() != 0;
    };
    game.pause = [](void* context) {
        Runtime& runtime = runtime_of(context);
        // From play only: a panel the menu opened, a team panel or a message
        // box keeps the column.
        if (runtime.pause_menu_shown() || oa::ui::frontend_dialogs::dialog_count() != 0)
            return false;
        runtime.show_match_pause_menu();
        return runtime.ingame_menu_column_shown();
    };
    game.front_picture_size = [](void* context) {
        const auto& picture = runtime_of(context).surface_;
        return FrontPictureSize{
            static_cast<int32_t>(picture.width), static_cast<int32_t>(picture.height)
        };
    };
    game.front_buttons_shown = [](void* context) {
        return EngineSettingsMenuHost::button_shown(runtime_of(context));
    };
    game.front_button_places = [](void* context) {
        const Runtime& runtime = runtime_of(context);
        return FrontButtonPlaces{
            EngineSettingsMenuHost::button_rect(runtime),
            EngineSettingsMenuHost::settings_button_rect(runtime)
        };
    };
    game.presence_badges = [](void*, std::vector<PresenceBadge>& badges) {
        badges.clear();
        // The same list the frame uses, so a dialog that hides the frame's
        // badge hides the layer's too.
        std::array<mp::PresenceBadgeSpot, 10> spots{};
        const int32_t count =
            mp::multiplayer_presence_badges(spots.data(), static_cast<int32_t>(spots.size()));
        for (int32_t index = 0; index < count; ++index) {
            const mp::PresenceBadgeSpot& spot = spots[static_cast<std::size_t>(index)];
            PresenceBadge badge{{spot.x, spot.y, spot.width, spot.height}, {}};
            if (spot.rules_differ)
                badge.rules_dot = {
                    spot.x + spot.width + mp::presence_badge_dot_overhang -
                        mp::presence_badge_dot_ring,
                    spot.y - mp::presence_badge_dot_overhang,
                    mp::presence_badge_dot_ring,
                    mp::presence_badge_dot_ring
                };
            badges.push_back(badge);
        }
    };
    game.match_layout = [](void* context) -> const layout::MatchLayout* {
        return &runtime_of(context).match_layout_;
    };
    game.next_match_layout = [](void* context, layout::MatchLayout& laid) {
        const Runtime& runtime = runtime_of(context);
        const SDL_Point canvas = runtime.match_canvas_point();
        if (canvas.x <= 0 || canvas.y <= 0)
            return false;
        laid = layout::make_match_layout(canvas.x, canvas.y, runtime.match_chrome_most_scale());
        return true;
    };
    game.overlay_area = [](void* context) { return runtime_of(context).overlay_area(); };
    game.battlefield_text = [](void* context) {
        const Runtime& runtime = runtime_of(context);
        BattlefieldText text;
        text.scale = runtime.hud_text_scale();
        if (const oa::formats::fnt::Font* font = runtime.match_label_font())
            text.line_height = static_cast<int32_t>(oa::formats::fnt::line_height(*font));
        return text;
    };
    game.match_button_place = [](void* context, bool fit_safe_area) {
        return match_button_rect(runtime_of(context).match_layout_, fit_safe_area);
    };
    game.match_button_face = [](void* context, const MatchButtonLook& look) {
        return runtime_of(context).match_button_face(look);
    };
    game.settings_facts = [](void* context, SettingsFacts& facts) {
        runtime_of(context).fill_settings_facts(facts);
    };
    game.player_folder = [](void* context, settings::FolderButton button) {
        return runtime_of(context).settings_folder(button);
    };
    game.apply_game_rows = [](void* context,
                              const settings::EngineSettings& before,
                              const settings::EngineSettings& chosen,
                              SettingsStep step) {
        runtime_of(context).take_game_settings_rows(before, chosen, step);
    };
    game.apply_mod_options =
        [](void* context, const settings::ModOptions& options, SettingsStep step) {
            runtime_of(context).take_mod_options(options, step);
        };
    game.classic_fonts = [](void* context, oa::ui::kit::Fonts& fonts) {
        try {
            fonts = settings::load_dialog_fonts(runtime_of(context).assets_);
            return true;
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: the settings' fonts are missing: " << error.what()
                      << '\n';
            return false;
        }
    };
    game.play_sound = [](void* context, LayerSound sound) {
        // OK plays what opening plays, as the game's own OK does.
        const std::string_view name = sound == LayerSound::cancel  ? kCancelSound
                                      : sound == LayerSound::press ? kPressSound
                                                                   : kOpenSound;
        runtime_of(context).play_ui_sound(name, 0);
    };
    // Total Annihilation's keys are the engine's defaults: its table is
    // empty. Its menus' keys are the quick keys of the GUI files.
    game.own_keys = [](void* context, GameKeys& keys) {
        Runtime& runtime = runtime_of(context);
        if (!runtime.gui_quick_keys_gathered_)
            runtime.gather_gui_quick_keys();
        keys.table = {};
        keys.menus = runtime.gui_mod_data(runtime.order_side_stem());
    };
    game.own_keys_generation = [](void* context) {
        return runtime_of(context).own_keys_generation();
    };
    game.action_use = [](
                          void*, std::string_view action, oa::ui::key_bindings::PointerScheme scheme
                      ) { return action_use(action, scheme); };
    game.key_contexts = [](void* context) { return runtime_of(context).input_contexts(); };
    game.library_facts = [](void* context, LibraryFacts& facts) {
        runtime_of(context).fill_library_facts(facts);
    };
    game.library_facts_generation = [](void* context) {
        Runtime& runtime = runtime_of(context);
        return runtime.engine_settings_state().offered_generation +
               runtime.content_service().generation();
    };
    game.screen_registry = [](void* context) -> const ScreenRegistry* {
        return &runtime_of(context).screens_;
    };
    // The setup shown. The screens draw their own buttons, so the layer
    // draws none; USE THESE and USE THIS come back through the two setters.
    game.setup_shown = [](void* context, SetupShown& shown) {
        return runtime_of(context).fill_setup_shown(shown);
    };
    game.chosen_mutators = [](void* context) {
        return runtime_of(context).setup_chosen_mutators();
    };
    game.set_mutators = [](void* context, std::vector<oa::ui::mutator_picker::Chosen> set) {
        runtime_of(context).set_setup_mutators(std::move(set));
    };
    game.set_brain =
        [](void* context, int32_t slot, const oa::ui::brain_picker::Choice& choice, bool every) {
            runtime_of(context).set_setup_brain(slot, choice, every);
        };
    game.keep_own_screens = [](void* context) {
        runtime_of(context).keep_enhanced_skirmish_screen();
    };
    game.automation_controls = [](void* context, std::vector<AutomationControl>& controls) {
        Runtime& runtime = runtime_of(context);
        const AutomationHost host = automation_host(runtime);
        automation::collect_controls(check_host(runtime), host, controls);
    };
    return game;
}

struct Runtime::ServiceParts {
    /// Returns the window of a record's context.
    ///
    /// @param context EngineServices::context
    /// @return the window as it stands now
    static LayerWindow window_of(void* context) {
        Runtime& runtime = runtime_of(context);
        LayerWindow shown = layer_window(runtime.sdl_.game);
        shown.window = runtime.sdl_.window;
        shown.renderer = runtime.sdl_.renderer;
        shown.menu_scaling = runtime.menu_scaling();
        shown.gamma = {runtime.gamma_table_, runtime.gamma_identity_};
        shown.frame_without_cursor = runtime.frame_without_cursor_;
        // The pixel that holds the point: the coordinate truncated.
        shown.pointer = {
            static_cast<int32_t>(runtime.pointer_x_), static_cast<int32_t>(runtime.pointer_y_)
        };
        shown.touch_controls = runtime.touch_controls_active();
        shown.finger = runtime.engine_settings_state().finger_pointer;
        shown.composition = &runtime.text_composition_;
        return shown;
    }

    /// Returns the settings' servers of a record's context.
    ///
    /// @param context EngineServices::context
    /// @return the servers
    static SettingsServices& servers_of(void* context) {
        return runtime_of(context).settings_services();
    }
};

EngineServices Runtime::engine_services() {
    EngineServices engine{};
    engine.context = this;

    // The window, the pointer and text input: the members every game shares,
    // over how this game's window stands. A check may draw with a renderer of
    // its own, so the renderer is the runtime's.
    bind_window_services<&ServiceParts::window_of>(engine);
    // What this game measures of its own drawing.
    engine.one_to_one_scale_mode = [](void* context) {
        return runtime_of(context).one_to_one_scale_mode();
    };
    engine.touch_phone_class = [](void* context) {
        return runtime_of(context).touch_phone_class();
    };
    engine.finger_reach = [](void* context, double canvas_per_pixel) {
        return EngineSettingsState::finger_reach(runtime_of(context), canvas_per_pixel);
    };
    // The keys the player's layout names.
    engine.screen_action_for_key = [](void* context, uint32_t sdl_key, uint16_t modifiers) {
        return runtime_of(context).screen_action_for_key(sdl_key, modifiers);
    };
    engine.action_events = [](void* context) { return runtime_of(context).match_action_events(); };
    engine.latch_chips = [](void* context, std::vector<LatchChip>& chips) {
        runtime_of(context).gather_key_latch_chips(chips);
    };
    engine.fill_keys_overlay = [](void* context, oa::ui::key_editor::OverlayInputs& inputs) {
        runtime_of(context).fill_keys_overlay(inputs);
    };
    engine.keys_overlay_place = [](void* context) {
        return runtime_of(context).keys_overlay_unplaced();
    };
    // The preferences and the settings in effect.
    engine.preferences = [](void* context) { return &runtime_of(context).preference_values_; };
    engine.write_preferences = [](void* context) {
        Runtime& runtime = runtime_of(context);
        runtime.preferences_dirty_ = true;
        runtime.flush_preferences();
    };

    // The settings in effect, the open settings dialog and the shared rows
    // this program draws or stores: the servers every game shares, over what
    // this game gives them (Runtime::settings_host).
    bind_settings_services<&ServiceParts::servers_of>(engine);
    // The other shared rows of Settings, as apply_settings puts them in effect.
    engine.apply_battle_camera = [](void* context, const settings::EngineSettings& /*chosen*/) {
        // The camera reads the settings in effect, which are the chosen ones.
        runtime_of(context).tell_camera();
    };
    engine.apply_live_camera = [](void* context, bool full_3d_allowed, bool unlocked) {
        runtime_of(context).apply_live_camera_settings(full_3d_allowed, unlocked);
    };
    engine.apply_sticky_modifiers = [](void* context, bool on) {
        runtime_of(context).apply_sticky_modifiers(on);
    };
    engine.apply_pointer_keys = [](void* context, bool on) {
        runtime_of(context).apply_pointer_keys(on);
    };
    engine.cancel_hold_confirm = [](void* context) { runtime_of(context).cancel_hold_confirm(); };
    engine.cancel_order_wheel = [](void* context) { runtime_of(context).cancel_order_wheel(); };
    engine.set_unit_supersampling = [](void* context, uint32_t factor) {
        // In Full the row's level asks the graphics card's world target for
        // its factor instead, which the next Full frame takes
        // (ensure_full_world_target).
        runtime_of(context).unit_supersampling_ =
            oa::present::model::unit_supersampling_from_factor(factor).value_or(
                oa::present::model::UnitSupersampling::off
            );
    };
    engine.set_frame_graph_seconds = [](void* context, uint32_t seconds) {
        frame_pacing::set_frame_history_seconds(runtime_of(context).frame_stats_.history, seconds);
    };
    engine.apply_vertical_sync = [](void* context) { runtime_of(context).apply_vertical_sync(); };
    engine.apply_hack_overrides = [](void* context) { runtime_of(context).apply_hack_overrides(); };
    engine.set_language_choice = [](void* context, std::string_view choice) {
        runtime_of(context).set_language_choice(choice);
    };
    engine.apply_graphics_packs =
        [](void* /*context*/, std::span<const std::string> off, bool shader_packages) {
            // The default view of the card binds only after its frame is built,
            // so the packs are bound again here, before the next one.
            set_graphics_packs_off(off);
            set_shader_packages(shader_packages);
            rebind_live_picture_replacements();
        };
    engine.apply_key_timings = [](void* context) { runtime_of(context).apply_key_timings(); };
    engine.mod_options_offered = [](void* context) {
        return runtime_of(context).ui_rules().options_dialog.enabled;
    };
    engine.mod_options = [](void* context, ModOptionsFacts& facts) {
        runtime_of(context).fill_mod_options(facts);
    };
    // The interface's fonts and the Library.
    engine.games = [](void* context) { return runtime_of(context).services_.games(); };
    engine.note_timing = [](void*, std::string_view phase, uint32_t began_ms) {
        oa::platform::log_files::note_timing_span(phase, began_ms);
    };
    engine.follow_language_fonts = [](void* context,
                                      oa::platform::text_font::FontStack* stack,
                                      std::optional<uint64_t>& generation) {
        return runtime_of(context).follow_language_fonts(stack, generation);
    };
    // The host is built once the player's folder is known. Building it here
    // would read that folder before it exists, and the layer is given the
    // pointer when the host is built.
    oa::ui::oa_layer::bind_library_services(engine, library_ ? &library_->screen : nullptr);
    engine.connection_badge = [](void* /*context*/, bool match_running, bool clock_held) {
        return mcp::connected_badge(match_running, clock_held);
    };
    // The interface's screens over a room.
    engine.forget_room_reads = [](void* context) {
        runtime_of(context).drop_host_mutator_fetch_cache();
    };
    engine.keep_setup_screens = [](void* context) {
        Runtime& runtime = runtime_of(context);
        runtime.keep_presence_card_screen();
        runtime.keep_more_maps_screen();
        runtime.keep_mutator_button_screen();
        runtime.keep_brain_seats_screen();
    };
    engine.keep_room_screens = [](void* context) {
        Runtime& runtime = runtime_of(context);
        runtime.keep_brain_room_screen();
        runtime.offer_differing_results_question();
        runtime.follow_mutator_room_chat();
        runtime.keep_get_map_screen();
    };
    // The mutator picker and the brain picker. The feeds are the runtime's
    // own until a check replaces them (set_mutator_picker_feed).
    engine.mutator_picker_feed = &mutator_picker_feed_;
    engine.brain_picker_feed = &brain_picker_feed_;
    engine.downloads = [](void* context) { return runtime_of(context).content_downloads().view(); };
    engine.mutator_list_hold = [](void* context) {
        return &runtime_of(context).mutator_list_hold();
    };
    engine.brain_list_hold = [](void* context) { return &runtime_of(context).brain_list_hold(); };
    return engine;
}

} // namespace oa::app
