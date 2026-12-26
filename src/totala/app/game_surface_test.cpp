// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The OA layer over a game that is only two records (GameSurface and
// EngineServices): no match, no menu and no window of any game. It shows
// what each record gives reaching the player, and what a game that leaves a
// member out gets instead, as the records' headers say.

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/front_buttons.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/oa_layer/overlays.hpp"
#include "oa/ui/oa_layer/window_placement.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {

using namespace oa::app;
using namespace oa::ui::oa_layer;
namespace kit = oa::ui::kit;
namespace artless = oa::ui::frontend_renderer;
namespace keys = oa::ui::key_bindings;
namespace layout = oa::ui::display_layout;
namespace settings = oa::ui::engine_settings;
namespace places = oa::ui::oa_layer::overlay_placement;

/// A screen of the made-up game's front end.
constexpr ScreenId kFrontScreen = 7;
/// Another of them.
constexpr ScreenId kOtherScreen = 8;

/// What the made-up game and its engine hold, and what was asked of them.
struct World {
    GamePlace place{GamePlace::front_end};          ///< where the player is
    ScreenId screen{kFrontScreen};                  ///< the screen shown
    bool match_loaded{};                            ///< a match is loaded
    bool match_finished{};                          ///< it has ended
    bool menu_shown{};                              ///< the in-match menu shows
    bool modal_shown{};                             ///< a message box of the game shows
    bool pauses{true};                              ///< the menu opens when asked
    layout::MatchLayout laid_out{};                 ///< the match's layout
    layout::Rect area{};                            ///< the overlays' area
    layout::Rect button{};                          ///< the in-match menu's button
    bool button_fitted{};                           ///< it was asked for in the safe area
    BattlefieldText text{};                         ///< the battlefield's words
    SettingsFacts facts{};                          ///< what the game knows at Settings
    SettingsOpening opening{};                      ///< what the engine knows there
    std::filesystem::path folder{};                 ///< the folder of every button
    FolderOpening opened_folder{};                  ///< how opening it went
    KeptSettings kept{};                            ///< what OK kept
    settings::EngineSettings current{};             ///< the settings in effect
    ModOptionsFacts mod{};                          ///< the mod's options
    std::map<std::string, std::string> preferences; ///< the preferences
    std::vector<keys::ActionEvent> actions{};       ///< what this frame's key fired
    std::string key_action{};                       ///< what the layout gives every key
    std::vector<LatchChip> chips{};                 ///< the latches that are on
    std::vector<AutomationControl> controls{};      ///< the controls shown
    std::vector<PresenceBadge> badges{};            ///< the players' OA badges
    FrontPictureSize picture{640, 480};             ///< the front end's picture
    ScreenRegistry registry{};                      ///< the game's registered screens
    SDL_Renderer* renderer{};                       ///< the window's renderer
    bool library_allowed{};                         ///< the Library may stand off the main menu
    std::string page{"orders"};                     ///< the page of the in-match panel
    /// The base packages name. The view in the Library facts points here.
    std::string base_game{"ta-3.1c"};
    uint64_t facts_generation{7}; ///< moves when the Library facts would
    /// The host the Library members are called with. Its context is this world.
    LibraryHost library{};
    int32_t library_height{40};       ///< the Library button's height
    bool touch{};                     ///< the touch controls are on
    bool phone{};                     ///< the window is phone class
    bool refreshed{};                 ///< the open dialog shows something else
    std::vector<std::string> calls{}; ///< what was asked, in order

    /// Notes a call.
    ///
    /// @param call what was asked
    void note(std::string call) { calls.push_back(std::move(call)); }

    /// Tells how many times something was asked.
    ///
    /// @param call what was asked
    /// @return the count
    [[nodiscard]] std::ptrdiff_t count(std::string_view call) const {
        return std::count(calls.begin(), calls.end(), call);
    }
};

/// Returns the world a record's context is.
///
/// @param context the context
/// @return the world
World& world_of(void* context) {
    return *static_cast<World*>(context);
}

/// Returns the word of a settings step.
///
/// @param step the step
/// @return the word
std::string word(SettingsStep step) {
    switch (step) {
    case SettingsStep::opened:
        return "opened";
    case SettingsStep::changed:
        return "changed";
    case SettingsStep::closing:
        return "closing";
    case SettingsStep::kept:
        return "kept";
    case SettingsStep::put_back:
        return "put_back";
    }
    return "?";
}

/// Returns a game that gives only its front end and its match's layout.
///
/// @param world what it answers from
/// @return the record
GameSurface small_game(World& world) {
    GameSurface game;
    game.context = &world;
    game.place = [](void* context) { return world_of(context).place; };
    game.screen = [](void* context) { return world_of(context).screen; };
    game.front_picture_size = [](void* context) { return world_of(context).picture; };
    game.match_loaded = [](void* context) { return world_of(context).match_loaded; };
    game.match_layout = [](void* context) -> const layout::MatchLayout* {
        return &world_of(context).laid_out;
    };
    return game;
}

/// Returns a game that gives every member of the record.
///
/// @param world what it answers from
/// @return the record
GameSurface whole_game(World& world) {
    GameSurface game = small_game(world);
    game.screen_name = [](void* context) {
        return std::string(world_of(context).screen == kFrontScreen ? "front" : "other");
    };
    game.match_panel_page = [](void* context) { return world_of(context).page; };
    game.match_finished = [](void* context) { return world_of(context).match_finished; };
    game.match_running = [](void*) { return true; };
    game.clock_held = [](void*) { return false; };
    game.game_menu_shown = [](void* context) { return world_of(context).menu_shown; };
    game.game_modal_shown = [](void* context) { return world_of(context).modal_shown; };
    game.pause = [](void* context) {
        World& world = world_of(context);
        world.note("pause");
        world.menu_shown = world.pauses;
        return world.menu_shown;
    };
    game.front_buttons_shown = [](void* context) {
        return world_of(context).place == GamePlace::main_menu;
    };
    game.front_button_places = [](void* context) {
        FrontButtonPlaces at;
        at.library = {10, 20, 30, world_of(context).library_height};
        at.settings = {50, 20, 30, 40};
        return at;
    };
    game.presence_badges = [](void* context, std::vector<PresenceBadge>& badges) {
        badges = world_of(context).badges;
    };
    game.next_match_layout = [](void* context, layout::MatchLayout& laid) {
        laid = world_of(context).laid_out;
        return true;
    };
    game.overlay_area = [](void* context) { return world_of(context).area; };
    game.battlefield_text = [](void* context) { return world_of(context).text; };
    game.match_button_place = [](void* context, bool fit_safe_area) {
        world_of(context).button_fitted = fit_safe_area;
        return world_of(context).button;
    };
    game.match_button_face = [](void*, const MatchButtonLook& look) {
        MatchButtonFace face;
        face.width = 2;
        face.height = 1;
        const uint8_t red = look.pressed ? uint8_t{200} : uint8_t{100};
        face.rgba = {red, 1, 2, 255, 0, 0, 0, 0};
        return face;
    };
    game.settings_facts = [](void* context, SettingsFacts& facts) {
        world_of(context).note("settings_facts");
        facts = world_of(context).facts;
    };
    game.player_folder = [](void* context, settings::FolderButton) {
        return world_of(context).folder;
    };
    game.apply_game_rows = [](void* context,
                              const settings::EngineSettings&,
                              const settings::EngineSettings&,
                              SettingsStep step) {
        world_of(context).note("game rows " + word(step));
    };
    game.apply_mod_options = [](void* context, const settings::ModOptions&, SettingsStep step) {
        world_of(context).note("mod options " + word(step));
    };
    game.play_sound = [](void* context, LayerSound sound) {
        constexpr std::array names{"sound open", "sound accept", "sound cancel", "sound press"};
        world_of(context).note(names.at(static_cast<std::size_t>(sound)));
    };
    game.screen_registry = [](void* context) -> const ScreenRegistry* {
        return &world_of(context).registry;
    };
    game.keep_own_screens = [](void* context) { world_of(context).note("keep_own_screens"); };
    game.automation_controls = [](void* context, std::vector<AutomationControl>& controls) {
        controls = world_of(context).controls;
    };
    return game;
}

/// Returns an engine that gives what the tests look at.
///
/// @param world what it answers from
/// @return the record
EngineServices whole_engine(World& world) {
    EngineServices engine;
    engine.context = &world;
    engine.renderer = [](void* context) { return world_of(context).renderer; };
    engine.window_placement = [](void* context, automation::WindowPlacement& placement) {
        placement.renderer = world_of(context).renderer;
        return true;
    };
    engine.touch_controls_active = [](void* context) { return world_of(context).touch; };
    engine.touch_phone_class = [](void* context) { return world_of(context).phone; };
    engine.finger_pointer = [](void*) { return true; };
    engine.finger_reach = [](void*, double canvas_per_pixel) {
        return static_cast<int32_t>(9.0 * canvas_per_pixel);
    };
    engine.start_text_input = [](void* context, layout::Rect) {
        world_of(context).note("start_text_input");
    };
    engine.stop_text_input = [](void* context) { world_of(context).note("stop_text_input"); };
    engine.screen_action_for_key = [](void* context, uint32_t, uint16_t) {
        return world_of(context).key_action;
    };
    engine.action_events = [](void* context) {
        return std::span<const keys::ActionEvent>(world_of(context).actions);
    };
    engine.latch_chips = [](void* context, std::vector<LatchChip>& chips) {
        chips = world_of(context).chips;
    };
    engine.keys_overlay_place = [](void*) { return layout::Rect{200, 100, 300, 150}; };
    engine.preferences = [](void* context) { return &world_of(context).preferences; };
    engine.write_preferences = [](void* context) { world_of(context).note("write_preferences"); };
    engine.settings_in_effect = [](void* context) -> const settings::EngineSettings* {
        return &world_of(context).current;
    };
    engine.settings_opening = [](void* context, SettingsOpening& opening) {
        world_of(context).note("settings_opening");
        opening = world_of(context).opening;
    };
    engine.fill_settings = [](void* context, settings::Dialog&) {
        world_of(context).note("fill_settings");
    };
    engine.finish_filling_settings = [](void* context, settings::Dialog&) {
        world_of(context).note("finish_filling_settings");
    };
    engine.refresh_settings = [](void* context, settings::Dialog&) {
        world_of(context).note("refresh_settings");
        return world_of(context).refreshed;
    };
    engine.end_settings_work = [](void* context) { world_of(context).note("end_settings_work"); };
    engine.take_renderer_retry = [](void* context, settings::Dialog&) {
        world_of(context).note("take_renderer_retry");
    };
    engine.apply_changed_settings = [](void* context, settings::Dialog&) {
        world_of(context).note("apply_changed_settings");
    };
    engine.apply_access_choices = [](void* context, const settings::EngineSettings&) {
        world_of(context).note("apply_access_choices");
    };
    engine.keep_settings = [](void* context, settings::Dialog&) {
        world_of(context).note("keep_settings");
        return world_of(context).kept;
    };
    engine.note_settings_left = [](void* context, settings::Page, const settings::DeveloperList&) {
        world_of(context).note("note_settings_left");
    };
    engine.apply_screen_size = [](void* context, settings::ScreenSize) {
        world_of(context).note("apply_screen_size");
    };
    engine.report_failed_save = [](void* context, const std::string& reason) {
        world_of(context).note("failed: " + reason);
    };
    engine.put_back_settings = [](void* context, settings::Dialog&) {
        world_of(context).note("put_back_settings");
    };
    engine.take_settings_request = [](void* context, settings::Dialog&, settings::DialogAction) {
        world_of(context).note("take_settings_request");
    };
    engine.open_folder = [](void* context, const std::filesystem::path& folder) {
        world_of(context).note("open_folder " + folder.generic_string());
        return world_of(context).opened_folder;
    };
    engine.mod_options_offered = [](void*) { return true; };
    engine.mod_options = [](void* context, ModOptionsFacts& facts) {
        world_of(context).note("mod_options");
        facts = world_of(context).mod;
    };
    world.library.context = &world;
    engine.library_host = &world.library;
    engine.open_library = [](void* host, std::optional<oa::ui::library::Tab> tab) {
        auto& world = *static_cast<World*>(static_cast<LibraryHost*>(host)->context);
        world.note(tab == oa::ui::library::Tab::games ? "open_library games" : "open_library");
    };
    engine.library_mark = [](void*) {
        kit::OaButtonMark mark;
        mark.corner = kit::OaButtonCorner::count;
        mark.count = 3;
        return mark;
    };
    engine.library_update_count = [](void*) { return std::size_t{2}; };
    engine.connection_badge = [](void*, bool match_running, bool) {
        return match_running ? std::string_view("PLAYING") : std::string_view("IDLE");
    };
    engine.forget_room_reads = [](void* context) { world_of(context).note("forget_room_reads"); };
    engine.keep_setup_screens = [](void* context) { world_of(context).note("keep_setup_screens"); };
    engine.keep_room_screens = [](void* context) { world_of(context).note("keep_room_screens"); };
    return engine;
}

