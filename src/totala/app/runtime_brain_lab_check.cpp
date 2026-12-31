// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-brain-lab: a Brain Lab match started from the menus. The Library's
// Brains tab opens the setup from the built-in player's OPEN IN BRAIN LAB,
// a third seat and a team are set, and START starts the match once the main
// menu is free. The setup's map is chosen in the map browser, by the keys
// and by the pointer: the setup shows its preview with every start position
// marked, the pointed or focused seat's own in its colour, random starts
// ringed, and a seat a map has no start position for. The match is
// watched: the whole map shows, every unit is a
// radar contact, Tab, Shift+Tab and Q step the views, and no click, box,
// key or start selects a seat's unit. Restart plays the setup again.
//
// The panels over the match: a seat bar row shows that seat's view, the
// clock pauses, steps one tick and runs to a tick by its buttons and its
// keys, the panels fit and nothing of theirs meets at 640x480, 1280x720,
// 1920x1080, 2560x1440 and 3840x2160, F10 hides them, and they step aside
// for the game menu. A click
// on a unit shows it in the unit inspector, whose fields are the match's own
// and fit beside the panels at each size, and the setup played to the same
// tick with a unit inspected and without digests alike. A second match seats
// a brain that prints, enters sections, has an order refused and stops: the
// console holds its lines and the stop's traceback, its filters show and
// hide kinds and seats, the seat bar marks the stop, and the timeline has
// each seat's points and the marks. A third match seats a brain that draws
// a line, a circle, text and a mark each turn: the battlefield shows its
// last turn's shapes in their colours, the drawing key and the console's
// seat filter hide them, a turn that draws too many has its count in the
// console, and the setup played to the same tick with the drawing shown and
// hidden digests alike. A fourth match seats an installed brain: the editor
// opens its Workbench copy, typing edits it, a save with a mistake marks the
// line, and the installed brain stays as it was; the saved copy offers a
// reload, a change from another editor reaches the editor, and R reloads
// the seat mid-match, start receiving what the old code's save kept. The
// match the reload changed, played again from tick 0 to a tick it passed,
// reaches the digest it had there, and a press on the timeline replays too.
// A click on the chatty brain's stop opens its source line in the editor.
// The editor leaves the keys to the match until a click gives its lines the
// keys, so E and R stay Brain Lab's; its fold keys and fold marks fold and
// unfold the keeper's blocks, a fold surviving a save and a change from
// another editor; Find opens the fold holding its words and scrolls them
// into view; a replay keeps the camera, the seat's view and the console's
// filters, and lights no Reload brain for files unchanged since the reload.
// A fifth match seats a brain that calls brain.debug.pause: the match
// stops at the end of that tick with the editor at the calling line and
// every call listed; Ignore pauses runs past them, each still in the
// console; and the match played and replayed with its pauses ignored or
// stopping reaches the same digests.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab_desk.hpp"

#include "map_pack_check_packs.hpp"
#include "map_packs.hpp"
#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab/editor.hpp"
#include "oa/app/brain_lab/inspector.hpp"
#include "oa/app/brain_seats.hpp"
#include "oa/app/brain_lab/panels.hpp"
#include "oa/app/brain_lab/setup.hpp"
#include "oa/app/brain_lab/streams.hpp"
#include "oa/app/package_install/oamap.hpp"
#include "oa/core/unit.h"
#include "oa/core/world.h"
#include "oa/formats/cob.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/ground_orders/ground_runtime.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/map_browser/model.hpp"
#include "oa/ui/pad_controls.hpp"
#include "oa_layer.hpp"
#include "oa_layer_check.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace layout = oa::ui::display_layout;
namespace renderer = oa::ui::frontend_renderer;

/// The frames the check waits for the match to start after START.
constexpr int kStartFrames = 240;
/// The frames the check waits for a run to a tick to arrive.
constexpr int kRunFrames = 600;
/// The ticks the brain match plays: past its prints, refusal and stop.
constexpr uint32_t kBrainTicks = 150;
/// The ticks the setup plays with a unit inspected, and again without:
/// past the built-in players' first orders.
constexpr uint32_t kInspectTicks = 120;
/// The order records the check reads of a queue.
constexpr std::size_t kQueueRead = 32;
/// The ticks the drawing brain plays before its drawing is looked at.
constexpr uint32_t kPaintTicks = 40;
/// The ticks the drawing brain's setup plays with its drawing shown, and
/// again hidden.
constexpr uint32_t kDrawnTicks = 120;

/// The brain the panels' second match seats: it prints, enters sections,
/// gives one order its commander cannot carry out, and stops at tick 95.
constexpr std::string_view kChattyManifest = R"(oabrain: 1
id: chatty
name: "Print and stop example"
version: "1.0"
author:
  name: "Brain Lab check"
description: "Prints, enters sections, is refused once and stops."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
)";
constexpr std::string_view kChattyScript = R"(local hooks = {}
function hooks.onTick(tick)
  brain.section("watch")
  if tick > 0 and tick % 30 == 0 then
    print("chatty tick " .. tick)
  end
  if tick == 45 then
    brain.section("refuse")
    local unit = me:units()[1]
    if unit ~= nil and unit.type ~= nil then
      unit:build(unit.type, { x = unit.x, z = unit.z })
    end
  end
  if tick == 95 then
    error("chatty stops here")
  end
end
return hooks
)";

/// The brain the panels' third match seats: each turn it draws a red line
/// east of its commander, a green circle round it, yellow text above it
/// and a mark on it, and on tick 20 more circles than a turn keeps.
constexpr std::string_view kPainterManifest = R"(oabrain: 1
id: painter
name: "Drawing example"
version: "1.0"
author:
  name: "Brain Lab check"
description: "Draws a line, a circle, text and a mark each turn."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
)";
constexpr std::string_view kPainterScript = R"(local hooks = {}
function hooks.onTick(tick)
  local lead = me:units()[1]
  if lead ~= nil then
    local at = { x = lead.x, z = lead.z }
    brain.debug.line(at, { x = lead.x + 160, z = lead.z }, 0xff0000)
    brain.debug.circle(at, 96, 0x00ff00)
    brain.debug.text({ x = lead.x, z = lead.z - 72 }, "painter " .. tick, 0xffff00)
    brain.debug.mark(lead, "lead")
  end
  if tick == 20 then
    for index = 1, 300 do
      brain.debug.circle({ x = 64 + index, z = 64 }, 4)
    end
  end
end
return hooks
)";

/// The installed brain the editor's part opens: it counts its turns, and
/// keeps the count through save and start.
constexpr std::string_view kKeeperManifest = R"(oabrain: 1
id: lab-keeper
name: "Save and reload example"
version: "1.0"
author:
  name: "Brain Lab check"
description: "Counts its turns and keeps the count through a reload."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
)";
constexpr std::string_view kKeeperScript = R"(local hooks = {}
local count = 0
function hooks.start(game, me, saved)
  if saved ~= nil then
    count = saved.count
    print("keeper resumes at " .. count)
  end
end
function hooks.onTick(tick)
  count = count + 1
end
function hooks.save()
  return { count = count }
end
return hooks
)";
/// The line the editor's part types into the keeper as its third, first
/// with a mistake and then without.
constexpr std::string_view kKeeperMistake = "local mistake = = 1";
constexpr std::string_view kKeeperEdit = "print(\"keeper edited\")";
/// The comment another editor adds to the keeper's copy.
constexpr std::string_view kKeeperOutside = "changed outside";
/// The ticks the keeper plays before it is edited and reloaded.
constexpr uint32_t kKeeperTicks = 60;
/// The tick the keeper's match is replayed to, after its reload.
constexpr uint32_t kReplayTick = 120;
/// The line of the chatty brain's error.
constexpr std::size_t kChattyStopLine = 15;

/// The brain the pauses' part seats: it calls brain.debug.pause twice on
/// tick 30, on lines 4 and 5, and once on tick 50, on line 8.
constexpr std::string_view kPauserManifest = R"(oabrain: 1
id: pauser
name: "Pause example"
version: "1.0"
author:
  name: "Brain Lab check"
description: "Pauses Brain Lab twice on tick 30 and once on tick 50."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
)";
constexpr std::string_view kPauserScript = R"(local hooks = {}
function hooks.onTick(tick)
  if tick == 30 then
    brain.debug.pause("first stop")
    brain.debug.pause()
  end
  if tick == 50 then
    brain.debug.pause("second stop " .. tick)
  end
end
return hooks
)";
/// The ticks the pauser pauses on.
constexpr uint32_t kPauserFirstTick = 30;
constexpr uint32_t kPauserSecondTick = 50;

/// Primary on this platform: Command on a Mac, Ctrl elsewhere.
#ifdef SDL_PLATFORM_MACOS
constexpr SDL_Keymod kPrimaryModifier = SDL_KMOD_LGUI;
#else
constexpr SDL_Keymod kPrimaryModifier = SDL_KMOD_LCTRL;
#endif

/// Throws when a step of the check failed.
///
/// @param ok the step held
/// @param what the step
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("brain lab check: " + std::string(what));
}

} // namespace

