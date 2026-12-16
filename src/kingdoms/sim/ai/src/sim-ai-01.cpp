// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/ai.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/sim/ai_shared/placement.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::ai {

namespace profile {
namespace {

constexpr int32_t profile_slot = 6;
constexpr char default_profile[] = "ai\\default.txt";
constexpr uint32_t all_commands = 0xffffffffu;
constexpr uint8_t computer_status = 2;

} // namespace

void sim_seed_build_grids(map::SeatSearch& seat, uint32_t& random_state) noexcept {
    const auto grids = oa::sim::ai_shared::seed_grids<map::BuildGrid>(
        land_grid_margin, water_grid_margin, [&random_state](uint32_t limit) {
            return oa::base::game_math::random_bounded(random_state, limit);
        }
    );
    seat.land_grid = grids[0];
    seat.water_grid = grids[1];
}

void sim_load_default_ai(const KingdomsGame& game, const ProfileHooks& hooks) noexcept {
    oa::sim::ai_shared::profile_order(
        game.players,
        OA_KINGDOMS_PLAYER_COUNT,
        [&] {
            if (!hooks.mission_string)
                not_implemented("sim_mission_string");
            const char* path = hooks.mission_string(hooks.context, game.mission, profile_slot);
            if (!hooks.load_file)
                not_implemented("vfs_load_file");
            int32_t size{};
            const char* text = hooks.load_file(hooks.context, path, size);
            if (!text)
                text = hooks.load_file(hooks.context, default_profile, size);
            if (!text)
                return;

            ProfileTokens tokens{};
            if (!hooks.clear_tokens)
                not_implemented("console_clear_tokens");
            hooks.clear_tokens(hooks.context, tokens);
            if (!hooks.exec_script)
                not_implemented("console_exec_script");
            hooks.exec_script(hooks.context, text, size, tokens, all_commands);
        },
        [](const KingdomsPlayer& seat) {
            return seat.occupied != 0 && seat.status == computer_status;
        },
        [&](const KingdomsPlayer&, uint32_t seat) {
            if (!hooks.apply_weights)
                not_implemented("sim_apply_weight_text");
            hooks.apply_weights(hooks.context, seat);
            if (!hooks.apply_limits)
                not_implemented("sim_apply_second_weight_text");
            hooks.apply_limits(hooks.context, seat);
        }
    );
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace profile

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::ai