/// What the probe screen was given.
struct Probe {
    std::vector<int32_t> reaches{}; ///< the finger's reach of each pointer event
    std::vector<kit::Key> keys{};   ///< the kit keys it was given
    std::string typed{};            ///< the text it was given
    bool field{true};               ///< it has a text field
    bool shown_in_match{};          ///< it shows over a match, not the front end
};

/// A screen of the layer that notes what it is given, 100 by 50 points in
/// the top left corner.
class ProbeScreen final : public LayerScreen {
  public:

    /// Makes the screen.
    ///
    /// @param probe where it notes what it is given; outlives it
    explicit ProbeScreen(Probe& probe) : probe_(probe) {}

    [[nodiscard]] std::string_view name() const override { return "probe"; }

    [[nodiscard]] LayerPlacement placement(const LayerView& view) const override {
        LayerPlacement placed;
        if (view.match != probe_.shown_in_match)
            return placed;
        placed.shown = {0, 0, 100, 50};
        placed.points_width = 100;
        placed.points_height = 50;
        placed.scale_percent = 100;
        return placed;
    }

    [[nodiscard]] bool modal() const override { return true; }

    [[nodiscard]] bool backdrop() const override { return false; }

    void draw(const kit::Canvas& canvas) const override {
        kit::fill_rect(canvas, {0, 0, 100, 50}, {200, 100, 50});
    }

    LayerAnswer pointer(ScreenInputKind, uint8_t, kit::Point, int32_t finger_reach) override {
        probe_.reaches.push_back(finger_reach);
        return LayerAnswer::none;
    }

    LayerAnswer key(kit::Key pressed, uint32_t) override {
        probe_.keys.push_back(pressed);
        return LayerAnswer::none;
    }

    LayerAnswer wheel(kit::Point, float) override { return LayerAnswer::none; }

    LayerAnswer text(std::string_view utf8) override {
        probe_.typed += utf8;
        return LayerAnswer::none;
    }

    [[nodiscard]] std::optional<kit::Rect> text_field() const override {
        if (!probe_.field)
            return std::nullopt;
        return kit::Rect{10, 10, 40, 12};
    }

    [[nodiscard]] kit::DisplayList display_list() const override { return {}; }

    [[nodiscard]] kit::Interaction interaction() const override { return {}; }

    LayerAnswer tick() override { return LayerAnswer::none; }

    [[nodiscard]] uint64_t revision() const override { return 0; }

    void close(bool) override {}

  private:

    Probe& probe_;
};

/// Returns a key press.
///
/// @param key the key
/// @param modifiers its modifiers
/// @return the event
ScreenInput pressed(uint32_t key, uint16_t modifiers = 0) {
    ScreenInput input;
    input.kind = ScreenInputKind::key_down;
    input.key = key;
    input.modifiers = modifiers;
    return input;
}

/// Returns a pointer event of the left button.
///
/// @param kind what it did
/// @param x its column
/// @param y its row
/// @return the event
ScreenInput pointer(ScreenInputKind kind, float x, float y) {
    ScreenInput input;
    input.kind = kind;
    input.button = 1;
    input.clicks = 1;
    input.x = x;
    input.y = y;
    return input;
}

/// Returns a request for a notice of one paragraph.
///
/// @return the request
NoticeRequest one_notice() {
    static const char* const paragraphs[] = {"Something happened."};
    NoticeRequest request;
    request.title = "NOTICE";
    request.paragraphs = paragraphs;
    request.paragraph_count = 1;
    return request;
}

/// Returns the control of a name a layer lists.
///
/// @param layer the layer
/// @param name the control's name
/// @return the control; nothing when it lists none
std::optional<AutomationControl> listed(const OaLayer& layer, std::string_view name) {
    std::vector<AutomationControl> controls;
    layer.automation_controls(controls);
    for (const AutomationControl& control : controls)
        if (control.name == name)
            return control;
    return std::nullopt;
}

/// Returns where an overlay lays itself out.
///
/// @param layer the layer
/// @param name the overlay's name
/// @return its place; empty when it has none
layout::Rect unplaced(const OaLayer& layer, std::string_view name) {
    for (const OaLayer::ArrangedOverlay& overlay : layer.arranged_overlays())
        if (overlay.name == name)
            return overlay.unplaced;
    return {};
}

/// Tells whether a rectangle is the one named by its edges' place and size.
///
/// @param rect the rectangle
/// @param x its left column
/// @param y its top row
/// @param width its columns
/// @param height its rows
/// @return true when every field matches
bool rect_is(const layout::Rect& rect, int32_t x, int32_t y, int32_t width, int32_t height) {
    return rect.x == x && rect.y == y && rect.width == width && rect.height == height;
}

/// Puts the world in a match laid out on a 1024 by 768 window.
///
/// @param world the world
void enter_match(World& world) {
    world.place = GamePlace::match;
    world.match_loaded = true;
    world.laid_out = layout::make_match_layout(1024, 768);
    world.area = {
        world.laid_out.battlefield_x(),
        world.laid_out.battlefield_y(),
        world.laid_out.battlefield_width(),
        world.laid_out.battlefield_height()
    };
}

/// A layer over two empty records shows nothing, takes nothing and draws
/// nothing, whatever is asked of it.
void check_empty_records() {
    OaLayer layer(GameSurface{}, EngineServices{});
    const LayerView seen = layer.view();
    OA_CHECK(!seen.match);
    OA_CHECK(seen.game_screen == GameScreen(ScreenId{0}));
    OA_CHECK(seen.picture_size.x == 0 && seen.picture_size.y == 0);
    // No fonts of the game's own: the interface's, and a screen would show,
    // but for a front end of no size.
    OA_CHECK(layer.shared_fonts() != nullptr);
    OA_CHECK(layer.queue_notice(one_notice()) != 0);
    OA_CHECK(layer.placement_of("registered").shown.width == 0);
    OA_CHECK(!layer.shows(false));

    OA_CHECK(!layer.take_input(pressed(SDLK_F2)));
    OA_CHECK(!layer.take_input(pointer(ScreenInputKind::pointer_down, 5.0F, 5.0F)));
    layer.restart_text_input();
    layer.tick();
    std::vector<AutomationControl> controls;
    layer.automation_controls(controls);
    OA_CHECK(controls.empty());

    oa::ui::frontend_renderer::Surface frame;
    frame.width = 4;
    frame.height = 4;
    frame.rgb.assign(48, 90);
    ScreenContext context;
    context.surface = &frame;
    OaLayer::overlay_draw(&context, &layer);
    OA_CHECK(std::count(frame.rgb.begin(), frame.rgb.end(), uint8_t{90}) == 48);
    const SDL_FRect area{0.0F, 0.0F, 4.0F, 4.0F};
    layer.present(&area);
    layer.present_mcp_badge();
    layer.note_family_opened();
    layer.present_family_ring();

    OA_CHECK(!layer.overlay_room() && !layer.arranging_room());
    OA_CHECK(layer.arranged_overlays().empty());
    OA_CHECK(!layer.open_arrange_overlays());
    OA_CHECK(!layer.match_button_shown());
    OA_CHECK(!layer.refresh_match());
    OA_CHECK(!layer.open_registered_screen("anything"));
    layer.open_settings_in_match();
    OA_CHECK(layer.settings_dialog() == nullptr);
    OA_CHECK(layer.window_size() == window_placement::WindowSize::automatic);
}

/// A notice and a dialog show over the game's screen they belong to, and
/// wait for the game's own message box.
void check_front_end() {
    World world;
    OaLayer layer(whole_game(world), whole_engine(world));
    OA_CHECK(layer.view().picture_size.x == 640 && layer.view().picture_size.y == 480);

    // The dialog of a piece of work stays with the screen it was opened over.
    layer.push(
        std::make_unique<WorkScreen>(
            layer, GameScreen(kFrontScreen), "WORKING", "One moment", WorkScreen::Host{}
        )
    );
    OA_CHECK(layer.shows(false));
    world.screen = kOtherScreen;
    OA_CHECK(!layer.shows(false));
    world.screen = kFrontScreen;
    OA_CHECK(layer.shows(false));
    layer.close_top();
    OA_CHECK(!layer.shows(false));

    world.modal_shown = true;
    OA_CHECK(layer.queue_notice(one_notice()) != 0);
    OA_CHECK(layer.waiting("registered") != nullptr);
    layer.tick();
    OA_CHECK(layer.find("registered") == nullptr);
    world.modal_shown = false;
    layer.tick();
    OA_CHECK(layer.find("registered") != nullptr);
    OA_CHECK(layer.placement_of("registered").shown.width > 0);

    // A game that gives no message box of its own never holds one back.
    World small;
    OaLayer plain(small_game(small), EngineServices{});
    OA_CHECK(plain.queue_notice(one_notice()) != 0);
    OA_CHECK(plain.find("registered") != nullptr);
}

/// The main menu's OA buttons show where the game leaves room for them, and
/// nowhere when it gives none.
void check_front_buttons() {
    World world;
    world.place = GamePlace::main_menu;
    const OaLayer layer(whole_game(world), whole_engine(world));
    const auto library = listed(layer, "oa.button");
    OA_CHECK(library && library->x == 10 && library->y == 20);
    OA_CHECK(library && library->width == 30 && library->height == 40);
    // Three packages and two updates, as the engine counts them.
    OA_CHECK(library && library->text.find('3') != std::string::npos);
    OA_CHECK(library && library->text.find('2') != std::string::npos);
    const auto open = listed(layer, OaLayer::settings_button_name);
    OA_CHECK(open && open->x == 50 && open->enabled);
    OA_CHECK(!listed(layer, "oa.game-switch"));
    OA_CHECK(layer.menu_button_windows().settings.x == 50);

    // A place of no height is a button that does not show.
    world.library_height = 0;
    OA_CHECK(!listed(layer, "oa.button") && listed(layer, OaLayer::settings_button_name));
    world.library_height = 40;

    // Off the main menu the game hides them.
    world.place = GamePlace::front_end;
    OA_CHECK(!listed(layer, "oa.button"));
    world.place = GamePlace::main_menu;

    // Without places there is no button to list; without the engine's
    // counts the Library's button says only its name.
    GameSurface placeless = whole_game(world);
    placeless.front_button_places = nullptr;
    OA_CHECK(!listed(OaLayer(placeless, whole_engine(world)), "oa.button"));
    GameSurface hidden = whole_game(world);
    hidden.front_buttons_shown = nullptr;
    OA_CHECK(!listed(OaLayer(hidden, whole_engine(world)), "oa.button"));
    const OaLayer wordless(whole_game(world), EngineServices{});
    const auto named = listed(wordless, "oa.button");
    OA_CHECK(named && named->text.find('3') == std::string::npos);
}

