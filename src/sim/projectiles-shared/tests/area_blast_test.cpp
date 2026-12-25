// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What one wide impact damages, and in which order.
#include "oa/sim/projectiles_shared/area_blast.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace {
namespace blast = oa::sim::projectiles_shared;

/// Units are numbered from one, in the order of the scene's list.
struct SceneUnit {
    blast::Vector at{};
    blast::Box extent{};
    uint8_t seat{};
    int32_t amount{};
    int32_t empties{}; ///< Cell that loses its air unit when this one is hit, or -1.
};

/// The cells of a scene that hold something.
struct ScenePlot {
    int32_t index{};
    uint16_t ground{};
    uint16_t air{};
    uint16_t feature{};
    blast::BackStep back{};
    blast::Vector point{}; ///< Where the feature is measured from this cell.
};

struct Call {
    enum Kind { unit, feature } kind{};

    int32_t target{};
    int32_t x{};
    int32_t z{};
    uint32_t scale{}; ///< Bit pattern.

    bool operator==(const Call&) const = default;
};

struct Range {
    std::size_t first{};
    std::size_t count{};
};

struct Scene {
    const char* name{};
    int32_t width{};
    int32_t depth{};
    blast::Vector centre{};
    int32_t area{};
    uint32_t edge{}; ///< Bit pattern.
    bool skips_features{};
    uint8_t seat{};
    int32_t shooter{};
    Range units{};
    Range plots{};
    Range calls{};
    int32_t other{};
    int32_t own{};
};

