// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Projection, picking and tiled pictures.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/sim/core/battle.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/present/drawing/poster.hpp"
#include "oa/present/drawing/poster_tiles.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <filesystem>
#include <fstream>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::view {

/// Projects a model or sprite origin onto the playfield.
/// @param game camera origin in pixels
/// @param point world position in fixed point
/// @return screen position before clipping
[[nodiscard]] core::PicturePoint
project_world_point(const KingdomsGame& game, sim::map::CellPoint point) noexcept;

/// Lists visible unit slots in pool order for picking and drawing.
///
/// @param[in,out] game match with inclusive unit links, viewer and output count
/// @param settings selects the sight map
/// @param clip playfield in screen pixels, including both edges
/// @param units complete pool starting at unit_array_begin
/// @param definitions active unit types including slot zero
/// @param plots current terrain heights
/// @param sight word grid and per-seat coverage
/// @param[out] ids hot slots reserved by the match for all occupied seats
void render_list_playfield_units(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    Rect32 clip,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    std::span<const sim::map::MapPlot> plots,
    const sim::visibility::SightBuffers& sight,
    std::span<uint16_t> ids
);

#pragma pack(push, 1)

/// Common prefix of wake, spray and splash points.
struct ParticlePoint {
    core::PicturePoint screen{};
    uint8_t before_position[8]{};
    sim::map::CellPoint position{};
};

OA_ASSERT_SIZE(ParticlePoint, 28);
OA_ASSERT_OFFSET(ParticlePoint, screen, 0);
OA_ASSERT_OFFSET(ParticlePoint, before_position, 8);
OA_ASSERT_OFFSET(ParticlePoint, position, 16);

/// A flame anchored in the world.
struct WorldSprite {
    sim::map::CellPoint position{};
    KingdomsFeatureCursor cursor{};
};

OA_ASSERT_SIZE(WorldSprite, 24);
OA_ASSERT_OFFSET(WorldSprite, position, 0);
OA_ASSERT_OFFSET(WorldSprite, cursor, 12);

/// A hail sprite with its own animation.
struct KeyedSprite {
    sim::map::CellPoint position{};
    uint8_t before_cursor[12]{};
    KingdomsFeatureCursor cursor{};
};

OA_ASSERT_SIZE(KeyedSprite, 36);
OA_ASSERT_OFFSET(KeyedSprite, position, 0);
OA_ASSERT_OFFSET(KeyedSprite, before_cursor, 12);
OA_ASSERT_OFFSET(KeyedSprite, cursor, 24);

/// A circle animation whose frame depends on the time left.
struct TimedSprite {
    sim::map::CellPoint position{};
    uint8_t before_sequence[12]{};
    oa_ref32 sequence{};
    int32_t remaining{};
    int32_t total{};
};

OA_ASSERT_SIZE(TimedSprite, 36);
OA_ASSERT_OFFSET(TimedSprite, position, 0);
OA_ASSERT_OFFSET(TimedSprite, before_sequence, 12);
OA_ASSERT_OFFSET(TimedSprite, sequence, 24);
OA_ASSERT_OFFSET(TimedSprite, remaining, 28);
OA_ASSERT_OFFSET(TimedSprite, total, 32);

/// A ground effect scheduled for a particular tick.
struct DueSprite {
    uint8_t before_position[4]{};
    sim::map::CellPoint position{};
    uint8_t before_cursor[44]{};
    KingdomsFeatureCursor cursor{};
    uint8_t before_tick[24]{};
    uint32_t tick{};
};

OA_ASSERT_SIZE(DueSprite, 100);
OA_ASSERT_OFFSET(DueSprite, before_position, 0);
OA_ASSERT_OFFSET(DueSprite, position, 4);
OA_ASSERT_OFFSET(DueSprite, before_cursor, 16);
OA_ASSERT_OFFSET(DueSprite, cursor, 60);
OA_ASSERT_OFFSET(DueSprite, before_tick, 72);
OA_ASSERT_OFFSET(DueSprite, tick, 96);

#pragma pack(pop)

