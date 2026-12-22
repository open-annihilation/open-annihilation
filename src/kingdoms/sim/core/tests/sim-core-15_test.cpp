// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scaled draws, aim words, foreign units, and vector turns.

#include "oa/kingdoms/sim/core/battle.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::base::game_math::Extended;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsWeaponSlot;
using oa::kingdoms::sim::core::battle::AxisAngles;
using oa::kingdoms::sim::core::battle::AxisVector;
using oa::kingdoms::sim::core::battle::ForeignUnitList;
using oa::kingdoms::sim::core::battle::foreign_unit_limit;
using oa::kingdoms::sim::core::battle::sim_park_miller_next;
using oa::kingdoms::sim::core::battle::sim_push_unit_if_foreign;
using oa::kingdoms::sim::core::battle::sim_rotate_vector_three_axes;
using oa::kingdoms::sim::core::battle::sim_rotate_vector_xy;
using oa::kingdoms::sim::core::battle::sim_rotate_vector_xz;
using oa::kingdoms::sim::core::battle::sim_rotate_vector_yz;
using oa::kingdoms::sim::core::battle::sim_store_tick_in_pair;

struct Draw {
    const char* name = nullptr;
    uint32_t state = 0;
    uint32_t scale_bits = 0;
    uint32_t next = 0;
    uint64_t significand = 0;
    int32_t exponent = 0;
    bool negative = false;
};

void expect_draw(const Draw& item) {
    uint32_t state = item.state;
    const Extended got = sim_park_miller_next(state, std::bit_cast<float>(item.scale_bits));
    if (state != item.next || got.significand != item.significand ||
        got.exponent != item.exponent || got.negative != item.negative) {
        std::printf(
            "%s state %08x sig %llx exp %d neg %d\n",
            item.name,
            state,
            static_cast<unsigned long long>(got.significand),
            got.exponent,
            got.negative ? 1 : 0
        );
    }
    OA_CHECK(state == item.next);
    OA_CHECK(got.significand == item.significand);
    OA_CHECK(got.exponent == item.exponent);
    OA_CHECK(got.negative == item.negative);
}

void check_draws() {
    constexpr uint32_t one = 0x3f800000;
    const Draw cases[] = {
        {"zero", 0, one, 0x7fffffff, 0xfffffffe00000000ull, -1, false},
        {"one", 1, one, 0x41a7, 0x834e000000000000ull, -17, false},
        {"tenth", 1, 0x3dcccccd, 0x41a7, 0xd216669aec000000ull, -21, false},
        {"minus two", 1, 0xc0000000, 0x41a7, 0x834e000000000000ull, -16, true},
        {"scale zero", 1, 0, 0x41a7, 0, 0, false},
        {"wrapped", 0x1f31d, one, 0xfffff4ec, 0xfffff4ec00000000ull, 0, false},
        {"fixed", 0x7fffffff, one, 0x7fffffff, 0xfffffffe00000000ull, -1, false},
        {"high bit", 0x80000000, one, 0x41a7, 0x834e000000000000ull, -17, false},
        {"all ones", 0xffffffff, one, 0x41a7, 0x834e000000000000ull, -17, false},
        {"below modulus", 0x7ffffffe, one, 0xffffbe59, 0xffffbe5900000000ull, 0, false},
        {"second", 0x41a7, one, 0x10d63af1, 0x86b1d78800000000ull, -3, false},
        {"round up", 0x7ffffffe, 0x3dcccccd, 0xffffbe59, 0xcccc987a66594800ull, -3, false},
        {"tie to even", 0x12345679, 0x40490fdb, 0x2a192b45, 0x844179d8f83c2000ull, 0, false},
        {"round down", 0x7ffffffe, 0x41200001, 0xffffbe59, 0x9fffd7f79fbe5800ull, 4, false},
        {"negative scale", 0x00c0ffee, 0xc1a66666, 0x7ee262a4, 0xa4f3196fb14ab000ull, 4, true},
    };
    for (const Draw& item : cases) {
        expect_draw(item);
    }
}

void expect_aims(const char* name, uint32_t tick, uint16_t aim_a, uint16_t aim_b) {
    KingdomsGame game{};
    game.sim_tick = tick;
    KingdomsWeaponSlot slot{};
    slot.switch_reload = 0x1234;
    slot.flags = 0xabcd;
    slot.aim_a = 0xa5a5;
    slot.aim_b = 0xa5a5;
    sim_store_tick_in_pair(game, slot);
    if (slot.aim_a != aim_a || slot.aim_b != aim_b) {
        std::printf("%s aims %04x %04x\n", name, slot.aim_a, slot.aim_b);
    }
    OA_CHECK(slot.aim_a == aim_a);
    OA_CHECK(slot.aim_b == aim_b);
    OA_CHECK(slot.switch_reload == 0x1234);
    OA_CHECK(slot.flags == 0xabcd);
    OA_CHECK(game.sim_tick == tick);
}