/// The main menu's OA buttons follow the pointer, and a press let go on the
/// same button asks for its screen.
void check_front_button_input() {
    World world;
    world.place = GamePlace::main_menu;
    OaLayer layer(whole_game(world), whole_engine(world));
    FrontButtons& buttons = layer.front_buttons();
    const auto moved = [&](ScreenInputKind kind, float x) {
        return buttons.take_input(pointer(kind, x, 30.0F));
    };
    // The middles of the Library and Settings buttons, and a place with
    // none.
    constexpr float library = 25.0F;
    constexpr float open = 65.0F;
    constexpr float nowhere = 300.0F;

    OA_CHECK(moved(ScreenInputKind::pointer_move, library) == FrontButtonAnswer::none);
    OA_CHECK(buttons.button_hovered && !buttons.settings_hovered);
    OA_CHECK(moved(ScreenInputKind::pointer_down, library) == FrontButtonAnswer::taken);
    OA_CHECK(buttons.button_pressed);
    OA_CHECK(moved(ScreenInputKind::pointer_up, library) == FrontButtonAnswer::open_library);
    OA_CHECK(!buttons.button_pressed);

    OA_CHECK(moved(ScreenInputKind::pointer_down, open) == FrontButtonAnswer::taken);
    OA_CHECK(buttons.settings_pressed && !buttons.button_pressed);
    OA_CHECK(moved(ScreenInputKind::pointer_up, open) == FrontButtonAnswer::open_settings);

    // Let go elsewhere, also on another button, a press opens nothing.
    OA_CHECK(moved(ScreenInputKind::pointer_down, library) == FrontButtonAnswer::taken);
    OA_CHECK(moved(ScreenInputKind::pointer_up, open) == FrontButtonAnswer::taken);
    OA_CHECK(moved(ScreenInputKind::pointer_down, open) == FrontButtonAnswer::taken);
    OA_CHECK(moved(ScreenInputKind::pointer_up, nowhere) == FrontButtonAnswer::taken);
    OA_CHECK(!buttons.settings_pressed);
    OA_CHECK(moved(ScreenInputKind::pointer_down, nowhere) == FrontButtonAnswer::none);
    OA_CHECK(moved(ScreenInputKind::pointer_up, nowhere) == FrontButtonAnswer::none);
    ScreenInput right = pointer(ScreenInputKind::pointer_down, library, 30.0F);
    right.button = SDL_BUTTON_RIGHT;
    OA_CHECK(buttons.take_input(right) == FrontButtonAnswer::none);

    // The key the player's layout gives Settings, as it is pressed.
    OA_CHECK(buttons.take_input(pressed(SDLK_F2)) == FrontButtonAnswer::none);
    keys::ActionEvent opens;
    opens.action = "ui.settings";
    opens.phase = keys::Phase::pressed;
    world.actions = {opens};
    OA_CHECK(buttons.take_input(pressed(SDLK_F2)) == FrontButtonAnswer::open_settings);
    world.actions.clear();

    // Under a screen that takes every input, and off the main menu, they
    // take nothing and let a held press go.
    const auto held = [&] {
        OA_CHECK(moved(ScreenInputKind::pointer_down, library) == FrontButtonAnswer::taken);
        return buttons.button_pressed && buttons.button_hovered;
    };
    OA_CHECK(held());
    world.place = GamePlace::front_end;
    OA_CHECK(moved(ScreenInputKind::pointer_up, library) == FrontButtonAnswer::none);
    OA_CHECK(!buttons.button_pressed && !buttons.button_hovered);
    world.place = GamePlace::main_menu;
    OA_CHECK(held());
    Probe probe;
    layer.push(std::make_unique<ProbeScreen>(probe));
    OA_CHECK(moved(ScreenInputKind::pointer_up, library) == FrontButtonAnswer::none);
    OA_CHECK(!buttons.button_pressed && !buttons.button_hovered);
}

/// Settings opens, changes and closes in the order the records' headers and
/// docs/development/game-surface.md give, and works with nobody to ask.
void check_settings_steps() {
    World world;
    world.place = GamePlace::main_menu;
    world.facts.skirmish_players = 5;
    world.facts.highest_unit_limit = 700;
    world.facts.match_enhanced_mode = true;
    world.opening.version = "0.0.1";
    world.opening.game_files = true;
    OaLayer layer(whole_game(world), whole_engine(world));
    settings::Dialog& dialog = layer.make_settings_dialog(settings::DialogKind::engine);
    const std::vector<std::string> opened{
        "game rows opened",
        "settings_opening",
        "settings_facts",
        "fill_settings",
        "finish_filling_settings"
    };
    OA_CHECK(world.calls == opened);
    OA_CHECK(dialog.chosen.skirmish_players == 5);
    OA_CHECK(dialog.match_enhanced_mode == std::optional<bool>(true));
    OA_CHECK(dialog.library_link);
    OA_CHECK(dialog.game_files);
    layer.push_settings(false);
    OA_CHECK(layer.find("settings") != nullptr);
    // It shows over the main menu and over no other screen of the front end.
    OA_CHECK(layer.shows(false));
    world.place = GamePlace::front_end;
    OA_CHECK(!layer.shows(false));
    world.place = GamePlace::main_menu;

    // Each frame the engine brings it up to date, and it is drawn again when
    // it shows something else.
    world.calls.clear();
    layer.tick();
    OA_CHECK(world.count("refresh_settings") == 1);
    const uint64_t before = layer.find("settings")->revision();
    layer.tick();
    OA_CHECK(layer.find("settings")->revision() == before);
    world.refreshed = true;
    layer.tick();
    OA_CHECK(layer.find("settings")->revision() == before + 1);
    world.refreshed = false;

    world.calls.clear();
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::changed));
    const std::vector<std::string> changed{
        "take_renderer_retry", "apply_changed_settings", "apply_access_choices"
    };
    OA_CHECK(world.calls == changed);

    // The engine's buttons are the engine's; the gallery is the layer's own.
    world.calls.clear();
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::check_content));
    OA_CHECK(world.calls == std::vector<std::string>{"take_settings_request"});
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::open_library));
    OA_CHECK(world.count("open_library") == 1);

    // A folder: the game names it, the engine opens it, the dialog says why not.
    world.calls.clear();
    world.opened_folder.reason = "no such place";
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::open_folder));
    OA_CHECK(world.calls.empty() && dialog.folder_notice.empty());
    world.folder = "somewhere/saves";
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::open_folder));
    OA_CHECK(world.calls == std::vector<std::string>{"open_folder somewhere/saves"});
    OA_CHECK(dialog.folder_notice == "no such place");
    world.opened_folder.opened = true;
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::open_folder));
    OA_CHECK(dialog.folder_notice.empty());

    // OK. The screen size waits until the dialog has gone, and a registered
    // page hears its key only once it is saved.
    static int applied = 0;
    settings::RegisteredWrite write;
    write.key = "page.key";
    write.value = "1";
    write.applied = [](void*, const char*, const char*) { ++applied; };
    world.kept.screen_size = settings::ScreenSize{};
    world.kept.registered = {write};
    world.calls.clear();
    OA_CHECK(layer.take_settings_action(settings::DialogAction::accepted));
    const std::vector<std::string> accepted{
        "end_settings_work",
        "game rows closing",
        "take_renderer_retry",
        "keep_settings",
        "note_settings_left",
        "apply_screen_size"
    };
    OA_CHECK(world.calls == accepted);
    OA_CHECK(applied == 1);
    OA_CHECK(layer.settings_dialog() == nullptr);

    // A save that failed is told, and no page hears of its key.
    std::ignore = layer.make_settings_dialog(settings::DialogKind::engine);
    world.kept.screen_size.reset();
    world.kept.failure = "disk full";
    world.calls.clear();
    OA_CHECK(layer.take_settings_action(settings::DialogAction::accepted));
    OA_CHECK(!world.calls.empty() && world.calls.back() == "failed: disk full");
    OA_CHECK(world.count("apply_screen_size") == 0);
    OA_CHECK(applied == 1);

    // Cancel: the engine puts the shared rows back, then the game its own.
    std::ignore = layer.make_settings_dialog(settings::DialogKind::engine);
    world.calls.clear();
    OA_CHECK(layer.take_settings_action(settings::DialogAction::cancelled));
    const std::vector<std::string> cancelled{
        "end_settings_work",
        "game rows closing",
        "put_back_settings",
        "game rows put_back",
        "note_settings_left"
    };
    OA_CHECK(world.calls == cancelled);
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::cancelled));

    // A dialog whose screen is taken off closes as Cancel closes it.
    std::ignore = layer.make_settings_dialog(settings::DialogKind::engine);
    layer.push_settings(false);
    world.calls.clear();
    layer.close_top();
    OA_CHECK(world.count("put_back_settings") == 1 && layer.settings_dialog() == nullptr);

    // Game files are brought in over the main menu alone, and only where the
    // engine can.
    world.opening.game_files = false;
    OA_CHECK(!layer.make_settings_dialog(settings::DialogKind::engine).game_files);
    layer.drop_settings_dialog();
    world.opening.game_files = true;
    world.place = GamePlace::front_end;
    OA_CHECK(!layer.make_settings_dialog(settings::DialogKind::engine).game_files);
    layer.drop_settings_dialog();
    world.place = GamePlace::main_menu;

    // A size kept with nobody to apply it is kept all the same.
    EngineServices unsized = whole_engine(world);
    unsized.apply_screen_size = nullptr;
    world.kept = {};
    world.kept.screen_size = settings::ScreenSize{};
    OaLayer fixed(whole_game(world), unsized);
    std::ignore = fixed.make_settings_dialog(settings::DialogKind::engine);
    OA_CHECK(fixed.take_settings_action(settings::DialogAction::accepted));

    // The options of a mod: their own facts and steps, none of Settings'.
    world.calls.clear();
    world.mod.version = "2.0";
    OA_CHECK(
        layer.make_settings_dialog(settings::DialogKind::mod_options).kind ==
        settings::DialogKind::mod_options
    );
    OA_CHECK(world.calls == std::vector<std::string>{"mod_options"});
    std::ignore = layer.take_settings_action(settings::DialogAction::changed);
    std::ignore = layer.take_settings_action(settings::DialogAction::accepted);
    std::ignore = layer.make_settings_dialog(settings::DialogKind::mod_options);
    std::ignore = layer.take_settings_action(settings::DialogAction::cancelled);
    const std::vector<std::string> mod_steps{
        "mod_options",
        "mod options changed",
        "end_settings_work",
        "mod options kept",
        "mod_options",
        "end_settings_work",
        "mod options put_back"
    };
    OA_CHECK(world.calls == mod_steps);

    // Nobody to ask: the dialog opens with the defaults and closes.
    World small;
    OaLayer plain(small_game(small), EngineServices{});
    const settings::Dialog& bare = plain.make_settings_dialog(settings::DialogKind::engine);
    OA_CHECK(bare.chosen.skirmish_players == settings::EngineSettings{}.skirmish_players);
    OA_CHECK(!bare.match_enhanced_mode && !bare.library_link);
    for (const auto action :
         {settings::DialogAction::changed,
          settings::DialogAction::check_content,
          settings::DialogAction::open_library,
          settings::DialogAction::open_folder})
        OA_CHECK(!plain.take_settings_action(action));
    OA_CHECK(bare.folder_notice.empty());
    OA_CHECK(plain.take_settings_action(settings::DialogAction::accepted));
    std::ignore = plain.make_settings_dialog(settings::DialogKind::mod_options);
    OA_CHECK(!plain.take_settings_action(settings::DialogAction::changed));
    OA_CHECK(plain.take_settings_action(settings::DialogAction::cancelled));
    OA_CHECK(plain.settings_dialog() == nullptr);
}

