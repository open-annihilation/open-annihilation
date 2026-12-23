// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shot pool and the burst step under Total Annihilation's rules.
#include "oa/sim/projectiles_shared/burst.hpp"
#include "oa/sim/projectiles_shared/shot_pool.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

namespace {
namespace shared = oa::sim::projectiles_shared;

struct SceneShot {
    uint32_t owner{};
    uint16_t left{}; ///< Rounds left. A launcher has some.
    uint32_t tick{};
    uint32_t link{}; ///< Another shot's place plus one, or zero.
    bool retired{};
};

/// A record in use afterwards. Shots are numbered from one, and a round has
/// its launcher's number.
struct Left {
    uint32_t number{};
    uint16_t left{};
    uint32_t link{};
    int32_t place{}; ///< Its place before the last compaction.

    bool operator==(const Left&) const = default;
};

struct Range {
    std::size_t first{};
    std::size_t count{};
};

struct Scene {
    const char* name{};

    enum Routine { cancel, compact, walk } routine{};

    Range shots{};
    Range left{};
    Range steps{};     ///< The flying shots a walk steps, by number.
    uint32_t camera{}; ///< The followed shot's place plus one, or zero.
    uint32_t camera_after{};
    uint32_t killed{}; ///< The unit whose launchers are cancelled.
    uint32_t killer{}; ///< The flying shot that kills it during a walk, or zero.
};

struct Direction {
    int32_t x{};
    int32_t z{};
};

struct Burst {
    const char* name{};
    shared::BurstWeapon weapon{};
    bool sounds{};
    shared::Aim aim{};
    shared::BurstClock clock{};
    uint32_t now{};
    std::array<uint32_t, 2> draws{};
    bool full{}; ///< The pool has no room for a round.
    bool finds_muzzle{};
    bool heard{};
    shared::BurstClock clock_after{};
    bool retired{};
    std::array<uint32_t, 2> bounds{}; ///< Bounds of the draws, zero for none.
    Direction next{};                 ///< The launcher's direction afterwards.
    bool claimed{};
    uint32_t expiry{};
};

// Cases recorded from Total Annihilation.
constexpr SceneShot scene_shots[] = {
    {1, 2, 0, 0, false},  {1, 2, 0, 0, false}, {1, 0, 0, 0, false}, {2, 2, 0, 0, false},
    {1, 2, 0, 0, false},  {1, 0, 0, 0, false}, {1, 2, 0, 0, false}, {2, 0, 0, 0, false},
    {1, 2, 0, 0, false},  {1, 0, 0, 0, true},  {1, 0, 0, 0, false}, {2, 2, 0, 0, false},
    {1, 0, 0, 4, false},  {1, 0, 0, 0, true},  {1, 0, 0, 1, false}, {1, 0, 0, 5, false},
    {1, 0, 0, 2, false},  {1, 0, 0, 6, false}, {1, 0, 0, 0, false}, {1, 0, 0, 0, true},
    {1, 0, 0, 0, true},   {1, 0, 0, 2, false}, {1, 0, 0, 1, false}, {1, 2, 5, 0, false},
    {1, 0, 0, 0, false},  {1, 0, 0, 0, false}, {1, 1, 5, 0, false}, {1, 0, 0, 0, false},
    {1, 2, 10, 0, false}, {1, 0, 0, 0, false}, {1, 0, 0, 0, false}, {1, 2, 10, 0, false},
    {1, 0, 0, 0, false}
};

constexpr Left scene_left[] = {{2, 2, 0, 1}, {3, 0, 0, 2}, {4, 2, 0, 3}, {2, 0, 0, 0},
                               {4, 0, 0, 1}, {1, 0, 0, 0}, {2, 0, 0, 0}, {3, 2, 0, 0},
                               {1, 0, 4, 0}, {3, 0, 1, 2}, {4, 0, 4, 3}, {5, 0, 2, 4},
                               {6, 0, 5, 5}, {7, 0, 0, 6}, {1, 0, 2, 0}, {2, 0, 1, 1},
                               {1, 1, 0, 0}, {2, 0, 0, 1}, {1, 0, 0, 2}, {1, 0, 0, 0},
                               {3, 0, 0, 2}, {2, 0, 0, 3}, {2, 0, 0, 0}, {3, 0, 0, 1},
                               {5, 0, 0, 2}};

constexpr uint32_t scene_steps[] = {2, 1, 3, 2, 5, 5, 5};

constexpr Scene scenes[] = {
    {"neighbours cancelled", Scene::cancel, {0, 4}, {0, 3}, {0, 0}, 0, 0, 1, 0},
    {"launchers apart cancelled", Scene::cancel, {4, 5}, {3, 2}, {0, 0}, 4, 2, 1, 0},
    {"nothing to cancel", Scene::cancel, {9, 3}, {5, 3}, {0, 0}, 0, 0, 1, 0},
    {"links after the first gap", Scene::compact, {12, 7}, {8, 6}, {0, 0}, 4, 3, 0, 0},
    {"all retired", Scene::compact, {19, 2}, {14, 0}, {0, 0}, 0, 0, 0, 0},
    {"nothing retired", Scene::compact, {21, 2}, {14, 2}, {0, 0}, 2, 2, 0, 0},
    {"round claimed on the way", Scene::walk, {23, 2}, {16, 3}, {0, 1}, 0, 0, 0, 0},
    {"launcher spent on the way", Scene::walk, {25, 3}, {19, 3}, {1, 2}, 0, 0, 0, 0},
    {"launchers cancelled on the way", Scene::walk, {28, 5}, {22, 3}, {3, 4}, 0, 0, 1, 2}
};

constexpr Burst bursts[] = {
    {"not due",
     {5, 9, 0, 0, 0},
     true,
     {4194304u, 524288u, 4096, 1024},
     {2, 100u},
     104u,
     {0u, 0u},
     false,
     false,
     false,
     {2, 100u},
     false,
     {0u, 0u},
     {7, 9},
     false,
     0u},
    {"due, even, slow",
     {5, 9, 0, 0, 0},
     true,
     {4194304u, 524288u, 4096, 1024},
     {2, 100u},
     105u,
     {0u, 0u},
     false,
     true,
     true,
     {1, 105u},
     false,
     {0u, 0u},
     {7, 9},
     true,
     114u},
    {"late, even, quick",
     {4, 9, 0, 0, 0},
     false,
     {4194304u, 524288u, 4096, 1024},
     {2, 100u},
     111u,
     {0u, 0u},
     false,
     false,
     false,
     {1, 104u},
     false,
     {0u, 0u},
     {7, 9},
     true,
     120u},
    {"odd, quick",
     {4, 9, 0, 0, 0},
     false,
     {4194304u, 524288u, 4096, 1024},
     {3, 100u},
     104u,
     {0u, 0u},
     false,
     true,
     false,
     {2, 104u},
     false,
     {0u, 0u},
     {7, 9},
     true,
     113u},
    {"last round",
     {0, 65535, 0, 0, 0},
     false,
     {4194304u, 524288u, 4096, 1024},
     {1, 100u},
     100u,
     {0u, 0u},
     false,
     true,
     false,
     {0, 100u},
     true,
     {0u, 0u},
     {7, 9},
     true,
     65635u},
    {"flies its distance",
     {1, 0, 0, 0, 0},
     false,
     {4194304u, 524288u, 4096, 1024},
     {4, 100u},
     101u,
     {0u, 0u},
     false,
     false,
     false,
     {3, 101u},
     false,
     {0u, 0u},
     {7, 9},
     true,
     111u},
    {"unsigned distance and speed",
     {1, 0, 0, 0, 0},
     false,
     {4293918719u, 4294967293u, 4096, 1024},
     {4, 100u},
     101u,
     {0u, 0u},
     false,
     false,
     false,
     {3, 101u},
     false,
     {0u, 0u},
     {7, 9},
     true,
     102u},
    {"decay then spray",
     {1, 0, 31, 4097, 524288},
     false,
     {4194304u, 524288u, 4096, 1024},
     {4, 100u},
     101u,
     {3u, 32u},
     false,
     false,
     false,
     {3, 101u},
     false,
     {31u, 4097u},
     {-101785, -511792},
     true,
     99u},
    {"widest decay and spray",
     {1, 3, 65535, 65535, -327680},
     false,
     {4194304u, 524288u, 28673, 57344},
     {4, 100u},
     101u,
     {0u, 65534u},
     false,
     false,
     false,
     {3, 101u},
     false,
     {65535u, 65535u},
     {-88677, 214069},
     true,
     4294934633u},
    {"no room",
     {5, 9, 31, 4097, 524288},
     true,
     {4194304u, 524288u, 4096, 1024},
     {2, 100u},
     105u,
     {0u, 0u},
     true,
     true,
     false,
     {1, 105u},
     false,
     {0u, 0u},
     {7, 9},
     false,
     0u},
    {"no room for the last",
     {4, 9, 0, 0, 0},
     false,
     {4194304u, 524288u, 4096, 1024},
     {1, 100u},
     104u,
     {0u, 0u},
     true,
     true,
     false,
     {0, 104u},
     true,
     {0u, 0u},
     {7, 9},
     false,
     0u}
};
// End of the recorded cases.

struct Shot {
    uint32_t number{};
    SceneShot is{};
    int32_t place{};
};

/// A pool over a small record.
struct Pool {
    using Shot = ::Shot;

