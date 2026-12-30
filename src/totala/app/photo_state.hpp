// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Photo mode's state (Runtime::PhotoState): what it replaced and restores
// as it leaves, and the player's own view the under-attack notice keeps
// testing while the photo camera moves. runtime_photo_mode.cpp enters and
// leaves the mode. Leaving writes the player's follow back; nothing else
// here is written into the match.
#pragma once

#include "oa/app/runtime.hpp"
#include "oa/app/photo/photo_visit.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/sim/messages.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The match commands that still answer while photo mode is open.
///
/// The camera's pan is a held key, and the wheel zooms on its own. Home
/// centres and is listed here; it selects nothing while photo mode is open.
/// The dispatch takes every other match command and does nothing with it,
/// and the keys panel lists only these beside the photo and global keys.
///
/// @param id the action id
/// @return true when photo mode runs the command
[[nodiscard]] bool photo_match_command(std::string_view id) noexcept;

struct Runtime::PhotoState : PhotoVisit {
    /// What photo mode replaced, put back as it leaves.
    oa::ui::display_layout::MatchLayout layout{};
    int32_t camera_x{};
    int32_t camera_z{};
    float zoom{};
    float zoom_target{};
    ExactView exact{};
    ViewHold hold{};
    bool tracking{};
    uint16_t tracked_unit{};
    uint32_t follow_unit{}; ///< Game.follow_unit on entering
    bool live_kept{};       ///< the live renderer existed, so its turn is put back
    float live_yaw{};
    float live_pitch{};
    bool live_unlocked{};
    bool keys_overlay{}; ///< the keys overlay was open

    /// The player's camera and battlefield rectangle at entry. The on-screen
    /// test collects against these. The picture uses the photo camera, and
    /// the Game block keeps this one.
    uint32_t kept_camera_x{};
    uint32_t kept_camera_y{};
    oa::Rect32 kept_rect{};
    std::vector<uint16_t> kept_units{};
    uint32_t kept_count{};

    /// The message log's next write slot at entry, and the line that stood
    /// there, so a full ring can be told from a slot nothing has replaced.
    uint16_t chat_head{};
    oa::sim::messages::MessageLine chat_at_head{};

    /// The fog of war the copy was drawn with: 1 for each sight cell it
    /// showed never mapped (Runtime::photo_fog_cells). The haze keeps that
    /// black, whatever the match explores while the picture is held.
    std::vector<uint8_t> held_unmapped{};
    int32_t held_fog_width{};  ///< sight cells across; 0 when the copy showed no such fog
    int32_t held_fog_height{}; ///< sight cells down
    /// The camera when the picture was held. Letting go writes it back.
    /// Leaving photo mode still writes the camera from entering.
    bool camera_held{};
    int32_t held_camera_x{};
    int32_t held_camera_z{};
    float held_zoom{};
    float held_zoom_target{};
    ExactView held_exact{};
    ViewHold held_view{};
    bool held_tracking{};
    uint16_t held_tracked_unit{};
    uint32_t held_follow_unit{};
    bool held_live{}; ///< the live renderer existed when the picture was held
    float held_live_yaw{};
    float held_live_pitch{};
    bool held_live_unlocked{};
    /// A replay's viewing speed on entering, in thousandths of 1×, for Run
    /// to put back. 0 is read as 1×.
    uint16_t entry_speed{};
    bool replay_visit{};           ///< this visit is a replay
    bool replay_paused_seen{};     ///< the playback was paused when it was last read
    int32_t replay_slow_seen{};    ///< 1 while a replay plays below 1×
    uint32_t replay_tick_seen{};   ///< the playback's tick when it was last read
    uint32_t replay_length_seen{}; ///< the recording's length when it was last read
    /// The framed camera, put back while a photo seek is in flight and on
    /// the frame it lands. A pan writes this again. It is dropped after that frame.
    bool guard_camera{};
    bool guard_awaiting{}; ///< a photo seek was asked and has not landed yet
    int32_t guard_camera_x{};
    int32_t guard_camera_z{};
    float guard_zoom{};
    float guard_zoom_target{};
    ExactView guard_exact{};
    ViewHold guard_hold{};
    bool guard_live{};
    float guard_live_yaw{};
    float guard_live_pitch{};
    bool guard_live_unlocked{};
    /// The last sized photo was drawn by Full on the window's renderer.
    bool sized_by_full{false};
    /// The last sized photo was drawn by the turned view.
    bool sized_by_live{false};
    /// The anti-aliasing factor a Full photo was drawn at. 1 otherwise.
    uint32_t sized_supersample{1};
    /// The system's memory as the size plan last read it, and the steady
    /// clock then. The panel builds a plan on every tick and draw; the plan
    /// reads the memory again once a second, as the memory guard does.
    oa::platform::SystemMemorySample memory_read{};
    bool memory_read_ok{};     ///< that reading found the memory
    uint64_t memory_read_ns{}; ///< 0 until the first reading

    /// Tells whether a unit is in the view photo mode kept: listed by the
    /// last collect against the player's camera, not the photo camera.
    ///
    /// @param context the PhotoState
    /// @param unit unit slot
    /// @return true when the unit is in the kept list
    [[nodiscard]] static bool unit_kept(const void* context, uint16_t unit) noexcept {
        const auto* state = static_cast<const PhotoState*>(context);
        if (state == nullptr)
            return false;
        const auto count = state->kept_count < state->kept_units.size()
                               ? state->kept_count
                               : static_cast<uint32_t>(state->kept_units.size());
        for (uint32_t index = 0; index < count; ++index)
            if (state->kept_units[index] == unit)
                return true;
        return false;
    }
};

} // namespace oa::app
