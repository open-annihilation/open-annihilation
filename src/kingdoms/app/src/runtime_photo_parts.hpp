// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What photo mode over a Kingdoms battle is made of: the visit
// (runtime_photo.cpp), and the photos it takes (runtime_photo_capture.cpp).
#pragma once

#include "match_photo.hpp"
#include "runtime_calls.hpp"
#include "runtime_photo.hpp"

#include "oa/app/photo/photo_painting.hpp"
#include "oa/app/photo/photo_screen.hpp"
#include "oa/app/photo/photo_sizing.hpp"
#include "oa/app/photo/photo_visit.hpp"
#include "oa/app/photo/photo_writer.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/present/photo/photo_poster.hpp"
#include "oa/present/photo/photo_sizes.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

struct PhotoMode::Parts {
    /// The visit and the photos it takes, over this run.
    explicit Parts(Runtime& run) : runtime(run) {}

    /// The panel's hold on this visit.
    class Host;

    // -- The visit (runtime_photo.cpp)
    /// @return whether a visit is open
    [[nodiscard]] bool open() const;
    /// @return whether photo mode can open on the battle now
    [[nodiscard]] bool can_open() const;
    /// Opens photo mode.
    ///
    /// @return false when it cannot
    bool enter();
    /// Closes photo mode and says so.
    void leave();

    /// @return photo mode's hold on the battle; the visit is open
    [[nodiscard]] match_calls::PhotoScene& scene() const { return *battle_photo(*runtime.battle); }

    /// @return what photo mode reads of the battle
    [[nodiscard]] BattlePhotoFacts facts() const {
        return read_battle_photo_facts(*runtime.battle);
    }

    /// @return the battle's view, which photo mode moves
    [[nodiscard]] match_calls::MatchCamera& camera() const {
        return battle_photo_camera(*runtime.battle);
    }

    // -- The clock
    /// @return whether the clock is held
    [[nodiscard]] bool frozen() const;
    /// Lets the clock run at the battle's own speed.
    void run();
    /// Holds the clock.
    void freeze();
    /// Drops the moment between two ticks.
    void clear_shutter();
    /// Plays at a slow speed, 1 to 9.
    void slow(int32_t speed);
    /// Plays one tick, then holds the clock.
    void step();
    /// Moves the shutter by one eighth.
    ///
    /// A shared match, and a clock that is not held, say why and stay put.
    void set_shutter(int32_t by);
    /// Jumps a recording by a number of ticks.
    ///
    /// A match that is not a recording, and either end of one, say why.
    void jump_recording(int32_t delta);
    /// Moves the view from the controller's sticks.
    ///
    /// A held picture does not move. The left stick pans, or grows a poster
    /// mark. The right stick zooms and turns. A left-handed pad swaps them.
    void
    move_sticks(oa::ui::pad_controls::Vec2 left, oa::ui::pad_controls::Vec2 right, uint64_t now_ms);
    /// Keeps this visit when a recording jump starts the battle again.
    void rebind();
    /// Holds the clock, or lets it run.
    void freeze_or_run();
    /// Changes the slow speed by a step.
    void change_speed(int32_t by);
    /// Holds a shared match's picture, or lets go.
    void toggle_held_picture();

    // -- Input
    /// Handles one event.
    ///
    /// @return whether photo mode took it, when the event was its own
    std::optional<bool> take(const MenuEvent& event);
    /// Handles one command.
    ///
    /// @return whether it was photo mode's
    bool take_action(std::string_view action);
    /// Handles a controller button.
    ///
    /// @return whether it was photo mode's
    bool take_pad(const MenuEvent& event);
    /// Moves the view with the pointer.
    void take_pointer(const MenuEvent& event);
    /// Moves and zooms the view with fingers.
    void take_fingers(const MenuEvent& event);
    /// Turns and tilts the view.
    void turn(float yaw, float pitch);
    /// Marks the view for a poster.
    void mark_view();
    /// @return why the view cannot turn, or empty when it can
    [[nodiscard]] std::string turn_reason() const;

    // -- The frame
    /// Starts one frame of the visit.
    void begin_frame();
    /// Ends the frame: the picture, the preview and the visit line.
    void end_frame();
    /// Writes one line when a headless visit changes, so a check can see it.
    void note_visit();

