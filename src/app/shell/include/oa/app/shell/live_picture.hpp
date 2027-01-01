// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The turned picture of a battle, for a game that opens a window of its own:
// the table by which it has its frame drawn as a scene in space, and asks
// what it drew. The game brings the frame, its rules and its camera.
#pragma once

#include "oa/present/live_camera.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

struct SDL_Renderer;
struct SDL_Texture;

namespace oa::present {
struct GameRenderProfile;

namespace scene {
struct Frame;
struct TerrainSource;
} // namespace scene

namespace shader_packs {
struct TypeSource;
}
} // namespace oa::present

namespace oa::app {

class RendererHost;

/// Where a battle's camera is, for a picture not yet drawn.
struct LivePlace {
    const oa::present::scene::TerrainSource* terrain{}; ///< the map. Required
    renderer_live_camera::State pose{};
    std::array<double, 2> corner{}; ///< map pixels of the unturned view's top-left corner
    float zoom{1};                  ///< picture pixels to a map pixel
    int32_t width{};                ///< the picture's size
    int32_t height{};
    bool pivot_held{};    ///< the picture before turned about `pivot_height`
    float pivot_height{}; ///< that height, which a held turn keeps
};

/// The geometry one picture is drawn through.
struct LiveCamera {
    renderer_live_camera::View view{};
    renderer_live_camera::Matrix projection{};
    /// The part of the map the picture reaches, as the unturned view paints
    /// it: left, top, right and bottom in map pixels.
    std::array<int32_t, 4> crop{};
};

/// What the player sees of the map, in cells of 32 map pixels.
struct LiveSight {
    std::span<const uint16_t> coverage{};    ///< above 0 where a cell is in sight now
    std::span<const uint16_t> player_bits{}; ///< the players who have seen each cell
    int32_t width{};                         ///< cells across
    int32_t height{};
    uint16_t mapped_bits{}; ///< the bits of player_bits that count for the player
    bool line_of_sight{};   ///< ground out of sight is shaded
    bool mapping{};         ///< ground never seen is black
};

/// One stir of the sea, in map pixels, at a simulation tick. `kind` is 0 for
/// a gun, 1 for a hit and 2 for a shot that lands in the water.
struct LiveStir {
    float x{};
    float z{};
    uint32_t birth{}; ///< the tick it began
    float strength{1};
    uint8_t kind{2};
};

/// The water a picture is asked to draw. Every strength at 0 draws the
/// picture the game draws with no water asked for.
struct LiveWater {
    float ripples{};       ///< Water ripples, the slider's percent over 100
    float coastal_waves{}; ///< Coastal waves
    float shimmer{};       ///< Underwater shimmer
    float reflections{};   ///< Naval reflections
    bool lava{};           ///< a lava sea shows none of the four
    bool swallows_shots{}; ///< shots leave no rings on a sea that swallows them
    /// The match's parsed map, sampled for the sea's colours. Null takes the
    /// depth of the sea alone.
    const void* map{};
    /// 256 colours of red, green and blue. Empty leaves the colours unknown.
    std::span<const uint8_t> palette{};
    std::span<const LiveStir> stirs{}; ///< empty where none were collected
};

/// What photo mode asks of a turned picture. All zero asks for nothing.
struct LivePhoto {
    /// The widest blur depth of field draws, in the picture's pixels. 0 keeps
    /// the picture sharp, and so does a picture with no `focus`.
    int32_t blur{};
    int32_t haze{}; ///< how far the far end fades into the air, 0 to 100
    /// The ground that stays sharp, in map pixels: across, up and down.
    std::optional<std::array<float, 3>> focus{};
    /// A picture past the card's size is drawn in pieces. This is where the
    /// piece starts in the whole picture, whose size follows. LiveView::camera
    /// is the whole picture's then, and LiveView::width and height the
    /// piece's. A whole of no size is a picture drawn at once.
    int32_t left{};
    int32_t top{};
    int32_t whole_width{};
    int32_t whole_height{};
    /// The piece follows another of the same picture, whose scene it draws,
    /// so that the detail does not change where they meet.
    bool follows{};
};

/// One picture asked for.
struct LiveView {
    const oa::present::scene::Frame* frame{};
    /// The game's rules, whose terrain is the map's.
    const oa::present::GameRenderProfile* profile{};
    /// A number that changes with the match, whose pictures are kept until it
    /// does. Above 0.
    uint64_t match{};
    LiveCamera camera{};
    float zoom{1};
    int32_t width{};
    int32_t height{};
    LiveSight sight{};
    uint32_t tick{}; ///< the simulation's time
    /// The match's unit types, which an installed graphics pack's unit
    /// shaders ask about; null draws every unit as the game does.
    const oa::present::shader_packs::TypeSource* types{};
    bool sun_shadows{true}; ///< the player has the map's sun cast shadows, where it has one
    /// The samples along each axis of a pixel the Enhanced anti-aliasing row
    /// asks the picture to be drawn with: 1 for none.
    uint32_t supersample{1};
    std::string_view name{}; ///< what a check's report calls the game
    /// Apply a bound graphics pack's whole-picture effect list to this
    /// picture. False leaves the bytes as drawn. Kingdoms sets it for the
    /// turned picture. Total Annihilation leaves it false: the usual Full
    /// picture and the turned picture each apply the bound list on their
    /// own bytes.
    bool pack_effects{false};
    /// An aircraft's shadow has a soft edge and lies on the water under it.
    /// False lays the silhouette the game draws, on the ground or the sea
    /// bed. Kingdoms leaves it false until New unit shadows is on. Total
    /// Annihilation's own full picture sets the scene apart from this view.
    bool new_unit_shadows{false};
    /// Coloured weapon lighting, in percent from 0 to 200. Zero draws none.
    /// Kingdoms leaves it zero until the row is raised. The colour is the
    /// effect picture the game draws for that shot, not a weapon's name.
    uint32_t weapon_lighting{};
    /// Heat distortion, in percent from 0 to 200. Zero draws none. Kingdoms
    /// leaves it zero until the row is raised. The shimmer sits on the effect
    /// picture the game draws for that shot.
    uint32_t heat_distortion{};
    /// Soften the fog across about a sight cell, the edge the turned picture
    /// draws. False leaves the hard cell edge. Kingdoms leaves it false
    /// (Classic) until Fog of war is Smooth. The usual view draws this edge
    /// when Smooth is chosen.
    bool smooth_fog{false};
    /// Pixels across at which a far unit is drawn as a marker. Zero keeps
    /// the model. Kingdoms leaves it zero until Zoomed out units is Dots
    /// and the view is farther out than After zoom.
    float unit_marker_pixels{};
    /// The colour of each owner's marker, by player. Empty, and an owner past
    /// its end, takes the middle shade of the team colour the unit wears.
    std::span<const std::array<uint8_t, 3>> marker_colours{};
    /// A far unit is drawn with a simpler body. False keeps the full body.
    /// Kingdoms leaves it false until Lighter far units is on.
    bool lighter_far_units{false};
    /// The water this picture asks for. All zero asks for none.
    LiveWater water{};
    LivePhoto photo{}; ///< what photo mode asks of it
    /// The pictures follow the camera a player moves. While it moves, and for
    /// a few pictures after, each draws the ground kept from the one before,
    /// drawn a little past the picture's edges, whose tiles may be a size
    /// smaller. False draws every picture's ground for its own camera.
    bool follows_player{};
};

/// Marker size for Zoomed out units, in pixels.
///
/// Dots, farther out than after_zoom, are the drawer's five-pixel marker.
/// Rendered, a zoom that is not positive, or a nearer zoom, keeps the model.
/// @param dots true when Zoomed out units is Dots
/// @param zoom screen pixels per map pixel
/// @param after_zoom the zoom farther out than which dots apply
/// @return 5, or 0 when the model stays
[[nodiscard]] inline float
far_unit_marker_pixels(bool dots, float zoom, float after_zoom) noexcept {
    if (!dots || !(zoom > 0.0F) || !(zoom < after_zoom))
        return 0.0F;
    return 5.0F;
}

/// A row that changes the picture drawn from above. Each is true when the
/// player has chosen a value other than the one that leaves that picture as
/// it is.
struct LiveRows {
    bool new_unit_shadows{}; ///< New unit shadows is on
    bool flash_below_full{}; ///< Explosion flash is Reduced or Off
    bool weapon_lighting{};  ///< Coloured weapon lighting is above 0%
    bool heat{};             ///< Heat distortion is above 0%
    bool smooth_fog{};       ///< Fog of war is Smooth
    bool far_markers{};      ///< a far unit is a marker at this zoom
    bool lighter_far{};      ///< Lighter far units is on
};

/// Whether the view from above has to be the live picture. The card scene
/// does not draw these rows. With every one left as Kingdoms starts it, the
/// card scene draws that view, unless a graphics pack's shader shades a unit.
///
/// @param rows the chosen rows
/// @return true when one of them changes the picture
[[nodiscard]] inline bool rows_need_live_picture(const LiveRows& rows) noexcept {
    return rows.new_unit_shadows || rows.flash_below_full || rows.weapon_lighting || rows.heat ||
           rows.smooth_fog || rows.far_markers || rows.lighter_far;
}

/// What a picture was drawn from.
struct LiveCounts {
    std::size_t ground{};   ///< triangles of ground
    uint32_t models{};      ///< units, map models and shots
    uint32_t sprites{};     ///< pictures
    uint32_t shadows{};     ///< shadows of models
    uint32_t particles{};   ///< points
    uint32_t lines{};       ///< lines
    std::size_t vertices{}; ///< corners of every triangle listed
    /// The samples along each axis of a pixel the picture was drawn with and
    /// reduced from; 1 for one drawn straight.
    uint32_t supersample{1};
    uint32_t shaded{}; ///< units an installed graphics pack's shader drew
    /// The times the pictures the match draws from have all been packed again
    /// since it began, each a pause.
    uint64_t repacks{};
    /// The processor drew it, in the order the scene lists its triangles, for
    /// a check on a machine without a graphics device.
    bool by_processor{};
    /// The picture stays on the card, which the window presents through, and
    /// `pixels` was not written: LivePictureHooks::texture gives it.
    bool on_card{};
    /// The card keeps the depth that LivePhoto's blur and haze need.
    bool keeps_depth{};
    int32_t photo_blur{}; ///< LivePhoto::blur where the card drew it, else 0
    int32_t photo_haze{}; ///< LivePhoto::haze where the card drew it, else 0
};

/// The frames a check of a camera that stops moves it for, and the frames it
/// then rests: more than the scene waits before it takes the camera for
/// settled.
inline constexpr int camera_stop_moves = 4;
inline constexpr int camera_stop_rests = 13;

/// Where such a check has the camera come to rest, or on its way there.
///
/// @param stop which of its stops, from 0
/// @param moves_left how many moves before it stops, fewer than
///     camera_stop_moves
/// @return the turn, from -180 to 180, and the tilt, in degrees: never the
///     view from above
[[nodiscard]] constexpr std::array<float, 2> camera_stop(int stop, int moves_left = 0) noexcept {
    constexpr std::array<float, 3> tilts{0.0F, -38.0F, 17.0F};
    constexpr int apart = 37;
    constexpr int step = 3;
    const int turn = ((stop + 1) * apart - moves_left * step) % 360;
    return {
        static_cast<float>(turn < 180 ? turn : turn - 360) + 0.5F,
        tilts[static_cast<std::size_t>(stop) % tilts.size()]
    };
}

/// Why no picture was drawn.
enum class LiveStop : uint8_t {
    none,        ///< one was
    unavailable, ///< the machine has no device that can
    room,        ///< the frame needs more than the renderer holds
    failed,      ///< a call failed
};

/// Draws the turned picture of a game's battle, and answers what lies under
/// its points. A null table: the game's view does not turn.
struct LivePictureHooks {
    void* context{};

