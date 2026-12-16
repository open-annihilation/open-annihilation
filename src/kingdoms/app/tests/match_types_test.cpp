// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_types.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <optional>

namespace {
using namespace oa::kingdoms;

struct Files {
    const oa::AssetStore& store;
    std::optional<oa::AssetData> image{};
};

/// Load the installed menus and the two commander programs before creating any machines.
void check_tables(const oa::AssetStore& files, data::defs_units::UnitSet set) {
    auto game = std::make_unique<KingdomsGame>();
    data::defs_units::UnitTable catalogue;
    OA_CHECK(data::defs_units::load_installed(files, set, &catalogue, nullptr, nullptr));
    std::vector<KingdomsUnitDef> definitions;
    for (const auto& row : catalogue.units)
        definitions.push_back(row.def);
    game->unit_def_count = static_cast<int32_t>(definitions.size());
    std::vector<uint8_t> bytes(definitions.size() * sizeof(KingdomsUnitDef));
    data::defs_units::UnitSnapshot snapshot{bytes};
    data::defs_movement::MovementTable movement{};
    std::vector<oa::formats::cob::CobProgram> images(definitions.size());
    sim::script::UnitScripts scripts{};
    scripts.images = images;
    Files source{files};
    scripts.hooks.context = &source;
    scripts.hooks.read = [](void* owner, const char* path) -> std::span<const uint8_t> {
        auto& input = *static_cast<Files*>(owner);
        input.image = input.store.read_if_present(path);
        return input.image ? std::span<const uint8_t>{input.image->bytes}
                           : std::span<const uint8_t>{};
    };
    app::MatchTypes types{};
    data::defs_canbuild::MatchDefinitions tables{
        files, movement, catalogue, definitions, snapshot, types.menus, types.products, {}, set
    };
    const bool loaded = types.load(*game, tables, scripts, 1280, 960);
    OA_CHECK(loaded);
    if (!loaded)
        return;
    OA_CHECK(types.menus.builders.size() == 32 && types.products.size() == 196);
    OA_CHECK(game->object_cache == 1 && types.pictures.record.capacity > 0);
    OA_CHECK(types.pictures.blocks && types.pictures.planes);
    OA_CHECK(!types.categories.masks.empty());
    OA_CHECK(game->unit_load_percent == 100 && game->reload_unit_defs == 1);
    OA_CHECK(scripts.definitions.data() == definitions.data());
    OA_CHECK(scripts.definitions.size() == catalogue.units.size());
    OA_CHECK(snapshot.image.size() == scripts.definitions.size_bytes());
    for (const auto* name : {"araking", "tarnecro"}) {
        const auto* row = data::defs_units::find_by_unitname(&catalogue, name);
        OA_CHECK(row != nullptr);
        if (!row)
            continue;
        const auto id = row->def.id;
        const auto& def = definitions.at(id);
        OA_CHECK(def.script == id + 1u && def.script == row->def.script);
        OA_CHECK(!images.at(id).piece_names.empty() && !images.at(id).scripts.empty());
        // Each saved byte includes its position in the whole definition table.
        const auto offset = id * sizeof def;
        std::array<uint8_t, sizeof def> decoded{};
        if (offset + decoded.size() > snapshot.image.size()) {
            OA_CHECK(offset + decoded.size() <= snapshot.image.size());
            continue;
        }
        for (std::size_t i = 0; i < decoded.size(); ++i)
            decoded[i] = static_cast<uint8_t>(snapshot.image[offset + i] - (offset + i));
        OA_CHECK(std::memcmp(decoded.data(), &def, sizeof def) == 0);
    }
}
} // namespace

int main() {
    oa::AssetStore files(oa::test::require_kingdoms_game_directory("match types"));
    files.discover(oa::kingdoms_discovery_plan());
    check_tables(files, data::defs_units::UnitSet::standard);
    check_tables(files, data::defs_units::UnitSet::crusades);
    return oa::test::check_exit_status();
}