    // -- The photo (runtime_photo_capture.cpp)
    /// @return the folder a photo is saved in
    [[nodiscard]] std::filesystem::path folder() const;
    /// @return whether a saved photo is offered to the clipboard
    [[nodiscard]] bool copies() const;
    /// @return whether a photo names the players
    [[nodiscard]] bool names_players() const;
    /// @return the draws this battlefield can make
    [[nodiscard]] oa::present::photo::Machine machine(const BattlePhotoFacts& now);
    /// @return the sizes offered
    [[nodiscard]] oa::present::photo::Plan
    sizes(const BattlePhotoFacts& now, const oa::present::photo::Machine& machine) const;
    /// @return the poster areas offered
    [[nodiscard]] oa::present::photo::PosterPlan
    posters(const BattlePhotoFacts& now, const oa::present::photo::Machine& machine) const;
    /// @return the view the panel shows
    [[nodiscard]] oa::app::PhotoView view_of(const BattlePhotoFacts& now) const;
    /// Brings the visit's choices to what is offered.
    oa::app::PhotoChoices choices();
    /// Asks for the picture the visit has chosen.
    void take_photo();
    /// Says why a photo was not taken.
    void refuse(std::string_view reason);
    /// Copies the last photo again.
    void copy_last();
    /// Tells the player of the photos that were written.
    void publish();
    /// Tells the player of one photo: beside the panel while photo mode is
    /// open, else in the battle's messages.
    void tell(const std::string& line, std::string name, bool copied);
    /// Shows the look, or the held picture, in place of the battlefield.
    void show_preview();

    Runtime& runtime;
    std::optional<oa::app::PhotoVisit> visit{};
    std::weak_ptr<LiveBattle> battle{}; ///< the battle the visit is over
    std::unique_ptr<oa::app::PhotoWriter> writer{};
    uint64_t now_ns{};   ///< the frame's time; a run with no window plays 30 frames a second
    uint32_t steps{};    ///< single ticks asked for since the last frame
    bool keys_overlay{}; ///< the keys overlay was open, and opens again
    std::array<bool, 4> arrows{}; ///< left, right, up and down moving the view
    std::string noted{};          ///< the last headless visit line, so a still visit is quiet

    /// A picture held in a shared battle, whose view and moment go with it.
    BattlePhotoFacts held{};
    match_calls::CameraStand held_stand{};

    /// The framed place a recording jump puts back, for the landing and one
    /// frame after it. The battle a jump starts again does not keep the scene.
    bool guard_camera{};
    match_calls::CameraStand guard_stand{};
    int guard_after{};
    /// The replay bar's pause as photo mode opened, put back when it closes.
    bool viewer_was_paused{};
    /// The last stick sample's time, so a later sample knows how long it was held.
    uint64_t stick_ms{};
    /// The turn stick already said why it cannot turn, until it comes back to rest.
    bool stick_turn_told{};

    /// The picture shown last in place of the battlefield, and what it was
    /// painted from.
    std::vector<uint8_t> preview{};
    std::vector<int64_t> previewed{};

    /// A finger on the battlefield.
    struct Finger {
        uint64_t id{};
        float x{};
        float y{};
    };

    std::vector<Finger> fingers{};

    oa::platform::SystemMemorySample memory{};
    uint64_t memory_read_ns{}; ///< when it was read; 0 before
    bool memory_read{};

  private:

    /// Draws the visit's picture into rgb.
    ///
    /// @return false when it could not be drawn
    [[nodiscard]] bool draw_photo(
        const BattlePhotoFacts& now,
        const oa::present::photo::Machine& machine,
        std::vector<uint8_t>& rgb,
        uint32_t& width,
        uint32_t& height
    );
    /// Draws a poster into rgb.
    ///
    /// @return false when it could not be drawn
    [[nodiscard]] bool draw_poster(
        const BattlePhotoFacts& now,
        const oa::present::photo::Machine& machine,
        std::vector<uint8_t>& rgb,
        uint32_t& width,
        uint32_t& height
    );
};

} // namespace oa::kingdoms::app
