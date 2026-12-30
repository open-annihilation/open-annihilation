// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room's Enhanced Mode. Once a frame the room resolves the
// revision it plays (resolve_enhanced_room): the host from its switch, the
// launch's lock and every seated machine's highest revision, a guest from the
// host's record. Each change holds that revision's rules for the room's next
// match and posts one line. The switch is drawn as the room's settings column
// draws an option, a label "Enhanced Mode" over a switch with the OA stamp
// reading the room's revision or "Off", in the strip right of BATTLE ROOM,
// its right edge the player list's, clear of the columns' titles under it, and
// Mutators stands left of it. A room a mod lays out afresh may have its
// own buttons there, such as Total Mayhem's Random Map, or Select Map in
// rooms laid out like TA Zero's: the switch and its label then stand at the
// free place nearest the strip, clear of every control of the room and of
// Mutators. The player who keeps the room Off or lower is named in up to
// three rows left of the switch, where they meet no control. The host turns
// it with a press, Return, Space or the pad's A; a guest sees it grayed, and
// a press or those keys show its card. The host's waiting line beside START
// names a machine whose rules are not the room's yet.

#include "engine_settings_state.hpp"
#include "enhanced_switch_screen.hpp"

#include "oa/app/runtime.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/netgame/unicode_chat.hpp"
#include "oa/present/game_text.hpp"
#include "oa/ui/frontend_multiplayer/get_map.hpp"
#include "oa/ui/frontend_multiplayer/lobby.hpp"
#include "oa/ui/frontend_multiplayer/mutator_room.hpp"
#include "oa/ui/frontend_multiplayer/room_enhanced.hpp"
#include "oa/ui/frontend_multiplayer/room_mutators.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/ui/frontend_renderer/room_parts.hpp"
#include "oa/ui/frontend_state/oa_button_place.hpp"
#include "oa/ui/kit/theme.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace mp = oa::ui::frontend_multiplayer;
namespace kit = oa::ui::kit;
namespace place = oa::ui::frontend_state;
namespace room = oa::ui::frontend_renderer;
namespace mode = oa::data::enhanced_mode;

constexpr std::string_view screen_name = "enhanced-room";
constexpr std::string_view reason_name = "enhanced-mode.reason";
constexpr std::string_view waiting_name = "enhanced-mode.waiting";
constexpr kit::ControlId reason_id = 3;
constexpr kit::ControlId waiting_id = 4;

/// The reason's box left of the switch: up to three rows, right-aligned,
/// nearest the switch at its foot.
constexpr room::SourceRect strip_reason{222, 6, 144, 35};
/// The rows from the label's top to the switch's.
constexpr int32_t label_drop = room_strip_switch.y - room_strip_label.y;
/// The columns between the reason's box and the switch.
constexpr int32_t reason_gap = room_strip_switch.x - (strip_reason.x + strip_reason.width);
/// The least gap between the switch or its label and a control, where they
/// stand away from the strip: as far as the settings column's options
/// stand apart.
constexpr int32_t control_gap = 2;
/// The rows the reason may take.
constexpr int32_t reason_rows = 3;
/// The frame rows one line of the room's label font takes.
constexpr int32_t label_rows = 11;
/// The pitch of the reason's rows.
constexpr int32_t row_pitch = 12;
/// The waiting line beside START, at its widest, in points.
constexpr int32_t waiting_line_width = 400;

/// The name a player record shows, within its field.
///
/// @param name the field
/// @param bytes how many bytes the field holds
/// @return the name, read as UTF-8
std::string name_of(const char* name, std::size_t bytes) {
    if (name == nullptr || bytes == 0)
        return {};
    return oa::netgame::chat_utf8(std::string_view(name, ::strnlen(name, bytes)));
}

