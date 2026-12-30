// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-guest-mutators: a guest's Mutators in the battle room, run by a
// game that joins a room another game hosts (--join), at 640x480 and
// 1280x720. Where the room leaves the strip right of BATTLE ROOM free, the button
// stands there on the Enhanced Mode switch's row, as the host's does. With the room's
// own controls moved where Total Mayhem's GUI puts them (Build Restrictions
// and a narrower Select Map in the strip right of BATTLE ROOM, the map's name
// under them, Exit under the title), with a button over Select Map where
// Total Mayhem's Random Map stands, and where TA Zero's and a dozen other
// mods' GUIs put them (Select Map in that strip, which leaves no room over
// it), the button meets no control of the room, nor the Enhanced Mode switch
// or its label, stays in the room and draws its word whole; GET MUTATORS
// meets none of them either. Once the controls return, the button returns
// to the strip. Each state's frame is written as
// guest-mutators-<state>-<w>x<h>.png before the place is checked. Last, a
// layout moves Yes and Information, and the moved keys open the list of the
// host's mutators and the button's card.

#include "brain_seats_room.hpp"
#include "oa_layer.hpp"
#include "oa_layer_check.hpp"
#include "touch_state.hpp"

#include "oa/app/runtime.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/png.hpp"
#include "oa/netgame/presence.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/get_map.hpp"
#include "oa/ui/frontend_multiplayer/lobby.hpp"
#include "oa/ui/frontend_multiplayer/panel.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/mutator_picker/screen.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace kit = oa::ui::kit;
namespace dialogs = oa::ui::frontend_dialogs;
namespace first_run = oa::ui::first_run;
namespace mp = oa::ui::frontend_multiplayer;

/// One window the check opens the room in.
struct CheckWindow {
    int32_t width{};  ///< the window's width, in pixels
    int32_t height{}; ///< its height
};

/// The windows, in the order the check opens them.
constexpr CheckWindow kWindows[] = {{640, 480}, {1280, 720}};

/// Milliseconds the guest may take to join the host's room.
constexpr uint64_t kJoinMilliseconds = 90000;

/// The guest's Mutators button, as the endpoint lists it.
constexpr std::string_view kView = "oa.mutators-view";

/// Stops the check.
///
/// @param ok the step held
/// @param what what failed
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("guest mutators check: " + std::string(what));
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

/// A control a layout moves.
struct Moved {
    std::string_view name{}; ///< the control
    kit::Rect to{};          ///< where the mod's GUI puts it, in frame pixels
};

/// A room laid out afresh, as a mod lays its room out.
struct Relaid {
    std::string_view state{};   ///< the pictures' state
    std::vector<Moved> moves{}; ///< the controls it moves
};

} // namespace

