// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The health and building two machines tell each other of (remote_health.hpp):
// what the owner sends, and what the other machine shows.

#include "oa/netgame/match/remote_health.hpp"

#include "oa/core/world.h"

#include <cstdint>
#include <cstdio>
#include <optional>

using namespace oa;
using namespace oa::netgame;
using oa::netgame::match::RemoteHealth;

namespace {

int failures = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            ++failures;                                                                            \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                   \
        }                                                                                          \
    } while (0)

constexpr uint8_t owner = 0;
constexpr uint8_t viewer = 1;
constexpr uint16_t to_viewer = 1u << viewer;
constexpr uint16_t unit_slot = 3;
constexpr uint8_t weapon_kind = 1;
constexpr uint8_t healing_kind = 10;
constexpr int32_t most = 1000;

/// One machine's world with one unit of the owner's, and its exchange.
struct Machine {
    World* world = world_create();
    RemoteHealth health;
    bool seen{true};

    explicit Machine(bool owns) {
        const WorldCapacity capacity{8, 2, 0};
        CHECK(world != nullptr && world_alloc_tables(world, &capacity) != 0);
        for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot)
            world->game.players[slot].index = slot;
        world->game.players[owner].status =
            owns ? OA_PLAYER_STATUS_LOCAL : OA_PLAYER_STATUS_MIRRORED;
        world->game.players[viewer].status =
            owns ? OA_PLAYER_STATUS_MIRRORED : OA_PLAYER_STATUS_LOCAL;
        world->unit_defs[1].max_damage = most;
        unit().id = unit_slot;
        unit().owner_index = owner;
        unit().type_index = 1;
        unit().def = world_unit_def_ref(world, &world->unit_defs[1]);
        unit().flags = OA_UNIT_FLAG_LIVE;
        unit().health = most;
        health.start(*world, {this, [](void* context, uint8_t, uint16_t) {
                                  return static_cast<Machine*>(context)->seen;
                              }});
    }

    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;

    ~Machine() { world_destroy(world); }

    Unit& unit() { return world->units[unit_slot]; }

    // Asks for the message due and counts it as sent.
    std::optional<RemoteHealthMessage> tell(uint32_t now) {
        const auto out = health.next(*world, owner, to_viewer, now);
        if (!out)
            return std::nullopt;
        CHECK(out->recipient == viewer);
        health.sent(*out, now);
        return out->message;
    }

    uint32_t hear(const RemoteHealthMessage& message, uint32_t now) {
        return health.apply(*world, owner, viewer, message, now, false);
    }

    int shown() { return health.shown_health(*world, unit_slot, viewer).value_or(int16_t{-1}); }
};

RemoteHealthMessage one(int16_t change, uint16_t health, float remaining, uint32_t tick) {
    RemoteHealthMessage message{};
    message.tick = tick;
    message.count = 1;
    message.records[0] = {unit_slot, 1, change, health, build_word(remaining), !(remaining > 0.0F)};
    return message;
}

// A repair is told once it amounts to a hundredth of the unit's health, or
// once nothing followed it; the damage every machine heard of is not.
void the_owner_tells_repairs() {
    Machine a(true);
    a.unit().health = 500;
    CHECK(!a.tell(1000));
    a.unit().health = 520;
    CHECK(!a.tell(1100)); // the units are looked over each 200 ms
    const auto repaired = a.tell(1200);
    CHECK(repaired && repaired->count == 1);
    CHECK(repaired && repaired->records[0].change == 20 && repaired->records[0].health == 520);
    CHECK(repaired && repaired->records[0].finished);
    // Told once.
    CHECK(!a.tell(1400));
    // 5 of 1000 waits until nothing has followed it for 400 ms.
    a.unit().health = 525;
    CHECK(!a.tell(1600) && !a.tell(1800));
    const auto settled = a.tell(2000);
    CHECK(settled && settled->records[0].change == 5);
    // Another machine's hit reached every machine as its own record.
    a.health.health_changing(*a.world, unit_slot, 100, weapon_kind, true, 2100);
    a.unit().health = 425;
    CHECK(!a.tell(2200) && !a.tell(2800));
    // A hit that only this machine saw is told.
    a.health.health_changing(*a.world, unit_slot, 100, weapon_kind, false, 2900);
    a.unit().health = 325;
    const auto hit = a.tell(3000);
    CHECK(hit && hit->records[0].change == -100);
}

