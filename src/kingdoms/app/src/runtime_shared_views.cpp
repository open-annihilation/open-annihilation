// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the engine's players tell each other about their views: the whiteboard
// (ui.whiteboard), where each looks (ui.camera-sharing) and the mana each has
// (ui.resource-panel). The seats whose chat or drawings are kept from view
// (ui.player-mute).

#include "lan.hpp"
#include "match_setup.hpp"

#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/drawing/radar.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app::match_calls {

namespace {

constexpr int32_t half_cell = 8;
constexpr std::size_t camera_bytes = 4;
/// Both halves of a camera that is no longer shared.
constexpr uint16_t withheld_half = 0xffff;
/// Frames between two cameras told while the view moves.
constexpr uint32_t send_interval = 8;
/// Frames between two tellings of the mana.
constexpr uint32_t mana_interval = 30;
/// A seat, then three floats.
constexpr std::size_t mana_bytes = 1 + 3 * sizeof(uint32_t);

bool person(const Setup& state, uint8_t seat) {
    return seat < OA_KINGDOMS_PLAYER_COUNT && state.game.players[seat].occupied;
}

/// Tells whether one seat counts another its ally.
bool allies(const Setup& state, uint8_t seat, uint8_t other) {
    return person(state, seat) && person(state, other) &&
           state.game.players[seat].allied[other] != 0;
}

bool watches(Setup& state, uint8_t seat) {
    constexpr uint8_t watcher = 2;
    return person(state, seat) &&
           player_info(&state, state.game.players[seat].player_info)->lobby_role == watcher;
}

/// Where the view's middle is on the map.
SharedCamera camera_centre(const KingdomsGame& game) {
    const auto half = [](int32_t origin, int32_t cells) {
        return static_cast<uint16_t>(
            std::clamp(origin + cells * half_cell, int32_t{0}, int32_t{withheld_half - 1})
        );
    };
    return {half(game.view_x, game.view_columns), half(game.view_y, game.view_rows)};
}

/// Tells the players this one allies, and those who watch, where it looks.
void send_camera(Setup& state, std::optional<SharedCamera> camera) {
    std::array<uint8_t, camera_bytes> bytes{};
    const auto told = camera.value_or(SharedCamera{withheld_half, withheld_half});
    oa::netgame::store_u16(bytes.data(), told.x);
    oa::netgame::store_u16(bytes.data() + sizeof told.x, told.y);
    const auto local = state.game.local_seat;
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat)
        if (seat != local && (allies(state, local, seat) || watches(state, seat)))
            state.room->send_view_message(view_kind::camera, bytes, seat);
}

void share_camera(Setup& state) {
    auto& cameras = state.shared_cameras;
    if (!state.view_hacks.camera_sharing.enabled || cameras.withheld ||
        watches(state, state.game.local_seat))
        return;
    ++cameras.frames_since;
    const auto camera = camera_centre(state.game);
    if (cameras.sent == camera || (cameras.sent && cameras.frames_since < send_interval))
        return;
    send_camera(state, camera);
    cameras.sent = camera;
    cameras.frames_since = 0;
}

void take_camera_message(Setup& state, uint8_t seat, std::span<const uint8_t> bytes) {
    if (!state.view_hacks.camera_sharing.enabled || bytes.size() != camera_bytes)
        return;
    const SharedCamera camera{
        oa::netgame::load_u16(bytes.data()), oa::netgame::load_u16(bytes.data() + sizeof(uint16_t))
    };
    auto& kept = state.shared_cameras.seats[seat];
    const bool first = !kept;
    kept =
        camera == SharedCamera{withheld_half, withheld_half} ? std::nullopt : std::optional(camera);
    if (first != !kept)
        *state.report << "Camera of seat " << +seat << (kept ? " shared" : " withheld")
                      << " at tick " << state.game.sim_tick << ".\n";
}

/// The mana of a seat this machine plays.
SharedMana own_mana(const Setup& state, uint8_t seat) {
    namespace pool = sim::economy::pool;
    const auto& kept = state.pools.at(state.game.players[seat].float_object - 1);
    return {kept.level, kept.cap, static_cast<float>(pool::sim_sum_sample_column_1(kept))};
}

/// Tells whether another machine plays a seat.
bool remote(const Setup& state, uint8_t seat) {
    return state.game.players[seat].status == sim::core::seats::status_remote;
}

