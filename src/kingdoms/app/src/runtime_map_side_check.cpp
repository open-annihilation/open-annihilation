// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The check of a map past 1280 cells that --check-map-side asks for.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

bool run_map_side_check(Runtime& runtime) {
    namespace limits = oa::data::limits;
    if (runtime.profile &&
        (!runtime.profile->kingdoms ||
         runtime.profile->kingdoms->limits.map_side.cells != limits::highest_map_side)) {
        fail(runtime, "The profile's map side is not 2040.");
        return false;
    }
    const auto maps = runtime.mod_folder / "maps";
    std::error_code failure;
    std::filesystem::create_directories(maps, failure);
    if (failure) {
        fail(runtime, "The mod folder's maps directory was not created.");
        return false;
    }
    {
        std::ofstream description(maps / "wide.ota", std::ios::binary);
        description << "[GlobalHeader]\n{\nmissionname=Wide;\n}\n";
        if (!description) {
            fail(runtime, "Could not write maps/wide.ota.");
            return false;
        }
    }
    constexpr uint32_t side =
        limits::base_map_side + oa::formats::tnt::layout::attribute_cells_per_tile_edge;
    uint8_t header[12]{};
    const auto put = [&](std::size_t at, uint32_t value) {
        header[at] = static_cast<uint8_t>(value);
        header[at + 1] = static_cast<uint8_t>(value >> 8U);
        header[at + 2] = static_cast<uint8_t>(value >> 16U);
        header[at + 3] = static_cast<uint8_t>(value >> 24U);
    };
    put(0, static_cast<uint32_t>(oa::formats::tnt::Version::kingdoms));
    put(4, side);
    put(8, side);
    {
        std::ofstream ground(maps / "wide.tnt", std::ios::binary);
        ground.write(
            reinterpret_cast<const char*>(header), static_cast<std::streamsize>(sizeof header)
        );
        if (!ground) {
            fail(runtime, "Could not write maps/wide.tnt.");
            return false;
        }
    }
    runtime.store->mark_loose_shadows();
    const auto names = setup::map_names(*runtime.store, true, runtime.played_side());
    const bool raised = runtime.profile != nullptr;
    const bool kept = std::ranges::find(names, "Wide") != names.end();
    if (raised != kept) {
        fail(
            runtime,
            raised ? "The map picker left out a map the profile allows."
                   : "The map picker kept a map past 1280."
        );
        return false;
    }
    if (raised) {
        runtime.map_side_report = "map side check: the map picker kept Wide at " +
                                  std::to_string(limits::highest_map_side);
    } else {
        runtime.map_side_report = "map side check: the map picker left out Wide; \"" +
                                  std::string(limits::oversized_map_sentence) + "\"";
    }
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
