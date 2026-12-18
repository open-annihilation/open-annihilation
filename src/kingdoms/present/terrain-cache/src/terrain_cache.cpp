// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms terrain kept ready to draw.

#include "oa/kingdoms/present/terrain_cache.hpp"

#include "oa/formats/jpeg.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/platform/machine.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string_view>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace oa::kingdoms::present::terrain_cache {
namespace {

constexpr Budget kBudgets[] = {
    {Platform::macos, "macOS", 1610612736ull, 33333u, 500000u, 16384u, 34078720ull},
    {Platform::windows_x64, "Windows 64-bit", 1610612736ull, 33333u, 500000u, 16384u, 34078720ull},
    {Platform::windows_x86, "Windows 32-bit", 536870912ull, 33333u, 2000000u, 4096u, 8519680ull},
    {Platform::windows_arm64, "Windows ARM", 1610612736ull, 33333u, 500000u, 16384u, 34078720ull},
    {Platform::windows_xp, "Windows XP", 167772160ull, 33333u, 4000000u, 2048u, 4259840ull},
    {Platform::linux_x64, "Linux 64-bit", 1610612736ull, 33333u, 500000u, 16384u, 34078720ull},
    {Platform::raspberry_pi_4, "Raspberry Pi 4", 402653184ull, 33333u, 2000000u, 4096u, 8519680ull},
    {Platform::raspberry_pi_2,
     "Raspberry Pi 2 and Pi 3",
     201326592ull,
     33333u,
     4000000u,
     2048u,
     4259840ull},
    {Platform::ios, "iOS", 536870912ull, 33333u, 2000000u, 8192u, 17039360ull},
    {Platform::ipados, "iPadOS", 536870912ull, 33333u, 2000000u, 8192u, 17039360ull},
    {Platform::steam_deck, "Steam Deck", 2147483648ull, 33333u, 500000u, 16384u, 34078720ull},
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

[[nodiscard]] uint16_t sample_at(
    const uint8_t* pixels,
    int32_t width,
    int32_t height,
    int32_t row_bytes,
    uint32_t components,
    std::span<const uint8_t> palette,
    int32_t x,
    int32_t y
) noexcept {
    if (x >= width || y >= height)
        return 0;
    if (!palette.empty()) {
        // One index per pixel into the palette's red, green, blue.
        const std::size_t colour =
            std::size_t{3} * pixels[static_cast<std::ptrdiff_t>(y) * row_bytes + x];
        return core::picture_sample(
            palette[colour], palette[colour + 1], palette[colour + 2], true
        );
    }
    const uint8_t* pixel = pixels + static_cast<std::ptrdiff_t>(y) * row_bytes +
                           static_cast<std::ptrdiff_t>(x) * static_cast<std::ptrdiff_t>(components);
    if (components != 3)
        return core::picture_sample(pixel[0], pixel[0], pixel[0], true);
    return core::picture_sample(pixel[0], pixel[1], pixel[2], true);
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

namespace {

Platform& test_platform() noexcept {
    static Platform value = Platform::count;
    return value;
}

bool& test_whole_map() noexcept {
    static bool value = false;
    return value;
}

} // namespace

void force_host_platform_for_test(Platform platform) noexcept {
    test_platform() = platform;
}

void upload_whole_map_for_test() noexcept {
    test_whole_map() = true;
}

bool whole_map_upload_for_test() noexcept {
    return test_whole_map();
}

Platform host_platform() noexcept {
    if (static_cast<uint32_t>(test_platform()) < static_cast<uint32_t>(Platform::count))
        return test_platform();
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

uint32_t slots_for(uint32_t asked) noexcept {
    const uint32_t cap = budget_for(host_platform()).cache_units;
    return asked < cap ? asked : cap;
}

Cache::Cache(uint32_t capacity_units) {
    if (capacity_units > max_cache_units)
        stop("terrain cache holds at most 65536 graphic units");
    capacity_ = capacity_units;
    slots_.resize(capacity_units);
}

uint32_t Cache::slot_bytes() noexcept {
    return static_cast<uint32_t>(sizeof(Slot));
}

uint32_t Cache::capacity() const noexcept {
    return capacity_;
}

uint32_t Cache::resident_units() const noexcept {
    return resident_;
}

uint64_t Cache::resident_bytes() const noexcept {
    return static_cast<uint64_t>(resident_) * sample_bytes_per_unit;
}

uint64_t Cache::reserved_bytes() const noexcept {
    return static_cast<uint64_t>(slots_.size()) * sizeof(Slot);
}

int32_t Cache::locate(uint32_t texture, uint8_t column, uint8_t row) const noexcept {
    for (uint32_t index = 0; index != capacity_; ++index) {
        const Slot& slot = slots_[index];
        if (slot.occupied == 1 && slot.texture == texture && slot.column == column &&
            slot.row == row)
            return static_cast<int32_t>(index);
    }
    return -1;
}

uint32_t Cache::next_stamp() noexcept {
    const uint32_t stamp = next_stamp_;
    ++next_stamp_;
    return stamp;
}

void Cache::touch(uint32_t slot_index) noexcept {
    slots_[slot_index].stamp = next_stamp();
}

uint32_t Cache::acquire() {
    if (resident_ < capacity_) {
        for (uint32_t index = 0; index != capacity_; ++index) {
            if (slots_[index].occupied == 0)
                return index;
        }
    }
    uint32_t victim = capacity_;
    uint32_t oldest = 0;
    bool found = false;
    for (uint32_t index = 0; index != capacity_; ++index) {
        const Slot& slot = slots_[index];
        if (slot.occupied == 1 && (!found || slot.stamp < oldest)) {
            found = true;
            oldest = slot.stamp;
            victim = index;
        }
    }
    slots_[victim].occupied = 0;
    if (resident_ != 0)
        --resident_;
    return victim;
}

void Cache::install(
    uint32_t slot_index,
    GraphicCell cell,
    const uint8_t* pixels,
    int32_t width,
    int32_t height,
    int32_t row_bytes,
    uint32_t components,
    std::span<const uint8_t> palette
) {
    Slot& slot = slots_[slot_index];
    const int32_t origin_x =
        static_cast<int32_t>(cell.column) * static_cast<int32_t>(graphic_unit_pixels);
    const int32_t origin_y =
        static_cast<int32_t>(cell.row) * static_cast<int32_t>(graphic_unit_pixels);
    for (int32_t y = 0; y != static_cast<int32_t>(graphic_unit_pixels); ++y) {
        for (int32_t x = 0; x != static_cast<int32_t>(graphic_unit_pixels); ++x) {
            const std::size_t at =
                static_cast<std::size_t>(y) * graphic_unit_pixels + static_cast<std::size_t>(x);
            slot.samples[at] = sample_at(
                pixels, width, height, row_bytes, components, palette, origin_x + x, origin_y + y
            );
        }
    }
    slot.texture = cell.texture_name;
    slot.column = cell.column;
    slot.row = cell.row;
    slot.occupied = 1;
    slot.stamp = next_stamp();
    ++resident_;
}

void Cache::finish(Result& result) const noexcept {
    result.resident_units = resident_;
    result.resident_bytes = resident_bytes();
    result.reserved_bytes = reserved_bytes();
}

const uint16_t* Cache::find(GraphicCell cell) const noexcept {
    const int32_t slot = locate(cell.texture_name, cell.column, cell.row);
    if (slot == -1)
        return nullptr;
    return slots_[static_cast<std::size_t>(slot)].samples;
}

Cache::Result Cache::fill(
    std::span<const GraphicCell> cells,
    TextureSource source,
    void* context,
    std::span<const uint8_t> palette
) {
    Result result;
    if (cells.empty()) {
        finish(result);
        return result;
    }
    if (source == nullptr)
        stop("terrain cache has no picture source");
    if (capacity_ == 0) {
        result.units_refused = static_cast<uint32_t>(cells.size());
        finish(result);
        return result;
    }

    struct Group {
        uint32_t texture = 0;
        std::vector<uint32_t> cells{};
    };

    std::vector<Group> groups;
    for (uint32_t index = 0; index != static_cast<uint32_t>(cells.size()); ++index) {
        const GraphicCell cell = cells[index];
        const int32_t kept = locate(cell.texture_name, cell.column, cell.row);
        if (kept >= 0) {
            touch(static_cast<uint32_t>(kept));
            ++result.units_reused;
            continue;
        }
        Group* group = nullptr;
        for (Group& candidate : groups) {
            if (candidate.texture == cell.texture_name) {
                group = &candidate;
                break;
            }
        }
        if (group == nullptr) {
            groups.push_back(Group{cell.texture_name, {}});
            group = &groups.back();
        }
        group->cells.push_back(index);
    }

    for (const Group& group : groups) {
        std::vector<uint8_t> bytes;
        if (!source(context, group.texture, bytes)) {
            result.units_refused += static_cast<uint32_t>(group.cells.size());
            continue;
        }
        const auto decoded = oa::formats::jpeg::decode(bytes, palette);
        if (decoded.error != oa::formats::jpeg::Error::none) {
            result.units_refused += static_cast<uint32_t>(group.cells.size());
            continue;
        }
        // With a palette a colour picture is one index per pixel, and a grey
        // one is levels of a ramp that is not the palette.
        const bool colour_ok = decoded.picture.color_components == 3 ||
                               (decoded.picture.color_components == 1 && palette.empty());
        const uint32_t pixel_bytes = palette.empty() ? decoded.picture.color_components : 1;
        const bool row_ok = decoded.picture.bytes_per_row >= decoded.picture.width * pixel_bytes;
        if (!colour_ok || !row_ok) {
            result.units_refused += static_cast<uint32_t>(group.cells.size());
            continue;
        }
        ++result.decoded_pictures;
        for (const uint32_t cell_index : group.cells) {
            const GraphicCell cell = cells[cell_index];
            const int32_t already = locate(cell.texture_name, cell.column, cell.row);
            if (already >= 0) {
                touch(static_cast<uint32_t>(already));
                ++result.units_reused;
                continue;
            }
            const uint32_t slot = acquire();
            install(
                slot,
                cell,
                decoded.picture.pixels.data(),
                static_cast<int32_t>(decoded.picture.width),
                static_cast<int32_t>(decoded.picture.height),
                static_cast<int32_t>(decoded.picture.bytes_per_row),
                decoded.picture.color_components,
                palette
            );
            ++result.units_stored;
        }
    }
    finish(result);
    return result;
}

} // namespace oa::kingdoms::present::terrain_cache
