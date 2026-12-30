// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drives the installed game from its main menu into a skirmish, without a window.
#pragma once

#include "match_keys.hpp"
#include "runtime.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace oa::kingdoms::app {

// The name column of the skirmish room.
constexpr int first_seat_x = 86;
constexpr int first_seat_y = 72;
constexpr int seat_row = 22;

/// Digests one part of a picture: FNV-1a over its 5-5-5 samples, row by row.
inline uint64_t
part_digest(const present::surface::Frame& frame, const std::array<int32_t, 4>& part) {
    uint64_t digest = 0xcbf29ce484222325;
    const auto [left, top, right, bottom] = part;
    for (int32_t y = top; y < bottom; ++y)
        for (int32_t x = left; x < right; ++x) {
            const uint32_t sample = frame.pixels()[y * frame.stride() + x] & 0x7fffU;
            for (const uint32_t byte : {sample & 0xffU, sample >> 8U})
                digest = (digest ^ byte) * 0x100000001b3;
        }
    return digest;
}

/// A game started without its films, played by clicks and keys.
struct MenuPlay {
    oa::test::QuietGameServices quiet{};
    Runtime run{quiet};
    oa::app::GameHooks hooks{};

    /// Names the installed game and its options; nothing is opened yet.
    MenuPlay() {
        run.folder = oa::test::require_kingdoms_game_directory("menu play");
        run.headless = run.skip_intro = run.cinema.muted = true;
        run.frame_limit = 10000;
        run.seed = 7;
        hooks = run.game_hooks();
    }

    /// Opens the room and its battle. Returns whether the battle is showing.
    bool start() { return open_room() && begin(); }

    /// Opens the room with computers in every seat after the first two, up to
    /// this many players. An empty map keeps the room's own.
    bool open_room(uint16_t players = 2, const std::string& map = {}) {
        if (!hooks.create(&run))
            return false;
        if (!map.empty())
            run.setup_battle->map = map;
        click(121, 298);
        if (!run.in_setup)
            return false;
        // Start Locations off: each side takes its own marker.
        click(564, 137);
        for (int seat = 2; seat < players; ++seat)
            click(first_seat_x, first_seat_y + seat_row * seat);
        const auto seated =
            std::ranges::count_if(run.setup_battle->game.players, [](const auto& seat) {
                return seat.occupied != 0;
            });
        return run.setup_battle->rules.random_start_locations == 0 && seated == players;
    }

    /// Presses the room's Play. Returns whether the battle is showing.
    bool begin() {
        click(563, 432);
        return run.showing_battle && run.battle != nullptr;
    }

    /// Moves to a point of the game's picture, then presses and releases there.
    void click(int x, int y) {
        run.cinema.input.push_back({MenuEvent::Kind::move, x, y});
        run.cinema.input.push_back({MenuEvent::Kind::press, x, y});
        run.cinema.input.push_back({MenuEvent::Kind::release, x, y});
        OA_CHECK(hooks.receive_input(&run));
    }

    /// Presses one key.
    void key(int code) {
        run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, code});
        OA_CHECK(hooks.receive_input(&run));
    }

    /// Runs this many display frames.
    void steps(int count) {
        for (int i = 0; i < count; ++i)
            OA_CHECK(hooks.step(&run));
    }
};

} // namespace oa::kingdoms::app
