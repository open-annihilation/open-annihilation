// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The headless checks of the Pause key, the menus' hold on the match clock
// and the team panels, over the navigation check's skirmish, and of a
// skirmish saved paused and loaded again.
#include "oa/app/battle_talk.hpp"
#include "oa/app/runtime.hpp"
#include "match_models.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/persist/save_sections.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/ui/frontend/savegame_dialogs.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/hud/share_panel.hpp"
#include "oa/ui/hud/team_panels.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {

namespace {

// Frames of a checked second of the match clock, and the clock time of each.
constexpr uint32_t kCheckFrameMs = 25;
constexpr uint32_t kCheckFramesPerSecond = 1000 / kCheckFrameMs;
// Map pixels right of the local commander the share check puts its kbot at.
constexpr int32_t kGiftSpread = 48;
// The metal the local player has when the share check opens SHARE.GUI.
constexpr float kGiftMetal = 300.0F;
// Cells of the sight grid the share check marks mapped by the local player alone.
constexpr std::size_t kMappedCells = 256;
// PlayerSetupInfo.state of a human player still in the game.
constexpr uint8_t kHumanPlaying = 1;
// PlayerSetupInfo.role bit of the player hosting the game.
constexpr uint8_t kHostRole = 0x01;

/// Records what the team panels tell the other players' machines.
struct ToldMachines {
    std::vector<std::string> log;
};

/// Hands the game a key's press and its release.
///
/// @param code the key
/// @param scancode its place on the keyboard
/// @param dispatch takes each event
template <typename Dispatch>
void press_and_release(SDL_Keycode code, SDL_Scancode scancode, const Dispatch& dispatch) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = code;
    event.key.scancode = scancode;
    dispatch(event);
    event.type = SDL_EVENT_KEY_UP;
    dispatch(event);
}

/// Returns a player's name.
///
/// @param player player record
/// @return Player.name up to its terminator or its size
std::string player_name(const oa::Player& player) {
    return {player.name, strnlen(player.name, sizeof player.name)};
}

} // namespace

void Runtime::check_pause_key() {
    const auto require = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("pause key check: " + what);
    };
    require(screen_ == Screen::match && match_ && !match_finished_, "needs a running match");
    require(!match_paused_, "a menu is open");
    auto& game = match_->state().game;
    namespace console = oa::ui::console;
    require((game.sim_run_flags & console::kSimRunPaused) == 0, "the skirmish starts paused");
    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        event.key.scancode = scancode;
        handle_sdl_event(event, running);
    };
    uint32_t clock_ms = 1000;
    // Game ticks a second of 25 ms frames runs, through the frame's gate and
    // the clock as idle_tick has them.
    const auto ticks_in_one_second = [&] {
        match_timing_.previous_clock =
            oa::base::game_loop::scaled_clock(clock_ms, match_clock_scale());
        match_timing_.remainder = 0.0F;
        const auto before = match_timing_.tick;
        for (uint32_t frame = 0; frame < kCheckFramesPerSecond; ++frame) {
            clock_ms += kCheckFrameMs;
            if (match_clock_steps())
                advance_match_clock(clock_ms);
        }
        return match_timing_.tick - before;
    };
    renderer::Surface frame;
    const auto band = match_layout_.top;
    const CanvasRect title{
        (match_layout_.width + match_layout_.left) / 2 - band,
        match_layout_.height / 2 - band / 2,
        2 * band,
        band
    };
    const auto title_pixels = [&] {
        render_match_surface();
        compose_match_frame(frame);
        return copy_rect(frame, title);
    };
    clear_local_selection();
    reset_match_command();
    pending_build_type_ = 0;
    apply_match_hud_for_selection();
    const auto panel = match_hud_panel_;

    // Pause sets the bit, opens nothing and holds the clock; the title shows.
    const auto unpaused = title_pixels();
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    require((game.sim_run_flags & console::kSimRunPaused) != 0, "Pause did not set the pause bit");
    require(!match_paused_ && match_hud_panel_ == panel, "Pause opened a menu");
    const auto paused_ticks = ticks_in_one_second();
    require(
        paused_ticks == 0, "the paused skirmish ran " + std::to_string(paused_ticks) + " ticks"
    );
    const auto title_changed = changed_pixels(unpaused, title_pixels());
    require(title_changed >= kTextMinPixels, "the paused title did not show");
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    require((game.sim_run_flags & console::kSimRunPaused) == 0, "Pause again kept the pause bit");
    const auto resumed_ticks = ticks_in_one_second();
    require(resumed_ticks > 0, "Pause again did not resume the skirmish");

    // Resume must release an explicit Pause, not only the menu's hold.
    // Canceling a surrender dialog must leave that explicit pause intact.
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    request_match_close();
    key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(
        !match_paused_ && (game.sim_run_flags & console::kSimRunPaused) != 0 &&
            ticks_in_one_second() == 0,
        "canceling surrender cleared the explicit pause"
    );
    key(SDLK_F2, SDL_SCANCODE_F2);
    require(match_paused_, "F2 did not open the menu over an explicit pause");
    activate_pause_gadget("OK");
    require(
        !match_paused_ && (game.sim_run_flags & console::kSimRunPaused) == 0 &&
            ticks_in_one_second() > 0,
        "Resume closed the menu but left the simulation paused"
    );
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    key(SDLK_F2, SDL_SCANCODE_F2);
    key(SDLK_F2, SDL_SCANCODE_F2);
    require(
        !match_paused_ && (game.sim_run_flags & console::kSimRunPaused) == 0 &&
            ticks_in_one_second() > 0,
        "F2 closed the menu but left the simulation paused"
    );
#if defined(__APPLE__)
    // A desktop Mac can reach the same pause control without a Pause key.
    const auto command_pause = [&] {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = SDLK_P;
        event.key.scancode = SDL_SCANCODE_P;
        event.key.mod = SDL_KMOD_GUI;
        event.key.down = true;
        dispatch_event(event, running);
    };
    command_pause();
    require(
        !match_paused_ && (game.sim_run_flags & console::kSimRunPaused) != 0 &&
            ticks_in_one_second() == 0,
        "Cmd+P did not pause the desktop match"
    );
    command_pause();
    require(
        !match_paused_ && (game.sim_run_flags & console::kSimRunPaused) == 0 &&
            ticks_in_one_second() > 0,
        "Cmd+P did not resume the desktop match"
    );
#endif

    // F2 opens the options menu, which holds a skirmish; Escape opens no menu.
    key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(!match_paused_, "Escape opened a menu");
    key(SDLK_F2, SDL_SCANCODE_F2);
    require(
        match_paused_ && match_hud_panel_ == oa::data::defs::gui_path("ARMOPT.GUI"),
        "F2 did not open ARMOPT.GUI"
    );
    require(
        !match_clock_steps() && ticks_in_one_second() == 0,
        "the options menu did not hold the skirmish"
    );
    // Pause works while the menu holds the skirmish, and a save made then
    // keeps it, though the held clock has not stepped since.
    const auto saved_paused = [&] {
        return (saved_match_timing().flags & console::kSimRunPaused) != 0;
    };
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    require(
        match_paused_ && (game.sim_run_flags & console::kSimRunPaused) != 0 && saved_paused(),
        "Pause inside ARMOPT.GUI is not what a save stores"
    );
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    require(!saved_paused(), "a save after Pause again inside ARMOPT.GUI stores the pause");
    key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(!match_paused_, "Escape did not close ARMOPT.GUI");

    // Outside a multiplayer game 'h' moves nothing, and Tab opens the game
    // menu, not the team menu.
    std::vector<float> stores;
    for (const auto& player : game.players) {
        const float metal = player.metal;
        const float energy = player.energy;
        stores.push_back(metal);
        stores.push_back(energy);
    }
    key(SDLK_H, SDL_SCANCODE_H);
    std::vector<float> after;
    for (const auto& player : game.players) {
        const float metal = player.metal;
        const float energy = player.energy;
        after.push_back(metal);
        after.push_back(energy);
    }
    require(stores == after, "'h' moved resources in a skirmish");
    require(
        !match_paused_ && !team_panel_open() && match_hud_panel_ == panel, "'h' opened a panel"
    );
    key(SDLK_TAB, SDL_SCANCODE_TAB);
    require(!team_panel_open(), "Tab opened the team menu in a skirmish");
    require(
        match_paused_ && match_hud_panel_ == oa::data::defs::gui_path("ARMOPT.GUI"),
        "Tab did not open ARMOPT.GUI in a skirmish"
    );
    key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(!match_paused_, "Escape did not close the ARMOPT.GUI that Tab opened");
    check_windows_over_battle();
    std::cout << "pause key check: " << resumed_ticks
              << " ticks a second, none while paused, paused title " << title_changed
              << " pixels, ARMOPT holds the skirmish and a save there keeps the Pause key's "
                 "bit, 'h' opens nothing and Tab ARMOPT\n";
}

