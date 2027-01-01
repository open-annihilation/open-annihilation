// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle view, health bars and selection rings.
#pragma once

#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/visibility/markers.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/hud/footprints.hpp"
#include "oa/kingdoms/ui/hud/messages.hpp"
#include "oa/kingdoms/ui/text/startup.hpp"

#include <optional>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {

struct BattleFrameDisplay;

/// Services for a battle frame. Each missing operation ends play when reached.
struct BattleFrameHooks {
    void* context{};
    /// Gets the shared drawing lock. Null is fatal.
    oa_ref32 (*holder)(void*){};
    /// Locks the holder and returns its device. Null is fatal.
    oa_ref32 (*acquire)(void*, oa_ref32 holder){};
    /// Releases one acquisition on the holder. Null is fatal.
    void (*release)(void*, oa_ref32 holder){};
    /// Sets the device's clipping rectangle in pixels. Null is fatal.
    void (*clip)(void*, oa_ref32 device, const sim::orders::CommandRect&){};
    /// Restores the device's full surface. Null is fatal.
    void (*reset)(void*, oa_ref32 device){};
    /// Selects the device's drawing state. Null is fatal.
    void (*state)(void*, oa_ref32 device, int32_t state){};
    /// Selects the device pass. Null is fatal.
    void (*pass)(void*, oa_ref32 device, int32_t pass){};
    /// Binds a texture on the device stage. Null is fatal.
    void (*bind)(void*, oa_ref32 device, int32_t stage, oa_ref32 texture){};
    /// Submits four corners in perimeter order. The unit anchors a plate on a camera turn.
    /// A desktop panel has no unit. A null drawing function is fatal.
    void (*quad)(
        void*,
        oa_ref32 device,
        oa_ref32 texture,
        std::span<const sim::map::TerrainVertex, 4>,
        const KingdomsUnit* unit
    ){};
    /// Submits the device's line vertices in pairs. Null is fatal.
    void (*lines)(
        void*, oa_ref32 device, int32_t primitive, std::span<const sim::map::TerrainVertex>
    ){};
    /// Optional. Hands over the 16.16 map places of the next lines' vertices, for a
    /// view from another side.
    void (*places)(void*, std::span<const sim::map::CellPoint> points){};
    /// Optional. Finds the pixel the drawn view shows a 16.16 map point at, for a
    /// view turned to another side; false off the battlefield. Null: the view is
    /// from above.
    bool (*screen)(void*, const sim::map::CellPoint& point, present::core::PicturePoint& at){};
    /// Optional. Returns the count to print over a unit that is to destroy itself; 0
    /// prints none. Null prints none, as the original game does.
    int32_t (*countdown)(void*, const KingdomsUnit& unit){};
    /// Optional. Returns the line to print over a unit's health bar while the bars show;
    /// an empty one prints nothing. Null prints none, as the original game does.
    std::string (*counters)(void*, const KingdomsUnit& unit){};
    /// Optional. Draws what the player adds over the units and the order marks. Null adds
    /// nothing, as the original game does.
    void (*over_orders)(void*){};
    /// Resolves a writable definition including its model cache. Null is fatal.
    KingdomsUnitDef& (*definition)(void*, oa_ref32){};
    /// Opens the model cache. Null is fatal.
    void (*open_models)(void*){};
    /// Resolves the definition's private object name, detaching shared text. Null is fatal.
    const char* (*object_name)(void*, KingdomsUnitDef&){};
    /// Loads the named model and returns its handle. Null is fatal.
    oa_ref32 (*load_model)(void*, std::string_view){};
    /// Returns the greatest piece height in model units. Null is fatal.
    int32_t (*extent)(void*, oa_ref32 model){};
    /// Writes lower and upper model bounds for the given root. Null is fatal.
    void (*bounds)(
        void*,
        oa_ref32 model,
        sim::core::battle::AxisVector& low,
        sim::core::battle::AxisVector& high,
        int32_t root
    ){};
    /// Resolves the unit's live model and emitters. Null is fatal.
    const KingdomsModelObject& (*model_object)(void*, oa_ref32){};
    /// Draws a node on its own object. Null is fatal.
    void (*node)(void*, oa_ref32){};
    /// Tests the two footprint corners for the viewer. Nonzero means visible. Null is fatal.
    int32_t (*visible)(
        void*,
        const KingdomsPlayer&,
        int16_t x,
        int16_t z,
        int16_t width,
        int16_t depth,
        int16_t height
    ){};
    /// Draws a plot's feature at the given cell. Null is fatal.
    void (*feature)(void*, sim::map::MapPlot&, int32_t x, int32_t z){};
    /// Draws the unit and its attached models. Null is fatal.
    void (*model)(void*, KingdomsUnit&){};
    /// Poses units that are about to be drawn, just before the first of them
    /// is. Each is posed as drawing it would pose it, so drawing them finds
    /// nothing left to pose. A unit may be listed twice. Null leaves the work
    /// to the drawing.
    void (*pose)(void*, std::span<const KingdomsUnit* const> units){};
    /// Draws visible effects. Null is fatal.
    void (*effects)(void*){};
    /// Returns the current key state, nonzero for down. Null is fatal.
    int32_t (*key)(void*, int32_t code){};
    /// Draws the input object's marker. Null is fatal.
    void (*input)(void*, oa_ref32){};
    /// Resolves a player by seat reference. Null is fatal.
    const KingdomsPlayer& (*player)(void*, oa_ref32){};
    /// Resolves the owning player's formation table. Null is fatal.
    const sim::ai::squads::SquadTable& (*squads)(void*, const KingdomsPlayer&){};
    /// Gets the shared text lock. Null is fatal.
    oa_ref32 (*text_lock)(void*){};
    /// Locks the text service and returns the current interface. Null is fatal.
    const KingdomsUi& (*enter)(void*, oa_ref32 lock){};
    /// Releases the text service. Null is fatal.
    void (*leave)(void*, oa_ref32 lock){};
    /// Returns the localized label, falling back to the key. Null is fatal.
    const char* (*label)(void*, const char*){};
    /// Finds a named panel of the requested class, or null if absent. Null hook is fatal.
    const KingdomsWindow* (*panel)(void*, const char* name, const char* type){};
    /// Draws the selected unit's movement, accepting no selection. Null is fatal.
    void (*motion)(void*, KingdomsUnit*){};
    /// Resolves the current shroud picture when sight is shown. Null is fatal.
    sim::visibility::ShroudPicture& (*shroud_picture)(void*){};
    /// Gets the shared cursor object, creating it on demand. Null is fatal.
    const sim::orders::CursorObject& (*cursor)(void*){};
    /// Draws the radar frame on the cursor object. Null is fatal.
    void (*frame)(void*, const sim::orders::CursorObject&){};
    /// Draws the drag rectangle or build preview. Null is fatal.
    void (*ghost)(void*){};
    /// Draws the unit statistics. Null is fatal.
    void (*stats)(void*){};
    /// Draws the builder probe. Null is fatal.
    void (*builder)(void*){};
    /// Draws traffic rates. Null is fatal.
    void (*traffic)(void*){};
    /// Resolves a weapon definition. Null is fatal.
    const KingdomsWeapon& (*weapon)(void*, oa_ref32){};
    /// Returns the weapon's mana cost divided by the unit's strength. Null is fatal.
    double (*mana_per_shot)(void*, const KingdomsWeapon&, const KingdomsUnit&){};
    /// Draws the path search readout. Null is fatal.
    void (*path)(void*){};
    /// Optional. The world is already on the frame. A battle that enlarges its
    /// panels draws the panels that follow into the window they were laid out
    /// for. Null leaves the frame as it is.
    void (*prepare_hud)(void*, BattleFrameDisplay&){};
    /// Optional. Those panels are drawn. Null leaves the frame as it is.
    void (*finish_hud)(void*, BattleFrameDisplay&){};
};

