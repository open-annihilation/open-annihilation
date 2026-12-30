// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle diagnostics, selection outlines and the building preview.
#pragma once

#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/search_records.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_commands.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/netgame/transport/condenser.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::hud {

using ReadoutRect = present::core::PictureRect;

/// The text service held under a panel's display lock.
struct ReadoutText {
    gui::TextHooks& hooks;
    /// A missing handler leaves the sample unmeasured.
    const KingdomsTextHandler* handler{};
};

/// Drawing services for battle diagnostics. A missing service is fatal when used.
struct ReadoutHooks {
    void* context{};
    /// Locks the text manager for the whole panel and returns its current service.
    ReadoutText (*lock)(void*){};
    /// Draws one line at a pixel position with the given colour and text flags.
    void (*text)(void*, int32_t, int32_t, const char*, uint32_t, uint32_t){};
    /// Releases one text manager lock.
    void (*unlock)(void*){};
    /// Draws the edges of the supplied rectangle in the given colour.
    void (*outline)(void*, const ReadoutRect&, uint32_t){};
    /// Fills the supplied rectangle in the given colour.
    void (*fill)(void*, const ReadoutRect&, uint32_t){};
    /// Returns the path budget cost for one of the eight timed search steps.
    int32_t (*step_cost)(void*, int32_t){};
};

/// Draws the waiting seats, search counters and per-step timings under one text lock.
///
/// @param search current match path search
/// @param waiting units requesting a search, by seat
/// @param unit resolved search unit, null when the search has no unit
/// @param definition resolved definition of the live search unit, otherwise unused
/// @param hooks text and step cost services
void ui_hud_format_path_debug(
    const sim::map::PathSearch& search,
    std::span<const int32_t, sim::map::search_seat_count> waiting,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* definition,
    const ReadoutHooks& hooks
);

/// Outlines a white bar and fills its left portion for a positive percentage.
///
/// @param rect bar edges in pixels
/// @param percent percentage to fill, capped at 100
/// @param hooks rectangle drawing services
/// @quirk The width times the percentage wraps in 32 bits before division.
void ui_hud_draw_percent_bar(const ReadoutRect& rect, int32_t percent, const ReadoutHooks& hooks);

/// Samples network traffic and draws the send and receive labels and bars.
///
/// @param[in,out] stats match counters and the last sample in bytes per second
/// @param view_height height of the battle view in pixels
/// @param display time scale of the display clock
/// @param clock current display time source
/// @param hooks text and rectangle drawing services
/// @quirk A half tenth of a kilobyte per second rounds up on both labels.
void ui_hud_format_bandwidth(
    oa::netgame::TrafficStats& stats,
    int32_t view_height,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    const ReadoutHooks& hooks
);

/// Resolves the records the two probes follow. A missing service or record
/// ends the program the first time the probe needs it.
struct ProbeHooks {
    void* context{};
    /// Resolves a unit token, including a carried unit or an order target.
    const KingdomsUnit& (*unit)(void*, oa_ref32){};
    /// Resolves the motion named by the probe unit.
    const sim::movement::Motion& (*motion)(void*, oa_ref32){};
    /// Asks the navigator whether it is steering. Any nonzero word means yes.
    int32_t (*steering)(void*, oa_ref32 navigator){};
    /// Reads the navigator's goal token, zero when absent.
    oa_ref32 (*goal)(void*, oa_ref32 navigator){};
    /// Asks a goal for its three 16.16 coordinates.
    sim::map::CellPoint (*position)(void*, oa_ref32 goal){};
    /// Resolves an order token on either queue.
    const sim::orders::KingdomsOrder& (*order)(void*, oa_ref32){};
    /// Looks up the script kind by its byte and resolves the name it holds.
    const char* (*script_name)(void*, uint8_t kind){};
    /// Resolves a player's resource pool.
    const KingdomsPlayerPool& (*pool)(void*, oa_ref32){};
    /// Resolves the counts and type limits for the owning player index.
    const sim::ai::knowledge::Knowledge& (*knowledge)(void*, uint8_t player){};
    /// Returns the sign-extended live count, or zero for a missing type.
    int32_t (*live_count)(void*, uint8_t player, uint16_t type){};
    sim::map::PlotAtHooks plots{};
    sim::orders::NearbyHooks nearby{};
    sim::orders::SeatPicture* pictures[OA_KINGDOMS_PLAYER_COUNT]{};
};

/// Draws the Unit State Probe, including both order queues for local units.
///
/// @param game match with the inclusive unit bounds and current tick
/// @param[in,out] enabled probe switch, cleared when its unit is lost
/// @param[in,out] slot selected unit slot, cleared with the switch
/// @param[in,out] bottom shared probe bottom in pixels, zero on the first draw
/// @param probe record lookups and movement queries
/// @param draw text and frame services
void ui_hud_format_unit_debug(
    const KingdomsGame& game,
    uint32_t& enabled,
    uint16_t& slot,
    int32_t& bottom,
    const ProbeHooks& probe,
    const ReadoutHooks& draw
);