void check_aims() {
    expect_aims("both bytes", 0x0000ccdd, 0xdd00, 0xcc00);
    expect_aims("zero", 0, 0, 0);
    expect_aims("low byte", 0x000000ff, 0xff00, 0);
    expect_aims("second byte", 0x0000ff00, 0, 0xff00);
    expect_aims("high ignored", 0xaabb5678, 0x7800, 0x5600);
    expect_aims("mid", 0x00003412, 0x1200, 0x3400);
}

void check_foreign_units() {
    OA_CHECK(foreign_unit_limit == 15001);
    KingdomsGame game{};
    game.periodic_seat = 4;
    KingdomsUnit home{};
    KingdomsUnit other{};
    other.type_index = 1;
    other.seat_byte = 2;
    other.kill_count = 9;
    const KingdomsUnit* storage[4] = {};
    ForeignUnitList list{storage, 0};

    KingdomsUnit empty{};
    empty.seat_byte = 2;
    sim_push_unit_if_foreign(list, game, empty);
    OA_CHECK(list.count == 0);

    home.type_index = 3;
    home.seat_byte = 4;
    sim_push_unit_if_foreign(list, game, home);
    OA_CHECK(list.count == 0);

    KingdomsUnit high{};
    high.type_index = 3;
    high.seat_byte = 0xff;
    game.periodic_seat = 0xff;
    sim_push_unit_if_foreign(list, game, high);
    OA_CHECK(list.count == 0);

    game.periodic_seat = 9;
    sim_push_unit_if_foreign(list, game, other);
    OA_CHECK(list.count == 1);
    OA_CHECK(storage[0] == &other);
    OA_CHECK(other.kill_count == 9);

    KingdomsUnit wide{};
    wide.type_index = 0x100;
    wide.seat_byte = 1;
    sim_push_unit_if_foreign(list, game, wide);
    OA_CHECK(list.count == 2);
    OA_CHECK(storage[1] == &wide);

    KingdomsUnit marked{};
    marked.type_index = 1;
    marked.seat_byte = 0x80;
    game.periodic_seat = 0x7f;
    sim_push_unit_if_foreign(list, game, marked);
    OA_CHECK(list.count == 3);
    OA_CHECK(storage[2] == &marked);

    game.periodic_seat = 0x00;
    sim_push_unit_if_foreign(list, game, marked);
    OA_CHECK(list.count == 4);
    OA_CHECK(storage[3] == &marked);

    KingdomsUnit unmarked{};
    unmarked.type_index = 1;
    unmarked.seat_byte = 0x00;
    game.periodic_seat = 0x80;
    list.count = 0;
    sim_push_unit_if_foreign(list, game, unmarked);
    OA_CHECK(list.count == 1);
    OA_CHECK(storage[0] == &unmarked);

    const KingdomsUnit* second[2] = {&home, nullptr};
    ForeignUnitList appended{second, 1};
    game.periodic_seat = 9;
    sim_push_unit_if_foreign(appended, game, other);
    OA_CHECK(appended.count == 2);
    OA_CHECK(second[0] == &home);
    OA_CHECK(second[1] == &other);

    const KingdomsUnit* one = &home;
    ForeignUnitList full{{&one, 1}, 1};
    empty.type_index = 0;
    sim_push_unit_if_foreign(full, game, empty);
    OA_CHECK(full.count == 1);
    OA_CHECK(one == &home);
}

void expect_vector(const char* name, AxisVector got, int32_t x, int32_t y, int32_t z) {
    if (got.x != x || got.y != y || got.z != z) {
        std::printf(
            "%s got %d %d %d\n",
            name,
            static_cast<int>(got.x),
            static_cast<int>(got.y),
            static_cast<int>(got.z)
        );
    }
    OA_CHECK(got.x == x);
    OA_CHECK(got.y == y);
    OA_CHECK(got.z == z);
}

