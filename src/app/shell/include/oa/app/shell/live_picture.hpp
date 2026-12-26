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
};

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