void Runtime::check_brain_lab() {
    require(sdl_.window != nullptr, "the check needs the SDL presenter");
    bool running = true;
    const auto frame = [&] {
        run_frame(running);
        require(running, "a frame ended the run");
    };
    const auto frames = [&](int count) {
        for (int index = 0; index < count; ++index)
            frame();
    };
    const auto tap = [this](SDL_Keycode code, SDL_Keymod modifiers = SDL_KMOD_NONE) {
        bool going = true;
        for (const bool down : {true, false}) {
            SDL_Event event{};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.windowID = SDL_GetWindowID(sdl_.window);
            event.key.key = code;
            event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
            event.key.mod = modifiers;
            event.key.down = down;
            dispatch_event(event, going);
        }
        require(going, "a key ended the run");
    };
    const auto named = [this](std::string_view name) -> std::optional<AutomationControl> {
        std::vector<AutomationControl> controls;
        oa_layer().automation_controls(controls);
        for (const AutomationControl& control : controls)
            if (control.name == name && control.visible && control.window_width > 0 &&
                control.window_height > 0)
                return control;
        return std::nullopt;
    };
    const auto click_at = [this](layout::Point pixel) {
        for (const SDL_EventType type :
             {SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event event = window_pointer_event(
                sdl_.window,
                sdl_.renderer,
                type,
                pixel,
                type == SDL_EVENT_MOUSE_MOTION ? 0 : SDL_BUTTON_LEFT
            );
            bool going = true;
            dispatch_event(event, going);
            require(going, "a click ended the run");
        }
    };
    const auto click_named = [&](std::string_view name) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), std::string(name) + " is not shown");
        click_at(
            {control->window_x + control->window_width / 2,
             control->window_y + control->window_height / 2}
        );
        frame();
    };
    // A press on a named control, a move by some window pixels and the
    // release: a drag of one of the panels' handles.
    const auto drag_named = [&](std::string_view name, int32_t across, int32_t down) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), std::string(name) + " is not shown");
        const layout::Point from{
            control->window_x + control->window_width / 2,
            control->window_y + control->window_height / 2
        };
        constexpr int kSteps = 4;
        const auto send = [&](SDL_EventType type, layout::Point pixel) {
            SDL_Event event = window_pointer_event(
                sdl_.window,
                sdl_.renderer,
                type,
                pixel,
                type == SDL_EVENT_MOUSE_MOTION ? 0 : SDL_BUTTON_LEFT
            );
            bool going = true;
            dispatch_event(event, going);
            require(going, "a drag ended the run");
        };
        send(SDL_EVENT_MOUSE_MOTION, from);
        send(SDL_EVENT_MOUSE_BUTTON_DOWN, from);
        for (int step = 1; step <= kSteps; ++step)
            send(
                SDL_EVENT_MOUSE_MOTION,
                {from.x + across * step / kSteps, from.y + down * step / kSteps}
            );
        send(SDL_EVENT_MOUSE_BUTTON_UP, {from.x + across, from.y + down});
        frames(2);
    };
    // Two presses on a named control that land as one.
    const auto double_click_named = [&](std::string_view name) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), std::string(name) + " is not shown");
        const layout::Point at{
            control->window_x + control->window_width / 2,
            control->window_y + control->window_height / 2
        };
        for (const uint8_t clicks : {uint8_t{1}, uint8_t{2}})
            for (const SDL_EventType type :
                 {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
                SDL_Event event =
                    window_pointer_event(sdl_.window, sdl_.renderer, type, at, SDL_BUTTON_LEFT);
                event.button.clicks = clicks;
                bool going = true;
                dispatch_event(event, going);
                require(going, "a double click ended the run");
            }
        frames(2);
    };
    // How the panels were left, as the check's preferences keep it.
    const auto kept_layout = [this] {
        const auto kept = preference_values_.find(std::string(brain_lab_panels::memory_key));
        return kept == preference_values_.end() ? std::string() : kept->second;
    };
    const auto panel_collapsed = [this](brain_lab_panels::LabPanel panel) {
        return brain_lab().state().panel_memory.collapsed[static_cast<std::size_t>(panel)];
    };
    const auto top_is = [this](std::string_view name) {
        const LayerScreen* top = oa_layer().top();
        return top != nullptr && top->name() == name;
    };
    // The window's frame, as --snapshot keeps it: the stem, a word, .ppm.
    const auto snapshot = [&](std::string_view word) {
        if (options_.snapshot.empty())
            return;
        renderer::Surface presented;
        capture_frame_ = &presented;
        render();
        capture_frame_ = nullptr;
        const fs::path stem = options_.snapshot.parent_path() / options_.snapshot.stem();
        write_ppm(fs::path(stem) += "-" + std::string(word) + ".ppm", presented);
    };
    const auto window_of = [&](int width, int height) {
        require(
            SDL_SetWindowSize(sdl_.window, width, height) && SDL_SyncWindow(sdl_.window),
            "the window did not take " + std::to_string(width) + 'x' + std::to_string(height)
        );
        apply_output_mode();
        frames(2);
    };
    // Every control of the setup lies inside it, and no two meet.
    const auto laid_out_whole = [&](std::string_view size) {
        const LayerScreen* setup = oa_layer().find("brain-lab");
        require(setup != nullptr, "the setup is not open");
        const LayerPlacement placed = setup->placement(oa_layer().view());
        require(placed.points_width > 0 && placed.points_height > 0, "the setup is not placed");
        const oa::ui::kit::DisplayList list = setup->display_list();
        for (const oa::ui::kit::Control& control : list.controls) {
            const oa::ui::kit::Rect& rect = control.rect;
            require(
                rect.x >= 0 && rect.y >= 0 && rect.x + rect.width <= placed.points_width &&
                    rect.y + rect.height <= placed.points_height,
                control.name + " lies outside the setup at " + std::string(size)
            );
            for (const oa::ui::kit::Control& other : list.controls) {
                if (&other == &control)
                    continue;
                const oa::ui::kit::Rect& with = other.rect;
                const bool meet = rect.x < with.x + with.width && with.x < rect.x + rect.width &&
                                  rect.y < with.y + with.height && with.y < rect.y + rect.height;
                require(!meet, control.name + " meets " + other.name + " at " + std::string(size));
            }
        }
        snapshot("setup-" + std::string(size));
    };

    load(Screen::main_menu);
    frames(4);
    require(screen_ == Screen::main_menu, "the main menu did not open");

    // Library › Brains › the built-in player › OPEN IN BRAIN LAB.
    open_library(oa::ui::library::Tab::brains);
    frames(2);
    require(top_is("library"), "the Library did not open on Brains");
    click_named("oa.library.row.built-in");
    if (!named("oa.library.action.open-in-brain-lab") && named("oa.library.action"))
        click_named("oa.library.action");
    click_named("oa.library.action.open-in-brain-lab");
    require(top_is("brain-lab"), "OPEN IN BRAIN LAB did not open the setup");
    std::cout << "brain lab check: the setup opened from the Library\n";

    // A third seat, and the second seat on team 1.
    const BrainLabSetup& shown = brain_lab().state().setup;
    require(shown.seats.size() == 2, "the setup did not open on two seats");
    require(brain_lab_seat_builtin(shown.seats[0].brain), "seat 1 is not the built-in player");
    click_named("oa.brain-lab.seats.more");
    require(shown.seats.size() == 3, "MORE did not add a seat");
    click_named("oa.brain-lab.seat.2.team");
    require(shown.seats[1].team == 1, "the second seat's team did not step to 1");
    require(named("oa.brain-lab.seat.3.player").has_value(), "the third seat is not shown");
    require(!named("oa.brain-lab.problem").has_value(), "the setup says START is off");
    std::cout << "brain lab check: three seats, the second on team 1\n";

    // The map: Choose map opens the map browser over the setup, on the
    // setup's map; Select hands the chosen card back as the setup's map,
    // with its preview, its start positions and the pointed seat's own.
    namespace setup_window = oa::app::brain_lab_setup;
    namespace kit = oa::ui::kit;
    const std::string first_map = shown.map;
    const auto setup_list = [&] {
        const LayerScreen* lab = oa_layer().find("brain-lab");
        require(lab != nullptr, "the setup is not open");
        return lab->display_list();
    };
    const auto setup_text = [&](std::string_view name) {
        for (const kit::Control& control : setup_list().controls)
            if (control.name == name)
                return control.text;
        return std::string();
    };
    const auto hover_named = [&](std::string_view name) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), std::string(name) + " is not shown");
        SDL_Event event = window_pointer_event(
            sdl_.window,
            sdl_.renderer,
            SDL_EVENT_MOUSE_MOTION,
            {control->window_x + control->window_width / 2,
             control->window_y + control->window_height / 2},
            0
        );
        bool going = true;
        dispatch_event(event, going);
        require(going, "a pointer move ended the run");
        frame();
    };
    // Searches the open browser and selects the one card left: returns its map.
    const auto pick_map = [&](std::string_view search) {
        click_named("oa.brain-lab.map.choose");
        require(top_is("map-browser"), "Choose map did not open the map browser");
        LayerScreen* browser = oa_layer().top();
        click_named("oa.maps-search");
        oa_layer().take_answer(*browser, browser->text(search), 0);
        frames(1);
        std::vector<std::string> cards;
        for (const kit::Control& control : browser->display_list().controls)
            if (control.name.starts_with("maps-card-"))
                cards.push_back(control.text);
        require(
            cards.size() == 1, "the search for " + std::string(search) + " does not leave one map"
        );
        click_named("oa.maps-card-" + oa::ui::map_browser::card_word(cards.front()));
        click_named("oa.maps-select");
        frames(2);
        require(top_is("brain-lab"), "Select did not go back to the setup");
        require(shown.map == cards.front(), "the setup did not take " + cards.front());
        return cards.front();
    };
    // The game palette, for the seats' colours.
    const oa::PaletteBytes palette = load_active_palette(assets_);
    const auto colour_of = [&](std::size_t seat) {
        const std::size_t entry =
            std::size_t{oa::ui::hud::colour_dot_index(static_cast<uint8_t>(seat))} * 4;
        return kit::Colour{palette[entry], palette[entry + 1], palette[entry + 2]};
    };
    // Where a seat's start position shows on the preview, read from the
    // map's own files: its schema for the seat count and its size.
    const auto expected_dot = [&](std::size_t seat) {
        const std::string base = "maps/" + shown.map;
        const std::optional<oa::AssetData> settings = assets_.read_if_present(base + ".ota");
        require(settings.has_value(), shown.map + "'s settings are not there");
        const oa::formats::ota::ParseResult parsed = oa::formats::ota::parse(
            std::string_view(
                reinterpret_cast<const char*>(settings->bytes.data()), settings->bytes.size()
            )
        );
        require(parsed.ok(), shown.map + "'s settings do not read");
        const oa::formats::ota::Schema* schema = oa::formats::ota::select_multiplayer_schema(
            *parsed.metadata, static_cast<int32_t>(shown.seats.size())
        );
        require(schema != nullptr, shown.map + " has no schema");
        const oa::formats::ota::StartPosition* own = nullptr;
        for (const oa::formats::ota::StartPosition& position : schema->start_positions)
            if (position.index == static_cast<int32_t>(seat))
                own = &position;
        require(own != nullptr, shown.map + " has no start position " + std::to_string(seat + 1));
        struct Terrain {
            const oa::AssetStore* store{}; ///< the game's files
            std::string path{};            ///< the terrain file
        } terrain{&assets_, base + ".tnt"};
        const oa::formats::tnt::MapFileReader reader{
            &terrain, [](void* context, uint32_t offset, void* out, uint32_t size) {
                const auto& open = *static_cast<const Terrain*>(context);
                return open.store->read_chunk(
                    open.path, offset, std::span<uint8_t>(static_cast<uint8_t*>(out), size)
                );
            }
        };
        oa::formats::tnt::RadarPicture radar;
        int32_t wide = 0;
        int32_t high = 0;
        require(
            oa::formats::tnt::load_radar_picture(reader, radar, &wide, &high),
            shown.map + "'s terrain does not read"
        );
        const kit::DisplayList list = setup_list();
        const kit::Control* preview = kit::control_of(list, setup_window::map_preview);
        require(preview != nullptr, "the setup shows no preview");
        return setup_window::start_point(
            setup_window::map_area(preview->rect, wide, high), wide, high, own->x, own->z
        );
    };
    // The dots the setup draws in a seat's colour on its preview.
    const auto dots_of = [&](std::size_t seat) {
        const kit::DisplayList list = setup_list();
        const kit::Control* preview = kit::control_of(list, setup_window::map_preview);
        require(preview != nullptr, "the setup shows no preview");
        std::vector<kit::Rect> dots;
        for (const kit::Item& item : list.items)
            if (item.role == kit::Role::fill && item.colour == colour_of(seat) &&
                kit::contains(preview->rect, {item.rect.x, item.rect.y}))
                dots.push_back(item.rect);
        return dots;
    };
    const auto marks_on = [&](kit::Role role) {
        std::size_t count = 0;
        const kit::DisplayList list = setup_list();
        const kit::Control* preview = kit::control_of(list, setup_window::map_preview);
        // A faint mark's dark edge is not counted.
        for (const kit::Item& item : list.items)
            if (preview != nullptr && item.role == role && item.colour != kit::colour::edge_dark &&
                kit::contains(preview->rect, {item.rect.x, item.rect.y}))
                ++count;
        return count;
    };
    // The setup opens on its map's preview, every start position marked.
    {
        const kit::DisplayList list = setup_list();
        const kit::Control* preview = kit::control_of(list, setup_window::map_preview);
        require(preview != nullptr && preview->name == "brain-lab.map", "the setup shows no map");
        bool picture = false;
        for (const kit::Item& item : list.items)
            picture = picture || (item.role == kit::Role::picture &&
                                  item.rect.x == preview->rect.x && item.rect.y == preview->rect.y);
        require(picture, "the setup does not show " + first_map + "'s preview");
        require(marks_on(kit::Role::blend) > 0, "the preview marks no start position");
    }
    hover_named("oa.brain-lab.seats");
    snapshot("setup-map");
    // The keys: Tab reaches Choose map, Enter opens the browser on the
    // setup's map, Escape goes back with the map as it was.
    for (int step = 0; step < 64; ++step) {
        const kit::Interaction keys = oa_layer().find("brain-lab")->interaction();
        if (keys.focused == setup_window::choose_map && keys.focus_shown)
            break;
        tap(SDLK_TAB);
    }
    tap(SDLK_RETURN);
    frames(1);
    require(top_is("map-browser"), "Enter on Choose map did not open the map browser");
    {
        bool lab_header = false;
        for (const kit::Item& item : oa_layer().top()->display_list().items)
            if (const auto* look = std::get_if<kit::HeaderLook>(&item.look))
                lab_header = look->version.starts_with("Brain Lab");
        require(lab_header, "the map browser does not say Brain Lab opened it");
        const std::optional<AutomationControl> select = named("oa.maps-select");
        require(
            select.has_value() && select->enabled, "the map browser did not open on the setup's map"
        );
    }
    // The cards in view decode a few a frame.
    frames(30);
    snapshot("picker");
    tap(SDLK_ESCAPE);
    frames(1);
    require(
        top_is("brain-lab") && shown.map == first_map, "Escape did not leave the map as it was"
    );
    // The find key opens it too, as on the skirmish's map list: Cmd+F on a
    // Mac, Ctrl+F elsewhere; and so does the controller's Y.
#ifdef SDL_PLATFORM_MACOS
    constexpr SDL_Keymod find_modifier = SDL_KMOD_LGUI;
#else
    constexpr SDL_Keymod find_modifier = SDL_KMOD_LCTRL;
