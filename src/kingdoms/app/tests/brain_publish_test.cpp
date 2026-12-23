// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A seat reads the sight list the match publishes. An enemy in sight is
// listed. The seat's own unit and a dead unit are left out. With no sight
// callback the list is empty.
#include "oa/kingdoms/app/brain_publish.hpp"

#include "oa/sim/brains/seat.hpp"
#include "oa/test/check.hpp"

#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

struct SightMatch {
    std::vector<uint16_t> seen_slots[OA_KINGDOMS_PLAYER_COUNT];
    oa::sim::detection::Sightings sightings[OA_KINGDOMS_PLAYER_COUNT]{};
    bool (*sees_unit)(void*, uint8_t, uint16_t){};
    void* sees_context{};
    oa::kingdoms::KingdomsUnit* units{};
    int unit_count{};
    oa::kingdoms::KingdomsGame* game{};
};

bool see_every_unit(void*, uint8_t, uint16_t) {
    return true;
}

const oa::sim::detection::Sightings* sight_of(void* context, uint8_t player) {
    return oa::kingdoms::app::publish_sightings(static_cast<SightMatch*>(context), player);
}

bool tick_seat(SightMatch& match, const char* script, const char* label) {
    const std::string text = script;
    const std::vector<uint8_t> bytes(text.begin(), text.end());
    oa::sim::brains::PackageFile file{"brain.lua", bytes};
    oa::sim::brains::ToolSeatSpec spec;
    spec.spec.player = 0;
    spec.spec.id = "seen";
    spec.spec.name = "Seen";
    spec.spec.version = "1";
    spec.spec.entry = "brain.lua";
    spec.spec.level = "only";
    spec.spec.difficulty = 2;
    spec.spec.files = std::span<const oa::sim::brains::PackageFile>(&file, 1);
    spec.calls.host.context = &match;
    spec.calls.host.sightings = sight_of;
    oa::data::script_host::ScriptError error;
    auto seat = oa::sim::brains::ToolSeat::open(spec, error);
    OA_CHECK(seat.has_value());
    if (!seat) {
        std::cerr << label << " open: " << error.message << '\n';
        return false;
    }
    if (seat->tick(1, error) == oa::sim::brains::ToolTurn::played)
        return true;
    std::cerr << label << ": " << error.message << '\n';
    return false;
}

const char* enemy_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  if #me.seen ~= 1 then error(\"count\") end\n"
           "  if me.seen[1].slot ~= 2 then error(\"enemy\") end\n"
           "  for i = 1, #me.seen do\n"
           "    local slot = me.seen[i].slot\n"
           "    if slot == 0 or slot == 1 then error(\"left in\") end\n"
           "  end\n"
           "end\n"
           "return hooks\n";
}

const char* empty_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  if #me.seen ~= 0 then error(\"empty\") end\n"
           "end\n"
           "return hooks\n";
}

void a_seat_lists_the_living_enemy_only() {
    auto units = std::make_unique<oa::kingdoms::KingdomsUnit[]>(3);
    units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[0].seat_byte = 0;
    units[1].flags = 0;
    units[1].seat_byte = 1;
    units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[2].seat_byte = 1;
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->sim_tick = 44;

    SightMatch match;
    match.sees_unit = see_every_unit;
    match.units = units.get();
    match.unit_count = 3;
    match.game = game.get();
    OA_CHECK(tick_seat(match, enemy_script(), "enemy"));
}

void a_seat_with_no_sight_callback_sees_nothing() {
    auto units = std::make_unique<oa::kingdoms::KingdomsUnit[]>(1);
    units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[0].seat_byte = 1;
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->sim_tick = 44;

    SightMatch match;
    match.units = units.get();
    match.unit_count = 1;
    match.game = game.get();
    OA_CHECK(tick_seat(match, empty_script(), "no callback"));
}

} // namespace

int main() {
    a_seat_lists_the_living_enemy_only();
    a_seat_with_no_sight_callback_sees_nothing();
    return oa::test::check_exit_status();
}
