// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battlefield's draws of one frame, as a game's planner hands them to
// the backend that draws them. The planner works the frame out first and the
// backend then reads it, changing nothing. No member names a record of one
// game's simulation: what a game's own rasteriser needs besides lies in a
// type of that game derived from Frame, and a shared backend takes a
// const Frame& alone.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/present/scene/picture_use.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace oa::present::scene {

/// A place in the world or a step through it, each part 16.16 fixed point:
/// map pixels across, height, and map pixels down.
using FixedPoint = oa::formats::objects3d::FixedVector3;

/// Red, green and blue, 8 bits each. A game whose colours hold fewer bits
/// widens them here, and gets the same ones back when it narrows them.
using Rgb = std::array<uint8_t, 3>;

/// A pixel of the frame, or a map pixel counted from the frame's first.
struct FramePoint {
    int32_t x{};
    int32_t y{};
};

/// A turn of an object's points, in 65536ths of a whole turn about each axis:
/// xy first, then yz, then xz.
struct Turn {
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
};

/// What one draw of the battlefield is; Draw::index names it in the list of
/// its kind.
enum class DrawKind : uint8_t {
    /// What a game's rasteriser draws in a working picture of its own goes to
    /// the frame, when that picture holds any. A backend without one passes
    /// it over.
    commit,
    commit_always,  ///< the same, whatever the working picture holds
    pixel_square,   ///< a square of one colour (Frame::squares)
    sprite,         ///< a picture in its own colours (Frame::sprites)
    blended_sprite, ///< one mixed half and half with what is under it (Frame::sprites)
    lit_sprite,     ///< a flash, lighting what is under it (Frame::sprites)
    line,           ///< a line of one colour (Frame::lines), in frame pixels
    selection_line, ///< a selection box's line (Frame::lines), in map pixels
    model,          ///< a unit or a 3D feature (Frame::meshes)
    model_shadow,   ///< the shadow a model casts, by itself (Frame::meshes)
    projectile,     ///< a projectile's 3D object (Frame::projectiles)
    debris,         ///< a debris piece (Frame::debris)
    fragment,       ///< a shatter fragment (Frame::fragments)
    lens,           ///< a projectile's lens (Frame::lenses)
    ring,           ///< a ring of line pairs (Frame::rings, Frame::path_points)
    bolt,           ///< five parallel lines (Frame::bolts, Frame::path_points)
    beam,           ///< a picture stretched along a segment (Frame::beams)
};

/// One draw of the battlefield.
struct Draw {
    DrawKind kind{};
    /// Its place in its kind's list. A commit's is the game's own: it may name
    /// what the game's rasteriser writes back in a list of the game's, and no
    /// shared backend reads it.
    uint32_t index{};
};

/// A particle's square, already clipped to the frame: the rows from `top` up
/// to `bottom` and the columns from `left` up to `right`.
struct SquareDraw {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    Rgb color{};
    /// The mark a game's 16-bit colour carries beside its 15 bits of colour,
    /// for a game whose rasteriser passes over a point without it. Widening
    /// the colour to Rgb keeps the 15 bits and not the mark.
    bool marked{};
};

/// A particle's place in the world, for a camera that can turn: one for each
/// of Frame::squares, in their order.
struct ParticleDraw {
    FixedPoint position{};
    Rgb color{};
    bool emissive{};
    bool marked{}; ///< as SquareDraw::marked
};

struct PackedPicture;

/// What the game's files name a sprite's picture, which a graphics pack gives
/// another picture for it by.
struct PictureName {
    std::string_view sequence{}; ///< the sequence's name, as its file has it
    int32_t frame{};             ///< the frame's place in the sequence, from 0
};