#endif
    tap(SDLK_F, find_modifier);
    frames(1);
    require(top_is("map-browser"), "the find key did not open the map browser");
    tap(SDLK_ESCAPE);
    frames(1);
    {
        LayerScreen* lab = oa_layer().find("brain-lab");
        require(lab != nullptr && top_is("brain-lab"), "Escape did not go back to the setup");
        oa_layer().take_answer(
            *lab, lab->pad_action(oa::ui::pad_controls::Action::library_search), 0
        );
        frames(1);
        require(top_is("map-browser"), "the controller's Y did not open the map browser");
        tap(SDLK_ESCAPE);
        frames(1);
        require(top_is("brain-lab"), "Escape did not go back to the setup");
    }
    std::cout << "brain lab check: the keys open the map browser over the setup\n";
    // The pointer: a 10-player map chosen by its picture.
    const std::string ten_map = pick_map("Coremageddon");
    require(marks_on(kit::Role::blend) == 10, ten_map + "'s ten start positions are not marked");
    require(
        setup_text("brain-lab.map.starts").starts_with("10 start positions"),
        "the setup does not count " + ten_map + "'s start positions"
    );
    // Pointing at seat 2 marks StartPos2 in its colour and names it.
    hover_named("oa.brain-lab.seat.2.player");
    require(
        setup_text("brain-lab.map.starts") == "Seat 2 starts at position 2.",
        "pointing at seat 2 reads \"" + setup_text("brain-lab.map.starts") + "\""
    );
    {
        const kit::Point at = expected_dot(1);
        const std::vector<kit::Rect> dots = dots_of(1);
        require(
            dots.size() == 1 && kit::contains(dots.front(), at),
            "seat 2's start position is not marked in its colour at StartPos2"
        );
        require(dots_of(0).empty(), "seat 1's start position is marked while seat 2 is pointed at");
    }
    snapshot("setup-hover");
    std::cout << "brain lab check: the browser chose " << ten_map
              << ", and pointing at seat 2 marks its start position\n";
    // The focus points as the pointer does: Tab to seat 3's side.
    hover_named("oa.brain-lab.seats");
    for (int step = 0; step < 64; ++step) {
        const kit::Interaction keys = oa_layer().find("brain-lab")->interaction();
        if (keys.focused == setup_window::seat_control(2, setup_window::SeatPart::side) &&
            keys.focus_shown)
            break;
        tap(SDLK_TAB);
    }
    require(
        setup_text("brain-lab.map.starts") == "Seat 3 starts at position 3." &&
            dots_of(2).size() == 1 && kit::contains(dots_of(2).front(), expected_dot(2)),
        "the focus on seat 3 does not mark its start position"
    );
    std::cout << "brain lab check: the focus marks the focused seat's start position\n";
    // Random starts: the line says so, and the pointed seat rings each position.
    const uint32_t location = preferences_.skirmish_location;
    preferences_.skirmish_location = 0;
    hover_named("oa.brain-lab.seat.1.player");
    hover_named("oa.brain-lab.seat.2.player");
    {
        std::size_t rings = 0;
        for (const kit::Item& item : setup_list().items)
            if (item.role == kit::Role::outline && item.colour == colour_of(1))
                ++rings;
        require(
            setup_text("brain-lab.map.starts") == "Seat 2 starts at one of these 10, at random." &&
                rings == 10 && dots_of(1).empty(),
            "random starts are not shown as random"
        );
    }
    snapshot("setup-random");
    preferences_.skirmish_location = location;
    hover_named("oa.brain-lab.seat.1.player");
    std::cout << "brain lab check: random start positions say so\n";
    // Ten seats fit the window at each size, and the setup comes back to three.
    for (int more = 0; more < 7; ++more)
        click_named("oa.brain-lab.seats.more");
    require(shown.seats.size() == 10, "MORE did not reach ten seats");
    require(
        !named("oa.brain-lab.seats.more").has_value() || !named("oa.brain-lab.seats.more")->enabled,
        "MORE stays on at ten seats"
    );
    window_of(3840, 2160);
    laid_out_whole("3840x2160");
    window_of(2560, 1440);
    laid_out_whole("2560x1440");
    window_of(1920, 1080);
    laid_out_whole("1920x1080");
    window_of(1280, 720);
    laid_out_whole("1280x720");
    window_of(kCanvasWidth, kCanvasHeight);
    laid_out_whole("640x480");
    std::cout << "brain lab check: ten seats fit the setup at five window sizes\n";
    // A map for eight players at most, with ten seats: START is off, seats
    // 9 and 10 are marked, and pointing at one says it cannot play there.
    // Every start position of the map still shows.
    pick_map("Canal Crossing");
    hover_named("oa.brain-lab.seat.9");
    bool locked_label = false;
    for (const kit::Item& item : setup_list().items)
        locked_label = locked_label || (item.role == kit::Role::text && item.text == "Seat 9" &&
                                        item.colour == kit::colour::lock);
    require(
        setup_text("brain-lab.problem") == "This map has start positions for 8 players." &&
            setup_text("brain-lab.map.starts") ==
                "This map takes 8 players at most, so seat 9 cannot play." &&
            locked_label && dots_of(8).empty() && marks_on(kit::Role::blend) == 10,
        "seat 9 on a map of eight start positions is not shown as having none: \"" +
            setup_text("brain-lab.problem") + "\", \"" + setup_text("brain-lab.map.starts") +
            "\", " + std::to_string(dots_of(8).size()) + " dots, " +
            std::to_string(marks_on(kit::Role::blend)) + " marks"
    );
    {
        const std::optional<AutomationControl> start = named("oa.brain-lab.start");
        require(start.has_value() && !start->enabled, "START is on with too few start positions");
    }
    snapshot("setup-few-starts");
    std::cout << "brain lab check: a seat past the players a map takes says so\n";
    for (int fewer = 0; fewer < 7; ++fewer)
        click_named("oa.brain-lab.seats.fewer");
    require(shown.seats.size() == 3, "FEWER did not come back to three seats");
    // An installed pack's map, two start positions: read from its folder
    // without mounting it, its preview and both positions show, and seat 3
    // has none.
    if (options_.user_folder && !user_folder_.empty()) {
        const auto models = assets_.list_effective("objects3d", ".3do", false);
        require(!models.empty(), "the game has no model for the check pack's feature");
        write_map_pack_check_packs(
            user_folder_ / std::string(package_install::oamap::maps_folder_name),
            oa::platform::path_to_utf8(oa::platform::path_from_utf8(models.front()).stem())
        );
        map_packs().refresh();
        require(
            map_packs().find(map_pack_check_fitting_map) != nullptr,
            "the check pack is not installed"
        );
        const std::string pack_map = pick_map(map_pack_check_fitting_map);
        hover_named("oa.brain-lab.seat.3");
        bool picture = false;
        {
            const kit::DisplayList list = setup_list();
            const kit::Control* preview = kit::control_of(list, setup_window::map_preview);
            for (const kit::Item& item : list.items)
                picture = picture || (preview != nullptr && item.role == kit::Role::picture &&
                                      item.rect.x == preview->rect.x);
        }
        require(
            pack_map == map_pack_check_fitting_map && picture && marks_on(kit::Role::blend) == 2 &&
                setup_text("brain-lab.map.starts") == "Seat 3 has no start position on this map." &&
                dots_of(2).empty() && !named("oa.brain-lab.start")->enabled &&
                !assets_.pack_layer_mounted(),
            "the pack map's preview and start positions do not show: \"" +
                setup_text("brain-lab.map.starts") + "\", " +
                std::to_string(marks_on(kit::Role::blend)) + " marks"
        );
        hover_named("oa.brain-lab.seat.2");
        require(dots_of(1).size() == 1, "seat 2's start position on the pack map is not marked");
        snapshot("setup-pack");
        std::cout << "brain lab check: a pack map shows its preview and start positions\n";
    }
    if (shown.map != first_map)
        pick_map(first_map);
    const std::string lab_map = shown.map;

    click_named("oa.brain-lab.start");
    require(
        oa_layer().find("brain-lab") == nullptr && oa_layer().find("library") == nullptr,
        "START did not close the setup and the Library"
    );
    for (int index = 0; index < kStartFrames && !brain_lab_running(); ++index)
        frame();
    require(brain_lab_running() && screen_ == Screen::match, "the match did not start");
    std::cout << "brain lab check: the match started\n";

    // The watcher's view: the whole map, every unit a contact, no seat's.
    require(
        match_->slotless_viewer() == oa::sim::match_runtime::SlotlessViewer::watcher &&
            match_->slotless_full_radar() && local_player_watches(),
        "the match is not watched"
    );
    require(
        watched_player_ == OA_PLAYER_COUNT && watched_sight_ == WatchedSight::whole_map,
        "the match does not open on the whole map"
    );
    require(!has_local_selection(), "the first seat's commander is selected");
    snapshot("match-whole-map");
    for (uint8_t player = 0; player < 3; ++player)
        require(
            match_->state().game.players[player].status == OA_PLAYER_STATUS_COMPUTER,
            "a seat is not a computer player"
        );
    require(
        match_->state().game.players[3].in_use == 0 ||
            match_->state().game.players[3].status != OA_PLAYER_STATUS_COMPUTER,
        "a fourth seat plays"
    );

    // No click, box or key selects a seat's unit.
    const int32_t middle_x = kBattlefieldLeft + kBattlefieldWidth / 2;
    const int32_t middle_y = kBattlefieldTop + 200;
    handle_match_left_click(static_cast<float>(middle_x), static_cast<float>(middle_y), 1);
    box_select_units(kBattlefieldLeft, kBattlefieldTop, kCanvasWidth, kCanvasHeight, false);
    select_match_unit(static_cast<float>(middle_x), static_cast<float>(middle_y), 1);
    tap(SDLK_A, SDL_KMOD_CTRL);
    tap(SDLK_C, SDL_KMOD_CTRL);
    frame();
    require(!has_local_selection(), "a click, a box or a key selected a seat's unit");
    std::cout << "brain lab check: nothing selects a seat's unit\n";

    // Tab and Shift+Tab step the seats' views, and Q shows the whole map.
    // A view is what the person is shown: the match keeps the watcher's
    // viewpoint and radar whichever seat's view shows.
    tap(SDLK_TAB);
    snapshot("match-seat-1");
    require(
        watched_player_ == 0 && match_view_player() == 0 && watched_sight_ == WatchedSight::player,
        "Tab did not show seat 1's view"
    );
    tap(SDLK_TAB);
    require(watched_player_ == 1 && match_view_player() == 1, "Tab did not show seat 2's view");
    require(
        match_->state().game.viewpoint_player == match_local_player_ &&
            match_->slotless_full_radar(),
        "a seat's view changed the match's viewpoint"
    );
    tap(SDLK_TAB, SDL_KMOD_SHIFT);
    require(watched_player_ == 0, "Shift+Tab did not show seat 1's view");
    tap(SDLK_TAB);
    tap(SDLK_TAB);
    tap(SDLK_TAB);
    require(watched_player_ == OA_PLAYER_COUNT, "Tab past the last seat did not show the map");
    tap(SDLK_TAB);
    tap(SDLK_Q);
    require(
        watched_player_ == OA_PLAYER_COUNT && watched_sight_ == WatchedSight::whole_map &&
            match_->slotless_full_radar(),
        "Q did not show the whole map"
    );
    std::cout << "brain lab check: the views step and the whole map comes back\n";

    // The match plays.
    const uint32_t before = match_->state().game.tick;
    const GrantedTicks played = run_granted_ticks(60, false);
    require(played.ran > 0 && match_->state().game.tick > before, "the match did not play");
    require(!has_local_selection(), "a tick selected a seat's unit");
    std::cout << "brain lab check: the match played to tick " << match_->state().game.tick << '\n';

    // Restart plays the setup again from its start.
    restart_match();
    require(
        brain_lab_running() && match_ != nullptr && match_->state().game.tick < before + 60 &&
            match_->slotless_viewer() == oa::sim::match_runtime::SlotlessViewer::watcher,
        "Restart did not play the setup again"
    );
    require(brain_lab().state().setup.seats.size() == 3, "Restart lost the setup's seats");
    std::cout << "brain lab check: Restart played the setup again\n";

    // The panels: the seat bar, the clock, the console and the timeline.
    frames(2);
    require(oa_layer().find(brain_lab_panels::screen_name) != nullptr, "the panels did not open");
    const std::string panels = "oa." + std::string(brain_lab_panels::screen_name) + ".";
    for (const char* part :
         {"seat.1",
          "seat.3",
          "whole-map",
          "pause",
          "step",
          "run-to",
          "run",
          "kind.print",
          "kind.stops",
          "seats.all",
          "seats.3",
          "console",
          "timeline"})
        require(named(panels + part).has_value(), panels + part + " is not shown");
    require(!named(panels + "seat.4").has_value(), "the seat bar has a fourth row");
    // A seat's view moves the camera onto the seat when none of its units
    // is in the picture, and leaves it where it is when one is.
    const auto seat_in_picture = [this](uint8_t seat) {
        for (std::size_t index = 1; index < match_->world().slots.size(); ++index) {
            const auto& slot = match_->world().slots[index];
            if (slot.unit == nullptr || slot.record.type_index == 0 ||
                slot.record.owner_index != seat)
                continue;
            const int32_t x = static_cast<int32_t>(slot.unit->position[0] >> 16);
            const int32_t z = static_cast<int32_t>(slot.unit->position[2] >> 16);
            if (x >= match_camera_x_ && x < match_camera_x_ + visible_map_width() &&
                z >= match_camera_z_ && z < match_camera_z_ + visible_map_height())
                return true;
        }
        return false;
    };
    const bool seat_two_away = !seat_in_picture(1);
    const std::array<int32_t, 2> seat_one_camera{match_camera_x_, match_camera_z_};
    click_named(panels + "seat.2");
    require(
        watched_player_ == 1 && watched_sight_ == WatchedSight::player,
        "seat 2's row did not show seat 2's view"
    );
    require(seat_in_picture(1), "seat 2's view left the camera off seat 2's units");
    if (seat_two_away)
        require(
            match_camera_x_ != seat_one_camera[0] || match_camera_z_ != seat_one_camera[1],
            "seat 2's view left the camera where it was"
        );
    // A view of a seat whose units are in the picture keeps the camera.
    const std::array<int32_t, 2> seat_two_camera{match_camera_x_, match_camera_z_};
    click_named(panels + "whole-map");
    click_named(panels + "seat.2");
    require(
        match_camera_x_ == seat_two_camera[0] && match_camera_z_ == seat_two_camera[1],
        "seat 2's view moved a camera that showed seat 2"
    );
    click_named(panels + "whole-map");
    require(watched_player_ == OA_PLAYER_COUNT, "the whole map's cell did not show the whole map");
    // Back over seat 1's commander, where the match opened, for the pictures after.
    for (std::size_t index = 1; index < match_->world().slots.size(); ++index) {
        const auto& slot = match_->world().slots[index];
        if (slot.unit != nullptr && slot.record.type_index != 0 && slot.record.owner_index == 0) {
            center_camera_on_unit(static_cast<uint16_t>(index));
            break;
        }
    }
    frame();
    std::cout << "brain lab check: the seat bar's rows show each seat's view"
              << (seat_two_away ? ", the camera on the seat" : "") << '\n';

    // The clock: pause, step one tick, run to a tick, by button and by key.
    click_named(panels + "pause");
    require(brain_lab().paused(), "Pause did not pause the match");
    uint32_t tick = match_->state().game.tick;
    frames(3);
    require(match_->state().game.tick == tick, "the paused match played on");
    click_named(panels + "step");
    require(
        match_->state().game.tick == tick + 1 && brain_lab().paused(), "Step did not play one tick"
    );
    tap(SDLK_PERIOD);
    require(match_->state().game.tick == tick + 2, "the step key did not play one tick");
    const uint32_t target = tick + 40;
    tap(SDLK_G);
    require(brain_lab().state().run_to_focused, "the run-to key did not focus the field");
    const std::string digits = std::to_string(target);
    {
        SDL_Event typed{};
        typed.type = SDL_EVENT_TEXT_INPUT;
        typed.text.text = digits.c_str();
        bool going = true;
        dispatch_event(typed, going);
        require(going, "typing ended the run");
    }
    require(brain_lab().state().run_to_text == digits, "the run-to field did not take the digits");
    tap(SDLK_RETURN);
    for (int index = 0; index < kRunFrames && brain_lab().state().run_to; ++index)
        frame();
    require(
        match_->state().game.tick == target && brain_lab().paused() && !brain_lab().state().run_to,
        "the run did not stop paused at tick " + std::to_string(target)
    );
    require(
        brain_lab().run_to(target).empty() && !brain_lab().state().run_to &&
            match_->state().game.tick == target,
        "a run to the tick on screen did something"
    );
    // The field takes the keys again with its tick selected: a digit typed
    // replaces it rather than following it.
    tap(SDLK_G);
    require(
        brain_lab().state().run_to_focused && brain_lab().state().run_to_selected,
        "the run-to field did not select its tick"
    );
    {
        SDL_Event typed{};
        typed.type = SDL_EVENT_TEXT_INPUT;
        typed.text.text = "7";
        bool going = true;
        dispatch_event(typed, going);
        require(going, "typing ended the run");
    }
    require(
        brain_lab().state().run_to_text == "7",
        "typing after the run-to field's tick made " + brain_lab().state().run_to_text
    );
    tap(SDLK_ESCAPE);
    require(!brain_lab().state().run_to_focused, "Escape did not leave the run-to field");
    // The clock says how fast the game runs; the game's messages start under the seat bar.
    require(
        named(panels + "clock").has_value() &&
            named(panels + "clock")->text.find("Normal speed") != std::string::npos,
        "the clock does not say the game's speed"
    );
    require(
        message_log_area().y > overlay_area().y &&
            message_log_area().y + message_log_area().height <
                overlay_area().y + overlay_area().height,
        "the message log lies under the seat bar or the dock"
    );
    tap(SDLK_K);
    require(!brain_lab().paused(), "the pause key did not let the match run on");
    tap(SDLK_K);
    require(brain_lab().paused(), "the pause key did not pause the match");
    std::cout << "brain lab check: the clock paused, stepped and ran to tick " << target << '\n';

    // The panels fit three windows, and nothing of theirs meets.
    const auto panels_fit = [&](std::string_view size, std::string_view word) {
        const LayerScreen* screen = oa_layer().find(brain_lab_panels::screen_name);
        require(screen != nullptr, "the panels are not open");
        const LayerPlacement placed = screen->placement(oa_layer().view());
        require(placed.points_width > 0 && placed.points_height > 0, "the panels are not placed");
        const oa::ui::kit::DisplayList list = screen->display_list();
        require(list.controls.size() >= 20, "the panels list too few controls");
        for (const oa::ui::kit::Control& control : list.controls) {
            const oa::ui::kit::Rect& rect = control.rect;
            require(
                rect.width > 0 && rect.height > 0 && rect.x >= 0 && rect.y >= 0 &&
                    rect.x + rect.width <= placed.points_width &&
                    rect.y + rect.height <= placed.points_height,
                control.name + " lies outside the battlefield at " + std::string(size)
            );
            for (const oa::ui::kit::Control& other : list.controls) {
                if (&other == &control)
                    continue;
                const oa::ui::kit::Rect& with = other.rect;
                const bool meet = rect.x < with.x + with.width && with.x < rect.x + rect.width &&
                                  rect.y < with.y + with.height && with.y < rect.y + rect.height;
                require(!meet, control.name + " meets " + other.name + " at " + std::string(size));
            }
        }
        snapshot(std::string(word) + "-" + std::string(size));
    };
    window_of(3840, 2160);
    panels_fit("3840x2160", "panels");
    window_of(2560, 1440);
    panels_fit("2560x1440", "panels");
    window_of(1920, 1080);
    panels_fit("1920x1080", "panels");
    window_of(1280, 720);
    panels_fit("1280x720", "panels");
    window_of(kCanvasWidth, kCanvasHeight);
    panels_fit("640x480", "panels");
    tap(SDLK_F10);
    require(
        !brain_lab().state().panels_shown && !named(panels + "seat.1").has_value(),
        "F10 did not hide the panels"
    );
    tap(SDLK_F10);
    require(named(panels + "seat.1").has_value(), "F10 did not show the panels again");
    // The game menu has the battlefield to itself, and stepping waits for it.
    show_match_pause_menu();
    frame();
    require(!named(panels + "seat.1").has_value(), "the panels showed over the game menu");
    tick = match_->state().game.tick;
    require(
        !brain_lab().step() && match_->state().game.tick == tick, "a step ran under the game menu"
    );
    resume_match_pause();
    frame();
    require(
        named(panels + "seat.1").has_value(), "the panels did not come back after the game menu"
    );
    std::cout << "brain lab check: the panels fit 640x480, 1280x720, 1920x1080, 2560x1440 and "
                 "3840x2160\n";

    // Each panel collapses to its title bar and shows again, and the
    // preferences keep it; the dock's grip and split resize it.
    window_of(1280, 720);
    click_named(panels + "seats.collapse");
    require(
        panel_collapsed(brain_lab_panels::LabPanel::seats) &&
            !named(panels + "seat.1").has_value() && named(panels + "whole-map").has_value() &&
            kept_layout().find("collapsed=seats") != std::string::npos,
        "the seat bar did not collapse to its title bar"
    );
    click_named(panels + "dock.collapse");
    require(
        panel_collapsed(brain_lab_panels::LabPanel::dock) &&
            !named(panels + "console").has_value() && !named(panels + "timeline").has_value() &&
            named(panels + "pause").has_value(),
        "the dock did not collapse to its clock strip"
    );
    snapshot("panels-collapsed");
    click_named(panels + "dock.collapse");
    click_named(panels + "seats.collapse");
    require(
        named(panels + "seat.1").has_value() && named(panels + "console").has_value() &&
            kept_layout().empty(),
        "the seat bar and the dock did not show again"
    );
    const int32_t console_width = named(panels + "console")->window_width;
    const int32_t timeline_width = named(panels + "timeline")->window_width;
    click_named(panels + "console.collapse");
    require(
        !named(panels + "console").has_value() &&
            named(panels + "timeline")->window_width > timeline_width,
        "the console did not collapse to a strip and give the timeline its width"
    );
    click_named(panels + "timeline.collapse");
    require(!named(panels + "timeline").has_value(), "the timeline did not collapse to a strip");
    click_named(panels + "console.collapse");
    click_named(panels + "timeline.collapse");
    require(
        named(panels + "console").has_value() && named(panels + "timeline").has_value() &&
            named(panels + "console")->window_width == console_width,
        "the console and the timeline did not show again"
    );
    const int32_t console_height = named(panels + "console")->window_height;
    drag_named(panels + "dock.grip", 0, -60);
    require(
        brain_lab().state().panel_memory.dock_height > 0 &&
            named(panels + "console")->window_height > console_height &&
            kept_layout().find("dock=") != std::string::npos,
        "the dock's grip did not make the dock taller"
    );
    drag_named(panels + "dock.split", -120, 0);
    require(
        brain_lab().state().panel_memory.console_share > 0 &&
            brain_lab().state().panel_memory.console_share < brain_lab_panels::console_share &&
            named(panels + "console")->window_width < console_width,
        "the dock's split did not narrow the console"
    );
    snapshot("panels-resized");
    brain_lab().state().panel_memory = {};
    ++brain_lab().state().panel_memory_revision;
    brain_lab().remember_panels();
    frames(2);
    require(
        kept_layout().empty() && named(panels + "console")->window_width == console_width,
        "the panels did not lay out as before"
    );
    std::cout << "brain lab check: each panel collapsed and showed again, and the dock resized\n";
    // Back to the smallest window, where the inspector's checks start.
    window_of(kCanvasWidth, kCanvasHeight);

    // The unit inspector: a click on seat 1's first unit, its commander,
    // shows it as the match holds it, and each tick's end reads it again.
    const auto first_unit_of = [this](uint8_t owner) -> uint16_t {
        const oa::World& world = match_->state();
        for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
            const oa::Unit& unit = world.units[slot];
            if (unit.type_index != 0 && unit.owner_index == owner &&
                (unit.flags & OA_UNIT_FLAG_LIVE) != 0)
                return static_cast<uint16_t>(slot);
        }
        return 0;
    };
    const auto click_unit = [&](uint16_t id) {
        center_camera_on_unit(id);
        render_match_surface();
        const auto screen = project_match_point(
            live_viewport(match_camera_x_, match_camera_z_),
            match_->world().slots[id].unit->position
        );
        const auto x = static_cast<float>(screen.x);
        const auto y = static_cast<float>(screen.y);
        update_pointer(x, y);
        require(
            hovered_match_unit_ == id,
            "the pointer over unit " + std::to_string(id) + " found unit " +
                std::to_string(hovered_match_unit_)
        );
        handle_match_left_click(x, y, 1);
        frame();
    };
    // Every field the inspector shows of a unit is the match's own, at its tick.
    const auto shows_the_match = [&](uint16_t id) {
        const BrainLabUnit& shown = brain_lab().state().inspection;
        const oa::World& world = match_->state();
        const oa::Unit& unit = world.units[id];
        const std::string named_unit = "the inspector's unit " + std::to_string(id);
        require(
            shown.id == id && shown.tick == world.game.tick && !shown.gone,
            named_unit + " was not read at tick " + std::to_string(world.game.tick)
        );
        require(
            shown.owner == unit.owner_index && shown.health == unit.health &&
                shown.type_index == unit.type_index && shown.max_health > 0,
            named_unit + " has another owner, health or type"
        );
        require(
            shown.position[0] == (unit.position.x >> 16) &&
                shown.position[2] == (unit.position.z >> 16) && shown.heading == unit.heading,
            named_unit + " is somewhere else"
        );
        std::array<oa::sim::match_runtime::Match::OrderRecordView, kQueueRead> records{};
        const std::size_t queued = match_->queue_records(id, false, records.data(), records.size());
        require(shown.orders.primary.size() == queued, named_unit + " has another order queue");
        for (std::size_t slot = 0; slot < shown.weapons.size(); ++slot)
            require(
                shown.weapons[slot].reload == unit.weapons[slot].reload,
                named_unit + " has another reload"
            );
        const auto* mover = match_->ground_runtime(id);
        require(shown.moves == (mover != nullptr), named_unit + " moves otherwise");
        if (mover != nullptr && oa::sim::ground_orders::route_present(mover->navigation))
            require(
                shown.path.size() == mover->navigation.count, named_unit + " has another route"
            );
        auto* instance = match_->instance(id);
        require(
            instance != nullptr && instance->script() != nullptr && shown.scripted,
            named_unit + " has no script"
        );
        require(
            shown.threads.size() == instance->script()->vm().active_count(),
            named_unit + " has another count of script threads"
        );
        require(
            !shown.pieces.empty() &&
                shown.pieces.size() <= instance->script()->program().piece_names.size(),
            named_unit + " has no pieces"
        );
    };
    const uint16_t commander = first_unit_of(0);
    require(commander != 0, "seat 1 has no unit");
    click_unit(commander);
    require(brain_lab().inspected() == commander, "a click did not show seat 1's commander");
    require(!has_local_selection(), "the inspector's click selected a unit");
    require(
        named(panels + "inspector").has_value() &&
            named(panels + "inspector")->text == std::to_string(commander) &&
            named(panels + "inspector.close").has_value(),
        "the inspector is not shown"
    );
    shows_the_match(commander);
    require(brain_lab().step(), "a step did not play with the inspector open");
    shows_the_match(commander);
    // A second click on the inspected unit keeps it.
    click_unit(commander);
    require(brain_lab().inspected() == commander, "a second click lost the inspected unit");
    window_of(3840, 2160);
    panels_fit("3840x2160", "inspector");
    window_of(2560, 1440);
    panels_fit("2560x1440", "inspector");
    window_of(1920, 1080);
    panels_fit("1920x1080", "inspector");
    window_of(1280, 720);
    panels_fit("1280x720", "inspector");
    snapshot("panels-inspector");
    // Each part collapses and shows again; the inspector collapses, moves,
    // resizes and docks again with a double click; the preferences keep it.
    require(
        named(panels + "inspector.section.weapons").has_value() &&
            named(panels + "inspector.section.weapons")->expanded,
        "the inspector's weapons have no header"
    );
    click_named(panels + "inspector.section.weapons");
    require(
        (brain_lab().state().panel_memory.collapsed_sections &
         brain_lab_section_bit(BrainLabSection::weapons)) != 0 &&
            !named(panels + "inspector.section.weapons")->expanded &&
            kept_layout().find("sections=weapons") != std::string::npos,
        "the inspector's weapons did not collapse"
    );
    snapshot("panels-inspector-sections");
    click_named(panels + "inspector.section.weapons");
    require(
        named(panels + "inspector.section.weapons")->expanded, "the weapons did not show again"
    );
    click_named(panels + "inspector.collapse");
    require(
        panel_collapsed(brain_lab_panels::LabPanel::inspector) &&
            named(panels + "inspector").has_value() &&
            !named(panels + "inspector.section.weapons").has_value(),
        "the inspector did not collapse to its title bar"
    );
    click_named(panels + "inspector.collapse");
    drag_named(panels + "inspector", -400, 30);
    require(
        brain_lab().state().panel_memory.inspector_place.has_value() &&
            kept_layout().find("inspector=") != std::string::npos,
        "a drag of the inspector's title bar did not move it"
    );
    const int32_t inspector_height = named(panels + "inspector.resize")->window_y;
    drag_named(panels + "inspector.resize", 60, -120);
    require(
        named(panels + "inspector.resize")->window_y < inspector_height &&
            brain_lab().state().panel_memory.inspector_size.x > 0,
        "a drag of the inspector's corner did not resize it"
    );
    snapshot("panels-floating");
    double_click_named(panels + "inspector");
    require(
        !brain_lab().state().panel_memory.inspector_place && kept_layout().empty(),
        "a double click did not dock the inspector again"
    );
    panels_fit("1280x720", "inspector");
    // The orders it was given read as words: units by name and places in map units.
    for (const BrainLabLine& given : brain_lab().state().streams.unit_orders(commander)) {
        const std::string worded = brain_lab_shown_text(given);
        require(
            !given.words.empty() &&
                worded.find("#" + std::to_string(commander)) != std::string::npos,
            "the order line " + given.text + " has no words"
        );
    }
    for (const BrainLabLine* order : brain_lab().state().streams.lines(
             brain_lab_every_seat, brain_lab_kind_bit(BrainLabLineKind::order), 0, 4096
         )) {
        const std::string worded = brain_lab_shown_text(*order);
        std::size_t figures = 0;
        for (const char letter : worded + " ") {
            if (letter >= '0' && letter <= '9') {
                ++figures;
                continue;
            }
            require(figures < 5, "the order line " + worded + " shows a raw 16.16 number");
            figures = 0;
        }
    }
    std::cout << "brain lab check: the inspector's parts collapsed, it moved, resized and docked, "
                 "and its orders read as words\n";
    window_of(kCanvasWidth, kCanvasHeight);
    panels_fit("640x480", "inspector");
    click_named(panels + "inspector.close");
    require(
        brain_lab().inspected() == 0 && !named(panels + "inspector").has_value(),
        "Close did not close the inspector"
    );
    brain_lab().inspect(static_cast<uint16_t>(match_->state().unit_slot_count - 1));
    require(brain_lab().inspected() == 0, "an empty slot opened the inspector");
    std::cout << "brain lab check: the inspector showed seat 1's commander as the match holds it\n";

    // Reading a unit each tick leaves the match as it is: the setup played
    // to the same tick with the commander inspected, and with the inspector
    // closed after the same click, digests alike.
    const auto play_watched = [&](bool inspecting) {
        restart_match();
        require(brain_lab_running(), "Restart did not play the setup again");
        brain_lab().set_paused(true);
        frames(2);
        const uint16_t watched = first_unit_of(0);
        require(watched != 0, "seat 1 has no unit after Restart");
        click_unit(watched);
        require(brain_lab().inspected() == watched, "a click did not show the commander");
        if (!inspecting)
            brain_lab().inspect(0);
        for (uint32_t index = 0; index < kInspectTicks; ++index)
            require(brain_lab().step(), "a step did not play");
        if (inspecting) {
            shows_the_match(watched);
            const std::deque<BrainLabLine>& given =
                brain_lab().state().streams.unit_orders(watched);
            require(
                !given.empty() && given.front().seat == 0,
                "the inspector has none of the orders seat 1 gave its commander"
            );
        }
        return std::pair{match_->state().game.tick, match_world_digest()};
    };
    const auto inspected = play_watched(true);
    const auto plain = play_watched(false);
    require(
        inspected.first == plain.first && inspected.second == plain.second,
        "the match inspected digests otherwise at tick " + std::to_string(inspected.first)
    );
    std::cout << "brain lab check: inspecting a unit left the match's digest at tick "
              << inspected.first << " as it was\n";
    leave_match();

    // A brain that prints, enters sections, is refused and stops.
    const fs::path chatty = user_folder() / "brain-lab-check" / "chatty";
    std::error_code made;
    fs::create_directories(chatty, made);
    require(!made, "the check cannot make " + oa::platform::path_to_utf8(chatty));
    {
        std::ofstream manifest(chatty / "oabrain.yaml", std::ios::binary | std::ios::trunc);
        manifest << kChattyManifest;
        std::ofstream script(chatty / "brain.lua", std::ios::binary | std::ios::trunc);
        script << kChattyScript;
        require(manifest.good() && script.good(), "the check cannot write the chatty brain");
    }
    BrainLabSetup brainy;
    brainy.map = lab_map;
    brainy.seed = 4242;
    BrainLabSeat chatty_seat;
    chatty_seat.brain = oa::platform::path_to_utf8(chatty);
    chatty_seat.level = "calm";
    chatty_seat.side = 0;
    BrainLabSeat builtin_seat;
    builtin_seat.side = 1;
    builtin_seat.level = "easy";
    brainy.seats = {chatty_seat, builtin_seat};
    load(Screen::main_menu);
    frames(2);
    brain_lab().start_when_free(brainy);
    for (int index = 0; index < kStartFrames && !brain_lab_running(); ++index)
        frame();
    require(brain_lab_running(), "the brain match did not start: " + status_);
    frames(2);
    while (match_->state().game.tick < kBrainTicks && run_granted_ticks(10, false).ran > 0) {
    }
    // The brain stops at tick 95: Brain Lab holds the match there, with the
    // built-in player not yet played on, and says which brain stopped.
    const uint32_t held_at = match_->state().game.tick;
    require(
        brain_lab().paused() && held_at >= 95 && held_at <= 96 &&
            brain_lab().state().pause_stops == 1,
        "the match did not pause where the brain stopped, but at tick " + std::to_string(held_at)
    );
    frames(2);
    const BrainLabEditor& stop_editor = brain_lab().state().editor;
    require(
        match_->state().game.tick == held_at && !stop_editor.pauses.empty() &&
            stop_editor.pauses.front().stopped && stop_editor.pauses.front().seat == 0 &&
            stop_editor.status.find("seat 1 stopped") != std::string::npos &&
            stop_editor.status.find("chatty stops here") != std::string::npos,
        "the pause does not say the brain stopped: " + stop_editor.status
    );
    // Resume plays on with the built-in player in the seat.
    brain_lab().set_paused(false);
    while (match_->state().game.tick < kBrainTicks && run_granted_ticks(10, false).ran > 0) {
    }
    require(
        !brain_lab().paused() && match_->state().game.tick >= kBrainTicks &&
            brain_lab().state().pause_stops == 1,
        "the match did not play on after the stop's pause"
    );
    frames(2);
    const BrainLabStreams& streams = brain_lab().state().streams;
    const auto kind = [](BrainLabLineKind line) { return brain_lab_kind_bit(line); };
    const std::vector<const BrainLabLine*> prints =
        streams.lines(0b01, kind(BrainLabLineKind::print), 0, 10);
    require(prints.size() >= 3, "the console did not keep the brain's prints");
    require(
        prints.front()->text == "chatty tick 30" && prints.front()->tick >= 30 &&
            prints.front()->tick <= 31,
        "the first print was " + prints.front()->text + " at tick " +
            std::to_string(prints.front()->tick)
    );
    const std::vector<const BrainLabLine*> stops =
        streams.lines(0b01, kind(BrainLabLineKind::stop), 0, 20);
    require(
        stops.size() >= 2 && stops.front()->text.find("chatty stops here") != std::string::npos &&
            stops.front()->tick >= 95 && stops.front()->tick <= 96 && stops.back()->traceback,
        "the console did not keep the stop and its traceback"
    );
    require(
        stops.back()->text.find("in function <brain.lua:2>") != std::string::npos,
        "the traceback's line " + stops.back()->text + " does not name its function"
    );
    require(
        streams.count(0b01, kind(BrainLabLineKind::call)) > 0, "the brain log's calls are missing"
    );
    require(
        streams.count(0b10, kind(BrainLabLineKind::draw)) > 0, "the built-in seat's log is missing"
    );
    const BrainLabSeatTotals brain_seat = streams.totals(0);
    require(
        brain_seat.stopped && brain_seat.stop_tick == stops.front()->tick,
        "the seat bar does not mark the stop"
    );
    require(brain_seat.refused >= 1, "the refused order was not counted");
    // The console's refusal line keeps the brain API's reasons and counts.
    const std::vector<const BrainLabLine*> refusals =
        streams.lines(0b01, kind(BrainLabLineKind::refused), 0, 1);
    const std::string refusal_text =
        refusals.empty() ? std::string() : brain_lab_shown_text(*refusals.back());
    require(
        refusal_text.rfind("refused not_buildable ", 0) == 0 &&
            refusal_text.find('#') == std::string::npos,
        "the refusal line reads " + refusal_text
    );
    require(!brain_seat.latest.sandbox, "the stopped brain still reads a sandbox");
    require(
        streams.totals(1).sampled && !streams.totals(1).latest.brain,
        "the built-in seat was not sampled"
    );
    bool instructions = false;
    for (const BrainLabPoint& point : streams.timeline(0))
        instructions = instructions || point.instructions > 0;
    require(instructions, "the timeline has no instructions for the brain");
    require(
        streams.timeline(0).size() >= kBrainTicks - 5 &&
            streams.timeline(1).size() >= kBrainTicks - 5,
        "the timeline has too few points"
    );
    const auto marked = [&](BrainLabMarkKind wanted, std::string_view label) {
        return std::any_of(
            streams.marks().begin(), streams.marks().end(), [&](const BrainLabMark& mark) {
                return mark.kind == wanted && mark.seat == 0 &&
                       (label.empty() || mark.label.find(label) != std::string::npos);
            }
        );
    };
    require(marked(BrainLabMarkKind::stop, "chatty stops here"), "the timeline has no stop mark");
    require(marked(BrainLabMarkKind::refusal, "not_buildable"), "the timeline has no refusal mark");
    require(marked(BrainLabMarkKind::section, "refuse"), "the timeline has no section mark");
    std::cout
        << "brain lab check: the console, the seat bar and the timeline kept the brain's streams\n";

    // The filters: a kind off and on, one seat alone, every seat again.
    require(
        brain_lab().state().console_kinds == brain_lab_shown_kinds,
        "the console's kinds are not the first ones"
    );
    click_named(panels + "kind.print");
    require(
        (brain_lab().state().console_kinds & kind(BrainLabLineKind::print)) == 0,
        "the print filter did not hide prints"
    );
    click_named(panels + "kind.print");
    require(
        (brain_lab().state().console_kinds & kind(BrainLabLineKind::print)) != 0,
        "the print filter did not show prints again"
    );
    click_named(panels + "seats.2");
    require(
        brain_lab().state().console_seats == 0b1111111101, "the seat filter did not hide seat 2"
    );
    click_named(panels + "seats.all");
    require(
        (brain_lab().state().console_seats & 0b11) == 0b11,
        "every seat's filter did not show seat 2 again"
    );
    snapshot("panels-brain");
    std::cout << "brain lab check: the console's filters show and hide kinds and seats\n";

    // A click on the stop's line opens the editor on the brain's folder at
    // the line the stop names.
    brain_lab().state().console_kinds = kind(BrainLabLineKind::stop);
    brain_lab().state().console_seats = 0b01;
    brain_lab().state().console_anchor = 0;
    frames(2);
    {
        const std::optional<AutomationControl> console = named(panels + "console");
        require(console.has_value(), "the console is not shown");
        click_at({console->window_x + console->window_width / 2, console->window_y + 3});
        frame();
    }
    const BrainLabBuffer* stopped_at = brain_lab_current(brain_lab().state().editor);
    require(
        brain_lab().editor_shown() && brain_lab().state().editor.folder == chatty &&
            stopped_at != nullptr && stopped_at->path == "brain.lua" &&
            stopped_at->area.caret.line + 1 == kChattyStopLine,
        "a click on the stop did not open brain.lua at line " + std::to_string(kChattyStopLine)
    );
    brain_lab().close_editor();
    brain_lab().state().console_kinds = brain_lab_shown_kinds;
    brain_lab().state().console_seats = brain_lab_every_seat;
    std::cout << "brain lab check: a click on the stop opened its source line in the editor\n";
    leave_match();

    // A brain that draws: the battlefield shows its last turn's shapes.
    const fs::path painter = user_folder() / "brain-lab-check" / "painter";
    fs::create_directories(painter, made);
    require(!made, "the check cannot make " + oa::platform::path_to_utf8(painter));
    {
        std::ofstream manifest(painter / "oabrain.yaml", std::ios::binary | std::ios::trunc);
        manifest << kPainterManifest;
        std::ofstream script(painter / "brain.lua", std::ios::binary | std::ios::trunc);
        script << kPainterScript;
        require(manifest.good() && script.good(), "the check cannot write the painter brain");
    }
    BrainLabSetup painted = brainy;
    painted.seats[0].brain = oa::platform::path_to_utf8(painter);
    load(Screen::main_menu);
    frames(2);
    brain_lab().start_when_free(painted);
    for (int index = 0; index < kStartFrames && !brain_lab_running(); ++index)
        frame();
    require(brain_lab_running(), "the drawing match did not start: " + status_);
    frames(2);
    while (match_->state().game.tick < kPaintTicks && run_granted_ticks(10, false).ran > 0) {
    }
    require(match_->state().game.tick >= kPaintTicks, "the drawing match did not play");
    brain_lab().set_paused(true);
    frames(2);
    require(brain_lab().drawing_shown(), "the drawing does not show at the start");
    const BrainLabDrawing& drawing = streams.drawing(0);
    require(
        drawing.drawn && drawing.shapes.size() == 4 && drawing.dropped == 0 &&
            drawing.tick + 2 >= match_->state().game.tick,
        "the drawing is not the brain's last turn: " + std::to_string(drawing.shapes.size()) +
            " shapes at tick " + std::to_string(drawing.tick)
    );
    require(
        drawing.shapes[0].kind == BrainLabShapeKind::line && !drawing.shapes[0].seat_colour &&
            drawing.shapes[0].colour == 0xff0000U &&
            drawing.shapes[1].kind == BrainLabShapeKind::circle && drawing.shapes[1].radius == 96 &&
            drawing.shapes[2].kind == BrainLabShapeKind::text &&
            drawing.shapes[3].kind == BrainLabShapeKind::mark && drawing.shapes[3].seat_colour &&
            drawing.shapes[3].text == "lead",
        "the drawing's shapes are not the brain's"
    );
    require(!streams.drawing(1).drawn, "the built-in seat has a drawing");
    const BrainLabKinds debug_kind = kind(BrainLabLineKind::debug);
    require(
        (brain_lab().state().console_kinds & debug_kind) == 0,
        "the console shows debug lines at first"
    );
    const std::vector<const BrainLabLine*> debug_lines = streams.lines(0b01, debug_kind, 0, 1024);
    require(
        std::any_of(
            debug_lines.begin(),
            debug_lines.end(),
            [](const BrainLabLine* line) {
                return line->text == "debug dropped 48" && line->tick >= 20 && line->tick <= 21;
            }
        ),
        "the console does not say how many shapes tick 20 left out"
    );
    // The shapes are in the battlefield's frame in their colours, and only
    // while the drawing shows and the console shows the seat.
    const uint16_t lead = first_unit_of(0);
    require(lead != 0, "the drawing brain has no unit");
    center_camera_on_unit(lead);
    const auto coloured = [&] {
        render_match_surface();
        std::array<std::size_t, 3> counts{};
        constexpr std::array<std::array<uint8_t, 3>, 3> colours{
            {{0xff, 0x00, 0x00}, {0x00, 0xff, 0x00}, {0xff, 0xff, 0x00}}
        };
        const std::vector<uint8_t>& rgb = match_world_cpu_.rgb;
        for (std::size_t at = 0; at + 2 < rgb.size(); at += 3)
            for (std::size_t which = 0; which < colours.size(); ++which)
                if (rgb[at] == colours[which][0] && rgb[at + 1] == colours[which][1] &&
                    rgb[at + 2] == colours[which][2])
                    ++counts[which];
        return counts;
    };
    const std::array<std::size_t, 3> drawn_colours = coloured();
    tap(SDLK_D);
    frame();
    require(!brain_lab().drawing_shown(), "D did not hide the drawing");
    const std::array<std::size_t, 3> hidden_colours = coloured();
    require(
        drawn_colours[0] > hidden_colours[0] + 40 && drawn_colours[1] > hidden_colours[1] + 100 &&
            drawn_colours[2] > hidden_colours[2],
        "the battlefield did not draw the line, the circle and the text: " +
            std::to_string(drawn_colours[0]) + "/" + std::to_string(hidden_colours[0]) + " red, " +
            std::to_string(drawn_colours[1]) + "/" + std::to_string(hidden_colours[1]) +
            " green, " + std::to_string(drawn_colours[2]) + "/" +
            std::to_string(hidden_colours[2]) + " yellow"
    );
    tap(SDLK_D);
    frame();
    require(brain_lab().drawing_shown(), "D did not show the drawing again");
    require(coloured() == drawn_colours, "the drawing did not come back as it was");
    click_named(panels + "seats.1");
    require(coloured() == hidden_colours, "the seat filter did not hide seat 1's drawing");
    click_named(panels + "seats.all");
    require(coloured() == drawn_colours, "every seat's filter did not show the drawing again");
    window_of(1280, 720);
    center_camera_on_unit(lead);
    frames(2);
    snapshot("panels-debug");
    window_of(kCanvasWidth, kCanvasHeight);
    std::cout
        << "brain lab check: the battlefield drew the brain's lines, circles, text and marks\n";

    // Drawing reads only what the turns logged: the setup played to the same
    // tick with the drawing shown and drawn after every tick, and hidden,
    // digests alike.
    const auto play_drawn = [&](bool drawn) {
        restart_match();
        require(brain_lab_running(), "Restart did not play the drawing setup again");
        brain_lab().set_paused(true);
        brain_lab().show_drawing(drawn);
        frames(2);
        center_camera_on_unit(first_unit_of(0));
        for (uint32_t index = 0; index < kDrawnTicks; ++index) {
            require(brain_lab().step(), "a step did not play");
            render_match_surface();
        }
        require(
            brain_lab().state().streams.drawing(0).shapes.size() == 4,
            "the drawing brain did not draw on its last turn"
        );
        return std::pair{match_->state().game.tick, match_world_digest()};
    };
    const auto with_drawing = play_drawn(true);
    const auto without = play_drawn(false);
    brain_lab().show_drawing(true);
    require(
        with_drawing.first == without.first && with_drawing.second == without.second,
        "the match drawn digests otherwise at tick " + std::to_string(with_drawing.first)
    );
    std::cout << "brain lab check: drawing left the match's digest at tick " << with_drawing.first
              << " as it was\n";
    leave_match();

    // The editor: an installed brain opens in its Workbench copy, typing
    // edits it, a save with a mistake marks its line, and a save without
    // one clears it; the installed brain stays as it was.
    const fs::path brains_root = user_folder() / std::string(brains_folder_name);
    const fs::path keeper = brains_root / "lab-keeper";
    fs::create_directories(keeper, made);
    require(!made, "the check cannot make " + oa::platform::path_to_utf8(keeper));
    {
        std::ofstream manifest(keeper / "oabrain.yaml", std::ios::binary | std::ios::trunc);
        manifest << kKeeperManifest;
        std::ofstream script(keeper / "brain.lua", std::ios::binary | std::ios::trunc);
        script << kKeeperScript;
        require(manifest.good() && script.good(), "the check cannot write the keeper brain");
    }
    BrainLabSetup kept = brainy;
    kept.seats[0].brain = "lab-keeper";
    load(Screen::main_menu);
    frames(2);
    brain_lab().start_when_free(kept);
    for (int index = 0; index < kStartFrames && !brain_lab_running(); ++index)
        frame();
    require(brain_lab_running(), "the keeper match did not start: " + status_);
    frames(2);
    while (match_->state().game.tick < kKeeperTicks && run_granted_ticks(10, false).ran > 0) {
    }
    require(match_->state().game.tick >= kKeeperTicks, "the keeper match did not play");
    brain_lab().set_paused(true);
    frames(2);
    const auto type = [this](std::string_view text) {
        const std::string typed_text(text);
        SDL_Event typed{};
        typed.type = SDL_EVENT_TEXT_INPUT;
        typed.text.text = typed_text.c_str();
        bool going = true;
        dispatch_event(typed, going);
        require(going, "typing ended the run");
    };
    tap(SDLK_E);
    frame();
    const BrainLabEditor& editor = brain_lab().state().editor;
    const fs::path workbench = brains_root / "Workbench" / "lab-keeper";
    // The editor opens with the keys left to the match.
    require(
        brain_lab().editor_shown() && !editor.focused && !editor.find_focused,
        "E did not open the editor with the keys left to the match"
    );
    require(
        editor.folder == workbench && fs::is_regular_file(workbench / "brain.lua"),
        "the installed brain did not open in its Workbench copy"
    );
    require(
        brain_lab().state().setup.seats[0].brain == oa::platform::path_to_utf8(workbench),
        "the setup's seat does not play the Workbench copy"
    );
    const BrainLabBuffer* shown_file = brain_lab_current(editor);
    require(
        shown_file != nullptr && shown_file->path == "brain.lua" &&
            shown_file->area.lines.size() == 16,
        "the editor does not show the keeper's brain.lua"
    );
    require(named(panels + "editor.text").has_value(), "the editor's lines are not shown");
    // While the match has the keys, R and E are Brain Lab's: R reloads (no
    // file changed, so nothing) and types nothing, E closes the editor and
    // opens it again. A click in the lines gives them the keys, and the
    // automation says so.
    tap(SDLK_R);
    type("r");
    frame();
    require(
        !brain_lab_changed(*shown_file) && brain_lab().state().reloads.empty(),
        "R typed into the file while the match had the keys"
    );
    tap(SDLK_E);
    frame();
    require(!brain_lab().editor_shown(), "E did not close the editor while the match had the keys");
    tap(SDLK_E);
    frame();
    require(brain_lab().editor_shown() && !editor.focused, "E did not open the editor again");
    click_named(panels + "editor.text");
    require(
        editor.focused && named(panels + "editor.text")->checked,
        "a click in the lines did not give them the keys"
    );
    std::cout << "brain lab check: E and R are Brain Lab's keys until a click gives the lines "
                 "the keys\n";
    // While the lines take the keys, Brain Lab's keys type: a step key or
    // E neither steps nor closes the editor.
    const uint32_t typed_at = match_->state().game.tick;
    tap(SDLK_PERIOD);
    tap(SDLK_E);
    frame();
    require(
        match_->state().game.tick == typed_at && brain_lab().editor_shown() && editor.focused,
        "a key reached the match while the editor took the keys"
    );
    // The third line: the end of the second, Enter, and the mistake.
    tap(SDLK_HOME, SDL_KMOD_CTRL);
    tap(SDLK_DOWN);
    tap(SDLK_END);
    tap(SDLK_RETURN);
    type(kKeeperMistake);
    frame();
    require(
        shown_file->area.lines[2] == kKeeperMistake && brain_lab_changed(*shown_file),
        "typing did not edit the third line"
    );
    tap(SDLK_S, SDL_KMOD_CTRL);
    frame();
    require(
        shown_file->mistake_line == 3 && editor.status_mistake && !brain_lab_changed(*shown_file),
        "the save did not mark the mistake's line: " + editor.status
    );
    for (const auto& [width, height, size] :
         {std::tuple{3840, 2160, "3840x2160"},
          std::tuple{2560, 1440, "2560x1440"},
          std::tuple{1920, 1080, "1920x1080"},
          std::tuple{1280, 720, "1280x720"},
          std::tuple{kCanvasWidth, kCanvasHeight, "640x480"}}) {
        window_of(width, height);
        panels_fit(size, "editor");
        require(
            named(panels + "editor.save").has_value(),
            std::string("the editor has no room at ") + size
        );
        if (width == 1280)
            snapshot("panels-editor");
    }
    // The mistake's line goes, and a print takes its place.
    tap(SDLK_END);
    for (std::size_t index = 0; index < kKeeperMistake.size(); ++index)
        tap(SDLK_BACKSPACE);
    type(kKeeperEdit);
    tap(SDLK_S, SDL_KMOD_CTRL);
    frame();
    require(
        shown_file->mistake_line == 0 && !editor.status_mistake &&
            shown_file->area.lines[2] == kKeeperEdit,
        "the save after the fix still marks a mistake: " + editor.status
    );
    {
        std::ifstream copied(workbench / "brain.lua", std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(copied), {}};
        require(text.find(kKeeperEdit) != std::string::npos, "the Workbench copy was not saved");
        std::ifstream original(keeper / "brain.lua", std::ios::binary);
        const std::string kept_text{std::istreambuf_iterator<char>(original), {}};
        require(kept_text == kKeeperScript, "the installed brain changed");
    }
    std::cout << "brain lab check: the editor edited the keeper's Workbench copy and marked a "
                 "mistake's line\n";

    // Folding. The keeper's start is lines 4 to 9 and its if 5 to 8: the
    // fold key folds the innermost block at the caret, then the one round
    // it; Down steps over the folded block; a fold mark unfolds its block;
    // Unfold all opens every one. A fold survives a save.
    const auto fold_key = [&](SDL_Keycode code) {
        tap(code, static_cast<SDL_Keymod>(kPrimaryModifier | SDL_KMOD_LSHIFT));
        frame();
    };
    const auto folded_lines = [&] {
        const std::optional<AutomationControl> folds = named(panels + "editor.folds");
        return folds ? folds->text : std::string("-");
    };
    tap(SDLK_HOME, SDL_KMOD_CTRL);
    for (int down = 0; down < 5; ++down)
        tap(SDLK_DOWN);
    require(shown_file->area.caret.line == 5, "the caret is not in the keeper's if");
    fold_key(SDLK_LEFTBRACKET);
    require(
        shown_file->folded == std::vector<std::size_t>{4} && shown_file->area.caret.line == 4 &&
            folded_lines() == "5",
        "the fold key did not fold the if: " + folded_lines()
    );
    fold_key(SDLK_LEFTBRACKET);
    require(
        shown_file->folded == (std::vector<std::size_t>{3, 4}) && shown_file->area.caret.line == 3,
        "the fold key again did not fold the function round the if: " + folded_lines()
    );
    tap(SDLK_DOWN);
    require(shown_file->area.caret.line == 9, "Down did not step over the folded function");
    window_of(1280, 720);
    frames(2);
    panels_fit("1280x720", "folded");
    snapshot("panels-folded");
    // A press on the function's fold mark unfolds it, leaving the if folded.
    {
        const std::optional<AutomationControl> folds = named(panels + "editor.folds");
        require(folds.has_value() && folds->window_width > 0, "the fold marks are not shown");
        const double point = static_cast<double>(folds->window_width) /
                             static_cast<double>(brain_lab_panels::editor_fold_width);
        const auto row_middle = [&](int32_t row) {
            return folds->window_y +
                   static_cast<int32_t>(
                       (row * brain_lab_panels::row_height + brain_lab_panels::row_height / 2) *
                       point
                   );
        };
        click_at({folds->window_x + folds->window_width / 2, row_middle(3)});
        frame();
        require(
            shown_file->folded == std::vector<std::size_t>{4} && editor.focused,
            "a press on the fold mark did not unfold the function: " + folded_lines()
        );
    }
    fold_key(SDLK_BACKSLASH);
    require(shown_file->folded.empty(), "Unfold all left a block folded");
    // A fold survives a save.
    fold_key(SDLK_LEFTBRACKET);
    require(shown_file->folded == std::vector<std::size_t>{9}, "the fold key did not fold onTick");
    tap(SDLK_S, SDL_KMOD_CTRL);
    frame();
    require(
        shown_file->folded == std::vector<std::size_t>{9} && !brain_lab_changed(*shown_file),
        "the save lost the fold"
    );
    std::cout << "brain lab check: the fold keys and the fold marks fold and unfold the keeper's "
                 "blocks\n";

    // Escape gives the keys back to the match; E closes the editor.
    tap(SDLK_ESCAPE);
    require(
        !editor.focused && brain_lab().editor_shown(), "Escape did not leave the editor's lines"
    );
    tap(SDLK_E);
    frame();
    require(!brain_lab().editor_shown(), "E did not close the editor");

    // The saved copy differs from the code the seat plays: a reload is
    // offered. A change from another editor comes into the editor's file.
    brain_lab().watch_folders(true);
    require(brain_lab().state().reload_offered == 0b01, "the save did not offer a reload");
    {
        std::ofstream outside(workbench / "brain.lua", std::ios::binary | std::ios::app);
        outside << "-- " << kKeeperOutside << '\n';
        require(outside.good(), "the check cannot change the Workbench copy");
    }
    brain_lab().watch_folders(true);
    require(
        std::any_of(
            shown_file->area.lines.begin(),
            shown_file->area.lines.end(),
            [](const std::string& line) { return line.find(kKeeperOutside) != std::string::npos; }
        ),
        "the editor did not read the change made in another editor"
    );
    require(
        shown_file->folded == std::vector<std::size_t>{9},
        "the change from another editor lost the fold"
    );
    // Find shows what it finds while the find field keeps the keys: the
    // line comes into view, unfolded, the words marked. The lines are few
    // at 640x480.
    tap(SDLK_E);
    frame();
    require(brain_lab().editor_shown() && !editor.focused, "E did not open the editor again");
    window_of(kCanvasWidth, kCanvasHeight);
    frames(2);
    click_named(panels + "editor.find");
    require(editor.find_focused && !editor.focused, "a click in the find field gave it no keys");
    // Words inside the folded onTick open it.
    type("count + 1");
    tap(SDLK_RETURN);
    frame();
    require(
        shown_file->found && shown_file->found->line == 10 && shown_file->folded.empty(),
        "Find did not open the folded block that holds the words"
    );
    for (std::size_t letter = 0; letter < std::string_view("count + 1").size(); ++letter)
        tap(SDLK_BACKSPACE);
    // Words past the last line shown scroll into view.
    type(kKeeperOutside);
    tap(SDLK_RETURN);
    frame();
    {
        const std::size_t found_line = shown_file->area.lines.size() - 2;
        const std::size_t rows = brain_lab_text_rows(editor);
        require(
            editor.find_focused && shown_file->found && shown_file->found->line == found_line &&
                shown_file->area.caret.line == found_line,
            "Find did not mark the words on line " + std::to_string(found_line + 1)
        );
        require(
            rows < shown_file->area.lines.size() && shown_file->area.top > 0 &&
                brain_lab_shown_index(*shown_file, shown_file->area.top) + rows >
                    brain_lab_shown_index(*shown_file, found_line),
            "Find did not scroll to the words: top " + std::to_string(shown_file->area.top) +
                ", rows " + std::to_string(rows)
        );
    }
    snapshot("panels-find");
    // The match has the keys back after Escape: R reloads with the editor
    // open, typing nothing.
    tap(SDLK_ESCAPE);
    require(!editor.find_focused && !editor.focused, "Escape did not leave the find field");
    // R reloads it between this tick and the next: save, the new code,
    // start(saved). The count of turns comes through.
    const uint32_t reloaded_at = match_->state().game.tick;
    tap(SDLK_R);
    type("r");
    frame();
    require(!brain_lab_changed(*shown_file), "R typed into the file");
    require(
        brain_lab().state().reloads_made == 1 && brain_lab().state().reloads.size() == 1 &&
            brain_lab().state().reloads[0].reload.seat == 0 &&
            brain_lab().state().reloads[0].reload.tick == reloaded_at &&
            brain_lab().state().reload_offered == 0,
        "R did not reload the keeper at tick " + std::to_string(reloaded_at)
    );
    require(
        oa::sim::brains::brain_seated(*match_, 0) && !streams.totals(0).stopped,
        "the reloaded keeper is not seated"
    );
    const std::vector<const BrainLabLine*> keeper_prints =
        streams.lines(0b01, kind(BrainLabLineKind::print), 0, 10);
    bool edited_loaded = false;
    uint32_t resumed = 0;
    for (const BrainLabLine* line : keeper_prints) {
        edited_loaded = edited_loaded || line->text == "keeper edited";
        constexpr std::string_view resumes = "keeper resumes at ";
        if (line->text.rfind(resumes, 0) == 0)
            resumed = static_cast<uint32_t>(std::stoul(line->text.substr(resumes.size())));
    }
    require(edited_loaded, "the reload did not load the edited code");
    require(
        resumed > 0 && resumed <= reloaded_at + 1,
        "start did not receive the count save kept: " + std::to_string(resumed)
    );
    require(
        streams.marks().back().kind == BrainLabMarkKind::reload &&
            streams.marks().back().tick == reloaded_at,
        "the timeline has no reload mark"
    );
    for (int index = 0; index < 3; ++index)
        require(brain_lab().step(), "the reloaded match did not step");
    require(oa::sim::brains::brain_seated(*match_, 0), "the reloaded keeper stopped");
    std::cout << "brain lab check: a reload at tick " << reloaded_at
              << " seated the edited code and start received the count of " << resumed
              << " save kept\n";

    // Replay to here: the match the reload changed plays on, with a seat's
    // view shown on the way, and its digest at a tick is kept; played again
    // from tick 0 to that tick it reaches the same digest, the reload made
    // again at its tick with the code it seated.
    const auto moving = [&] {
        return brain_lab().state().run_to || brain_lab().state().replay_due;
    };
    const auto run_until = [&](uint32_t stop_at) {
        require(
            brain_lab().run_to(stop_at).empty(),
            "the run to " + std::to_string(stop_at) + " refused"
        );
        for (int index = 0; index < kRunFrames && moving(); ++index)
            frame();
        require(
            match_->state().game.tick == stop_at && !brain_lab().state().run_to,
            "the run did not reach tick " + std::to_string(stop_at)
        );
    };
    // The digest leaves out the camera and the clock's pace, which follow
    // the frames and the person.
    brain_lab().show_view(1);
    run_until(kReplayTick);
    const uint64_t first_digest = brain_lab_match_digest();
    run_until(kReplayTick + 60);
    require(!brain_lab().state().replaying, "the run is marked a replay");
    // The person's view of seat 2, a camera moved off the start and the
    // console's filters stay across the replay; no file changed since the
    // reload, so Reload brain stays dark.
    const uint16_t seat_two = first_unit_of(1);
    require(seat_two != 0, "seat 2 has no unit");
    center_camera_on_unit(seat_two);
    const BrainLabKinds kept_kinds =
        static_cast<BrainLabKinds>(kind(BrainLabLineKind::print) | kind(BrainLabLineKind::debug));
    brain_lab().state().console_kinds = kept_kinds;
    brain_lab().state().console_seats = 0b10;
    frames(2);
    const std::array<double, 2> kept_camera = match_view_place();
    const float kept_zoom = match_zoom_;
    require(brain_lab().state().reload_offered == 0, "Reload brain is lit before the replay");
    const uint32_t replays_before = brain_lab().state().replays;
    run_until(kReplayTick);
    require(
        brain_lab().state().replays == replays_before + 1 && !brain_lab().state().replaying,
        "the run back to tick " + std::to_string(kReplayTick) + " was not a replay"
    );
    frames(2);
    brain_lab().watch_folders(true);
    require(
        brain_lab().viewed() == 1 && match_view_place() == kept_camera && match_zoom_ == kept_zoom,
        "the replay did not keep the seat's view and the camera"
    );
    require(
        brain_lab().state().console_kinds == kept_kinds &&
            brain_lab().state().console_seats == 0b10,
        "the replay did not keep the console's filters"
    );
    require(
        brain_lab().state().reload_offered == 0,
        "Reload brain lit up after the replay though no file changed since the reload"
    );
    std::cout << "brain lab check: the replay kept the camera, the seat's view and the console's "
                 "filters, and Reload brain stayed dark\n";
    brain_lab().state().console_kinds = brain_lab_shown_kinds;
    brain_lab().state().console_seats = brain_lab_every_seat;
    brain_lab().show_view(-1);
    require(
        brain_lab().state().reloads_made == 1 && brain_lab().state().reloads.size() == 1,
        "the replay did not make the reload again"
    );
    require(
        brain_lab_match_digest() == first_digest,
        "the replay reached another digest at tick " + std::to_string(kReplayTick)
    );
    require(
        streams.count(0b01, kind(BrainLabLineKind::print)) > 0 &&
            streams.lines(0b01, kind(BrainLabLineKind::print), 0, 10)
                    .back()
                    ->text.rfind("keeper resumes at ", 0) == 0,
        "the replayed reload's start did not print"
    );
    window_of(1280, 720);
    frames(2);
    snapshot("panels-replayed");
    window_of(kCanvasWidth, kCanvasHeight);
    std::cout << "brain lab check: a replay to tick " << kReplayTick
              << " reached the digest the match had there\n";

    // A press on the timeline runs the match to the tick of the column
    // pressed: one already passed is played again from tick 0.
    {
        const uint32_t pressed_at = match_->state().game.tick;
        const uint32_t replays_then = brain_lab().state().replays;
        const std::optional<AutomationControl> timeline = named(panels + "timeline");
        require(timeline.has_value(), "the timeline is not shown");
        click_at(
            {timeline->window_x + timeline->window_width / 4,
             timeline->window_y + timeline->window_height / 2}
        );
        require(
            brain_lab().state().replay_due.has_value(),
            "a press on the timeline asked for no replay"
        );
        for (int index = 0; index < kRunFrames && moving(); ++index)
            frame();
        require(
            brain_lab().state().replays == replays_then + 1 && match_->state().game.tick > 0 &&
                match_->state().game.tick < pressed_at && !moving(),
            "the press on the timeline did not replay to an earlier tick"
        );
    }
    std::cout << "brain lab check: a press on the timeline replayed to tick "
              << match_->state().game.tick << '\n';

    // Code that cannot be read, or whose manifest no longer offers the
    // seat's level, is not reloaded: the old code plays on, the match is
    // not changed by it, and the console says why. New code that does not
    // load leaves the seat to the built-in player, a stop; mended and
    // reloaded again, the brain plays.
    {
        const auto write_copy = [&](std::string_view file, std::string_view text) {
            std::ofstream out(workbench / file, std::ios::binary | std::ios::trunc);
            out << text;
            require(out.good(), "the check cannot write the keeper's " + std::string(file));
        };
        const auto reload_copy = [&] {
            brain_lab().watch_folders(true);
            require(brain_lab().ask_reload(), "a change to the keeper's copy offered no reload");
            frame();
            require(brain_lab().state().reload_offered == 0, "Reload brain is still lit");
        };
        const auto newest_section = [&] {
            const std::vector<const BrainLabLine*> sections =
                streams.lines(0b01, kind(BrainLabLineKind::section), 0, 1);
            return sections.empty() ? std::string() : sections.back()->text;
        };
        const std::size_t reloads_then = brain_lab().state().reloads.size();
        const std::size_t made_then = brain_lab().state().reloads_made;
        const auto played_on = [&](std::string_view why, std::string_view what) {
            const std::string at_tick =
                "Not reloaded at tick " + std::to_string(match_->state().game.tick) + ": ";
            require(
                newest_section().rfind(at_tick, 0) == 0 &&
                    newest_section().find(why) != std::string::npos,
                std::string(what) + " did not say why it was not reloaded: " + newest_section()
            );
            require(
                brain_lab().state().reloads.size() == reloads_then &&
                    brain_lab().state().reloads_made == made_then,
                std::string(what) + " was kept as a reload"
            );
            require(
                oa::sim::brains::brain_seated(*match_, 0) && !brain_seat_stopped_[0] &&
                    !streams.totals(0).stopped,
                std::string(what) + " did not leave the old code playing"
            );
        };
        std::string dropped_level(kKeeperManifest);
        const std::size_t calm = dropped_level.find("id: calm");
        require(calm != std::string::npos, "the keeper's manifest has no level calm");
        dropped_level.replace(calm, std::string_view("id: calm").size(), "id: steady");
        write_copy("oabrain.yaml", dropped_level);
        reload_copy();
        played_on("unknown level calm", "a manifest without the seat's level");
        write_copy("oabrain.yaml", "oabrain: 1\nid: lab-keeper\n");
        reload_copy();
        played_on("", "a manifest that cannot be read");
        for (int index = 0; index < 3; ++index)
            require(brain_lab().step(), "the match did not step after the refused reloads");
        require(
            oa::sim::brains::brain_seated(*match_, 0) && !brain_seat_stopped_[0],
            "the old code stopped after the refused reloads"
        );
        // The manifest mended and the script broken: the seat stops.
        write_copy("oabrain.yaml", kKeeperManifest);
        write_copy("brain.lua", "local hooks = = {}\nreturn hooks\n");
        reload_copy();
        require(
            newest_section().rfind("Not reloaded at tick ", 0) == 0 &&
                brain_lab().state().reloads.size() == made_then + 1 &&
                brain_lab().state().reloads_made == made_then + 1,
            "the broken script's reload was not kept: " + newest_section()
        );
        require(
            !oa::sim::brains::brain_seated(*match_, 0) && brain_seat_stopped_[0] &&
                streams.totals(0).stopped,
            "the broken script did not leave the seat to the built-in player"
        );
        // Mended, it plays again.
        write_copy("brain.lua", kKeeperScript);
        reload_copy();
        require(
            oa::sim::brains::brain_seated(*match_, 0) && !brain_seat_stopped_[0] &&
                !streams.totals(0).stopped && newest_section().rfind("Reloaded at tick ", 0) == 0,
            "the mended keeper did not play again"
        );
    }
    std::cout << "brain lab check: a reload of a manifest that cannot be read or lacks the "
                 "seat's level left the old code playing; a script that did not load stopped "
                 "the seat\n";
    leave_match();

    check_brain_lab_pauses(brainy, panels);
    fs::remove_all(user_folder() / "brain-lab-check", made);
    std::cout << "brain lab check: passed\n";
}

