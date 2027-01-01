// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's feature definitions: the keys, masks and asset calls
// of its FeatureDef over the reader both games share.

#include "oa/sim/map_runtime/feature_defs.hpp"
#include "oa/base/text.hpp"
#include "oa/data/defs_shared/flag_keys.hpp"
#include "oa/data/feature_defs/read.hpp"

#include "oa/formats/tdf.hpp"

#include <algorithm>
#include <string>

namespace oa::sim::map_runtime {
namespace {

namespace feature_defs = data::feature_defs;

static_assert(no_feature_index == feature_defs::no_feature);

constexpr uint16_t flag_forced_no_draw_under_gray = OA_FEATURE_FLAG_NO_DRAW_UNDER_GRAY;

constexpr data::defs_shared::FlagKey feature_flag_keys[] = {
    {"animating", OA_FEATURE_FLAG_ANIMATING},
    {"animtrans", OA_FEATURE_FLAG_ANIM_TRANS},
    {"shadtrans", OA_FEATURE_FLAG_SHAD_TRANS},
    {"flamable", OA_FEATURE_FLAG_FLAMABLE},
    {"geothermal", OA_FEATURE_FLAG_GEOTHERMAL},
    {"blocking", OA_FEATURE_FLAG_BLOCKING},
    {"reclaimable", OA_FEATURE_FLAG_RECLAIMABLE},
    {"autoreclaimable", OA_FEATURE_FLAG_AUTO_RECLAIMABLE, 1},
    {"indestructible", OA_FEATURE_FLAG_INDESTRUCTIBLE},
    {"nodisplayinfo", OA_FEATURE_FLAG_NO_DISPLAY_INFO},
    {"nodrawundergray", OA_FEATURE_FLAG_NO_DRAW_UNDER_GRAY},
};

// Names whose features are always drawn over the mapped-but-unseen layer.
constexpr std::string_view forced_gray_names[] = {
    "dragons teeth", "dragons teeth core", "fortification", "fortification core"
};

void store_u32(uint8_t* bytes, uint32_t value) noexcept {
    for (std::size_t i = 0; i < 4; ++i)
        bytes[i] = static_cast<uint8_t>((value >> (8 * i)) & 0xffu);
}

// The reclaim sequences, which play once like the burn and die sequences.
constexpr feature_defs::SequenceKey<FeatureDef> reclamate_keys[] = {
    {"seqnamereclamate",
     true,
     [](FeatureDef& def, uint32_t sequence) { def.seq_name_reclamate = sequence; }},
    {"seqnamereclamateshad", true, [](FeatureDef& def, uint32_t sequence) {
         def.seq_name_reclamate_shadow = sequence;
     }},
};

/// How Total Annihilation reads a feature section into a FeatureDef.
struct Policy {
    using Record = FeatureDef;

    static constexpr uint16_t picture_mask = OA_FEATURE_FLAG_SPRITE;
    static constexpr uint16_t animating_mask = OA_FEATURE_FLAG_ANIMATING;
    static constexpr auto file = &FeatureDef::animation_file;
    static constexpr std::string_view reuse_word = reused_animation_name;
    // A name always keeps its terminating NUL; a description that fills its field has none.
    static constexpr std::size_t name_limit = sizeof(FeatureDef::name) - 1;
    static constexpr std::size_t description_limit = sizeof(FeatureDef::description);
    static constexpr bool empty_object_is_picture = true;
    static constexpr bool empty_sequence_opens = false;
    // A feature or wreck no document defines is an error.
    static constexpr bool missing_stops = true;
    static constexpr bool keeps_names = false;
    static constexpr feature_defs::LinkKey<FeatureDef> links[] = {
        {"featuredead", [](FeatureDef& def, uint16_t index) { def.dead_feature = index; }},
        {"featurereclamate",
         [](FeatureDef& def, uint16_t index) { def.reclamate_feature = index; }},
        {"featureburnt", [](FeatureDef& def, uint16_t index) { def.burnt_feature = index; }},
    };

    std::vector<FeatureDef>& records;
    std::span<uint8_t> height_high;
    std::span<const formats::tdf::OwnedDocument> documents;
    const FeatureDefHost* host{};

    static oa_ref32 archive(const FeatureDef& def) noexcept { return def.animation; }

    // An object feature keeps its model's ref in the bytes of the file name.
    void open_object(FeatureDef& def, const char* object_name) const {
        const oa_ref32 object = host != nullptr && host->load_object != nullptr
                                    ? host->load_object(host->context, object_name)
                                    : 0;
        store_u32(reinterpret_cast<uint8_t*>(def.animation_file), object);
    }

    oa_ref32 open_picture(FeatureDef& def, const char* gaf_name) const {
        def.animation = host != nullptr && host->load_animation != nullptr
                            ? host->load_animation(host->context, gaf_name)
                            : 0;
        return def.animation;
    }

    oa_ref32 open_sequence(
        const feature_defs::SequenceKey<FeatureDef>& key, oa_ref32 archive, const char* name
    ) const {
        if (host == nullptr || host->find_sequence == nullptr)
            return 0;
        return host->find_sequence(host->context, archive, name, key.one_shot);
    }

    void own_sequences(FeatureDef& def, const formats::tdf::Block* section, oa_ref32 archive) {
        for (const auto& key : reclamate_keys)
            feature_defs::read_sequence(*this, def, section, key, archive);
    }