/// A game's own pages follow the registered ones and its facts reach the
/// dialog. Edit keys asks the engine for its key editor.
void check_game_settings_pages() {
    static std::vector<settings::RegisteredPage> own;
    own.assign(1, {});
    own.front().id = "games";
    own.front().title = "Games";

    World world;
    world.place = GamePlace::main_menu;
    world.facts.hacks_game = oa::data::mod_profile::kingdoms_base_game_id;
    world.facts.game_controls = true;
    world.facts.offered_renderers = {settings::Renderer::software, settings::Renderer::full_3d};
    GameSurface game = whole_game(world);
    game.registered_pages = [](void*) { return std::span<const settings::RegisteredPage>(own); };
    OaLayer layer(game, whole_engine(world));
    const settings::Dialog& dialog = layer.make_settings_dialog(settings::DialogKind::engine);
    OA_CHECK(dialog.registered_pages.size() == 1 && dialog.registered_pages.front().id == "games");
    OA_CHECK(dialog.game_controls);
    OA_CHECK(dialog.hacks_game == oa::data::mod_profile::kingdoms_base_game_id);
    OA_CHECK(dialog.offered_renderers == world.facts.offered_renderers);
    layer.push_settings(false);

    // Edit keys is the engine's, and Settings stays open under what it opens.
    world.calls.clear();
    OA_CHECK(!layer.take_settings_action(settings::DialogAction::edit_keys));
    OA_CHECK(world.calls == std::vector<std::string>{"take_settings_request"});
    OA_CHECK(layer.settings_dialog() != nullptr);

    // A game without them has no page of its own and every renderer.
    World small;
    small.place = GamePlace::main_menu;
    OaLayer plain(whole_game(small), whole_engine(small));
    const settings::Dialog& usual = plain.make_settings_dialog(settings::DialogKind::engine);
    OA_CHECK(usual.registered_pages.empty());
    OA_CHECK(usual.hacks_game == oa::data::mod_profile::base_game_id);
    OA_CHECK(usual.offered_renderers != world.facts.offered_renderers);
}

/// What holds a row of Settings is the engine's part with the game's over it.
void check_settings_locks() {
    SettingsFacts facts;
    const settings::Locks free = OaLayer::settings_locks({}, false, facts);
    const settings::Locks in_match = OaLayer::settings_locks({}, true, facts);
    settings::GameState loaded;
    loaded.in_game = true;
    const settings::Locks expected = settings::settings_locks(loaded);
    OA_CHECK(in_match.unit_limit == expected.unit_limit);
    OA_CHECK(in_match.unit_limit != free.unit_limit);
    // A replay and a shared match hold the rows of the match for its host.
    facts.replay = true;
    OA_CHECK(OaLayer::settings_locks({}, true, facts).unit_limit == settings::Lock::set_by_host);
    facts.replay = false;
    facts.shared_match = true;
    OA_CHECK(OaLayer::settings_locks({}, true, facts).shared_game);
    facts.shared_match = false;
    facts.enhanced_mode_lock = expected.unit_limit;
    OA_CHECK(OaLayer::settings_locks({}, false, facts).enhanced_mode == facts.enhanced_mode_lock);
}

/// In a match Settings opens by its key, by the options key and by the
/// button of the in-match menu, and only while the game lets it.
void check_match_settings() {
    World world;
    enter_match(world);
    world.button = {20, 200, 120, 30};
    OaLayer layer(whole_game(world), whole_engine(world));
    keys::ActionEvent opens;
    opens.action = "ui.settings";
    opens.phase = keys::Phase::pressed;
    world.actions = {opens};

    // Over the front end, or before its match is loaded, it does not open.
    world.place = GamePlace::main_menu;
    layer.open_settings_in_match();
    world.place = GamePlace::match;
    world.match_loaded = false;
    layer.open_settings_in_match();
    world.match_loaded = true;
    OA_CHECK(layer.settings_dialog() == nullptr && world.calls.empty());

    // The game's menu does not open: Settings stays closed.
    world.pauses = false;
    OA_CHECK(layer.take_input(pressed(SDLK_F2)));
    OA_CHECK(world.calls == std::vector<std::string>{"pause"});
    OA_CHECK(layer.settings_dialog() == nullptr);
    world.pauses = true;
    world.match_finished = true;
    std::ignore = layer.take_input(pressed(SDLK_F2));
    OA_CHECK(layer.settings_dialog() == nullptr);
    world.match_finished = false;
    std::ignore = layer.take_input(pressed(SDLK_F2));
    OA_CHECK(layer.settings_dialog() != nullptr);
    OA_CHECK(layer.modal_shown(true));
    OA_CHECK(world.count("sound open") == 1);
    OA_CHECK(!layer.settings_dialog()->library_link);

    // Settings goes with the menu it stands beside, as OK.
    world.menu_shown = false;
    world.calls.clear();
    layer.tick();
    OA_CHECK(layer.settings_dialog() == nullptr);
    OA_CHECK(world.count("keep_settings") == 1);
    OA_CHECK(world.count("put_back_settings") == 0);

    // The options key opens the mod's options while the mod has any.
    opens.action = "game.options-dialog";
    world.actions = {opens};
    std::ignore = layer.take_input(pressed(SDLK_F3));
    OA_CHECK(
        layer.settings_dialog() != nullptr &&
        layer.settings_dialog()->kind == settings::DialogKind::mod_options
    );
    EngineServices no_mod = whole_engine(world);
    no_mod.mod_options_offered = nullptr;
    OaLayer without(whole_game(world), no_mod);
    OA_CHECK(!without.take_input(pressed(SDLK_F3)));
    OA_CHECK(without.settings_dialog() == nullptr);

    // Without a way to pause, the key does nothing until the menu shows.
    world.menu_shown = false;
    opens.action = "ui.settings";
    world.actions = {opens};
    GameSurface unpaused = whole_game(world);
    unpaused.pause = nullptr;
    OaLayer still(unpaused, whole_engine(world));
    std::ignore = still.take_input(pressed(SDLK_F2));
    OA_CHECK(still.settings_dialog() == nullptr);
    world.menu_shown = true;
    std::ignore = still.take_input(pressed(SDLK_F2));
    OA_CHECK(still.settings_dialog() != nullptr);
}

/// The in-match menu's button stands, presses and draws as the game says.
void check_match_button() {
    World world;
    enter_match(world);
    world.button = {20, 200, 120, 30};
    world.menu_shown = true;
    OaLayer layer(whole_game(world), whole_engine(world));
    OA_CHECK(layer.match_button_shown());
    OA_CHECK(rect_is(layer.match_button_rect(), 20, 200, 120, 30));
    OA_CHECK(!world.button_fitted);
    // Fitted to the safe area on a phone's window while it is touched, and
    // not for either alone.
    world.touch = true;
    std::ignore = layer.match_button_rect();
    OA_CHECK(!world.button_fitted);
    world.phone = true;
    std::ignore = layer.match_button_rect();
    OA_CHECK(world.button_fitted);
    world.touch = false;
    std::ignore = layer.match_button_rect();
    OA_CHECK(!world.button_fitted);
    world.phone = false;
    OA_CHECK(layer.refresh_match());
    const auto button = listed(layer, "oa.button");
    OA_CHECK(button && button->x == 20 && button->y == 200);
    OA_CHECK(layer.covers_pointer(30.0F, 210.0F) && !layer.covers_pointer(300.0F, 400.0F));
    // Ctrl and L opens the Library where the button shows.
    OA_CHECK(layer.take_input(pressed(SDLK_L, kInputModifierCtrl)));
    OA_CHECK(world.count("open_library games") == 1);
    OA_CHECK(layer.take_input(pointer(ScreenInputKind::pointer_down, 30.0F, 210.0F)));
    OA_CHECK(layer.settings_dialog() == nullptr);
    OA_CHECK(layer.take_input(pointer(ScreenInputKind::pointer_up, 30.0F, 210.0F)));
    OA_CHECK(layer.settings_dialog() != nullptr);

    // The game's own drawing, its clear pixels clear.
    const LayerDrawing idle = layer.match_button_drawing(settings::ButtonLook::idle, false);
    OA_CHECK(idle.picture.width == 2 && idle.picture.height == 1);
    OA_CHECK(idle.picture.rgb.size() == 6 && idle.picture.rgb[0] == 100);
    OA_CHECK(idle.opacity.size() == 2 && idle.opacity[0] == 255 && idle.opacity[1] == 0);
    const LayerDrawing held = layer.match_button_drawing(settings::ButtonLook::pressed, false);
    OA_CHECK(held.picture.rgb[0] == 200);

    // Without one, the kit's button, as large as its place.
    GameSurface faceless = whole_game(world);
    faceless.match_button_face = nullptr;
    const OaLayer kit_button(faceless, whole_engine(world));
    const LayerDrawing drawn = kit_button.match_button_drawing(settings::ButtonLook::idle, false);
    OA_CHECK(drawn.picture.width == 120 && drawn.picture.height == 30);
    OA_CHECK(std::count(drawn.opacity.begin(), drawn.opacity.end(), uint8_t{255}) > 1000);

    // A square place holds the Settings icon alone, brighter while the
    // game's own keys rest on it.
    world.button = {20, 200, 48, 48};
    OaLayer icon_button(faceless, whole_engine(world));
    const LayerDrawing icon = icon_button.match_button_drawing(settings::ButtonLook::idle, false);
    OA_CHECK(icon.picture.width == 48 && icon.picture.height == 48);
    OA_CHECK(std::count(icon.opacity.begin(), icon.opacity.end(), uint8_t{0}) > 0);
    const auto shown = [&icon_button, &world] {
        artless::Surface frame;
        frame.width = static_cast<uint32_t>(world.laid_out.width);
        frame.height = static_cast<uint32_t>(world.laid_out.height);
        frame.rgb.assign(std::size_t{3} * frame.width * frame.height, 0);
        icon_button.compose_match(frame);
        return frame.rgb;
    };
    const auto resting = shown();
    icon_button.focus_match_button(true);
    OA_CHECK(shown() != resting);
    icon_button.focus_match_button(false);
    OA_CHECK(shown() == resting);

    // A menu without room for a button, or that does not show, has none.
    world.button = {};
    OA_CHECK(!layer.match_button_shown());
    world.button = {20, 200, 120, 30};
    GameSurface placeless = whole_game(world);
    placeless.match_button_place = nullptr;
    OA_CHECK(!OaLayer(placeless, whole_engine(world)).match_button_shown());
    GameSurface menuless = whole_game(world);
    menuless.game_menu_shown = nullptr;
    OA_CHECK(!OaLayer(menuless, whole_engine(world)).match_button_shown());
    world.menu_shown = false;
    OA_CHECK(!layer.match_button_shown());
    // With neither the button nor a screen a match shows nothing of it.
    OaLayer bare(whole_game(world), whole_engine(world));
    OA_CHECK(!bare.refresh_match());

    // A match without a layout shows no screen over it.
    GameSurface shapeless = whole_game(world);
    shapeless.match_layout = nullptr;
    Probe probe;
    probe.shown_in_match = true;
    OaLayer unlaid(shapeless, whole_engine(world));
    unlaid.push(std::make_unique<ProbeScreen>(probe));
    OA_CHECK(!unlaid.refresh_match());
    OaLayer laid(whole_game(world), whole_engine(world));
    laid.push(std::make_unique<ProbeScreen>(probe));
    OA_CHECK(laid.refresh_match());
}

