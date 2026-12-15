// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Decode time and cache memory for one heavy window of castle.tnt.
// The archives are opened before the clock starts. The clock covers decoding
// the window's JPEGs and storing the graphic units.

#include "oa/formats/hpi.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#ifdef _WIN32
#include "oa/platform/memory_status.hpp"
#include "oa/platform/system.hpp"
#else
#include <sys/resource.h>
#endif

#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cache = oa::kingdoms::present::terrain_cache;

namespace {

constexpr uint32_t kDataCells = 544;
constexpr uint32_t kGraphicSide = 272;
constexpr uint32_t kPixels = 8704;
constexpr uint32_t kOriginX = 12;
constexpr uint32_t kOriginY = 124;
constexpr uint32_t kWindowWidth = 32;
constexpr uint32_t kWindowHeight = 24;
constexpr uint32_t kTextures = 10;
constexpr uint32_t kUnits = 768;

uint64_t peak_bytes() {
#ifdef _WIN32
    oa::platform::MemorySample sample{};
    if (!oa::platform::sample_process_memory(nullptr, &sample))
        return 0;
    return sample.peak_working_set;
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0 || usage.ru_maxrss <= 0)
        return 0;
#ifdef __APPLE__
    return static_cast<uint64_t>(usage.ru_maxrss);
#else
    constexpr uint64_t kBytesPerKiB = 1024;
    return static_cast<uint64_t>(usage.ru_maxrss) * kBytesPerKiB;
#endif
#endif
}

uint64_t limit(const char* name, uint64_t fallback) {
    const std::optional<std::string> text = oa::platform::environment_value(name);
    if (!text)
        return fallback;
    const char* const value = text->data();
    const char* const end = value + text->size();
    uint64_t result = 0;
    const auto parsed = std::from_chars(value, end, result);
    OA_CHECK(parsed.ec == std::errc{} && parsed.ptr == end);
    return result;
}

struct Held {
    std::unordered_map<uint32_t, std::vector<uint8_t>> pictures;
};

bool supply(void* context, uint32_t texture_name, std::vector<uint8_t>& bytes) {
    auto* held = static_cast<Held*>(context);
    const auto found = held->pictures.find(texture_name);
    if (found == held->pictures.end())
        return false;
    bytes = found->second;
    return true;
}

std::string texture_path(uint32_t name) {
    char path[32];
    std::snprintf(path, sizeof path, "terrain/%08x.jpg", name);
    return path;
}

} // namespace

