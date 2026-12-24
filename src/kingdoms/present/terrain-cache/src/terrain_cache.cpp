// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' ground sections kept ready to draw.

#include "oa/kingdoms/present/terrain_cache.hpp"

#include "oa/platform/machine.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <utility>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace oa::kingdoms::present::terrain_cache {
namespace {

constexpr Budget kBudgets[] = {
    {Platform::macos, "macOS", 1610612736ull, 33333u, 500000u},
    {Platform::windows_x64, "Windows 64-bit", 1610612736ull, 33333u, 500000u},
    {Platform::windows_x86, "Windows 32-bit", 536870912ull, 33333u, 2000000u},
    {Platform::windows_arm64, "Windows ARM", 1610612736ull, 33333u, 500000u},
    {Platform::windows_xp, "Windows XP", 268435456ull, 33333u, 4000000u},
    {Platform::linux_x64, "Linux 64-bit", 1610612736ull, 33333u, 500000u},
    {Platform::raspberry_pi_4, "Raspberry Pi 4", 402653184ull, 33333u, 2000000u},
    {Platform::raspberry_pi_2, "Raspberry Pi 2 and Pi 3", 201326592ull, 33333u, 4000000u},
    {Platform::ios, "iOS", 536870912ull, 33333u, 2000000u},
    {Platform::ipados, "iPadOS", 536870912ull, 33333u, 2000000u},
    {Platform::steam_deck, "Steam Deck", 2147483648ull, 33333u, 500000u},
};

static_assert(
    sizeof(kBudgets) / sizeof(kBudgets[0]) == static_cast<std::size_t>(Platform::count),
    "one budget per platform"
);

[[noreturn]] void stop(const char* text) noexcept {
    std::fprintf(stderr, "%s\n", text);
    std::fflush(stderr);
    std::abort();
}

} // namespace

std::span<const Budget> budgets() noexcept {
    return kBudgets;
}

const Budget& budget_for(Platform platform) noexcept {
    const auto index = static_cast<uint32_t>(platform);
    if (index >= static_cast<uint32_t>(Platform::count))
        stop("terrain cache has no budget for that platform");
    return kBudgets[index];
}

namespace {

/// The model text up to the first NUL.
std::string_view model_text(std::string_view model) noexcept {
    const auto end = model.find('\0');
    return end == std::string_view::npos ? model : model.substr(0, end);
}

/// True when the model is one of the smaller boards.
bool small_pi(std::string_view model) noexcept {
    return model.find("Pi 2") != std::string_view::npos ||
           model.find("Pi 3") != std::string_view::npos ||
           model.find("Zero") != std::string_view::npos ||
           model.find("Module 3") != std::string_view::npos ||
           model.find("Pi 1") != std::string_view::npos;
}

} // namespace

Platform platform_for_pi_model(std::string_view model) noexcept {
    return small_pi(model_text(model)) ? Platform::raspberry_pi_2 : Platform::raspberry_pi_4;
}

Platform platform_for_linux(bool steam_deck, bool raspberry_pi, std::string_view model) noexcept {
    if (steam_deck)
        return Platform::steam_deck;
    if (raspberry_pi)
        return platform_for_pi_model(model);
    return Platform::linux_x64;
}

Platform host_platform() noexcept {
#if defined(__APPLE__)
#if TARGET_OS_IOS
    return Platform::ios;
#else
    return Platform::macos;
#endif
#elif defined(_WIN32)
    if (oa::platform::running_on_windows_before_vista())
        return Platform::windows_xp;
#if defined(_M_ARM64) || defined(__aarch64__)
    return Platform::windows_arm64;
#elif defined(_M_IX86) || defined(__i386__)
    return Platform::windows_x86;
#else
    return Platform::windows_x64;
#endif
#else
    return platform_for_linux(
        oa::platform::running_steam_deck_model() != oa::platform::SteamDeckModel::none,
        oa::platform::running_on_raspberry_pi(),
        oa::platform::model_file_text(oa::platform::device_tree_model_path)
    );
#endif
}

uint64_t machine_terrain_budget() noexcept {
    oa::platform::SystemMemorySample memory{};
    // A machine that does not say how much it has takes the budget for one unknown.
    (void)oa::platform::sample_system_memory(&memory);
    return oa::present::gpu_world::terrain_budget(memory.physical);
}

void SectionCache::open(
    std::span<KingdomsTerrainTile> sections, uint64_t budget, SectionHooks hooks
) {
    *this = {};
    sections_ = sections;
    uses_.resize(sections.size());
    hooks_ = hooks;
    budget_ = budget;
    for (const auto& section : sections)
        kept_ += section.texture != 0;
}

void SectionCache::begin_view() noexcept {
    ++view_;
}

oa_ref32 SectionCache::keep(uint32_t section) {
    const auto texture = borrow(section);
    if (!texture) {
        if (!std::exchange(reported_, true))
            std::fprintf(
                stderr, "Ground section %u has no picture. Such ground stays black.\n", section
            );
        return 0;
    }
    uses_[section].view = view_;
    return texture;
}

oa_ref32 SectionCache::borrow(uint32_t section) {
    if (section >= sections_.size())
        return 0;
    auto& tile = sections_[section];
    if (!tile.texture) {
        if (!hooks_.load || !hooks_.release)
            stop("not implemented: ground section texture");
        while ((kept_ + 1) * section_bytes > budget_ && drop_oldest()) {
        }
        tile.texture = hooks_.load(hooks_.context, tile);
        if (!tile.texture)
            return 0;
        ++kept_;
        ++loads_;
    }
    uses_[section].at = ++clock_;
    return tile.texture;
}

bool SectionCache::drop_oldest() {
    auto oldest = sections_.size();
    for (std::size_t i = 0; i < sections_.size(); ++i) {
        if (!sections_[i].texture || uses_[i].view == view_)
            continue;
        if (oldest == sections_.size() || uses_[i].at < uses_[oldest].at)
            oldest = i;
    }
    if (oldest == sections_.size())
        return false;
    hooks_.release(hooks_.context, sections_[oldest].texture);
    sections_[oldest].texture = 0;
    --kept_;
    ++drops_;
    return true;
}

} // namespace oa::kingdoms::present::terrain_cache