    /// Tells whether the machine can draw the picture. The first time, it
    /// opens the device and holds it to the processor (Full3dCheck), which
    /// the host remembers from one run to the next.
    ///
    /// @param context LivePictureHooks::context
    /// @param host the window's renderer, whose device the picture shares, or
    ///     null for a run with no window
    bool (*ready)(void* context, RendererHost* host){};

    /// Works out the geometry of a picture.
    ///
    /// @param context LivePictureHooks::context
    /// @param place where the camera is
    /// @return the geometry, or nothing for a camera that shows none
    std::optional<LiveCamera> (*prepare)(void* context, const LivePlace& place){};

    /// Tells whether a shader of an installed graphics pack draws a unit of a
    /// frame, for a game that otherwise has the frame drawn without shaders.
    /// It compiles the shaders not tried yet. Only a graphics device runs
    /// one, so it is false while `ready` found none.
    ///
    /// @param context LivePictureHooks::context
    /// @param frame the frame
    /// @param types the match's unit types
    bool (*shades)(
        void* context,
        const oa::present::scene::Frame& frame,
        const oa::present::shader_packs::TypeSource& types
    ){};

    /// Draws a picture. The picks after it answer for it.
    ///
    /// @param context LivePictureHooks::context
    /// @param view the frame and the camera
    /// @param[out] pixels one opaque XRGB pixel for each of the picture's,
    ///     untouched where LiveCounts::on_card says it stays on the card
    /// @param[out] counts what it was drawn from
    /// @param[out] error why it was not drawn
    /// @return LiveStop::none once `pixels` or the card holds it
    LiveStop (*draw)(
        void* context,
        const LiveView& view,
        std::span<uint32_t> pixels,
        LiveCounts& counts,
        std::string& error
    ){};