void Runtime::check_windows_over_battle() {
    const auto require = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("battle windows check: " + what);
    };
    const auto& units = match_->world().slots;
    const auto own = std::find_if(units.begin(), units.end(), [this](const auto& slot) {
        return slot.unit_index != 0 && slot.unit != nullptr &&
               slot.owner_index == match_local_player_;
    });
    require(own != units.end(), "no local unit");
    const uint16_t commander = own->unit_index;
    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        press_and_release(code, scancode, [&](SDL_Event& event) {
            handle_sdl_event(event, running);
        });
    };
    auto& game = match_->state().game;
    const auto show = [&](uint16_t cursor) {
        game.cursor_unit_id = cursor;
        hovered_match_unit_ = cursor;
        render_match_surface();
        renderer::Surface frame;
        compose_match_frame(frame);
        return frame;
    };

    // F1's window lies over the paused title, as every panel does.
    update_pointer(static_cast<float>(match_layout_.width - 1), 1.0F);
    game.cursor_unit_id = commander;
    require(open_unit_info() && unit_info_panel_.has_value(), "F1's window did not open");
    const auto area = unit_info_area();
    require(area.has_value(), "F1's window shows nowhere");
    const CanvasRect window{area->x, area->y, area->width, area->height};
    const auto running_frame = show(0);
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    const auto paused_frame = show(0);
    write_ppm(fs::path("local/reports") / "native-unit-info-paused.ppm", paused_frame);
    const auto over =
        changed_pixels(copy_rect(running_frame, window), copy_rect(paused_frame, window));
    require(over == 0, "PAUSED shows over F1's window at " + std::to_string(over) + " pixels");
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);

    // The rows F1 adds are lit; the labels the panel's file names are not.
    const auto& panel = *unit_info_panel_;
    const auto brightest_red = [&](const oa::ui::gui_layout::CommonFields& label) {
        int light = 0;
        for (int y = std::max<int>(0, label.y); y < label.y + label.height; ++y)
            for (int x = std::max<int>(0, label.x); x < label.x + label.width; ++x) {
                const auto at = (static_cast<std::size_t>(y) * panel.frame.width +
                                 static_cast<std::size_t>(x)) *
                                3U;
                if (at + 2 < panel.frame.rgb.size())
                    light = std::max<int>(light, panel.frame.rgb[at]);
            }
        return light;
    };
    std::size_t rows = 0;
    int first_row = panel.root.height;
    int last_row = 0;
    int row_x = 0;
    for (const auto& gadget : panel.screen->layout.gadgets) {
        const auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields);
        if (label == nullptr || !gadget.common.name.empty() ||
            label->text.find_first_not_of(" \r\n") == std::string::npos)
            continue;
        ++rows;
        first_row = std::min<int>(first_row, gadget.common.y - panel.root.y);
        last_row = std::max<int>(last_row, gadget.common.y - panel.root.y);
        row_x = std::max<int>(row_x, gadget.common.x - panel.root.x + 1);
        require(
            brightest_red(gadget.common) == 255,
            "F1's row \"" + label->text + "\" is not lit: the red of its brightest pixel is " +
                std::to_string(brightest_red(gadget.common)) + " of 255"
        );
    }
    require(rows > 0, "F1's window has no rows of its own");

    // With the pointer on a control of the window the bottom bar is empty.
    const auto bar = oa::ui::display_layout::source_panel_to_canvas(
        match_layout_, 130, oa::ui::display_layout::kSourceBottomBarY, 500, 30
    );
    const CanvasRect foot{bar.x, bar.y, bar.width, bar.height};
    const auto empty_bar = copy_rect(show(0), foot);
    require(
        changed_pixels(empty_bar, copy_rect(show(commander), foot)) >= kTextMinPixels,
        "the bottom bar does not show the unit under the pointer"
    );
    // No gap is left between one row and the next.
    for (int y = first_row; y <= last_row; ++y) {
        update_pointer(
            static_cast<float>(area->x + row_x * area->width / panel.root.width),
            static_cast<float>(area->y + y * area->height / panel.root.height)
        );
        require(
            changed_pixels(empty_bar, copy_rect(show(commander), foot)) == 0,
            "the bottom bar shows a unit while the pointer is " + std::to_string(y) +
                " pixels down F1's window, among its rows"
        );
    }
    const oa::ui::gui_layout::CommonFields* done = nullptr;
    for (const auto& gadget : panel.screen->layout.gadgets)
        if (std::holds_alternative<oa::ui::gui_layout::ButtonFields>(gadget.fields))
            done = &gadget.common;
    require(done != nullptr, "F1's window has no button");
    update_pointer(
        static_cast<float>(
            area->x + (done->x - panel.root.x + done->width / 2) * area->width / panel.root.width
        ),
        static_cast<float>(
            area->y + (done->y - panel.root.y + done->height / 2) * area->height / panel.root.height
        )
    );
    require(
        changed_pixels(empty_bar, copy_rect(show(commander), foot)) == 0,
        "the bottom bar shows a unit while the pointer is on F1's button"
    );
    close_unit_info();
    update_pointer(static_cast<float>(match_layout_.width - 1), 1.0F);

    // A dialog opened by a press on the in-game menu leaves the menu below as
    // it was, its frame too. The button pressed has the frame once the dialog
    // is gone.
    show_match_pause_menu();
    const auto button = [&](std::string_view name) {
        for (std::size_t i = 1; i < match_hud_->layout.gadgets.size(); ++i)
            if (match_hud_->layout.gadgets[i].common.name == name)
                return i;
        throw std::runtime_error("battle windows check: no button " + std::string(name));
    };
    const auto menu_root = match_hud_->layout.gadgets.front().common;
    const CanvasRect menu{menu_root.x, menu_root.y, menu_root.width, menu_root.height};
    const auto menu_now = [&] {
        render_match_surface();
        return copy_rect(match_hud_cpu_, menu);
    };
    const auto framed = [&](std::string_view name) {
        return match_hud_focus_ == static_cast<int32_t>(button(name));
    };
    const auto before_settings = menu_now();
    activate_match_hud(button("MISSION"));
    require(match_panel_under_.has_value(), "Settings opened over nothing");
    require(
        changed_pixels(before_settings, match_panel_under_->pixels.rgb) == 0,
        "the frame moved on the menu below Settings"
    );
    activate_pause_gadget("OK");
    require(framed("MISSION"), "the menu's frame is not on Settings after it closed");
    const auto before_help = menu_now();
    require(changed_pixels(before_settings, before_help) != 0, "Settings shows no frame");
    activate_match_hud(button("HELP"));
    require(
        oa::ui::frontend_dialogs::dialog_kind() == oa::ui::frontend_dialogs::DialogKind::help,
        "Help did not open"
    );
    require(changed_pixels(before_help, menu_now()) == 0, "the frame moved on the menu below Help");
    auto context = screen_context();
    require(
        oa::ui::frontend_dialogs::dialog_click(&context, "OK") &&
            oa::ui::frontend_dialogs::dialog_count() == 0,
        "OK did not close Help"
    );
    require(
        framed("HELP") && changed_pixels(before_help, menu_now()) != 0,
        "the menu's frame is not on Help after it closed"
    );
    resume_match_pause();

    // A unit that has just died leaves its name over an empty bar. It is
    // another player's: the words of an own unit's order would go with it.
    uint8_t other = 0;
    while (other < OA_PLAYER_COUNT &&
           (other == match_local_player_ || game.players[other].in_use == 0))
        ++other;
    require(other < OA_PLAYER_COUNT, "no other player");
    const auto kbot = oa::sim::unit_spawn::find_type_index(
        spawn_type_names_, match_side_prefix() == "cor" ? "CORAK" : "ARMPW"
    );
    require(kbot != 0, "the side's kbot is missing");
    const auto& beside = *match_->world().slots[commander].unit;
    oa::sim::unit_spawn::Request request;
    for (std::size_t axis = 0; axis < request.position.size(); ++axis)
        request.position[axis] = static_cast<uint32_t>(beside.position[axis]);
    request.position[0] += static_cast<uint32_t>(kGiftSpread) << 16;
    request.state = kGroundOccupancyState;
    request.finished = true;
    request.type = kbot;
    request.player = other;
    const auto* created = match_->create(request);
    require(created != nullptr && created->unit != nullptr, "could not add a kbot to kill");
    const auto doomed = created->unit_index;
    auto& record = match_->world().slots[doomed].record;
    const auto alive = copy_rect(show(doomed), foot);
    // What a killing hit leaves until the unit's own turn comes.
    record.health = 0;
    record.damage_kind = static_cast<uint8_t>(oa::sim::match_runtime::DeathKind::weapon);
    record.flags |= OA_UNIT_FLAG_DEATH_PENDING;
    const auto dying = copy_rect(show(doomed), foot);
    require(changed_pixels(alive, dying) != 0, "a unit without health keeps its bar");
    int ticks = 0;
    while (record.type_index != 0 && ticks < 300) {
        std::ignore = show(doomed);
        step_match_simulation();
        ++ticks;
    }
    require(record.type_index == 0, "a unit without health did not leave");
    const auto left_behind = copy_rect(show(0), foot);
    require(
        changed_pixels(dying, left_behind) == 0,
        "a unit that died after " + std::to_string(ticks) +
            " ticks did not leave its name over an empty bar"
    );
    step_match_simulation();
    require(
        changed_pixels(copy_rect(show(0), foot), left_behind) != 0,
        "a dead unit's name stays in the bottom bar"
    );
    std::cout << "battle windows check: F1's window over PAUSED, " << rows
              << " lit rows, an empty bar under its button and after a death " << ticks
              << " ticks on\n";
}