/// The overlays over the battlefield lie where the game's words and area put
/// them: the chat line stands on the area's bottom edge, as tall as a line.
void check_overlays() {
    World world;
    enter_match(world);
    OaLayer layer(whole_game(world), whole_engine(world));
    const layout::Rect area = world.area;

    // A game that says nothing of its words: a line of 12 points at one
    // pixel a point, with 2 points above and below it.
    GameSurface unspoken = whole_game(world);
    unspoken.battlefield_text = nullptr;
    const OaLayer plain(unspoken, whole_engine(world));
    OA_CHECK(rect_is(
        unplaced(plain, places::chat_line), area.x, area.y + area.height - 16, area.width, 16
    ));
    // The latch chips, 6 points under its top, in the middle.
    OA_CHECK(rect_is(
        unplaced(plain, places::latch_chips),
        area.x + (area.width - 96) / 2,
        area.y + 6,
        96,
        kit::compact_metrics.chip_height
    ));

    // Lines of 10 points, two pixels a point: 20, and 4 above and below.
    world.text = {2, 10};
    OA_CHECK(rect_is(
        unplaced(layer, places::chat_line), area.x, area.y + area.height - 28, area.width, 28
    ));
    OA_CHECK(unplaced(layer, places::latch_chips).y == area.y + 12);

    // More latches on, a wider row of chips. None listed is one chip's room.
    LatchChip chip;
    chip.text = "A long name of a latch · latched";
    chip.filled = true;
    world.chips = {chip, chip};
    OA_CHECK(unplaced(layer, places::latch_chips).width > 2 * 96);
    EngineServices unlatched = whole_engine(world);
    unlatched.latch_chips = nullptr;
    OA_CHECK(unplaced(OaLayer(whole_game(world), unlatched), places::latch_chips).width == 2 * 96);

    // The keys overlay lies where the engine lays it out.
    OA_CHECK(rect_is(unplaced(layer, places::keys_overlay), 200, 100, 300, 150));
    EngineServices keyless = whole_engine(world);
    keyless.keys_overlay_place = nullptr;
    OA_CHECK(OaLayer(whole_game(world), keyless).keys_overlay_unplaced().width == 0);

    // A place of the player's moves an overlay once Move overlays is on.
    const auto room = layer.overlay_room();
    OA_CHECK(room.has_value());
    if (room) {
        places::OverlayPlace corner;
        corner.across = {places::Anchor::start, 0};
        corner.down = {places::Anchor::start, 0};
        OA_CHECK(layer.place_overlay(places::chat_line, room->size_class, corner));
        OA_CHECK(world.count("write_preferences") == 1 && !world.preferences.empty());
        const layout::Rect from{area.x + 50, area.y + 90, 200, 40};
        OA_CHECK(rect_is(
            layer.overlay_shown(places::chat_line, from), from.x, from.y, from.width, from.height
        ));
        world.current.move_overlays = true;
        OA_CHECK(rect_is(layer.overlay_shown(places::chat_line, from), area.x, area.y, 200, 40));
    }

    // Without an area, or a match, there is nowhere to put one.
    GameSurface arealess = whole_game(world);
    arealess.overlay_area = nullptr;
    OA_CHECK(!OaLayer(arealess, whole_engine(world)).overlay_room());
    GameSurface matchless = whole_game(world);
    matchless.match_loaded = nullptr;
    OA_CHECK(!OaLayer(matchless, whole_engine(world)).overlay_room());

    // On the front end Arrange overlays pictures the next match, for a game
    // that can say how it would lie.
    world.place = GamePlace::main_menu;
    const auto next = layer.arranging_room();
    OA_CHECK(next && next->window.width == 1024 && next->area.x == area.x);
    OA_CHECK(layer.open_arrange_overlays());
    GameSurface unlaid = whole_game(world);
    unlaid.next_match_layout = nullptr;
    OaLayer none(unlaid, whole_engine(world));
    OA_CHECK(!none.arranging_room() && !none.open_arrange_overlays());
}

/// The Classic look writes in the game's fonts, the Modern one in the
/// interface's; a game whose fonts are damaged shows no screen, and one
/// without fonts has the interface's in both.
void check_fonts() {
    World world;
    static int loads = 0;
    GameSurface game = whole_game(world);
    game.classic_fonts = [](void*, kit::Fonts&) {
        ++loads;
        return true;
    };
    const OaLayer layer(game, whole_engine(world));
    world.current.look = settings::Look::classic;
    const kit::Fonts* fonts = layer.shared_fonts();
    OA_CHECK(fonts != nullptr && fonts->modern == nullptr);
    world.current.look = settings::Look::modern;
    fonts = layer.shared_fonts();
    OA_CHECK(fonts != nullptr && fonts->modern != nullptr);
    OA_CHECK(loads == 1);

    GameSurface damaged = whole_game(world);
    damaged.classic_fonts = [](void*, kit::Fonts&) { return false; };
    OaLayer unread(damaged, whole_engine(world));
    OA_CHECK(unread.shared_fonts() == nullptr && unread.screen_fonts() == nullptr);
    OA_CHECK(unread.queue_notice(one_notice()) != 0);
    OA_CHECK(unread.placement_of("registered").shown.width == 0);

    world.current.look = settings::Look::classic;
    const OaLayer fontless(whole_game(world), whole_engine(world));
    const kit::Fonts* own = fontless.shared_fonts();
    OA_CHECK(own != nullptr && own->modern != nullptr);
}

/// A screen gets a finger's reach, the keys the layout names and a field's
/// text input from the engine, and does with a mouse and the kit's own keys
/// without it.
void check_input() {
    World world;
    Probe probe;
    OaLayer layer(whole_game(world), whole_engine(world));
    layer.push(std::make_unique<ProbeScreen>(probe));
    OA_CHECK(world.count("start_text_input") == 1);
    std::ignore = layer.take_input(pointer(ScreenInputKind::pointer_down, 20.0F, 20.0F));
    OA_CHECK(probe.reaches == std::vector<int32_t>{9});
    // The window's overlay gives nothing to the layer without an event.
    OA_CHECK(OaLayer::overlay_event(nullptr, &layer) == 0);
    ScreenContext eventless;
    OA_CHECK(OaLayer::overlay_event(&eventless, &layer) == 0);
    // The field's input starts again when the window asks for it.
    layer.restart_text_input();
    OA_CHECK(world.count("stop_text_input") == 1 && world.count("start_text_input") == 2);
    world.calls.clear();
    world.key_action = "ui.screen-cancel";
    std::ignore = layer.take_input(pressed(SDLK_Q));
    OA_CHECK(probe.keys == std::vector<kit::Key>{kit::Key::escape});
    probe.field = false;
    std::ignore = layer.take_input(pointer(ScreenInputKind::pointer_move, 20.0F, 20.0F));
    OA_CHECK(world.count("stop_text_input") == 1);

    EngineServices reachless = whole_engine(world);
    reachless.finger_reach = nullptr;
    Probe near;
    OaLayer close_by(whole_game(world), reachless);
    close_by.push(std::make_unique<ProbeScreen>(near));
    std::ignore = close_by.take_input(pointer(ScreenInputKind::pointer_down, 20.0F, 20.0F));
    OA_CHECK(near.reaches == std::vector<int32_t>{1});

    Probe plain;
    OaLayer bare(small_game(world), EngineServices{});
    bare.push(std::make_unique<ProbeScreen>(plain));
    std::ignore = bare.take_input(pointer(ScreenInputKind::pointer_down, 20.0F, 20.0F));
    OA_CHECK(plain.reaches == std::vector<int32_t>{0});
    std::ignore = bare.take_input(pressed(SDLK_Q));
    OA_CHECK(plain.keys.empty());
    std::ignore = bare.take_input(pressed(SDLK_ESCAPE));
    OA_CHECK(plain.keys == std::vector<kit::Key>{kit::Key::escape});
    // Without the player's layout the kit's own keys reach the screen.
    plain.keys.clear();
    std::ignore = bare.take_input(pressed(SDLK_TAB));
    std::ignore = bare.take_input(pressed(SDLK_TAB, SDL_KMOD_LSHIFT));
    std::ignore = bare.take_input(pressed(SDLK_RETURN));
    OA_CHECK(
        (plain.keys == std::vector<kit::Key>{kit::Key::tab, kit::Key::back_tab, kit::Key::enter})
    );
}

/// Each tick forgets the room, then keeps the setup's, the game's and the
/// room's screens in that order; a screen the game registers opens by name.
void check_kept_screens() {
    World world;
    OaLayer layer(whole_game(world), whole_engine(world));
    OaLayer::overlay_tick(nullptr, &layer);
    const std::vector<std::string> kept{
        "forget_room_reads", "keep_setup_screens", "keep_own_screens", "keep_room_screens"
    };
    OA_CHECK(world.calls == kept);

    KitScreenDesc& mine = world.registry.kit_screens[0];
    mine.name = "mine";
    mine.lay_out = [](void*, const kit::Frame&) { return kit::DisplayList{}; };
    world.registry.kit_screen_count = 1;
    OA_CHECK(layer.open_registered_screen("mine"));
    OA_CHECK(!layer.open_registered_screen("yours"));
    GameSurface unregistered = whole_game(world);
    unregistered.screen_registry = nullptr;
    OA_CHECK(!OaLayer(unregistered, whole_engine(world)).open_registered_screen("mine"));
}

/// The preferences keep the Window size; without them nothing is kept.
void check_preferences() {
    World world;
    OaLayer layer(whole_game(world), whole_engine(world));
    layer.set_window_size(window_placement::WindowSize::large);
    OA_CHECK(layer.window_size() == window_placement::WindowSize::large);
    OA_CHECK(world.count("write_preferences") == 1);
    // Auto erases the choice, and writes only when there was one.
    layer.set_window_size(window_placement::WindowSize::automatic);
    OA_CHECK(world.preferences.empty() && world.count("write_preferences") == 2);
    layer.set_window_size(window_placement::WindowSize::automatic);
    OA_CHECK(world.count("write_preferences") == 2);
    world.preferences["open-annihilation.access.always-show-focus"] = "1";
    OA_CHECK(layer.always_show_focus());

    OaLayer bare(small_game(world), EngineServices{});
    bare.set_window_size(window_placement::WindowSize::large);
    OA_CHECK(bare.window_size() == window_placement::WindowSize::automatic);
    OA_CHECK(!bare.always_show_focus());
}