/// Scratch storage for the visible rows. The map supplies one head and count per row
/// and a rectangular array of unit references, columns times rows.
struct BattleRows {
    int32_t columns{};
    int32_t rows{};
    oa_ref32 base{};
    std::span<oa_ref32> units{};
    std::span<oa_ref32> heads{};
    std::span<uint16_t> counts{};
};

/// Display options, artwork and debug switches supplied by the match owner.
struct BattleFrameDisplay {
    int32_t width{};
    int32_t height{};
    bool hide_sight{};
    bool cheats{};
    bool debug{};
    bool motion{};
    bool details{};
    bool time{};
    int32_t message_limit{};
    bool show_all_messages{};
    /// Where ui.chat-layout draws the messages; off where Kingdoms does.
    oa::data::mod_profile::UiChatLayout chat_layout{};
    bool bars{};
    /// The player's show-blood option.
    bool blood{};
    /// Whether the ground spots left by blood are drawn at all.
    bool blood_spots{};
    /// The emitter holding the ground spots, or zero when there is none.
    oa_ref32 spots_node{};
    /// The emitter holding the smoke no unit owns, drawn last, or zero when there is none.
    oa_ref32 overlay{};
    uint32_t stats{};
    uint32_t builder{};
    uint32_t traffic{};
    uint32_t hide_ring{};
    /// The battlefield alone, as photo mode shows it: no order marks, no build
    /// preview, no radar frame, no messages and no panels.
    bool bare{};
    float bar_scale{};
    oa_ref32 bar_texture{};
    oa_ref32 filler_texture{};
    bool automatic{};
    int32_t speed{};
    int32_t margin{};
    uint16_t rate{};
};

