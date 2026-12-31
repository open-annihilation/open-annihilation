// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture side of the megamap of ui.megamap: the whole map scaled to the
// battlefield's rectangle, its terrain and features shrunk to the palette,
// the icon file, the ground under a pixel, the path dots and the footprints.
// Nothing here reads a game's records.
#pragma once

#include "oa/platform/job_pool.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::megamap {

/// Where the megamap shows the map: scaled to fit the view, its aspect
/// kept, centred with bars on the long sides.
struct MegamapLayout {
    int32_t left{};      ///< picture's left column on the canvas
    int32_t top{};       ///< its top row
    int32_t width{};     ///< its width in pixels
    int32_t height{};    ///< its height
    int32_t map_width{}; ///< the map in map pixels
    int32_t map_height{};
};

/// Fits the map into the view.
///
/// @param view_left the view's left column
/// @param view_top its top row
/// @param view_width its width
/// @param view_height its height
/// @param map_width the map's width in map pixels
/// @param map_height its height
/// @return the layout; empty for an empty map or view
[[nodiscard]] MegamapLayout megamap_layout(
    int32_t view_left,
    int32_t view_top,
    int32_t view_width,
    int32_t view_height,
    int32_t map_width,
    int32_t map_height
) noexcept;

/// Places a map point on the megamap.
[[nodiscard]] std::array<int32_t, 2>
megamap_point(const MegamapLayout& layout, int32_t map_x, int32_t map_z) noexcept;

/// Returns the map point a megamap pixel stands for, or none off the picture.
[[nodiscard]] std::optional<std::array<int32_t, 2>>
megamap_map_point(const MegamapLayout& layout, int32_t x, int32_t y) noexcept;

/// Places a point standing above the map on the megamap, lifted as the
/// battlefield lifts it: half its height up the map, so that a unit on a
/// hill is drawn where the battlefield shows it.
///
/// @param layout the megamap's layout
/// @param map_x the point's map column, in map pixels
/// @param height its height above the map's zero, in map pixels
/// @param map_z its map row, in map pixels
/// @return the megamap pixel
[[nodiscard]] std::array<int32_t, 2> megamap_lifted_point(
    const MegamapLayout& layout, int32_t map_x, int32_t height, int32_t map_z
) noexcept;

/// Reads the height of the ground under a map point, in map pixels.
struct GroundHeights {
    void* user{};
    /// The ground's height at a map point; null reads every point as 0.
    int32_t (*height)(void* user, int32_t map_x, int32_t map_z){};
};

/// A point of the ground, in map pixels.
struct MegamapGround {
    int32_t x{};      ///< map column
    int32_t z{};      ///< map row
    int32_t height{}; ///< the ground's height there
};

/// Returns the point of the ground a megamap pixel shows: the ground point
/// whose lifted place (megamap_lifted_point) is the pixel, so that a click
/// on a hill lands on the hill rather than behind it.
///
/// The row is found by stepping: the pixel's own row, then that row moved
/// down the map by half the ground's height there, up to eight times or
/// until it stays put, held within the map. Where the steps go back and
/// forth across a sharp change of height, every row between the furthest
/// two, widened by a pixel's worth of rows and two more each way, is tried,
/// and the one drawn nearest the pixel's row wins, the one whose lifted row
/// is nearest the pixel's own map row breaking a tie.
///
/// @param layout the megamap's layout
/// @param x megamap column
/// @param y megamap row
/// @param ground the ground's heights
/// @return the ground point, or none off the picture
[[nodiscard]] std::optional<MegamapGround> megamap_ground_point(
    const MegamapLayout& layout, int32_t x, int32_t y, const GroundHeights& ground
) noexcept;

/// Reads one map pixel's palette index.
struct TerrainSource {
    void* user{};
    uint8_t (*pixel)(void* user, int32_t map_x, int32_t map_z){};
    /// Copies `count` palette indices of map row `map_z` from column
    /// `map_x` on, each the one `pixel` reads; null reads them one by one
    /// through `pixel`.
    void (*row)(void* user, int32_t map_z, int32_t map_x, int32_t count, uint8_t* out){};
};