/// A software renderer over a surface of its own, as large as the front end.
struct Screen {
    SDL_Surface* surface{SDL_CreateSurface(640, 480, SDL_PIXELFORMAT_RGBA32)}; ///< the window
    SDL_Renderer* renderer{SDL_CreateSoftwareRenderer(surface)};               ///< what draws it

    Screen() = default;
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    ~Screen() {
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(surface);
    }

    /// Blackens every pixel.
    void clear() const {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
    }

    /// Counts the pixels that are not black.
    ///
    /// @return the count
    [[nodiscard]] int drawn() const {
        SDL_FlushRenderer(renderer);
        int count = 0;
        for (int y = 0; y < surface->h; ++y) {
            const auto* row = static_cast<const uint8_t*>(surface->pixels) + y * surface->pitch;
            for (int x = 0; x < surface->w; ++x)
                if (row[x * 4] != 0 || row[x * 4 + 1] != 0 || row[x * 4 + 2] != 0)
                    ++count;
        }
        return count;
    }
};

/// Returns a picture of one grey.
///
/// @param width its columns
/// @param height its rows
/// @return the picture
artless::Surface grey_picture(uint32_t width, uint32_t height) {
    artless::Surface picture;
    picture.width = width;
    picture.height = height;
    picture.rgb.assign(std::size_t{width} * height * 3, 90);
    return picture;
}

/// Counts the pixels of a picture that differ from another of its size in a
/// part of it.
///
/// @param first a picture
/// @param second the other
/// @param part the part, in pixels
/// @return the count
int differing(const artless::Surface& first, const artless::Surface& second, layout::Rect part) {
    int count = 0;
    for (int32_t y = part.y; y < part.y + part.height; ++y)
        for (int32_t x = part.x; x < part.x + part.width; ++x) {
            const std::size_t at =
                (static_cast<std::size_t>(y) * first.width + static_cast<std::size_t>(x)) * 3;
            if (!std::equal(
                    first.rgb.begin() + static_cast<std::ptrdiff_t>(at),
                    first.rgb.begin() + static_cast<std::ptrdiff_t>(at + 3),
                    second.rgb.begin() + static_cast<std::ptrdiff_t>(at)
                ))
                ++count;
        }
    return count;
}

/// The main menu's OA buttons draw into the game's picture where it leaves
/// room, and nowhere else.
void check_front_button_picture() {
    World world;
    world.place = GamePlace::main_menu;
    OaLayer layer(whole_game(world), whole_engine(world));
    const artless::Surface menu = grey_picture(640, 480);
    const layout::Rect whole{0, 0, 640, 480};
    const layout::Rect library{10, 20, 30, 40};
    const layout::Rect open{50, 20, 30, 40};
    artless::Surface drawn = menu;
    layer.front_buttons().draw(&drawn);
    const int in_library = differing(drawn, menu, library);
    const int in_settings = differing(drawn, menu, open);
    OA_CHECK(in_library > 0 && in_settings > 0);
    OA_CHECK(differing(drawn, menu, whole) == in_library + in_settings);

    // Under the pointer a button looks different, and the others do not.
    OA_CHECK(
        layer.front_buttons().take_input(pointer(ScreenInputKind::pointer_move, 65.0F, 30.0F)) ==
        FrontButtonAnswer::none
    );
    artless::Surface hovered = menu;
    layer.front_buttons().draw(&hovered);
    OA_CHECK(differing(hovered, drawn, open) > 0);
    OA_CHECK(differing(hovered, drawn, whole) == differing(hovered, drawn, open));

    // Until a screen covers the menu.
    Probe probe;
    layer.push(std::make_unique<ProbeScreen>(probe));
    artless::Surface under_screen = menu;
    layer.front_buttons().draw(&under_screen);
    OA_CHECK(differing(under_screen, drawn, whole) == 0);

    // The Library's icon is decoded once and kept.
    const artless::RgbaPicture icon = layer.front_buttons().mods_icon();
    OA_CHECK(artless::picture_drawable(icon));
    OA_CHECK(layer.front_buttons().mods_icon().pixels.data() == icon.pixels.data());

    // Without the engine's count the Library's button wears nothing.
    EngineServices wordless = whole_engine(world);
    wordless.library_mark = nullptr;
    OaLayer plain(whole_game(world), wordless);
    artless::Surface bare = menu;
    plain.front_buttons().draw(&bare);
    OA_CHECK(differing(bare, drawn, library) > 0 && differing(bare, drawn, open) == 0);

    // Off the main menu they do not draw.
    world.place = GamePlace::front_end;
    artless::Surface hidden = menu;
    layer.front_buttons().draw(&hidden);
    OA_CHECK(differing(hidden, menu, whole) == 0);
    layer.front_buttons().draw(nullptr);
}

/// In a window twice the picture's size the Library and Settings buttons
/// leave the picture and draw again in the window's pixels.
void check_front_buttons_scaled() {
    SDL_Window* window = SDL_CreateWindow("front buttons test", 640, 480, SDL_WINDOW_HIDDEN);
    SDL_Renderer* renderer =
        window != nullptr ? SDL_CreateRenderer(window, SDL_SOFTWARE_RENDERER) : nullptr;
    OA_CHECK(renderer != nullptr);
    if (renderer == nullptr) {
        SDL_DestroyWindow(window);
        return;
    }
    const auto drawn_by = [renderer](const FrontButtons& buttons) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        buttons.draw_sharp();
        SDL_Surface* read = SDL_RenderReadPixels(renderer, nullptr);
        OA_CHECK(read != nullptr);
        int count = 0;
        for (int y = 0; read != nullptr && y < read->h; ++y)
            for (int x = 0; x < read->w; ++x) {
                uint8_t red = 0;
                uint8_t green = 0;
                uint8_t blue = 0;
                SDL_ReadSurfacePixel(read, x, y, &red, &green, &blue, nullptr);
                if (red != 0 || green != 0 || blue != 0)
                    ++count;
            }
        SDL_DestroySurface(read);
        return count;
    };
    {
        World world;
        world.place = GamePlace::main_menu;
        world.renderer = renderer;
        world.picture = {320, 240};
        OaLayer layer(whole_game(world), whole_engine(world));
        FrontButtons& buttons = layer.front_buttons();
        OA_CHECK(rect_is(layer.menu_button_windows().library, 20, 40, 60, 80));
        const artless::Surface menu = grey_picture(320, 240);
        artless::Surface picture = menu;
        std::vector<uint8_t> frame;
        // Nothing was drawn yet, so there is nothing to put back.
        OA_CHECK(!buttons.replace_scaled(picture, frame));
        buttons.draw(&picture);
        OA_CHECK(buttons.replace_scaled(picture, frame));
        artless::Surface put_back = picture;
        put_back.rgb = frame;
        // The menu is back under the two.
        OA_CHECK(differing(put_back, menu, {0, 0, 85, 240}) == 0);
        OA_CHECK(differing(put_back, picture, {85, 0, 235, 240}) == 0);
        const int both = drawn_by(buttons);
        OA_CHECK(both > 0);

        // Something drawn over a button in the picture keeps that button
        // there.
        artless::Surface covered = picture;
        covered.rgb[(std::size_t{30} * 320 + 20) * 3] ^= 1U;
        OA_CHECK(buttons.replace_scaled(covered, frame));
        OA_CHECK(drawn_by(buttons) > 0 && drawn_by(buttons) < both);

        // The cursor over one of them is held out of the picture.
        OA_CHECK(!buttons.hold_cursor({200, 200, 10, 10}) && !buttons.cursor_above);
        OA_CHECK(buttons.hold_cursor({35, 55, 10, 10}) && buttons.cursor_above);

        // What the window showed there is copied into a reference, but for
        // what lies over it.
        const artless::Surface shown = grey_picture(640, 480);
        artless::Surface reference = shown;
        std::fill(reference.rgb.begin(), reference.rgb.end(), uint8_t{0});
        const artless::Surface black = reference;
        const layout::Rect whole{0, 0, 640, 480};
        buttons.copy_presented(shown, reference, {20, 40, 60, 10});
        OA_CHECK(differing(reference, black, whole) == 60 * 80 * 2 - 60 * 10);
        OA_CHECK(differing(reference, black, {100, 40, 60, 80}) == 60 * 80);

        // Textures let go are made again with the next frame.
        layer.destroy_textures();
        OA_CHECK(drawn_by(buttons) == 0);
        OA_CHECK(buttons.replace_scaled(picture, frame) && drawn_by(buttons) == both);

        // A button that reaches past the picture is not kept, so neither
        // is replaced.
        world.library_height = 300;
        artless::Surface outside = menu;
        buttons.draw(&outside);
        OA_CHECK(!buttons.replace_scaled(outside, frame) && drawn_by(buttons) == 0);
        world.library_height = 40;

        // A window of the picture's own size shows the picture's buttons.
        world.picture = {640, 480};
        artless::Surface large = grey_picture(640, 480);
        buttons.draw(&large);
        OA_CHECK(!buttons.replace_scaled(large, frame) && drawn_by(buttons) == 0);
        OA_CHECK(!buttons.hold_cursor({35, 55, 10, 10}));
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
}

/// The badges a game lists draw over its picture, each with its dot, and a
/// game that lists none draws none.
void check_presence_badges() {
    const Screen screen;
    OA_CHECK(screen.surface != nullptr && screen.renderer != nullptr);
    if (screen.surface == nullptr || screen.renderer == nullptr)
        return;
    World world;
    world.renderer = screen.renderer;
    const SDL_FRect area{0.0F, 0.0F, 640.0F, 480.0F};
    const auto drawn_by = [&](const GameSurface& game) {
        OaLayer layer(game, whole_engine(world));
        screen.clear();
        layer.present(&area);
        const int count = screen.drawn();
        layer.destroy_textures();
        return count;
    };
    OA_CHECK(drawn_by(whole_game(world)) == 0);
    PresenceBadge badge;
    badge.icon = {100, 100, 16, 16};
    world.badges = {badge};
    const int icon = drawn_by(whole_game(world));
    OA_CHECK(icon > 0 && icon <= 16 * 16);
    // The dot is a square without its four corners.
    world.badges.front().rules_dot = {200, 100, 6, 6};
    OA_CHECK(drawn_by(whole_game(world)) == icon + 6 * 6 - 4);
    GameSurface badgeless = whole_game(world);
    badgeless.presence_badges = nullptr;
    OA_CHECK(drawn_by(badgeless) == 0);
}

