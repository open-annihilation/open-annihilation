// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit registers no routine. God timing is the definitions module's:
// minutes become seconds, a chance below zero closes the window, and a
// closed window uses the built-in one-in-ten rule.

#include "oa/kingdoms/sim/spells.hpp"

#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace defs = oa::kingdoms::data::defs_misc;

namespace {

constexpr std::string_view kTiming = R"(
[TIMING]
{
	GameChance = 0.1;
	AppearTimeMin = 30.0;
	AppearTimeMax = 60.0;
}
)";

constexpr int32_t kRandLimit = 32768;
constexpr int32_t kFallbackDraw = 13108;
constexpr int32_t kQuietDraw = 13107;
constexpr int16_t kHalfHour = 1800;
constexpr int16_t kHour = 3600;

void check_not_implemented() {
    const auto names = oa::kingdoms::sim::spells::gods::not_implemented();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    for (const std::string_view name : names) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
}

void check_god_timing() {
    defs::GodSchedule schedule{};
    OA_CHECK(defs::read_god_schedule(kTiming, &schedule));
    OA_CHECK(schedule.window_open);
    OA_CHECK(schedule.game_chance == static_cast<float>(0.1));
    OA_CHECK(schedule.earliest_second == kHalfHour);
    OA_CHECK(schedule.latest_second == kHour);

    int16_t second = -1;
    uint32_t used = 0;
    const int32_t god_based[] = {0, kRandLimit - 1};
    OA_CHECK(defs::god_appearance_second(schedule, god_based, &used, &second));
    OA_CHECK(used == 2);
    OA_CHECK(second == kHour - 1);

    defs::GodSchedule zero_chance{};
    OA_CHECK(
        defs::read_god_schedule(
            "[TIMING]{GameChance=0;AppearTimeMin=30;AppearTimeMax=60;}", &zero_chance
        )
    );
    OA_CHECK(zero_chance.window_open);
    const int32_t at_zero[] = {0, 0};
    OA_CHECK(defs::god_appearance_second(zero_chance, at_zero, &used, &second));
    OA_CHECK(used == 2);
    OA_CHECK(second == kHalfHour);

    defs::GodSchedule closed{};
    OA_CHECK(
        defs::read_god_schedule(
            "[TIMING]{GameChance=-1;AppearTimeMin=30;AppearTimeMax=60;}", &closed
        )
    );
    OA_CHECK(!closed.window_open);
    const int32_t below[] = {kQuietDraw};
    OA_CHECK(defs::god_appearance_second(closed, below, &used, &second));
    OA_CHECK(used == 1);
    OA_CHECK(second == 0);
    const int32_t fallback[] = {kFallbackDraw, 0};
    OA_CHECK(defs::god_appearance_second(closed, fallback, &used, &second));
    OA_CHECK(used == 2);
    OA_CHECK(second == kHalfHour);

    defs::GodSchedule missing{};
    OA_CHECK(defs::read_god_schedule({}, &missing));
    OA_CHECK(!missing.window_open);
}

} // namespace

int main() {
    check_not_implemented();
    check_god_timing();
    return oa::test::check_exit_status();
}