void Runtime::check_paused_save() {
    const auto require = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("paused save check: " + what);
    };
    namespace console = oa::ui::console;
    exercise_click(menu::resource_name(menu::Button::single_player));
    exercise_click(entry::resource_name(entry::Button::skirmish));
    skirmish_settings_.map_name = "Canal Crossing";
    state_.player_count = 3;
    require(
        select_map(skirmish_settings_.map_name) != 0 && map_player_capacity() >= 3,
        "Canal Crossing needs three starts"
    );
    skirmish_settings_.slot_count = 4;
    auto& seats = skirmish_settings_.slots;
    seats = {};
    seats[0] = {1, 1, 3, 1500, 3000, 7};
    seats[1] = {2, 0, 5, 2000, 3500, 6};
    seats[2] = {2, 0, 3, 2500, 4000, 5};
    seats[3] = {0, 1, 5, 1000, 1000, 3};
    exercise_click(skirmish::resource_name(skirmish::Button::start));
    require(screen_ == Screen::match && match_, "Start did not enter Canal Crossing");
    require(!match_paused_ && !match_finished_, "needs a running skirmish");
    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        event.key.scancode = scancode;
        handle_sdl_event(event, running);
    };
    uint32_t clock_ms = 1000;
    // Game ticks a second of 25 ms frames runs, through the frame's gate and
    // the clock as idle_tick has them.
    const auto ticks_in_one_second = [&] {
        match_timing_.previous_clock =
            oa::base::game_loop::scaled_clock(clock_ms, match_clock_scale());
        match_timing_.remainder = 0.0F;
        const auto before = match_timing_.tick;
        for (uint32_t frame = 0; frame < kCheckFramesPerSecond; ++frame) {
            clock_ms += kCheckFrameMs;
            if (match_clock_steps())
                advance_match_clock(clock_ms);
        }
        return match_timing_.tick - before;
    };
    const auto pause_bit = [&] {
        return (match_->state().game.sim_run_flags & console::kSimRunPaused) != 0;
    };
    require(ticks_in_one_second() > 0, "the skirmish does not run");

    // Paused with the Pause key, then saved from the in-game menu, which
    // writes the pause bit into the save.
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    require(pause_bit(), "Pause did not set the pause bit");
    key(SDLK_F2, SDL_SCANCODE_F2);
    require(match_paused_, "F2 did not open the in-game menu");
    require(
        (saved_match_timing().flags & console::kSimRunPaused) != 0,
        "a save made while paused does not store the pause"
    );
    const fs::path save = "paused.sav";
    if (!save_match_game(
            save,
            oa::data::persist::command_line_description,
            oa::data::persist::command_line_game_id
        ))
        require(false, "could not save: " + status_);
    const auto saved_tick = match_timing_.tick;

    // Loaded from the command line, the game runs whatever the save holds.
    if (!load_saved_game(save) || !match_)
        require(false, "could not load the save: " + status_);
    require(match_timing_.tick == saved_tick, "the load did not restore the saved tick");
    require(!match_paused_, "the loaded game opened a menu");
    require(
        !pause_bit() && (match_timing_.flags & console::kSimRunPaused) == 0,
        "the loaded game kept the pause bit"
    );
    const auto loaded_ticks = ticks_in_one_second();
    require(loaded_ticks > 0, "the loaded game ran " + std::to_string(loaded_ticks) + " ticks");

    // Saving from the menu holds the game even without the Pause key.
    // Loading that file from the dialog keeps the pause.
    const auto held_until_pause = [&](const std::string& what) {
        require(!match_paused_, what + " opened a menu");
        require(
            pause_bit() && (match_timing_.flags & console::kSimRunPaused) != 0,
            what + " does not stand paused"
        );
        const auto held_at = match_timing_.tick;
        require(ticks_in_one_second() == 0, what + " runs before Pause is pressed");
        key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
        require(!pause_bit(), "Pause did not let " + what + " go");
        require(
            ticks_in_one_second() > 0 && match_timing_.tick > held_at,
            what + " does not run after Pause"
        );
    };
    const std::string dialog_path = "SAVEGAME\\running.sav";
    const fs::path running_save = game_file_path(dialog_path, ui::frontend::SavePathUse::write);
    std::error_code folder_error;
    fs::create_directories(running_save.parent_path(), folder_error);
    key(SDLK_F2, SDL_SCANCODE_F2);
    require(match_paused_ && !pause_bit(), "the running game did not open its menu");
    if (!save_dialog_game(dialog_path, "running"))
        require(false, "could not save from the menu: " + status_);
    require(!pause_bit(), "saving set the live battle's pause bit");
    if (!start_saved_game(dialog_path) || !match_)
        require(false, "could not load the save from the dialog: " + status_);
    // A save holds no storage: the resource bar shows no figures until the
    // economy has settled once.
    const auto drawn = [&] {
        renderer::Surface frame;
        render_match_surface();
        compose_match_frame(frame);
        return frame.rgb;
    };
    const auto empty_bar = drawn();
    require(empty_bar == drawn(), "the bar of the loaded game moves before its figures are true");
    const auto waiting = std::exchange(loaded_economy_, std::nullopt);
    require(empty_bar != drawn(), "the bar of the loaded game shows figures before they are true");
    loaded_economy_ = waiting;
    held_until_pause("the game loaded from the dialog");
    require(!resource_bar_waits(match_view_player()), "the bar of the loaded game stays empty");

    // Pause holds the loaded game and Pause again lets it go.
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    require(pause_bit(), "Pause did not pause the loaded game");
    const auto paused_ticks = ticks_in_one_second();
    require(
        paused_ticks == 0, "the paused loaded game ran " + std::to_string(paused_ticks) + " ticks"
    );
    key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
    require(!pause_bit(), "Pause again kept the pause bit");
    const auto resumed_ticks = ticks_in_one_second();
    require(resumed_ticks > 0, "Pause again did not resume the loaded game");

    // F2 holds it with the in-game menu and F2 again lets it go.
    key(SDLK_F2, SDL_SCANCODE_F2);
    require(match_paused_ && ticks_in_one_second() == 0, "the in-game menu did not hold the game");
    key(SDLK_F2, SDL_SCANCODE_F2);
    require(
        !match_paused_ && ticks_in_one_second() > 0, "closing the menu did not resume the game"
    );
    std::cout << "paused save check: saved paused at tick " << saved_tick << ", loaded running "
              << loaded_ticks << " ticks a second, none while paused again, " << resumed_ticks
              << " after Pause again, and the in-game menu holds it and lets it go\n";

    const auto check_seat = [&](std::size_t index,
                                uint8_t status,
                                uint8_t side,
                                uint8_t color,
                                float metal,
                                float energy,
                                std::array<uint8_t, OA_PLAYER_COUNT> allies) {
        const auto& world = match_->state();
        const auto& player = world.game.players[index];
        const auto& info = world.player_info[index];
        const auto seat = "seat " + std::to_string(index);
        require(player.status == status, seat + " has the wrong controller");
        require(info.side == side && info.color == color, seat + " has the wrong side or colour");
        require(player.metal == metal && player.energy == energy, seat + " has the wrong stores");
        require(
            player.team == 5 && std::equal(allies.begin(), allies.end(), player.alliance),
            seat + " has the wrong team or allies"
        );
    };
    const auto check_saved_seats = [&] {
        check_seat(0, 1, 1, 7, 1500, 3000, {1, 0, 1});
        check_seat(1, 2, 0, 6, 2000, 3500, {0, 1, 0});
        check_seat(2, 2, 0, 5, 2500, 4000, {1, 0, 1});
    };
    const auto restart = [&](std::string_view metal, std::string_view energy) {
        show_match_pause_menu();
        activate_pause_gadget("MISSION");
        const auto shows = [&](std::string_view name, std::string_view amount) {
            const auto& rows = match_hud_->layout.gadgets;
            using Label = oa::ui::gui_layout::LabelFields;
            for (std::size_t i = 1; i < rows.size(); ++i) {
                const auto* label = std::get_if<Label>(&rows[i - 1].fields);
                const auto* value = std::get_if<Label>(&rows[i].fields);
                if (label && label->text == name && value && value->text == amount)
                    return true;
            }
            return false;
        };
        const bool amounts_shown =
            match_hud_ && shows("Starting Metal:", metal) && shows("Starting Energy:", energy);
        activate_pause_gadget("OK");
        activate_pause_gadget("EXIT");
        activate_pause_gadget("RESTART");
        activate_pause_gadget("RESTART");
        require(
            screen_ == Screen::match && match_ && selected_map_name_runtime_ == "Canal Crossing" &&
                match_timing_.tick == 0,
            "Restart did not begin a fresh battle on the saved map"
        );
        for (std::size_t i = 3; i < OA_PLAYER_COUNT; ++i)
            require(match_->state().game.players[i].status == 0, "Restart added a player");
        require(
            pause_bit() && (match_timing_.flags & console::kSimRunPaused) != 0 && !match_paused_,
            "the skirmish started again does not stand paused"
        );
        require(ticks_in_one_second() == 0, "the skirmish started again runs at once");
        key(SDLK_PAUSE, SDL_SCANCODE_PAUSE);
        require(!pause_bit(), "Pause did not let the skirmish started again go");
        return amounts_shown;
    };
    const bool first_settings = restart("1500", "3000");
    check_saved_seats();
    require(first_settings, "wrong starting amounts in Settings");

    // The same save with different skirmish preferences. Seat 2 is now open
    // in setup and seat 3 is a computer, but the save still seats 0, 1 and 2.
    leave_match();
    load(Screen::main_menu);
    release_player_skirmish_settings();
    skirmish_settings_.map_name = "Greenhaven";
    seats[0] = {1, 0, 5, 4500, 5000, 0};
    seats[1] = {2, 1, 2, 5500, 6000, 1};
    seats[2] = {0, 1, 2, 6500, 7000, 2};
    seats[3] = {2, 1, 5, 1000, 1000, 3};
    require(load_saved_game(save) && match_, "could not reload the skirmish");
    check_saved_seats();
    const bool second_settings = restart("4500", "5000");
    check_seat(0, 1, 0, 0, 4500, 5000, {1, 0, 0});
    check_seat(1, 2, 1, 1, 5500, 6000, {0, 1, 1});
    check_seat(2, 2, 1, 2, 6500, 7000, {0, 1, 1});
    require(second_settings, "Settings used the saved stores");
    std::cout << "paused save check: Restart on Canal Crossing keeps seats 0, 1 and 2; "
                 "allies 0 and 2 then 1 and 2, Settings 1500/3000 then 4500/5000\n";

    const auto start_map = [&](const std::string& name) {
        leave_match();
        load(Screen::main_menu);
        release_player_skirmish_settings();
        exercise_click(menu::resource_name(menu::Button::single_player));
        exercise_click(entry::resource_name(entry::Button::skirmish));
        skirmish_settings_.map_name = name;
        require(select_map(name) != 0, name + " is missing");
        exercise_click(skirmish::resource_name(skirmish::Button::start));
        require(screen_ == Screen::match && match_, "Start did not enter " + name);
    };

    // A save made outside the menu can have a running clock. The first
    // frame catches up before the station's picture is kept for later draws.
    start_map("Coast To Coast");
    const auto sonar = place_check_unit("ARMSONAR", match_local_player_, 800, 1010);
    center_camera_on_unit(sonar);
    for (int tick = 0; tick < 10; ++tick)
        step_match_simulation();
    match_timing_.previous_clock = 0;
    match_timing_.actual_rate = match_timing_.requested_rate = 10;
    if (!save_match_game(
            running_save,
            oa::data::persist::command_line_description,
            oa::data::persist::command_line_game_id
        ) ||
        !start_saved_game(dialog_path) || !match_)
        require(false, "could not save and load Coast To Coast: " + status_);
    const auto& station = match_models().units.at(sonar).state;
    require(
        !pause_bit() && match_timing_.tick == 15 && station.cache.has_image &&
            station.pieces.at(0).rotation.xz == 5096,
        "the running save drew ARMSONAR at tick " + std::to_string(match_timing_.tick) +
            " instead of tick 15 at angle 5096"
    );
    require(ticks_in_one_second() > 0, "the running save stopped after its first frame");
    std::cout << "paused save check: a running save at tick 10 draws ARMSONAR at tick 15 "
                 "at angle 5096\n";

    // Moving trees stand on Aqua Verdigris. A loaded battle starts them from
    // their first frames, whatever tick it was saved at.
    start_map("Aqua Verdigris");
    for (int tick = 0; tick < 10; ++tick)
        step_match_simulation();
    if (!save_match_game(
            save,
            oa::data::persist::command_line_description,
            oa::data::persist::command_line_game_id
        ) ||
        !load_saved_game(save) || !match_)
        require(false, "could not save and load Aqua Verdigris: " + status_);
    const auto check_tree = [&](uint32_t tick, uint16_t frame) {
        render_match_surface();
        const auto& world = match_->state();
        for (const auto& feature : match_gaf_features_) {
            if (feature.feature_index >= world.feature_def_count)
                continue;
            const auto& def = world.feature_defs[feature.feature_index];
            if (std::strncmp(def.name, "AcidPlant01", sizeof def.name) != 0)
                continue;
            const auto& tree = match_gaf_anims_.at(feature.anim);
            require(
                match_timing_.tick == tick && tree.frame == frame && tree.remaining == 4,
                "AcidPlant01 at tick " + std::to_string(match_timing_.tick) + " shows frame " +
                    std::to_string(tree.frame) + " with " + std::to_string(tree.remaining) +
                    " ticks left"
            );
            return;
        }
        require(false, "Aqua Verdigris has no AcidPlant01");
    };
    check_tree(10, 0);
    for (int tick = 0; tick < 12; ++tick)
        step_match_simulation();
    check_tree(22, 3);
    std::cout << "paused save check: AcidPlant01 starts on frame 0 at tick 10 and reaches "
                 "frame 3 at tick 22\n";
}