/// A picture drawn at a place on the battlefield.
struct SpriteDraw {
    /// The rendered picture. Its width, height and origin are the ones it was
    /// rendered with, so a layer that reaches past the file's record is drawn
    /// whole. Null for a picture whose file holds colours (`packed`).
    const oa::formats::gaf::RenderedFrame* frame{};
    /// Where the picture's origin lies, in map pixels from the frame's first,
    /// raised by its height.
    FramePoint place{};
    /// A feature's shadow, drawn as dark as Frame::shadow_level.
    bool shadow{};
    /// A feature's picture, cut off where the map ends
    /// (Frame::shown_map_width), so that nothing of it lies on the black past
    /// the map's edges.
    bool on_map{};
    /// A low feature or a shadow, which a camera that can turn lays on the
    /// ground; a standing feature keeps its upright cutout.
    bool terrain_decal{};
    /// The feature's or the effect's place in the world, for a camera that
    /// can turn.
    std::optional<FixedPoint> world_position{};
    /// An explosion, or another picture that faces the camera where something
    /// stands: it may need clearance above the ground there.
    bool surface_effect{};
    /// An effect's picture, cut off where the map ends as `on_map` cuts a
    /// feature's, though it is none.
    bool ends_with_map{};
    /// Scenery that turns to face a camera that turns, standing where the
    /// ground at its foot shows. What its picture shows below its place then
    /// lies on the ground in front of it, and nothing of it shows below the
    /// map's edge. Its shadow (`shadow` or `terrain_decal`) has the mark too,
    /// and lies on the ground turned as the picture is.
    bool grounded{};
    /// A size and an opacity of the picture's own, for the compact effects of
    /// rapid fire.
    float effect_scale{1};
    float effect_opacity{1};
    /// Effect art to be filtered; scenery keeps its own pixels.
    bool soft_effect{};
    /// An explosion's picture or flash, which keeps its colours under water.
    bool explosion{};
    /// What the picture is kept under on a card's pages: the same for the
    /// same picture from frame to frame, and never the same for two pictures
    /// of one match.
    uint64_t key{};
    /// The picture of a file that holds colours instead of palette indices;
    /// null where `frame` is the picture.
    const PackedPicture* packed{};
    /// How strongly the picture covers what is under it, 255 the most, for one
    /// that fades. None copies the picture, which is not the same as 255: a
    /// game may round a blend at full strength.
    std::optional<uint8_t> opacity{};
    /// Which of the game's palettes the picture's indices take their colours
    /// from.
    PictureUse use{PictureUse::feature};
    uint8_t colour_set{}; ///< which of the game's sets of colours for that use
    /// The name a graphics pack may give another picture by, which is drawn
    /// over this one's box. It outlives the frame. Null: the picture is
    /// always the game's own.
    const PictureName* name{};
    /// Of `grounded` scenery, a ball of fire: a camera that turns shows it as
    /// one flat card about its place, out of the ground it stands on and
    /// behind a hill that hides it.
    bool one_card{};
    /// The picture from above of a glow a model wears (MeshDraw::glow). A
    /// camera that can turn draws the model's glow in its place.
    bool worn{};
    /// The shadow of a unit whose shadow is a picture. It goes with the unit's
    /// model, and is left out where the unit is drawn as a marker.
    bool under_unit{};
};

/// How strongly a frame's explosion flashes light what is under them.
enum class FlashStrength : uint8_t {
    full,    ///< about twice as bright at the centre
    reduced, ///< about one and a half times as bright at the centre
    /// They do not brighten what is under them but mix white into it: an index
    /// of row r of the light table, 30 at most, gives r / flash_white_shares of
    /// white.
    white,
    white_reduced, ///< as white, with half as much white
};

/// What the rows of a flash are shares of at FlashStrength::white.
inline constexpr int32_t flash_white_shares = 32;

/// Returns how much of the white its rows name a flash mixes in.
///
/// @param strength the frame's strength
/// @return 1 or a half, or 0 where flashes brighten what is under them instead
[[nodiscard]] constexpr float flash_white_level(FlashStrength strength) noexcept {
    switch (strength) {
    case FlashStrength::white:
        return 1.0F;
    case FlashStrength::white_reduced:
        return 0.5F;
    case FlashStrength::full:
    case FlashStrength::reduced:
        break;
    }
    return 0.0F;
}

/// Frame::shadow_level at which shadows are as dark as the game draws them.
inline constexpr uint32_t shadow_full_level = 64;

/// Returns the strength a level draws shadows at.
///
/// @param level 0 to shadow_full_level; more counts as shadow_full_level
/// @return level / shadow_full_level, 0 to 1
[[nodiscard]] constexpr float shadow_level_strength(uint32_t level) noexcept {
    return level >= shadow_full_level
               ? 1.0F
               : static_cast<float>(level) / static_cast<float>(shadow_full_level);
}

/// A line of one colour between two pixels, both drawn: pixels of the frame
/// for DrawKind::line, map pixels from the camera for
/// DrawKind::selection_line.
struct LineDraw {
    int32_t x0{};
    int32_t y0{};
    int32_t x1{};
    int32_t y1{};
    Rgb color{};
    bool marked{}; ///< as SquareDraw::marked
    /// Its ends' places in the world, for a camera that can turn, which leaves
    /// out a line without them.
    std::optional<std::array<FixedPoint, 2>> world{};
};