    std::array<Shot, 8> shots{};
    int32_t used{};
    uint32_t camera{};

    int32_t capacity() const { return static_cast<int32_t>(shots.size()); }

    int32_t count() const { return used; }

    void set_count(int32_t count) { used = count; }

    Shot& at(int32_t place) { return shots[static_cast<std::size_t>(place)]; }

    void clear(Shot& shot) const { shot.is.retired = false; }

    bool followed(const Shot& shot) const { return camera != 0 && &shot == &shots[camera - 1]; }

    void hold(const Shot& /*shot*/) { camera = 0; }

    void release(Shot& /*shot*/) const {}

    void mark(Shot& shot) const { shot.is.retired = true; }

    bool retired(const Shot& shot) const { return shot.is.retired; }

    void retire(Shot& shot) { shared::retire(*this, shot); }

    void compact() { shared::compact(*this); }

    void remember(Shot& shot, int32_t place) const { shot.place = place; }

    int32_t remembered(const Shot& shot) const { return shot.place; }

    uint32_t link(const Shot& shot) const { return shot.is.link; }

    void set_link(Shot& shot, uint32_t link) const { shot.is.link = link; }

    void follow(int32_t from, int32_t to) {
        if (camera == static_cast<uint32_t>(from) + 1)
            camera = static_cast<uint32_t>(to) + 1;
    }
};

/// A launcher whose rounds need no timing.
struct SceneLauncher {
    using Shot = ::Shot;