void Runtime::check_guest_mutators() {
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

    bool running = true;
    const auto frames = [&](int32_t count) {
        for (int32_t frame = 0; frame < count; ++frame) {
            run_frame(running);
            require(running, "a frame ended the run");
        }
    };
    const auto named = [&](std::string_view name) -> std::optional<AutomationControl> {
        std::vector<AutomationControl> controls;
        oa_layer().automation_controls(controls);
        for (const AutomationControl& control : controls)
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
    const auto dismiss = [&] {
        dialogs::reset_dialogs();
        if (LayerScreen* notice = oa_layer().find(NoticeScreen::screen_name))
            oa_layer().close(notice);
        if (LayerScreen* question = oa_layer().find(QuestionScreen::screen_name))
            oa_layer().close(question);
        if (LayerScreen* welcome = oa_layer().find("first-run"))
            oa_layer().close(welcome);
    };
    const auto joined = [&] {
        mp::BattleRoomMap battle;
        return mp::multiplayer_battle_room_map(&battle) && battle.joiner;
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
        require(joined(), "the guest left the battle room on the " + size + " window");
        return size;
    };
    const auto capture = [&](const std::string& picture) {
        oa_layer().read_whole_window(true);
        renderer::Surface presented;
        capture_frame_ = &presented;
        render();
        capture_frame_ = nullptr;
        oa_layer().read_whole_window(false);
        write_png(fs::path(picture), presented);
        std::cout << "guest mutators check: wrote " << picture << std::endl;
        return presented;
    };

    // The guest joins the host's room; joining waits on the network, so the
    // wait is in time, not frames.
    const uint64_t started = SDL_GetTicks();
    bool opened = false;
    for (int32_t frame = 0; !opened && SDL_GetTicks() - started < kJoinMilliseconds; ++frame) {
        run_frame(running);
        require(running, "a frame ended the run");
        if (frame % 15 == 14)
            dismiss();
        opened = joined() && named(kView).has_value() && named("oa.enhanced-mode").has_value();
        if (!opened)
            SDL_Delay(5);
    }
    require(opened, "the guest did not reach the host's battle room with its Mutators");
    dismiss();
    frames(2);
    std::cout << "guest mutators check: joined the host's battle room" << std::endl;

    // Places the button on one window and checks it against the room: left of
    // the Enhanced Mode switch where `beside_switch`; inside the room,
    // meeting no control, nor the Enhanced Mode switch or its label, either
    // way, and GET MUTATORS likewise. Writes the state's picture first.
    const auto check_window = [&](const CheckWindow& window,
                                  std::string_view state,
                                  bool beside_switch) {
        const std::string size = set_window(window);
        const std::string on = " on the " + size + " window (" + std::string(state) + ")";
        const AutomationControl button = require_named(kView, "the button is not shown" + on);
        const renderer::Surface presented =
            capture("guest-mutators-" + std::string(state) + "-" + size + ".png");
        // The host plays none, and a guest cannot change that: the button is
        // grayed with its lamps out, as the switch beside it and every rule are.
        for (const std::string_view grayed : {kView, std::string_view("oa.enhanced-mode")}) {
            const AutomationControl shown =
                require_named(grayed, std::string(grayed) + " is not shown" + on);
            require(
                mutators_lamp_seen(*this, oa_layer().view(), window_rect(shown), true, presented) ==
                    renderer::RoomLamp::unlit,
                std::string(grayed) + " has a lamp lit on a guest" + on
            );
        }
        const LayerView placed = oa_layer().view();
        const int32_t percent = std::max(placed.scale_percent, int32_t{100});
        const auto to_window = [&](int32_t x, int32_t y, int32_t width, int32_t height) {
            return kit::to_canvas(frame_to_points(placed, {x, y, width, height}), percent);
        };
        const int32_t slack = percent / 50 + 1;
        const kit::Rect button_window = window_rect(button);
        const std::vector<mp::BattleRoomControl> controls = mp::multiplayer_battle_room_controls();
        const auto map_control =
            std::find_if(controls.begin(), controls.end(), [&](const auto& control) {
                return tdf_names_equal(control.name, "MAP");
            });
        require(map_control != controls.end(), "Select Map is not in the room" + on);
        const kit::Rect map_window =
            to_window(map_control->x, map_control->y, map_control->width, map_control->height);
        const bool over_map =
            apart(button_window.x, map_window.x) <= slack &&
            apart(button_window.x + button_window.width, map_window.x + map_window.width) <=
                slack &&
            button_window.y + button_window.height <= map_window.y + 1;
        const AutomationControl enhanced =
            require_named("oa.enhanced-mode", "the Enhanced Mode switch is not shown" + on);
        const kit::Rect enhanced_window = window_rect(enhanced);
        const bool beside = apart(button_window.y, enhanced_window.y) <= slack &&
                            apart(button_window.height, enhanced_window.height) <= slack &&
                            apart(button_window.width, enhanced_window.width) <= slack &&
                            button_window.x + button_window.width < enhanced_window.x;
        require(
            !beside_switch || beside,
            "the button is not left of the Enhanced Mode switch, on its row and as large" + on
        );
        // Away from Select Map the button takes the width its word needs: the
        // word is drawn whole.
        if (!over_map) {
            const std::string word(oa::data::languages::interface_text("Mutators"));
            require(
                button.text.rfind(word + " ", 0) == 0,
                "the button cuts its word (" + button.text + ")" + on
            );
        }
        const kit::Rect whole = to_window(0, 0, placed.picture_size.x, placed.picture_size.y);
        require(
            button_window.x >= whole.x && button_window.y >= whole.y &&
                button_window.x + button_window.width <= whole.x + whole.width + slack &&
                button_window.y + button_window.height <= whole.y + whole.height + slack,
            "the button leaves the room" + on
        );
        std::vector<std::pair<std::string, kit::Rect>> kept_clear;
        for (const mp::BattleRoomControl& control : controls)
            if (control.width > 0 && control.height > 0)
                kept_clear.emplace_back(
                    control.name, to_window(control.x, control.y, control.width, control.height)
                );
        for (const std::string_view part : {"oa.enhanced-mode", "oa.enhanced-mode.label"})
            if (const std::optional<AutomationControl> shown = named(part))
                kept_clear.emplace_back(std::string(part), window_rect(*shown));
        const std::optional<AutomationControl> fetch = named("oa.get-mutators");
        for (const auto& [what, rect] : kept_clear) {
            require(!overlaps(button_window, rect), "the button meets " + what + on);
            require(
                !fetch || !overlaps(window_rect(*fetch), rect), "GET MUTATORS meets " + what + on
            );
        }
        std::cout << "guest mutators check: " << size << " " << state
                  << (beside_switch ? ": left of the Enhanced Mode switch"
                                    : ": away from its place")
                  << ", in the room, meeting no room control and not the Enhanced Mode switch"
                  << std::endl;
    };

    for (const CheckWindow& window : kWindows)
        check_window(window, "room", true);
    set_window(kWindows[0]);
    const kit::Rect stood = window_rect(require_named(kView, "the button is not shown"));

    const std::vector<Relaid> relaid{
        {"relaid-strip-buttons",
         {{"RESTRICTIONS", {275, 12, 120, 20}},
          {"MAP", {404, 39, 96, 20}},
          {"MAPNAME", {188, 42, 191, 13}},
          {"PREVMENU", {26, 35, 90, 20}}}},
        {"relaid-over-select-map",
         {{"RESTRICTIONS", {404, 11, 96, 20}}, {"MAP", {404, 39, 96, 20}}}},
        {"relaid-map-in-strip", {{"MAP", {369, 17, 120, 20}}, {"MAPNAME", {152, 19, 191, 13}}}},
    };
    for (const Relaid& layout_of : relaid) {
        const std::string as(layout_of.state);
        mp::Panel& panel = mp::multiplayer_panel();
        std::vector<std::pair<mp::Control*, mp::Control>> kept;
        for (const Moved& move : layout_of.moves) {
            mp::Control* moved = mp::panel_control(panel, move.name);
            require(moved != nullptr, "the room has no " + std::string(move.name));
            kept.emplace_back(moved, *moved);
            moved->x = static_cast<int16_t>(move.to.x);
            moved->y = static_cast<int16_t>(move.to.y);
            moved->width = static_cast<int16_t>(move.to.width);
            moved->height = static_cast<int16_t>(move.to.height);
        }
        panel.dirty = true;
        frames(2);
        for (const CheckWindow& window : kWindows)
            check_window(window, as, false);
        set_window(kWindows[0]);
        for (const auto& [moved, before] : kept) {
            moved->x = before.x;
            moved->y = before.y;
            moved->width = before.width;
            moved->height = before.height;
        }
        panel.dirty = true;
        frames(2);
        const kit::Rect back = window_rect(require_named(kView, "the button is not shown"));
        require(
            back.x == stood.x && back.y == stood.y && back.width == stood.width,
            "the button did not return beside the switch once the controls did (" + as + ")"
        );
    }
    std::cout << "guest mutators check: in rooms laid out as mods lay theirs out the button "
                 "meets no control and not the Enhanced Mode switch, and returns"
              << std::endl;
    // Give the guest a host pack between two network polls. Let the room
    // disable View Map itself and the layer read the new offer on each step.
    constexpr CheckWindow missing_windows[] = {{640, 480}, {1920, 1080}};
    for (const CheckWindow& window : missing_windows) {
        const std::string size = set_window(window);
        mp::Lobby& lobby = mp::multiplayer_lobby();
        const auto host = mp::lobby_host_slot(lobby);
        require(host != mp::kNoSlot, "the host has no seat");
        auto* info = mp::slot_info(lobby, host);
        const auto previous = *info;
        const auto records = lobby.presence_records;
        constexpr char pack_map[] = "isle_of_ashes@archipelago";
        std::memcpy(info->map_name, pack_map, sizeof pack_map);
        ++info->map_hash;
        oa::netgame::PresenceRecord record;
        record.map_pack = oa::netgame::PresenceMapPack{
            "archipelago", 3, {}, "example-maps", "http://127.0.0.1:1/maps.yaml", "Isles", "1.2"
        };
        auto& peer = lobby.presence_records;
        std::size_t written = 0;
        require(
            oa::netgame::encode_presence(
                record, peer.peer[host], sizeof peer.peer[host], &written
            ) == oa::netgame::WireError::ok,
            "the host's pack did not fit its record"
        );
        peer.peer_size[host] = static_cast<uint16_t>(written);
        peer.peer_id[host] = mp::slot_player(lobby, host).player_id;
        mp::Panel& panel = mp::multiplayer_panel();
        mp::lobby_update_status(lobby, panel);
        require(mp::panel_control(panel, "MAP")->grayed, "View Map is still enabled");
        mp::multiplayer_set_battle_room_focus(mp::panel_find(panel, "MESSAGE"));
        oa_layer().tick();
        const auto tap = [&](SDL_Keycode key, SDL_Scancode scan, SDL_Keymod mod) {
            SDL_Event event{};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = key;
            event.key.scancode = scan;
            event.key.mod = mod;
            event.key.down = true;
            dispatch_event(event, running);
            event.type = SDL_EVENT_KEY_UP;
            event.key.down = false;
            dispatch_event(event, running);
            require(running, "a key ended the run");
            oa_layer().tick();
        };
        const auto marked = [&](std::string_view name) {
            return require_named(name, std::string(name) + " is missing at " + size).focus_shown;
        };
        const auto limit = mp::multiplayer_battle_room_controls().size();
        for (std::size_t step = 0; step < limit && !marked("oa.get-map"); ++step)
            tap(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_NONE);
        require(marked("oa.get-map"), "Tab never marked GET MAP at " + size);
        capture("guest-mutators-get-map-" + size + ".png");
        tap(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_NONE);
        require(marked(kView) && !marked("oa.get-map"), "Tab missed Mutators at " + size);
        tap(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_NONE);
        require(mp::multiplayer_battle_room_focus() > 0, "Tab did not return to the room");
        tap(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_SHIFT);
        require(marked(kView), "Shift+Tab missed Mutators at " + size);
        tap(SDLK_TAB, SDL_SCANCODE_TAB, SDL_KMOD_SHIFT);
        require(marked("oa.get-map") && !marked(kView), "Shift+Tab missed GET MAP at " + size);
        tap(SDLK_RETURN, SDL_SCANCODE_RETURN, SDL_KMOD_NONE);
        LayerScreen* add = oa_layer().find("add-registry");
        require(add != nullptr, "Return on GET MAP did not offer Add registry");
        oa_layer().close(add);
        *info = previous;
        lobby.presence_records = records;
        mp::lobby_update_status(lobby, panel);
        oa_layer().tick();
        require(!named("oa.get-map"), "GET MAP stayed once the map returned");
        std::cout << "guest mutators check: " << size
                  << " Tab and Shift+Tab reach GET MAP and Mutators, Return offers Add registry"
                  << std::endl;
    }

    const auto press = [&](SDL_Keycode key, SDL_Scancode place) {
        SDL_Event event{};
        event.key.key = key;
        event.key.scancode = place;
        for (const bool down : {true, false}) {
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.down = down;
            dispatch_event(event, running);
            require(running, "a key ended the run");
        }
        frames(2);
    };
    const auto list_open = [&] {
        return oa_layer().find(oa::ui::mutator_picker::screen_name) != nullptr;
    };
    const auto parts = [&] {
        LayerScreen* row = oa_layer().find("get-mutators");
        require(row != nullptr, "the guest's row left the room");
        return row->display_list().items.size();
    };
    const auto focus_button = [&] {
        for (int32_t step = 0; step < 40; ++step) {
            if (oa_layer().find("get-mutators")->interaction().focused != kit::no_control)
                return;
            press(SDLK_TAB, SDL_SCANCODE_TAB);
        }
        require(false, "Tab does not reach the button");
    };
    focus_button();
    const std::size_t closed = parts();
    press(SDLK_F9, SDL_SCANCODE_F9);
    press(SDLK_F10, SDL_SCANCODE_F10);
    require(!list_open() && parts() == closed, "a key no command has did something");
    const fs::path keys_folder = user_folder() / "guest-room-keys";
    fs::create_directories(keys_folder);
    {
        std::ofstream out(keys_folder / "oakeys.yaml", std::ios::binary);
        out << "oakeys: 1\nid: guest-room-keys\nname: \"Guest room keys\"\nversion: \"1.0\"\n"
               "author: {name: \"Open Annihilation\"}\n"
               "description: \"Yes is F9 and Information is F10.\"\n"
               "tags: [window]\nbase: oa-default\nbindings:\n"
               "  ui.screen-yes: [\"F9\"]\n  ui.screen-info: [\"F10\"]\n";
        require(static_cast<bool>(out), "could not write the layout");
    }
    const std::string kept_keys = options_.keys;
    options_.keys = oa::platform::path_to_utf8(keys_folder);
    reload_key_bindings();
    ensure_key_bindings(false);
    require(key_bindings_refusal_.empty(), "the layout was refused: " + key_bindings_refusal_);
    press(SDLK_F10, SDL_SCANCODE_F10);
    require(parts() > closed, "Information's new key did not open the button's card");
    press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(joined() && parts() == closed, "Escape did not close the card alone");
    // The host plays none. The list opens once its records name one.
    press(SDLK_F9, SDL_SCANCODE_F9);
    require(!list_open(), "Yes opened a list for a host that plays no mutator");
    oa::netgame::PresenceLoadoutAssembly& shared =
        mp::multiplayer_lobby().presence_records.host_loadout;
    const oa::netgame::PresenceLoadoutAssembly none = shared;
    shared.mutators.resize(1);
    shared.mutators.front().id = "ridge-tough";
    shared.total = 1;
    press(SDLK_F9, SDL_SCANCODE_F9);
    require(list_open(), "Yes's new key did not open the host's mutators");
    shared = none;
    options_.keys = kept_keys;
    reload_key_bindings();
    std::cout << "guest mutators check: new keys for Yes and Information open the host's "
                 "mutators and the button's card"
              << std::endl;
    std::cout << "guest mutators check: passed" << std::endl;
}

} // namespace oa::app