/// A unit shown as a dot of its owner's colour, drawn without its model.
struct MarkerDraw {
    uint32_t id{};         ///< the unit's number; 0 names no unit, and nothing is drawn
    uint8_t owner{};       ///< the player who owns it
    FixedPoint position{}; ///< where the frame shows it
};

/// A picture a model's faces are covered with, as palette indices from its
/// top-left corner, a row after another. Its address names it for as long as
/// the match lives.
struct FacePicture {
    const uint8_t* indices{}; ///< null for a picture that cannot be drawn
    int32_t width{};
    int32_t height{};
};

/// A picture a graphics pack gives a model's faces, in colours of its own:
/// red, green, blue and alpha, a byte each, from its top-left corner, a row
/// after another. The colours are unlit. Its address names it for as long as
/// the match lives.
struct ColourPicture {
    std::string_view name{}; ///< the name the pack stores it under
    const uint8_t* texels{}; ///< width * height * 4 bytes; null for a picture that cannot be drawn
    int32_t width{};
    int32_t height{};
    bool cut_out{}; ///< a texel whose alpha is below colour_cut_out_alpha is left out
};

/// The longest width or height a ColourPicture may have, in texels: a card's
/// largest page holds one such picture and the gutter about it.
inline constexpr int32_t longest_colour_picture_edge = 2044;

/// The alpha below which a texel of a cut-out ColourPicture is left out.
inline constexpr uint8_t colour_cut_out_alpha = 128;

/// Where a corner of a face lies on the face's own picture, each part 16.16:
/// 0 at the picture's left or top edge and 65536 at its right or bottom one.
struct PicturePoint {
    int32_t u{};
    int32_t v{};
};

/// Returns where a coordinate of a face's own (MeshFace::corners) lies along
/// an edge of its picture: the coordinate times the edge, held half a texel
/// inside the picture. A coordinate outside 0 to 65536 is so held at the edge.
///
/// A raster that reads whole texels takes the result's whole part; a card
/// divides it by the edge.
///
/// @param coordinate the coordinate, 16.16
/// @param edge the picture's width or height, in texels
/// @return the place along the edge in 16.16 texels, from half a texel to
///     half a texel short of the edge; 0 for an edge of no texels
[[nodiscard]] constexpr int32_t texel_place(int32_t coordinate, int32_t edge) noexcept {
    constexpr int64_t one = 65536;
    constexpr int64_t half = one / 2;
    constexpr int32_t longest_edge = 32767;
    if (edge <= 0)
        return 0;
    const int64_t texels = std::min(edge, longest_edge);
    return static_cast<int32_t>(
        std::clamp<int64_t>(int64_t{coordinate} * texels, half, texels * one - half)
    );
}

// Bits of MeshFace::flags. A backend passes over the others, which a game
// may keep there.
inline constexpr uint32_t face_colored = 0x1;  ///< filled with MeshFace::color
inline constexpr uint32_t face_animated = 0x2; ///< shows a picture of MeshFace::sequence
inline constexpr uint32_t face_team = 0x4;     ///< shows the picture of the owner's team colour

/// One face of a model's object, with what covers it.
struct MeshFace {
    uint32_t primitive{}; ///< its place among the object's primitives, which name its corners
    uint32_t flags{};     ///< face_* bits
    uint8_t color{};
    const FacePicture* picture{};            ///< the one picture it shows; null with a sequence
    std::span<const FacePicture> sequence{}; ///< the pictures it runs through, or one a team
    /// Which of the sequence is running; null for a sequence of one picture a
    /// team.
    const oa::sim::sprite_animation::Cursor* cursor{};
    /// Where each of its first corners lies on its picture, for a face of a
    /// model a graphics pack gives: the face is then drawn as that many
    /// corners, whatever the game's rule for a textured face's corners. Empty
    /// for every face of a game's own model, whose picture is stretched over
    /// its four corners.
    std::span<const PicturePoint> corners{};
    /// The pack's picture it shows in the picture's own colours, lit as the
    /// game lights a face. Null for a face that shows `picture` or `sequence`.
    const ColourPicture* colours{};
    /// `colours` as the game's own palette indices, in the set of colours the
    /// face was readied for, which the processor's raster draws
    /// (model_pipeline::draw_mesh). Null where `colours` is.
    const FacePicture* indexed{};
};

/// The faces of a model's object, in the order they draw.
struct MeshObject {
    std::span<const MeshFace> faces{};
    bool skips_first{}; ///< the first is the ground plate the object is picked by, never drawn
};