/// Tells whether Mutators' waiting line shows beside START: a seated player
/// lacks a mutator of the room's list. That line names what is missing, so
/// it wins over the Enhanced Mode waiting line in the same place.
///
/// @param mutators how many mutators the room's list holds
/// @param lobby the battle room's lobby
/// @return true while Mutators' line shows
bool mutators_line_shows(std::size_t mutators, mp::Lobby& lobby) {
    if (mutators == 0 || lobby.game == nullptr || !mp::lobby_hosts(lobby))
        return false;
    if (mp::lobby_mutators_block(lobby).hold == mp::MutatorsHold::none)
        return false;
    const std::size_t count = std::min(mutators, std::size_t{32});
    for (int32_t slot = 0; slot < mp::kSlotCount; ++slot) {
        if (!mp::slot_active(mp::slot_player(lobby, slot)))
            continue;
        for (std::size_t position = 0; position < count; ++position) {
            const auto have = mp::lobby_mutator_have(lobby, slot, static_cast<uint8_t>(position));
            if (have == mp::MutatorHave::missing || have == mp::MutatorHave::other_release)
                return true;
        }
    }
    return false;
}

/// Breaks words into rows of a width in the room's label font, at spaces;
/// what does not fit the last row allowed is kept on it, to be cut there.
///
/// @param art the room's art
/// @param words the words, in the room's bytes
/// @param width the room a row has, in frame pixels
/// @param rows the most rows
/// @return the rows, in the room's bytes
std::vector<std::string>
wrap_rows(const room::RoomArt& art, std::string_view words, int32_t width, int32_t rows) {
    std::vector<std::string> lines;
    std::string current;
    std::size_t at = 0;
    while (at < words.size()) {
        std::size_t space = words.find(' ', at);
        if (space == std::string_view::npos)
            space = words.size();
        const std::string word(words.substr(at, space - at));
        const std::string tried = current.empty() ? word : current + ' ' + word;
        if (!current.empty() && room::room_text_width(art, room::RoomFont::label, tried) > width) {
            lines.push_back(current);
            current = word;
        } else {
            current = tried;
        }
        at = space + 1;
    }
    if (!current.empty())
        lines.push_back(current);
    if (rows > 0 && static_cast<int32_t>(lines.size()) > rows) {
        std::string rest = lines[static_cast<std::size_t>(rows - 1)];
        for (std::size_t more = static_cast<std::size_t>(rows); more < lines.size(); ++more)
            rest += ' ' + lines[more];
        lines.resize(static_cast<std::size_t>(rows));
        lines.back() = rest;
    }
    return lines;
}

/// Reads room text back as UTF-8, a cut ended with "…".
///
/// @param bytes the room's bytes
/// @return the text
std::string room_text_back(std::string_view bytes) {
    std::string text =
        oa::present::decode_game_text(std::string(bytes), oa::present::game_text_settings().utf8);
    constexpr std::string_view cut = "...";
    if (text.size() >= cut.size() && text.compare(text.size() - cut.size(), cut.size(), cut) == 0)
        text.replace(text.size() - cut.size(), cut.size(), "…");
    return text;
}

/// Where the switch, its label and the reason's box stand, in frame pixels.
struct SwitchPlace {
    room::SourceRect frame{room_strip_switch}; ///< the switch
    room::SourceRect label{room_strip_label};  ///< the label over it
    /// The reason's box; none where it would meet a control.
    std::optional<room::SourceRect> reason{strip_reason};
};

/// Tells whether a rectangle of frame pixels meets any of a list.
///
/// @param part the rectangle
/// @param others the list
/// @return true when one shares a pixel with it
bool meets_any(const room::SourceRect& part, std::span<const place::PlaceRect> others) noexcept {
    return std::any_of(others.begin(), others.end(), [&](const place::PlaceRect& other) {
        return meets(part, as_kit(other));
    });
}

