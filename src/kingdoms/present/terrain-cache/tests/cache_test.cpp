// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground sections kept within a budget, and what each machine allows a battle.

#include "oa/kingdoms/present/terrain_cache.hpp"

#include "oa/platform/machine.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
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

struct Expect {
    cache::Platform platform{};
    const char* name = "";
    uint64_t peak = 0;
    uint32_t frame = 0;
    uint32_t view = 0;
};

void platform_targets() {
    const cache::Budget blank{};
    OA_CHECK(blank.peak_bytes == 0u);
    OA_CHECK(blank.frame_microseconds == 0u);
    OA_CHECK(blank.view_decode_microseconds == 0u);
    const Expect rows[] = {
        {cache::Platform::macos, "macOS", 1610612736ull, 33333u, 500000u},
        {cache::Platform::windows_x64, "Windows 64-bit", 1610612736ull, 33333u, 500000u},
        {cache::Platform::windows_x86, "Windows 32-bit", 536870912ull, 33333u, 2000000u},
        {cache::Platform::windows_arm64, "Windows ARM", 1610612736ull, 33333u, 500000u},
        {cache::Platform::windows_xp, "Windows XP", 268435456ull, 33333u, 4000000u},
        {cache::Platform::linux_x64, "Linux 64-bit", 1610612736ull, 33333u, 500000u},
        {cache::Platform::raspberry_pi_4, "Raspberry Pi 4", 402653184ull, 33333u, 2000000u},
        {cache::Platform::raspberry_pi_2,
         "Raspberry Pi 2 and Pi 3",
         201326592ull,
         33333u,
         4000000u},
        {cache::Platform::ios, "iOS", 536870912ull, 33333u, 2000000u},
        {cache::Platform::ipados, "iPadOS", 536870912ull, 33333u, 2000000u},
        {cache::Platform::steam_deck, "Steam Deck", 2147483648ull, 33333u, 500000u},
    };
    OA_CHECK(cache::budgets().size() == sizeof rows / sizeof rows[0]);
    for (const Expect& row : rows) {
        const cache::Budget& budget = cache::budget_for(row.platform);
        OA_CHECK(budget.platform == row.platform);
        OA_CHECK(budget.name != nullptr && std::strcmp(budget.name, row.name) == 0);
        OA_CHECK(budget.peak_bytes == row.peak);
        OA_CHECK(budget.frame_microseconds == row.frame);
        OA_CHECK(budget.view_decode_microseconds == row.view);
    }
}

/// The machine's own row, and its budget as the shared one gives it.
void the_host_has_a_row_and_a_budget() {
    const cache::Platform host = cache::host_platform();
    oa::platform::SystemMemorySample memory{};
    (void)oa::platform::sample_system_memory(&memory);
    OA_CHECK(
        cache::machine_terrain_budget() == oa::present::gpu_world::terrain_budget(memory.physical)
    );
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

/// A map of eight sections whose textures are numbered as they are made.
struct Map {
    std::vector<oa::kingdoms::KingdomsTerrainTile> sections{8};
    std::vector<uint32_t> loaded{};
    std::vector<uint32_t> released{};
    uint32_t missing{100}; ///< the name of a section without a picture
    cache::SectionCache cache{};

    explicit Map(uint64_t budget_sections) {
        for (uint32_t i = 0; i < sections.size(); ++i)
            sections[i].texture_name = i;
        cache::SectionHooks hooks{};
        hooks.context = this;
        hooks.load = [](
                         void* context, const oa::kingdoms::KingdomsTerrainTile& section
                     ) -> oa::kingdoms::oa_ref32 {
            auto& map = *static_cast<Map*>(context);
            const uint32_t name = section.texture_name;
            if (name == map.missing)
                return 0;
            map.loaded.push_back(name);
            return name + 1;
        };
        hooks.release = [](void* context, oa::kingdoms::oa_ref32 texture) {
            static_cast<Map*>(context)->released.push_back(texture - 1);
        };
        cache.open(sections, budget_sections * cache::section_bytes, hooks);
    }

    Map(const Map&) = delete;
    Map& operator=(const Map&) = delete;

    /// Draws one view of some sections.
    void view(std::initializer_list<uint32_t> drawn) {
        cache.begin_view();
        for (const auto section : drawn)
            OA_CHECK(cache.keep(section) == section + 1);
        for (const auto section : drawn)
            OA_CHECK(sections[section].texture == section + 1);
    }
};

using Names = std::vector<uint32_t>;

void a_section_is_loaded_once() {
    Map map(4);
    map.view({0, 1});
    map.view({1, 0});
    OA_CHECK((map.loaded == Names{0, 1}) && map.released.empty());
    OA_CHECK(map.cache.loads() == 2 && map.cache.drops() == 0);
    OA_CHECK(map.cache.kept_bytes() == 2 * 65536 && map.cache.budget() == 4 * 65536);
}

void the_section_unused_longest_goes_first() {
    Map map(3);
    map.view({0, 1, 2});
    // Section 0 was loaded first, but the last view drew it.
    map.view({0});
    map.view({3});
    OA_CHECK(map.released == Names{1});
    OA_CHECK(map.sections[1].texture == 0);
    OA_CHECK(map.cache.kept_bytes() == map.cache.budget() && map.cache.drops() == 1);
}

void a_view_past_the_budget_stays_whole() {
    Map map(2);
    map.view({0, 1, 2, 3});
    OA_CHECK(map.released.empty() && map.cache.kept_bytes() == 4 * 65536);
    // The next view gives back what is over, and keeps what it shares.
    map.view({3, 4});
    OA_CHECK((map.released == Names{0, 1, 2}));
    OA_CHECK(map.cache.kept_bytes() == map.cache.budget());
}

void a_borrowed_section_does_not_displace_the_view() {
    Map map(3);
    map.view({0, 1});
    for (const uint32_t section : {5, 6, 7})
        OA_CHECK(map.cache.borrow(section) == section + 1);
    OA_CHECK((map.released == Names{5, 6}));
    OA_CHECK(map.sections[0].texture && map.sections[1].texture);
}

void a_missing_picture_is_not_kept() {
    Map map(2);
    map.missing = 3;
    OA_CHECK(map.cache.borrow(3) == 0 && map.cache.borrow(8) == 0);
    OA_CHECK(map.cache.loads() == 0 && map.cache.kept_bytes() == 0);
}

void sections_loaded_with_the_map_count() {
    Map map(2);
    map.sections[0].texture = 1;
    map.sections[1].texture = 2;
    cache::SectionCache whole;
    whole.open(map.sections, 2 * cache::section_bytes, {});
    OA_CHECK(whole.kept_bytes() == 2 * 65536 && whole.keep(1) == 2 && whole.loads() == 0);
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

void draw_a_section_without_a_picture() {
    Map map(2);
    map.missing = 3;
    (void)map.cache.keep(3);
}

void ask_for_a_platform_the_table_does_not_name() {
    (void)cache::budget_for(cache::Platform::count);
}
#endif

} // namespace

int main() {
    platform_targets();
    the_host_has_a_row_and_a_budget();
    a_section_is_loaded_once();
    the_section_unused_longest_goes_first();
    a_view_past_the_budget_stays_whole();
    a_borrowed_section_does_not_displace_the_view();
    a_missing_picture_is_not_kept();
    sections_loaded_with_the_map_count();
#ifndef _WIN32
    expect_abort(draw_a_section_without_a_picture);
    expect_abort(ask_for_a_platform_the_table_does_not_name);
#endif
    return oa::test::check_exit_status();
}
