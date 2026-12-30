// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One run of the fixture: its window, the player's input, the match's
// camera, the OA layer over it, and each frame from the plan to the window.
#pragma once

#include "planner.hpp"
#include "replay.hpp"

#include "device_events.hpp"
#include "input_steps.hpp"

#include "oa/app/battle_card.hpp"
#include "oa/app/shell/battle_camera.hpp"
#include "oa/app/shell/battle_renderer.hpp"
#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_hooks.hpp"
#include "oa/app/shell/game_starts.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/app/shell/settings_services.hpp"
#include "oa/app/shell/window_services.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace oa::fixture_game {

/// The size of every frame the fixture draws, front end and match alike: room
/// for the layer's dialogs at twice their size.
inline constexpr int32_t frame_width = 1280;
inline constexpr int32_t frame_height = 960;

/// One run, from the window's opening to its close.
class Session {
  public:

    /// Remembers the start; nothing is opened yet.
    ///
    /// @param facts the start's facts, which outlive the session
    /// @param services what the engine does for it, which outlive the session
    Session(const oa::app::GameStartFacts& facts, const oa::ui::game_switch::GameServices& services)
        : facts_(facts), game_services_(services) {}

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    ~Session() = default;

    /// @return the hooks the shell drives this run by
    [[nodiscard]] oa::app::GameHooks hooks();

    /// @return why the run stopped early; empty when it did not
    [[nodiscard]] const std::string& problem() const noexcept { return problem_; }

  private:

    // The hooks.

    /// Reads the settings and the input file, makes the art, and opens the window.
    ///
    /// @return false when the input file cannot be read; problem() says why
    bool create();

    /// Gives the frame its scripted events, and takes every event that waits.
    ///
    /// @return false once the window closes or the last frame is drawn
    bool receive_input();

    /// Moves the layer and the match's view on by a frame.
    ///
    /// @return true
    bool step();

    /// Draws the front end or the match, the layer and the cursor, and shows it.
    void produce_frame();

    /// Gives back the window, its renderer and what was drawn with it.
    void shutdown();

    // The records the shared code is given.

    /// @return what the camera asks this game
    [[nodiscard]] oa::app::CameraAdapter camera_adapter();

    /// @return what the layer asks this game
    [[nodiscard]] oa::app::GameSurface surface();

    /// @return what the layer asks the engine, as the shared code fills it
    [[nodiscard]] oa::app::EngineServices engine();

    /// @return where the settings' servers find this run's settings
    [[nodiscard]] oa::app::SettingsHost settings_host();

    /// @param context the session
    /// @return its settings' servers
    static oa::app::SettingsServices& services_of(void* context);

    /// @param context the session
    /// @return how its window stands now, for the layer over it
    static oa::app::LayerWindow window_of(void* context);

    /// Fills the Library with this game and the player's installed packages.
    void fill_library();

    /// Opens the shared window at the frame's size.
    void open_window();

    /// Offers an event to the layer, then to what lies under it.
    ///
    /// @param event the event as SDL gave it
    /// @param input the same event, its point placed in the frame
    void take_event(SDL_Event& event, const oa::app::InputEvent& input);

    /// Takes an event of the front end: the layer's buttons, then the door.
    ///
    /// @param input the event
    void take_front_end(const oa::app::ScreenInput& input);

    /// Takes an event of the match: its menu's key, then the camera's.
    ///
    /// @param input the event as the layer takes it
    /// @param event the event as the camera takes it
    /// @param moved_by the pixels the pointer moved, across and down
    void take_match(
        const oa::app::ScreenInput& input,
        const oa::app::InputEvent& event,
        const std::array<float, 2>& moved_by
    );

    /// Leaves the front end for a match, seen from above.
    void start_match();

    /// Hands the camera the settings and whether the view can turn.
    void tell_camera();

    /// Draws the front end's picture.
    void draw_front_end();

    /// Draws the match: the panel, the battlefield, the radar and the menu.
    void draw_match();

