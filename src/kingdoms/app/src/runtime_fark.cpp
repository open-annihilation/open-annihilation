// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms as the automation endpoint serves it (src/app/automation): the
// screen that takes input by name, its controls, the battle's tick, camera
// and seats, the window's pictures, and the events of all these. The endpoint
// only reads the game here; what drives it comes through SDL's event queue,
// as a device's events do.

#include "runtime_calls.hpp"

#include "endpoint_events.hpp"
#include "match_setup.hpp"
#include "requests.hpp"
#include "serving.hpp"

#include "oa/app/shell/automation_control.hpp"
#include "oa/app/shell/game_window.hpp"
#include "oa/present/output.hpp"

#include <SDL3/SDL.h>

#include <cstdio>

namespace oa::kingdoms::app {

namespace automation = oa::app::automation;

namespace {

using oa::app::AutomationControl;
using oa::app::AutomationControlKind;
using oa::ui::frontend_renderer::Surface;

/// The name of the screen a battle is played on, its menus' and its end's
/// banner included.
constexpr std::string_view battle_screen = "battle";
/// The name of a film, which any key ends.
constexpr std::string_view film_screen = "movie";

/// Returns a screen file's name as the endpoint gives it: in lower case, as
/// the reports of a run without a window write the menus'.
std::string lower(std::string_view name) {
    std::string made(name);
    for (char& letter : made)
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    return made;
}

/// Returns the match on screen or behind its result, or null.
const KingdomsGame* match_of(const Runtime& runtime) {
    return runtime.battle ? battle_game(*runtime.battle) : nullptr;
}

/// Names the screen shown: the result's panel, the battle, or the menu's file.
std::string screen_of(const Runtime& runtime) {
    if (runtime.cinema.playing())
        return std::string(film_screen);
    if (runtime.match) {
        const std::string result = runtime.match->panel_name();
        return result.empty() ? std::string(battle_screen) : lower(result);
    }
    if (runtime.showing_battle || runtime.paused)
        return std::string(battle_screen);
    if (runtime.opponents)
        return lower(runtime.opponents->current());
    return lower(runtime.oa_screens->marks.name());
}

/// Returns what a control of a screen file is; nothing for a frame or a group.
std::optional<AutomationControlKind> kind_of(formats::gui::Kind kind) {
    using formats::gui::Kind;
    switch (kind) {
    case Kind::button:
    case Kind::plain_button:
    case Kind::scroll_button:
    case Kind::stage_button:
        return AutomationControlKind::button;
    case Kind::check_box:
    case Kind::radio_button:
        return AutomationControlKind::check_box;
    case Kind::list_box:
        return AutomationControlKind::list;
    case Kind::edit_box:
    case Kind::single_edit:
        return AutomationControlKind::text_field;
    case Kind::slider:
        return AutomationControlKind::slider;
    case Kind::static_widget:
        return AutomationControlKind::label;
    default:
        return std::nullopt;
    }
}

/// Adds a panel's controls, and those of the groups in it, in its order.
///
/// @param panel the panel
/// @param dialog the dialog the panel is; empty for the screen's own
/// @param[in,out] controls the list
void add_controls(
    const formats::gui::Widget& panel,
    const std::string& dialog,
    std::vector<AutomationControl>& controls
) {
    for (const auto& child : panel.children) {
        const auto kind = kind_of(child.kind);
        if (kind && !child.name.text.empty() && child.width > 0 && child.height > 0) {
            AutomationControl control;
            control.name = child.name.text;
            control.kind = *kind;
            control.dialog = dialog;
            control.modal = !dialog.empty();
            control.x = child.x;
            control.y = child.y;
            control.width = child.width;
            control.height = child.height;
            control.visible = child.enabled != 0;
            control.enabled =
                control.visible && child.state != ui::gui::toolkit_ops::face::disabled;
            control.checked = *kind == AutomationControlKind::check_box &&
                              (child.state == ui::gui::toolkit_ops::face::checked_up ||
                               child.state == ui::gui::toolkit_ops::face::checked_down);
            if (child.state >= 0 && static_cast<std::size_t>(child.state) < child.texts.size())
                control.text = child.texts[static_cast<std::size_t>(child.state)].text.text;
            if (*kind == AutomationControlKind::text_field && !child.edit_text.text.empty())
                control.text = child.edit_text.text;
            controls.push_back(std::move(control));
        }
        // A list's children are its template and its bar's parts.
        if (child.enabled && child.kind != formats::gui::Kind::list_box)
            add_controls(child, dialog, controls);
    }
}

/// Collects the controls of what takes input: Open Annihilation's screens
/// over the game, then the game's own.
void controls_of(Runtime& runtime, std::vector<AutomationControl>& controls) {
    controls.clear();
    if (runtime.cinema.playing())
        return;
    runtime.oa_screens->list_controls(controls);
    const bool playing = runtime.showing_battle && !runtime.chooser && !runtime.options_dialog &&
                         !(runtime.requester && runtime.behind_dialog);
    if (playing) {
        bool over = false;
        const auto panels = runtime.battle ? battle_panels(*runtime.battle, over)
                                           : std::span<const formats::gui::Widget>{};
        for (const auto& panel : panels)
            add_controls(panel, over ? lower(panel.name.text) : std::string{}, controls);
    } else {
        const auto shown = shown_panels(runtime);
        // The last panel is in front.
        for (auto panel = shown.panels.rbegin(); panel != shown.panels.rend(); ++panel)
            add_controls(*panel, shown.dialog ? lower(panel->name.text) : std::string{}, controls);
        for (const auto& stop : setup_buttons(runtime)) {
            const bool listed = std::ranges::any_of(controls, [&](const auto& control) {
                return control.name == stop.name;
            });
            if (listed)
                continue;
            AutomationControl button;
            button.name = stop.name;
            button.x = stop.x;
            button.y = stop.y;
            button.width = stop.width;
            button.height = stop.height;
            button.visible = true;
            button.enabled = true;
            controls.push_back(std::move(button));
        }
    }
    oa::app::conceal_behind_modal(controls);
    for (auto& control : controls)
        oa::app::finish_control_access(control);
}

/// Returns a seat's name.
std::string seat_name(const KingdomsPlayer& player) {
    return {player.name, strnlen(player.name, sizeof player.name)};
}

/// Tells whether the match has its result, and which.
///
/// @return "victory" or "defeat" for the local player; empty while it goes on
std::string_view outcome_of(const KingdomsGame& game) {
    if (game.finish_clock < 0)
        return {};
    return (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0 ? "victory" : "defeat";
}

/// Tells whether the match stands still.
bool paused_in(const KingdomsGame& game) {
    return (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
}

/// Writes one seat of the match.
void write_seat(
    automation::JsonWriter& json,
    const LiveBattle& battle,
    const KingdomsGame& game,
    std::size_t seat
) {
    namespace tick = sim::core::tick;
    const KingdomsPlayer& player = game.players[seat];
    const KingdomsPlayerInfo* info = battle_seat(battle, seat);
    const bool local = seat == game.local_seat;
    const bool remote = player.status == tick::behind_seat_status;
    json.begin_object();
    json.key("slot");
    json.integer(static_cast<int64_t>(seat));
    json.key("name");
    json.string(seat_name(player));
    json.key("status");
    json.string(local ? "local" : remote ? "remote" : "computer");
    json.key("side");
    if (info != nullptr)
        json.integer(info->side);
    else
        json.null();
    json.key("side_name");
    if (info != nullptr && info->side < game.side_count) {
        const auto& name = game.sides[info->side].name;
        json.string({name, strnlen(name, sizeof name)});
    } else {
        json.null();
    }
    json.key("colour");
    if (info != nullptr)
        json.integer(info->colour);
    else
        json.null();
    json.key("allies");
    json.begin_array();
    for (std::size_t other = 0; other != OA_KINGDOMS_PLAYER_COUNT; ++other)
        if (other != seat && game.players[other].occupied && player.allied[other] != 0)
            json.integer(static_cast<int64_t>(other));
    json.end_array();
    json.key("computer");
    json.boolean(!local && !remote);
    json.key("local");
    json.boolean(local);
    json.key("kills");
    json.integer(static_cast<int16_t>(player.kills));
    json.key("losses");
    json.integer(static_cast<int16_t>(player.losses));
    json.key("units_created");
    json.integer(player.units_built);
    json.end_object();
}

/// Writes the match answer's members, under the names every game gives them.
void write_match(automation::JsonWriter& json, const Runtime& runtime) {
    const KingdomsGame* game = match_of(runtime);
    json.key("in_match");
    json.boolean(game != nullptr);
    json.key("paused");
    json.boolean(game != nullptr && paused_in(*game));
    json.key("speed");
    if (game != nullptr)
        json.integer(battle_speed(*runtime.battle));
    else
        json.null();
    json.key("players");
    json.begin_array();
    for (std::size_t seat = 0; game != nullptr && seat != OA_KINGDOMS_PLAYER_COUNT; ++seat)
        if (game->players[seat].occupied)
            write_seat(json, *runtime.battle, *game, seat);
    json.end_array();
    json.key("local_player");
    if (game != nullptr)
        json.integer(game->local_seat);
    else
        json.null();
    const std::string_view outcome = game != nullptr ? outcome_of(*game) : std::string_view{};
    json.key("game_over");
    json.boolean(!outcome.empty());
    json.key("outcome");
    if (!outcome.empty())
        json.string(outcome);
    else
        json.null();
}

/// What the endpoint was last told of the game, for its events.
struct Watch : automation::ScreenWatch {
    bool playing{};                           ///< a match was running
    std::weak_ptr<const LiveBattle> battle{}; ///< the battle it was
    bool paused{};                            ///< it stood still
    int32_t speed{};                          ///< its speed
    bool decided{};                           ///< its result was sent
};

/// Returns the process's watch, kept for the endpoint's client between runs.
Watch& watch() {
    static Watch kept;
    return kept;
}

/// Sends the events of what changed in the match since the last frame.
void watch_match(const Runtime& runtime, const automation::EventHooks& hooks) {
    Watch& last = watch();
    const KingdomsGame* game = match_of(runtime);
    // A mission played again starts in the frame that left the lost one.
    if (last.playing && (game == nullptr || last.battle.lock() != runtime.battle)) {
        automation::send_match_change(hooks, "ended");
        last.playing = false;
    }
    if (game == nullptr)
        return;
    const bool paused = paused_in(*game);
    const int32_t speed = battle_speed(*runtime.battle);
    if (!last.playing) {
        last.playing = true;
        last.battle = runtime.battle;
        last.paused = paused;
        last.speed = speed;
        last.decided = false;
        automation::send_match_change(hooks, "started");
    }
    if (paused != last.paused)
        automation::send_pause(hooks, paused);
    if (speed != last.speed)
        automation::send_speed(hooks, speed);
    last.paused = paused;
    last.speed = speed;
    const std::string_view outcome = outcome_of(*game);
    if (last.decided || outcome.empty())
        return;
    last.decided = true;
    if (auto event = automation::begin_wanted_event(hooks, automation::event_kind::game_over)) {
        event->key("outcome");
        event->string(outcome);
        event->key("winner");
        if (outcome == "victory")
            event->string(seat_name(game->players[game->local_seat]));
        else
            event->null();
        hooks.send(hooks.context, *event);
    }
}

/// The run while the endpoint is served, with what its answers point into.
struct Served {
    Runtime& runtime;
    std::map<std::string, std::string> preferences{};
    std::filesystem::path file{};
    std::string hovered{};
    Surface composed{};
};

Served& served(void* context) {
    return *static_cast<Served*>(context);
}

/// Sends what changed on the screen and in the match since the last frame.
void send_events(void* context, automation::Endpoint& endpoint) {
    Runtime& runtime = served(context).runtime;
    const auto hooks = automation::endpoint_hooks(endpoint);
    automation::ObservedScreen now;
    now.screen = screen_of(runtime);
    const bool changed = automation::screen_event_due(watch(), now.screen);
    // The controls are listed only for a client that is told of them.
    now.focus_read = endpoint.subscribed(automation::event_kind::focus);
    if (changed || now.focus_read) {
        std::vector<AutomationControl> controls;
        controls_of(runtime, controls);
        if (changed)
            now.dialogs = automation::dialog_names(controls);
        if (now.focus_read)
            automation::read_shown_focus(now, controls);
    }
    automation::watch_screen(watch(), now, hooks);
    watch_match(runtime, hooks);
}

/// Copies the composed frame's colours.
const Surface* composed_picture(void* context) {
    Served& run = served(context);
    if (!run.runtime.frame)
        return nullptr;
    const Frame& frame = whole_battle(run.runtime);
    Surface& picture = run.composed;
    picture.width = static_cast<uint32_t>(frame.width());
    picture.height = static_cast<uint32_t>(frame.height());
    picture.rgb.clear();
    picture.rgb.reserve(std::size_t{picture.width} * picture.height * 3);
    for (int y = 0; y < frame.height(); ++y) {
        const auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        for (int x = 0; x < frame.width(); ++x) {
            const uint32_t colour = oa::present::output::rgb1555_display(row[x]);
            for (const int shift : {16, 8, 0})
                picture.rgb.push_back(static_cast<uint8_t>(colour >> shift));
        }
    }
    return &picture;
}

/// Binds the endpoint's table to a run.
automation::ServedGameHooks hooks_of(Served& run) {
    automation::ServedGameHooks hooks;
    hooks.game = "kingdoms";
    hooks.context = &run;
    hooks.window = [](void* context) -> uint32_t {
        return SDL_GetWindowID(served(context).runtime.window->shell()->window());
    };
    hooks.screen = [](void* context) { return screen_of(served(context).runtime); };
    hooks.pointer = [](void* context, int32_t* x, int32_t* y) {
        const Runtime& runtime = served(context).runtime;
        const bool playing = runtime.showing_battle || !runtime.menu;
        *x = playing ? runtime.battle_x : runtime.menu->pointer_x();
        *y = playing ? runtime.battle_y : runtime.menu->pointer_y();
    };
    hooks.camera = [](void* context, int32_t* x, int32_t* y) {
        const Runtime& runtime = served(context).runtime;
        const KingdomsGame* game = runtime.showing_battle ? match_of(runtime) : nullptr;
        if (game == nullptr)
            return false;
        *x = static_cast<int32_t>(game->view_x);
        *y = static_cast<int32_t>(game->view_y);
        return true;
    };
    hooks.controls = [](void* context, std::vector<AutomationControl>& controls) {
        controls_of(served(context).runtime, controls);
    };
    hooks.hovered = [](void* context) -> const char* {
        Served& run = served(context);
        if (run.runtime.showing_battle || !run.runtime.menu)
            return nullptr;
        run.hovered = run.runtime.menu->hover_name();
        return run.hovered.empty() ? nullptr : run.hovered.c_str();
    };
    hooks.preferences = [](void* context) -> const std::map<std::string, std::string>* {
        Served& run = served(context);
        run.preferences = runtime_calls::current_preferences(run.runtime, run.file);
        return &run.preferences;
    };
    hooks.preferences_file = [](void* context) -> const std::filesystem::path* {
        return &served(context).file;
    };
    hooks.tick = [](void* context) -> uint32_t {
        const KingdomsGame* game = match_of(served(context).runtime);
        return game != nullptr ? game->sim_tick : 0;
    };
    hooks.match = [](void* context,
                     automation::Endpoint&,
                     const automation::Request& request,
                     automation::Answer& answer) {
        const auto asked = automation::state_hash_asked(request, answer);
        if (!asked)
            return;
        const Runtime& runtime = served(context).runtime;
        write_match(answer.json, runtime);
        if (!*asked || !runtime.battle)
            return;
        if ((runtime.lan || runtime.watch) && runtime.battle->state) {
            answer.json.key("unit_digest");
            answer.json.string(unit_digest(*runtime.battle->state));
        }
        if (const auto digest = battle_digest(*runtime.battle)) {
            char digits[9];
            std::snprintf(digits, sizeof digits, "%08x", *digest);
            answer.json.key("state_hash");
            answer.json.string(digits);
        }
    };
    hooks.room =
        [](void*, automation::Endpoint&, const automation::Request&, automation::Answer& answer) {
            answer.refuse("unsupported", "Kingdoms reports its battle room as a screen's controls");
        };
    hooks.screen_watch = [](void*) -> automation::ScreenWatch* { return &watch(); };
    hooks.send_events = send_events;
    hooks.start_capture = [](void* context, Surface* into) {
        return served(context).runtime.window->start_copying(into);
    };
    hooks.stop_capture = [](void* context, const Surface* into) {
        served(context).runtime.window->stop_copying(into);
    };
    hooks.composed = composed_picture;
    // The keys and buttons a battle holds are those whose events it took.
    hooks.quit = [](void* context) { served(context).runtime.cinema.quit = true; };
    return hooks;
}

} // namespace

namespace runtime_calls {

std::string endpoint_refusal(bool headless) {
    if (!headless || !automation::serving().options.enabled)
        return {};
    return "--fark cannot be used with --headless-check: the automation endpoint is served from "
           "the game's main loop.";
}

void open_endpoint(Runtime& runtime) {
    automation::open_serving(runtime.preferences_file.value_or(prefs::default_file()));
    if (!automation::serving_now())
        return;
    runtime.cinema.each_picture = [&runtime](bool shown) {
        serve_endpoint(runtime, shown ? oa::app::FrameStage::presented : oa::app::FrameStage::pump);
    };
}

void serve_endpoint(Runtime& runtime, oa::app::FrameStage stage) {
    if (!runtime.window || !automation::serving_now())
        return;
    Served run{
        .runtime = runtime, .file = runtime.preferences_file.value_or(prefs::default_file())
    };
    automation::serving().endpoint.serve(hooks_of(run), stage);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