void check_turns() {
    OA_CHECK(sizeof(AxisVector) == 12);
    OA_CHECK(sizeof(AxisAngles) == 6);
    const AxisVector src{1000, 2000, 3000};
    AxisVector dst{};
    sim_rotate_vector_three_axes(src, dst, AxisAngles{0, 0, 0});
    expect_vector("still", dst, 1000, 2000, 3000);
    OA_CHECK(src.x == 1000 && src.y == 2000 && src.z == 3000);

    sim_rotate_vector_three_axes(src, dst, AxisAngles{0x4000, 0, 0});
    expect_vector("xy quarter", dst, -2000, 1000, 3000);
    sim_rotate_vector_three_axes(src, dst, AxisAngles{0, 0x4000, 0});
    expect_vector("xz quarter", dst, -3000, 2000, 1000);
    sim_rotate_vector_three_axes(src, dst, AxisAngles{0, 0, 0x4000});
    expect_vector("yz quarter", dst, 1000, -3000, 2000);

    const AxisVector small{3, 5, 7};
    sim_rotate_vector_three_axes(small, dst, AxisAngles{0x1000, 0x2000, 0x3000});
    expect_vector("mixed", dst, -5, -4, 6);
    const AxisVector negative{-100, 50, -25};
    sim_rotate_vector_three_axes(negative, dst, AxisAngles{-4096, 1, 0x7fff});
    expect_vector("negative", dst, -73, -84, 25);
    const AxisVector half{8, -3, 4};
    sim_rotate_vector_three_axes(half, dst, AxisAngles{-32768, 0, 0});
    expect_vector("half", dst, -8, 3, 4);

    AxisVector alias{9, 8, 7};
    sim_rotate_vector_three_axes(alias, alias, AxisAngles{0x1000, -1, 0x100});
    expect_vector("alias three", alias, 5, 11, 7);

    sim_rotate_vector_xy(small, dst, 0);
    expect_vector("xy still", dst, 3, 5, 7);
    sim_rotate_vector_xy(small, dst, 0x4000);
    expect_vector("xy right", dst, -5, 3, 7);
    sim_rotate_vector_xy(small, dst, 0x1000);
    expect_vector("xy small", dst, 1, 6, 7);
    const AxisVector held{-4, 6, 1};
    sim_rotate_vector_xy(held, dst, -1);
    expect_vector("xy tiny", dst, -4, 6, 1);
    const AxisVector wide{9, 8, 7};
    sim_rotate_vector_xy(wide, dst, 0x2000);
    expect_vector("xy eighth", dst, 1, 12, 7);
    alias = AxisVector{9, 8, 7};
    sim_rotate_vector_xy(alias, alias, 0x1000);
    expect_vector("xy alias", alias, 5, 11, 7);

    sim_rotate_vector_xz(small, dst, 0);
    expect_vector("xz still", dst, 3, 5, 7);
    sim_rotate_vector_xz(small, dst, 0x4000);
    expect_vector("xz right", dst, -7, 5, 3);
    sim_rotate_vector_xz(small, dst, 0x1000);
    expect_vector("xz small", dst, 0, 5, 8);
    sim_rotate_vector_xz(held, dst, -1);
    expect_vector("xz tiny", dst, -4, 6, 1);
    alias = AxisVector{9, 8, 7};
    sim_rotate_vector_xz(alias, alias, 0x1000);
    expect_vector("xz alias", alias, 6, 8, 10);

    sim_rotate_vector_yz(small, dst, 0);
    expect_vector("yz still", dst, 3, 5, 7);
    sim_rotate_vector_yz(small, dst, 0x4000);
    expect_vector("yz right", dst, 3, -7, 5);
    sim_rotate_vector_yz(small, dst, 0x1000);
    expect_vector("yz small", dst, 3, 2, 8);
    sim_rotate_vector_yz(held, dst, -1);
    expect_vector("yz tiny", dst, -4, 6, 1);
    alias = AxisVector{9, 8, 7};
    sim_rotate_vector_yz(alias, alias, 0x1000);
    expect_vector("yz alias", alias, 9, 5, 10);
}

void check_single_angle_steps() {
    const AxisVector src{1000000, -2000000, 3000000};
    AxisVector dst{};
    sim_rotate_vector_three_axes(src, dst, AxisAngles{0, 0, 0});
    expect_vector("large still", dst, 1000000, -2000000, 3000000);
    sim_rotate_vector_three_axes(src, dst, AxisAngles{0x1234, 0x2345, -0x3456});
    expect_vector("large mixed", dst, -502521, 2490575, 2746727);
    sim_rotate_vector_three_axes(src, dst, AxisAngles{0x1235, 0x2345, -0x3456});
    expect_vector("mixed plus one xy step", dst, -502313, 2490622, 2746722);

    sim_rotate_vector_xy(src, dst, 1);
    expect_vector("xy one step", dst, 1000192, -1999904, 3000000);
    sim_rotate_vector_xy(src, dst, 0x4001);
    expect_vector("xy past quarter", dst, 1999904, 1000192, 3000000);
    sim_rotate_vector_xz(src, dst, 1);
    expect_vector("xz one step", dst, 999712, -2000000, 3000096);
    sim_rotate_vector_xz(src, dst, -0x2001);
    expect_vector("xz past negative eighth", dst, 2828563, -2000000, 1413942);
    sim_rotate_vector_yz(src, dst, 1);
    expect_vector("yz one step", dst, 1000000, -2000288, 2999808);
    sim_rotate_vector_yz(src, dst, 0x7fff);
    expect_vector("yz short of half", dst, 1000000, 1999712, -3000192);
}

void check_names() {
    const auto names = oa::kingdoms::sim::core::battle::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(oa::kingdoms::sim::core::battle::battle_not_implemented.empty());
}

#ifndef _WIN32
void call_full_foreign_list() {
    KingdomsGame game{};
    game.periodic_seat = 1;
    KingdomsUnit unit{};
    unit.type_index = 1;
    unit.seat_byte = 2;
    const KingdomsUnit* slot = nullptr;
    ForeignUnitList list{{&slot, 1}, 1};
    sim_push_unit_if_foreign(list, game, unit);
}

void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    check_names();
    check_draws();
    check_aims();
    check_foreign_units();
    check_turns();
    check_single_angle_steps();
#ifndef _WIN32
    expect_program_end("list full: foreign_units\n", call_full_foreign_list);
#endif
    return oa::test::check_exit_status();
}