int main(int argc, char** argv) {
    const bool large = argc == 2 && std::string_view(argv[1]) == "--large";
    OA_CHECK(argc == 1 || large);
    const auto& target =
        cache::budget_for(large ? cache::Platform::macos : cache::Platform::raspberry_pi_4);
#ifdef OA_CASTLE_LINUX_CHECK
    // Headroom over the two farm measurements in kingdoms-budgets.md.
    constexpr uint64_t kMiB = 1024 * 1024;
    const auto decode_limit = limit("OA_CASTLE_DECODE_US", large ? 350000 : 125000);
    const auto lookup_limit = limit("OA_CASTLE_LOOKUP_US", 5000);
    const auto peak_limit = limit("OA_CASTLE_PEAK_BYTES", (large ? 90ull : 40ull) * kMiB);
#else
    const auto decode_limit = limit("OA_CASTLE_DECODE_US", target.view_decode_microseconds);
    const auto lookup_limit = limit("OA_CASTLE_LOOKUP_US", target.frame_microseconds);
    const auto peak_limit = limit("OA_CASTLE_PEAK_BYTES", target.peak_bytes);
#endif
    const auto before = peak_bytes();
    const auto folder = oa::test::require_kingdoms_game_directory("castle.tnt terrain cache");
    oa::AssetStore store(folder);
    (void)store.discover(oa::kingdoms_discovery_plan());
    const auto file = store.read_if_present("maps/castle.tnt");
    OA_CHECK(file.has_value());
    if (!file)
        return oa::test::check_exit_status();
    const auto parsed = oa::formats::tnt::parse(file->bytes, oa::formats::tnt::Accepted::kingdoms);
    OA_CHECK(parsed.ok() && parsed.map && parsed.map->kingdoms);
    if (!parsed.ok() || !parsed.map || !parsed.map->kingdoms)
        return oa::test::check_exit_status();
    const oa::formats::tnt::KingdomsMap& map = *parsed.map->kingdoms;
    OA_CHECK(map.width == kDataCells && map.height == kDataCells);
    OA_CHECK(parsed.map->tile_width == kGraphicSide && parsed.map->tile_height == kGraphicSide);
    OA_CHECK(kDataCells * 16u == kPixels);
    OA_CHECK(map.texture_names.size() == static_cast<std::size_t>(kGraphicSide) * kGraphicSide);

    std::vector<cache::GraphicCell> cells;
    cells.reserve(kUnits);
    for (uint32_t y = kOriginY; y < kOriginY + kWindowHeight; ++y) {
        for (uint32_t x = kOriginX; x < kOriginX + kWindowWidth; ++x) {
            const std::size_t index = static_cast<std::size_t>(y) * kGraphicSide + x;
            cells.push_back(
                cache::GraphicCell{
                    map.texture_names[index], map.texture_columns[index], map.texture_rows[index], 0
                }
            );
        }
    }
    OA_CHECK(cells.size() == kUnits);

    Held held;
    for (const cache::GraphicCell& cell : cells)
        held.pictures.emplace(cell.texture_name, std::vector<uint8_t>{});
    OA_CHECK(held.pictures.size() == kTextures);
    for (auto& entry : held.pictures) {
        const auto picture = store.read_if_present(texture_path(entry.first));
        OA_CHECK(picture.has_value() && !picture->bytes.empty());
        if (picture)
            entry.second = picture->bytes;
    }

    cache::Cache terrain(target.cache_units);
    const auto started = std::chrono::steady_clock::now();
    const cache::Cache::Result filled = terrain.fill(cells, supply, &held);
    const auto decode_us = std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - started
    )
                               .count();
    OA_CHECK(filled.decoded_pictures == kTextures);
    OA_CHECK(filled.units_stored == kUnits);
    OA_CHECK(filled.units_reused == 0u);
    OA_CHECK(filled.units_refused == 0u);
    OA_CHECK(filled.resident_units == kUnits);
    OA_CHECK(filled.resident_bytes == static_cast<uint64_t>(kUnits) * cache::sample_bytes_per_unit);
    OA_CHECK(decode_us >= 0 && static_cast<uint64_t>(decode_us) <= decode_limit);

    const auto steady = std::chrono::steady_clock::now();
    const cache::Cache::Result again = terrain.fill(cells, supply, &held);
    const auto lookup_us = std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - steady
    )
                               .count();
    OA_CHECK(again.decoded_pictures == 0u);
    OA_CHECK(again.units_stored == 0u);
    OA_CHECK(again.units_reused == kUnits);
    OA_CHECK(lookup_us >= 0 && static_cast<uint64_t>(lookup_us) <= lookup_limit);
    const auto peak = peak_bytes();
    OA_CHECK(peak > 0 && peak <= peak_limit);

    std::printf(
        "castle.tnt %ux%u slots=%u decode_us=%llu/%llu lookup_us=%llu/%llu "
        "peak_bytes=%llu/%llu initial_peak=%llu cache_reserved=%llu resident_samples=%llu\n"
        "estimates_only unit_slots_bytes=%llu presentation_bytes=%llu jpeg_bytes=%llu\n",
        kPixels,
        kPixels,
        target.cache_units,
        static_cast<unsigned long long>(decode_us),
        static_cast<unsigned long long>(decode_limit),
        static_cast<unsigned long long>(lookup_us),
        static_cast<unsigned long long>(lookup_limit),
        static_cast<unsigned long long>(peak),
        static_cast<unsigned long long>(peak_limit),
        static_cast<unsigned long long>(before),
        static_cast<unsigned long long>(filled.reserved_bytes),
        static_cast<unsigned long long>(filled.resident_bytes),
        static_cast<unsigned long long>(cache::scenario_unit_bytes),
        static_cast<unsigned long long>(cache::presentation_bytes),
        static_cast<unsigned long long>(cache::jpeg_scratch_bytes)
    );
    return oa::test::check_exit_status();
}