/// The palette entries a picture may take, with each entry's colour in the
/// OKLab space, where distance follows how different two colours look.
struct PerceptualPalette {
    std::vector<uint8_t> entries;          ///< palette indices, ascending
    std::vector<std::array<float, 3>> lab; ///< each entry's lightness and its two colour axes
};

/// Makes the perceptual palette of the palette entries some pixels use.
///
/// @param palette the game palette, four bytes an entry
/// @param pixels palette indices, such as the map's tiles; none takes every entry
/// @return the entries the pixels use, ascending, with their OKLab colours
[[nodiscard]] PerceptualPalette
perceptual_palette(std::span<const uint8_t> palette, std::span<const uint8_t> pixels);

/// Returns the entry of a perceptual palette that looks nearest a colour:
/// the least squared distance in OKLab, the first entry winning a tie.
///
/// @param palette the entries to choose from; not empty
/// @param r red, 0 to 255
/// @param g green
/// @param b blue
/// @return the palette index
[[nodiscard]] uint8_t
nearest_perceptual(const PerceptualPalette& palette, int32_t r, int32_t g, int32_t b);

/// How a downscaled picture makes up for the colours its palette lacks.
enum class TerrainDither : uint8_t {
    none,        ///< each pixel takes the entry nearest its mean colour
    alternating, ///< a checkerboard of the two nearest entries
    /// Each pixel's error is shared out among the pixels not drawn yet: 7
    /// sixteenths to the next in the row and 3, 5 and 1 to the row below,
    /// back, straight and ahead. The rows run left to right and right to
    /// left in turn.
    diffused,
};

/// The dither a match's ui.megamap asks for.
///
/// @param dither ui.megamap's dither
/// @param diffusion its dither-diffusion, which goes before the dither
/// @return the dither
[[nodiscard]] constexpr TerrainDither terrain_dither(bool dither, bool diffusion) noexcept {
    if (diffusion)
        return TerrainDither::diffused;
    return dither ? TerrainDither::alternating : TerrainDither::none;
}

/// Downscales terrain to a picture: each picture pixel takes the mean
/// colour of the map pixels it covers, truncated, then an entry of the
/// palette by the dither.
///
/// The rows are downscaled in bands on the pool's threads, or in order
/// without one; every pixel is the same either way. `source` must allow
/// reads from several threads at once when a pool is given.
///
/// @param source the map's pixels
/// @param map_width map pixels across
/// @param map_height map pixels down
/// @param width picture width
/// @param height picture height
/// @param palette the game palette, four bytes an entry
/// @param dither how the entries are chosen
/// @param perceptual the entries to choose from, nearest as they look
///        (nearest_perceptual); null takes every entry of `palette`, nearest
///        by squared distance in red, green and blue
/// @param pool the threads that share the rows; null downscales on the
///        calling thread
/// @return the picture's palette indices, rows `width` apart
[[nodiscard]] std::vector<uint8_t> downscale_terrain(
    const TerrainSource& source,
    int32_t map_width,
    int32_t map_height,
    int32_t width,
    int32_t height,
    std::span<const uint8_t> palette,
    TerrainDither dither,
    const PerceptualPalette* perceptual,
    oa::platform::job_pool::Pool* pool = nullptr
);

/// Returns the palette entry nearest a colour by squared distance in red,
/// green and blue over all 256 entries, the first entry winning a tie.
///
/// @param palette the game palette, four bytes an entry
/// @param r red, 0 to 255
/// @param g green
/// @param b blue
/// @return the palette index
[[nodiscard]] uint8_t
nearest_palette_entry(std::span<const uint8_t> palette, int32_t r, int32_t g, int32_t b);

/// A picture shrunk in full colour: four bytes a pixel, red, green, blue
/// and opacity (0 transparent to 255 opaque).
struct ShrunkPicture {
    int32_t width{};
    int32_t height{};
    std::vector<uint8_t> rgba; ///< rows `width` apart
};