/// A model and what covers its faces, filled once when a game readies the
/// model for drawing.
struct MeshModel {
    const oa::formats::objects3d::Model* model{};
    /// Tells the model from another made later at its address, and a freed
    /// model from a live one, without keeping it alive.
    std::weak_ptr<const oa::formats::objects3d::Model> owner{};
    std::span<const MeshObject> objects{}; ///< one for each of the model's objects
    /// A graphics pack gave the model in place of the game's own, with
    /// pictures of its own or without: it is drawn from its own faces, never
    /// from a stand-in for them.
    bool from_pack{};
    /// Its faces are pictures painted to be seen from the south alone, as a
    /// lodestone's are in Kingdoms. It turns to face a camera that turns, and
    /// its shadow with it, as scenery does (SpriteDraw::grounded).
    bool painted{};
};

// Bits of MeshPiece::flags.
inline constexpr uint8_t piece_visible = 0x1; ///< drawn
inline constexpr uint8_t piece_cached = 0x2;  ///< held by the mesh's own picture (MeshDraw::image)
inline constexpr uint8_t piece_lit = 0x4;     ///< its faces take the light, where the mesh is lit
inline constexpr uint8_t piece_glows = 0x8;   ///< its faces wear MeshDraw::glow, drawn or not

/// One piece of a posed model.
struct MeshPiece {
    uint32_t object{}; ///< the model's object it is
    uint8_t flags{};   ///< piece_* bits
    /// The object's vertices as the pose places them, counted from the
    /// model's position. Their z runs north, against the map's rows: a point
    /// lies on the map row MeshDraw::position.z - z.
    std::span<const FixedPoint> points{};
};

/// The picture a game keeps of a model at its pose, in palette indices from
/// its top-left corner, a row after another.
struct MeshPicture {
    const uint8_t* indices{}; ///< null where the game draws the model piece by piece
    /// The height each pixel shows, laid out as the indices are; null for a
    /// picture whose pieces cover each other in the order they draw.
    const uint8_t* depth{};
    uint8_t key{}; ///< the index of a pixel the model leaves empty
    int32_t width{};
    int32_t height{};
    int32_t origin_x{}; ///< the pixel the model's position lies on
    int32_t origin_y{};
    uint32_t revision{}; ///< changes each time the game draws the picture again
    bool current{};      ///< it shows every piece where the mesh has it
    /// The game draws the model by way of this picture. It may know the
    /// picture's size and leave its pixels undrawn (`indices` null) for a
    /// frame whose backend draws the model's faces itself.
    bool held{};
    bool deep{};  ///< it keeps a height for each pixel, given in `depth` or not
    bool whole{}; ///< it holds every piece, those not marked piece_cached too
};

/// What a model's shadow on the ground is shaped as.
enum class ShadowShape : uint8_t {
    none,    ///< the model casts none
    outline, ///< the model's own outline, straight down
    leaning, ///< the outline leaning away from the light, a quarter of each point's height
};

/// A leaning shadow as the game drew it: a row-RLE stream
/// (oa/present/rle.hpp) whose every written pixel is darkened.
struct ShadowPicture {
    std::span<const uint8_t> rows{}; ///< empty where the game drew none
    int32_t width{};
    int32_t height{};
    int32_t origin_x{};
    int32_t origin_y{};
};

/// A model's shadow.
struct MeshShadow {
    ShadowShape shape{};
    /// An outline's points at this height of the model's depth plane or
    /// below are left out, being under the ground or the water; -1 keeps all.
    int32_t clear_up_to{-1};
    int32_t ground{}; ///< the height of the ground it falls on, map pixels
    bool softens{};   ///< its edge softens with the model's height: an aircraft's
    ShadowPicture picture{};
    /// How dark it is, 255 the most: one that fades in. None: half.
    std::optional<uint8_t> opacity{};
    bool placed{}; ///< a DrawKind::model_shadow draws it, and the model's own draw does not
};

// What BuildBands makes of a depth besides a colour.
inline constexpr int32_t band_keep = -1;  ///< it shows as it is
inline constexpr int32_t band_clear = -2; ///< it does not show

/// A line that sweeps along the ground over a model being built: the visible
/// surfaces whose ground point, in pixels from the model's position measured
/// along the axis, lies from low up to high take `colour`, whatever their
/// height. Between sweeps the strip is empty, low and high the same.
struct BuildScan {
    float axis_x{}; ///< the axis on the map: east is +x
    float axis_z{}; ///< south is +z
    float low{};
    float high{}; ///< first coordinate beyond the strip
    uint8_t colour{};
};

