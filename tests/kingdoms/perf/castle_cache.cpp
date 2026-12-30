// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Time and memory to read one heavy window of castle.tnt's ground.
// The archives are opened before the clock starts. The clock covers reading
// and decoding the window's JPEGs and keeping its sections.

#include "oa/formats/hpi.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/terrain.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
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
#include <set>
#include <span>
#include <string>
#include <utility>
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

using Plane = std::vector<uint8_t>;

/// Reads the sections a cache asks for from the installed files.
struct Ground {
    const oa::AssetStore& store;
    oa::kingdoms::present::terrain::GroundPalette palette{};
    oa::kingdoms::present::terrain::GroundSheet sheet{};
    std::vector<Plane> planes{};

    static uint32_t load(void* context, const oa::kingdoms::KingdomsTerrainTile& section) {
        namespace terrain = oa::kingdoms::present::terrain;
        auto& self = *static_cast<Ground*>(context);
        Plane plane(terrain::section_bytes);
        if (!terrain::read_section(
                self.store,
                section,
                self.palette,
                self.sheet,
                std::span<uint8_t, terrain::section_bytes>(plane)
            ))
            return 0;
        self.planes.push_back(std::move(plane));
        return static_cast<uint32_t>(self.planes.size());
    }

    static void release(void* context, uint32_t texture) {
        Plane{}.swap(static_cast<Ground*>(context)->planes[texture - 1]);
    }
};

} // namespace

int main() {
#ifdef OA_CASTLE_LINUX_CHECK
    // Headroom over the farm measurement in kingdoms-budgets.md.
    constexpr uint64_t kMiB = 1024 * 1024;
    const auto decode_limit = limit("OA_CASTLE_DECODE_US", 350000);
    const auto lookup_limit = limit("OA_CASTLE_LOOKUP_US", 5000);
    const auto peak_limit = limit("OA_CASTLE_PEAK_BYTES", 40 * kMiB);
#else
    const auto& target = cache::budget_for(cache::Platform::raspberry_pi_4);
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

    const auto cells = oa::kingdoms::present::terrain::graphic_cells(map);
    std::vector<oa::kingdoms::KingdomsTerrainTexel> squares(cells.size());
    auto sections = oa::kingdoms::present::terrain::place_sections(cells, squares);
    std::vector<uint32_t> window;
    std::set<uint32_t> pictures;
    for (uint32_t y = kOriginY; y < kOriginY + kWindowHeight; ++y) {
        for (uint32_t x = kOriginX; x < kOriginX + kWindowWidth; ++x) {
            window.push_back(squares[static_cast<std::size_t>(y) * kGraphicSide + x].tile);
            pictures.insert(sections[window.back()].texture_name);
        }
    }
    OA_CHECK(window.size() == kUnits && pictures.size() == kTextures);

    const auto colours = store.read("palettes/aramon.pcx");
    const auto palette = oa::kingdoms::present::terrain::ground_palette(colours.bytes);
    OA_CHECK(palette.has_value());
    if (!palette)
        return oa::test::check_exit_status();
    Ground ground{store, *palette};
    cache::SectionCache terrain;
    // The smallest machine's budget still holds the whole window.
    terrain.open(
        sections,
        oa::present::gpu_world::terrain_budget(uint64_t{256} << 20),
        {&ground, Ground::load, Ground::release}
    );
    const auto draw = [&] {
        const auto started = std::chrono::steady_clock::now();
        terrain.begin_view();
        for (const auto section : window)
            OA_CHECK(terrain.keep(section) != 0);
        return std::chrono::duration_cast<std::chrono::microseconds>(
                   std::chrono::steady_clock::now() - started
        )
            .count();
    };
    const auto decode_us = draw();
    const auto loads = terrain.loads();
    OA_CHECK(loads != 0 && terrain.drops() == 0);
    OA_CHECK(terrain.kept_bytes() == loads * cache::section_bytes);
    OA_CHECK(decode_us >= 0 && static_cast<uint64_t>(decode_us) <= decode_limit);

    const auto lookup_us = draw();
    OA_CHECK(terrain.loads() == loads);
    OA_CHECK(lookup_us >= 0 && static_cast<uint64_t>(lookup_us) <= lookup_limit);
    const auto peak = peak_bytes();
    OA_CHECK(peak > 0 && peak <= peak_limit);

    std::printf(
        "castle.tnt %ux%u map_sections=%zu sections=%u decode_us=%llu/%llu lookup_us=%llu/%llu "
        "peak_bytes=%llu/%llu initial_peak=%llu kept_bytes=%llu\n",
        kPixels,
        kPixels,
        sections.size(),
        loads,
        static_cast<unsigned long long>(decode_us),
        static_cast<unsigned long long>(decode_limit),
        static_cast<unsigned long long>(lookup_us),
        static_cast<unsigned long long>(lookup_limit),
        static_cast<unsigned long long>(peak),
        static_cast<unsigned long long>(peak_limit),
        static_cast<unsigned long long>(before),
        static_cast<unsigned long long>(terrain.kept_bytes())
    );
    return oa::test::check_exit_status();
}