/// Shrinks a palette picture so that its longer side becomes `longest`
/// pixels, the other in proportion, rounded to the nearest pixel and at
/// least 1. Each pixel covers a box of the source; it takes the mean
/// colour of the box's opaque pixels, truncated, and an opacity of their
/// share of the box, 0 to 255, rounded.
///
/// @param pixels the picture's palette indices, rows `width` apart
/// @param width the picture's width
/// @param height its height
/// @param transparent the index not drawn
/// @param palette the game palette, four bytes an entry
/// @param longest the shrunk picture's longer side in pixels, at least 1
/// @return the shrunk picture; empty for an empty picture
[[nodiscard]] ShrunkPicture shrink_picture(
    std::span<const uint8_t> pixels,
    int32_t width,
    int32_t height,
    uint8_t transparent,
    std::span<const uint8_t> palette,
    int32_t longest
);

/// Lays a shrunk picture over a palette picture: each pixel's colour mixed
/// with the one under it by its opacity, truncated, then the nearest entry
/// of the whole palette (nearest_palette_entry). Transparent pixels and
/// those off the canvas leave it as it is.
///
/// @param[in,out] canvas the palette picture, rows `canvas_width` apart
/// @param canvas_width its width
/// @param canvas_height its height
/// @param picture the shrunk picture
/// @param left the canvas column of the picture's left edge
/// @param top the canvas row of its top edge
/// @param palette the game palette, four bytes an entry
void blend_picture(
    std::span<uint8_t> canvas,
    int32_t canvas_width,
    int32_t canvas_height,
    const ShrunkPicture& picture,
    int32_t left,
    int32_t top,
    std::span<const uint8_t> palette
);

/// Where and how large a drawn feature's picture goes on the megamap's
/// picture, whose columns and rows are the layout's.
struct FeatureSpot {
    int32_t x{};       ///< column of the footprint's centre
    int32_t y{};       ///< row of the footprint's centre, raised by half the ground's height
    int32_t longest{}; ///< the picture's longer side in pixels
};

/// Places a drawn feature on the megamap's picture. Its footprint's centre
/// is raised by half the height of the ground under its first cell, then
/// scaled to the picture; the
/// picture's longer side is the frame's scaled as the map's width is,
/// rounded to the nearest pixel and at least 2. A frame without a size
/// counts as 32 pixels. Scaled in single precision, truncated.
///
/// @param layout the megamap's layout
/// @param cell_x the feature's first cell column
/// @param cell_z its first cell row
/// @param footprint_x its footprint in cells across, at least 1
/// @param footprint_z its footprint in cells down, at least 1
/// @param ground_height the height of the ground under its first cell
/// @param frame_longest the longer side of its picture's first frame, in pixels
/// @return the spot, in the picture's own columns and rows
[[nodiscard]] FeatureSpot megamap_feature_spot(
    const MegamapLayout& layout,
    int32_t cell_x,
    int32_t cell_z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t ground_height,
    int32_t frame_longest
) noexcept;

/// Returns the row of a shrunk feature picture's top edge: the spot's row
/// less the frame's origin row scaled to the shrunk height and rounded, or
/// less the whole shrunk height for a frame without a height.
///
/// @param spot_y the spot's row (FeatureSpot::y)
/// @param origin_y the frame's origin row, in frame pixels
/// @param frame_height the frame's height
/// @param shrunk_height the shrunk picture's height
/// @return the top row
[[nodiscard]] int32_t feature_picture_top(
    int32_t spot_y, int32_t origin_y, int32_t frame_height, int32_t shrunk_height
) noexcept;

/// The icon settings of the megamap's icon file ([Option] of iconcfg.ini).
struct IconOptions {
    uint8_t fill_color{0};        ///< replaced by the owner's dot colour
    uint8_t transparent_color{9}; ///< not drawn
    uint8_t selected_color{0x59}; ///< drawn only while the unit is selected
    uint8_t hover_color{0x54};    ///< the selected colour's stand-in under the pointer
    bool circle_hover{};          ///< a ring marks the hovered unit instead
    bool default_icons{true};     ///< the built-in icon set instead of [Icon]
};

/// One [Icon] line: a unit category word (lower case) and its picture file.
struct IconLine {
    std::string category;
    std::string file;
};

