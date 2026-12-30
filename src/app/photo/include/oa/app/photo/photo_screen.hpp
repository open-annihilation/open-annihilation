// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Photo mode's screen on the Open Annihilation layer, for every game: the
// chips, the folding sections and the key line beside the battlefield. The
// game answers what the match is doing and carries out what the panel asks
// through a PhotoHost.
#pragma once

#include "oa/app/photo/photo_visit.hpp"
#include "oa/app/photo/photo_writer.hpp"
#include "oa/present/photo/photo_poster.hpp"
#include "oa/present/photo/photo_sizes.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/oa_layer.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The photo screen's name on the Open Annihilation layer.
inline constexpr std::string_view kPhotoScreen = "photo-mode";

/// The name of the question asked over photo mode when the run is to end, to
/// the layer and to automation.
inline constexpr std::string_view kPhotoCloseQuestion = "photo-close";

/// Whose clock a visit's match plays by.
enum class PhotoClock : uint8_t {
    own,    ///< a match on this machine
    replay, ///< a recording
    shared, ///< a match shared with other players, or a watched one
};

/// What the match says as the panel is filled.
struct PhotoPanelFacts {
    uint64_t now_ns{};                      ///< the frame clock
    PhotoClock clock{PhotoClock::own};      ///< whose clock it plays by
    bool frozen{};                          ///< the clock is held
    int32_t slow_speed{};                   ///< 1 to 9 while it plays slowly, or 0
    bool halves_replay{true};               ///< a slow recording plays at half speed
    bool picture_held{};                    ///< a copied picture shows, and its camera with it
    int32_t shutter_eighth{8};              ///< the moment between two ticks that shows
    uint32_t tick{};                        ///< the match's tick
    uint32_t replay_tick{};                 ///< the recording's tick
    uint32_t replay_length{};               ///< its last tick, or 0 while unknown
    std::string alert{};                    ///< the latest attack since photo mode opened
    uint32_t chat_lines{};                  ///< the chat lines since then
    std::array<float, 2> zoom_limits{1, 1}; ///< farthest out and closest in
    float zoom_aim{1.0F};                   ///< the zoom the view is easing to
    std::string zoom_reason{};              ///< why it goes no farther out, or empty
    std::array<float, 2> angles{};          ///< the view's turn and tilt, in degrees
    std::string turn_reason{};              ///< why it does not turn, or empty
    bool turned{};                          ///< the turned view draws
    bool keeps_depth{};                     ///< and its card keeps the depth
    bool look_shown{};                      ///< a look is painted on the preview
    bool on_card{};                         ///< the preview is drawn on the card
    bool offers_between{true};              ///< the game draws moments between two ticks
    bool offers_depth_of_field{true};       ///< the game can draw a depth of field
    std::string map{};                      ///< the map a photo is named after
    std::filesystem::path folder{};         ///< where photos go
    const PhotoWriter* writer{};            ///< the photos not yet written, or null
    bool copies{};                          ///< a saved photo is copied
    bool names_players{};                   ///< a photo names the players
    bool touch{};                           ///< the touch layout
    float pixels_per_point{1.0F};           ///< window pixels a point takes, for a finger's row
    bool pad_used{};                        ///< a gamepad has been used
    const oa::ui::kit::Fonts* fonts{};      ///< the layer's fonts, or null
};

/// What the next photo can be.
struct PhotoChoices {
    oa::present::photo::Plan sizes{};        ///< the sizes and the smooth steps
    oa::present::photo::PosterPlan poster{}; ///< the posters
};

/// The game photo mode is open in.
class PhotoHost {
  public:

    PhotoHost() = default;
    PhotoHost(const PhotoHost&) = delete;
    PhotoHost& operator=(const PhotoHost&) = delete;
    virtual ~PhotoHost() = default;

    /// @return the visit, or null once photo mode has been left
    [[nodiscard]] virtual PhotoVisit* photo_visit() = 0;

    /// Reads the match for one layout of the panel.
    [[nodiscard]] virtual PhotoPanelFacts photo_facts() = 0;

    /// Returns what the next photo can be, the visit's own choices first
    /// brought to one that is offered.
    [[nodiscard]] virtual PhotoChoices photo_choices() = 0;

    /// @return the marked area on the window, or nothing while none is marked
    [[nodiscard]] virtual std::optional<std::array<int32_t, 4>> photo_mark_window() = 0;

    /// Returns the key a command is bound to, or empty.
    ///
    /// @param action the command's id
    [[nodiscard]] virtual std::string photo_chord(std::string_view action) = 0;

    /// Leaves photo mode.
    virtual void photo_leave() = 0;
    /// Eases the zoom about the middle.
    virtual void photo_zoom_to(float zoom) = 0;
    /// Straightens the view.
    virtual void photo_classic_view() = 0;
    /// Follows the next unit.
    virtual void photo_follow_unit() = 0;
    /// Turns the view.
    virtual void photo_turn_by(float degrees) = 0;
    /// Tilts it.
    virtual void photo_tilt_by(float degrees) = 0;
    /// Plays at the match's own speed.
    virtual void photo_set_running() = 0;
    /// Plays at a slow speed, 1 to 9.
    virtual void photo_set_slow(int32_t speed) = 0;
    /// Holds the clock.
    virtual void photo_set_frozen() = 0;
    /// Holds a shared match's picture, or lets go.
    virtual void photo_toggle_held_picture() = 0;
    /// Plays one tick.
    virtual void photo_step_tick() = 0;
    /// Sets the moment between two ticks.
    virtual void photo_set_between(int32_t eighths) = 0;
    /// Sets whether a saved photo is copied.
    virtual void photo_set_copy(bool copies) = 0;
    /// Sets whether a photo names the players.
    virtual void photo_set_names(bool names) = 0;
    /// Takes a photo.
    virtual void photo_take() = 0;
    /// Copies the last photo again.
    virtual void photo_copy_last() = 0;
    /// Sets the next photo's size.
    virtual void photo_set_size(int factor) = 0;
    /// Sets its smooth edges.
    virtual void photo_set_smooth(int factor) = 0;
    /// Chooses a poster, or the view's picture.
    virtual void photo_choose_poster(bool on) = 0;
    /// Chooses a poster's area.
    virtual void photo_choose_poster_extent(int extent) = 0;
};

/// Makes photo mode's screen.
///
/// @param host the game, which the screen keeps while it is open
[[nodiscard]] std::unique_ptr<oa::ui::oa_layer::LayerScreen>
make_photo_screen(std::unique_ptr<PhotoHost> host);

/// Shows the guide after the one shown.
void cycle_photo_guide(PhotoVisit& visit) noexcept;

/// Starts the notice of a photo.
///
/// @param[in,out] visit the visit
/// @param name the file's name, or why it was not written
/// @param copied the photo was copied to the clipboard
void show_photo_notice(PhotoVisit& visit, std::string name, bool copied);

/// Keeps a small copy of a photo for its notice.
///
/// @param[in,out] visit the visit
/// @param rgb the photo, three bytes a pixel, row by row
/// @param width its width
/// @param height its height
void keep_photo_thumbnail(
    PhotoVisit& visit, const std::vector<uint8_t>& rgb, uint32_t width, uint32_t height
);

/// Drops that copy.
void drop_photo_thumbnail(PhotoVisit& visit) noexcept;

/// The question over photo mode when the run is to end: Yes, marked, or No.
///
/// @param asked the match's own question
[[nodiscard]] oa::ui::kit::Question photo_close_question(std::string asked);

} // namespace oa::app
