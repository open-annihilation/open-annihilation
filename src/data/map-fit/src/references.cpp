// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a map places and what one feature section uses. Names keep the
// spelling they were written with; a caller folds ASCII case to compare them.

#include "oa/data/map_fit/map_fit.hpp"

#include "oa/formats/crt.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"

#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <string_view>

namespace oa::data::map_fit {

namespace defs = oa::data::defs;

namespace {

/// The feature links a section is followed through, in the order the game loads them.
constexpr const char* link_keys[] = {"featuredead", "featurereclamate", "featureburnt"};

/// Returns a field's text, or empty when the field is absent or empty.
///
/// @param section the feature section
/// @param key the field
/// @return the value, or empty
std::string_view field(const formats::tdf::Block& section, const char* key) {
    const char* value = formats::tdf::find_value(&section, key);
    if (value == nullptr || value[0] == '\0')
        return {};
    return value;
}

/// Writes a reason and reports that the map's uses could not be read.
///
/// @param error receives the reason, if not null
/// @param reason the reason
/// @return false
bool fail(std::string* error, std::string reason) {
    if (error != nullptr)
        *error = std::move(reason);
    return false;
}

/// Tells whether a section name is Schema N for this number, ignoring ASCII case.
///
/// Schema 00 is not Schema 0: the digits must be the canonical decimal.
///
/// @param name the section name
/// @param number the schema number
/// @return true when the name is that schema
bool is_schema(std::string_view name, int number) {
    constexpr std::string_view prefix = "Schema ";
    if (name.size() != prefix.size() + std::to_string(number).size())
        return false;
    for (std::size_t index = 0; index < prefix.size(); ++index) {
        const auto left = static_cast<unsigned char>(name[index]);
        const auto right = static_cast<unsigned char>(prefix[index]);
        const auto folded_left = left >= 'A' && left <= 'Z' ? left - 'A' + 'a' : left;
        const auto folded_right = right >= 'A' && right <= 'Z' ? right - 'A' + 'a' : right;
        if (folded_left != folded_right)
            return false;
    }
    const auto digits = std::to_string(number);
    return name.substr(prefix.size()) == digits;
}

/// Finds Schema N among a header's sections.
///
/// @param header the GlobalHeader section
/// @param number the schema number
/// @return the section, or null when this schema is not written
const formats::tdf::Block* find_schema(const formats::tdf::Block* header, int number) {
    for (uint32_t index = 0; index < formats::tdf::child_count(header); ++index) {
        const auto* child = formats::tdf::child_at(header, index);
        if (child != nullptr && child->name != nullptr && is_schema(child->name, number))
            return child;
    }
    return nullptr;
}

/// Appends the feature names one schema places.
///
/// A feature with no coordinates, or with XPos or ZPos below zero, is not
/// placed: a mission load drops it the same way.
///
/// @param schema the schema section
/// @param[in,out] uses receives the names
/// @param where the text that names this schema's features
void append_schema_features(
    const formats::tdf::Block* schema, MapUses& uses, const std::string& where
) {
    const auto* features = formats::tdf::find_child(schema, "features");
    for (uint32_t index = 0; index < formats::tdf::child_count(features); ++index) {
        const auto* entry = formats::tdf::child_at(features, index);
        const auto* name = formats::tdf::find_value(entry, "Featurename");
        if (name == nullptr || name[0] == '\0')
            continue;
        if (formats::tdf::get_int(entry, "XPos", -1) < 0 ||
            formats::tdf::get_int(entry, "ZPos", -1) < 0)
            continue;
        uses.features.emplace_back(name);
        uses.features_from.push_back(where);
    }
}

/// Appends the unit names one schema places.
///
/// Only Unitname places a unit. An empty name is not a unit.
///
/// @param schema the schema section
/// @param section_name the layout's unit section
/// @param[in,out] uses receives the names
/// @param where the text that names this schema's units
void append_schema_units(
    const formats::tdf::Block* schema,
    const std::string& section_name,
    MapUses& uses,
    const std::string& where
) {
    const auto* units = formats::tdf::find_child(schema, section_name.c_str());
    for (uint32_t index = 0; index < formats::tdf::child_count(units); ++index) {
        const auto* entry = formats::tdf::child_at(units, index);
        const auto* name = formats::tdf::find_value(entry, "Unitname");
        if (name == nullptr || name[0] == '\0')
            continue;
        uses.units.emplace_back(name);
        uses.units_from.push_back(where);
    }
}

} // namespace

SectionReferences references_of(const formats::tdf::Block& section) {
    SectionReferences references;
    const auto object = field(section, "object");
    if (object.empty()) {
        const auto filename = field(section, "filename");
        if (!filename.empty())
            references.gaf = "anims/" + std::string(filename) + ".gaf";
    } else {
        references.model = "objects3d/" + std::string(object) + ".3do";
    }
    const auto weapon = field(section, "burnweapon");
    if (!weapon.empty())
        references.burn_weapon = std::string(weapon);
    for (const char* key : link_keys) {
        const auto linked = field(section, key);
        if (!linked.empty())
            references.features.emplace_back(linked);
    }
    return references;
}

/// The first little-endian word, or zero when the file is shorter than one.
///
/// @param bytes the file
/// @return the word
uint32_t first_word(std::span<const uint8_t> bytes) {
    if (bytes.size() < sizeof(uint32_t))
        return 0;
    return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8U) |
           (static_cast<uint32_t>(bytes[2]) << 16U) | (static_cast<uint32_t>(bytes[3]) << 24U);
}