/// Draws the Unit Builder Probe with local resources and build weights.
///
/// @param game match with the inclusive unit bounds and definition count
/// @param[in,out] enabled probe switch, cleared on a missing unit or build list
/// @param[in,out] slot builder slot, cleared with the switch
/// @param[in,out] bottom shared probe bottom in pixels, zero on the first draw
/// @param probe record lookups and build tables
/// @param draw text and frame services
/// @quirk The builder's seat byte selects weights. Its owner index selects counts.
void ui_hud_format_side_debug(
    const KingdomsGame& game,
    uint32_t& enabled,
    uint16_t& slot,
    int32_t& bottom,
    const ProbeHooks& probe,
    const ReadoutHooks& draw
);

/// Clipping limits and the model kept between placement frames.
struct DragView {
    int32_t max_x{};
    int32_t max_y{};
    present::core::PictureRect playfield{};
    oa_ref32 machine{};
    oa_ref32 ghost_slot{};
    KingdomsUnit ghost{};
};

/// The current battle map and its scaled display flag.
struct DragRadar {
    const Radar& map;
    uint8_t scaled{};
};

/// Drawing and model services. A missing service ends the program when requested.
struct DragHooks {
    void* context{};
    /// Locks the current display and returns its device. Locks can nest.
    oa_ref32 (*acquire)(void*){};
    /// Drops one lock on the current display.
    void (*release)(void*){};
    /// Tests the mouse or ghost centre against the inclusive playfield.
    int32_t (*inside)(void*, const present::core::PictureRect&, int32_t, int32_t){};
    /// Resolves the battle map for each display check and each projected point.
    DragRadar (*radar)(void*){};
    /// Projects a 16.16 point through the supplied radar into pixel coordinates.
    void (*project)(void*, const Radar&, const sim::map::CellPoint&, int32_t&, int32_t&){};
    /// Selects the device's texture stage and picture.
    void (*texture)(void*, oa_ref32, uint32_t, oa_ref32){};
    /// Draws the vertex pairs on the device with the given primitive kind.
    void (*lines)(void*, oa_ref32, uint32_t, std::span<const present::core::HandlerVertex>){};
    /// Resolves one definition in the current match.
    KingdomsUnitDef& (*definition)(void*, oa_ref32){};
    /// Drops temporary definition data before loading a new model.
    void (*clear)(void*){};
    /// Makes the definition's object name writable and returns the resulting text.
    const char* (*object_name)(void*, KingdomsUnitDef&){};
    /// Loads the named model and returns its reference.
    oa_ref32 (*load)(void*, const char*){};
    /// Ensures that the definition has a model and returns its reference.
    oa_ref32 (*model)(void*, KingdomsUnitDef&){};
    /// Returns the model's greatest vertical extent.
    int32_t (*height)(void*, oa_ref32){};
    /// Creates a model instance from the model and the start of the side's palettes.
    oa_ref32 (*make)(void*, oa_ref32, oa_ref32){};
    /// Resolves a cached model instance.
    KingdomsModelObject& (*machine)(void*, oa_ref32){};
    /// Selects a drawing state on the device.
    void (*state)(void*, oa_ref32, uint32_t){};
    /// Draws the preview unit with its instance.
    void (*draw_model)(void*, KingdomsUnit&){};
    /// Looks up a picture by index in the animation.
    oa_ref32 (*frame)(void*, oa_ref32, int32_t){};
    /// Draws a picture at a pixel position with the given options.
    void (*picture)(void*, oa_ref32, int32_t, int32_t, uint8_t, int32_t, uint32_t){};
    /// Optional. Hands over the 16.16 map place of the next picture, for a view from
    /// another side.
    void (*place)(void*, const sim::map::CellPoint& point){};
    /// Optional. Finds the pixel the drawn view shows a 16.16 map point at, for a
    /// view turned to another side; false off the battlefield. Null: the view is
    /// from above.
    bool (*screen)(void*, const sim::map::CellPoint& point, present::core::PicturePoint& at){};
};

/// Draws the clipped selection band or a model at the pending build site.
///
/// @param game current command, drag endpoints and camera origin
/// @param[in,out] view display limits, placement model and cached instance
/// @param commands local selection and command state for the inner band colour
/// @param display current display time scale for drag recognition
/// @param clock clock sampled when the drag button is held
/// @param hooks display and model services
void ui_hud_draw_selected_model(
    const KingdomsGame& game,
    DragView& view,
    const sim::orders::OrderCommandWorld& commands,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    const DragHooks& hooks
);

} // namespace oa::kingdoms::ui::hud