/// Frame access and drawing. An unbound operation ends the program when used.
struct SpriteHooks {
    void* context{};
    /// Resolves a nonzero sequence slot to the complete parsed sequence.
    const formats::gaf::Sequence& (*sequence)(void*, oa_ref32){};
    /// Draws the selected frame at x and y, with the blend byte, tint mode and alpha.
    void (*draw)(void*, const formats::gaf::Frame*, int32_t, int32_t, uint8_t, int32_t, uint32_t){};
    /// Optional world submission with elevation. Without it, draw at the projected hotspot.
    void (*standing)(void*, const formats::gaf::Frame*, int32_t, int32_t, int32_t){};
    /// Optional half-blended particle at its projected hotspot and original elevation.
    void (*blended)(void*, const formats::gaf::Frame*, int32_t, int32_t, int32_t){};
    /// Optional. Hands over the 16.16 map place of the frame the next `draw` draws,
    /// for a view from another side.
    void (*place)(void*, const sim::map::CellPoint& point){};
};

/// Returns the map point that shows at a pixel of the view from above.
/// @param screen pixel, counted from `origin_x` and `origin_z`
/// @param height the point's height in 16.16 units
/// @param origin_x map pixel at the pixels' first column
/// @param origin_z map pixel at their first row
/// @return the point, which project_world_point places at `screen`
[[nodiscard]] sim::map::CellPoint unproject_point(
    core::PicturePoint screen, int32_t height, int32_t origin_x, int32_t origin_z
) noexcept;

/// Draws the current frame of a world sprite that has passed the camera and sight tests.
/// @param game camera origin
/// @param sprite world position and cursor
/// @param hooks frame source and drawing operations
void draw_visible_sprite(
    const KingdomsGame& game, const WorldSprite& sprite, const SpriteHooks& hooks
);

/// Projects a wake point and tests both inclusive screen edges.
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param[in,out] point world position and screen coordinates, written even on a miss
/// @return true when the projected point is inside the playfield
[[nodiscard]] bool
render_point_batch_visible(const KingdomsGame& game, Rect32 clip, ParticlePoint& point) noexcept;

/// Projects a spray point and tests both inclusive screen edges.
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param[in,out] point world position and screen coordinates, written even on a miss
/// @return true when the projected point is inside the playfield
[[nodiscard]] bool
render_spray_point_visible(const KingdomsGame& game, Rect32 clip, ParticlePoint& point) noexcept;

/// Projects a splash point and tests both inclusive screen edges.
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param[in,out] point world position and screen coordinates, written even on a miss
/// @return true when the projected point is inside the playfield
[[nodiscard]] bool
render_particle_point_visible(const KingdomsGame& game, Rect32 clip, ParticlePoint& point) noexcept;

/// Draws a world sprite if its center is inside the playfield.
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param sprite world position and animation state
/// @param hooks sequence lookup and frame drawing
void render_blit_world_sprite(
    const KingdomsGame& game, Rect32 clip, const WorldSprite& sprite, const SpriteHooks& hooks
);

/// Draws a keyed sprite if its center is inside the playfield.
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param sprite world position and animation state
/// @param hooks sequence lookup and frame drawing
void render_blit_keyed_sprite(
    const KingdomsGame& game, Rect32 clip, const KeyedSprite& sprite, const SpriteHooks& hooks
);

/// Draws a timed sprite if its center is inside the playfield.
/// @param game camera origin in pixels
/// @param clip inclusive playfield rectangle
/// @param sprite world position and animation state
/// @param hooks sequence lookup and frame drawing
void render_blit_timed_sprite(
    const KingdomsGame& game, Rect32 clip, const TimedSprite& sprite, const SpriteHooks& hooks
);

/// Samples the ground and draws the effect once its first tick arrives.
/// @param game match tick, terrain dimensions and camera origin
/// @param clip inclusive playfield rectangle
/// @param plots row-major terrain cells
/// @param[in,out] sprite effect whose height is refreshed even off screen
/// @param hooks sequence lookup and frame drawing
void render_draw_due_sprite(
    const KingdomsGame& game,
    Rect32 clip,
    std::span<const sim::map::MapPlot> plots,
    DueSprite& sprite,
    const SpriteHooks& hooks
);

/// Model operations. Every missing operation ends the program when called.
struct ModelHooks {
    void* context{};
    /// Resolves the unit's definition slot, including its owned object name.
    data::defs_units::LoadedUnit& (*definition)(void*, oa_ref32){};
    /// Clears the previous model search and selects the unit definitions.
    void (*prepare)(void*){};
    /// Loads the named model and returns its complete slot.
    oa_ref32 (*load)(void*, const char*){};
    /// Returns the greatest vertical extent of the cached model in 16.16 units.
    int32_t (*extent)(void*, oa_ref32){};
    /// Writes minimum and maximum model coordinates. Zero excludes children.
    void (*bounds)(
        void*, oa_ref32, sim::core::battle::AxisVector&, sim::core::battle::AxisVector&, int32_t
    ){};
};

