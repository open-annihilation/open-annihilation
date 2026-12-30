// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A battle as photo mode shows it: the battlefield alone over the whole
// picture, its clock held, played tick by tick or left to run, and pictures of
// it at any size. Nothing here changes the battle's course: a tick is the tick
// the battle would have played, and the view is the player's own.
#pragma once

#include "runtime_camera.hpp"

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/ui/engine_settings.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

struct BattleShown;
struct LiveBattle;

namespace match_calls {

/// A piece of a turned photo past the card's size, in the photo's pixels.
struct PhotoPiece {
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
    bool follows{}; ///< another piece of the same photo was drawn just before
};

/// What photo mode does with a battle while it is open, and what it puts back.
struct PhotoScene {
    /// Remembers what photo mode replaces.
    PhotoScene();
    PhotoScene(const PhotoScene&) = delete;
    PhotoScene& operator=(const PhotoScene&) = delete;
    /// Puts that back.
    ~PhotoScene();

    // -- What the visit asks of the next frame
    bool selection{};                      ///< rings round the selected units
    bool health_bars{};                    ///< bars over the units
    bool held{};                           ///< the battle plays only `ticks`
    uint32_t ticks{};                      ///< ticks to play in the next frame while held
    bool covered{};                        ///< a kept picture shows, so none is drawn
    std::array<float, 2> zoom_range{1, 1}; ///< farthest out and closest in
    uint64_t now_ns{};                     ///< the frame's time, for the view's easing
    int32_t pan_x{};                       ///< the pan keys held: -1 left, 1 right
    int32_t pan_z{};                       ///< -1 up, 1 down
    uint16_t followed{};                   ///< the slot of the unit in the middle, or 0
    /// The shutter holds a moment between the tick before and this tick.
    bool shutter{};
    /// 0 is the tick before. 0x10000, a whole tick, is this tick.
    uint32_t between{0x10000};
    /// What the turned view draws of the panel's depth page: the blur of depth
    /// of field, in the picture's pixels, and the haze, 0 to 100.
    int32_t blur{};
    int32_t haze{};
    /// A recording jump is putting the framed place back.
    bool guard_camera{};
    CameraStand guard{};

    // -- What entering replaced
    CameraStand play{};
    int32_t view_target_x{};
    int32_t view_target_y{};
    oa_ref32 focus_unit{};
    oa_ref32 focus_object{};
    int16_t view_hold{};
    int32_t first_message{}; ///< where the next message of the battle went

    // -- The last picture, shown again while nothing of it changes
    struct Seen {
        CameraStand stand{};
        oa::ui::engine_settings::Renderer drawn{};
        uint32_t tick{};
        uint32_t supersample{};
        bool selection{};
        bool health_bars{};
        uint32_t between{0x10000}; ///< the shutter's fraction, so a new eighth is drawn
        int32_t blur{};
        int32_t haze{};
        /// The ground kept sharp, where the turned view blurs or hazes.
        std::optional<std::array<float, 3>> focus{};
    };

    /// The ground under the middle of the last turned picture, in map pixels:
    /// across, up and down.
    std::optional<std::array<float, 3>> focus{};
    /// The piece of a larger turned photo that is drawn now.
    std::optional<PhotoPiece> piece{};

    std::optional<Seen> seen{};
    std::optional<present::surface::Frame> canvas{}; ///< the frame the battle draws on
    std::optional<present::surface::Frame> frame{};  ///< the part of it that is shown
    std::unique_ptr<BattleShown> shown{};            ///< how that was drawn
    uint32_t pictures{};                             ///< pictures drawn since photo mode opened
    bool was_held{};                                 ///< the frame before held the clock
};

} // namespace match_calls

/// Tells whether photo mode can open: a battle on screen with no result, menu,
/// box or typed line over it.
[[nodiscard]] bool battle_photo_opens(const LiveBattle& battle);

/// Tells whether photo mode can stay open: no result and no box has come up.
[[nodiscard]] bool battle_photo_stays(const LiveBattle& battle);

/// Shows the battlefield alone from where the view stands. The view follows
/// nothing until photo mode closes.
///
/// @param[in,out] battle a battle battle_photo_opens answers for
/// @param held the battle's clock is held
void open_battle_photo(LiveBattle& battle, bool held);

/// Puts back the interface, the view and what it followed. The battle goes on
/// from the tick it is at.
void close_battle_photo(LiveBattle& battle);

/// @return photo mode's hold on the battle, or null outside it
[[nodiscard]] match_calls::PhotoScene* battle_photo(LiveBattle& battle);

/// @return the battle's view, which photo mode moves
[[nodiscard]] match_calls::MatchCamera& battle_photo_camera(LiveBattle& battle);