/// Sight storage for the periodic seat and the drawing services sharing it.
/// The owner supplies one word per sight cell and the seat's pitched byte grid.
struct BattleVisibility {
    const KingdomsMatchSettings* settings{};
    std::span<const uint16_t> words{};
    std::span<const uint8_t> bytes{};
    sim::visibility::EffectOwner* effects{};
    sim::visibility::EffectHooks effect_hooks{};
    sim::visibility::ShroudFrame frame{};
    sim::visibility::ShroudDevice device{};
    sim::map::MinimapDevice minimap{};
};

/// Resolved match storage and services for one battle display.
struct BattleView {
    KingdomsGame& game;
    BattleFrameDisplay display{};
    BattleFrameHooks hooks{};
    BattleRows rows{};
    std::span<const uint16_t> hot_ids{};
    std::span<sim::map::MapPlot> plots{};
    std::span<const KingdomsFeature> features{};
    uint16_t first_slot{};
    uint16_t last_slot{};
    sim::orders::IssueTables tables{};
    sim::orders::IssueOrderHooks orders{};
    sim::combat::ShotEnv shots{};
    sim::combat::FlightHooks flight{};
    sim::core::phases::PhaseClockHooks phases{};
    text::startup::StartupHooks text{};
    std::span<const sim::map::TerrainTexel> texels{};
    std::span<const sim::map::TerrainTile> tiles{};
    std::span<const float> wave_a{};
    std::span<const float> wave_b{};
    sim::map::WaveSettings waves{};
    int32_t terrain_x{};
    int32_t terrain_y{};
    sim::map::TerrainDrawHooks terrain{};
    CellDisplay cells{game};
    CellOverlay overlay{};
    BattleVisibility sight{};
    const KingdomsTextHandler* text_handler{}; ///< null leaves text extents unchanged
    gui::TextHooks text_hooks{};
    MessageDrawHooks messages{};
    /// Rows above the classic window still drawn when the camera is turned.
    /// Zero keeps a unit whose base is above the window out of the picture.
    int32_t turned_rows{};
    /// The map pixels a turned view shows, whose features are drawn too; both
    /// far edges inclusive. None: those about the classic window.
    std::optional<present::core::PictureRect> feature_reach{};
};

/// Visits the listed live units whose models the next picture of the battle draws.
/// @param game camera, listed count and number of drawn rows
/// @param units match units by slot
/// @param hot_ids listed slots, zero for none
/// @param context passed to `visit`
/// @param visit called once for each unit, in list order
void visit_drawn_units(
    const KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    std::span<const uint16_t> hot_ids,
    void* context,
    void (*visit)(void* context, const KingdomsUnit& unit)
);

/// Draws a health bar centred at the given screen position.
/// @param view display artwork and drawing services
/// @param unit unit whose health selects the texture row
/// @param x horizontal centre in pixels
/// @param y baseline in pixels
/// @quirk Both drawing states are set even when the unit has no health left.
void ui_hud_draw_selection_plate(
    const BattleView& view, const KingdomsUnit& unit, int32_t x, int32_t y
);

/// Draws two counter-rotating sets of dashes around a selected unit.
/// @param view camera, animation clock and model cache
/// @param unit unit whose pose and health set the ring's shape and colour
/// @quirk The second set sits one pixel to the right.
void ui_hud_pose_unit_model(const BattleView& view, const KingdomsUnit& unit);

/// Draws visible features, interleaving units and effects in depth order.
/// @param[in,out] view match, row storage, plots and drawing services
/// @param draw nonzero to include units and their overlays
/// @quirk The row lists are rebuilt even when units are hidden.
void ui_hud_refresh_selection(BattleView& view, int32_t draw);

/// Moves the detail limit one step toward the picture rate, once a picture.
/// @param[in,out] display the limit, the rate and the margin it may stay behind
/// @quirk Without automatic detail the limit is 30.
void ui_hud_follow_rate(BattleFrameDisplay& display);

/// Draws the battle frame, diagnostics, clock and panel fills.
/// @param[in,out] view match and display state, including the automatic speed setting
/// @param draw nonzero to show units, previews and messages
/// @quirk The cursor mode determines which side of the radar frame receives the preview.
void ui_hud_refresh_ingame_desktop(BattleView& view, int32_t draw);

} // namespace oa::kingdoms::ui::hud
