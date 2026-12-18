// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Graphic units kept from a JPEG, and the platform budgets those units sit inside.

#include "oa/kingdoms/present/terrain_cache.hpp"

#include "oa/platform/machine.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace cache = oa::kingdoms::present::terrain_cache;

namespace {

/// A 24 by 8 picture: eight columns of black, eight of white and eight of grey 128.
constexpr uint8_t kBlocks[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xdb, 0x00, 0x43, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xc0,
    0x00, 0x11, 0x08, 0x00, 0x08, 0x00, 0x18, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xff, 0xc4, 0x00, 0x15, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0b, 0x0a, 0xff, 0xc4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xc4,
    0x00, 0x14, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xff, 0xc4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01,
    0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3f, 0x00, 0x3f, 0xf0, 0x3f, 0xc0, 0x20, 0x1c, 0x1f, 0xff,
    0xd9,
};

/// An 8 by 8 picture of one grey channel at level 200.

/// An 8 by 8 red picture. The file rounds full red to 254, and the sample of
/// that red is 0xfc00. Repeating the red byte for green and blue is 0xffdf.
constexpr uint8_t kRed[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xdb, 0x00, 0x43, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xc0,
    0x00, 0x11, 0x08, 0x00, 0x08, 0x00, 0x08, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xff, 0xc4, 0x00, 0x1f, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0a, 0x0b, 0xff, 0xc4, 0x00, 0xb5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05,
    0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7d, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23,
    0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a,
    0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7,
    0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5,
    0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1,
    0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa, 0xff, 0xc4, 0x00, 0x1f, 0x01, 0x00, 0x03,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0xff, 0xc4, 0x00, 0xb5, 0x11, 0x00,
    0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00,
    0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13,
    0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0, 0x15,
    0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26, 0x27,
    0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88,
    0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6,
    0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4,
    0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe2,
    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9,
    0xfa, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3f, 0x00, 0xfc,
    0x5f, 0xaf, 0xf2, 0x9c, 0xff, 0x00, 0xbf, 0x83, 0xff, 0xd9,
};

constexpr uint8_t kGrey[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xc0, 0x00, 0x0b, 0x08, 0x00, 0x08,
    0x00, 0x08, 0x01, 0x01, 0x11, 0x00, 0xff, 0xc4, 0x00, 0x14, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0xff, 0xc4, 0x00, 0x14,
    0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3f, 0x00, 0x48, 0x0f, 0xff, 0xd9,
};

struct Held {
    std::span<const uint8_t> jpeg{};
    int calls = 0;
    bool fail = false;
};

bool supply(void* context, uint32_t /*texture_name*/, std::vector<uint8_t>& bytes) {
    auto* held = static_cast<Held*>(context);
    ++held->calls;
    if (held->fail)
        return false;
    bytes.assign(held->jpeg.begin(), held->jpeg.end());
    return true;
}

struct Expect {
    cache::Platform platform{};
    const char* name = "";
    uint64_t peak = 0;
    uint32_t frame = 0;
    uint32_t view = 0;
    uint32_t units = 0;
    uint64_t cache_bytes = 0;
};

void platform_targets_and_slot_sizes() {
    OA_CHECK(cache::graphic_unit_pixels == 32u);
    OA_CHECK(cache::samples_per_unit == 1024u);
    OA_CHECK(cache::sample_bytes_per_unit == 2048u);
    OA_CHECK(cache::max_cache_units == 65536u);
    OA_CHECK(cache::castle_whole_picture_bytes == 151519232ull);
    OA_CHECK(cache::scenario_players == 8u);
    OA_CHECK(cache::scenario_units_per_player == 500u);
    OA_CHECK(cache::scenario_unit_slots == 4000u);
    OA_CHECK(cache::scenario_bytes_per_unit == 8192u);
    OA_CHECK(cache::scenario_unit_bytes == 32768000ull);
    OA_CHECK(cache::presentation_width == 1920u);
    OA_CHECK(cache::presentation_height == 1080u);
    OA_CHECK(cache::presentation_bytes == 12441600ull);
    OA_CHECK(cache::jpeg_scratch_bytes == 3145728ull);
    OA_CHECK(cache::Cache::slot_bytes() == 2064u);
    const cache::Budget blank{};
    OA_CHECK(blank.peak_bytes == 0u);
    OA_CHECK(blank.frame_microseconds == 0u);
    OA_CHECK(blank.view_decode_microseconds == 0u);
    OA_CHECK(blank.cache_units == 0u);
    OA_CHECK(blank.cache_bytes == 0u);
    const cache::Cache::Result fresh{};
    OA_CHECK(fresh.decoded_pictures == 0u);
    OA_CHECK(fresh.units_stored == 0u);
    OA_CHECK(fresh.units_reused == 0u);
    OA_CHECK(fresh.units_refused == 0u);
    OA_CHECK(fresh.resident_units == 0u);
    OA_CHECK(fresh.resident_bytes == 0u);
    OA_CHECK(fresh.reserved_bytes == 0u);
    const Expect rows[] = {
        {cache::Platform::macos, "macOS", 1610612736ull, 33333u, 500000u, 16384u, 34078720ull},
        {cache::Platform::windows_x64,
         "Windows 64-bit",
         1610612736ull,
         33333u,
         500000u,
         16384u,
         34078720ull},
        {cache::Platform::windows_x86,
         "Windows 32-bit",
         536870912ull,
         33333u,
         2000000u,
         4096u,
         8519680ull},
        {cache::Platform::windows_arm64,
         "Windows ARM",
         1610612736ull,
         33333u,
         500000u,
         16384u,
         34078720ull},
        {cache::Platform::windows_xp,
         "Windows XP",
         167772160ull,
         33333u,
         4000000u,
         2048u,
         4259840ull},
        {cache::Platform::linux_x64,
         "Linux 64-bit",
         1610612736ull,
         33333u,
         500000u,
         16384u,
         34078720ull},
        {cache::Platform::raspberry_pi_4,
         "Raspberry Pi 4",
         402653184ull,
         33333u,
         2000000u,
         4096u,
         8519680ull},
        {cache::Platform::raspberry_pi_2,
         "Raspberry Pi 2 and Pi 3",
         201326592ull,
         33333u,
         4000000u,
         2048u,
         4259840ull},
        {cache::Platform::ios, "iOS", 536870912ull, 33333u, 2000000u, 8192u, 17039360ull},
        {cache::Platform::ipados, "iPadOS", 536870912ull, 33333u, 2000000u, 8192u, 17039360ull},
        {cache::Platform::steam_deck,
         "Steam Deck",
         2147483648ull,
         33333u,
         500000u,
         16384u,
         34078720ull},
    };
    OA_CHECK(cache::budgets().size() == sizeof rows / sizeof rows[0]);
    for (const Expect& row : rows) {
        const cache::Budget& budget = cache::budget_for(row.platform);
        OA_CHECK(budget.platform == row.platform);
        OA_CHECK(budget.name != nullptr && std::strcmp(budget.name, row.name) == 0);
        OA_CHECK(budget.peak_bytes == row.peak);
        OA_CHECK(budget.frame_microseconds == row.frame);
        OA_CHECK(budget.view_decode_microseconds == row.view);
        OA_CHECK(budget.cache_units == row.units);
        OA_CHECK(budget.cache_bytes == row.cache_bytes);
        OA_CHECK(budget.cache_bytes < cache::castle_whole_picture_bytes);
        cache::Cache store(budget.cache_units);
        OA_CHECK(store.capacity() == row.units);
        OA_CHECK(store.resident_units() == 0u);
        OA_CHECK(
            store.reserved_bytes() == static_cast<uint64_t>(row.units) * cache::Cache::slot_bytes()
        );
    }
}

void the_view_stays_inside_the_machine_cache() {
    const cache::Platform host = cache::host_platform();
    const cache::Budget& budget = cache::budget_for(host);
    OA_CHECK(cache::slots_for(1) == 1u);
    OA_CHECK(cache::slots_for(budget.cache_units) == budget.cache_units);
    OA_CHECK(cache::slots_for(budget.cache_units + 1u) == budget.cache_units);
    OA_CHECK(
        cache::platform_for_pi_model("Raspberry Pi 4 Model B Rev 1.4") ==
        cache::Platform::raspberry_pi_4
    );
    OA_CHECK(
        cache::platform_for_pi_model("Raspberry Pi 2 Model B Rev 1.1") ==
        cache::Platform::raspberry_pi_2
    );
    OA_CHECK(cache::platform_for_linux(false, false, "") == cache::Platform::linux_x64);
    OA_CHECK(
        cache::platform_for_linux(false, true, "Raspberry Pi 4 Model B Rev 1.4") ==
        cache::Platform::raspberry_pi_4
    );
    OA_CHECK(cache::platform_for_linux(true, false, "") == cache::Platform::steam_deck);
#if defined(__linux__)
    if (!oa::platform::running_on_raspberry_pi() &&
        oa::platform::running_steam_deck_model() == oa::platform::SteamDeckModel::none)
        OA_CHECK(host == cache::Platform::linux_x64);
#elif defined(_WIN32)
    if (oa::platform::running_on_windows_before_vista())
        OA_CHECK(host == cache::Platform::windows_xp);
#elif defined(__APPLE__)
#if TARGET_OS_IOS
    OA_CHECK(host == cache::Platform::ios);
#else
    OA_CHECK(host == cache::Platform::macos);
#endif
#endif
}

void black_white_and_grey() {
    Held held{kBlocks, 0, false};
    cache::Cache store(4);
    const cache::GraphicCell cell{1u, 0, 0, 0};
    const cache::Cache::Result result = store.fill(std::span{&cell, 1}, supply, &held);
    OA_CHECK(result.decoded_pictures == 1u);
    OA_CHECK(result.units_stored == 1u);
    OA_CHECK(result.units_reused == 0u);
    OA_CHECK(result.units_refused == 0u);
    OA_CHECK(result.resident_units == 1u);
    OA_CHECK(result.resident_bytes == cache::sample_bytes_per_unit);
    OA_CHECK(result.reserved_bytes == store.reserved_bytes());
    OA_CHECK(result.reserved_bytes == 4ull * cache::Cache::slot_bytes());
    OA_CHECK(held.calls == 1);
    const uint16_t* samples = store.find(cell);
    OA_CHECK(samples != nullptr);
    if (samples == nullptr)
        return;
    OA_CHECK(samples[0] == 0x8000);
    OA_CHECK(samples[7] == 0x8000);
    OA_CHECK(samples[8] == 0xffff);
    OA_CHECK(samples[15] == 0xffff);
    OA_CHECK(samples[16] == 0xc210);
    OA_CHECK(samples[23] == 0xc210);
    OA_CHECK(samples[24] == 0);
    OA_CHECK(samples[7 * 32] == 0x8000);
    OA_CHECK(samples[8 * 32] == 0);
    OA_CHECK(store.find(cache::GraphicCell{2u, 0, 0, 0}) == nullptr);
}

void a_second_request_does_not_decode() {
    Held held{kBlocks, 0, false};
    cache::Cache store(2);
    const cache::GraphicCell cell{7u, 0, 0, 0};
    OA_CHECK(store.fill(std::span{&cell, 1}, supply, &held).decoded_pictures == 1u);
    const cache::Cache::Result again = store.fill(std::span{&cell, 1}, supply, &held);
    OA_CHECK(again.decoded_pictures == 0u);
    OA_CHECK(again.units_stored == 0u);
    OA_CHECK(again.units_reused == 1u);
    OA_CHECK(held.calls == 1);
    const cache::GraphicCell pair[] = {cell, cell};
    Held fresh{kBlocks, 0, false};
    cache::Cache once(2);
    const cache::Cache::Result both = once.fill(pair, supply, &fresh);
    OA_CHECK(both.decoded_pictures == 1u);
    OA_CHECK(both.units_stored == 1u);
    OA_CHECK(both.units_reused == 1u);
    OA_CHECK(fresh.calls == 1);
}

void a_full_cache_drops_the_older_unit() {
    Held held{kBlocks, 0, false};
    cache::Cache store(1);
    const cache::GraphicCell older{1u, 0, 0, 0};
    const cache::GraphicCell newer{2u, 0, 0, 0};
    OA_CHECK(store.fill(std::span{&older, 1}, supply, &held).resident_units == 1u);
    const cache::Cache::Result result = store.fill(std::span{&newer, 1}, supply, &held);
    OA_CHECK(result.units_stored == 1u);
    OA_CHECK(result.resident_units == 1u);
    OA_CHECK(result.decoded_pictures == 1u);
    OA_CHECK(store.find(older) == nullptr);
    const uint16_t* samples = store.find(newer);
    OA_CHECK(samples != nullptr && samples[0] == 0x8000);
    const uint64_t reserved = store.reserved_bytes();
    OA_CHECK(store.fill(std::span{&older, 1}, supply, &held).resident_units == 1u);
    OA_CHECK(store.find(newer) == nullptr);
    OA_CHECK(store.find(older) != nullptr);
    OA_CHECK(store.reserved_bytes() == reserved);
}

void a_missing_or_broken_picture_is_refused() {
    Held missing{kBlocks, 0, true};
    cache::Cache store(2);
    const cache::GraphicCell cell{4u, 0, 0, 0};
    const cache::Cache::Result refused = store.fill(std::span{&cell, 1}, supply, &missing);
    OA_CHECK(refused.units_refused == 1u);
    OA_CHECK(refused.decoded_pictures == 0u);
    OA_CHECK(refused.resident_units == 0u);
    OA_CHECK(store.find(cell) == nullptr);
    const uint8_t junk[] = {1, 2, 3};
    Held broken{junk, 0, false};
    const cache::Cache::Result bad = store.fill(std::span{&cell, 1}, supply, &broken);
    OA_CHECK(bad.units_refused == 1u);
    OA_CHECK(bad.decoded_pictures == 0u);
    OA_CHECK(store.resident_units() == 0u);
}

void an_empty_request_keeps_what_is_there() {
    cache::Cache empty(0);
    const cache::GraphicCell cell{1u, 0, 0, 0};
    Held held{kBlocks, 0, false};
    const cache::Cache::Result none = empty.fill(std::span{&cell, 1}, supply, &held);
    OA_CHECK(none.units_refused == 1u);
    OA_CHECK(none.reserved_bytes == 0u);
    OA_CHECK(held.calls == 0);
    cache::Cache store(2);
    const std::span<const cache::GraphicCell> empty_cells;
    OA_CHECK(store.fill(empty_cells, supply, &held).decoded_pictures == 0u);
    OA_CHECK(store.fill(std::span{&cell, 1}, supply, &held).units_stored == 1u);
    const uint32_t resident = store.resident_units();
    OA_CHECK(store.fill(empty_cells, supply, &held).resident_units == resident);
}

void one_picture_fills_two_units() {
    Held held{kBlocks, 0, false};
    cache::Cache store(4);
    const cache::GraphicCell cells[] = {{3u, 0, 0, 0}, {3u, 1, 0, 0}};
    const cache::Cache::Result result = store.fill(cells, supply, &held);
    OA_CHECK(result.decoded_pictures == 1u);
    OA_CHECK(result.units_stored == 2u);
    OA_CHECK(result.units_reused == 0u);
    OA_CHECK(held.calls == 1);
    const uint16_t* left = store.find(cells[0]);
    const uint16_t* right = store.find(cells[1]);
    OA_CHECK(left != nullptr && right != nullptr && left != right);
    if (left == nullptr || right == nullptr)
        return;
    OA_CHECK(left[0] == 0x8000);
    OA_CHECK(right[0] == 0);
}

void two_pictures_can_share_a_corner() {
    Held held{kBlocks, 0, false};
    cache::Cache store(2);
    const cache::GraphicCell first{5u, 0, 0, 0};
    const cache::GraphicCell second{6u, 0, 0, 0};
    OA_CHECK(store.fill(std::span{&first, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.fill(std::span{&second, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.find(first) != nullptr);
    OA_CHECK(store.find(second) != nullptr);
    OA_CHECK(store.find(first) != store.find(second));
    OA_CHECK(store.resident_units() == 2u);
}

void a_touched_unit_outlives_an_older_one() {
    Held held{kBlocks, 0, false};
    cache::Cache store(2);
    const cache::GraphicCell first{1u, 0, 0, 0};
    const cache::GraphicCell second{1u, 1, 0, 0};
    const cache::GraphicCell third{2u, 0, 1, 0};
    OA_CHECK(store.fill(std::span{&first, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.fill(std::span{&second, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.fill(std::span{&first, 1}, supply, &held).units_reused == 1u);
    OA_CHECK(store.fill(std::span{&third, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.find(first) != nullptr);
    OA_CHECK(store.find(second) == nullptr);
    OA_CHECK(store.find(third) != nullptr);
    OA_CHECK(store.resident_units() == 2u);
}

void the_oldest_of_three_is_dropped() {
    Held held{kBlocks, 0, false};
    cache::Cache store(3);
    const cache::GraphicCell first{1u, 0, 0, 0};
    const cache::GraphicCell second{1u, 1, 0, 0};
    const cache::GraphicCell third{1u, 0, 1, 0};
    const cache::GraphicCell fourth{2u, 2, 2, 0};
    OA_CHECK(store.fill(std::span{&first, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.fill(std::span{&second, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.fill(std::span{&third, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.fill(std::span{&fourth, 1}, supply, &held).units_stored == 1u);
    OA_CHECK(store.find(first) == nullptr);
    OA_CHECK(store.find(second) != nullptr);
    OA_CHECK(store.find(third) != nullptr);
    OA_CHECK(store.find(fourth) != nullptr);
    OA_CHECK(store.resident_units() == 3u);
}

void a_red_picture_keeps_its_channels() {
    Held held{kRed, 0, false};
    cache::Cache store(1);
    const cache::GraphicCell cell{8u, 0, 0, 0};
    const cache::Cache::Result result = store.fill(std::span{&cell, 1}, supply, &held);
    OA_CHECK(result.decoded_pictures == 1u);
    OA_CHECK(result.units_stored == 1u);
    OA_CHECK(result.units_refused == 0u);
    const uint16_t* samples = store.find(cell);
    OA_CHECK(samples != nullptr);
    if (samples == nullptr)
        return;
    OA_CHECK(samples[0] == 0xfc00);
    OA_CHECK(samples[7] == 0xfc00);
    OA_CHECK(samples[8] == 0);
}

void a_grey_picture_uses_its_one_channel() {
    Held held{kGrey, 0, false};
    cache::Cache store(1);
    const cache::GraphicCell cell{9u, 0, 0, 0};
    const cache::Cache::Result result = store.fill(std::span{&cell, 1}, supply, &held);
    OA_CHECK(result.decoded_pictures == 1u);
    OA_CHECK(result.units_stored == 1u);
    OA_CHECK(result.units_refused == 0u);
    const uint16_t* samples = store.find(cell);
    OA_CHECK(samples != nullptr);
    if (samples == nullptr)
        return;
    OA_CHECK(samples[0] == 0xe739);
    OA_CHECK(samples[7] == 0xe739);
    OA_CHECK(samples[8] == 0);
}

/// With a palette a unit keeps the palette's colours, not the picture's own.
void a_palette_gives_its_own_colours() {
    // Every colour green except colour 7, the one nearest the picture's red.
    std::vector<uint8_t> palette(768);
    for (std::size_t colour = 0; colour != 256; ++colour)
        palette[colour * 3 + 1] = 255;
    palette[21] = 248;
    palette[22] = 16;
    palette[23] = 8;
    Held held{kRed, 0, false};
    cache::Cache store(1);
    const cache::GraphicCell cell{8u, 0, 0, 0};
    const cache::Cache::Result result = store.fill(std::span{&cell, 1}, supply, &held, palette);
    OA_CHECK(result.units_stored == 1u);
    OA_CHECK(result.units_refused == 0u);
    const uint16_t* samples = store.find(cell);
    OA_CHECK(samples != nullptr);
    if (samples == nullptr)
        return;
    OA_CHECK(samples[0] == 0xfc41);
    OA_CHECK(samples[7] == 0xfc41);
    OA_CHECK(samples[7 * 32 + 7] == 0xfc41);
    OA_CHECK(samples[8] == 0);

    // A grey picture has no colours to match, and a palette of another size is refused.
    Held grey{kGrey, 0, false};
    cache::Cache other(1);
    const cache::GraphicCell grey_cell{9u, 0, 0, 0};
    OA_CHECK(other.fill(std::span{&grey_cell, 1}, supply, &grey, palette).units_refused == 1u);
    palette.pop_back();
    Held again{kRed, 0, false};
    OA_CHECK(other.fill(std::span{&cell, 1}, supply, &again, palette).units_refused == 1u);
}

void the_largest_cache_is_reserved() {
    cache::Cache store(cache::max_cache_units);
    OA_CHECK(store.capacity() == cache::max_cache_units);
    OA_CHECK(store.resident_units() == 0u);
    OA_CHECK(
        store.reserved_bytes() ==
        static_cast<uint64_t>(cache::max_cache_units) * cache::Cache::slot_bytes()
    );
}

#ifndef _WIN32
void expect_abort(void (*call)()) {
    std::fflush(nullptr);
    const pid_t child = fork();
    OA_CHECK(child >= 0);
    if (child < 0)
        return;
    if (child == 0) {
        call();
        _exit(0);
    }
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void ask_for_one_unit_past_the_limit() {
    cache::Cache store(cache::max_cache_units + 1u);
}

void ask_for_a_platform_the_table_does_not_name() {
    (void)cache::budget_for(cache::Platform::count);
}
#endif

} // namespace

int main() {
    platform_targets_and_slot_sizes();
    the_view_stays_inside_the_machine_cache();
    black_white_and_grey();
    a_second_request_does_not_decode();
    a_full_cache_drops_the_older_unit();
    a_missing_or_broken_picture_is_refused();
    an_empty_request_keeps_what_is_there();
    one_picture_fills_two_units();
    two_pictures_can_share_a_corner();
    a_touched_unit_outlives_an_older_one();
    the_oldest_of_three_is_dropped();
    a_red_picture_keeps_its_channels();
    a_grey_picture_uses_its_one_channel();
    a_palette_gives_its_own_colours();
    the_largest_cache_is_reserved();
#ifndef _WIN32
    expect_abort(ask_for_one_unit_past_the_limit);
    expect_abort(ask_for_a_platform_the_table_does_not_name);
#endif
    return oa::test::check_exit_status();
}