void Runtime::check_team_panels() {
    const auto require = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("team panel check: " + what);
    };
    require(
        screen_ == Screen::match && match_ && !match_finished_ && !match_paused_,
        "needs a running match with no menu open"
    );
    auto& world = match_->state();
    auto& game = world.game;
    namespace console = oa::ui::console;
    const uint8_t local = game.local_player_index;
    require(local < OA_PLAYER_COUNT, "no local player");
    uint8_t computer = OA_PLAYER_COUNT;
    for (uint8_t index = 0; index < OA_PLAYER_COUNT; ++index)
        if (index != local && game.players[index].in_use != 0 &&
            game.players[index].status == OA_PLAYER_STATUS_COMPUTER) {
            computer = index;
            break;
        }
    require(computer != OA_PLAYER_COUNT, "the skirmish has no computer player");
    oa::Player& me = game.players[local];
    oa::Player& other = game.players[computer];
    auto* my_info = oa::world_player_info(&world, &me);
    auto* other_info = oa::world_player_info(&world, &other);
    require(my_info != nullptr && other_info != nullptr, "the players have no setup blocks");

    // What the check changes, put back at its end.
    const Extension saved_extension = extension_;
    const oa::ui::hud::TeamPanelHost saved_host = team_panel_host_;
    const oa::Player saved_me = me;
    const oa::Player saved_other = other;
    const PlayerSetupInfo saved_my_info = *my_info;
    const PlayerSetupInfo saved_other_info = *other_info;
    const auto saved_mapped = match_->sight().player_bits;
    const auto restore = [&] {
        if (match_paused_ && !match_finished_)
            resume_match_pause();
        extension_ = saved_extension;
        team_panel_host_ = saved_host;
        std::memcpy(me.alliance, saved_me.alliance, sizeof me.alliance);
        std::memcpy(me.allied_by, saved_me.allied_by, sizeof me.allied_by);
        std::memcpy(other.alliance, saved_other.alliance, sizeof other.alliance);
        std::memcpy(other.allied_by, saved_other.allied_by, sizeof other.allied_by);
        me.metal = saved_me.metal;
        me.team = saved_me.team;
        other.team = saved_other.team;
        other.status = saved_other.status;
        *my_info = saved_my_info;
        *other_info = saved_other_info;
        match_->follow_player_alliances(local);
        match_->follow_player_alliances(computer);
        match_->sight_mutable().player_bits = saved_mapped;
        game.sim_run_flags = static_cast<uint16_t>(game.sim_run_flags & ~console::kSimRunPaused);
    };

    ToldMachines told;
    team_panel_host_ = {};
    team_panel_host_.context = &told;
    team_panel_host_.alliance_changed = [](
                                            void* context, uint8_t from, uint8_t to, uint8_t allied
                                        ) {
        static_cast<ToldMachines*>(context)->log.push_back(
            "ally " + std::to_string(from) + ">" + std::to_string(to) + "=" + std::to_string(allied)
        );
    };
    team_panel_host_.setup_changed = [](void* context) {
        static_cast<ToldMachines*>(context)->log.emplace_back("setup");
    };
    team_panel_host_.remove_player = [](void* context, uint8_t player, uint8_t reason) {
        static_cast<ToldMachines*>(context)->log.push_back(
            "remove " + std::to_string(player) + " " + std::to_string(reason)
        );
    };
    team_panel_host_.game_changed = [](void* context) {
        static_cast<ToldMachines*>(context)->log.emplace_back("game");
    };
    team_panel_host_.resources_given =
        [](void* context, uint8_t from, uint8_t to, bool metal, float amount) {
            static_cast<ToldMachines*>(context)->log.push_back(
                std::string(metal ? "metal " : "energy ") + std::to_string(from) + ">" +
                std::to_string(to) + " " + std::to_string(static_cast<int>(amount))
            );
        };
    team_panel_host_.sight_shared = [](void* context, uint8_t from, uint8_t to) {
        static_cast<ToldMachines*>(context)->log.push_back(
            "sight " + std::to_string(from) + ">" + std::to_string(to)
        );
    };
    // The skirmish is taken as a multiplayer match shared with other machines.
    extension_.state = [](void*, const Runtime&) -> uint32_t {
        return extension_state::multiplayer | extension_state::shared_match;
    };

    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        press_and_release(code, scancode, [&](SDL_Event& event) {
            handle_sdl_event(event, running);
        });
    };
    // Clicks a control of the panel loaded as the match HUD where the pointer
    // would: `dx` and `dy` source pixels into it, or its centre for -1.
    const auto click = [&](std::string_view name, int dx = -1, int dy = -1) {
        require(match_hud_.has_value(), "no panel is loaded for " + std::string(name));
        const auto& gadgets = match_hud_->layout.gadgets;
        std::size_t index = 0;
        for (std::size_t i = 1; i < gadgets.size(); ++i)
            if (gadgets[i].common.name == name && gadgets[i].common.active != 0) {
                index = i;
                break;
            }
        require(index != 0, std::string(name) + " does not show on " + match_hud_panel_);
        const auto& common = gadgets[index].common;
        const int x = common.x + (dx < 0 ? common.width / 2 : dx);
        const int y = common.y + (dy < 0 ? common.height / 2 : dy);
        const auto at = oa::ui::display_layout::source_to_canvas(match_layout_, x, y);
        update_pointer(static_cast<float>(at.x), static_cast<float>(at.y));
        require(hovered_ == index, "the pointer over " + std::string(name) + " is not over it");
        activate_match_hud(index);
    };
    const auto shows = [&](std::string_view name) {
        if (!match_hud_)
            return false;
        for (const auto& gadget : match_hud_->layout.gadgets)
            if (gadget.common.name == name)
                return gadget.common.active != 0;
        return false;
    };
    const auto text_of = [&](std::string_view name) -> std::string {
        if (!match_hud_)
            return {};
        for (const auto& gadget : match_hud_->layout.gadgets) {
            if (gadget.common.name != name)
                continue;
            if (const auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields))
                return label->text;
            if (const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields))
                return button->text;
        }
        return {};
    };
    uint32_t clock_ms = 1000;
    const auto ticks_in_one_second = [&] {
        match_timing_.previous_clock =
            oa::base::game_loop::scaled_clock(clock_ms, match_clock_scale());
        match_timing_.remainder = 0.0F;
        const auto before = match_timing_.tick;
        for (uint32_t frame = 0; frame < kCheckFramesPerSecond; ++frame) {
            clock_ms += kCheckFrameMs;
            if (match_clock_steps())
                advance_match_clock(clock_ms);
        }
        return match_timing_.tick - before;
    };
    renderer::Surface frame;
    const auto band = match_layout_.top;
    const CanvasRect title{
        (match_layout_.width + match_layout_.left) / 2 - band,
        match_layout_.height / 2 - band / 2,
        2 * band,
        band
    };
    const auto title_pixels = [&] {
        render_match_surface();
        compose_match_frame(frame);
        return copy_rect(frame, title);
    };
    // The panels' frames go to the reports the navigation check writes.
    const auto snapshot = [&](const char* name) {
        render_match_surface();
        compose_match_frame(frame);
        write_ppm(fs::path("local/reports") / name, frame);
    };
    // The HUD layer as drawn now, and the match HUD panel's root on it.
    const auto hud_now = [&] {
        render_match_surface();
        return match_hud_cpu_;
    };
    const auto hud_root = [&] {
        require(match_hud_ && !match_hud_->layout.gadgets.empty(), "no panel is loaded");
        const auto& root = match_hud_->layout.gadgets.front().common;
        return oa::ui::display_layout::Rect{root.x, root.y, root.width, root.height};
    };
    // The pixels of `area` where the HUD layer drawn now differs from
    // `before`, darkened as the panel loader darkens the panel below a panel
    // it opens with shade_below when `darkened` says so; nothing darkens to
    // itself throughout.
    const auto differing_from =
        [&](renderer::Surface before, const oa::ui::display_layout::Rect& area, bool darkened) {
            if (darkened) {
                const auto undarkened = before;
                renderer::shade_panel_below(
                    before,
                    area.x,
                    area.y,
                    area.width,
                    area.height,
                    match_palette_,
                    display_.context.shade_table
                );
                require(
                    changed_pixels(
                        copy_rect(undarkened, {area.x, area.y, area.width, area.height}),
                        copy_rect(before, {area.x, area.y, area.width, area.height})
                    ) != 0,
                    "the shade table darkens nothing under " + match_hud_panel_
                );
            }
            const auto now = hud_now();
            return changed_pixels(
                copy_rect(before, {area.x, area.y, area.width, area.height}),
                copy_rect(now, {area.x, area.y, area.width, area.height})
            );
        };

    try {
        clear_local_selection();
        reset_match_command();
        pending_build_type_ = 0;
        apply_match_hud_for_selection();

        // The options menu of a shared match holds nothing and shows no
        // paused title.
        auto before = title_pixels();
        key(SDLK_F2, SDL_SCANCODE_F2);
        require(
            match_paused_ && match_hud_panel_ == oa::data::defs::gui_path("ARMOPT.GUI"),
            "F2 did not open ARMOPT.GUI"
        );
        // The menu opened over the running game, as it shows in the side column.
        const auto menu_root = hud_root();
        const auto menu_over_game = hud_now();
        const auto menu_title = changed_pixels(before, title_pixels());
        require(
            menu_title < kTextMinPixels,
            "the options menu of a shared match showed the paused title"
        );
        const auto menu_ticks = ticks_in_one_second();
        require(match_clock_steps() && menu_ticks > 0, "the options menu held a shared match");
        // The preferences it opens stay on the match screen, PREFS.GUI in
        // the side column, and the match goes on beneath them and beneath a
        // tab's sub-panel. Escape takes them back to the menu.
        click("PREFS");
        require(
            screen_ == Screen::match && match_paused_ &&
                match_hud_panel_ == oa::data::defs::gui_path("PREFS.GUI"),
            "PREFS did not open PREFS.GUI over the match"
        );
        const auto preference_ticks = ticks_in_one_second();
        require(
            match_running() && match_clock_steps() && preference_ticks > 0,
            "the preferences held a shared match"
        );
        click("SOUND");
        require(shows("FXVOL"), "SOUND did not open SOUNDSRT.GUI");
        require(ticks_in_one_second() > 0, "the preferences' SOUND held a shared match");
        // A speed another machine sets while they are open stays: a click
        // that sets no speed writes none.
        const auto opened_requested = game.requested_speed;
        const auto opened_current = game.current_speed;
        const auto opened_rates =
            std::pair{match_timing_.requested_rate, match_timing_.actual_rate};
        const auto opened_preferences = preferences_;
        const auto other_speed = static_cast<uint16_t>(opened_requested == 15 ? 14 : 15);
        game.requested_speed = other_speed;
        game.current_speed = other_speed;
        click("SOUND");
        require(
            game.requested_speed == other_speed && game.current_speed == other_speed &&
                preferences_.current_game_speed == other_speed,
            "a click in the preferences put back the speed they opened with"
        );
        key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
        require(
            game.requested_speed == other_speed,
            "leaving the preferences put back the speed they opened with"
        );
        game.requested_speed = opened_requested;
        game.current_speed = opened_current;
        match_timing_.requested_rate = opened_rates.first;
        match_timing_.actual_rate = opened_rates.second;
        preferences_.game_speed = opened_preferences.game_speed;
        preferences_.current_game_speed = opened_preferences.current_game_speed;
        flush_preferences();
        require(
            screen_ == Screen::match && match_paused_ &&
                match_hud_panel_ == oa::data::defs::gui_path("ARMOPT.GUI"),
            "leaving the preferences did not return to ARMOPT.GUI"
        );
        key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
        require(!match_paused_, "Escape did not close ARMOPT.GUI");

        // A pause another machine sets holds the clock and shows the title.
        before = title_pixels();
        game.sim_run_flags = static_cast<uint16_t>(game.sim_run_flags | console::kSimRunPaused);
        require(
            match_clock_steps() && ticks_in_one_second() == 0,
            "a pause set elsewhere did not hold the clock"
        );
        const auto pause_title = changed_pixels(before, title_pixels());
        require(pause_title >= kTextMinPixels, "a pause set elsewhere showed no paused title");
        key(SDLK_F2, SDL_SCANCODE_F2);
        key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
        require(
            !match_paused_ && (game.sim_run_flags & console::kSimRunPaused) != 0 &&
                ticks_in_one_second() == 0,
            "closing the shared game's menu cleared its synchronized pause"
        );
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
        require(
            !match_paused_ && (game.sim_run_flags & console::kSimRunPaused) != 0 &&
                ticks_in_one_second() == 0,
            "closing the team menu cleared the synchronized pause"
        );
        game.sim_run_flags = static_cast<uint16_t>(game.sim_run_flags & ~console::kSimRunPaused);
        require(ticks_in_one_second() > 0, "the match did not resume when the pause bit cleared");

        // Tab opens the tab menu over the running match; ALLIES and SHARE
        // show, CONTROL only for the host. The side column's panel, a local
        // unit's, stays under it, darkened.
        for (const auto& slot : match_->world().slots)
            if (slot.unit_index != 0 && slot.unit != nullptr && slot.owner_index == local) {
                adopt_selection(slot.unit_index);
                break;
            }
        require(selected_match_unit_ != 0, "no local unit to select");
        apply_match_hud_for_selection();
        const auto side_root = hud_root();
        const auto side_panel = hud_now();
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("TABMENU.GUI"),
            "Tab did not open TABMENU.GUI"
        );
        require(
            differing_from(side_panel, side_root, true) == 0,
            "the side column's panel is not darkened under the tab menu"
        );
        require(
            shows("ALLIES") && shows("SHARE") && !shows("CONTROL"),
            "the tab menu's buttons are wrong"
        );
        snapshot("native-team-tabmenu.ppm");
        require(ticks_in_one_second() > 0, "the tab menu held the match");
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        require(!team_panel_open() && !match_paused_, "Tab did not close the tab menu");

        // Over a match played on this machine alone, as a skirmish under
        // teams.alliance-menu-all-game-types, the tab menu holds nothing and
        // shows no paused title: 3.1c holds such a game only for its in-game
        // menu.
        extension_.state = [](void*, const Runtime&) -> uint32_t {
            return extension_state::multiplayer;
        };
        const auto alone_title = title_pixels();
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("TABMENU.GUI"),
            "Tab did not open TABMENU.GUI over a match played alone"
        );
        require(
            changed_pixels(alone_title, title_pixels()) == 0,
            "the tab menu showed the paused title over a match played alone"
        );
        require(ticks_in_one_second() > 0, "the tab menu held a match played alone");
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        require(!team_panel_open() && !match_paused_, "Tab did not close the tab menu");
        extension_.state = [](void*, const Runtime&) -> uint32_t {
            return extension_state::multiplayer | extension_state::shared_match;
        };

        // The tab menu's OPTIONS opens the in-game menu over it: the menu
        // stays under it, darkened, and the menu covers the side column's
        // panel as it does opened over the running game.
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        const auto tab_root = hud_root();
        const auto tab_menu = hud_now();
        click("OPTIONS");
        require(
            match_paused_ && match_hud_panel_ == oa::data::defs::gui_path("ARMOPT.GUI"),
            "the tab menu's OPTIONS did not open ARMOPT.GUI"
        );
        require(
            differing_from(tab_menu, tab_root, true) == 0,
            "the tab menu is not darkened under ARMOPT.GUI"
        );
        require(
            differing_from(menu_over_game, menu_root, false) == 0,
            "ARMOPT.GUI opened from the tab menu does not cover the side column's panel"
        );
        key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
        // The menu gives way to the tab menu it opened over, as it was, and
        // Enter there closes that and opens the chat line, as in 3.1c.
        const auto back_on_tab_menu = [&](const std::string& closed) {
            require(
                team_panel_open() && match_paused_ && match_panels_keyboard_ &&
                    match_hud_panel_ == oa::data::defs::gui_path("TABMENU.GUI"),
                "the tab menu did not come back after " + closed + " closed"
            );
        };
        back_on_tab_menu("ARMOPT.GUI");
        require(
            differing_from(tab_menu, tab_root, false) == 0,
            "the tab menu came back changed from under ARMOPT.GUI"
        );
        std::vector<std::string> heard;
        heard_interface_sounds_ = &heard;
        key(SDLK_RETURN, SDL_SCANCODE_RETURN);
        heard_interface_sounds_ = nullptr;
        require(
            !team_panel_open() && !match_paused_ && chat_composing_,
            "Enter on the tab menu did not close it and open the chat line"
        );
        require(
            heard == std::vector<std::string>{"SmallButton"},
            "the chat line did not open from the tab menu with one click"
        );
        close_chat_line();
        clear_local_selection();
        apply_match_hud_for_selection();

        // 'h' opens SHARE.GUI; OK gives the slider's metal and a chosen unit
        // to the computer player and shares the map.
        const auto kbot = oa::sim::unit_spawn::find_type_index(
            spawn_type_names_, match_side_prefix() == "cor" ? "CORAK" : "ARMPW"
        );
        require(kbot != 0, "the side's kbot is missing");
        uint16_t anchor = 0;
        for (const auto& slot : match_->world().slots)
            if (slot.unit_index != 0 && slot.unit != nullptr && slot.owner_index == local) {
                anchor = slot.unit_index;
                break;
            }
        require(anchor != 0, "no local unit");
        const auto& anchor_unit = *match_->world().slots[anchor].unit;
        const auto x = static_cast<int32_t>(anchor_unit.position[0] >> 16) + kGiftSpread;
        const auto z = static_cast<int32_t>(anchor_unit.position[2] >> 16);
        oa::sim::unit_spawn::Request request;
        request.player = local;
        request.type = kbot;
        request.finished = true;
        request.state = kGroundOccupancyState;
        request.position = {
            static_cast<uint32_t>(x) << 16,
            static_cast<uint32_t>(
                match_->map_height(static_cast<uint32_t>(x) << 16, static_cast<uint32_t>(z) << 16)
            ) << 16,
            static_cast<uint32_t>(z) << 16
        };
        auto* gift = match_->create(request);
        require(gift != nullptr && gift->unit != nullptr, "could not add a kbot to give");
        const auto count_kbots = [&](uint8_t owner) {
            int count = 0;
            for (const auto& slot : match_->world().slots)
                if (slot.unit_index != 0 && slot.unit != nullptr && slot.owner_index == owner &&
                    slot.unit->type_index == kbot &&
                    (slot.unit->flags & OA_UNIT_FLAG_DEATH_PENDING) == 0)
                    ++count;
            return count;
        };
        const auto their_kbots = count_kbots(computer);
        clear_local_selection();
        adopt_selection(gift->unit_index);
        me.metal = kGiftMetal;
        key(SDLK_H, SDL_SCANCODE_H);
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("SHARE.GUI"),
            "'h' did not open SHARE.GUI"
        );
        require(ticks_in_one_second() > 0, "SHARE.GUI held the match");
        // The list of players is a black field in the common GUI art's frame,
        // which reaches three pixels past it, as SHARE.GUI names no picture.
        {
            const oa::ui::gui_layout::CommonFields* list = nullptr;
            for (const auto& gadget : match_hud_->layout.gadgets)
                if (gadget.common.name == "PLYRLIST")
                    list = &gadget.common;
            const auto* tiles = gaf_sequence(match_hud_->sprites, "Listbox");
            require(list != nullptr && tiles != nullptr, "no PLYRLIST or no list frame art");
            const auto corner = oa::formats::gaf::render_normal(tiles->frames.front());
            require(corner.ok(), "the list frame's corner cannot be drawn");
            const auto drawn = hud_now();
            const auto rgb_at = [&drawn](int32_t x, int32_t y) {
                const auto at =
                    (static_cast<std::size_t>(y) * drawn.width + static_cast<std::size_t>(x)) * 3U;
                return std::array{drawn.rgb[at], drawn.rgb[at + 1], drawn.rgb[at + 2]};
            };
            std::size_t frame_wrong = 0;
            for (int32_t row = 0; row < 3; ++row)
                for (int32_t column = 0; column < 3; ++column) {
                    const auto at = static_cast<std::size_t>(row) * corner.frame->width +
                                    static_cast<std::size_t>(column);
                    if (corner.frame->coverage[at] == 0)
                        continue;
                    const auto* ink =
                        &match_palette_[static_cast<std::size_t>(corner.frame->pixels[at]) * 4U];
                    if (rgb_at(list->x - 3 + column, list->y - 3 + row) !=
                        std::array{ink[0], ink[1], ink[2]})
                        ++frame_wrong;
                }
            require(frame_wrong == 0, "PLYRLIST has no frame round it");
            // The frame stands round whole rows, a line's height and 2 pixels
            // each, not round the list's whole record.
            const int32_t line = oa::formats::fnt::line_height(match_hud_->font) + 2;
            const auto side = [&](int32_t y) { return rgb_at(list->x + list->width / 2, y); };
            require(
                list->height % line == 0 &&
                    side(list->y + list->height + 1) != std::array<uint8_t, 3>{} &&
                    side(list->y + list->height - 1) == std::array<uint8_t, 3>{},
                "PLYRLIST's frame does not stand round its whole rows"
            );
            std::size_t lit = 0;
            for (int32_t y = list->y + list->height / 2; y < list->y + list->height - 2; ++y)
                for (int32_t x = list->x + 2; x < list->x + list->width / 2; ++x)
                    lit += rgb_at(x, y) != std::array<uint8_t, 3>{} ? 1U : 0U;
            require(lit == 0, "PLYRLIST is not black below its rows");
        }
        // 'h' opens a fresh one over it, as in 3.1c: a button with stages has
        // no letter. Its Cancel's 'c' leads back.
        const auto units_stage = [this] {
            const auto found = widget_text_stages_.find("SHARUNIT");
            return found != widget_text_stages_.end() ? found->second : 0U;
        };
        click("SHARUNIT");
        require(units_stage() == 1, "a press did not turn SHARE.GUI's Chosen Units on");
        key(SDLK_H, SDL_SCANCODE_H);
        require(team_panel_open() && units_stage() == 0, "'h' did not open SHARE.GUI afresh");
        key(SDLK_C, SDL_SCANCODE_C);
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("SHARE.GUI"),
            "'c' did not lead back to the first SHARE.GUI"
        );
        // Its other buttons' letters: 'c' cancels and 'o' gives, which with
        // nothing chosen tells nobody anything.
        for (const auto& [code, scancode, letter] :
             {std::tuple{SDLK_C, SDL_SCANCODE_C, "'c'"},
              std::tuple{SDLK_O, SDL_SCANCODE_O, "'o'"}}) {
            key(code, scancode);
            require(
                !team_panel_open() && !match_paused_ && told.log.empty(),
                std::string(letter) + " did not close SHARE.GUI"
            );
            // The store grew with the second the match ran above.
            me.metal = kGiftMetal;
            key(SDLK_H, SDL_SCANCODE_H);
        }
        click("PLYRLIST", 4, 3);
        const auto* metal_slider = [&]() -> const oa::ui::gui_layout::Gadget* {
            for (const auto& gadget : match_hud_->layout.gadgets)
                if (gadget.common.name == "METAL")
                    return &gadget;
            return nullptr;
        }();
        require(metal_slider != nullptr, "SHARE.GUI has no METAL slider");
        // The knob dragged to the end of the bar gives the whole store.
        drag_check_knob("METAL", metal_slider->common.width);
        const auto given = static_cast<int>(kGiftMetal);
        require(text_of("METAL#") == std::to_string(given), "METAL# reads " + text_of("METAL#"));
        click("SHARUNIT");
        click("MAPINFO");
        snapshot("native-team-share.ppm");
        const auto metal_before = me.metal;
        // Cells the local player has mapped that the computer player has not;
        // the first few rows are made so.
        const auto mine = static_cast<uint16_t>(1U << local);
        const auto theirs = static_cast<uint16_t>(1U << computer);
        const auto unshared_cells = [&] {
            uint32_t count = 0;
            for (const auto bits : match_->sight().player_bits)
                count += (bits & mine) != 0 && (bits & theirs) == 0 ? 1U : 0U;
            return count;
        };
        auto& mapped = match_->sight_mutable().player_bits;
        for (std::size_t cell = 0; cell < std::min<std::size_t>(mapped.size(), kMappedCells);
             ++cell)
            mapped[cell] = static_cast<uint16_t>((mapped[cell] | mine) & ~theirs);
        const auto unshared_before = unshared_cells();
        click("OK");
        require(!team_panel_open() && !match_paused_, "OK did not close SHARE.GUI");
        const auto gave = "metal " + std::to_string(local) + ">" + std::to_string(computer) + " " +
                          std::to_string(given);
        const auto shared = "sight " + std::to_string(local) + ">" + std::to_string(computer);
        require(
            told.log == std::vector<std::string>{gave, shared}, "the share was not told as " + gave
        );
        require(
            me.metal == metal_before - kGiftMetal, "the given metal stayed with the local player"
        );
        require(
            count_kbots(computer) == their_kbots + 1,
            "the chosen kbot did not go to the computer player"
        );
        require(
            unshared_before > 0 && unshared_cells() == 0,
            "MAPINFO did not give the computer player the local player's map (" +
                std::to_string(unshared_before) + " cells before, " +
                std::to_string(unshared_cells()) + " after)"
        );

        // The computer player is taken as another machine's human for
        // ALLIES.GUI, where only such players have a toggle, and on no team
        // with the local player, whose team mates' toggles are greyed.
        other.status = OA_PLAYER_STATUS_MIRRORED;
        other_info->state = kHumanPlaying;
        me.team = OA_PLAYER_NO_TEAM;
        other.team = OA_PLAYER_NO_TEAM;
        told.log.clear();
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        click("ALLIES");
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("ALLIES.GUI"),
            "ALLIES did not open ALLIES.GUI"
        );
        const auto toggle = "LIVEALLY" + std::to_string(computer);
        const auto row = "LIVEPLYR" + std::to_string(computer);
        require(
            shows(row) && text_of(row) == player_name(other),
            "ALLIES.GUI has no row for the other player"
        );
        const bool was_allied = me.alliance[computer] != 0;
        click(toggle);
        snapshot("native-team-allies.ppm");
        require(
            (me.alliance[computer] != 0) != was_allied, "the toggle did not change the alliance"
        );
        require(
            match_->allied(local, computer) != was_allied,
            "the simulation's alliance did not follow the toggle"
        );
        const auto allied = "ally " + std::to_string(local) + ">" + std::to_string(computer) + "=" +
                            std::to_string(was_allied ? 0 : 1);
        require(
            told.log == std::vector<std::string>{allied}, "the alliance was not told as " + allied
        );
        const auto lines = match_message_lines();
        const auto said =
            (was_allied ? "broke alliance with " : "allied with ") + player_name(other);
        require(
            !lines.empty() && lines.back().find(said) != std::string::npos,
            "the alliance was not said in chat"
        );
        click("OK");
        back_on_tab_menu("ALLIES.GUI");
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        require(!team_panel_open() && !match_paused_, "Tab did not close the tab menu");

        // CONTROL.GUI shows for the host; WATCHING and a removal tell the others.
        my_info->role = static_cast<uint8_t>(my_info->role | kHostRole);
        told.log.clear();
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        require(shows("CONTROL"), "CONTROL does not show for the host");
        const auto control_tab_root = hud_root();
        const auto control_tab_menu = hud_now();
        click("CONTROL");
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("CONTROL.GUI"),
            "CONTROL did not open CONTROL.GUI"
        );
        // Its file puts it past the screen's right edge, so it is centred
        // there, as in 3.1c.
        {
            const auto& placed = match_hud_->layout.gadgets.front().common;
            require(
                placed.x == (kCanvasWidth - placed.width) / 2 && placed.y >= 0 &&
                    placed.y + placed.height <= kCanvasHeight,
                "CONTROL.GUI stands at " + std::to_string(placed.x) + "," + std::to_string(placed.y)
            );
        }
        // The tab menu stays under it, darkened, its frame where it was before
        // the press on CONTROL.
        require(
            differing_from(control_tab_menu, control_tab_root, true) == 0,
            "the tab menu is not darkened under CONTROL.GUI"
        );
        require(!shows("LIVEPLYR" + std::to_string(local)), "CONTROL.GUI shows the local player");
        const auto control_panels_below = match_panels_below_.size();
        const auto watching = (my_info->options & OA_SETUP_OPTION_WATCHING_ALLOWED) != 0;
        click("WATCHING");
        snapshot("native-team-control.ppm");
        require(
            ((my_info->options & OA_SETUP_OPTION_WATCHING_ALLOWED) != 0) != watching,
            "WATCHING did not change watching"
        );
        click(row);
        require(
            match_hud_panel_ == oa::data::defs::gui_path("YESORNO.GUI"),
            "a player's row did not ask to remove it"
        );
        require(
            text_of("TITLE").find(player_name(other)) != std::string::npos,
            "the removal question does not name the player"
        );
        snapshot("native-team-removal.ppm");
        // The question takes its quick keys, as the gadget engine gives them
        // from its captions: 'n' answers No and 'y' Yes.
        key(SDLK_N, SDL_SCANCODE_N);
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("CONTROL.GUI") &&
                match_paused_ && match_panels_keyboard_,
            "'n' did not return to CONTROL.GUI"
        );
        require(told.log == std::vector<std::string>{"setup"}, "'n' removed a player");
        click(row);
        require(
            match_hud_panel_ == oa::data::defs::gui_path("YESORNO.GUI"),
            "a player's row did not ask again to remove it"
        );
        // The player is out by the time the question is answered.
        const auto in_use = std::exchange(game.players[computer].in_use, 0U);
        key(SDLK_Y, SDL_SCANCODE_Y);
        require(
            team_panel_open() && match_hud_panel_ == oa::data::defs::gui_path("CONTROL.GUI") &&
                match_paused_ && match_panels_keyboard_,
            "'y' did not return to CONTROL.GUI"
        );
        game.players[computer].in_use = in_use;
        // The player's row stays as it was until the panel is opened again.
        require(
            shows(row) && text_of(row) == player_name(other),
            "the removed player's row changed before CONTROL.GUI was opened again"
        );
        // The row pressed has the frame, as every button pressed.
        require(
            match_hud_focus_ > 0 &&
                match_hud_->layout.gadgets[static_cast<std::size_t>(match_hud_focus_)]
                        .common.name == row,
            "the row pressed does not have the frame after the removal question"
        );
        // It comes back over the panels it was opened over, and no more.
        require(
            match_panels_below_.size() == control_panels_below,
            "CONTROL.GUI came back from the removal question over other panels"
        );
        click("OK");
        back_on_tab_menu("CONTROL.GUI");
        key(SDLK_TAB, SDL_SCANCODE_TAB);
        require(!team_panel_open() && !match_paused_, "Tab did not close the tab menu");
        const auto removed = "remove " + std::to_string(computer) + " 1";
        require(
            told.log == std::vector<std::string>{"setup", removed, "game"},
            "CONTROL.GUI told the others the wrong things"
        );
        check_chat_panel(computer);
        check_team_panel_windows(computer);
        told.log.clear();
        check_silent_player_window(computer);
        require(
            told.log == std::vector<std::string>{"remove " + std::to_string(computer) + " 6"},
            "Reject Now did not remove the silent player"
        );
    } catch (...) {
        restore();
        throw;
    }
    restore();
    std::cout << "team panel check: a shared match runs under its menus and preferences and "
                 "holds on a pause set elsewhere; TABMENU, SHARE (map shared here), ALLIES "
                 "(followed by the simulation), CONTROL and the removal question tell the other "
                 "machines; the chat line's Options choose who hears it, and a silent player's "
                 "window counts them down\n";
}