/// Places the switch, its label and the reason's box against the room's
/// controls. Where the switch and its label meet none of them they stand in
/// the strip right of BATTLE ROOM. Otherwise they stand together, the label
/// over the switch, at the free place nearest the strip's
/// (place_nearest_free), control_gap clear of every control and inside the
/// room; where there is none, in the strip. The reason's box stands left of
/// the switch, its top the label's, and is left out where it would meet a
/// control or leave the room.
///
/// @param controls the room's controls and Mutators, in frame pixels
/// @param picture the room's size, in frame pixels
/// @return the place
SwitchPlace
place_switch(std::span<const place::PlaceRect> controls, oa::ui::display_layout::Point picture) {
    SwitchPlace placed;
    if (!meets_any(room_strip_switch, controls) && !meets_any(room_strip_label, controls)) {
        if (meets_any(strip_reason, controls))
            placed.reason.reset();
        return placed;
    }
    const place::PlaceRect wanted{
        room_strip_label.x,
        room_strip_label.y,
        room_strip_switch.width,
        label_drop + room_strip_switch.height
    };
    const std::optional<place::PlaceRect> nearest =
        place::place_nearest_free(wanted, controls, {0, 0, picture.x, picture.y}, control_gap);
    if (!nearest) {
        if (meets_any(strip_reason, controls))
            placed.reason.reset();
        return placed;
    }
    placed.label = {nearest->x, nearest->y, room_strip_label.width, room_strip_label.height};
    placed.frame = {
        nearest->x, nearest->y + label_drop, room_strip_switch.width, room_strip_switch.height
    };
    const room::SourceRect reason{
        placed.frame.x - reason_gap - strip_reason.width,
        placed.label.y,
        strip_reason.width,
        strip_reason.height
    };
    if (reason.x < 0 || reason.y + reason.height > picture.y || meets_any(reason, controls))
        placed.reason.reset();
    else
        placed.reason = reason;
    return placed;
}

} // namespace

// --- The room's resolution -------------------------------------------------

std::optional<uint32_t> Runtime::announced_enhanced_revision() const noexcept {
    if (options_.presence_without_enhanced_mode)
        return std::nullopt;
    return mode::highest_revision;
}

std::optional<uint32_t> Runtime::room_enhanced_announcement() const noexcept {
    const RoomEnhanced& state = room_enhanced_;
    if (!state.entered || !state.hosting || !state.held || state.held_revision == 0)
        return std::nullopt;
    return state.held_revision;
}

std::optional<mode::Choice> Runtime::room_enhanced_choice() const {
    const RoomEnhanced& state = room_enhanced_;
    if (!state.entered || !state.held)
        return std::nullopt;
    if (state.held_revision == 0)
        return mode::Choice{};
    return mode::Choice{state.held_revision, mode::revision_features(state.held_revision)};
}

std::optional<mp::EnhancedRoom> Runtime::room_enhanced_state() const {
    if (!room_enhanced_.entered)
        return std::nullopt;
    return room_enhanced_.room;
}

bool Runtime::room_enhanced_switch() const noexcept {
    return room_enhanced_.entered && room_enhanced_.hosting && room_enhanced_.switch_on;
}

bool Runtime::set_room_enhanced_switch(bool on) {
    RoomEnhanced& state = room_enhanced_;
    if (!state.entered || !state.hosting)
        return false;
    mp::Lobby& lobby = mp::multiplayer_lobby();
    if (on && lobby.game != nullptr && mp::lobby_options_locked(lobby))
        return false;
    state.switch_on = on;
    return true;
}

