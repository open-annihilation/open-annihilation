// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Field values from the loaded records. Nothing here calls into Lua, and
// nothing here keeps a name index: that table lives in the script state.
#include "oa/sim/brains/detail/definitions.hpp"

#include <cstring>

namespace oa::sim::brains {
namespace {

constexpr std::size_t key_room = 64;

struct Omitted {
    const char* key{};
    const char* reason{};
};

// Schema keys the loaded record does not keep. The reason is what a reviewer
// reads; the script sees nil for each of them.
constexpr Omitted omitted_units[] = {
    {"copyright", "the loader checks the notice and does not store it"},
    {"version", "the number is reduced to an availability bit and is not stored"},
    {"yardmap", "the text is compiled into yard cells and is not stored"},
    {"corpse", "the record keeps a feature index, not the feature's name"},
    {"badslope", "a movement class keeps it; the unit record keeps only the maximum slopes"},
    {"badwaterslope", "a movement class keeps it; the unit record keeps only the maximum slopes"},
    {"wpri_badtargetcategory", "the record keeps a category mask, not the token text"},
    {"wsec_badtargetcategory", "the record keeps a category mask, not the token text"},
    {"wspe_badtargetcategory", "the record keeps a category mask, not the token text"},
    {"nochasecategory", "the record keeps a category mask, not the token text"},
};

// Sound and art names live on the weapon's asset side. The model name is
// empty when the slot shares another weapon's model, so it is not read either.
constexpr Omitted omitted_weapons[] = {
    {"explosiongaf", "the record keeps an explosion handle, not the archive name"},
    {"explosionart", "the record keeps an explosion handle, not the sequence name"},
    {"lavaexplosiongaf", "the record keeps an explosion handle, not the archive name"},
    {"lavaexplosionart", "the record keeps an explosion handle, not the sequence name"},
    {"waterexplosiongaf", "the record keeps an explosion handle, not the archive name"},
    {"waterexplosionart", "the record keeps an explosion handle, not the sequence name"},
    {"soundstart", "the record keeps a sound id, not the sound name"},
    {"soundhit", "the record keeps a sound id, not the sound name"},
    {"soundwater", "the record keeps a sound id, not the sound name"},
    {"model", "the model name is empty when the slot shares its model"},
};

constexpr std::string_view feature_keys[] = {
    "description", "footprintx",   "footprintz",     "height",          "damage",
    "metal",       "energy",       "reclaimable",    "autoreclaimable", "blocking",
    "flamable",    "geothermal",   "indestructible", "nodisplayinfo",   "animating",
    "animtrans",   "shadtrans",    "featuredead",    "featureburnt",    "featurereclamate",
    "sparktime",   "spreadchance", "reproduce",      "reproducearea",
};

} // namespace

/// Folds ASCII letters into `dest`. A key that does not fit is refused.
///
/// @param dest buffer, including room for a NUL
/// @param room bytes available in `dest`
/// @param key the name to fold
/// @return false when `key` does not fit
bool fold_key(char* dest, std::size_t room, std::string_view key) noexcept {
    if (dest == nullptr || key.size() + 1 > room)
        return false;
    for (std::size_t i = 0; i < key.size(); ++i) {
        const auto letter = static_cast<unsigned char>(key[i]);
        const auto lower = letter >= 'A' && letter <= 'Z' ? letter - 'A' + 'a' : letter;
        dest[i] = static_cast<char>(lower);
    }
    dest[key.size()] = '\0';
    return true;
}

namespace {
/// The reason for a folded key, or null.
///
/// @param rows the omitted table
/// @param count rows in the table
/// @param folded lower-case key
/// @return the reason, or null
const char* omitted_reason(const Omitted* rows, std::size_t count, const char* folded) noexcept {
    if (folded == nullptr)
        return nullptr;
    for (std::size_t i = 0; i < count; ++i) {
        if (std::strcmp(folded, rows[i].key) == 0)
            return rows[i].reason;
    }
    return nullptr;
}

} // namespace

bool read_plain_field(
    const PublishedType& definition, std::string_view key, FieldValue& out
) noexcept {
    char folded[key_room];
    if (!fold_key(folded, sizeof folded, key))
        return false;
    auto whole = [](FieldValue& dest, int64_t value) noexcept {
        dest = {};
        dest.kind = FieldValue::Kind::integer;
        dest.integer = value;
        return true;
    };
    auto flag = [](FieldValue& dest, bool value) noexcept {
        dest = {};
        dest.kind = FieldValue::Kind::boolean;
        dest.boolean = value;
        return true;
    };
    auto text = [](FieldValue& dest, std::string_view value) noexcept {
        dest = {};
        dest.kind = FieldValue::Kind::text;
        dest.text = value;
        return true;
    };
    if (std::strcmp(folded, "bmcode") == 0)
        return whole(out, definition.bm_code);
    if (std::strcmp(folded, "buildcostmetal") == 0)
        return whole(out, definition.build_cost_metal);
    if (std::strcmp(folded, "buildtime") == 0)
        return whole(out, definition.build_time);
    if (std::strcmp(folded, "builder") == 0)
        return flag(out, definition.builder);
    if (std::strcmp(folded, "canattack") == 0)
        return flag(out, definition.can_attack);
    if (std::strcmp(folded, "canfly") == 0)
        return flag(out, definition.can_fly);
    if (std::strcmp(folded, "canmove") == 0)
        return flag(out, definition.can_move);
    if (std::strcmp(folded, "category") == 0) {
        out = {};
        out.kind = FieldValue::Kind::list;
        return true;
    }
    if (std::strcmp(folded, "commander") == 0)
        return flag(out, definition.commander);
    if (std::strcmp(folded, "footprintx") == 0)
        return whole(out, definition.footprint_x);
    if (std::strcmp(folded, "footprintz") == 0)
        return whole(out, definition.footprint_z);
    if (std::strcmp(folded, "maxvelocity") == 0) {
        out = {};
        out.kind = FieldValue::Kind::fixed;
        out.integer = definition.max_velocity_fixed;
        return true;
    }
    if (std::strcmp(folded, "metalmake") == 0) {
        out = {};
        out.kind = FieldValue::Kind::real;
        out.real = definition.metal_make;
        return true;
    }
    if (std::strcmp(folded, "minwaterdepth") == 0)
        return whole(out, definition.min_water_depth);
    if (std::strcmp(folded, "name") == 0)
        return text(out, definition.display_name);
    if (std::strcmp(folded, "range") == 0) {
        if (definition.weapon_range <= 0)
            return false;
        return whole(out, definition.weapon_range);
    }
    if (std::strcmp(folded, "unitname") == 0)
        return text(out, definition.unit_name);
    return false;
}

const char* omitted_unit_reason(std::string_view key) noexcept {
    char folded[key_room];
    if (!fold_key(folded, sizeof folded, key))
        return nullptr;
    return omitted_reason(omitted_units, sizeof omitted_units / sizeof omitted_units[0], folded);
}

const char* omitted_weapon_reason(std::string_view key) noexcept {
    char folded[key_room];
    if (!fold_key(folded, sizeof folded, key))
        return nullptr;
    return omitted_reason(
        omitted_weapons, sizeof omitted_weapons / sizeof omitted_weapons[0], folded
    );
}

std::span<const std::string_view> feature_field_keys() noexcept {
    return feature_keys;
}

} // namespace oa::sim::brains