void Runtime::check_chat_panel(uint8_t other) {
    const auto require = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("chat panel check: " + what);
    };
    auto& game = match_->state().game;
    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        press_and_release(code, scancode, [&](SDL_Event& event) {
            handle_sdl_event(event, running);
        });
    };
    const auto type = [&](const char* text) {
        SDL_Event event{};
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.text = text;
        handle_sdl_event(event, running);
    };
    const auto record = [&](std::string_view name) -> const oa::ui::gui_layout::CommonFields& {
        require(chat_panel_.screen.has_value(), "no panel shows the chat line");
        for (const auto& gadget : chat_panel_.screen->layout.gadgets)
            if (gadget.common.name == name && gadget.common.active != 0)
                return gadget.common;
        throw std::runtime_error("chat panel check: " + std::string(name) + " does not show");
    };
    const auto click = [&](const std::string& name) {
        const auto& common = record(name);
        const auto at = oa::ui::display_layout::source_to_canvas(
            match_layout_, common.x + common.width / 2, common.y + common.height / 2
        );
        for (const auto phase : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event event{};
            event.type = phase;
            event.button.button = SDL_BUTTON_LEFT;
            event.button.down = phase == SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.x = static_cast<float>(at.x);
            event.button.y = static_cast<float>(at.y);
            handle_sdl_event(event, running);
        }
    };
    const auto pixel = [](const renderer::Surface& picture, int x, int y) {
        const auto at =
            (static_cast<std::size_t>(y) * picture.width + static_cast<std::size_t>(x)) * 3U;
        if (at + 2 >= picture.rgb.size())
            throw std::runtime_error("chat panel check: a pixel off the picture");
        return std::array<uint8_t, 3>{picture.rgb[at], picture.rgb[at + 1], picture.rgb[at + 2]};
    };
    const std::array<uint8_t, 3> black{};
    const std::string row = "LIVEPLYR" + std::to_string(other);
    const auto selected = selected_local_ids();

    render_match_surface();
    const auto bar = match_hud_cpu_;
    std::vector<std::string> heard;
    heard_interface_sounds_ = &heard;
    key(SDLK_RETURN, SDL_SCANCODE_RETURN);
    heard_interface_sounds_ = nullptr;
    require(chat_composing_, "Return did not open the chat line");
    require(
        heard == std::vector<std::string>{"SmallButton"}, "the chat line did not open with a click"
    );
    require(
        !chat_panel_.faced && chat_panel_.root.x == 130 && chat_panel_.root.y == 447 &&
            chat_panel_.root.width == 508,
        "the chat line did not open TALK.GUI's bar"
    );
    render_match_surface();
    // The bar's own pixels show beside CONSOLE; the field is black, with the
    // cursor's bar at its start.
    require(
        pixel(match_hud_cpu_, 129, 460) == pixel(bar, 129, 460) &&
            pixel(match_hud_cpu_, 639, 460) == pixel(bar, 639, 460),
        "the chat line covers more of the bar than its picture"
    );
    // The side column's panel, from row 128, is darkened to about half its
    // light while the line is typed; 3.1c's own goes from 16.4 to 8.7.
    const auto side_light = [](const renderer::Surface& picture) {
        uint64_t light = 0;
        for (std::size_t y = 128; y < 480; ++y)
            for (std::size_t at = y * picture.width * 3U; at < (y * picture.width + 128) * 3U; ++at)
                light += picture.rgb[at];
        return light;
    };
    const auto dimmed = [&] {
        const auto share = side_light(match_hud_cpu_) * 100 / side_light(bar);
        return share >= 45 && share <= 62;
    };
    require(dimmed(), "the side column is not darkened while a line is typed");
    const auto* cursor = &match_palette_[9U * 4U];
    require(
        pixel(match_hud_cpu_, 145, 460) == black && pixel(match_hud_cpu_, 400, 460) == black &&
            pixel(match_hud_cpu_, 144, 460) == std::array{cursor[0], cursor[1], cursor[2]},
        "the empty chat line shows no cursor on its black field"
    );
    type("hold the pass");
    render_match_surface();
    require(
        pixel(match_hud_cpu_, 144, 460) != std::array{cursor[0], cursor[1], cursor[2]},
        "the cursor stayed at the start of the typed line"
    );
    // Home takes the cursor back to the start with the whole line after it,
    // and End to the end again.
    const auto field = [&] {
        std::vector<std::array<uint8_t, 3>> pixels;
        for (int x = 144; x < 400; ++x)
            for (int y = 455; y < 470; ++y)
                pixels.push_back(pixel(match_hud_cpu_, x, y));
        return pixels;
    };
    const auto at_end = field();
    // The letters are cream, as in 3.1c; lit as a dialog's field they are
    // white, and unlit they are a dull yellow.
    require(
        std::ranges::count(at_end, std::array<uint8_t, 3>{255, 251, 240}) > 0 &&
            std::ranges::count(at_end, std::array<uint8_t, 3>{255, 255, 255}) == 0,
        "the letters of the chat line are not lit as the original's are"
    );
    key(SDLK_HOME, SDL_SCANCODE_HOME);
    render_match_surface();
    const auto at_start = field();
    const auto lit = [&](const auto& pixels) {
        return static_cast<std::ptrdiff_t>(pixels.size()) - std::ranges::count(pixels, black);
    };
    require(
        pixel(match_hud_cpu_, 144, 460) == std::array{cursor[0], cursor[1], cursor[2]} &&
            lit(at_start) > lit(at_end) / 2,
        "Home did not take the cursor to the start of the line it still shows"
    );
    key(SDLK_END, SDL_SCANCODE_END);
    render_match_surface();
    require(field() == at_end, "End did not take the cursor to the end of the line");

    click("SENDTO");
    require(chat_panel_.faced && record(row).active != 0, "Options did not list the players");
    require(
        chat_buffer_ == "hold the pass" && match_command_ == MatchCommand::none &&
            selected_local_ids() == selected,
        "Options lost the typed line, or its click reached the battlefield"
    );
    render_match_surface();
    renderer::Surface frame;
    compose_match_frame(frame);
    write_ppm(fs::path("local/reports") / "native-chat-options.ppm", frame);
    // The players' rows stand above the bottom bar, over the battlefield.
    const auto face = oa::ui::display_layout::source_panel_to_canvas(
        match_layout_, chat_panel_.root.x, chat_panel_.root.y, chat_panel_.root.width, 100
    );
    const auto shown = copy_rect(frame, {face.x, face.y, face.width, face.height});
    std::size_t covered = 0;
    for (int y = 0; y < face.height; ++y)
        for (int x = 0; x < face.width; ++x) {
            const auto at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(face.width) +
                             static_cast<std::size_t>(x)) *
                            3U;
            const auto source = pixel(
                chat_panel_.frame,
                chat_panel_.root.x + x * chat_panel_.root.width / face.width,
                chat_panel_.root.y + y * 100 / face.height
            );
            if (std::equal(
                    source.begin(), source.end(), shown.begin() + static_cast<std::ptrdiff_t>(at)
                ))
                ++covered;
        }
    require(
        covered * 10 >=
            static_cast<std::size_t>(face.width) * static_cast<std::size_t>(face.height) * 9,
        "the players' panel does not cover the battlefield"
    );
    require(dimmed(), "Options over the chat line changed the side column's light");
    // Each player's logo fills its square but for the last column and row,
    // and a slot without a player shows none.
    for (const auto& gadget : chat_panel_.screen->layout.gadgets) {
        const auto& logo = gadget.common;
        if (!logo.name.starts_with("LOGO"))
            continue;
        const auto middle =
            pixel(chat_panel_.frame, logo.x + logo.width / 2, logo.y + logo.height / 2);
        const auto brightest = std::max({middle[0], middle[1], middle[2]});
        require(
            (logo.active != 0) == (brightest > 100),
            logo.name + (logo.active != 0 ? " shows no colour" : " shows without a player")
        );
    }

    require(game.chat_mode == OA_CHAT_MODE_EVERYONE, "a line did not start out for everyone");
    click("SENDTYPE");
    require(game.chat_mode == OA_CHAT_MODE_ALLIES, "All did not turn to Allies");
    click("SENDTYPE");
    require(game.chat_mode == OA_CHAT_MODE_ENEMIES, "Allies did not turn to Enemies");
    click(row);
    require(
        game.chat_mode == OA_CHAT_MODE_CHOSEN && chat_panel_.stages["SENDTYPE"] == 3,
        "a player's button did not choose the players one by one"
    );
    const auto chosen = game.chat_targets[other];
    click(row);
    require(
        game.chat_targets[other] != chosen, "a player's button did not turn the player off again"
    );
    click("SENDTYPE");
    require(game.chat_mode == OA_CHAT_MODE_EVERYONE, "Custom did not turn to All");
    click("SENDTO");
    require(!chat_panel_.faced && chat_buffer_ == "hold the pass", "Options did not close again");
    click("SENDTO");
    key(SDLK_RETURN, SDL_SCANCODE_RETURN);
    require(
        !chat_composing_ && !chat_panel_.screen &&
            match_message_lines().back().ends_with("hold the pass"),
        "Return did not send the line"
    );
    key(SDLK_RETURN, SDL_SCANCODE_RETURN);
    require(!chat_panel_.faced, "the next line opened with its Options");
    key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(!chat_composing_ && !chat_panel_.screen, "Escape did not close the chat line");
    render_match_surface();
    require(
        side_light(match_hud_cpu_) == side_light(bar),
        "the side column stayed darkened after the chat line closed"
    );
    std::cout << "chat panel check: Options lists the players over the battlefield, All and each "
                 "player choose who hears the line, and the line stands on its black field\n";
}