void Runtime::follow_room_enhanced() {
    keep_enhanced_room_screen();
    RoomEnhanced& state = room_enhanced_;
    mp::Lobby& lobby = mp::multiplayer_lobby();
    if (!mp::multiplayer_battle_room_open() || lobby.game == nullptr) {
        if (!state.entered)
            return;
        // A match that started from the room took the hold, and its end
        // releases it. A room left without a match plays nothing more.
        const bool match_took =
            match_ != nullptr || (engine_settings_ && engine_settings_->restored_enhanced_started);
        if (state.held && !match_took)
            release_enhanced_rules_once(true);
        state = {};
        return;
    }
    const bool hosting = mp::lobby_hosts(lobby);
    const bool locked = hosting && mp::lobby_options_locked(lobby);
    if (!state.entered || state.hosting != hosting) {
        if (state.entered && state.held)
            release_enhanced_rules_once(true);
        state = {};
        state.entered = true;
        state.hosting = hosting;
        const bool settings_on = engine_settings_ && engine_settings_->current.enhanced_mode;
        state.switch_on =
            hosting &&
            mp::enhanced_room_switch_start(settings_on, mp::lobby_stock_files_room(lobby), locked);
    }
    // A launch that locks the room's options keeps the switch Off.
    if (locked)
        state.switch_on = false;

    const std::vector<mp::EnhancedSeat> seats =
        mp::lobby_enhanced_seats(lobby, announced_enhanced_revision());
    mp::EnhancedRoomInputs inputs;
    inputs.hosting = hosting;
    inputs.switch_on = state.switch_on;
    inputs.locked = locked;
    if (!hosting)
        inputs.announced = mp::lobby_enhanced_announced(lobby);
    inputs.seats = seats;
    // A guest's Off line waits a bounded time for the seat to name.
    inputs.now_ms = static_cast<uint64_t>(SDL_GetTicks());
    mp::EnhancedRoomChange change = mp::resolve_enhanced_room(inputs, state.room);
    state.room = change.room;
    for (const std::string& line : change.lines)
        mp::lobby_post_enhanced_line(lobby, line);

    // Every machine, the host included, holds the room's choice, never its
    // own Settings', from the room's first frame. A guest holds Off until
    // the host says otherwise.
    const uint32_t revision = change.room.revision;
    if (state.held && state.held_revision == revision)
        return;
    if (state.held) {
        release_enhanced_rules_once(true);
        state.held = false;
    }
    const mode::Choice choice =
        revision == 0 ? mode::Choice{} : mode::Choice{revision, mode::revision_features(revision)};
    if (hold_enhanced_rules_once(choice)) {
        state.held = true;
        state.held_revision = revision;
        state.hold_refused = false;
        std::cerr << "multiplayer: Enhanced Mode: the room plays "
                  << (revision == 0 ? std::string("Off") : "Revision " + std::to_string(revision))
                  << '\n';
        return;
    }
    if (!state.hold_refused) {
        state.hold_refused = true;
        std::cerr << "multiplayer: Enhanced Mode: this game cannot play "
                  << (revision == 0 ? std::string("Off") : "Revision " + std::to_string(revision))
                  << " with its rules\n";
    }
    // A revision the rules cannot play leaves the room Off on this machine.
    if (revision != 0 && hold_enhanced_rules_once(mode::Choice{})) {
        state.held = true;
        state.held_revision = 0;
    }
}

// --- The switch ------------------------------------------------------------

/// The switch as a screen of the OA layer (EnhancedSwitchScreen), over the
/// battle room, with the reason that keeps the room Off or lower and the
/// waiting line beside START. The host's press turns it, unless a launch
/// locks the room's options; a guest's shows its card.
struct Runtime::EnhancedRoomScreen final : EnhancedSwitchScreen {
    /// Makes the switch.
    ///
    /// @param runtime the runtime
    explicit EnhancedRoomScreen(Runtime& runtime) : EnhancedSwitchScreen(runtime) {
        runtime_.enhanced_room_screen_ = this;
    }

    /// Clears the runtime's pointer when it still names this switch.
    ~EnhancedRoomScreen() override {
        if (runtime_.enhanced_room_screen_ == this)
            runtime_.enhanced_room_screen_ = nullptr;
    }

    /// Where the switch and the lines round it lie, and what they show.
    struct Geometry : EnhancedSwitchPlace {
        std::optional<room::SourceRect> reason_frame{}; ///< the reason's box, in frame pixels
        std::optional<kit::Rect> reason_box{}; ///< the reason's rows, in the layer's points
        std::optional<kit::Rect> waiting{};    ///< the line beside START
        std::string waiting_text{};            ///< that line's words
    };

    /// Returns "enhanced-room".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return screen_name; }

    /// Draws the switch, the reason's rows and the waiting line, in the
    /// room's art and fonts, and the card while it is open.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        const Geometry laid = laid_out(view_);
        if (!laid.ok)
            return;
        const room::RoomArt art = battle_art();
        const room::Surface& frame = BrainSeatsAccess::frame(runtime_);
        draw_switch(canvas, laid, art);
        if (laid.reason_box && laid.reason_frame) {
            const room::SourceRect& reason_frame = *laid.reason_frame;
            const std::vector<std::string> rows =
                wrap_rows(art, room::room_text(laid.reason), reason_frame.width, reason_rows);
            // The rows sit at the box's foot, nearest the switch, right-aligned.
            const int32_t first = reason_frame.y + reason_frame.height -
                                  static_cast<int32_t>(rows.size()) * row_pitch + 1;
            for (std::size_t row = 0; row < rows.size(); ++row) {
                const room::SourceRect box{
                    reason_frame.x,
                    first + static_cast<int32_t>(row) * row_pitch,
                    reason_frame.width,
                    label_rows
                };
                const std::string text =
                    room::fit_room_text(art, room::RoomFont::label, rows[row], box.width);
                room::RoomCanvas line =
                    room::room_line_canvas(box, &frame, art, room::RoomFont::label, text);
                const int32_t width =
                    room::room_text_width(art, room::RoomFont::label, text, box.width);
                std::ignore = room::draw_room_text(
                    line,
                    art,
                    room::RoomFont::label,
                    text,
                    box.x + box.width - width,
                    box.y,
                    box.width
                );
                paint_room_parts(canvas, view_, laid.bounds, line);
            }
        }

