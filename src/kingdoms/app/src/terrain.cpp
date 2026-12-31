// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A single view of a skirmish map's ground textures.
#include "terrain.hpp"
#include "oa/data/mod_profile.hpp"

#include "campaign.hpp"
#include "menu_controls.hpp"
#include "skirmish.hpp"
#include "oa/data/limits.hpp"
#include "oa/formats/graphics_pack/names.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/present/scene/terrain_source.hpp"
#include "oa/kingdoms/present/terrain.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/app/brain_match.hpp"
#include "oa/app/content/map_packs.hpp"
#include "oa/app/package_install/oamap.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/map_pack/map_name.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"
#include "oa/app/shell/graphics_packs.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/present/materials/installed_pack.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

namespace cache = present::terrain_cache;
namespace tnt = oa::formats::tnt;
namespace ota = oa::formats::ota;
using present::surface::Frame;

constexpr int32_t tile_pixels = oa::present::scene::terrain_cell_edge;

/// A map's ground without a match: its sections are read from the files as
/// they are asked for, within the machine's terrain budget.
class BareGround {
  public:

    BareGround(
        const AssetStore& store,
        const tnt::KingdomsMap& map,
        const present::terrain::GroundPalette& palette,
        const oa::present::materials::MapLight& light
    )
        : store_(store), palette_(palette) {
        const auto cells = present::terrain::graphic_cells(map);
        squares_.resize(cells.size());
        sections_ = present::terrain::place_sections(cells, squares_);
        cache_.open(sections_, cache::machine_terrain_budget(), {this, load, release});
        binding_.squares = squares_;
        binding_.columns = static_cast<int32_t>(map.width) / 2;
        binding_.rows = static_cast<int32_t>(map.height) / 2;
        binding_.sections = static_cast<uint32_t>(sections_.size());
        binding_.context = this;
        binding_.section = section;
        binding_.heights = map.heights.data();
        binding_.revision = oa::present::scene::new_terrain_revision();
        binding_.light = light;
        present::scene::bind_terrain_source(source_, binding_);
    }

    BareGround(const BareGround&) = delete;
    BareGround& operator=(const BareGround&) = delete;

    [[nodiscard]] const oa::present::scene::TerrainSource& source() const { return source_; }

  private:

    using Plane = std::array<uint8_t, present::terrain::section_bytes>;

    static oa_ref32 load(void* context, const KingdomsTerrainTile& section) {
        auto& self = *static_cast<BareGround*>(context);
        auto plane = std::make_unique<Plane>();
        if (!present::terrain::read_section(
                self.store_, section, self.palette_, self.sheet_, *plane
            ))
            return 0;
        self.planes_.emplace(++self.last_, std::move(plane));
        return self.last_;
    }

    static void release(void* context, oa_ref32 texture) {
        static_cast<BareGround*>(context)->planes_.erase(texture);
    }

    static const uint8_t* section(void* context, uint32_t index) {
        auto& self = *static_cast<BareGround*>(context);
        const auto texture = self.cache_.borrow(index);
        return texture ? self.planes_.at(texture)->data() : nullptr;
    }

    const AssetStore& store_;
    present::terrain::GroundPalette palette_;
    present::terrain::GroundSheet sheet_{};
    std::vector<KingdomsTerrainTexel> squares_{};
    std::vector<KingdomsTerrainTile> sections_{};
    std::map<oa_ref32, std::unique_ptr<Plane>> planes_{};
    oa_ref32 last_{};
    cache::SectionCache cache_{};
    present::scene::TerrainBinding binding_{};
    oa::present::scene::TerrainSource source_{};
};

/// Keeps the selected description and terrain from the same installed map package.
struct MapFiles {
    std::string file, ground;
    std::optional<AssetData> description, terrain;
    std::string_view map_text;
    ota::ParseResult parsed;
    tnt::ParseResult loaded;
    const oa::data::limits::MapSide* map_side{};

    /// Reads the package a network game names by its file name.
    std::string open_package(
        const AssetStore& store, const std::string& name, const std::filesystem::path& downloads
    ) {
        std::string base;
        auto error = ui::screens_skirmish::read_map_package_file(
            store, name, downloads, base, description, terrain
        );
        if (error.empty() && description) {
            file = base + ".ota";
            ground = base + ".tnt";
        }
        return error;
    }