// Out of the other player's sight a change waits; a full record settles it.
void unseen_changes_wait() {
    Machine a(true);
    a.unit().health = 500;
    CHECK(!a.tell(1000));
    a.unit().health = 600;
    a.seen = false;
    CHECK(!a.tell(1200) && !a.tell(1400));
    a.seen = true;
    const auto told = a.tell(1600);
    CHECK(told && told->records[0].change == 100);
    a.unit().health = 700;
    a.health.full_record_sent(*a.world, unit_slot);
    CHECK(!a.tell(1800) && !a.tell(2400));
}

// A nanoframe is told by whole percentages, and as it is finished only the
// changes that were not building are.
void the_owner_tells_building() {
    Machine a(true);
    a.unit().build_remaining = 1.0F;
    a.unit().health = 1;
    (void)a.tell(1000);
    a.unit().build_remaining = 0.5F;
    a.unit().health = 500;
    const auto half = a.tell(1200);
    CHECK(half && !half->records[0].finished && half->records[0].build_remaining == 32768);
    a.unit().build_remaining = 0.499F;
    CHECK(!a.tell(1400));
    a.health.health_changing(*a.world, unit_slot, 50, weapon_kind, false, 1500);
    a.unit().build_remaining = 0.0F;
    a.unit().health = 950;
    const auto finished = a.tell(1600);
    CHECK(finished && finished->records[0].finished && finished->records[0].change == -50);
    CHECK(finished && finished->records[0].health == 950);
}

// Away from a fight the owner's health is shown as it is; the unit's own
// stays, and one out of sight shows nothing.
void the_viewer_shows_the_owners_health() {
    Machine b(false);
    b.unit().health = 400;
    CHECK(b.shown() == -1);
    CHECK(b.hear(one(20, 700, 0.0F, 10), 1000) == 1);
    CHECK(b.shown() == 700 && b.unit().health == 400);
    CHECK(b.health.hides_damage_smoke(*b.world, unit_slot, viewer));
    // A hit counts at once, and in a fight only the change told does.
    b.health.health_changing(*b.world, unit_slot, 100, weapon_kind, true, 1100);
    b.unit().health = 300;
    CHECK(b.shown() == 600);
    CHECK(!b.health.hides_damage_smoke(*b.world, unit_slot, viewer));
    CHECK(b.hear(one(30, 900, 0.0F, 20), 1200) == 1 && b.shown() == 630);
    b.health.health_changing(*b.world, unit_slot, 10, healing_kind, true, 1300);
    CHECK(b.shown() == 640);
    CHECK(b.hear(one(5, 905, 0.0F, 30), 2200) == 1 && b.shown() == 905);
    b.seen = false;
    CHECK(b.shown() == -1 && b.hear(one(5, 910, 0.0F, 40), 2300) == 0);
    b.seen = true;
    // A full record ends the correction, and a message no newer is dropped.
    b.health.full_record_read(*b.world, unit_slot, 50);
    CHECK(b.shown() == -1);
    CHECK(b.hear(one(5, 910, 0.0F, 50), 9000) == 0 && b.shown() == -1);
    CHECK(b.hear(one(5, 910, 0.0F, 51), 9000) == 1 && b.shown() == 910);
    // Another type, more health than the type has.
    auto wrong = one(5, 910, 0.0F, 60);
    wrong.records[0].type_index = 0;
    CHECK(b.hear(wrong, 9000) == 0);
    CHECK(b.hear(one(5, most + 1, 0.0F, 60), 9000) == 0);
}

// A nanoframe is shown as far built as told, never less than here; as its
// building ends it shows what the building still owed.
void the_viewer_shows_building() {
    Machine b(false);
    b.unit().build_remaining = 0.75F;
    b.unit().health = 250;
    CHECK(b.hear(one(250, 500, 0.5F, 10), 1000) == 1);
    const auto shown = b.health.shown_build_remaining(*b.world, unit_slot, viewer);
    CHECK(shown && *shown > 0.499F && *shown < 0.501F && b.shown() == 500);
    CHECK(b.hear(one(-1, 200, 0.8F, 20), 1100) == 1);
    CHECK(!b.health.shown_build_remaining(*b.world, unit_slot, viewer));
    b.health.finishing(*b.world, unit_slot);
    b.unit().build_remaining = 0.0F;
    CHECK(b.shown() == most);
    CHECK(b.hear(one(1, 990, 0.1F, 30), 1200) == 0); // an old nanoframe record
    // Damage a copy already at 0 could not take comes off.
    CHECK(match::finished_health(0, 0.5F, 60, most) == 440);
}

} // namespace

int main() {
    the_owner_tells_repairs();
    unseen_changes_wait();
    the_owner_tells_building();
    the_viewer_shows_the_owners_health();
    the_viewer_shows_building();
    if (failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    std::puts("remote health: all tests passed");
    return 0;
}
