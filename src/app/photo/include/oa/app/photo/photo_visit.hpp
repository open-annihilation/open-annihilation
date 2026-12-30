// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What one visit to photo mode holds, in every game: the clock it plays the
// match by, a picture it holds, the panel's folds, the next photo's size and
// look, and the notice of the last one. A game keeps what else it replaced
// and puts back beside it.
#pragma once

#include "oa/present/photo/photo_file_name.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace oa::app {

/// One visit to photo mode. Nothing here is written into the match.
struct PhotoVisit {
    bool show_selection{};   ///< selection boxes over the bare battlefield
    bool show_health_bars{}; ///< health bars over the bare battlefield

    /// How photo mode is playing a match on this machine. A shared match
    /// stays running: its commands are refused, and a held picture is separate.
    enum class Time : uint8_t {
        running, ///< the match's own clock
        frozen,  ///< the clock is held, as the game menu holds a local match
        slow,    ///< the clock is held and ticks are granted at a slow rate
    };
    Time time{Time::running};
    int32_t slow_speed{};        ///< 1..9 while slow; 0 otherwise
    uint64_t slow_interval_ns{}; ///< one granted tick, on the frame clock
    uint64_t slow_origin_ns{};   ///< the frame clock's time when the slow pace started
    uint64_t slow_granted{};     ///< ticks granted since slow_origin_ns
    bool shutter{};              ///< an eighth between ticks replaces the fraction
    int32_t shutter_eighth{};    ///< 0 the tick before, 8 the frozen tick
    bool drawn_since_enter{};    ///< a photo-mode frame has been drawn this visit
    bool capture_waiting{};      ///< a photo was asked for before that frame
    /// The second photos are named with, in place of the clock's. Only the
    /// checks set it, so two photos share a name however long each takes.
    std::optional<oa::present::photo::LocalMoment> name_moment{};
    bool dragging{};   ///< a photo pan drag is down
    bool drag_moved{}; ///< that drag has passed the click slop
    float drag_x{};    ///< where that drag last was
    float drag_y{};
    bool picture_held{};             ///< a shared match shows the copied battlefield
    uint32_t held_width{};           ///< the copy's width
    uint32_t held_height{};          ///< the copy's height
    std::vector<uint8_t> held_rgb{}; ///< the copy, row by row, three bytes a pixel

    /// The match's tick and speed when the picture was held. A photo of that
    /// picture records this moment.
    uint32_t held_tick{};
    uint16_t held_speed{};

    /// The recording's digest for this visit, so a second photo does not read the file again.
    std::string replay_digest_hex{};
    std::string replay_digest_path{};

    /// The panel beside the battlefield. Hiding it leaves the hint.
    bool panel_shown{true};
    bool section_camera{true};
    bool section_time{true};
    bool section_look{true};
    bool section_capture{true};
    /// The size chosen for the next photo: 1 is Screen, then 2, 3 and 4
    /// times the battlefield. Kept for this visit. Not a preference.
    int size_factor{1};
    /// Smooth edges for the next photo: 1 is off, then 2 and 4. The draw is
    /// this many times the picture, then box-reduced. Kept for this visit.
    int smooth_factor{1};
    /// The next photo is a poster: the view, a marked area, or the whole
    /// map, at one map pixel a picture pixel. The size factor is kept, and
    /// comes back when the poster is turned off. Not a preference.
    bool poster{false};
    /// Which area, as photo::PosterExtent: 0 the view, 1 marked, 2 the map.
    uint8_t poster_extent{0};
    /// The marked area, in map pixels. Empty is read as the view.
    int32_t poster_mark_x{0};
    int32_t poster_mark_z{0};
    int32_t poster_mark_w{0};
    int32_t poster_mark_h{0};
    /// A drag is marking that area, rather than panning the view.
    bool poster_marking{false};
    /// The pointer has moved past a click, so the drag replaces the mark.
    bool poster_mark_moved{false};
    float poster_press_x{0};
    float poster_press_y{0};
    /// The mark a click, with no drag, puts back.
    int32_t poster_saved_x{0};
    int32_t poster_saved_z{0};
    int32_t poster_saved_w{0};
    int32_t poster_saved_h{0};
    int32_t poster_anchor_x{0};
    int32_t poster_anchor_z{0};
    /// The poster just drawn, so its file records that origin at zoom 1.
    bool poster_recorded{false};
    int32_t poster_recorded_x{0};
    int32_t poster_recorded_z{0};

    /// The guide over the battlefield, as photo_panel::Guide. Off is 0.
    uint8_t guide{};
    bool toast_on{}; ///< a photo's notice is showing
    /// The frame clock's time at which the notice hides. 0 until
    /// the first frame that shows it sets it. A press on the panel hides it
    /// sooner.
    uint64_t toast_until_ns{};
    bool toast_copied{};              ///< that photo was copied
    std::string toast_name{};         ///< the file name, or why it was not written
    std::vector<uint8_t> toast_rgb{}; ///< the thumbnail, packed RGB
    uint32_t toast_width{};
    uint32_t toast_height{};

    /// The look for this visit. None, a vignette of 0, a grain of 0 and no
    /// frame leave the picture as it was. Not a preference: leaving drops it.
    uint8_t look_preset{};      ///< photo::Preset, 0 is none
    int32_t look_vignette{};    ///< 0 to 100
    int32_t look_roundness{50}; ///< 0 is a box, 100 is a circle
    int32_t look_grain{};       ///< 0 to 100
    int32_t look_grain_size{2}; ///< pixels of one grain, at least 1
    uint8_t look_frame{};       ///< photo::Frame, 0 is none
    /// The depth page of Look. The grade shows while this is false.
    bool look_depth{false};
    /// Centre of the sharp band, 0 to 100 percent of the picture's height.
    int32_t look_tilt_centre{50};
    /// Width of the sharp band, in the battlefield's pixels.
    int32_t look_tilt_width{48};
    /// Blur at the top and the bottom, in the battlefield's pixels. 0 is off.
    int32_t look_tilt_radius{0};
    /// How far the picture fades, 0 to 100. 0 is off. The classic view fades
    /// lower ground. The turned view fades by distance from the camera, on
    /// the card, and only while the card keeps that depth.
    int32_t look_haze{0};
    /// Blur away from the focus, in the battlefield's pixels. 0 is off.
    /// The turned view draws it on the card. The classic view ignores it.
    int32_t look_depth_of_field{0};
    /// The blur the card drew on the last frame, in that picture's pixels.
    /// 0 when the depth pass did not run.
    int32_t card_dof_pixels{0};
    /// The haze the card drew on the last frame, 0 to 100. 0 when it did not.
    int32_t card_haze{0};
};

} // namespace oa::app