    Pool& pool;
    Shot& shot;

    shared::BurstClock clock() const { return {shot.is.left, shot.is.tick}; }

    void set_clock(shared::BurstClock clock) {
        shot.is.left = clock.left;
        shot.is.tick = clock.tick;
    }

    shared::Aim aim() const { return {}; }

    void find_muzzle() const {}

    Shot* claim() { return shared::claim(pool); }

    void copy(Shot& round, uint32_t now) const {
        round = shot;
        round.is.left = 0;
        round.is.tick = now;
    }

    void sound() const {}

    uint32_t random(uint32_t /*bound*/) const { return 0; }

    void turn(int32_t /*x*/, int32_t /*z*/) const {}

    void launched(Shot& /*round*/, uint32_t /*expiry*/) const {}

    void retire() { pool.retire(shot); }
};

void check_scene(const Scene& scene) {
    constexpr uint32_t now = 10;
    constexpr shared::BurstWeapon weapon{.rate = 5, .timer = 1};
    Pool pool;
    pool.camera = scene.camera;
    for (const auto& shot : std::span{scene_shots}.subspan(scene.shots.first, scene.shots.count)) {
        pool.at(pool.used) = {static_cast<uint32_t>(pool.used) + 1, shot, 0};
        ++pool.used;
    }
    const auto cancel = [&] {
        shared::cancel_shots(pool, shared::Compaction::each, [&](const Shot& shot) {
            return shot.is.left != 0 && shot.is.owner == scene.killed;
        });
    };
    std::vector<uint32_t> steps;
    switch (scene.routine) {
    case Scene::cancel:
        cancel();
        break;
    case Scene::compact:
        pool.compact();
        break;
    case Scene::walk:
        shared::walk_shots(pool, shared::Walk::started, [&](Shot& shot) {
            if (shot.is.left != 0) {
                SceneLauncher launcher{pool, shot};
                shared::step_burst(launcher, weapon, now);
                return;
            }
            const uint32_t number = shot.number;
            steps.push_back(number);
            if (number == scene.killer)
                cancel();
        });
        pool.compact();
        break;
    }
    std::vector<Left> left;
    for (int32_t place = 0; place < pool.used; ++place) {
        const auto& shot = pool.at(place);
        left.push_back({shot.number, shot.is.left, shot.is.link, shot.place});
    }
    const bool same =
        std::ranges::equal(
            left, std::span{scene_left}.subspan(scene.left.first, scene.left.count)
        ) &&
        std::ranges::equal(
            steps, std::span{scene_steps}.subspan(scene.steps.first, scene.steps.count)
        ) &&
        pool.camera == scene.camera_after;
    if (!same)
        std::fprintf(stderr, "scene: %s\n", scene.name);
    OA_CHECK(same);
}

/// One launcher that keeps what the burst does to it.
struct BurstLauncher {
    struct Shot {
        shared::BurstClock clock{};
        Direction direction{};
        uint32_t expiry{};
    };