void Runtime::check_team_panel_windows(uint8_t other) {
    std::string wrong;
    const auto rule = [&wrong](bool ok, const std::string& what) {
        if (!ok)
            wrong += "\n  " + what;
    };
    auto& game = match_->state().game;
    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        press_and_release(code, scancode, [&](SDL_Event& event) {
            handle_sdl_event(event, running);
        });
    };
    const auto press_at = [&](float x, float y, uint8_t button) {
        update_pointer(x, y);
        for (const auto phase : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event event{};
            event.type = phase;
            event.button.button = button;
            event.button.down = phase == SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.x = x;
            event.button.y = y;
            handle_sdl_event(event, running);
        }
    };
    const auto shown = [this](const char* gui) {
        return match_paused_ && match_hud_panel_ == oa::data::defs::gui_path(gui);
    };
    const auto record = [this](std::string_view name) {
        const auto& gadgets = match_hud_->layout.gadgets;
        for (std::size_t index = 1; index < gadgets.size(); ++index)
            if (gadgets[index].common.name == name && gadgets[index].common.active != 0)
                return index;
        throw std::runtime_error(std::string(name) + " does not show on " + match_hud_panel_);
    };
    // Presses a control of the panel on screen where the pointer finds it.
    const auto click = [&](std::string_view name) {
        const auto at = hud_gadget_centre(record(name));
        press_at(static_cast<float>(at.x), static_cast<float>(at.y), SDL_BUTTON_LEFT);
    };
    const auto focus = [this]() -> std::string {
        if (match_hud_focus_ <= 0 ||
            static_cast<std::size_t>(match_hud_focus_) >= match_hud_->layout.gadgets.size())
            return {};
        return match_hud_->layout.gadgets[static_cast<std::size_t>(match_hud_focus_)].common.name;
    };
    const auto tab = [&] { key(SDLK_TAB, SDL_SCANCODE_TAB); };
    const auto escape = [&] { key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE); };
    const auto space = [&] { key(SDLK_SPACE, SDL_SCANCODE_SPACE); };
    // Runs one part of the check from the running match, and goes back to it.
    const auto part = [&](const char* name, const auto& body) {
        try {
            body();
        } catch (const std::exception& error) {
            rule(false, std::string(name) + ": " + error.what());
        }
        if (chat_composing_)
            close_chat_line();
        if (match_paused_)
            resume_match_pause();
    };

    // Opened from the tab menu, a window stays under Tab, which moves its frame.
    for (const auto& [button, gui] :
         {std::pair{"SHARE", "SHARE.GUI"},
          std::pair{"ALLIES", "ALLIES.GUI"},
          std::pair{"CONTROL", "CONTROL.GUI"},
          std::pair{"OPTIONS", "ARMOPT.GUI"}})
        part(gui, [&] {
            tab();
            click(button);
            rule(shown(gui), std::string(button) + " did not open " + gui);
            const auto before = focus();
            tab();
            rule(shown(gui), std::string("Tab closed ") + gui);
            rule(focus() != before, std::string("Tab did not move the frame of ") + gui);
            escape();
            tab();
            rule(!match_paused_, std::string("Tab did not close the tab menu after ") + gui);
        });

    // The removal question takes no Escape, Tab moves its frame, and the
    // player asked about has the frame of CONTROL.GUI again after No.
    part("removal question", [&] {
        const auto row = "LIVEPLYR" + std::to_string(other);
        tab();
        click("CONTROL");
        click(row);
        rule(shown("YESORNO.GUI") && focus() == "CHOICE1", "the question's frame is not on Yes");
        escape();
        rule(shown("YESORNO.GUI"), "Escape closed the removal question");
        tab();
        rule(
            shown("YESORNO.GUI") && focus() == "CHOICE2",
            "Tab did not move the question's frame to No"
        );
        tab();
        rule(focus() == "CHOICE1", "Tab did not move the question's frame back to Yes");
        key(SDLK_N, SDL_SCANCODE_N);
        rule(shown("CONTROL.GUI") && focus() == row, "the frame left the player after No");
        space();
        rule(shown("YESORNO.GUI"), "Space on the player did not ask again");
        key(SDLK_N, SDL_SCANCODE_N);
    });

    // SHARE.GUI opened by 'h' has no keyboard: only its buttons' letters press.
    part("SHARE.GUI by its key", [&] {
        const auto open = [&](const char* name) {
            rule(
                shown("SHARE.GUI") && !chat_composing_,
                std::string(name) + " did something to the SHARE.GUI 'h' opened"
            );
            if (chat_composing_)
                close_chat_line();
            if (match_paused_)
                resume_match_pause();
            key(SDLK_H, SDL_SCANCODE_H);
        };
        key(SDLK_H, SDL_SCANCODE_H);
        open("'h'");
        escape();
        open("Escape");
        tab();
        open("Tab");
        key(SDLK_RETURN, SDL_SCANCODE_RETURN);
        open("Return");
        space();
        open("Space");
        // A silent player's window over it gives it back as it was.
        show_silent_player(other, 120);
        close_silent_player();
        escape();
        open("Escape after the silent player's window");
        key(SDLK_C, SDL_SCANCODE_C);
        rule(!match_paused_, "'c' did not close the SHARE.GUI 'h' opened");
    });

    // With more than one player to give to, Down and Up choose the next one
    // and the one before once the list has been pressed.
    part("SHARE.GUI's players", [&] {
        uint8_t third = OA_PLAYER_COUNT;
        for (uint8_t index = 0; index < OA_PLAYER_COUNT; ++index)
            if (index != other && index != match_local_player_ &&
                !oa::ui::hud::player_participating(game.players[index]))
                third = index;
        if (third == OA_PLAYER_COUNT)
            throw std::runtime_error("no free player slot");
        const oa::Player saved = game.players[third];
        game.players[third].in_use = 1;
        game.players[third].status = OA_PLAYER_STATUS_COMPUTER;
        game.players[third].index = third;
        game.players[third].units_created = 0;
        if (!oa::ui::hud::player_participating(game.players[third]))
            throw std::runtime_error("the third player does not take part");
        tab();
        click("SHARE");
        game.players[third] = saved;
        const auto chosen = [this]() -> int {
            std::vector<renderer::ButtonPresentation> buttons;
            std::vector<renderer::ListPresentation> lists;
            present_team_panel(buttons, lists);
            return !lists.empty() && lists.front().selected
                       ? static_cast<int>(*lists.front().selected)
                       : -1;
        };
        const auto& list = match_hud_->layout.gadgets[record("PLYRLIST")].common;
        const auto at =
            oa::ui::display_layout::source_to_canvas(match_layout_, list.x + 4, list.y + 6);
        press_at(static_cast<float>(at.x), static_cast<float>(at.y), SDL_BUTTON_LEFT);
        rule(shown("SHARE.GUI") && chosen() == 0, "a press did not choose the first player");
        key(SDLK_DOWN, SDL_SCANCODE_DOWN);
        rule(chosen() == 1, "Down did not choose the next player");
        key(SDLK_DOWN, SDL_SCANCODE_DOWN);
        rule(chosen() == 1, "Down went past the last player");
        key(SDLK_UP, SDL_SCANCODE_UP);
        rule(chosen() == 0, "Up did not choose the player before");
    });

    // Both buttons of the mouse press the chat line's choices.
    part("chat line", [&] {
        const auto choice = [&](const std::string& name) {
            if (!chat_panel_.screen)
                throw std::runtime_error("no panel shows the chat line");
            for (const auto& gadget : chat_panel_.screen->layout.gadgets)
                if (gadget.common.name == name && gadget.common.active != 0)
                    return oa::ui::display_layout::source_to_canvas(
                        match_layout_,
                        gadget.common.x + gadget.common.width / 2,
                        gadget.common.y + gadget.common.height / 2
                    );
            throw std::runtime_error(name + " does not show");
        };
        std::vector<std::string> heard;
        const auto right = [&](const std::string& name) {
            const auto at = choice(name);
            heard.clear();
            heard_ui_sounds_ = &heard;
            press_at(static_cast<float>(at.x), static_cast<float>(at.y), SDL_BUTTON_RIGHT);
            heard_ui_sounds_ = nullptr;
            rule(!heard.empty(), "a right press on " + name + " made no sound");
        };
        const auto kept_mode = game.chat_mode;
        const auto kept_target = game.chat_targets[other];
        key(SDLK_RETURN, SDL_SCANCODE_RETURN);
        right("SENDTO");
        rule(chat_panel_.faced, "a right press on Options did not open the choices");
        if (!chat_panel_.faced) {
            const auto at = choice("SENDTO");
            press_at(static_cast<float>(at.x), static_cast<float>(at.y), SDL_BUTTON_LEFT);
        }
        right("SENDTYPE");
        rule(game.chat_mode != kept_mode, "a right press on All did not change who hears");
        right("LIVEPLYR" + std::to_string(other));
        rule(
            game.chat_mode == OA_CHAT_MODE_CHOSEN,
            "a right press on a player did not choose the players one by one"
        );
        game.chat_mode = kept_mode;
        game.chat_targets[other] = kept_target;
    });

    // A player 900 ticks behind brings the hourglass, 16 pixels from the
    // window's right edge and 80 from its bottom one, until they are back.
    part("hourglass", [&] {
        const auto saved_timing = match_timing_;
        const auto pictured = [&] {
            render_match_surface();
            renderer::Surface frame;
            compose_match_frame(frame);
            return frame;
        };
        const auto wait_for = [&](uint32_t behind) {
            for (auto& peer : match_timing_.players)
                peer = {};
            auto& peer = match_timing_.players[other];
            peer.present = true;
            peer.status = OA_PLAYER_STATUS_MIRRORED;
            peer.eligible = 1;
            peer.tick = match_timing_.tick - behind;
            // The clock reads the players as a frame does, and runs no tick.
            std::ignore =
                oa::base::game_loop::update_timing(match_timing_, match_timing_.previous_clock);
            return pictured();
        };
        const auto* sequence = cursor_sequence(kHourglassCursor);
        if (sequence == nullptr || sequence->frames.empty())
            throw std::runtime_error("the game has no hourglass");
        const auto glass = oa::formats::gaf::render_normal(sequence->frames.front());
        if (!glass.ok())
            throw std::runtime_error("the hourglass cannot be drawn");
        const auto& picture = *glass.frame;
        // How many of the hourglass's pixels a frame shows at its place.
        const auto found = [&](const renderer::Surface& frame) {
            std::size_t count = 0;
            for (std::size_t at = 0; at < picture.pixels.size(); ++at) {
                if (picture.coverage[at] == 0)
                    continue;
                const auto x = static_cast<int>(frame.width) - 16 - picture.origin_x +
                               static_cast<int>(at % picture.width);
                const auto y = static_cast<int>(frame.height) - 80 - picture.origin_y +
                               static_cast<int>(at / picture.width);
                const auto* ink =
                    &match_palette_[static_cast<std::size_t>(picture.pixels[at]) * 4U];
                const auto* drawn = &frame.rgb
                                         [(static_cast<std::size_t>(y) * frame.width +
                                           static_cast<std::size_t>(x)) *
                                          3U];
                count += std::equal(ink, ink + 3, drawn) ? 1U : 0U;
            }
            return count;
        };
        const auto whole = static_cast<std::size_t>(
            std::ranges::count_if(picture.coverage, [](auto covered) { return covered != 0; })
        );
        if (match_layout_.width != kCanvasWidth || match_layout_.height != kCanvasHeight)
            throw std::runtime_error("the check's window is not 640x480");
        const auto late = wait_for(899);
        rule(found(late) < whole, "the hourglass shows for a player 899 ticks behind");
        const auto silent = wait_for(900);
        rule(
            found(silent) == whole,
            "no hourglass for a player 900 ticks behind: " + std::to_string(found(silent)) +
                " of its " + std::to_string(whole) + " pixels"
        );
        write_ppm(fs::path("local/reports") / "native-team-hourglass.ppm", silent);
        const auto back = wait_for(0);
        rule(found(back) < whole, "the hourglass stays once the player is back");
        match_timing_ = saved_timing;
    });

    // On a window larger than the interface each window stands in the middle
    // of the battlefield's side, as Exit does, and takes the pointer there.
    const auto small = match_layout_;
    for (const auto& [button, gui] :
         {std::pair{"SHARE", "SHARE.GUI"},
          std::pair{"ALLIES", "ALLIES.GUI"},
          std::pair{"CONTROL", "CONTROL.GUI"},
          std::pair{"", "TIMEOUT.GUI"}}) {
        part(gui, [&] {
            const std::string name(gui);
            const auto open = [&] {
                if (*button == '\0') {
                    show_silent_player(other, 90);
                    return;
                }
                tab();
                click(button);
            };
            open();
            rule(!placed_panel_area(), name + " left its place on a 640x480 window");
            if (match_paused_)
                resume_match_pause();
            if (chat_composing_)
                close_chat_line();
            match_layout_ = lay_out_match(1920, 1080);
            open();
            const auto area = placed_panel_area();
            rule(
                shown(gui) && area &&
                    std::abs(
                        2 * area->x + area->width - match_layout_.left - match_layout_.width
                    ) <= 1 &&
                    std::abs(2 * area->y + area->height - match_layout_.height) <= 1,
                name + " does not stand in the middle of a 1920x1080 window's battlefield"
            );
            render_match_surface();
            renderer::Surface frame;
            compose_match_frame(frame);
            write_ppm(fs::path("local/reports") / ("native-team-wide-" + name + ".ppm"), frame);
            if (!area)
                return;
            // The panel's own pixels are there.
            const auto& root = match_hud_->layout.gadgets.front().common;
            std::size_t same = 0;
            std::size_t looked = 0;
            for (int y = 0; y < area->height; y += 7)
                for (int x = 0; x < area->width; x += 7) {
                    const auto* drawn = &frame.rgb
                                             [(static_cast<std::size_t>(area->y + y) * frame.width +
                                               static_cast<std::size_t>(area->x + x)) *
                                              3U];
                    const auto column = root.x + x * root.width / area->width;
                    const auto row = root.y + y * root.height / area->height;
                    const auto* own = &match_hud_cpu_.rgb
                                           [(static_cast<std::size_t>(row) * match_hud_cpu_.width +
                                             static_cast<std::size_t>(column)) *
                                            3U];
                    ++looked;
                    same += std::equal(own, own + 3, drawn) ? 1U : 0U;
                }
            rule(
                same * 100 >= looked * 98,
                name + " is not drawn where it stands: " + std::to_string(same) + " of " +
                    std::to_string(looked) + " pixels"
            );
            if (*button != '\0') {
                click("OK");
                rule(!shown(gui), "a press on the OK of " + name + " did not find it");
            }
        });
        match_layout_ = small;
    }
    render_match_surface();
    if (!wrong.empty())
        throw std::runtime_error("team panel windows check:" + wrong);
    std::cout << "team panel windows check: Tab moves the frame of SHARE, ALLIES, CONTROL and the "
                 "in-game menu, the removal question takes no Escape, SHARE opened by its key "
                 "takes its letters alone, Up and Down choose its players, the right button "
                 "chooses who hears the chat, a silent player brings the hourglass, and a large "
                 "window shows the windows in its middle\n";
}