/// Keeps the view on the next selected unit after the one it follows.
///
/// @param[in,out] battle a battle in photo mode
/// @param backward whether to take the one before instead
/// @return false with nothing selected, and the view then follows nothing
bool follow_photo_unit(LiveBattle& battle, bool backward);

/// Centres the view on the unit selected, or on the player's monarch, and
/// selects nothing.
void centre_battle_photo(LiveBattle& battle);

/// A picture to make of the battlefield.
struct PhotoShot {
    int32_t width{};  ///< its pixels across
    int32_t height{}; ///< and down
    float zoom{1};    ///< its pixels to a map pixel
    /// The map pixel at its top left, seen from above; nothing for the view as
    /// it stands, turned or not.
    std::optional<std::array<int32_t, 2>> corner{};
    /// The part of it to draw, where the view is turned and the card cannot
    /// draw it at once; nothing for all of it. The pieces of a turned photo
    /// share its camera, so they meet on the screen and not on the map.
    std::optional<match_calls::PhotoPiece> piece{};
    int32_t blur{}; ///< depth of field's blur, in its own pixels
};

/// Draws a picture of the battlefield with the renderer in use. The player's
/// view is drawn anew on the next frame.
///
/// @param[in,out] battle a battle in photo mode
/// @param shot the picture
/// @param[out] rgb three bytes a pixel, row by row
/// @return false when it could not be drawn
bool draw_battle_photo(LiveBattle& battle, const PhotoShot& shot, std::vector<uint8_t>& rgb);

/// Reads what photo mode shows, in the card's own colours where it drew them.
///
/// @param[out] rgb three bytes a pixel, row by row
/// @return false before the first picture, or once the card's is gone
bool read_battle_photo(LiveBattle& battle, std::vector<uint8_t>& rgb);

/// Shows a picture in place of the battlefield.
///
/// @param[in,out] battle a battle in photo mode
/// @param rgb three bytes for each pixel of the frame
/// @param[in,out] frame the shell's frame
void show_battle_photo(
    LiveBattle& battle, const std::vector<uint8_t>& rgb, present::surface::Frame& frame
);

/// A player a photo records.
struct PhotoPlayer {
    std::string name{};
    std::string side{};
    int colour{};
    std::optional<int> team{}; ///< the allies' number, from 1; none for a player alone
};

/// What photo mode reads of a battle.
struct BattlePhotoFacts {
    uint32_t tick{};
    int speed{};
    std::string map{};
    std::vector<PhotoPlayer> players{};
    bool shared{};   ///< played with other machines, which its clock belongs to
    bool recorded{}; ///< a recording plays
    bool campaign{}; ///< a campaign's mission
    bool paused{};   ///< the battle's own pause holds it
    bool on_card{};  ///< the graphics card draws it
    bool turned{};   ///< the view is turned or tilted
    bool turns{};    ///< a turned view can be drawn
    int32_t width{}; ///< the battlefield on the screen
    int32_t height{};
    int32_t map_width{}; ///< the whole map
    int32_t map_height{};
    int32_t view_x{}; ///< the map pixel at the view's top left
    int32_t view_z{};
    float zoom{1};
    float zoom_aim{1}; ///< the zoom it eases to
    std::array<float, 2> zoom_range{1, 1};
    std::array<float, 2> angles{}; ///< the view's turn and tilt, in degrees
    uint32_t supersample{1};       ///< the card's samples along each side of a pixel
    uint32_t chat_lines{};         ///< what players said since photo mode opened
    uint32_t last_tick{};          ///< a recording's last tick, or 0
    bool keeps_depth{};            ///< the turned view's card can blur and haze by distance
    int32_t card_blur{};           ///< the blur the last turned picture was drawn with, in pixels
    int32_t card_haze{};           ///< and its haze, 0 to 100
};

/// @param[in] battle a battle in photo mode
[[nodiscard]] BattlePhotoFacts read_battle_photo_facts(const LiveBattle& battle);

/// The ground's height at a map pixel, between its cells' heights; below 0 off
/// the map.
[[nodiscard]] int32_t photo_ground_height(const LiveBattle& battle, int32_t x, int32_t z);

/// Tells whether the ground at a map pixel is black: this player never saw it.
[[nodiscard]] bool photo_ground_black(const LiveBattle& battle, int32_t x, int32_t z);

/// Tells the player something in the battle's own message list, which no other
/// machine sees.
void tell_battle_player(LiveBattle& battle, const std::string& line);

/// Plays and draws one frame of a battle in photo mode.
///
/// @param[in,out] battle a battle whose renderer has been chosen for the frame
/// @param drawn that renderer
/// @param fixed the run plays one tick a frame
/// @param[out] frame the shell's frame
/// @return why the battle stopped, or empty
std::string step_battle_photo(
    LiveBattle& battle,
    oa::ui::engine_settings::Renderer drawn,
    bool fixed,
    present::surface::Frame& frame
);

} // namespace oa::kingdoms::app