/// Appends one terrain picture the first time its id is seen.
///
/// @param id the texture id
/// @param[in,out] seen ids already named
/// @param[in,out] uses receives the path
void append_terrain(uint32_t id, std::set<uint32_t>& seen, MapUses& uses) {
    if (!seen.insert(id).second)
        return;
    char path[32];
    std::snprintf(path, sizeof path, "terrain/%08x.jpg", id);
    uses.terrain.emplace_back(path);
}

bool uses_of(
    std::span<const uint8_t> ota,
    std::span<const uint8_t> tnt,
    std::span<const uint8_t> crt,
    const defs::DataLayout& layout,
    MapUses& uses,
    std::string* error,
    TerrainVersions versions
) {
    formats::tdf::OwnedDocument document;
    formats::tdf::ParseError parse_error{};
    const std::string_view ota_text(
        ota.empty() ? "" : reinterpret_cast<const char*>(ota.data()), ota.size()
    );
    if (!document.parse(ota_text, &parse_error))
        return fail(error, "OTA: " + formats::tdf::describe(parse_error));

    const bool kingdoms = versions == TerrainVersions::kingdoms;
    const auto parsed = kingdoms ? formats::tnt::parse(tnt, formats::tnt::Accepted::kingdoms)
                                 : formats::tnt::parse(tnt);
    if (!parsed.ok()) {
        std::string message = "the map could not be read";
        if (parsed.error && !parsed.error->message.empty())
            message = parsed.error->message;
        return fail(error, "TNT: " + message);
    }

    MapUses found;
    for (const auto& feature : parsed.map->features) {
        if (feature.name.empty())
            continue;
        found.features.push_back(feature.name);
        found.features_from.emplace_back("the TNT");
    }

    // Schema 0, Schema 1, ... and stop at the first number that is not written.
    // A schema past that gap is never played, so its names are not uses. The
    // scan is not limited to the schema a player count would pick.
    const auto* header = formats::tdf::find_child(document.root(), "GlobalHeader");
    for (int number = 0; header != nullptr; ++number) {
        const auto* schema = find_schema(header, number);
        if (schema == nullptr)
            break;
        const auto label = std::to_string(number);
        append_schema_features(schema, found, "Schema " + label + "'s features");
        append_schema_units(
            schema, layout.map_units_section, found, "Schema " + label + "'s units"
        );
    }

    // Map Data, the scenario flag and terrain pictures belong to a Kingdoms
    // map. A Total Annihilation OTA is the schemas above and nothing else.
    if (kingdoms) {
        const auto described = formats::ota::parse(ota_text);
        if (!described.ok()) {
            std::string message = "the map could not be read";
            if (described.error && !described.error->message.empty())
                message = described.error->message;
            return fail(error, "OTA: " + message);
        }
        if (described.metadata) {
            if (described.metadata->kingdoms_map) {
                for (const auto& unit : described.metadata->kingdoms_map->units) {
                    if (unit.unit_name.empty())
                        continue;
                    found.units.push_back(unit.unit_name);
                    found.units_from.emplace_back("the map's units");
                }
            }
            const std::string& flag = described.metadata->has_scenario;
            found.scenario = !flag.empty() && flag != "0";
        }
        if (parsed.map->kingdoms) {
            std::set<uint32_t> seen;
            for (const uint32_t id : parsed.map->kingdoms->texture_names)
                append_terrain(id, seen, found);
        }
        if (!crt.empty()) {
            const auto scenario = formats::crt::parse(crt);
            if (!scenario.ok()) {
                std::string message = "the scenario could not be read";
                if (scenario.error && !scenario.error->message.empty())
                    message = scenario.error->message;
                return fail(error, "CRT: " + message);
            }
            for (const auto& unit : scenario.scenario->units) {
                if (unit.type_name.empty())
                    continue;
                found.units.push_back(unit.type_name);
                found.units_from.emplace_back("the scenario");
            }
        } else if (found.scenario) {
            return fail(error, "CRT: the scenario file is missing");
        }
    }

    uses.features.insert(uses.features.end(), found.features.begin(), found.features.end());
    uses.features_from.insert(
        uses.features_from.end(), found.features_from.begin(), found.features_from.end()
    );
    uses.units.insert(uses.units.end(), found.units.begin(), found.units.end());
    uses.units_from.insert(uses.units_from.end(), found.units_from.begin(), found.units_from.end());
    uses.terrain.insert(uses.terrain.end(), found.terrain.begin(), found.terrain.end());
    uses.scenario = uses.scenario || found.scenario;
    return true;
}

bool uses_of(
    std::span<const uint8_t> ota,
    std::span<const uint8_t> tnt,
    const defs::DataLayout& layout,
    MapUses& uses,
    std::string* error,
    TerrainVersions versions
) {
    return uses_of(ota, tnt, {}, layout, uses, error, versions);
}

} // namespace oa::data::map_fit
