// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A movie of a match's minimap: the map's minimap picture, a dot for every
// unit in its player's colour, a flash where a unit dies and a cross where a
// building was lost, and a strip under the map with the match's time, its
// tick and each player's live units. Frames are taken on a schedule of
// match ticks set by the movie's speed and frame rate, and handed to the
// APNG writer (oa/formats/apng.hpp). The same frames can be written as a
// track of JSON lines for tools that draw their own.
//
// The movie reads the match's world and never writes it: it keeps its own
// copy of what it draws and of the deaths it was told of.
#pragma once

#include "oa/core/world.h"
#include "oa/formats/apng.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::minimap_movie {

/// Match ticks in one second of play.
inline constexpr uint32_t ticks_per_second = 30;
/// How many times real time a movie plays at, in hundredths: 5 times.
inline constexpr uint32_t default_speed_hundredths = 500;
/// Slowest speed, a tenth of real time, in hundredths.
inline constexpr uint32_t min_speed_hundredths = 10;
/// Fastest speed, a thousand times real time, in hundredths.
inline constexpr uint32_t max_speed_hundredths = 100000;
/// Frames a second of movie holds.
inline constexpr uint32_t default_frames_per_second = 10;
/// Most frames a second of movie holds.
inline constexpr uint32_t max_frames_per_second = 60;
/// Movie pixels across one pixel of the minimap picture.
inline constexpr uint32_t default_scale = 2;
/// Largest movie pixels across one pixel of the minimap picture.
inline constexpr uint32_t max_scale = 8;
/// Longest side of a picture drawn from the map's tiles when the map has
/// no minimap, the side of the game's own minimap pictures.
inline constexpr uint32_t tile_picture_side = 252;
/// How long the last frame shows before a looping viewer starts again, in
/// seconds.
inline constexpr uint32_t end_hold_seconds = 3;
/// Most deflated frame bytes a movie holds; frames past it are not taken.
inline constexpr std::size_t max_stored_bytes = std::size_t{512} << 20;

/// How the movie plays.
struct Settings {
    /// Times real time, in hundredths: 500 plays five seconds of the match
    /// in one second of movie.
    uint32_t speed_hundredths{default_speed_hundredths};
    uint32_t frames_per_second{default_frames_per_second};
    uint32_t scale{default_scale};
    /// False takes the frames for the track only, drawing no picture.
    bool pictures{true};
};

/// A picture in palette indices.
struct Picture {
    uint32_t width{};
    uint32_t height{};
    std::vector<uint8_t> pixels; ///< width times height, row by row from the top
};

/// Returns the part of a map's minimap that is the map, as the game's minimap
/// reads it: from the top-left, the map's shape fitted to the buffer's
/// shorter side. The rest of the buffer is filler.
///
/// @param minimap the minimap buffer, row by row
/// @param buffer_width the buffer's width in pixels
/// @param buffer_height the buffer's height in pixels
/// @param map_pixel_width the map's width in world pixels (Game.map_pixel_width)
/// @param map_pixel_height the map's height in world pixels (Game.map_pixel_height)
/// @return the picture; empty when the buffer is smaller than its sizes say,
///         or a size is not positive
[[nodiscard]] Picture picture_from_minimap(
    std::span<const uint8_t> minimap,
    uint32_t buffer_width,
    uint32_t buffer_height,
    int32_t map_pixel_width,
    int32_t map_pixel_height
);

/// The map's tiles, which a map with no minimap is drawn from.
struct TileSource {
    std::span<const uint16_t> tile_map;   ///< tile index of each 32-pixel square, row by row
    uint32_t tiles_across{};              ///< squares in a row of tile_map
    std::span<const uint8_t> tile_pixels; ///< 32 by 32 palette indices a tile
};

/// Draws a picture of the map from its tiles, its longer side
/// tile_picture_side, each pixel the tile pixel under its top-left corner.
///
/// @param tiles the map's tiles
/// @param map_pixel_width the map's width in world pixels
/// @param map_pixel_height the map's height in world pixels
/// @return the picture; empty when the tiles do not cover the map or a size
///         is not positive
[[nodiscard]] Picture
picture_from_tiles(const TileSource& tiles, int32_t map_pixel_width, int32_t map_pixel_height);

/// What a unit is drawn as.
enum class Mark : uint8_t {
    mobile,    ///< a unit that moves on the ground or the water
    aircraft,  ///< a unit that can fly
    building,  ///< a unit that does not move
    commander, ///< its side's commander
};

/// Returns the one-letter name of a mark the track writes.
///
/// @param mark the mark
/// @return "m", "a", "b" or "c"
[[nodiscard]] const char* mark_letter(Mark mark) noexcept;