    /// Resolves the files once for a menu preview or a match. A network game
    /// plays the package of the name before a loose or built-in map.
    std::string open(
        const AssetStore& store,
        const std::string& name,
        const Campaign* story,
        bool network,
        const std::filesystem::path& downloads
    ) {
        const std::string base = "maps/" + name;
        file = story ? story->mission_path : base + ".ota";
        ground = story ? story->mission.strings[1] : base + ".tnt";
        if (network && !store.pack_layer_mounted())
            if (auto error = open_package(store, name, downloads); !error.empty())
                return error;
        if (!description)
            description = store.read_if_present(file);
        if (!description && !story) {
            const auto packaged = "kmap/" + name;
            if (auto error =
                    ui::screens_skirmish::read_map_package(store, packaged, description, terrain);
                !error.empty())
                return error;
            if (description) {
                file = packaged + ".ota";
                ground = packaged + ".tnt";
            } else if (auto error = open_package(store, name, downloads); !error.empty())
                return error;
        }
        if (!description)
            return "Could not find " + file + ".";
        const auto& bytes = description->bytes;
        map_text = std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        parsed = ota::parse(map_text);
        // Both Schema and Network 1 maps name their starts in Map Data.
        if (!parsed.ok() || !parsed.metadata->kingdoms_map)
            return (story ? "Expected mission Map Data in " : "Expected a skirmish map in ") +
                   file + ".";
        return {};
    }

    /// Loads terrain only after the mission description has been accepted.
    std::string read_ground(const AssetStore& store) {
        if (!terrain)
            terrain = store.read_if_present(ground);
        if (!terrain)
            return "Could not find " + ground + ".";
        loaded = tnt::parse(
            terrain->bytes, tnt::Accepted::kingdoms, oa::data::limits::played_map_side(map_side)
        );
        if (!loaded.ok()) {
            if (loaded.error->code == tnt::ErrorCode::dimension_limit)
                return std::string(oa::data::limits::oversized_map_sentence);
            return ground + ": " + loaded.error->message;
        }
        return {};
    }
};

} // namespace

int32_t terrain_view_origin(int32_t cell, int32_t tile_extent, int32_t view) {
    constexpr int32_t cells_per_tile =
        static_cast<int32_t>(tnt::layout::attribute_cells_per_tile_edge);
    return std::clamp(cell / cells_per_tile - view / 2, 0, tile_extent - view);
}

int32_t terrain_view_span(int32_t tile_extent, int32_t view) {
    return std::min(tile_extent, view);
}

const oa::data::limits::MapSide* played_side_of(const oa::data::mod_profile::ModProfile* profile) {
    if (profile && profile->kingdoms)
        return &profile->kingdoms->limits.map_side;
    return nullptr;
}

std::string map_stem(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    auto name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    if (name.size() > 4) {
        const auto ext = name.substr(name.size() - 4);
        if (ext == ".tnt" || ext == ".TNT" || ext == ".ota" || ext == ".OTA")
            name.remove_suffix(4);
    }
    return std::string(name);
}

namespace {

using oa::data::languages::interface_text;

/// Fills the holes of a sentence in the player's language.
std::string worded(
    std::string_view text,
    std::initializer_list<std::pair<std::string_view, std::string_view>> fields
) {
    return oa::app::fill_map_message(std::string(interface_text(text)), fields);
}

/// Opens the same Maps directory used by the Library.
oa::app::MapPacks installed_packs(const std::filesystem::path& packages) {
    return oa::app::MapPacks(
        packages / std::string(oa::app::package_install::oamap::maps_folder_name)
    );
}

/// Checks the game and required expansions before opening any map file.
oa::app::MapListVerdict pack_requirements(const oa::app::PackMap& map, bool expansion) {
    const auto& game = oa::platform::kingdoms();
    std::vector<std::string> enabled;
    if (expansion)
        enabled.emplace_back(game.expansions.front().id);
    return oa::app::map_list_verdict(
        map.supported_games,
        map.required_expansions,
        game.id,
        enabled,
        {},
        oa::app::ListedFit::unlisted,
        {},
        {}
    );
}

} // namespace

std::vector<ui::screens_skirmish::PackMap>
pack_maps(const std::filesystem::path& packages, bool expansion) {
    std::vector<ui::screens_skirmish::PackMap> result;
    if (packages.empty())
        return result;
    const auto packs = installed_packs(packages);
    for (const auto& map : packs.maps()) {
        const auto verdict = pack_requirements(map, expansion);
        if (verdict.block == oa::app::MapListBlock::ask_files)
            result.push_back(
                {map.name,
                 map.title + " (" + map.size + ", " +
                     worded("{count} players", {{"count", std::to_string(map.players)}}) + ")"}
            );
        else if (verdict.block == oa::app::MapListBlock::needs_expansion)
            result.push_back(
                {map.name,
                 map.title + " (" +
                     worded("needs {name}", {{"name", interface_text(verdict.name)}}) + ")",
                 true}
            );
    }
    return result;
}