/// Tells the allies of this machine's players, and those who watch, what mana
/// those players have.
void share_mana(Setup& state) {
    auto& told = state.shared_mana;
    if (!state.view_hacks.resource_panel.enabled || ++told.frames_since < mana_interval)
        return;
    told.frames_since = 0;
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        if (!person(state, seat) || remote(state, seat) || watches(state, seat) ||
            state.game.players[seat].float_object == 0)
            continue;
        const auto mana = own_mana(state, seat);
        std::array<uint8_t, mana_bytes> bytes{seat};
        auto* at = bytes.data() + 1;
        for (const float figure : {mana.level, mana.cap, mana.income}) {
            oa::netgame::store_u32(at, std::bit_cast<uint32_t>(figure));
            at += sizeof(uint32_t);
        }
        for (uint8_t other = 0; other < OA_KINGDOMS_PLAYER_COUNT; ++other)
            if (person(state, other) && remote(state, other) &&
                (allies(state, seat, other) || watches(state, other)))
                state.room->send_view_message(view_kind::mana, bytes, other);
    }
}

/// Keeps the mana another machine told: its own player's or a computer's.
void take_mana_message(Setup& state, uint8_t sender, std::span<const uint8_t> bytes) {
    if (!state.view_hacks.resource_panel.enabled || bytes.size() != mana_bytes)
        return;
    const uint8_t seat = bytes.front();
    if (!person(state, seat) || !remote(state, seat) ||
        (seat != sender && state.room->remote_brain(seat) == nullptr))
        return;
    std::array<float, 3> figures{};
    for (std::size_t at = 0; at < figures.size(); ++at) {
        figures[at] =
            std::bit_cast<float>(oa::netgame::load_u32(bytes.data() + 1 + at * sizeof(uint32_t)));
        if (!std::isfinite(figures[at]))
            return;
    }
    state.shared_mana.seats[seat] = SharedMana{figures[0], figures[1], figures[2]};
}

} // namespace

std::array<uint32_t, OA_KINGDOMS_PLAYER_COUNT> player_mark_colours(Setup& state) {
    namespace vision = oa::present::colour_vision;
    constexpr std::size_t entry_bytes = 4;
    constexpr uint32_t opaque = 0xff000000;
    const auto& palette = state.effect_colours.colours;
    match_minimap_dots(state);
    std::array<uint32_t, OA_KINGDOMS_PLAYER_COUNT> colours{};
    for (std::size_t colour = 0; colour < colours.size(); ++colour) {
        const auto number = static_cast<uint8_t>(colour);
        const auto index = vision::active_mode() == vision::Mode::off
                               ? state.radar_images.dot_index(number)
                               : std::optional(vision::player_dot(number));
        const auto* entry =
            palette.data() + std::size_t{index.value_or(uint8_t{255})} * entry_bytes;
        colours[colour] =
            opaque | (uint32_t{entry[0]} << 16) | (uint32_t{entry[1]} << 8) | entry[2];
    }
    return colours;
}

bool seat_muted(const Setup& state, uint8_t seat, uint8_t what) {
    return state.view_hacks.player_mute.enabled && seat < state.mutes.size() &&
           (state.mutes[seat] & what) != 0;
}

bool take_camera_line(Setup& state, std::string_view line) {
    if (!state.view_hacks.camera_sharing.enabled || line != ".sharemappos")
        return false;
    auto& cameras = state.shared_cameras;
    cameras.withheld = !cameras.withheld;
    if (cameras.withheld && state.room)
        send_camera(state, std::nullopt);
    cameras.sent.reset();
    constexpr uint8_t always_shown = 8, no_sender = OA_KINGDOMS_PLAYER_COUNT;
    const auto& pieces = state.pieces.hooks;
    pieces.post_text(
        pieces.context,
        cameras.withheld ? "Your allies no longer see where you look."
                         : "Your allies see where you look.",
        always_shown,
        0,
        no_sender
    );
    *state.report << "Camera " << (cameras.withheld ? "withheld" : "shared") << " at tick "
                  << state.game.sim_tick << ".\n";
    return true;
}