        if (laid.waiting) {
            const room::SourceRect line = points_rect_frame(view_, *laid.waiting);
            const std::string fitted = room::fit_room_text(
                art, room::RoomFont::label, room::room_text(laid.waiting_text), line.width
            );
            draw_waiting_line(canvas, view_, laid.bounds, art, frame, line, fitted);
        }
        laid.card.draw(canvas, laid.bounds);
    }

    /// Returns the switch and its label (switch_list), the reason and the
    /// waiting line, and the open card's lines.
    ///
    /// On a guest the switch is checked while the room plays a revision. The
    /// reason is enhanced-mode.reason and the line beside START
    /// enhanced-mode.waiting, each an area Tab passes over.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        const Geometry laid = laid_out(view_);
        kit::DisplayList list = switch_list(laid);
        if (!laid.ok)
            return list;
        if (laid.reason_box)
            add_words_area(
                list, reason_id, local_of(*laid.reason_box, laid.bounds), reason_name, laid.reason
            );
        if (laid.waiting)
            add_words_area(
                list,
                waiting_id,
                local_of(*laid.waiting, laid.bounds),
                waiting_name,
                shown_waiting(laid)
            );
        laid.card.add_controls(list, laid.bounds);
        return list;
    }

    /// Where the switch and its label stand, in the room's frame pixels.
    ///
    /// @return the label and the switch; empty while the switch does not show
    [[nodiscard]] std::vector<room::SourceRect> placed_parts() const {
        const Geometry laid = laid_out(view_);
        if (!laid.ok)
            return {};
        return {laid.label_frame, laid.frame};
    }

  private:

    /// Turns the host's switch.
    void press() override {
        std::ignore = runtime_.set_room_enhanced_switch(!runtime_.room_enhanced_switch());
        // The room resolves again at once, so the next frame draws it.
        runtime_.follow_room_enhanced();
        ++revision_;
    }

    /// Tells whether the battle room is gone.
    [[nodiscard]] bool room_gone() const override { return !mp::multiplayer_battle_room_open(); }

    /// Returns the room's own focus.
    [[nodiscard]] int32_t room_focus() const override {
        return mp::multiplayer_battle_room_focus();
    }

    /// Tells whether the room's own focus is on a record.
    [[nodiscard]] bool room_has_focus() const override {
        return mp::multiplayer_battle_room_focus() > 0;
    }

    /// Moves the room's own focus.
    void set_room_focus(int32_t index) override { mp::multiplayer_set_battle_room_focus(index); }

    /// Returns a text that changes with the switch, the reason and the waiting line.
    [[nodiscard]] std::string seal() const override {
        const Geometry laid = laid_out(view_);
        return switch_seal(laid) + laid.waiting_text;
    }

    /// Places the switch (laid_out).
    [[nodiscard]] RoomButtonPlace place_on(const LayerView& placed_on) const override {
        return laid_out(placed_on);
    }

    /// Places the parts, from the room that shows and the room's state, and
    /// the card while it is open.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the geometry; not ok while the room or its fonts are absent
    [[nodiscard]] Geometry laid_out(const LayerView& placed_on) const {
        Geometry laid;
        if (runtime_.oa_layer().screen_fonts() == nullptr || placed_on.picture_size.x <= 0)
            return laid;
        mp::BattleRoomMap map;
        if (!mp::multiplayer_battle_room_map(&map))
            return laid;
        const std::optional<mp::EnhancedRoom> state = runtime_.room_enhanced_state();
        if (!state)
            return laid;
        mp::Lobby& lobby = mp::multiplayer_lobby();
        if (lobby.game == nullptr)
            return laid;
        const bool hosting = !map.joiner;
        laid.locked = !hosting || mp::lobby_options_locked(lobby);
        if (laid.locked)
            laid.lock = hosting ? mp::enhanced_room_launch_lock_text()
                                : mp::enhanced_room_guest_lock_text();
        laid.revision = state->revision;
        laid.on = hosting ? runtime_.room_enhanced_switch() : state->revision != 0;
        // The host names who keeps its switch from playing; a guest, who
        // cannot see the host's switch, names only a seat with no later revision.
        if (hosting || state->reason == mp::EnhancedRoomReason::lower)
            laid.reason = mp::enhanced_room_reason_text(*state);

        const std::vector<mp::BattleRoomControl> controls = mp::multiplayer_battle_room_controls();
        // What the switch keeps clear of: every control with an area, and
        // Mutators, which is placed first.
        std::vector<place::PlaceRect> kept_clear;
        kept_clear.reserve(controls.size() + 1);
        std::optional<place::PlaceRect> select_map;
        std::vector<place::PlaceRect> room_others;
        room_others.reserve(controls.size());
        place::PlaceRect start_rect{};
        bool have_start = false;
        std::vector<place::PlaceRect> reason_others;
        const auto local = static_cast<int32_t>(lobby.game->local_player_index);
        const std::string team_name = "TEAMICONS" + std::to_string(local);
        int32_t local_place = -1;
        for (const mp::BattleRoomControl& control : controls) {
            if (control.width > 0 && control.height > 0) {
                const place::PlaceRect at{control.x, control.y, control.width, control.height};
                kept_clear.push_back(at);
                if (!select_map && Runtime::tdf_names_equal(control.name, "MAP"))
                    select_map = at;
                else
                    room_others.push_back(at);
            }
            const kit::Rect points =
                frame_to_points(placed_on, {control.x, control.y, control.width, control.height});
            if (points.width <= 0 || points.height <= 0)
                continue;
            laid.gadgets.push_back(as_place(points));
            if (!have_start && Runtime::tdf_names_equal(control.name, "START")) {
                start_rect = as_place(points);
                have_start = true;
            } else {
                reason_others.push_back(as_place(points));
            }
            if (control.focus_place >= 0) {
                FocusRecord record;
                record.index = control.index;
                record.at = as_place(points);
                record.frame_x = control.x;
                record.frame_y = control.y;
                record.focus_place = control.focus_place;
                laid.focusable.push_back(record);
                // The switch heads the settings column in Tab's order: after
                // this machine's own row, before Dead Commander.
                const bool own_row =
                    Runtime::tdf_names_equal(control.name, team_name) ||
                    Runtime::tdf_names_equal(control.name, "LOGO" + std::to_string(local)) ||
                    Runtime::tdf_names_equal(control.name, "SIDE" + std::to_string(local)) ||
                    Runtime::tdf_names_equal(control.name, "READY" + std::to_string(local));
                if (own_row && control.focus_place > local_place) {
                    local_place = control.focus_place;
                    laid.before = control.index;
                }
            }
        }
        for (const FocusRecord& record : laid.focusable)
            if (local_place >= 0 && record.focus_place == local_place + 1)
                laid.after = record.index;
        laid.first = first_record(laid.focusable);
        laid.last = last_record(laid.focusable);

        if (const std::optional<oa::ui::display_layout::Rect> mutators =
                runtime_.room_mutator_button_frame())
            kept_clear.push_back({mutators->x, mutators->y, mutators->width, mutators->height});
        // A guest's Mutators keeps clear of the switch, so only its place in
        // the strip, the same on every machine, bars the reason's rows.
        if (map.joiner && select_map) {
            const std::optional<RoomMutatorsPlace> beside = room_mutators_place(
                *select_map, room_others, {0, 0, placed_on.picture_size.x, placed_on.picture_size.y}
            );
            if (beside && beside->in_strip)
                kept_clear.push_back(beside->at);
        }
        const SwitchPlace& placed = switch_place(kept_clear, placed_on.picture_size);
        laid.frame = placed.frame;
        laid.label_frame = placed.label;
        laid.reason_frame = placed.reason;
        place_parts(laid, placed_on);
        if (!laid.reason.empty() && laid.reason_frame) {
            laid.reason_box = frame_rect_points(placed_on, *laid.reason_frame);
            laid.bounds = unite(laid.bounds, *laid.reason_box);
        }

        if (hosting && have_start && !mutators_line_shows(runtime_.room_mutators().size(), lobby)) {
            const mp::EnhancedBlock block = mp::lobby_enhanced_block(lobby);
            if (block.hold != mp::EnhancedHold::none && block.slot >= 0 && block.revision != 0) {
                const kit::Metrics& metrics = kit::compact_metrics;
                const place::PlaceRect box = mp::reason_box(
                    start_rect, reason_others, metrics.small_line, waiting_line_width
                );
                if (box.width > 0 && box.height > 0) {
                    const Player& player = mp::slot_player(lobby, block.slot);
                    laid.waiting = as_kit(box);
                    laid.waiting_text = mp::enhanced_waiting_line(
                        name_of(player.name, sizeof player.name), block.revision
                    );
                    laid.bounds = unite(laid.bounds, *laid.waiting);
                }
            }
        }

        place_open_card(laid, placed_on);
        return laid;
    }

    /// The switch's place against the room's controls (place_switch), worked
    /// out again only when they or the room's size change.
    ///
    /// @param kept_clear the room's controls and Mutators, in frame pixels
    /// @param picture the room's size, in frame pixels
    /// @return the place
    [[nodiscard]] const SwitchPlace& switch_place(
        const std::vector<place::PlaceRect>& kept_clear, oa::ui::display_layout::Point picture
    ) const {
        const auto same = [](const place::PlaceRect& one, const place::PlaceRect& other) {
            return one.x == other.x && one.y == other.y && one.width == other.width &&
                   one.height == other.height;
        };
        const bool known = placed_ && picture.x == placed_picture_.x &&
                           picture.y == placed_picture_.y &&
                           std::equal(
                               kept_clear.begin(),
                               kept_clear.end(),
                               placed_against_.begin(),
                               placed_against_.end(),
                               same
                           );
        if (!known) {
            placed_ = place_switch(kept_clear, picture);
            placed_against_ = kept_clear;
            placed_picture_ = picture;
        }
        return *placed_;
    }

    /// The waiting line as the room draws it, in UTF-8: whole where it fits,
    /// else cut as the room cuts it.
    ///
    /// @param laid the geometry, its line placed
    /// @return the line
    [[nodiscard]] std::string shown_waiting(const Geometry& laid) const {
        if (!laid.waiting)
            return {};
        const room::RoomArt art = battle_art();
        const std::string text = room::room_text(laid.waiting_text);
        const std::string fitted = room::fit_room_text(
            art, room::RoomFont::label, text, points_rect_frame(view_, *laid.waiting).width
        );
        if (fitted == text)
            return laid.waiting_text;
        return room_text_back(fitted);
    }

    /// The controls and Mutators the last place was worked out against.
    mutable std::vector<place::PlaceRect> placed_against_{};
    /// The room's size the last place was worked out for.
    mutable oa::ui::display_layout::Point placed_picture_{};
    mutable std::optional<SwitchPlace> placed_{}; ///< that place; none before the first
};

std::vector<oa::ui::display_layout::Rect> Runtime::room_enhanced_switch_frames() const {
    std::vector<oa::ui::display_layout::Rect> parts;
    const EnhancedRoomScreen* screen = enhanced_room_screen_;
    if (screen == nullptr)
        return parts;
    for (const room::SourceRect& part : screen->placed_parts())
        parts.push_back({part.x, part.y, part.width, part.height});
    return parts;
}

void Runtime::keep_enhanced_room_screen() {
    if (!mp::multiplayer_battle_room_open() || oa_layer().screen_fonts() == nullptr)
        return;
    OaLayer& layer = oa_layer();
    if (layer.find(screen_name) != nullptr)
        return;
    layer.push(std::make_unique<EnhancedRoomScreen>(*this));
}

} // namespace oa::app