/// How a model being built shows: the depths from band_low up to band_end
/// take `band`, those below `below` and those from band_end up `above`, each
/// a palette entry, band_keep or band_clear; then the strip that sweeps over
/// it (`scan`), and the model outlined in `outline`.
struct BuildBands {
    uint8_t band_low{};
    uint8_t band_end{};
    int32_t below{band_keep};
    int32_t band{band_keep};
    int32_t above{band_keep};
    uint8_t outline{};               ///< palette entry
    std::optional<BuildScan> scan{}; ///< the sweep along the ground; none as it climbs
};

/// A glow that covers a model's pieces marked piece_glows, once wherever any of
/// them shows, for a camera that can turn. Its colours lie still on the screen
/// about the model's place, whichever side of the model is seen.
struct MeshGlow {
    /// The colours, repeated across and down without end. It leaves no pixel out.
    const oa::formats::gaf::RenderedFrame* pattern{};
    FramePoint origin{};  ///< the pixel of the pattern the model's position lies on
    uint8_t colour_set{}; ///< which of the game's sets of colours a unit's pictures take
    uint8_t opacity{};    ///< how strongly it covers what is under it, 255 the most
};

/// What a graphics pack's shader asks about a unit, beside its type.
struct MeshCondition {
    int32_t health{};
    uint32_t damage_countdown{}; ///< ticks its hit still shows
    uint16_t kills{};
    bool cloaked{};
    /// Its veteran level, in a game that does not work it out from `kills`.
    std::optional<uint32_t> veterancy{};
    /// How much of it is still to be built, in a game that shows a building
    /// in its own way and leaves MeshDraw::to_build at 0.
    float to_build{};
};

/// A unit or a 3D feature, posed.
struct MeshDraw {
    uint32_t id{};            ///< the unit's number, which caches its pictures
    uint32_t type{};          ///< the number of the unit's type
    uint8_t owner{};          ///< the player who owns it
    uint8_t team{};           ///< the team colour it wears
    uint8_t colour_set{};     ///< which of the game's sets of colours a unit's pictures take
    const MeshModel* model{}; ///< null for nothing to draw
    const void* pose{};       ///< whose pose it has: the same from frame to frame
    uint64_t pose_revision{}; ///< changes each time that pose is worked out again
    uint32_t first_piece{};   ///< its pieces in Frame::mesh_pieces (pieces_of)
    uint32_t piece_count{};
    std::vector<MeshDraw> carried{}; ///< what it carries, drawn with it
    FixedPoint position{};
    Turn turn{};
    MeshPicture image{};
    MeshShadow shadow{};
    std::optional<BuildBands> build{}; ///< how it shows while it is built; none once it is
    float to_build{}; ///< how much of it is still to be built, 1 for all of it; 0 once it is
    std::optional<MeshGlow> glow{}; ///< a glow over it, for a camera that can turn
    int32_t footprint_x{}; ///< 16-pixel cells of the ground it stands on, across; 0 for none
    int32_t footprint_z{}; ///< and down
    MeshCondition condition{};
    bool linked{};      ///< it carries another, or is carried by one
    bool drawn{};       ///< false for one its carrier draws
    bool still{};       ///< its running textures show their first picture
    bool lit{};         ///< its pieces marked piece_lit are shaded by the light
    bool structure{};   ///< a building
    bool own{};         ///< the viewer's, shown under water
    bool digger{};      ///< its lower part lies under the ground
    bool floats{};      ///< a ship
    bool hovers{};      ///< a hovercraft
    bool flies{};       ///< an aircraft
    bool translucent{}; ///< drawn half and half with what is under it
    bool plain{};       ///< drawn from its own faces, never from a stand-in for them
    bool on_map{};      ///< as SpriteDraw::on_map
    bool scenery{};     ///< not a unit of the match: a feature, or a building being placed
    /// The one picture every face shows, coloured ones too: a unit turned to
    /// stone or ice. Null where each face shows its own.
    const FacePicture* cover{};
    bool piece_still{}; ///< a piece marked piece_cached shows a running texture's first picture
    /// The game draws the pieces marked piece_cached, then the others, as two
    /// pictures over one depth plane, and hands over neither (`image` is
    /// null). What fades or lets half through does so a picture at a time.
    bool layered{};
    /// How much of a layered mesh covers what is under it, 255 the most. None:
    /// all of it, or half where it is translucent.
    std::optional<uint8_t> opacity{};
    std::optional<uint8_t> silhouette{}; ///< a layered mesh shows this one index alone
};