/// The megamap's icon file, read.
struct IconConfig {
    IconOptions options{};
    std::vector<IconLine> lines; ///< category lines, in file order
    std::string unknown_file;    ///< "Unknow": a seen unit no line matches
    std::string nothing_file;    ///< "Nothing": a unit out of sight
    std::string nuke_file;       ///< "NukeIcon"
};

/// Reads an icon file's text: its [Option] numbers and switches and its
/// [Icon] lines, keys without case, values up to a ';'.
///
/// @param text the file
/// @param category_limit category lines kept (ui.megamap icon-categories)
/// @return the settings
[[nodiscard]] IconConfig parse_icon_config(std::string_view text, uint32_t category_limit);

/// Recolours one icon pixel for a unit: the fill colour takes the owner's
/// dot colour; the selected colour shows while selected, takes the hover
/// colour under the pointer and is transparent otherwise.
///
/// @param options icon settings
/// @param pixel the icon's palette index
/// @param dot_color the owner's dot colour
/// @param selected the unit is selected
/// @param hovered the pointer is on it
/// @return the palette index, or none for a transparent pixel
[[nodiscard]] std::optional<uint8_t> icon_pixel(
    const IconOptions& options, uint8_t pixel, uint8_t dot_color, bool selected, bool hovered
) noexcept;

/// The smallest box round a picture's drawn pixels.
struct OpaqueBounds {
    int32_t left{};
    int32_t top{};
    int32_t right{}; ///< last drawn column
    int32_t bottom{};
    bool any{}; ///< some pixel is drawn
};

/// Returns the box round an icon's pixels that are not transparent.
///
/// @param pixels the icon's palette indices, rows `width` apart
/// @param width its width
/// @param height its height
/// @param transparent the index not drawn
/// @return the box
[[nodiscard]] OpaqueBounds opaque_bounds(
    std::span<const uint8_t> pixels, int32_t width, int32_t height, uint8_t transparent
) noexcept;

/// The animated path dots the megamap draws from one point to the next of
/// a unit's orders, in megamap pixels relative to the picture.
struct PathDot {
    int32_t x{};
    int32_t y{};
    uint16_t frame{}; ///< frame of the path sequence
};

/// Places the path dots between two lifted map points: one every
/// `spacing` map pixels along the line from `from` to `to`, starting a
/// share of the spacing in that moves with the order's age (its ticks
/// modulo 20, out of 20), each the path sequence's next frame from the one
/// the age picks. Both ends are held within the map; a line no longer than
/// the spacing has no dots.
///
/// @param layout the megamap's layout
/// @param from_x the first point's map column
/// @param from_z its lifted map row (the row less half the height)
/// @param to_x the second point's map column
/// @param to_z its lifted map row
/// @param age ticks since the order was given
/// @param frames the path sequence's frames, at least 1
/// @param rate its ticks a frame, at least 1
/// @param[out] out the dots
void megamap_path_dots(
    const MegamapLayout& layout,
    int32_t from_x,
    int32_t from_z,
    int32_t to_x,
    int32_t to_z,
    int32_t age,
    uint16_t frames,
    uint16_t rate,
    std::vector<PathDot>& out
);

/// The outline of a building's footprint on the megamap, in megamap pixels
/// relative to the picture, both edges drawn.
struct FootprintBox {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

/// Places a building's footprint on the megamap: centred on the site's
/// lifted point, its cells across and down turned with the building
/// (`facing` odd turns it a quarter), at least a pixel each way; moved in
/// from the picture's left and top edges and back from its right and bottom
/// ones.
///
/// @param layout the megamap's layout
/// @param x the site's map column
/// @param height its height
/// @param z its map row
/// @param footprint_x the building's footprint in cells across
/// @param footprint_z its footprint in cells down
/// @param facing the quarter turns the building is placed with
/// @return the outline
[[nodiscard]] FootprintBox megamap_footprint(
    const MegamapLayout& layout,
    int32_t x,
    int32_t height,
    int32_t z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t facing
) noexcept;

} // namespace oa::ui::megamap