    /// Plans the battlefield's frame and draws it, turned or from above.
    ///
    /// @param target the battlefield's part of the frame
    void draw_battle(Picture target);

    /// Draws the planned frame from above on the graphics card.
    ///
    /// @param target the battlefield's part of the frame
    /// @return false when it could not be drawn
    [[nodiscard]] bool draw_on_card(Picture target);

    /// Draws the planned frame through the shared turned view.
    ///
    /// @param target the battlefield's part of the frame
    /// @return false when it could not be drawn
    [[nodiscard]] bool draw_turned(Picture target);

    /// Draws the map's picture on the radar, and a mark for each tower.
    void draw_radar();

    /// Lays what the layer draws in the frame over it: its buttons and the
    /// backdrop on the front end, and all of it in a match, whose layout is
    /// the frame's and not the window's.
    void draw_layer();

    /// Draws the cursor at the pointer, over everything in the window.
    void draw_cursor();

    /// Shows the frame in the window with the front end's screens and the
    /// cursor over it, and writes the last one's snapshot.
    void present();

    /// Drops everything made with the renderer, before it goes.
    void drop_drawings() noexcept;

    /// Writes what the last frame showed on standard output.
    void report() const;

    /// Finds a part of the frame.
    ///
    /// @param area its place
    /// @return the pixels there
    [[nodiscard]] Picture part(const oa::ui::kit::Rect& area);

    /// Fills a part of the frame with one colour.
    ///
    /// @param area its place
    /// @param ink the colour
    void fill(const oa::ui::kit::Rect& area, Ink ink);

    /// @return the battlefield's place in the frame
    [[nodiscard]] oa::ui::kit::Rect battlefield() const;

    const oa::app::GameStartFacts& facts_;
    const oa::ui::game_switch::GameServices& game_services_;
    std::string problem_{};
    oa::platform::preferences::Values preferences_{};
    oa::ui::engine_settings::EngineSettings settings_{};
    /// The renderer the start chose, until Settings chooses another.
    oa::ui::engine_settings::Renderer renderer_{};

    std::unique_ptr<Assets> assets_{};
    std::unique_ptr<Profile> profile_{};
    oa::present::scene::Frame plan_{};

    oa::app::RendererHost host_{};
    oa::app::GameWindow window_{};
    oa::app::TiledTexture texture_{};
    oa::app::TiledTexture cursor_{};
    oa::app::BattleCard card_{};
    bool card_refused_{}; ///< the card could not draw the battle, so the rasteriser does
    bool video_{};        ///< SDL's video was started here

    std::unique_ptr<oa::app::SettingsServices> services_{};
    oa::ui::oa_layer::LibraryHost library_{};
    std::unique_ptr<oa::ui::oa_layer::OaLayer> layer_{};
    std::unique_ptr<oa::app::BattleCamera> camera_{};

    oa::app::automation::InputSteps steps_{};
    std::size_t next_step_{};
    oa::app::automation::ScriptedDevices devices_{};

    bool match_{};        ///< a match is loaded; false on the front end
    bool menu_{};         ///< the in-match menu shows, and the match is paused
    float pointer_x_{};   ///< the pointer's frame column
    float pointer_y_{};   ///< the pointer's frame row
    uint8_t modifiers_{}; ///< the physical modifiers the last key event carried
    std::size_t frame_{}; ///< the frame being made, from 1
    uint64_t clock_ns_{}; ///< the run's own time: a sixtieth of a second a frame
    oa::ui::display_layout::MatchLayout layout_{};
    std::vector<uint32_t> pixels_{};
    oa::present::drawing::RadarFit radar_{}; ///< where the map lay on the radar last
    /// What the last battle frame's turned picture was drawn from; none for a
    /// frame fixture_replay_frame drew.
    std::optional<oa::app::LiveCounts> live_{};
    /// What the card drew of the last battle frame; none for another's.
    std::optional<oa::app::CardCounts> drawn_{};
};

} // namespace oa::fixture_game