/// Returns how a unit is drawn, from its type.
///
/// @param world the match's world
/// @param unit the unit's record
/// @return a building for a type that does not move, a commander for its
///         side's commander, an aircraft for a type that flies, otherwise mobile
[[nodiscard]] Mark mark_of(const oa::World& world, const oa::Unit& unit) noexcept;

/// Returns where the minimap places a unit, in world pixels: its x across,
/// and down, its z less half its height, as the game's minimap does.
///
/// @param unit the unit's record
/// @return {x, y}
[[nodiscard]] std::array<int32_t, 2> minimap_place(const oa::Unit& unit) noexcept;

/// What a movie starts from.
struct Start {
    Settings settings{};
    /// The match palette, 256 colours of red, green, blue and a fourth byte.
    std::span<const uint8_t> palette_rgbx{};
    Picture picture{};
    int32_t map_pixel_width{};
    int32_t map_pixel_height{};
    /// The palette index each player's dots are drawn in, by player index.
    std::array<uint8_t, OA_PLAYER_COUNT> player_colours{};
    /// The players the strip and the track list, by player index: those in
    /// the game that are not a watcher with no units.
    std::array<bool, OA_PLAYER_COUNT> listed{};
    std::string map_name;
};

/// The movie of one match, and its track.
class Movie {
  public:

    /// Starts a movie at the world's tick, dropping any movie before.
    ///
    /// @param start the picture, palette, colours and settings
    /// @param world the match's world, read for its tick
    /// @return false when the settings or the picture are out of range
    [[nodiscard]] bool begin(const Start& start, const oa::World& world);

    /// Notes a unit's death, as the match reports it, while its record still
    /// holds its place, owner and type. The next frame flashes there.
    ///
    /// @param world the match's world
    /// @param unit the dying unit's slot
    void note_death(const oa::World& world, uint16_t unit);

    /// Takes every frame that is due by the world's tick. A world whose tick
    /// went back, as a replay's jump back does, takes its next frame at once
    /// and keeps the schedule from there.
    ///
    /// @param world the match's world
    void observe(const oa::World& world);

    /// Takes a last frame of the world when its tick is past the last frame
    /// taken, lets the flashes it shows play out in frames of that same
    /// tick, and holds the last frame for end_hold_seconds.
    ///
    /// @param world the match's world, or null when it is gone
    void end(const oa::World* world);

    /// Writes the movie's file.
    ///
    /// @param[out] file the APNG bytes
    /// @return false when no frame was taken, or the writer refused
    [[nodiscard]] bool write(std::vector<uint8_t>& file);

    /// Hands over the track's lines written since the last call: a header,
    /// then a line for each frame and each death, and an end line after end.
    ///
    /// @return JSON lines, each ending in a line feed
    [[nodiscard]] std::string take_track();

    /// Returns whether begin succeeded.
    [[nodiscard]] bool started() const noexcept { return started_; }

    /// Returns the frames taken: one every 1/frames_per_second of the movie.
    [[nodiscard]] uint32_t frames_taken() const noexcept { return frames_taken_; }

    /// Returns the frames the file stores, after merging equal frames.
    [[nodiscard]] uint32_t frames_stored() const noexcept { return writer_.frame_count(); }

    /// Returns the movie's width in pixels.
    [[nodiscard]] uint32_t width() const noexcept { return width_; }

    /// Returns the movie's height in pixels.
    [[nodiscard]] uint32_t height() const noexcept { return height_; }

    /// Returns the tick of the first frame.
    [[nodiscard]] uint32_t first_tick() const noexcept { return first_tick_; }

    /// Returns the tick of the last frame taken.
    [[nodiscard]] uint32_t last_tick() const noexcept { return last_tick_; }

    /// Returns whether frames stopped being drawn because the movie reached
    /// max_stored_bytes.
    [[nodiscard]] bool full() const noexcept { return full_; }

    /// Returns the palette index pixels kept from the frame before are
    /// stored as.
    [[nodiscard]] uint8_t kept_index() const noexcept { return kept_index_; }

    /// Returns why the writer last refused, Refusal::none when it has not.
    [[nodiscard]] oa::formats::apng::Refusal refusal() const noexcept { return refusal_; }

    /// Returns the last frame drawn, width times height palette indices;
    /// empty before the first, or when the movie draws no pictures.
    [[nodiscard]] std::span<const uint8_t> last_frame() const noexcept { return canvas_; }

  private:

    /// A death waiting for its flash, or flashing.
    struct Death {
        uint32_t tick{};
        uint16_t unit{};
        uint8_t player{};
        int32_t x{}; ///< world pixels across
        int32_t y{}; ///< world pixels down, as the minimap places it
        Mark mark{};
        uint32_t first_frame{}; ///< the frame that first shows it
        bool shown{};
        char type[32]{}; ///< the unit's type name
    };