/// The badge of a connection and the focus ring draw in the window from what
/// the two records say, and the screens go into the window or the frame.
void check_drawing() {
    const Screen screen;
    OA_CHECK(screen.surface != nullptr && screen.renderer != nullptr);
    if (screen.surface == nullptr || screen.renderer == nullptr)
        return;
    World world;
    world.renderer = screen.renderer;

    // The badge, longer for the longer word the game's match gives it.
    screen.clear();
    OaLayer layer(whole_game(world), whole_engine(world));
    layer.present_mcp_badge();
    const int playing = screen.drawn();
    GameSurface idle = whole_game(world);
    idle.match_running = nullptr;
    screen.clear();
    OaLayer(idle, whole_engine(world)).present_mcp_badge();
    const int waiting = screen.drawn();
    OA_CHECK(waiting > 0 && playing > waiting);
    EngineServices unconnected = whole_engine(world);
    unconnected.connection_badge = nullptr;
    screen.clear();
    OaLayer(whole_game(world), unconnected).present_mcp_badge();
    OA_CHECK(screen.drawn() == 0);

    // The ring round the game's focused control, and gone on another screen.
    AutomationControl control;
    control.name = "SINGLE";
    control.kind = AutomationControlKind::button;
    control.x = 100;
    control.y = 100;
    control.width = 80;
    control.height = 20;
    control.visible = true;
    control.enabled = true;
    control.focused = true;
    world.controls = {control};
    screen.clear();
    layer.note_family_tab();
    layer.present_family_ring();
    OA_CHECK(screen.drawn() > 0);
    screen.clear();
    layer.present_family_ring();
    OA_CHECK(screen.drawn() > 0);
    world.screen = kOtherScreen;
    screen.clear();
    layer.present_family_ring();
    OA_CHECK(screen.drawn() == 0);
    world.screen = kFrontScreen;
    // In a match a page of the panel that turns hides it too; on the front
    // end the panel does not show, and its page is not asked for.
    const auto ring_after_a_turn = [&](GamePlace place) {
        world.place = place;
        world.page = "orders";
        OaLayer ringed(whole_game(world), whole_engine(world));
        ringed.note_family_tab();
        ringed.present_family_ring();
        world.page = "build";
        screen.clear();
        ringed.present_family_ring();
        return screen.drawn() > 0;
    };
    OA_CHECK(ring_after_a_turn(GamePlace::front_end));
    enter_match(world);
    OA_CHECK(!ring_after_a_turn(GamePlace::match));
    world.match_loaded = false;
    world.place = GamePlace::front_end;
    // The main menu's buttons are placed in the window by its renderer.
    const OaLayer::MenuButtonWindows buttons = layer.menu_button_windows();
    OA_CHECK(rect_is(buttons.library, 10, 20, 30, 40) && rect_is(buttons.settings, 50, 20, 30, 40));
    screen.clear();
    GameSurface unlisted = whole_game(world);
    unlisted.automation_controls = nullptr;
    OaLayer ringless(unlisted, whole_engine(world));
    ringless.note_family_tab();
    ringless.present_family_ring();
    OA_CHECK(screen.drawn() == 0);

    // A screen of the layer goes into the window, not into the frame.
    Probe probe;
    layer.push(std::make_unique<ProbeScreen>(probe));
    const SDL_FRect area{0.0F, 0.0F, 640.0F, 480.0F};
    layer.present(&area);
    OA_CHECK(screen.drawn() == 100 * 50);
    oa::ui::frontend_renderer::Surface frame;
    frame.width = 640;
    frame.height = 480;
    frame.rgb.assign(std::size_t{640} * 480 * 3, 0);
    ScreenContext context;
    context.surface = &frame;
    OaLayer::overlay_draw(&context, &layer);
    OA_CHECK(frame.rgb[0] == 0);
    // Without a renderer, and for a picture without the cursor, the frame
    // holds it.
    EngineServices pictured = whole_engine(world);
    pictured.frame_without_cursor = [](void*) { return true; };
    OaLayer taken(whole_game(world), pictured);
    taken.push(std::make_unique<ProbeScreen>(probe));
    OaLayer::overlay_draw(&context, &taken);
    OA_CHECK(frame.rgb[0] == 200);
    std::fill(frame.rgb.begin(), frame.rgb.end(), uint8_t{0});
    EngineServices windowless = whole_engine(world);
    windowless.renderer = nullptr;
    OaLayer framed(whole_game(world), windowless);
    framed.push(std::make_unique<ProbeScreen>(probe));
    OaLayer::overlay_draw(&context, &framed);
    OA_CHECK(frame.rgb[0] == 200);

    // The window is drawn at the engine's gamma, once it is not identity.
    static int corrected = 0;
    static bool whole_pixels = true;
    static std::array<uint8_t, 256> levels{};
    EngineServices bright = whole_engine(world);
    bright.gamma = [](void*) {
        PresentGamma gamma;
        gamma.levels = levels;
        gamma.identity = false;
        return gamma;
    };
    bright.apply_gamma = [](void*, uint8_t*, std::size_t, std::size_t stride) {
        ++corrected;
        whole_pixels = whole_pixels && stride == 4;
    };
    OaLayer bright_layer(whole_game(world), bright);
    bright_layer.push(std::make_unique<ProbeScreen>(probe));
    bright_layer.present(&area);
    OA_CHECK(corrected > 0);
    // What shows already is corrected again only when the gamma changes, on
    // the front end and in a match.
    corrected = 0;
    bright_layer.present(&area);
    OA_CHECK(corrected == 0);
    levels[1] = 9;
    bright_layer.present(&area);
    OA_CHECK(corrected > 0);
    enter_match(world);
    Probe over_match;
    over_match.shown_in_match = true;
    OaLayer bright_match(whole_game(world), bright);
    bright_match.push(std::make_unique<ProbeScreen>(over_match));
    bright_match.present(nullptr);
    corrected = 0;
    bright_match.present(nullptr);
    OA_CHECK(corrected == 0);
    levels[1] = 17;
    bright_match.present(nullptr);
    OA_CHECK(corrected > 0);
    OA_CHECK(whole_pixels);
    bright_match.destroy_textures();
    world.match_loaded = false;
    world.place = GamePlace::front_end;
    // Without a way to correct it the frame is drawn as it is.
    bright.apply_gamma = nullptr;
    OaLayer dull(whole_game(world), bright);
    dull.push(std::make_unique<ProbeScreen>(probe));
    screen.clear();
    dull.present(&area);
    OA_CHECK(screen.drawn() == 100 * 50);
    dull.destroy_textures();

    layer.destroy_textures();
    taken.destroy_textures();
    framed.destroy_textures();
    bright_layer.destroy_textures();
}

/// The OA button's mark has the model built again once each time the game's
/// facts move, not for facts the game has built it from itself, and never
/// for a host without a rebuild.
void check_mark_follows_facts() {
    World world;
    GameSurface game = whole_game(world);
    game.library_facts_generation = [](void* context) {
        return world_of(context).facts_generation;
    };
    LibraryHost host;
    OaLayer layer(game, whole_engine(world));
    host.layer = &layer;
    host.context = &world;
    host.refreshed = false;
    host.rebuild = [](void* context, LibraryHost& built) {
        world_of(context).note("library rebuilt");
        built.refreshed = true;
    };
    const auto rebuilt_after_mark = [&] {
        const auto before = world.count("library rebuilt");
        // Nothing is added, and the corner does not show a 0.
        OA_CHECK(library_mark(&host).corner == kit::OaButtonCorner::none);
        return world.count("library rebuilt") - before;
    };
    OA_CHECK(rebuilt_after_mark() == 1);
    OA_CHECK(rebuilt_after_mark() == 0);
    ++world.facts_generation;
    OA_CHECK(rebuilt_after_mark() == 1);
    OA_CHECK(rebuilt_after_mark() == 0);
    // The game built the model from the new facts before the mark was drawn.
    ++world.facts_generation;
    oa::ui::oa_layer::note_library_facts(host);
    OA_CHECK(rebuilt_after_mark() == 0);
    // Nothing could build it again, so the mark stays the count.
    host.rebuild = nullptr;
    ++world.facts_generation;
    OA_CHECK(rebuilt_after_mark() == 0);
    layer.destroy_textures();
}

/// The shared Library host, on a game that is not the runtime. One base is
/// Total Annihilation and one is another id. A click asks for the Library,
/// and opening it shows that host's mark, count and switch words.
void check_shared_library() {
    struct Hooks {
        Hooks() = default;

        ~Hooks() { oa::ui::game_switch::set_switch_hooks({}); }
    } restore;

    const auto open_one = [](World& world, bool count_added) {
        world.place = GamePlace::main_menu;
        LibraryHost host;
        host.refreshed = true;
        host.context = &world;
        host.update_count = 4;
        if (count_added) {
            oa::ui::library::Installed added;
            added.kind = oa::ui::library::Kind::mod;
            added.key = "added-mod";
            host.model.inputs.installed.push_back(std::move(added));
        }
        GameSurface game = whole_game(world);
        game.library_facts = [](void* context, LibraryFacts& facts) {
            facts.base_game = world_of(context).base_game;
        };
        EngineServices engine = whole_engine(world);
        engine.library_host = &host;
        engine.open_library = open_library;
        engine.library_mark = library_mark;
        engine.library_update_count = library_update_count;

        oa::ui::game_switch::SwitchHooks hooks;
        hooks.request.both_installed = true;
        hooks.request.playing = world.base_game == "ta-3.1c"
                                    ? oa::ui::game_switch::GameShown::totala
                                    : oa::ui::game_switch::GameShown::kingdoms;
        oa::ui::game_switch::set_switch_hooks(hooks);

        OaLayer layer(game, engine);
        FrontButtons& buttons = layer.front_buttons();
        OA_CHECK(
            buttons.take_input(pointer(ScreenInputKind::pointer_down, 25.0F, 30.0F)) ==
            FrontButtonAnswer::taken
        );
        OA_CHECK(
            buttons.take_input(pointer(ScreenInputKind::pointer_up, 25.0F, 30.0F)) ==
            FrontButtonAnswer::open_library
        );
        // The click asks. The service, which is this host, opens the Library.
        open_library(&host, oa::ui::library::Tab::games);
        OA_CHECK(layer.find(library_screen_name) != nullptr);
        const kit::OaButtonMark mark = library_mark(&host);
        OA_CHECK(
            mark.corner == (count_added ? kit::OaButtonCorner::count : kit::OaButtonCorner::none)
        );
        OA_CHECK(mark.dot);
        if (count_added)
            OA_CHECK(mark.count == 1);
        OA_CHECK(library_update_count(&host) == 4);
        // Under the Library the two buttons are not in the picture.
        const artless::Surface menu = grey_picture(640, 480);
        artless::Surface under = menu;
        buttons.draw(&under);
        OA_CHECK(differing(under, menu, {0, 0, 640, 480}) == 0);
        layer.destroy_textures();
    };

    World totala;
    totala.base_game = "ta-3.1c";
    open_one(totala, true);

    World other;
    other.base_game = "tak-30bb";
    open_one(other, false);

    // A game with no row on Games is named there as the one being played, by
    // every open, and the row the shell took for it is not.
    {
        World world;
        world.place = GamePlace::main_menu;
        GameSurface game = whole_game(world);
        game.library_facts = [](void*, LibraryFacts& facts) {
            facts.base_game = "towers";
            facts.unlisted_name = "Two towers";
        };
        LibraryHost host;
        OaLayer layer(game, whole_engine(world));
        host.layer = &layer;
        const auto rows = oa::ui::game_switch::current_games().rows;
        const auto stood = std::ranges::find_if(rows, [](const auto& row) { return row.playing; });
        OA_CHECK(stood != rows.end() && stood->installed);
        open_library(&host, oa::ui::library::Tab::games);
        const auto& shown = host.model.inputs.games;
        OA_CHECK(shown.running.id == "towers" && shown.running.name == "Two towers");
        OA_CHECK(std::ranges::none_of(shown.rows, [](const auto& row) { return row.playing; }));
        // Nothing says that game is installed; the other one still is.
        for (size_t row = 0; stood != rows.end() && row < rows.size(); ++row)
            OA_CHECK(
                shown.rows.at(row).installed == (rows.at(row).installed && !rows.at(row).playing)
            );
        layer.destroy_textures();
    }

    // Over a match's menu a game has Games alone, unless its host opens
    // every tab there; the Library goes with the menu in both.
    const auto open_in_match = [](bool every_tab) {
        World world;
        enter_match(world);
        world.menu_shown = true;
        LibraryHost host;
        host.match_tabs = every_tab;
        EngineServices engine = whole_engine(world);
        engine.library_host = &host;
        OaLayer layer(whole_game(world), engine);
        open_library(&host, oa::ui::library::Tab::languages);
        OA_CHECK((layer.find(library_screen_name) != nullptr) == every_tab);
        open_library(&host, oa::ui::library::Tab::games);
        OA_CHECK(layer.find(library_screen_name) != nullptr);
        OA_CHECK(host.model.inputs.in_match);
        OA_CHECK(host.model.inputs.games.only_section == !every_tab);
        layer.tick();
        OA_CHECK(layer.find(library_screen_name) != nullptr);
        // No game's Settings links to the Library during a match.
        OA_CHECK(!layer.make_settings_dialog(settings::DialogKind::engine).library_link);
        layer.drop_settings_dialog();
        world.menu_shown = false;
        layer.tick();
        OA_CHECK(layer.find(library_screen_name) == nullptr);
        layer.destroy_textures();
    };
    open_in_match(false);
    open_in_match(true);
}

