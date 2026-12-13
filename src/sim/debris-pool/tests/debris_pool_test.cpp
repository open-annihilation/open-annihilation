// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The flying-piece pool on two records that are not the effect module's
// piece: a different size, and every field at a different offset, including
// the axes inside the velocity and the position.
#include "oa/sim/debris_pool.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

namespace pool = oa::sim::debris_pool;

// Two vector layouts. Every axis is naturally aligned, and none shares an
// offset with the same axis of the other layout.
struct TightVec {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

struct SpreadVec {
    int32_t z{};
    uint8_t after_z[4]{};
    int32_t x{};
    uint8_t after_x[8]{};
    int32_t y{};
};

struct TightPiece {
    bool live{};
    uint8_t pad_live[3]{};
    int32_t lifetime{};
    uint32_t flags{};
    TightVec velocity{};
    TightVec position{};
    int32_t spin_rate[3]{};
    int16_t spin[3]{};
    uint8_t pad_spin[2]{};
    int32_t marker{};
};

struct SpreadPiece {
    int32_t spin_rate[3]{};
    uint8_t gap_a[4]{};
    int16_t spin[3]{};
    uint8_t gap_b[2]{};
    uint32_t flags{};
    uint8_t gap_c[8]{};
    int32_t lifetime{};
    uint8_t gap_d[8]{};
    SpreadVec velocity{};
    uint8_t gap_e[4]{};
    SpreadVec position{};
    uint8_t gap_f[4]{};
    bool live{};
    uint8_t gap_live[3]{};
    int32_t marker{};
    uint8_t gap_g[12]{};
};

static_assert(sizeof(TightPiece) == 60);
static_assert(sizeof(SpreadPiece) == 124);
static_assert(sizeof(TightVec) == 12);
static_assert(sizeof(SpreadVec) == 24);
static_assert(offsetof(TightPiece, live) == 0);
static_assert(offsetof(SpreadPiece, live) == 104);
static_assert(offsetof(TightPiece, lifetime) == 4);
static_assert(offsetof(SpreadPiece, lifetime) == 36);
static_assert(offsetof(TightPiece, flags) == 8);
static_assert(offsetof(SpreadPiece, flags) == 24);
static_assert(offsetof(TightPiece, velocity) == 12);
static_assert(offsetof(SpreadPiece, velocity) == 48);
static_assert(offsetof(TightPiece, position) == 24);
static_assert(offsetof(SpreadPiece, position) == 76);
static_assert(offsetof(TightPiece, spin_rate) == 36);
static_assert(offsetof(SpreadPiece, spin_rate) == 0);
static_assert(offsetof(TightPiece, spin) == 48);
static_assert(offsetof(SpreadPiece, spin) == 16);
static_assert(offsetof(TightPiece, marker) == 56);
static_assert(offsetof(SpreadPiece, marker) == 108);
static_assert(offsetof(TightVec, x) == 0 && offsetof(SpreadVec, x) == 8);
static_assert(offsetof(TightVec, y) == 4 && offsetof(SpreadVec, y) == 20);
static_assert(offsetof(TightVec, z) == 8 && offsetof(SpreadVec, z) == 0);

template <class Piece, class Vec>
pool::PieceFields<Piece, Vec> fields_of() {
    return {
        &Piece::live,
        &Piece::lifetime,
        &Piece::flags,
        &Piece::velocity,
        &Piece::position,
        &Piece::spin_rate,
        &Piece::spin,
    };
}

template <class Piece>
Piece flying(int32_t y, int32_t vy, uint32_t flags) {
    Piece piece{};
    piece.position.y = y;
    piece.velocity.x = 0x40000;
    piece.velocity.y = vy;
    piece.velocity.z = -0x40000;
    piece.spin_rate[0] = 100;
    piece.spin_rate[1] = 200;
    piece.spin_rate[2] = 300;
    piece.lifetime = 900;
    piece.flags = flags;
    piece.marker = 0x51a0;
    return piece;
}

template <class Piece>
bool above_sea(const Piece& piece) {
    return piece.position.y > 0;
}

template <class Piece>
bool clears_ground(const Piece& piece) {
    return piece.position.y + piece.velocity.y > 0;
}

/// The same claim, flight, bounce, splash and release on one record shape.
template <class Piece, class Vec>
void exercise() {
    constexpr int32_t count = 4;
    const auto fields = fields_of<Piece, Vec>();
    Piece slots[count]{};

    Piece shattered = flying<Piece>(0x10000, 0, pool::shatter);
    OA_CHECK(!pool::claim_slot(slots, count, shattered, fields, pool::shatter));
    OA_CHECK(pool::find_free_slot(slots, count, &Piece::live) == 0);

    OA_CHECK(pool::claim_slot(slots, count, flying<Piece>(1, 0, 0), fields, pool::shatter));
    OA_CHECK(pool::claim_slot(slots, count, flying<Piece>(2, 0, 0), fields, pool::shatter));
    OA_CHECK(pool::claim_slot(slots, count, flying<Piece>(3, 0, 0), fields, pool::shatter));
    OA_CHECK(pool::claim_slot(slots, count, flying<Piece>(4, 0, 0), fields, pool::shatter));
    OA_CHECK(!pool::claim_slot(slots, count, flying<Piece>(5, 0, 0), fields, pool::shatter));
    OA_CHECK(pool::find_free_slot(slots, count, &Piece::live) == -1);
    OA_CHECK(slots[0].marker == 0x51a0 && slots[3].position.y == 4);

    slots[2].live = false;
    OA_CHECK(pool::find_free_slot(slots, count, &Piece::live) == 2);
    OA_CHECK(
        pool::claim_slot(
            slots, count, flying<Piece>(0x10000, 0x10000, pool::fall), fields, pool::shatter
        )
    );
    OA_CHECK(slots[2].live && slots[2].position.y == 0x10000);

    int32_t landings = 0;
    int32_t splashes = 0;
    int32_t steps = 0;
    const auto settle = [&](Piece& piece, bool bounce) {
        return pool::settle_piece(
            piece,
            fields,
            0x4000,
            bounce,
            pool::rest_speed,
            above_sea<Piece>,
            clears_ground<Piece>,
            [&](const Piece&) { ++landings; },
            [&](const Piece&) { ++splashes; },
            [&](const Piece&) { ++steps; }
        );
    };

    Piece airborne = flying<Piece>(0x10000, 0x10000, pool::fall | pool::explode_on_landing);
    OA_CHECK(settle(airborne, true));
    OA_CHECK(airborne.position.x == 0x40000 && airborne.position.y == 0x20000);
    OA_CHECK(airborne.position.z == -0x40000 && airborne.velocity.y == 0xc000);
    OA_CHECK(airborne.spin[0] == 200 && airborne.spin[1] == 300 && airborne.spin[2] == 100);
    OA_CHECK(airborne.lifetime == 899 && airborne.marker == 0x51a0 && steps == 1);

    Piece bouncer = flying<Piece>(0x10000, -0x60000, pool::fall | pool::explode_on_landing);
    OA_CHECK(settle(bouncer, true));
    OA_CHECK(bouncer.velocity.x == 0x20000 && bouncer.velocity.z == -0x20000);
    OA_CHECK(bouncer.velocity.y == 0x30000 - 0x4000);
    OA_CHECK(bouncer.position.y == 0x10000 + 0x30000);
    OA_CHECK(steps == 1 && landings == 0);

    Piece quiet = flying<Piece>(0x10000, -0x20000, pool::fall);
    const int32_t quiet_velocity = quiet.velocity.y;
    OA_CHECK(!settle(quiet, false));
    OA_CHECK(quiet.velocity.y == quiet_velocity && quiet.position.y == 0x10000);
    OA_CHECK(landings == 0 && steps == 1);

    Piece lander = flying<Piece>(0x10000, -0x20000, pool::explode_on_landing);
    OA_CHECK(!settle(lander, false));
    OA_CHECK(landings == 1 && lander.velocity.y == -0x20000);

    Piece wet = flying<Piece>(0, 0, pool::explode_on_landing);
    OA_CHECK(!settle(wet, true));
    OA_CHECK(splashes == 1 && landings == 1);

    Piece dry = flying<Piece>(-1, 0, 0);
    OA_CHECK(!settle(dry, true));
    OA_CHECK(splashes == 1);

    Piece spent = flying<Piece>(0x10000, 0x10000, pool::fall);
    spent.lifetime = 0;
    OA_CHECK(!settle(spent, true));
    OA_CHECK(spent.position.y == 0x10000 && steps == 1);

    Piece table[2]{};
    table[0] = flying<Piece>(0x10000, 0, 0);
    table[0].lifetime = 0;
    table[0].live = true;
    table[1] = flying<Piece>(0x10000, 0x10000, pool::fall);
    table[1].live = true;
    pool::settle_slots(table, 2, fields, [&](Piece& piece) { return settle(piece, true); });
    OA_CHECK(!table[0].live && table[1].live);
    OA_CHECK(table[1].lifetime == 899 && table[1].position.y == 0x20000);

    int32_t released = 0;
    table[0].live = true;
    pool::release_all(table, 2, &Piece::live, [&](Piece& piece) {
        OA_CHECK(piece.live);
        ++released;
    });
    OA_CHECK(released == 2 && !table[0].live && !table[1].live);
    pool::release_slot(table[0], &Piece::live, [&](Piece&) { OA_CHECK(false); });
    OA_CHECK(released == 2);
}

} // namespace

int main() {
    exercise<TightPiece, TightVec>();
    exercise<SpreadPiece, SpreadVec>();
    return oa::test::check_exit_status();
}