/// An object of a model drawn by itself, turned.
struct ObjectPart {
    const oa::formats::objects3d::Object* object{}; ///< its corners; null for none
    MeshObject faces{};
    Turn turn{};
};

/// A projectile's 3D object, over its shadow on the ground.
struct ProjectileDraw {
    ObjectPart body{};
    ObjectPart child{};        ///< a missile's flame, while it burns
    FixedPoint position{};     ///< counted from the camera
    FramePoint shadow_place{}; ///< where the shadow's origin lies
    bool shadow{};             ///< the shadow is drawn
    uint8_t colour_set{};      ///< as MeshDraw::colour_set
    /// The weapon, the unit that fired it and the tick the shot was created.
    /// Together they are the shot, so two lists pair by them and not by index.
    uint32_t weapon{};
    uint32_t source{};
    uint32_t created{};
};

/// A piece thrown off a unit.
struct DebrisDraw {
    ObjectPart body{};
    FixedPoint origin{};  ///< its place in the world
    uint8_t team{};       ///< the team colour it wears
    uint8_t colour_set{}; ///< as MeshDraw::colour_set
};

/// Points of a shatter fragment: a slab of six faces.
inline constexpr std::size_t fragment_points = 8;
/// The corners of its six faces, as positions in FragmentDraw::points: the
/// face it broke from, the four sides and the reversed copy behind it.
inline constexpr std::array<std::array<uint16_t, 4>, 6> fragment_faces{
    {{0, 1, 2, 3}, {2, 1, 6, 5}, {0, 3, 4, 7}, {1, 0, 7, 6}, {3, 2, 5, 4}, {4, 5, 6, 7}}
};

/// A shatter fragment: a slab broken from a face of a unit, every side of it
/// covered as that face was.
struct FragmentDraw {
    std::array<FixedPoint, fragment_points> points{};
    MeshFace face{};
    Turn spin{};
    FixedPoint position{}; ///< counted from the camera
    uint8_t team{};        ///< the team colour it wears
    uint8_t colour_set{};  ///< as MeshDraw::colour_set
};