// Cases recorded from Total Annihilation.
constexpr SceneUnit scene_units[] = {
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 1000, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 70, -1},
    {{3932160, 0, 4718592}, {{-131072, -65536, -196608}, {196608, 131072, 262144}}, 2u, -9, -1},
    {{5242880, 0, 5898240}, {{0, 0, 0}, {0, 0, 0}}, 1u, 2147483647, -1},
    {{6291456, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 5, -1},
    {{6225920, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 2147483647, -1},
    {{4718592, 0, 3211264}, {{0, 0, 0}, {0, 0, 0}}, 2u, 31, -1},
    {{4718592, 1310720, 4718592},
     {{-131072, -65536, -196608}, {196608, 131072, 262144}},
     1u,
     8,
     -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 1000, -1},
    {{6291456, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 5, -1},
    {{4718592, 0, 6225920}, {{0, 0, 0}, {0, 0, 0}}, 1u, 6, -1},
    {{6356992, 0, 4718592}, {{-131072, -65536, -196608}, {196608, 131072, 262144}}, 1u, 7, -1},
    {{4718592, 0, 3014656}, {{-65536, -65536, -65536}, {65536, 65536, 65536}}, 1u, 8, -1},
    {{4718592, 0, 3145728}, {{-65536, -65536, -65536}, {65536, 65536, 65536}}, 1u, 9, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 1000, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 1000, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 1000, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 70, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 1000, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 40, 40},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 50, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 60, -1},
    {{262144, 0, 262144}, {{0, 0, 0}, {0, 0, 0}}, 0u, 1, -1},
    {{2621440, 0, 2621440}, {{0, 0, 0}, {0, 0, 0}}, 1u, 11, -1},
    {{524288, 0, 2621440}, {{0, 0, 0}, {0, 0, 0}}, 1u, 12, -1},
    {{262144, 0, 262144}, {{0, 0, 0}, {0, 0, 0}}, 0u, 1, -1},
    {{4980736, 0, 3932160}, {{0, 0, 0}, {0, 0, 0}}, 1u, 11, -1},
    {{4980736, 0, 3932160}, {{0, 0, 0}, {0, 0, 0}}, 1u, 12, -1},
    {{262144, 0, 262144}, {{0, 0, 0}, {0, 0, 0}}, 0u, 1, -1},
    {{-3932160, 0, 1310720}, {{0, 0, 0}, {0, 0, 0}}, 1u, 11, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 1, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 2, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 3, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 4, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 5, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 6, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 7, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 8, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 9, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 10, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 11, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 12, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 13, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 14, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 15, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 16, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 17, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 18, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 19, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 20, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 21, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 1u, 22, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 23, -1},
    {{4718592, 0, 4718592}, {{0, 0, 0}, {0, 0, 0}}, 2u, 1000, -1}
};

constexpr ScenePlot scene_plots[] = {
    {31, 2u, 7u, 5u, {0, 0}, {5242880, 0, 3932160}},
    {39, 3u, 8u, 4u, {0, 0}, {3670016, 0, 4718592}},
    {40, 1u, 2u, 3u, {0, 0}, {4587520, 0, 4915200}},
    {41, 6u, 5u, 65535u, {0, 0}, {0, 0, 0}},
    {50, 4u, 3u, 65535u, {0, 0}, {0, 0, 0}},
    {22, 5u, 6u, 1u, {0, 0}, {4718592, 0, 3145728}},
    {30, 0u, 0u, 1u, {0, 0}, {4718592, 0, 3211264}},
    {41, 2u, 0u, 1u, {0, 0}, {6291456, 0, 4718592}},
    {49, 3u, 4u, 1u, {0, 0}, {4718592, 0, 6225920}},
    {31, 0u, 0u, 2u, {0, 0}, {4718592, 0, 3670016}},
    {40, 0u, 0u, 1u, {0, 0}, {13107200, 0, 4718592}},
    {1, 0u, 0u, 7u, {0, 0}, {1572864, 0, 524288}},
    {30, 0u, 0u, 65534u, {2, 3}, {3932160, 0, 3932160}},
    {39, 0u, 0u, 65534u, {3, 4}, {4718592, 0, 4718592}},
    {40, 0u, 0u, 1u, {0, 0}, {4718592, 1572864, 4718592}},
    {41, 0u, 0u, 65534u, {1, 0}, {5242880, 0, 4718592}},
    {50, 0u, 0u, 65534u, {1, 1}, {5242880, 0, 5242880}},
    {40, 2u, 0u, 1u, {0, 0}, {4718592, 0, 4718592}},
    {40, 2u, 3u, 65535u, {0, 0}, {0, 0, 0}},
    {41, 4u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {0, 2u, 0u, 1u, {0, 0}, {524288, 0, 524288}},
    {2, 0u, 0u, 3u, {0, 0}, {6553600, 0, 524288}},
    {8, 3u, 0u, 2u, {0, 0}, {2621440, 0, 2621440}},
    {7, 3u, 0u, 2u, {0, 0}, {4980736, 0, 3932160}},
    {16, 0u, 0u, 4u, {0, 0}, {4980736, 0, 3932160}},
    {17, 0u, 0u, 3u, {0, 0}, {4980736, 0, 3932160}},
    {19, 2u, 0u, 1u, {0, 0}, {4980736, 0, 3932160}},
    {4, 2u, 0u, 1u, {0, 0}, {-3932160, 0, 1310720}},
    {19, 2u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {20, 3u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {21, 4u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {22, 5u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {23, 6u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {28, 7u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {29, 8u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {30, 9u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {31, 10u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {32, 11u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {37, 12u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {38, 13u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {39, 14u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {40, 15u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {41, 16u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {46, 17u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {47, 18u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {48, 19u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {49, 20u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {50, 21u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {55, 22u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {56, 23u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {64, 2u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {65, 21u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {66, 22u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {67, 23u, 0u, 65535u, {0, 0}, {0, 0, 0}},
    {96, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {97, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {98, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {99, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {100, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {101, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {102, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {103, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {104, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {105, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {106, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {107, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {108, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {109, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {110, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {111, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {112, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {113, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {114, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {115, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {116, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {117, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {120, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {121, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {122, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {123, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {124, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {125, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {126, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {127, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {128, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {129, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {130, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {131, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {132, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {133, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {134, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {135, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {136, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {137, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {138, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {139, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {140, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {141, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {144, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {145, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {146, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {147, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {148, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {149, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {150, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {151, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {152, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {153, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {154, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {155, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {156, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {157, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {158, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {159, 0u, 0u, 1u, {0, 0}, {12451840, 0, 12451840}},
    {160, 0u, 0u, 2u, {0, 0}, {12451840, 0, 12451840}},
    {161, 0u, 0u, 3u, {0, 0}, {12451840, 0, 12451840}},
    {162, 0u, 0u, 4u, {0, 0}, {12451840, 0, 12451840}},
    {163, 0u, 0u, 5u, {0, 0}, {12451840, 0, 12451840}},
    {164, 0u, 0u, 6u, {0, 0}, {12451840, 0, 12451840}},
    {165, 0u, 0u, 0u, {0, 0}, {12451840, 0, 12451840}},
    {213, 0u, 0u, 65534u, {21, 4}, {12451840, 0, 12451840}},
    {237, 0u, 0u, 65534u, {2, 3}, {12451840, 0, 12451840}},
    {261, 0u, 0u, 65534u, {1, 4}, {12451840, 0, 12451840}},
    {285, 0u, 0u, 65534u, {0, 5}, {12451840, 0, 12451840}}
};

constexpr Call scene_calls[] = {
    {Call::unit, 2, 0, 0, 0x3f800000u},       {Call::unit, 7, 0, 0, 0x3e80aaabu},
    {Call::feature, 31, 4, 3, 0x00000000u},   {Call::unit, 3, 0, 0, 0x3f0b0000u},
    {Call::unit, 8, 0, 0, 0x3e90aaabu},       {Call::feature, 39, 3, 4, 0x00000000u},
    {Call::feature, 40, 4, 4, 0x00000000u},   {Call::unit, 6, 0, 0, 0x3e80aaabu},
    {Call::unit, 4, 0, 0, 0x3e90aaabu},       {Call::unit, 6, 0, 0, 0x3e80aaabu},
    {Call::feature, 30, 3, 3, 0x00000000u},   {Call::unit, 3, 0, 0, 0x3e80aaabu},
    {Call::unit, 4, 0, 0, 0x3e80aaabu},       {Call::feature, 49, 4, 5, 0x00000000u},
    {Call::feature, 31, 4, 3, 0x00000000u},   {Call::feature, 1, 1, 0, 0x00000000u},
    {Call::feature, 40, 4, 4, 0x00000000u},   {Call::unit, 2, 0, 0, 0x3f800000u},
    {Call::unit, 2, 0, 0, 0x3f800000u},       {Call::unit, 4, 0, 0, 0x3f800000u},
    {Call::unit, 2, 0, 0, 0x3ee00000u},       {Call::feature, 0, 0, 0, 0x00000000u},
    {Call::feature, 2, 2, 0, 0x00000000u},    {Call::unit, 3, 0, 0, 0x3f0ea4a9u},
    {Call::feature, 8, 2, 2, 0x00000000u},    {Call::unit, 3, 0, 0, 0x3f800000u},
    {Call::feature, 7, 2, 1, 0x00000000u},    {Call::feature, 17, 2, 3, 0x00000000u},
    {Call::unit, 2, 0, 0, 0x3f800000u},       {Call::feature, 19, 4, 3, 0x00000000u},
    {Call::unit, 2, 0, 0, 0x3f800000u},       {Call::unit, 3, 0, 0, 0x3f800000u},
    {Call::unit, 4, 0, 0, 0x3f800000u},       {Call::unit, 5, 0, 0, 0x3f800000u},
    {Call::unit, 6, 0, 0, 0x3f800000u},       {Call::unit, 7, 0, 0, 0x3f800000u},
    {Call::unit, 8, 0, 0, 0x3f800000u},       {Call::unit, 9, 0, 0, 0x3f800000u},
    {Call::unit, 10, 0, 0, 0x3f800000u},      {Call::unit, 11, 0, 0, 0x3f800000u},
    {Call::unit, 12, 0, 0, 0x3f800000u},      {Call::unit, 13, 0, 0, 0x3f800000u},
    {Call::unit, 14, 0, 0, 0x3f800000u},      {Call::unit, 15, 0, 0, 0x3f800000u},
    {Call::unit, 16, 0, 0, 0x3f800000u},      {Call::unit, 17, 0, 0, 0x3f800000u},
    {Call::unit, 18, 0, 0, 0x3f800000u},      {Call::unit, 19, 0, 0, 0x3f800000u},
    {Call::unit, 20, 0, 0, 0x3f800000u},      {Call::unit, 21, 0, 0, 0x3f800000u},
    {Call::unit, 22, 0, 0, 0x3f800000u},      {Call::unit, 23, 0, 0, 0x3f800000u},
    {Call::unit, 22, 0, 0, 0x3f800000u},      {Call::unit, 23, 0, 0, 0x3f800000u},
    {Call::feature, 96, 0, 4, 0x00000000u},   {Call::feature, 97, 1, 4, 0x00000000u},
    {Call::feature, 98, 2, 4, 0x00000000u},   {Call::feature, 99, 3, 4, 0x00000000u},
    {Call::feature, 100, 4, 4, 0x00000000u},  {Call::feature, 101, 5, 4, 0x00000000u},
    {Call::feature, 102, 6, 4, 0x00000000u},  {Call::feature, 103, 7, 4, 0x00000000u},
    {Call::feature, 104, 8, 4, 0x00000000u},  {Call::feature, 105, 9, 4, 0x00000000u},
    {Call::feature, 106, 10, 4, 0x00000000u}, {Call::feature, 107, 11, 4, 0x00000000u},
    {Call::feature, 108, 12, 4, 0x00000000u}, {Call::feature, 109, 13, 4, 0x00000000u},
    {Call::feature, 110, 14, 4, 0x00000000u}, {Call::feature, 111, 15, 4, 0x00000000u},
    {Call::feature, 112, 16, 4, 0x00000000u}, {Call::feature, 113, 17, 4, 0x00000000u},
    {Call::feature, 114, 18, 4, 0x00000000u}, {Call::feature, 115, 19, 4, 0x00000000u},
    {Call::feature, 116, 20, 4, 0x00000000u}, {Call::feature, 117, 21, 4, 0x00000000u},
    {Call::feature, 120, 0, 5, 0x00000000u},  {Call::feature, 121, 1, 5, 0x00000000u},
    {Call::feature, 122, 2, 5, 0x00000000u},  {Call::feature, 123, 3, 5, 0x00000000u},
    {Call::feature, 124, 4, 5, 0x00000000u},  {Call::feature, 125, 5, 5, 0x00000000u},
    {Call::feature, 126, 6, 5, 0x00000000u},  {Call::feature, 127, 7, 5, 0x00000000u},
    {Call::feature, 128, 8, 5, 0x00000000u},  {Call::feature, 129, 9, 5, 0x00000000u},
    {Call::feature, 130, 10, 5, 0x00000000u}, {Call::feature, 131, 11, 5, 0x00000000u},
    {Call::feature, 132, 12, 5, 0x00000000u}, {Call::feature, 133, 13, 5, 0x00000000u},
    {Call::feature, 134, 14, 5, 0x00000000u}, {Call::feature, 135, 15, 5, 0x00000000u},
    {Call::feature, 136, 16, 5, 0x00000000u}, {Call::feature, 137, 17, 5, 0x00000000u},
    {Call::feature, 138, 18, 5, 0x00000000u}, {Call::feature, 139, 19, 5, 0x00000000u},
    {Call::feature, 140, 20, 5, 0x00000000u}, {Call::feature, 141, 21, 5, 0x00000000u},
    {Call::feature, 144, 0, 6, 0x00000000u},  {Call::feature, 145, 1, 6, 0x00000000u},
    {Call::feature, 146, 2, 6, 0x00000000u},  {Call::feature, 147, 3, 6, 0x00000000u},
    {Call::feature, 148, 4, 6, 0x00000000u},  {Call::feature, 149, 5, 6, 0x00000000u},
    {Call::feature, 150, 6, 6, 0x00000000u},  {Call::feature, 151, 7, 6, 0x00000000u},
    {Call::feature, 152, 8, 6, 0x00000000u},  {Call::feature, 153, 9, 6, 0x00000000u},
    {Call::feature, 154, 10, 6, 0x00000000u}, {Call::feature, 155, 11, 6, 0x00000000u},
    {Call::feature, 156, 12, 6, 0x00000000u}, {Call::feature, 157, 13, 6, 0x00000000u},
    {Call::feature, 158, 14, 6, 0x00000000u}, {Call::feature, 159, 15, 6, 0x00000000u},
    {Call::feature, 160, 16, 6, 0x00000000u}, {Call::feature, 161, 17, 6, 0x00000000u},
    {Call::feature, 162, 18, 6, 0x00000000u}, {Call::feature, 163, 19, 6, 0x00000000u},
    {Call::feature, 164, 20, 6, 0x00000000u}, {Call::feature, 165, 21, 6, 0x00000000u},
    {Call::feature, 164, 20, 6, 0x00000000u}, {Call::feature, 165, 21, 6, 0x00000000u}
};

constexpr Scene scenes[] = {
    {"order and totals",
     9,
     8,
     {4718592, 0, 4718592},
     49,
     0x3e800000u,
     false,
     2u,
     1,
     {0, 8},
     {0, 5},
     {0, 9},
     76,
     22},
    {"reach at the radius",
     9,
     8,
     {4718592, 0, 4718592},
     48,
     0x3e800000u,
     false,
     2u,
     1,
     {8, 6},
     {5, 4},
     {9, 5},
     22,
     0},
    {"centre feature out of reach",
     9,
     8,
     {4718592, 0, 4718592},
     48,
     0x3e800000u,
     false,
     2u,
     1,
     {14, 1},
     {9, 2},
     {14, 1},
     0,
     0},
    {"centre anchor from another cell",
     9,
     8,
     {4718592, 0, 4718592},
     48,
     0x3e800000u,
     false,
     2u,
     1,
     {15, 1},
     {11, 6},
     {15, 2},
     0,
     0},
    {"features skipped",
     9,
     8,
     {4718592, 0, 4718592},
     48,
     0x3e800000u,
     true,
     2u,
     1,
     {16, 2},
     {17, 1},
     {17, 1},
     70,
     0},
    {"ground hit empties the air",
     9,
     8,
     {4718592, 0, 4718592},
     48,
     0x3e800000u,
     false,
     2u,
     1,
     {18, 4},
     {18, 2},
     {18, 2},
     40,
     60},
    {"map corner",
     3,
     3,
     {262144, 0, 262144},
     200,
     0x3e800000u,
     false,
     1u,
     1,
     {22, 3},
     {20, 3},
     {20, 5},
     0,
     23},
    {"far edge",
     5,
     4,
     {4980736, 0, 3932160},
     34,
     0x3e800000u,
     false,
     1u,
     1,
     {25, 3},
     {23, 4},
     {25, 5},
     0,
     23},
    {"left of the map",
     4,
     4,
     {-3932160, 0, 1310720},
     32,
     0x3e800000u,
     false,
     2u,
     1,
     {28, 2},
     {27, 1},
     {30, 0},
     0,
     0},
    {"twenty-first unit again",
     9,
     8,
     {4718592, 0, 4718592},
     96,
     0x3e800000u,
     false,
     2u,
     1,
     {30, 23},
     {28, 26},
     {30, 24},
     154,
     166},
    {"sixty-fifth feature again",
     24,
     24,
     {12451840, 0, 12451840},
     340,
     0x3e800000u,
     false,
     2u,
     1,
     {53, 1},
     {54, 70},
     {54, 68},
     0,
     0}
};

// End of the recorded cases.

/// A scene's records, and the calls the walk makes on them.
struct Access {
    using Cell = std::size_t;
    using Victim = const SceneUnit;

    const Scene& scene;
    std::span<const SceneUnit> units;
    std::vector<ScenePlot> plots;
    std::vector<Call> calls{};

    explicit Access(const Scene& from)
        : scene(from), units(std::span(scene_units).subspan(from.units.first, from.units.count)),
          plots(static_cast<std::size_t>(from.width * from.depth)) {
        for (auto& plot : plots)
            plot.feature = 0xffff;
        for (const auto& plot : std::span(scene_plots).subspan(from.plots.first, from.plots.count))
            plots.at(static_cast<std::size_t>(plot.index)) = plot;
    }

    int32_t width() const { return scene.width; }

    int32_t depth() const { return scene.depth; }

    std::optional<Cell> cells(int32_t x, int32_t z, int32_t count) const {
        if (x < 0 || z < 0 || x >= scene.width || z >= scene.depth)
            return std::nullopt;
        OA_CHECK(x + count <= scene.width);
        return static_cast<Cell>(z * scene.width + x);
    }

    blast::Vector centre() const { return scene.centre; }

    float edge() const { return std::bit_cast<float>(scene.edge); }

    Victim* occupant(Cell cell, blast::Layer layer) const {
        const auto& plot = plots.at(cell);
        const std::size_t id = layer == blast::Layer::ground ? plot.ground : plot.air;
        return id == 0 || static_cast<int32_t>(id) == scene.shooter ? nullptr : &units[id - 1];
    }

    blast::Box box(Victim& unit) const {
        blast::Box out;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            out.low[axis] = unit.at[axis] + unit.extent.low[axis];
            out.high[axis] = unit.at[axis] + unit.extent.high[axis];
        }
        return out;
    }

    bool own(Victim& unit) const { return unit.seat == scene.seat; }

    int32_t damage(Victim& unit, float scale) {
        const auto id = static_cast<int32_t>(&unit - units.data()) + 1;
        calls.push_back({Call::unit, id, 0, 0, std::bit_cast<uint32_t>(scale)});
        if (unit.empties >= 0)
            plots.at(static_cast<std::size_t>(unit.empties)).air = 0;
        return unit.amount;
    }

    bool skips_features() const { return scene.skips_features; }

    uint16_t feature(Cell cell) const { return plots.at(cell).feature; }

    blast::BackStep back(Cell cell) const { return plots.at(cell).back; }

    std::optional<blast::Vector>
    feature_position(Cell cell, int32_t x, int32_t z, Cell anchor) const {
        OA_CHECK(cell == static_cast<Cell>(z * scene.width + x));
        if (plots.at(anchor).feature == 0xffff)
            return std::nullopt;
        return plots.at(cell).point;
    }

    void damage_feature(Cell anchor, int32_t x, int32_t z) {
        calls.push_back({Call::feature, static_cast<int32_t>(anchor), x, z, 0});
    }
};

/// Walks each scene and compares every hit, its scale and the totals.
void check_scenes() {
    for (const auto& scene : scenes) {
        Access access(scene);
        const auto dealt = blast::walk_area(access, scene.area / 2, {.centre_always = false});
        const auto wanted = std::span(scene_calls).subspan(scene.calls.first, scene.calls.count);
        const bool same = std::ranges::equal(access.calls, wanted) && dealt.own == scene.own &&
                          dealt.other == scene.other;
        if (!same)
            std::fprintf(stderr, "scene: %s\n", scene.name);
        OA_CHECK(same);
    }
}

/// A scene whose cells do not hold every unit.
struct WideAccess : Access {
    bool marks{};
    int32_t over_x{-1}; ///< Cell another unit hangs over.
    int32_t over_z{-1};
    std::size_t over{};    ///< That unit, or zero.
    std::size_t outside{}; ///< Unit past the map's edge, or zero.
    std::vector<bool> met = std::vector<bool>(units.size());

    using Access::Access;

    bool marks_units() const { return marks; }

    bool mark(Victim& unit) {
        const auto at = static_cast<std::size_t>(&unit - units.data());
        const bool first = !met.at(at);
        met.at(at) = true;
        return first;
    }

    template <class Strike>
    void more_units(int32_t x, int32_t z, Strike&& strike) {
        if (over != 0 && x == over_x && z == over_z)
            strike(units[over - 1]);
    }

    template <class Strike>
    void units_off_the_map(Strike&& strike) {
        if (outside != 0)
            strike(units[outside - 1]);
    }
};

const Scene& scene_named(std::string_view name) {
    const auto* found = std::ranges::find(scenes, name, &Scene::name);
    OA_CHECK(found != std::end(scenes));
    return *found;
}

/// The game's own marks replace the list, so no unit is hit twice.
void check_own_marks() {
    const auto& scene = scene_named("twenty-first unit again");
    const auto wanted = std::span(scene_calls).subspan(scene.calls.first, scene.calls.count);
    WideAccess listed(scene);
    blast::walk_area(listed, scene.area / 2, {});
    OA_CHECK(std::ranges::equal(listed.calls, wanted));

    WideAccess marked(scene);
    marked.marks = true;
    blast::walk_area(marked, scene.area / 2, {});
    // The recorded walk hits the last two of the 22 units again.
    OA_CHECK(std::ranges::equal(marked.calls, wanted.first(22)));
}

/// A further unit over a cell is hit after the cell's own and before its
/// feature, and is not hit again at the cell that holds it.
void check_more_units() {
    const auto& scene = scene_named("order and totals");
    const auto recorded = std::span(scene_calls).subspan(scene.calls.first, scene.calls.count);
    std::vector<Call> wanted(recorded.begin(), recorded.end());
    std::rotate(wanted.begin() + 2, wanted.begin() + 4, wanted.begin() + 5);
    WideAccess access(scene);
    access.over_x = 4;
    access.over_z = 3;
    access.over = 8;
    const auto dealt = blast::walk_area(access, scene.area / 2, {});
    OA_CHECK(std::ranges::equal(access.calls, wanted));
    OA_CHECK(dealt.own == scene.own && dealt.other == scene.other);
}

/// A blast that covers no cell still reaches a unit past the edge.
void check_units_off_the_map() {
    const auto& scene = scene_named("left of the map");
    WideAccess access(scene);
    access.outside = 2;
    const auto dealt = blast::walk_area(access, scene.area / 2, {});
    const Call hit{Call::unit, 2, 0, 0, std::bit_cast<uint32_t>(1.0F)};
    OA_CHECK(access.calls == std::vector<Call>{hit});
    OA_CHECK(dealt.other == 11 && dealt.own == 0);
}
} // namespace

int main() {
    check_scenes();
    check_own_marks();
    check_more_units();
    check_units_off_the_map();
    return oa::test::check_exit_status();
}