    // An integer whose low 16 bits are kept, so -1 reads as 65535.
    static float energy(const formats::tdf::Block* section) {
        return static_cast<float>(
            static_cast<uint32_t>(formats::tdf::get_int(section, "energy", 0)) & 0xffffu
        );
    }

    static uint32_t flags(const formats::tdf::Block* section, uint32_t word) {
        return data::defs_shared::read_flags(section, feature_flag_keys, word);
    }

    void own_keys(FeatureDef& def, const formats::tdf::Block* section, std::string_view name) {
        def.reproduce = static_cast<int8_t>(formats::tdf::get_int(section, "reproduce", 0));
        def.reproduce_area =
            static_cast<int8_t>(formats::tdf::get_int(section, "reproducearea", 0));
        def.metal = static_cast<float>(
            static_cast<uint32_t>(formats::tdf::get_int(section, "metal", 0)) & 0xffffu
        );
        constexpr int32_t tallest = 32767;
        constexpr unsigned record_bits = 8;
        const auto index = records.size();
        if (index < height_high.size())
            height_high[index] = static_cast<uint8_t>(
                std::clamp(formats::tdf::get_int(section, "height", 0), 0, tallest) >> record_bits
            );
        for (const auto forced : forced_gray_names)
            if (base::text::iequals(name, forced))
                def.flags |= flag_forced_no_draw_under_gray;
    }

    // The burn weapon is a weapon's name.
    oa_ref32 burn_weapon(const formats::tdf::Block* section) const {
        char weapon_name[feature_defs::text_capacity];
        if (!formats::tdf::get_string(section, "burnweapon", weapon_name, sizeof weapon_name, "") ||
            weapon_name[0] == '\0')
            return 0;
        return host != nullptr && host->find_weapon != nullptr
                   ? host->find_weapon(host->context, weapon_name)
                   : 0;
    }

    /// Starts a definition-level cursor on a sequence's first frame.
    ///
    /// Leaves the cursor's reserved bytes as they were. A host without a frame
    /// resolver leaves the duration and the repeat flag zero.
    ///
    /// @param[out] cursor FeatureDef.animation_cursor or FeatureDef.shadow_cursor
    /// @param sequence sequence ref to start
    void start_cursor(FeatureDefCursor& cursor, oa_ref32 sequence) const {
        uint16_t frame_count = 0;
        uint8_t repeat = 0;
        uint16_t duration = 0;
        if (host != nullptr && host->sequence_frame != nullptr)
            host->sequence_frame(host->context, sequence, 0, &frame_count, &repeat, &duration);
        cursor.frame = 0;
        cursor.remaining = duration;
        cursor.repeat = repeat;
        cursor.sequence = sequence;
    }
};

FeatureIndexResult result_of(const feature_defs::Loaded& loaded) {
    switch (loaded.failure) {
    case feature_defs::Failure::missing:
        return {
            no_feature_index,
            Error{
                ErrorCode::missing_feature_definition,
                "feature definition is missing: " + loaded.name
            }
        };
    case feature_defs::Failure::full:
        return {
            no_feature_index, Error{ErrorCode::feature_table_mismatch, "feature table is full"}
        };
    case feature_defs::Failure::none:
        break;
    }
    return {loaded.index, std::nullopt};
}

} // namespace

uint16_t burnt_feature(const FeatureDef& def) noexcept {
    return def.burnt_feature;
}

uint16_t reclamate_feature(const FeatureDef& def) noexcept {
    return def.reclamate_feature;
}

const formats::tdf::Block* find_feature_section(
    std::span<const formats::tdf::OwnedDocument> documents, std::string_view name
) {
    return feature_defs::find_section(documents, name);
}

uint16_t find_feature_index(std::span<const FeatureDef> defs, std::string_view name) {
    return feature_defs::find_name(defs, name);
}

FeatureIndexResult load_feature_def(
    FeatureDefTable& table,
    std::span<const formats::tdf::OwnedDocument> documents,
    std::string_view name,
    const FeatureDefHost* host
) {
    Policy policy{table.defs, table.height_high, documents, host};
    return result_of(feature_defs::load(policy, name));
}

FeatureIndexResult find_or_load_feature(
    FeatureDefTable& table,
    std::span<const formats::tdf::OwnedDocument> documents,
    std::string_view name,
    const FeatureDefHost* host
) {
    Policy policy{table.defs, table.height_high, documents, host};
    return result_of(feature_defs::find_or_load(policy, name));
}

std::optional<Error> init_feature_table(
    FeatureDefTable& table,
    const formats::tnt::Map& map,
    std::span<const formats::tdf::OwnedDocument> documents,
    const FeatureDefHost* host
) {
    table.defs.clear();
    table.defs.reserve(map.features.size());
    for (const auto& feature : map.features) {
        const auto loaded = load_feature_def(table, documents, feature.name, host);
        if (!loaded.ok())
            return loaded.error;
    }
    return std::nullopt;
}

std::optional<Error> load_feature_links(
    FeatureDefTable& table,
    std::span<const formats::tdf::OwnedDocument> documents,
    const FeatureDefHost* host
) {
    Policy policy{table.defs, table.height_high, documents, host};
    return result_of(feature_defs::link_wrecks(policy)).error;
}

} // namespace oa::sim::map_runtime