/// Tests the four rotated corners of a unit's lower model face.
/// @param game view origin and current world point
/// @param plots row-major terrain cells
/// @param unit unit whose definition receives the model and extent on first use
/// @param mouse cursor position in pixels
/// @param hooks model cache and bounds
/// @return true for a strict interior hit allowed by the terrain and unit flags
[[nodiscard]] bool render_project_unit_quad(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    const KingdomsUnit& unit,
    core::PicturePoint mouse,
    const ModelHooks& hooks
);

/// Radar operations. An unbound operation ends the program when called.
struct RadarHooks {
    void* context{};
    /// Gets the radar's command area and writes its expanded-mode byte.
    const sim::orders::CommandArea& (*radar)(void*, uint8_t&){};
    /// Converts a pixel on this radar to two signed map pixel coordinates.
    core::PicturePoint (*project)(void*, const sim::orders::CommandArea&, core::PicturePoint){};
};

/// Picks the feature under the pointer on the radar or the playfield.
/// @param[in,out] game command flags, picked world point and feature id
/// @param clip inclusive playfield rectangle
/// @param plots row-major terrain cells
/// @param mouse pointer in screen pixels
/// @param[out] cell picked column and row
/// @param hooks radar access and projection
void render_pick_hovered_feature(
    KingdomsGame& game,
    Rect32 clip,
    std::span<const sim::map::MapPlot> plots,
    core::PicturePoint mouse,
    sim::map::CellIndex& cell,
    const RadarHooks& hooks
);

/// Requested world rectangle in pixels.
using CaptureRegion = oa::present::drawing::PosterRegion;

/// Tile capture uses one display from acquisition through the final redraw.
/// A missing operation ends the program when needed.
struct CaptureHooks {
    void* context{};
    /// Chooses the next numbered file in the directory for a stem and extension.
    std::filesystem::path (*numbered)(
        void*, std::string_view, std::string_view, std::string_view
    ){};
    /// Acquires the display for the duration of the picture.
    void (*acquire)(void*){};
    /// Begins the display frame.
    void (*begin)(void*){};
    /// Locks the frame for capture.
    void (*lock)(void*){};
    /// Selects the drawing pass by number.
    void (*select_pass)(void*, int32_t){};
    /// Moves the camera to x and y in pixels. Zero glide clamps immediately.
    void (*move)(void*, KingdomsGame&, int32_t, int32_t, int32_t){};
    /// Rebuilds visible unit ids for the new origin.
    void (*list_units)(void*){};
    /// Draws the world and optionally its interface, in that order.
    void (*draw)(void*, int32_t, int32_t){};
    /// Fills a tightly packed rectangle of 16-bit pixels, left to right then down.
    void (*read)(void*, int32_t, int32_t, int32_t, int32_t, std::span<uint16_t>){};
    /// Unlocks the redrawn frame.
    void (*unlock)(void*){};
    /// Ends the display frame.
    void (*end)(void*){};
    /// Releases the display.
    void (*release)(void*){};
};

/// Match resources used when hiding and restoring the interface.
struct CaptureState {
    KingdomsGame& game;
    KingdomsMatchSettings& match;
    sim::visibility::SightQueue& queue;
    const sim::visibility::SightHooks& sight;
    int32_t& capturing;
    sim::map::UnitWindow units{};
    Rect32 clip{};
    int32_t columns{}; ///< visible tiles across
    int32_t rows{};    ///< visible tiles down
};

namespace detail {
/// Opens the next picture file and writes both bitmap headers.
/// @param folder output directory
/// @param stem file prefix
/// @param region area in world pixels
/// @param hooks path selection
/// @return file ready for pixel data, or a closed stream on open failure
std::ofstream open_bitmap(
    std::string_view folder, std::string_view stem, CaptureRegion region, const CaptureHooks& hooks
);

/// Restores the camera, sight and normal frame, then releases the display.
/// @param state match and display state
/// @param origin saved camera origin
/// @param pause saved pause bit
/// @param hooks camera and display operations
void restore_view(
    const CaptureState& state, core::PicturePoint origin, uint16_t pause, const CaptureHooks& hooks
);

/// Kingdoms' tiles for the poster walk: each view is read back as 16-bit pixels and written
/// to its place in the 24-bit picture as soon as it is drawn.
class TileScene {
  public:

    /// @param[in,out] file bitmap stream after its headers, closed when the walk leaves
    /// @param region area in world pixels
    /// @param state match and camera to move through the tiles
    /// @param hooks camera and display operations
    TileScene(
        std::ofstream& file,
        CaptureRegion region,
        const CaptureState& state,
        const CaptureHooks& hooks
    ) noexcept;

    /// Sizes the walk: one playfield for each tile, and no row drawn twice.
    /// @return tile width and strip height in pixels
    [[nodiscard]] oa::present::drawing::PosterStep step() const noexcept {
        return {width_, height_, 0};
    }

    /// Refills sight, takes the display and starts the capture pass.
    void enter();

    /// Moves the camera at once, draws the world without its interface and reads the playfield.
    /// @param x world column asked for
    /// @param y world row asked for
    /// @return where the camera stands
    oa::present::drawing::PosterPoint view(int32_t x, int32_t y);

    /// Writes the view's top rows, from the tile's first column, at the tile's place.
    /// @param drawn tile and view in poster pixels
    void tile(const oa::present::drawing::PosterTile& drawn);

    /// Ends a strip, whose tiles are in the file already.
    /// @return true: the walk goes on
    [[nodiscard]] bool strip(int32_t) const noexcept { return true; }

    /// Ends the capture pass and closes the file.
    void leave();

  protected:

    const CaptureState& state_;
    const CaptureHooks& hooks_;

  private:

    std::ofstream& file_;
    CaptureRegion region_{};
    int64_t start_{};  ///< file position of the first pixel
    int32_t width_{};  ///< playfield width in pixels
    int32_t height_{}; ///< playfield height in pixels
    std::vector<uint16_t> pixels_{};
};

/// Kingdoms' whole poster scene: the tiles are drawn with the clock, messages, fog and pause
/// off, and the interface, match settings, camera and frame are put back afterwards.
template <class InterfaceSettings>
class PosterScene : public TileScene {
  public:

    /// @param[in,out] file bitmap stream after its headers
    /// @param region area in world pixels
    /// @param state match, camera, sight and tile dimensions
    /// @param[in,out] ui frontend interface settings
    /// @param hooks camera and display operations
    PosterScene(
        std::ofstream& file,
        CaptureRegion region,
        const CaptureState& state,
        InterfaceSettings& ui,
        const CaptureHooks& hooks
    )
        : TileScene(file, region, state, hooks), ui_(ui), saved_ui_(ui), saved_match_(state.match),
          origin_{state.game.view_x, state.game.view_y},
          pause_(state.game.pause_bit & OA_KINGDOMS_PAUSE_BIT) {}

    /// Hides the clock, messages and fog, clears the pause and starts the tiles.
    void enter() {
        ui_.display_clock = 0;
        ui_.max_text_lines = 0;
        state_.match.mapping_on = 0;
        state_.match.los_on = 0;
        state_.game.pause_bit &= static_cast<uint16_t>(~OA_KINGDOMS_PAUSE_BIT);
        TileScene::enter();
    }

    /// Ends the tiles and restores the settings, keeping their operations, then the view.
    void leave() {
        TileScene::leave();
        const auto ui_operations = ui_.operations;
        const auto match_operations = state_.match.operations;
        ui_ = saved_ui_;
        ui_.operations = ui_operations;
        state_.match = saved_match_;
        state_.match.operations = match_operations;
        restore_view(state_, origin_, pause_, hooks_);
    }

  private:

    InterfaceSettings& ui_;
    InterfaceSettings saved_ui_;
    KingdomsMatchSettings saved_match_;
    core::PicturePoint origin_{};
    uint16_t pause_{};
};
} // namespace detail

/// Saves a tiled world picture without the clock, messages or fog.
/// @param folder output directory
/// @param stem prefix for the numbered bitmap
/// @param region area in world pixels
/// @param state match, camera, sight and tile dimensions
/// @param[in,out] ui frontend interface settings, restored before the final redraw
/// @param hooks file naming, immediate camera moves and display operations
template <class InterfaceSettings>
void render_write_tiled_bmp(
    std::string_view folder,
    std::string_view stem,
    CaptureRegion region,
    const CaptureState& state,
    InterfaceSettings& ui,
    const CaptureHooks& hooks
) {
    auto file = detail::open_bitmap(folder, stem, region, hooks);
    if (!file.is_open())
        return;
    detail::PosterScene<InterfaceSettings> scene(file, region, state, ui, hooks);
    oa::present::drawing::poster_tiles(region, scene.step(), scene);
}

/// Lists the projection, picking and tiled pictures routines without bodies.
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> projection_not_implemented() noexcept;

} // namespace oa::kingdoms::present::view