bool take_vote_line(Setup& state, std::string_view line) {
    constexpr std::string_view ask = ".reject ", vote_yes = ".vote yes", vote_no = ".vote no";
    if (!state.room || !state.room->votes_on_removals())
        return false;
    bool done = false;
    if (line == vote_yes || line == vote_no) {
        done = state.room->cast_vote(line == vote_yes);
    } else if (line.starts_with(ask)) {
        const auto name = line.substr(ask.size());
        for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT && !done; ++seat)
            done = person(state, seat) && name == state.game.players[seat].name &&
                   state.room->propose_removal(seat);
    } else {
        return false;
    }
    if (!done) {
        constexpr uint8_t always_shown = 8, no_sender = OA_KINGDOMS_PLAYER_COUNT;
        const auto& pieces = state.pieces.hooks;
        pieces.post_text(
            pieces.context, "There is no vote to take part in.", always_shown, 0, no_sender
        );
    }
    return true;
}

void exchange_views(Setup& state) {
    const auto batch = take_whiteboard_batch(state);
    if (!state.room)
        return;
    const auto local = state.game.local_seat;
    const auto both_ally = [&](uint8_t seat) {
        return allies(state, local, seat) && allies(state, seat, local);
    };
    if (!batch.empty())
        for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat)
            if (seat != local && both_ally(seat))
                state.room->send_view_message(view_kind::whiteboard, batch, seat);
    share_camera(state);
    share_mana(state);
    for (const auto& message : state.room->take_view_messages()) {
        if (message.kind == view_kind::whiteboard && both_ally(message.seat))
            take_whiteboard_message(state, message.seat, message.bytes);
        if (message.kind == view_kind::camera &&
            (allies(state, message.seat, local) || watches(state, local)))
            take_camera_message(state, message.seat, message.bytes);
        if (message.kind == view_kind::mana)
            take_mana_message(state, message.seat, message.bytes);
    }
}

std::vector<ManaRow> mana_rows(Setup& state) {
    std::vector<ManaRow> rows;
    if (!state.view_hacks.resource_panel.enabled || state.recorded)
        return rows;
    const auto local = state.game.local_seat;
    const bool watching = watches(state, local);
    uint32_t listed = 0;
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto& player = state.game.players[seat];
        if (seat == local || !person(state, seat) || watches(state, seat) ||
            (!watching && !allies(state, seat, local)))
            continue;
        std::optional<SharedMana> mana;
        if (remote(state, seat))
            mana = state.shared_mana.seats[seat];
        else if (player.float_object != 0)
            mana = own_mana(state, seat);
        if (!mana)
            continue;
        const std::size_t colour = player_info(&state, player.player_info)->colour;
        const auto colours = player_mark_colours(state);
        const auto* end = std::ranges::find(player.name, '\0');
        rows.push_back(
            {seat, colours[std::min(colour, colours.size() - 1)], {player.name, end}, *mana}
        );
        listed |= 1u << seat;
    }
    if (std::exchange(state.shared_mana.listed, listed) != listed) {
        *state.report << "Resource panel lists";
        for (const auto& row : rows)
            *state.report << " seat " << +row.seat;
        *state.report << (rows.empty() ? " nobody" : "") << " at tick " << state.game.sim_tick
                      << ".\n";
    }
    return rows;
}

std::vector<ui::hud::SharedCameraBox> shared_camera_boxes(Setup& state) {
    std::vector<ui::hud::SharedCameraBox> boxes;
    if (!state.view_hacks.camera_sharing.enabled || !state.battle_map)
        return boxes;
    const auto& panel = state.battle_map->blink.panel;
    const auto& game = state.game;
    if (panel.map_width <= 0 || panel.map_height <= 0 || game.screen_div_x == 0 ||
        game.screen_div_y == 0)
        return boxes;
    const auto colours = player_mark_colours(state);
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto& camera = state.shared_cameras.seats[seat];
        const auto& player = game.players[seat];
        if (!camera || !player.occupied)
            continue;
        const auto colour = player_info(&state, player.player_info)->colour;
        boxes.push_back(
            {ui::hud::radar_box_at(
                 game,
                 panel,
                 camera->x - game.view_columns * half_cell,
                 camera->y - game.view_rows * half_cell
             ),
             colours[std::min<std::size_t>(colour, colours.size() - 1)]}
        );
    }
    return boxes;
}

} // namespace oa::kingdoms::app::match_calls