    const Burst& row;
    Shot shot{};
    Shot round{};
    std::vector<uint32_t> bounds{};
    bool found_muzzle{};
    bool heard{};
    bool claimed{};
    bool retired{};

    shared::BurstClock clock() const { return shot.clock; }

    void set_clock(shared::BurstClock clock) { shot.clock = clock; }

    shared::Aim aim() const { return row.aim; }

    void find_muzzle() { found_muzzle = true; }

    Shot* claim() {
        claimed = !row.full;
        return claimed ? &round : nullptr;
    }

    void copy(Shot& copied, uint32_t now) const {
        copied = shot;
        copied.clock = {0, now};
    }

    void sound() { heard = row.sounds; }

    uint32_t random(uint32_t bound) {
        bounds.push_back(bound);
        return row.draws.at(bounds.size() - 1);
    }

    void turn(int32_t x, int32_t z) { shot.direction = {x, z}; }

    void launched(Shot& launched_round, uint32_t expiry) const { launched_round.expiry = expiry; }

    void retire() { retired = true; }
};

void check_burst(const Burst& row) {
    constexpr Direction direction{7, 9};
    BurstLauncher launcher{row, {row.clock, direction, 0}};
    shared::step_burst(launcher, row.weapon, row.now);
    const auto& [clock, next, expiry] = launcher.shot;
    launcher.bounds.resize(row.bounds.size());
    const int before = oa::test::failed_checks();
    OA_CHECK(launcher.found_muzzle == row.finds_muzzle);
    OA_CHECK(launcher.heard == row.heard);
    OA_CHECK(clock.left == row.clock_after.left && clock.tick == row.clock_after.tick);
    OA_CHECK(launcher.retired == row.retired);
    OA_CHECK(std::ranges::equal(launcher.bounds, row.bounds));
    OA_CHECK(next.x == row.next.x && next.z == row.next.z);
    OA_CHECK(launcher.claimed == row.claimed && launcher.round.expiry == row.expiry);
    // The round leaves in the direction the launcher had before it turned.
    if (row.claimed)
        OA_CHECK(launcher.round.direction.x == direction.x && launcher.round.clock.left == 0);
    if (oa::test::failed_checks() != before)
        std::fprintf(stderr, "burst: %s\n", row.name);
}
} // namespace

int main() {
    for (const auto& scene : scenes)
        check_scene(scene);
    for (const auto& row : bursts)
        check_burst(row);
    return oa::test::check_exit_status();
}