/// A rectangle of the frame's pixels: the columns from `left` up to `right`
/// and the rows from `top` up to `bottom`.
struct FrameArea {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

/// The part of the map a frame shows, and where its draws may lie.
struct View {
    int32_t camera_x{}; ///< the map pixel under the frame's top-left corner
    int32_t camera_y{};
    /// How far into its map pixel the frame's first column starts, in 16.16
    /// parts of the scene's step, which the pictures are laid on the ground
    /// with; and its first row.
    uint32_t phase_x{};
    uint32_t phase_y{};
    float scale{1.0F}; ///< frame pixels per map pixel
    int32_t width{};   ///< the frame's pixels across
    int32_t height{};  ///< and down
    FrameArea clip{};  ///< the pixels that show the world, which every draw keeps to
    /// The pixels that show the map rather than the black past its edges,
    /// which the draws marked `on_map` or `ends_with_map` keep to.
    FrameArea shown_map{
        std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::max(),
        std::numeric_limits<int32_t>::max()
    };
    int32_t sea_level{}; ///< the height of the sea, map pixels
};

/// How far past its camera's map pixel a view drawn between map pixels lies,
/// in map pixels. A view with no offset is drawn on the camera's map pixel.
struct ViewOffset {
    double x = 0.0; ///< map pixels past the camera's column, from 0 to 1
    double y = 0.0; ///< map pixels past the camera's row, from 0 to 1
};

/// Map pixels along a side of a fog tile.
inline constexpr int32_t fog_tile_pixels = 32;

// Bits of a fog tile's corners (FogTile).
inline constexpr uint8_t fog_corner_top_left = 0x01;
inline constexpr uint8_t fog_corner_top_right = 0x02;
inline constexpr uint8_t fog_corner_bottom_left = 0x04;
inline constexpr uint8_t fog_corner_bottom_right = 0x08;
inline constexpr uint8_t fog_mask_full = 0x0f; ///< every corner

/// One tile of the fog, by which of its corners it hides: fog_corner_* bits.
struct FogTile {
    uint8_t unmapped{}; ///< the corners the viewer never saw, black
    uint8_t unseen{};   ///< the corners out of sight now, greyed
};

/// Map pixels along a side of a FogShape: a tile's, and one past its right
/// and bottom edges. Some of the game's shapes hide a few pixels there,
/// which lie on the next tile.
inline constexpr int32_t fog_shape_pixels = fog_tile_pixels + 1;

/// The shape a game cuts a partly hidden tile to, a row of its map pixels
/// after another, fog_shape_pixels to a row.
struct FogShape {
    std::array<uint8_t, fog_shape_pixels * fog_shape_pixels> index{};  ///< palette indices
    std::array<uint8_t, fog_shape_pixels * fog_shape_pixels> opaque{}; ///< 0 where it hides nothing
};

/// The two banks of shapes: the ground never seen, and the ground out of sight.
enum class FogBank : uint8_t { black, gray };
/// Variants of each shape in a bank, chosen per tile.
inline constexpr int32_t fog_shape_variants = 4;
/// Shapes in a bank: a variant after another, each with every corner mask
/// from 1 to 14.
inline constexpr std::size_t fog_shapes_per_bank =
    static_cast<std::size_t>(fog_shape_variants) * (fog_mask_full - 1);

/// Returns where a shape lies among both banks' (FogDraw::shapes).
///
/// @param bank the bank
/// @param variant 0 to fog_shape_variants - 1
/// @param mask the tile's hidden corners, 1 to 14
/// @return the position; the arguments are not checked
[[nodiscard]] constexpr std::size_t
fog_shape_index(FogBank bank, int32_t variant, uint8_t mask) noexcept {
    return static_cast<std::size_t>(bank) * fog_shapes_per_bank +
           static_cast<std::size_t>(variant) * (fog_mask_full - 1) + (mask - 1U);
}

/// The fog of war over a frame: a grid of tiles half a sight cell off the
/// sight grid, so that a tile's corners lie at the middles of four cells.
struct FogDraw {
    int32_t width{}; ///< tiles across
    int32_t height{};
    /// The sight cell in whose middle the first tile's top-left corner lies.
    int32_t first_cell_x{};
    int32_t first_cell_z{};
    /// Where the first tile lies from the camera, map pixels: -31 to 0, less
    /// where tiles past the view are kept, or up to 31 where it is stretched to
    /// reach the edge (wide_left, wide_top).
    int32_t offset_x{};
    int32_t offset_z{};
    /// Which variant of its shape a tile takes: its row, its column and this,
    /// added, modulo the variants.
    int32_t variant_phase{};
    /// The first column's tiles reach a tile further left, stretched, so that
    /// the map's edge has fog on it; and the first row's a tile further up.
    bool wide_left{};
    bool wide_top{};
    int32_t camera_x{}; ///< the map pixel the grid was built for
    int32_t camera_y{};
    std::span<const FogTile> tiles{}; ///< a row after another; empty for a frame without fog
    /// The shapes of the tiles hidden in part: the black ones' and then the
    /// greyed ones', each variant after another, each with a shape for every
    /// corner mask from 1 to 14. Empty where such a tile fades across instead.
    std::span<const FogShape> shapes{};
    bool dithered{}; ///< every other pixel out of sight is cleared, and none greyed