    /// Takes one frame of the world: the deaths it now shows, the picture
    /// and the track's line.
    ///
    /// @param world the match's world
    /// @param due the tick the frame stands for; deaths up to it are shown
    void take_frame(const oa::World& world, uint32_t due);

    /// Draws one frame into the canvas.
    ///
    /// @param world the match's world
    /// @param frame the frame's number, from 0
    void draw_frame(const oa::World& world, uint32_t frame);

    /// Appends one frame's line to the track.
    ///
    /// @param world the match's world
    /// @param frame the frame's number, from 0
    void write_frame_line(const oa::World& world, uint32_t frame);

    /// Returns the tick a frame is due at, counted from the schedule's base.
    ///
    /// @param step frames after the base
    /// @return the tick, at most UINT32_MAX
    [[nodiscard]] uint32_t due_tick(uint64_t step) const noexcept;

    /// Returns the movie column of a world x.
    ///
    /// @param world_x world pixels across
    /// @return the column, which may lie outside the picture
    [[nodiscard]] int32_t movie_x(int32_t world_x) const noexcept;

    /// Returns the movie row of a minimap place's y.
    ///
    /// @param world_y world pixels down, as minimap_place gives it
    /// @return the row, which may lie outside the picture
    [[nodiscard]] int32_t movie_y(int32_t world_y) const noexcept;

    /// Fills a rectangle of the canvas, clipped to the map's picture or,
    /// when `strip` is set, to the strip.
    ///
    /// @param x left edge
    /// @param y top edge
    /// @param width pixels across
    /// @param height pixels down
    /// @param colour palette index
    /// @param strip true to draw in the strip under the map
    void fill_rect(
        int32_t x, int32_t y, int32_t width, int32_t height, uint8_t colour, bool strip = false
    );

    /// Draws a rectangle's edge, one pixel thick, clipped to the map's picture.
    ///
    /// @param x left edge
    /// @param y top edge
    /// @param width pixels across
    /// @param height pixels down
    /// @param colour palette index
    void outline_rect(int32_t x, int32_t y, int32_t width, int32_t height, uint8_t colour);

    /// Draws a ring, or a disc when `thickness` reaches the centre, clipped
    /// to the map's picture.
    ///
    /// @param x centre column
    /// @param y centre row
    /// @param radius outer radius in pixels
    /// @param thickness pixels from the outer edge inward
    /// @param colour palette index
    void ring(int32_t x, int32_t y, int32_t radius, int32_t thickness, uint8_t colour);

    /// Draws a diagonal cross, clipped to the map's picture.
    ///
    /// @param x centre column
    /// @param y centre row
    /// @param half pixels from the centre to each arm's end
    /// @param colour palette index
    void cross(int32_t x, int32_t y, int32_t half, uint8_t colour);

    /// Draws text in the strip's font: digits, ':' and 'T'; anything else is
    /// a space. Each glyph is 3 by 5 cells of scale pixels.
    ///
    /// @param x left edge
    /// @param y top edge
    /// @param text the text
    /// @param colour palette index
    /// @return the column after the text
    int32_t draw_text(int32_t x, int32_t y, std::string_view text, uint8_t colour);

    bool started_{};
    Settings settings_{};
    uint32_t picture_width_{};
    uint32_t picture_height_{};
    uint32_t width_{};
    uint32_t height_{};
    uint32_t strip_height_{};
    int32_t map_pixel_width_{};
    int32_t map_pixel_height_{};
    std::vector<uint8_t> background_;
    std::vector<uint8_t> canvas_;
    std::array<uint8_t, OA_PLAYER_COUNT> player_colours_{};
    std::array<bool, OA_PLAYER_COUNT> listed_{};
    std::array<oa::formats::apng::Rgb, 256> palette_{};
    uint8_t kept_index_{};
    uint8_t white_{};
    uint8_t yellow_{};
    uint8_t orange_{};
    uint8_t red_{};
    uint8_t dark_red_{};
    uint8_t black_{};
    uint8_t strip_{};
    uint8_t text_{};
    uint32_t flash_frames_{};
    uint32_t cross_frames_{};
    uint32_t base_tick_{};
    uint64_t steps_{};
    uint32_t first_tick_{};
    uint32_t last_tick_{};
    uint32_t frames_taken_{};
    bool any_frame_{};
    bool full_{};
    bool ended_{};
    oa::formats::apng::Refusal refusal_{};
    std::vector<Death> deaths_;
    oa::formats::apng::Writer writer_;
    std::string track_;
};

} // namespace oa::present::minimap_movie