/// Settings and the Library ask the game for one sound a press: at opening,
/// for a section, a tab, a switch and a drop-down, and at every way out. A
/// press that opens another screen has that screen's sound alone. A press on
/// nothing, a key that only moves the focus and Escape in an open list have
/// none.
void check_window_sounds() {
    using Heard = std::vector<std::string>;
    World world;
    world.place = GamePlace::main_menu;
    LibraryHost host;
    host.context = &world;
    host.perform = [](void*, LibraryHost&, const oa::ui::library::ScreenResult* result) {
        if (result == nullptr)
            return LayerAnswer::none;
        return result->action == oa::ui::library::Action::close ? LayerAnswer::close
                                                                : LayerAnswer::redraw;
    };
    EngineServices engine = whole_engine(world);
    engine.library_host = &host;
    engine.open_library = open_library;
    OaLayer layer(whole_game(world), engine);
    host.layer = &layer;
    LayerView view;
    view.frame.area = {0, 0, 640, 480};

    const auto heard = [&] {
        Heard sounds;
        for (const std::string& call : world.calls)
            if (call.starts_with("sound "))
                sounds.push_back(call.substr(6));
        world.calls.clear();
        return sounds;
    };
    const auto click = [&](std::string_view screen, std::string_view name) {
        LayerScreen* shown = layer.find(screen);
        OA_CHECK(shown != nullptr);
        if (shown == nullptr)
            return LayerAnswer::none;
        shown->lay_out(view);
        const kit::DisplayList list = shown->display_list();
        const kit::Control* control = kit::control_of(list, kit::control_named(list, name));
        if (control == nullptr)
            std::fprintf(stderr, "Missing control %s\n", std::string(name).c_str());
        OA_CHECK(control != nullptr);
        if (control == nullptr)
            return LayerAnswer::none;
        // A press reaches the part of its place its clip leaves, such as a
        // row's switch or a card's button.
        kit::Rect reached = control->rect;
        if (const kit::Rect& clip = control->clip; clip.width > 0) {
            const int32_t right = std::min(reached.x + reached.width, clip.x + clip.width);
            const int32_t bottom = std::min(reached.y + reached.height, clip.y + clip.height);
            reached.x = std::max(reached.x, clip.x);
            reached.y = std::max(reached.y, clip.y);
            reached.width = right - reached.x;
            reached.height = bottom - reached.y;
        }
        const kit::Point at{reached.x + reached.width / 2, reached.y + reached.height / 2};
        std::ignore = shown->pointer(ScreenInputKind::pointer_move, 0, at, 0);
        std::ignore = shown->pointer(ScreenInputKind::pointer_down, 1, at, 0);
        return shown->pointer(ScreenInputKind::pointer_up, 1, at, 0);
    };
    const auto key = [&](std::string_view screen, kit::Key pressed) {
        LayerScreen* shown = layer.find(screen);
        OA_CHECK(shown != nullptr);
        return shown != nullptr ? shown->key(pressed, 0) : LayerAnswer::none;
    };
    const auto open_settings = [&] {
        std::ignore = layer.make_settings_dialog(settings::DialogKind::engine);
        layer.push_settings(false);
        OA_CHECK(heard() == Heard{"open"});
    };

    open_settings();
    for (const char* name : {"settings.nav.graphics", "settings.nav.user-interface"}) {
        std::ignore = click("settings", name);
        OA_CHECK(heard() == Heard{"press"});
    }
    std::ignore = click("settings", "settings.hud-scaling");
    OA_CHECK(heard() == Heard{"press"});
    // A drop-down clicks as it opens and as an item is taken, not as Escape
    // closes it.
    std::ignore = click("settings", "settings.nav.accessibility");
    std::ignore = heard();
    std::ignore = click("settings", "settings.colour-vision");
    OA_CHECK(heard() == Heard{"press"});
    std::ignore = key("settings", kit::Key::down);
    OA_CHECK(heard().empty());
    std::ignore = key("settings", kit::Key::enter);
    OA_CHECK(heard() == Heard{"press"});
    std::ignore = click("settings", "settings.colour-vision");
    std::ignore = heard();
    std::ignore = key("settings", kit::Key::escape);
    OA_CHECK(heard().empty());
    // Moving the focus is silent.
    std::ignore = click("settings", "settings.nav.controls");
    std::ignore = heard();
    std::ignore = key("settings", kit::Key::tab);
    std::ignore = key("settings", kit::Key::back_tab);
    OA_CHECK(heard().empty());
    // With the ring on a switch, Space flips it and Left and Right set it: a
    // key that changes nothing is silent, as every step of a slider is.
    const auto focus = [&](const char* section, const char* name) {
        std::ignore = click("settings", section);
        const kit::DisplayList list = layer.find("settings")->display_list();
        settings::Dialog& dialog = *layer.settings_dialog();
        dialog.focused = kit::control_named(list, name);
        dialog.focus_shown = true;
        dialog.pointer_hid_ring = false;
        OA_CHECK(dialog.focused != kit::no_control);
        std::ignore = heard();
    };
    focus("settings.nav.user-interface", "settings.hud-scaling");
    std::ignore = key("settings", kit::Key::space);
    OA_CHECK(heard() == Heard{"press"});
    std::ignore = key("settings", kit::Key::left);
    std::ignore = heard();
    std::ignore = key("settings", kit::Key::right);
    OA_CHECK(heard() == Heard{"press"});
    std::ignore = key("settings", kit::Key::right);
    OA_CHECK(heard().empty());
    focus("settings.nav.graphics", "settings.max-frame-rate");
    std::ignore = key("settings", kit::Key::left);
    std::ignore = key("settings", kit::Key::right);
    OA_CHECK(heard().empty());
    std::ignore = click("settings", "settings.nav.controls");
    std::ignore = heard();
    // Nothing lies in the dialog's corner.
    LayerScreen* shown = layer.find("settings");
    std::ignore = shown->pointer(ScreenInputKind::pointer_down, 1, {1, 1}, 0);
    std::ignore = shown->pointer(ScreenInputKind::pointer_up, 1, {1, 1}, 0);
    OA_CHECK(heard().empty());
    // The button that opens the Library has the Library's sound.
    std::ignore = click("settings", "settings.key-layout.change");
    OA_CHECK(layer.find(library_screen_name) != nullptr);
    OA_CHECK(heard() == Heard{"open"});

    for (const char* name : {"library.tab.languages", "library.tab.mods"}) {
        std::ignore = click(library_screen_name, name);
        OA_CHECK(heard() == Heard{"press"});
    }
    // A gamepad's shoulder button turns the tabs.
    std::ignore =
        layer.find(library_screen_name)->pad_action(oa::ui::pad_controls::Action::focus_next);
    OA_CHECK(heard() == Heard{"press"});
    OA_CHECK(click(library_screen_name, "library.close") == LayerAnswer::close);
    OA_CHECK(heard() == Heard{"cancel"});
    OA_CHECK(click(library_screen_name, "library.close-x") == LayerAnswer::close);
    OA_CHECK(heard() == Heard{"cancel"});
    OA_CHECK(key(library_screen_name, kit::Key::escape) == LayerAnswer::close);
    OA_CHECK(heard() == Heard{"cancel"});
    layer.close_top();

    // Settings' ways out: Cancel, the X, Escape and OK.
    OA_CHECK(click("settings", "settings.cancel") == LayerAnswer::close);
    OA_CHECK(heard() == Heard{"cancel"});
    layer.close_top();
    open_settings();
    OA_CHECK(click("settings", "settings.close-x") == LayerAnswer::close);
    OA_CHECK(heard() == Heard{"cancel"});
    layer.close_top();
    open_settings();
    OA_CHECK(key("settings", kit::Key::escape) == LayerAnswer::close);
    OA_CHECK(heard() == Heard{"cancel"});
    layer.close_top();
    open_settings();
    OA_CHECK(click("settings", "settings.ok") == LayerAnswer::close);
    OA_CHECK(heard() == Heard{"accept"});
    layer.destroy_textures();
}

/// Off the main menu the Library opens, stays and closes as the game's
/// library_allowed_here says, and a game without that member never opens it.
void check_library_allowed_elsewhere() {
    const auto open_from_front = [](bool gives, bool allows) {
        World world;
        world.place = GamePlace::front_end;
        world.library_allowed = allows;
        LibraryHost host;
        GameSurface game = whole_game(world);
        if (gives)
            game.library_allowed_here = [](void* context) {
                return world_of(context).library_allowed;
            };
        OaLayer layer(game, whole_engine(world));
        host.layer = &layer;
        open_library(&host, oa::ui::library::Tab::replays);
        const bool opened = layer.find(library_screen_name) != nullptr;
        if (opened) {
            OA_CHECK(host.model.tab == oa::ui::library::Tab::replays);
            LibraryScreen screen(host);
            OA_CHECK(screen.tick() != LayerAnswer::close);
            LayerView view;
            view.frame.area = {0, 0, 640, 480};
            OA_CHECK(screen.placement(view).shown.width > 0);
            world.library_allowed = false;
            OA_CHECK(screen.tick() == LayerAnswer::close);
            OA_CHECK(screen.placement(view).shown.width == 0);
        }
        layer.destroy_textures();
        return opened;
    };
    OA_CHECK(open_from_front(true, true));
    OA_CHECK(!open_from_front(true, false));
    OA_CHECK(!open_from_front(false, true));
}

} // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        std::fprintf(stderr, "no video: %s\n", SDL_GetError());
    check_empty_records();
    check_front_end();
    check_front_buttons();
    check_front_button_input();
    check_shared_library();
    check_mark_follows_facts();
    check_library_allowed_elsewhere();
    check_window_sounds();
    check_front_button_picture();
    check_front_buttons_scaled();
    check_settings_steps();
    check_game_settings_pages();
    check_settings_locks();
    check_match_settings();
    check_match_button();
    check_overlays();
    check_fonts();
    check_input();
    check_kept_screens();
    check_preferences();
    check_presence_badges();
    check_drawing();
    SDL_Quit();
    return oa::test::check_exit_status();
}