std::string
pack_map_problem(const std::filesystem::path& packages, std::string_view name, bool expansion) {
    const auto split = oa::data::map_pack::split_pack_map_name(name);
    if (!split)
        return {};
    const auto packs = installed_packs(packages);
    const auto* map = packages.empty() ? nullptr : packs.find(name, true);
    if (!map)
        return worded(
            "Install map pack {pack} to play {map}.", {{"pack", split->id}, {"map", split->stem}}
        );
    const auto verdict = pack_requirements(*map, expansion);
    if (verdict.block == oa::app::MapListBlock::ask_files)
        return {};
    if (verdict.block == oa::app::MapListBlock::needs_expansion)
        return worded("Needs {name}, which is off.", {{"name", interface_text(verdict.name)}});
    return verdict.demo
               ? std::string(interface_text("This map is for the TA demo."))
               : worded("This map is for {name}.", {{"name", interface_text(verdict.name)}});
}

std::string select_pack_map(
    AssetStore& store, const std::filesystem::path& packages, std::string_view name, bool expansion
) {
    if (store.pack_layer_mounted())
        std::ignore = store.unmount_pack_layer();
    if (auto problem = pack_map_problem(packages, name, expansion);
        !problem.empty() || !oa::data::map_pack::split_pack_map_name(name))
        return problem;
    const auto packs = installed_packs(packages);
    const auto* map = packs.find(name, true);
    if (!map)
        return {};
    namespace fit = oa::data::map_fit;
    std::optional<fit::GameNames> names;
    const auto result =
        oa::app::mount_pack_map(store, *map, names, {}, fit::TerrainVersions::kingdoms);
    return result.fits() ? std::string{}
                         : map->name + ": " + fit::describe(result.failures.front());
}

bool map_has_script(
    const AssetStore& store, std::string_view name, const std::filesystem::path& downloads
) {
    MapFiles files;
    return files.open(store, std::string(name), nullptr, true, downloads).empty() &&
           formats::tdf::parse_int(files.parsed.metadata->has_scenario.c_str()) != 0;
}

std::string measure_map(
    const AssetStore& store,
    const std::string& name,
    bool chapter,
    const oa::data::limits::MapSide* side,
    MapMeasure& map
) {
    MapFiles files;
    files.map_side = side;
    if (chapter)
        files.ground = "missions/" + name + ".tnt";
    else if (auto error = files.open(store, name, nullptr, false, {}); !error.empty())
        return error;
    if (auto error = files.read_ground(store); !error.empty())
        return error;
    const auto& cells = *files.loaded.map->kingdoms;
    map = {static_cast<uint32_t>(cells.width), static_cast<uint32_t>(cells.height), 0, {}};
    if (chapter)
        return {};
    const auto& kingdoms = *files.parsed.metadata->kingdoms_map;
    map.starts = ota::kingdoms_start_positions(kingdoms, map.columns, map.rows);
    for (std::size_t start = 1; start <= map.starts; ++start) {
        const auto marker = std::ranges::find_if(kingdoms.specials, [&](const auto& special) {
            return same_name(special.special_what, "StartPos" + std::to_string(start));
        });
        if (marker != kingdoms.specials.end())
            map.places.push_back(
                {static_cast<int32_t>(marker->x), static_cast<int32_t>(marker->z)}
            );
    }
    return {};
}

oa::present::materials::MapLight
installed_sun(const std::filesystem::path& graphics, std::string_view map) {
    namespace materials = oa::present::materials;
    std::string name;
    if (!formats::graphics_pack::canonical_archive_name(map_stem(map), name))
        return {};
    const std::string_view playing = oa::platform::kingdoms().id;
    auto packs = materials::installed_packs(graphics, playing);
    const auto off = oa::app::graphics_packs_off();
    std::erase_if(packs, [&](const materials::InstalledPack& pack) {
        return std::find(off.begin(), off.end(), pack.id) != off.end();
    });
    if (packs.empty())
        return {};
    // The battle's picture reads the packs' files itself. Here they would be
    // held a second time.
    const auto lookup = materials::lookup_from_packs(
        std::move(packs), {}, playing, nullptr, materials::PackParts::suns
    );
    return materials::map_light(lookup.get(), name);
}