void Runtime::check_brain_lab_pauses(const BrainLabSetup& base, const std::string& panels) {
    bool running = true;
    const auto frame = [&] {
        run_frame(running);
        require(running, "a frame ended the run");
    };
    const auto named = [this](std::string_view name) -> std::optional<AutomationControl> {
        std::vector<AutomationControl> controls;
        oa_layer().automation_controls(controls);
        for (const AutomationControl& control : controls)
            if (control.name == name && control.visible && control.window_width > 0 &&
                control.window_height > 0)
                return control;
        return std::nullopt;
    };
    const auto click_named = [&](std::string_view name) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), std::string(name) + " is not shown");
        for (const SDL_EventType type :
             {SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event event = window_pointer_event(
                sdl_.window,
                sdl_.renderer,
                type,
                {control->window_x + control->window_width / 2,
                 control->window_y + control->window_height / 2},
                type == SDL_EVENT_MOUSE_MOTION ? 0 : SDL_BUTTON_LEFT
            );
            bool going = true;
            dispatch_event(event, going);
            require(going, "a click ended the run");
        }
        frame();
    };
    const auto snapshot = [&](std::string_view word) {
        if (options_.snapshot.empty())
            return;
        renderer::Surface presented;
        capture_frame_ = &presented;
        render();
        capture_frame_ = nullptr;
        const fs::path stem = options_.snapshot.parent_path() / options_.snapshot.stem();
        write_ppm(fs::path(stem) += "-" + std::string(word) + ".ppm", presented);
    };
    const auto moving = [&] {
        return brain_lab().state().run_to || brain_lab().state().replay_due;
    };
    // Runs toward a tick, a frame at a time, until the run stops: there, or
    // at a pause.
    const auto run_toward = [&](uint32_t stop_at) {
        require(
            brain_lab().run_to(stop_at).empty(),
            "the run to " + std::to_string(stop_at) + " refused"
        );
        for (int index = 0; index < kRunFrames && moving(); ++index)
            frame();
        require(!moving(), "the run to " + std::to_string(stop_at) + " did not stop");
        frame();
        return match_->state().game.tick;
    };
    const auto debug_pause_lines = [&] {
        const std::vector<const BrainLabLine*> lines = brain_lab().state().streams.lines(
            0b01, brain_lab_kind_bit(BrainLabLineKind::debug), 0, 64
        );
        std::vector<std::string> texts;
        for (const BrainLabLine* line : lines)
            if (line->text.rfind("debug pause ", 0) == 0)
                texts.push_back(std::to_string(line->tick) + " " + line->text);
        return texts;
    };

    // A brain that pauses twice on tick 30 and once on tick 50.
    const fs::path pauser = user_folder() / "brain-lab-check" / "pauser";
    std::error_code made;
    fs::create_directories(pauser, made);
    require(!made, "the check cannot make " + oa::platform::path_to_utf8(pauser));
    {
        std::ofstream manifest(pauser / "oabrain.yaml", std::ios::binary | std::ios::trunc);
        manifest << kPauserManifest;
        std::ofstream script(pauser / "brain.lua", std::ios::binary | std::ios::trunc);
        script << kPauserScript;
        require(manifest.good() && script.good(), "the check cannot write the pauser brain");
    }
    BrainLabSetup paused_setup = base;
    paused_setup.seats[0].brain = oa::platform::path_to_utf8(pauser);
    brain_lab().ignore_pauses(false);
    load(Screen::main_menu);
    for (int index = 0; index < 2; ++index)
        frame();
    brain_lab().start_when_free(paused_setup);
    for (int index = 0; index < kStartFrames && !brain_lab_running(); ++index)
        frame();
    require(brain_lab_running(), "the pausing match did not start: " + status_);
    require(
        SDL_SetWindowSize(sdl_.window, 1280, 720) && SDL_SyncWindow(sdl_.window),
        "the window did not take 1280x720"
    );
    apply_output_mode();
    frame();
    frame();
    const BrainLabEditor& editor = brain_lab().state().editor;

    // A run to tick 100 stops at tick 30, where the brain paused: the
    // editor opens at the first call's line, every call of the tick listed,
    // the keys left to the match, and each call has its console line.
    const uint32_t stops_base = brain_lab().state().pause_stops;
    uint32_t stopped = run_toward(100);
    const BrainLabBuffer* paused_file = brain_lab_current(editor);
    require(
        stopped == kPauserFirstTick && brain_lab().paused() &&
            brain_lab().state().pause_stops == stops_base + 1,
        "the run did not stop at tick " + std::to_string(kPauserFirstTick) + " but at " +
            std::to_string(stopped)
    );
    require(
        brain_lab().editor_shown() && editor.folder == pauser && paused_file != nullptr &&
            paused_file->path == "brain.lua" && paused_file->area.caret.line + 1 == 4 &&
            !editor.focused,
        "the pause did not open the editor at brain.lua line 4"
    );
    require(
        !editor.centre_due && paused_file->area.top == 0 && brain_lab_text_rows(editor) > 4,
        "the pause's line is not among the lines shown under the listed calls"
    );
    require(
        editor.pauses.size() == 2 && editor.pauses[0].line == 4 &&
            editor.pauses[0].message == "first stop" && editor.pauses[1].line == 5 &&
            editor.pauses[1].message.empty() &&
            editor.status.find("first stop") != std::string::npos,
        "the editor does not list both calls of tick 30: " + editor.status
    );
    require(
        named(panels + "editor.pause.1").has_value() &&
            named(panels + "editor.pause.1")->text == "brain.lua:4" &&
            named(panels + "editor.pause.2").has_value() &&
            named(panels + "editor.pause.2")->text == "brain.lua:5",
        "the listed calls are not shown"
    );
    require(
        debug_pause_lines() ==
            std::vector<std::string>{
                "30 debug pause brain.lua:4 first stop", "30 debug pause brain.lua:5"
            },
        "the console does not hold the two calls"
    );
    snapshot("panels-paused");
    // A press on the second call puts the caret on its line.
    click_named(panels + "editor.pause.2");
    require(
        brain_lab_current(editor)->area.caret.line + 1 == 5 && !editor.focused,
        "a press on the listed call did not open its line"
    );
    // On, it stops at tick 50; the list is that tick's.
    stopped = run_toward(100);
    require(
        stopped == kPauserSecondTick && brain_lab().state().pause_stops == stops_base + 2 &&
            editor.pauses.size() == 1 && editor.pauses[0].line == 8 &&
            editor.pauses[0].message == "second stop 50" &&
            brain_lab_current(editor)->area.caret.line + 1 == 8,
        "the run did not stop at tick " + std::to_string(kPauserSecondTick)
    );
    std::cout << "brain lab check: brain.debug.pause stopped the match at ticks "
              << kPauserFirstTick << " and " << kPauserSecondTick
              << " and opened the editor at each call\n";

    // Ignore pauses, on the clock strip: kept in the preferences; the match
    // runs past every call, and each still has its console line.
    click_named(panels + "ignore-pauses");
    const auto kept = preference_values_.find("open-annihilation.brain-lab.ignore-pauses");
    require(
        brain_lab().ignores_pauses() && named(panels + "ignore-pauses")->checked &&
            kept != preference_values_.end() && kept->second == "1",
        "Ignore pauses did not tick and keep itself"
    );
    stopped = run_toward(100);
    require(
        stopped == 100 && brain_lab().state().pause_stops == stops_base + 2,
        "the match stopped at tick " + std::to_string(stopped) + " with pauses ignored"
    );

    // The match plays the same whether its pauses stop it or not: the setup
    // played to tick 120 with them ignored, and stopping at each, reaches
    // one digest at tick 60 and at tick 120; replays to tick 60 with them
    // ignored and not reach the same.
    const auto play_to = [&](bool ignoring) {
        brain_lab().ignore_pauses(ignoring);
        restart_match();
        require(brain_lab_running(), "Restart did not play the pausing setup again");
        frame();
        const uint32_t stops_before = brain_lab().state().pause_stops;
        const uint64_t passed_before = brain_lab().state().pauses_passed;
        std::array<uint64_t, 2> digests{};
        for (std::size_t which = 0; which < 2; ++which) {
            const uint32_t target = which == 0 ? 60 : 120;
            while (run_toward(target) < target) {
            }
            digests[which] = brain_lab_match_digest();
        }
        const uint32_t stops = brain_lab().state().pause_stops - stops_before;
        const uint64_t passed = brain_lab().state().pauses_passed - passed_before;
        require(
            ignoring ? stops == 0 && passed == 3 : stops == 2 && passed == 0,
            "the setup stopped " + std::to_string(stops) + " times and ran past " +
                std::to_string(passed) + " calls"
        );
        require(debug_pause_lines().size() == 3, "a call has no console line");
        return digests;
    };
    const std::array<uint64_t, 2> ignored = play_to(true);
    const std::array<uint64_t, 2> stopping = play_to(false);
    require(
        ignored == stopping, "the match stopped at its pauses digests otherwise than run past them"
    );
    for (const bool ignore : {false, true}) {
        brain_lab().ignore_pauses(ignore);
        const uint32_t stops_before = brain_lab().state().pause_stops;
        require(run_toward(60) == 60, "the replay to tick 60 stopped");
        require(
            brain_lab_match_digest() == ignored[0] &&
                brain_lab().state().pause_stops == stops_before,
            std::string("the replay to tick 60 with pauses ") + (ignore ? "ignored" : "stopping") +
                " stopped or reached another digest"
        );
        run_toward(120);
    }
    std::cout << "brain lab check: pauses ignored or stopping, played and replayed, left the "
                 "digest at ticks 60 and 120 as it was\n";
    brain_lab().ignore_pauses(false);
    require(
        preference_values_.find("open-annihilation.brain-lab.ignore-pauses") ==
            preference_values_.end(),
        "Ignore pauses off is still kept"
    );
    leave_match();
}

} // namespace oa::app