    /// Returns the tile at a column and row.
    ///
    /// @param column 0 to width - 1
    /// @param row 0 to height - 1
    /// @return the tile; the position is not checked
    [[nodiscard]] const FogTile& at(int32_t column, int32_t row) const noexcept {
        return tiles
            [static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
             static_cast<std::size_t>(column)];
    }
};

/// One point of a ring or a bolt, in frame pixels and in the world.
struct PathPoint {
    FramePoint place{};
    FixedPoint world{};
};

/// A ring drawn as line pairs from Frame::path_points, `count` points from
/// `first`, two points to a line. Both ends of a pair being the same point
/// draws that one pixel.
struct RingDraw {
    uint32_t first{};
    uint32_t count{};
    Rgb color{};
    bool marked{}; ///< as SquareDraw::marked
};

/// A bolt drawn as a polyline of Frame::path_points, `count` points from
/// `first`. Each step is five lines: the inner colour, then one pixel to
/// either side in the middle colour, then two pixels to either side in the
/// outer colour, on the axis the step is steeper along.
struct BoltDraw {
    uint32_t first{};
    uint32_t count{};
    Rgb inner{};
    Rgb middle{};
    Rgb outer{};
    bool marked{}; ///< as SquareDraw::marked
};

/// How the texels of a packed picture hold their colours.
enum class PackedFormat : uint8_t {
    /// Alpha in the highest nibble, then red, green and blue. Each nibble is
    /// the high nibble of its channel.
    argb4444,
    /// Alpha in the highest bit, then red, green and blue of 5 bits each. A
    /// texel of 0 is left out.
    argb1555,
};

/// A picture of 16-bit texels (`format`). `additive` adds the picture to what
/// is under it; otherwise the picture blends by its alpha.
struct PackedPicture {
    const uint16_t* pixels{};
    int32_t width{};
    int32_t height{};
    int32_t origin_x{};
    int32_t origin_y{};
    bool additive{};
    PackedFormat format{};
};

/// A packed picture stretched along a segment. The picture's height, halved,
/// is how far the quad reaches to either side of the segment.
struct BeamDraw {
    FramePoint from{};
    FramePoint to{};
    FixedPoint world_from{};
    FixedPoint world_to{};
    const PackedPicture* picture{};
};

/// The battlefield's draws of one frame.
///
/// Whatever a draw points at stays valid and unchanged until the planner
/// clears the frame.
struct Frame {
    View view{};
    std::vector<Draw> draws; ///< in the order they draw, the last over the others
    /// How many of the draws, from the first, come before the ground pass:
    /// the effects and features lying on the ground, such as the metal
    /// patches, which draw before any unit or standing feature, so that every
    /// unit's shadow falls over them. A frame that does not mark it leaves it
    /// at 0: every draw comes after those shadows.
    std::size_t ground_pass_start{};
    /// How many of the draws, from the first, lie under the fog. The others
    /// draw over it. A frame that does not mark it has every draw under it.
    std::size_t fog_start{std::numeric_limits<std::size_t>::max()};
    /// How dark the frame's shadows are drawn, from 0 for none to
    /// shadow_full_level.
    uint32_t shadow_level{shadow_full_level};
    FlashStrength flash_strength{FlashStrength::full};
    /// The map the view shows, in map pixels across and down from its
    /// top-left corner, where the draws marked `on_map` are cut off.
    int32_t shown_map_width{};
    int32_t shown_map_height{};
    /// Pixels across and down a line (DrawKind::line) is drawn thick, so that
    /// it stays visible once the frame is reduced to the screen.
    int32_t line_thickness{1};
    /// The picture a shot's shadow is darkened by (ProjectileDraw::shadow);
    /// null where shots cast none.
    const oa::formats::gaf::RenderedFrame* projectile_shadow{};
    FogDraw fog{}; ///< drawn over the frame's draws, or the first of them (fog_start)
    std::vector<SquareDraw> squares;
    std::vector<SpriteDraw> sprites;
    std::vector<LineDraw> lines;
    /// The squares' places in the world. They have no entry in `draws`.
    std::vector<ParticleDraw> spatial_particles;
    /// Units shown as dots. They have no entry in `draws`.
    std::vector<MarkerDraw> unit_markers;
    std::vector<MeshDraw> meshes;
    std::vector<MeshPiece> mesh_pieces; ///< the pieces of `meshes` and of what they carry
    std::vector<ProjectileDraw> projectiles;
    std::vector<DebrisDraw> debris;
    std::vector<FragmentDraw> fragments;
    std::vector<FramePoint> lenses; ///< the centres of the projectiles' lenses, frame pixels
    /// Points of the frame's rings and bolts, in the order those draws name.
    std::vector<PathPoint> path_points;
    std::vector<RingDraw> rings;
    std::vector<BoltDraw> bolts;
    std::vector<BeamDraw> beams;
};

/// Returns the pieces of one of a frame's models.
///
/// @param frame the frame
/// @param mesh one of its meshes, or one it carries
/// @return the pieces, in the game's own order
[[nodiscard]] inline std::span<const MeshPiece>
pieces_of(const Frame& frame, const MeshDraw& mesh) noexcept {
    return std::span(frame.mesh_pieces).subspan(mesh.first_piece, mesh.piece_count);
}

/// Tells whether a list's frame draws any shadow.
///
/// @param list the list
/// @return false at shadow level 0
[[nodiscard]] inline bool shadows_drawn(const Frame& list) noexcept {
    return list.shadow_level != 0;
}

/// Tells whether a draw of a list comes before the list's ground pass
/// (Frame::ground_pass_start).
///
/// @param list the list
/// @param draw one of list.draws; a draw held anywhere else is taken as one
///             of the ground pass's or after it
/// @return true for one of the list's first ground_pass_start draws
[[nodiscard]] inline bool before_ground_pass(const Frame& list, const Draw& draw) noexcept {
    const std::less<const Draw*> earlier;
    const Draw* first = list.draws.data();
    const Draw* end = first + std::min(list.ground_pass_start, list.draws.size());
    return !earlier(&draw, first) && earlier(&draw, end);
}

} // namespace oa::present::scene