std::string check_terrain(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& name,
    bool snapshot,
    std::optional<std::size_t> match_ticks,
    std::optional<Frame>& frame,
    std::string& report,
    bool& match_completed,
    std::optional<uint32_t> seed,
    const std::filesystem::path& trace_digest,
    Campaign* story,
    bool give_orders,
    GroundPicture* picture,
    LiveBattle* live,
    const SkirmishSides* sides,
    LanRoom* lan,
    GameSound* sound_device,
    const KingdomsMatchSettings* solo_rules,
    const std::string& language,
    const ui::screens_skirmish::Battle* battle,
    const oa::data::mod_profile::ModProfile* profile,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators,
    const std::filesystem::path& mutators_folder,
    bool no_mutators,
    std::string_view brain_match,
    const std::filesystem::path& user_folder,
    std::string_view map_name,
    std::string_view brain_levels,
    const session::demo::Watch* watch,
    const ui::screens_options::BattleVisuals& visuals,
    WarRoomScoreRead* scores,
    const std::filesystem::path& packages_folder
) {
    match_completed = false;
    const oa::data::limits::MapSide* map_side = played_side_of(profile);
    const std::string shown(map_name.empty() ? std::string_view(name) : map_name);
    const auto unplayable = [&](std::string problem) {
        if (!story && store.pack_layer_mounted())
            std::ignore = store.unmount_pack_layer();
        if (!brain_match.empty()) {
            oa::app::write_brain_match_unplayable(std::cout, shown);
            std::cout.flush();
        }
        return problem;
    };
    const bool packed = !story && oa::data::map_pack::split_pack_map_name(name).has_value();
    if (packed) {
        if (auto error = select_pack_map(
                store,
                packages_folder,
                name,
                ui::screens_campaign::expansion_installed(store, false)
            );
            !error.empty())
            return unplayable(std::move(error));
    }
    if (lan && !packed && !ui::screens_skirmish::network_map_present(store, name, user_folder)) {
        if (auto error = fetch_network_map(
                store,
                *lan,
                name,
                user_folder,
                mutators,
                mutators_folder,
                no_mutators,
                seed,
                profile
            );
            !error.empty())
            return error;
    }
    MapFiles files;
    files.map_side = map_side;
    if (auto error = files.open(store, name, story, lan != nullptr, user_folder); !error.empty())
        return unplayable(std::move(error));
    const auto& file = files.file;
    const auto& ground = files.ground;
    const auto& parsed = files.parsed;
    const auto& markers = parsed.metadata->kingdoms_map->specials;
    const auto start = std::find_if(markers.begin(), markers.end(), [](const auto& marker) {
        return same_name(marker.special_what, "StartPos1");
    });
    if (start == markers.end())
        return unplayable("No StartPos1 in " + file + ".");

    if (auto error = files.read_ground(store); !error.empty())
        return unplayable(std::move(error));
    const auto& loaded = files.loaded;
    const auto& map = *loaded.map->kingdoms;
    const auto width = static_cast<int32_t>(loaded.map->tile_width);
    const auto height = static_cast<int32_t>(loaded.map->tile_height);
    if (width == 0 || height == 0 || start->x < 0 || start->z < 0 ||
        start->x >= static_cast<int32_t>(map.width) || start->z >= static_cast<int32_t>(map.height))
        return unplayable("StartPos1 lies outside " + ground + ".");

    std::ostringstream out;
    out << "Terrain: " << name << ", " << map.width << 'x' << map.height << " cells\n"
        << "StartPos1: " << start->x << ',' << start->z << " cells\n";
    const int32_t columns = terrain_view_span(width, terrain_view_columns);
    const int32_t rows = terrain_view_span(height, terrain_view_rows);
    if (match_ticks) {
        const auto second = std::find_if(markers.begin(), markers.end(), [](const auto& marker) {
            return same_name(marker.special_what, "StartPos2");
        });
        if (!story && second == markers.end())
            return unplayable("No StartPos2 in " + file + ".");
        if (!story &&
            (second->x < 0 || second->z < 0 || second->x >= static_cast<int32_t>(map.width) ||
             second->z >= static_cast<int32_t>(map.height)))
            return unplayable("StartPos2 lies outside " + ground + ".");
        // Read the requested viewport before the loading dialog takes the frame.
        auto display_width = frame ? frame->width() : columns * tile_pixels;
        auto display_height = frame ? frame->height() : rows * tile_pixels;
        if (picture && picture->viewport) {
            display_width = std::min(picture->viewport->first, width * tile_pixels);
            display_height = std::min(picture->viewport->second, height * tile_pixels);
        }
        const auto problem = check_match(
            keyboard,
            store,
            ground,
            std::move(*files.terrain),
            *parsed.metadata,
            *loaded.map,
            *start,
            story ? nullptr : &*second,
            static_cast<uint32_t>(display_width),
            static_cast<uint32_t>(display_height),
            *match_ticks,
            frame.emplace(640, 480),
            snapshot ? &frame : nullptr,
            out,
            match_completed,
            seed,
            trace_digest,
            story,
            files.map_text,
            give_orders,
            picture,
            live,
            sides,
            lan,
            sound_device,
            solo_rules,
            language,
            battle,
            mutators,
            mutators_folder,
            no_mutators,
            map_side,
            brain_match,
            user_folder,
            shown,
            brain_levels,
            profile,
            watch,
            visuals,
            scores,
            packages_folder
        );
        if (!problem.empty()) {
            // The caller prints this report when the match is refused. Leaving
            // it untouched kept the previous match's roster on the failure.
            report = out.str();
            if (!story && store.pack_layer_mounted())
                std::ignore = store.unmount_pack_layer();
            return problem;
        }
        if (!snapshot || match_completed) {
            report = out.str();
            return {};
        }
    }

    const int32_t left = terrain_view_origin(start->x, width, columns);
    const int32_t top = terrain_view_origin(start->z, height, rows);
    // The game draws a map's ground in the 256 colours of the map's kingdom.
    const std::string colours = "palettes/" + parsed.metadata->kingdom + ".pcx";
    const auto colour_file = store.read_if_present(colours);
    if (!colour_file)
        return "Could not find " + colours + ".";
    const auto palette = present::terrain::ground_palette(colour_file->bytes);
    if (!palette)
        return "No colours in " + colours + ".";
    const BareGround bare(
        store,
        map,
        *palette,
        picture ? installed_sun(picture->graphics, ground) : oa::present::materials::MapLight{}
    );
    const auto& source = bare.source();
    std::array<uint16_t, 256> colour_samples{};
    for (std::size_t i = 0; i < colour_samples.size(); ++i)
        colour_samples[i] = present::palette::pack_opaque(
            palette->at(i * 3), palette->at(i * 3 + 1), palette->at(i * 3 + 2)
        );

    frame.emplace(columns * tile_pixels, rows * tile_pixels);
    std::vector<std::array<uint16_t, std::size_t{tile_pixels} * tile_pixels>> tiles(
        static_cast<std::size_t>(columns * rows)
    );
    std::vector<const uint16_t*> samples;
    samples.reserve(tiles.size());
    for (int32_t y = 0; y < rows; ++y) {
        for (int32_t x = 0; x < columns; ++x) {
            const auto cell = source.cell(source.context, left + x, top + y);
            const auto* indices = source.indices(source.context, cell.picture);
            if (!indices)
                return "Could not load all terrain textures for " + name + ".";
            auto& tile = tiles[samples.size()];
            for (int32_t row = 0; row < tile_pixels; ++row) {
                const auto* from = indices + (cell.v + row) * source.picture_side + cell.u;
                for (int32_t column = 0; column < tile_pixels; ++column)
                    tile[static_cast<std::size_t>(row * tile_pixels + column)] =
                        colour_samples[from[column]];
            }
            samples.push_back(tile.data());
        }
    }
    Frame tile(tile_pixels, tile_pixels);
    auto next = samples.begin();
    for (int32_t y = 0; y < frame->height(); y += tile_pixels) {
        for (int32_t x = 0; x < frame->width(); x += tile_pixels) {
            std::copy_n(*next++, tile_pixels * tile_pixels, tile.pixels());
            present::output::draw_picture(*frame, tile, x, y);
        }
    }
    if (picture && picture->choice && !match_ticks)
        picture->show_ground(
            *frame, source, colour_samples, {left * tile_pixels, top * tile_pixels}, out
        );

    out << "View: " << frame->width() << 'x' << frame->height() << " at " << left * tile_pixels
        << ',' << top * tile_pixels << " pixels\n"
        << "Colours: " << colours << '\n'
        << (match_ticks ? "Ground textures only. Battle view not drawn.\n"
                        : "Ground textures only. No match was started.\n");
    report = out.str();
    return {};
}

} // namespace oa::kingdoms::app