    /// Gives the last picture, left on the card, to the window's renderer,
    /// with nothing read back or sent.
    ///
    /// @param context LivePictureHooks::context
    /// @param renderer the window's renderer
    /// @param[out] error why it cannot draw it
    /// @return the renderer's texture of it, good until the next picture or
    ///     drop_texture; null where the renderer cannot draw it
    SDL_Texture* (*texture)(void* context, SDL_Renderer* renderer, std::string& error){};

    /// Reads back the last picture, left on the card, where `texture` could
    /// not give it.
    ///
    /// @param context LivePictureHooks::context
    /// @param[out] pixels one opaque XRGB pixel for each of the picture's
    /// @param[out] error the call that failed
    /// @return true once `pixels` holds it
    bool (*read_back)(void* context, std::span<uint32_t> pixels, std::string& error){};

    /// Lets go of what `texture` made. A window calls it before it makes its
    /// renderer again on a device that stays.
    ///
    /// @param context LivePictureHooks::context
    void (*drop_texture)(void* context){};

    /// Finds the ground the last picture shows at one of its points.
    ///
    /// @param context LivePictureHooks::context
    /// @param x column, from the picture's left
    /// @param y row, from its top
    /// @return x, height and z in 16.16 map pixels, or nothing off the ground
    ///     and before a picture was drawn
    std::optional<std::array<int32_t, 3>> (*ground_hit)(void* context, float x, float y){};

    /// Tells the transform of the picture ground_hit answers for.
    ///
    /// @param context LivePictureHooks::context
    /// @return its projection, or nothing before a picture was drawn
    std::optional<renderer_live_camera::Matrix> (*ground_projection)(void* context){};

    /// Forgets the last picture and the match's pictures, at a match's end.
    ///
    /// @param context LivePictureHooks::context
    void (*forget)(void* context){};

    /// Lets go of everything made on the device of the host `ready` was given. A window
    /// calls it before its renderer goes, and the device with it.
    ///
    /// @param context LivePictureHooks::context
    void (*release)(void* context){};
};

} // namespace oa::app