void Runtime::check_silent_player_window(uint8_t other) {
    const auto require = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("silent player check: " + what);
    };
    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        press_and_release(code, scancode, [&](SDL_Event& event) {
            handle_sdl_event(event, running);
        });
    };
    const auto file = [](const char* gui) { return oa::data::defs::gui_path(gui); };
    const auto label = [&](std::string_view name) -> std::string {
        for (const auto& gadget : match_hud_->layout.gadgets)
            if (gadget.common.name == name)
                if (const auto* fields =
                        std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields))
                    return fields->text;
        return {};
    };
    const auto& silent = match_->state().game.players[other];
    // Over SHARE.GUI, which comes back once they are heard again.
    open_team_share_panel();
    require(match_hud_panel_ == file("SHARE.GUI"), "SHARE.GUI did not open");
    show_silent_player(other, 120);
    require(
        silent_player_shown() && match_hud_panel_ == file("TIMEOUT.GUI"),
        "no window for the silent player"
    );
    require(
        label("NAME") == std::string(silent.name, strnlen(silent.name, sizeof silent.name)) &&
            label("TIMETEXT") == "will be rejected in 120 seconds",
        "the window says \"" + label("NAME") + " " + label("TIMETEXT") + "\""
    );
    // Its field has the keyboard: letters press nothing, Return says the
    // line and Escape and Tab leave the window.
    SDL_Event typed{};
    typed.type = SDL_EVENT_TEXT_INPUT;
    typed.text.text = "still there?";
    handle_sdl_event(typed, running);
    key(SDLK_R, SDL_SCANCODE_R);
    render_match_surface();
    renderer::Surface frame;
    compose_match_frame(frame);
    write_ppm(fs::path("local/reports") / "native-team-timeout.ppm", frame);
    // The field is black from column 163 to 382 without a frame, and the
    // chat's frame ends 11 rows above it, as in 3.1c's own window.
    const auto black = [this](int32_t x, int32_t y) {
        const auto at =
            (static_cast<std::size_t>(y) * match_hud_cpu_.width + static_cast<std::size_t>(x)) * 3U;
        return match_hud_cpu_.rgb[at] == 0 && match_hud_cpu_.rgb[at + 1] == 0 &&
               match_hud_cpu_.rgb[at + 2] == 0;
    };
    require(
        !black(162, 348) && black(163, 348) && black(382, 340) && !black(383, 340) &&
            !black(300, 330) && black(300, 331) && black(300, 349) && !black(300, 350),
        "the window's field is not the black one of its record"
    );
    require(
        black(300, 318) && !black(300, 319) && !black(300, 320) && !black(300, 325),
        "the chat's frame does not end under its last whole row"
    );
    key(SDLK_RETURN, SDL_SCANCODE_RETURN);
    require(
        match_message_lines().back().ends_with("still there?") && chat_buffer_.empty() &&
            chat_composing_,
        "the window's field did not say the line"
    );
    key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    key(SDLK_TAB, SDL_SCANCODE_TAB);
    show_silent_player(other, 88);
    require(
        silent_player_shown() && label("TIMETEXT") == "will be rejected in 88 seconds",
        "the window did not count on"
    );
    close_silent_player();
    require(
        match_hud_panel_ == file("SHARE.GUI") && team_panel_open() && !chat_composing_,
        "SHARE.GUI did not come back from under the window"
    );
    resume_match_pause();
    // Over the running game, and rejected.
    show_silent_player(other, 60);
    require(silent_player_shown(), "the window did not open over the running game");
    click_team_panel("REJECT");
    require(
        !team_panel_open() && !match_paused_ && !chat_composing_,
        "Reject Now did not close the window"
    );
    std::cout << "silent player check: TIMEOUT.GUI names and counts down the silent player over "
                 "SHARE.GUI, says a line and rejects\n";
}

} // namespace oa::app
