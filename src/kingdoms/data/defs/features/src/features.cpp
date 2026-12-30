// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' feature definitions: the keys, masks, saved names and host calls
// of its feature record over the reader both games share. Pictures and models
// stay closed unless a host opens them.

#include "oa/kingdoms/data/defs_features.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/text.hpp"
#include "oa/data/defs_shared/flag_keys.hpp"
#include "oa/data/feature_defs/read.hpp"
#include "oa/formats/hpi.hpp"

#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::data::defs_features {
namespace {

namespace defs_shared = oa::data::defs_shared;
namespace feature_defs = oa::data::feature_defs;

using formats::tdf::Block;
using formats::tdf::Document;
using formats::tdf::OwnedDocument;

constexpr uint16_t kNone = OA_KINGDOMS_NO_FEATURE;

static_assert(kNone == feature_defs::no_feature);
static_assert(feature_table_limit == feature_defs::no_feature);
static_assert(feature_text_capacity == feature_defs::text_capacity);

// The keys before and after indestructible, which also decides whether a feature decays.
constexpr defs_shared::FlagKey flag_keys[] = {
    {"animating", OA_KINGDOMS_FEATURE_ANIMATING},
    {"animtrans", OA_KINGDOMS_FEATURE_ANIM_TRANS},
    {"shadtrans", OA_KINGDOMS_FEATURE_SHAD_TRANS},
    {"flamable", OA_KINGDOMS_FEATURE_FLAMABLE},
    {"blocking", OA_KINGDOMS_FEATURE_BLOCKING},
    {"reclaimable", OA_KINGDOMS_FEATURE_RECLAIMABLE},
    {"autoreclaimable", OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE, 1},
};

constexpr defs_shared::FlagKey later_flag_keys[] = {
    {"nodisplayinfo", OA_KINGDOMS_FEATURE_NO_DISPLAY_INFO},
    {"nodrawundergray", OA_KINGDOMS_FEATURE_NO_DRAW_UNDER_GRAY},
    {"resurrectable", OA_KINGDOMS_FEATURE_RESURRECTABLE},
    {"animatable", OA_KINGDOMS_FEATURE_ANIMATABLE},
    {"noshadow", OA_KINGDOMS_FEATURE_NO_SHADOW},
    {"isbuilding", OA_KINGDOMS_FEATURE_BUILDING},
    {"isstone", OA_KINGDOMS_FEATURE_STONE},
    {"isfrozen", OA_KINGDOMS_FEATURE_FROZEN},
    {"RandomOrientation", OA_KINGDOMS_FEATURE_RANDOM_ORIENTATION},
};

void copy_text(char* field, const char* text) noexcept {
    oa::base::text::copy_padded(field, text != nullptr ? text : "", feature_text_capacity);
    field[feature_text_capacity - 1] = '\0';
}

int32_t lookup_sound(const FeatureSources* sources, const char* name) noexcept {
    if (sources == nullptr || sources->sound_classes == nullptr || sources->sound_class_count <= 0)
        return -1;
    for (int32_t index = 0; index < sources->sound_class_count; ++index) {
        const char* entry = sources->sound_classes[index];
        if (entry != nullptr && formats::tdf::compare_nocase(entry, name) == 0)
            return index;
    }
    return -1;
}

uint32_t category_hash(char* text) noexcept {
    for (char* at = text; *at != '\0'; ++at) {
        const auto byte = static_cast<unsigned char>(*at);
        if (byte >= 'A' && byte <= 'Z')
            *at = static_cast<char>(byte + 0x20);
    }
    const auto length = static_cast<int32_t>(std::strlen(text));
    return formats::tdf::buffer_hash(reinterpret_cast<const uint8_t*>(text), length);
}

int32_t ticks_of(double seconds) noexcept {
    return oa::base::game_math::truncate_low32(seconds * 30.0);
}

void match_side(
    oa::kingdoms::KingdomsFeature* feature, const char* object_name, const FeatureSources* sources
) noexcept {
    char prefix[4];
    oa::base::text::copy_padded(prefix, object_name, 3);
    prefix[3] = '\0';
    const oa::kingdoms::KingdomsSide* matched = nullptr;
    if (sources != nullptr && sources->sides != nullptr && sources->side_count > 0) {
        for (int32_t index = 0; index < sources->side_count; ++index) {
            char side_prefix[5];
            std::memcpy(side_prefix, sources->sides[index].nameprefix, 4);
            side_prefix[4] = '\0';
            if (formats::tdf::compare_nocase(prefix, side_prefix) == 0)
                matched = &sources->sides[index];
        }
    }
    if (matched != nullptr) {
        feature->palette = matched->palette;
        feature->stone = matched->stone;
        feature->frozen = matched->frozen;
        return;
    }
    feature->stone = 0;
    feature->frozen = 0;
    feature->palette = sources != nullptr ? sources->feature_palette : 0;
}

// Where each of the shared sequence keys keeps its name.
struct SavedName {
    char (FeatureText::*saved)[feature_text_capacity]{};
    uint32_t bit{};
};

constexpr SavedName sequence_names[] = {
    {&FeatureText::sequence, key_sequence},
    {&FeatureText::shadow, key_shadow},
    {&FeatureText::burn, key_burn},
    {&FeatureText::burn_shadow, key_burn_shadow},
    {&FeatureText::die, key_die},
    {&FeatureText::die_shadow, key_die_shadow},
};

static_assert(
    std::size(sequence_names) ==
    std::size(feature_defs::sequence_keys<oa::kingdoms::KingdomsFeature>)
);

constexpr SavedName link_names[] = {
    {&FeatureText::dead, key_dead},
    {&FeatureText::burnt, key_burnt},
};

/// How Kingdoms reads a feature section into a feature record and the names beside it.
struct Policy {
    using Record = oa::kingdoms::KingdomsFeature;

    static constexpr uint32_t picture_mask = OA_KINGDOMS_FEATURE_PICTURE;
    static constexpr uint32_t animating_mask = OA_KINGDOMS_FEATURE_ANIMATING;
    static constexpr auto file = &Record::filename;
    static constexpr std::string_view reuse_word = "REUSE";
    // A name that fills its field has no terminating NUL; a description always has one.
    static constexpr std::size_t name_limit = OA_KINGDOMS_FEATURE_NAME_BYTES;
    static constexpr std::size_t description_limit = OA_KINGDOMS_FEATURE_DESCRIPTION_BYTES - 1;
    // An object key makes a model feature even when its value is empty.
    static constexpr bool empty_object_is_picture = false;
    static constexpr bool empty_sequence_opens = true;
    // A feature or wreck no file defines is the none index.
    static constexpr bool missing_stops = false;
    static constexpr bool keeps_names = true;
    static constexpr feature_defs::LinkKey<Record> links[] = {
        {"featuredead", [](Record& feature, uint16_t index) { feature.dead_feature = index; }},
        {"featureburnt", [](Record& feature, uint16_t index) { feature.burnt_feature = index; }},
    };

    FeatureTable& table;
    std::vector<Record>& records;
    std::span<const OwnedDocument> documents;
    const FeatureSources* sources{};
    const FeatureHost* host{};
    /// The names of the record being read, pushed beside it.
    FeatureText text{};

    Policy(
        FeatureTable& into, std::span<const OwnedDocument> open, const FeatureSources* from
    ) noexcept
        : table(into), records(into.features), documents(open), sources(from),
          host(from != nullptr ? from->host : nullptr) {}

    static uint32_t archive(const Record& feature) noexcept { return feature.gaf; }

    void keep_picture_name(const char* filename) noexcept {
        text.present |= key_filename;
        copy_text(text.filename, filename);
    }

    void open_object(Record& feature, const char* object_name) {
        text.present |= key_object;
        copy_text(text.object, object_name);
        if (host != nullptr && host->open_model != nullptr)
            feature.model = host->open_model(host->user, object_name);
        match_side(&feature, object_name, sources);
    }

    uint32_t open_picture(Record& feature, const char* filename) const {
        if (host != nullptr && host->open_picture != nullptr)
            feature.gaf = host->open_picture(host->user, filename);
        return feature.gaf;
    }

    // A sequence that plays once has its mode set to 0 when it opens.
    uint32_t open_sequence(
        const feature_defs::SequenceKey<Record>& key, uint32_t picture, const char* name
    ) {
        const SavedName& kept = sequence_names[&key - feature_defs::sequence_keys<Record>];
        text.present |= kept.bit;
        copy_text(text.*kept.saved, name);
        uint32_t sequence = 0;
        if (host != nullptr && host->open_sequence != nullptr)
            sequence = host->open_sequence(host->user, picture, name);
        if (key.one_shot && sequence != 0 && host != nullptr && host->mark_sequence != nullptr)
            host->mark_sequence(host->user, sequence, 0);
        return sequence;
    }

    // A flame is a picture file and a sequence of one name. Opening one sets the
    // burn sequence's mode to 1 when that sequence was opened.
    uint32_t read_flame(
        const Record& feature, const Block* section, const char* key, const SavedName& kept
    ) {
        char buffer[feature_text_capacity];
        if (!formats::tdf::get_string(section, key, buffer, sizeof buffer, nullptr))
            return 0;
        text.present |= kept.bit;
        copy_text(text.*kept.saved, buffer);
        uint32_t sequence = 0;
        if (host != nullptr && host->open_flame != nullptr)
            sequence = host->open_flame(host->user, buffer);
        if (sequence != 0 && host != nullptr && host->mark_sequence != nullptr)
            host->mark_sequence(host->user, sequence, 0);
        if (feature.seq_name_burn != 0 && host != nullptr && host->mark_sequence != nullptr)
            host->mark_sequence(host->user, feature.seq_name_burn, 1);
        return sequence;
    }

    void own_sequences(Record& feature, const Block* section, uint32_t) {
        feature.seq_name_front_flame = read_flame(
            feature, section, "seqnamefrontflame", {&FeatureText::front_flame, key_front_flame}
        );
        feature.seq_name_back_flame = read_flame(
            feature, section, "seqnamebackflame", {&FeatureText::back_flame, key_back_flame}
        );
    }

    static float energy(const Block* section) noexcept {
        return static_cast<float>(formats::tdf::get_double(section, "energy", 0.0));
    }

    // A feature that is not indestructible decays.
    static uint32_t flags(const Block* section, uint32_t word) noexcept {
        word = defs_shared::read_flags(section, flag_keys, word);
        const int32_t indestructible = formats::tdf::get_int(section, "indestructible", 0);
        if ((indestructible & 1) == 0) {
            word &= ~OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
            word |= OA_KINGDOMS_FEATURE_DECAYS;
        } else {
            word |= OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
            word &= ~OA_KINGDOMS_FEATURE_DECAYS;
        }
        return defs_shared::read_flags(section, later_flag_keys, word);
    }

    void own_keys(Record& feature, const Block* section, std::string_view) {
        char category[feature_text_capacity];
        if (formats::tdf::get_string(
                section, "damagecategory", category, sizeof category, nullptr
            )) {
            text.present |= key_damage_category;
            copy_text(text.damage_category, category);
            feature.damage_category = category_hash(category);
        }
        feature.sound_class = -1;
        char sound_name[feature_text_capacity];
        if (formats::tdf::get_string(
                section, "soundclass", sound_name, sizeof sound_name, nullptr
            )) {
            text.present |= key_sound_class;
            copy_text(text.sound_class, sound_name);
            feature.sound_class = lookup_sound(sources, sound_name);
        }
        if (feature.sound_class >= 0) {
            const int32_t delay = ticks_of(formats::tdf::get_double(section, "sounddelay", -1.0));
            feature.sound_delay = delay;
            if (delay < 1)
                feature.sound_class = -1;
            feature.sound_variance =
                ticks_of(formats::tdf::get_double(section, "soundvariance", 0.0));
        }
        feature.sacred_site =
            static_cast<float>(formats::tdf::get_double(section, "sacredsite", 0.0));
        feature.decompose_time =
            static_cast<uint32_t>(
                ticks_of(formats::tdf::get_double(section, "decomposetime", 0.0))
            ) &
            0xffffu;
    }

    // The burn weapon is a block of the section.
    uint32_t burn_weapon(const Block* section) {
        const Block* burn = formats::tdf::find_child(section, "BurnWeapon");
        if (burn == nullptr)
            return 0;
        text.present |= key_burn_weapon;
        if (host == nullptr || host->open_burn_weapon == nullptr)
            return 0;
        return host->open_burn_weapon(host->user, burn);
    }

    void start_cursor(oa::kingdoms::KingdomsFeatureCursor& cursor, uint32_t sequence) const {
        if (host != nullptr && host->start_cursor != nullptr)
            host->start_cursor(host->user, &cursor, sequence);
    }

    void push_names() {
        table.text.push_back(text);
        text = FeatureText{};
    }

    void keep_link_name(std::size_t index, std::size_t slot, const char* name) noexcept {
        table.text[index].present |= link_names[slot].bit;
        copy_text(table.text[index].*link_names[slot].saved, name);
    }
};

uint16_t append_section(
    FeatureTable* table,
    const Block* section,
    const char* requested_name,
    const FeatureSources* sources
) {
    Policy policy(*table, {}, sources);
    return feature_defs::append(policy, section, requested_name).index;
}

void link_wrecks(FeatureTable* table, const FeatureFiles& files, const FeatureSources* sources) {
    Policy policy(*table, files.documents, sources);
    (void)feature_defs::link_wrecks(policy);
}

bool already_seen(const std::vector<uint16_t>& seen, uint16_t index) noexcept {
    for (const uint16_t entry : seen)
        if (entry == index)
            return true;
    return false;
}

void clear_rotting(FeatureTable* table) {
    constexpr uint32_t permanent_and_blocking =
        OA_KINGDOMS_FEATURE_INDESTRUCTIBLE | OA_KINGDOMS_FEATURE_BLOCKING;
    for (uint32_t index = 0; index < table->features.size(); ++index) {
        if ((table->features[index].flags & OA_KINGDOMS_FEATURE_DECAYS) == 0)
            continue;
        std::vector<uint16_t> seen;
        seen.push_back(static_cast<uint16_t>(index));
        bool permanent = false;
        for (uint32_t cursor = 0; cursor < seen.size(); ++cursor) {
            const oa::kingdoms::KingdomsFeature& feature = table->features[seen[cursor]];
            if ((feature.flags & permanent_and_blocking) == permanent_and_blocking) {
                permanent = true;
                break;
            }
            const uint16_t dead = feature.dead_feature;
            const uint16_t burnt = feature.burnt_feature;
            if (dead != kNone && dead < table->features.size() && !already_seen(seen, dead))
                seen.push_back(dead);
            if (burnt != kNone && burnt < table->features.size() && !already_seen(seen, burnt))
                seen.push_back(burnt);
        }
        if (permanent)
            table->features[index].flags &= ~OA_KINGDOMS_FEATURE_DECAYS;
    }
}

bool parse_files(
    std::span<const FeatureFile> files, FeatureFiles* parsed, formats::tdf::ParseError* error
) {
    parsed->documents.clear();
    parsed->documents.reserve(files.size());
    for (const FeatureFile& file : files) {
        if (file.text == nullptr || file.length == 0)
            return false;
        OwnedDocument document;
        if (!document.parse(std::string_view(file.text, file.length), error))
            return false;
        parsed->documents.push_back(std::move(document));
    }
    return true;
}

bool load_parsed_catalog(
    FeatureTable* table, const FeatureFiles& files, const FeatureSources* sources
) {
    for (const OwnedDocument& document : files.documents) {
        const uint32_t count = formats::tdf::child_count(document.root());
        for (uint32_t index = 0; index < count; ++index) {
            const Block* section = formats::tdf::child_at(document.root(), index);
            if (section == nullptr || section->name == nullptr)
                continue;
            if (find(table, section->name) != kNone)
                continue;
            if (append_section(table, section, section->name, sources) == kNone)
                break;
        }
    }
    link_wrecks(table, files, sources);
    clear_rotting(table);
    return true;
}

} // namespace

void net_list_feature_files(const AssetStore& store, FeatureFiles& files) {
    files.documents.clear();
    // A subdirectory can have entries in several archives. Ask the whole
    // mount list for its contents each time the directory appears.
    const auto visit = [&](const auto& self, const std::string& directory) -> void {
        for (const auto& entry : store.find(directory + "\\*")) {
            if (entry.name == "." || entry.name == "..")
                continue;
            const auto path = directory + "\\" + entry.name;
            if (entry.directory) {
                self(self, path);
                continue;
            }
            if (!match_wildcard(entry.name, "*.tdf"))
                continue;
            const auto data = store.read_if_present(path);
            if (!data || data->bytes.empty())
                continue;
            const auto& bytes = data->bytes;
            if (bytes.size() > formats::tdf::max_input_bytes)
                continue;
            OwnedDocument document;
            if (document.parse(
                    {reinterpret_cast<const char*>(bytes.data()), bytes.size()},
                    nullptr,
                    data->archived
                ))
                files.documents.push_back(std::move(document));
        }
    };
    visit(visit, "features");
}

const Block* feature_section(const FeatureFiles& files, const KingdomsFeature& feature) noexcept {
    return feature_defs::find_section(files.documents, feature_defs::stored_name(feature));
}

void release_feature_files(FeatureFiles& files) noexcept {
    std::vector<OwnedDocument>{}.swap(files.documents);
}

FeatureFiles::~FeatureFiles() noexcept {
    release_feature_files(*this);
}

void reset(FeatureTable* table) noexcept {
    if (table == nullptr)
        return;
    table->features.clear();
    table->text.clear();
}

uint16_t find(const FeatureTable* table, const char* name) noexcept {
    if (table == nullptr || name == nullptr)
        return kNone;
    return feature_defs::find_name(std::span<const KingdomsFeature>(table->features), name);
}

uint16_t load_feature(
    FeatureTable* table, const Document* document, const char* name, const FeatureSources* sources
) {
    if (table == nullptr || document == nullptr || name == nullptr)
        return kNone;
    const Block* section = formats::tdf::find_child(document->root, name);
    if (section == nullptr)
        return kNone;
    return append_section(table, section, name, sources);
}

bool load_text(
    const char* text,
    uint32_t length,
    FeatureTable* table,
    const FeatureSources* sources,
    formats::tdf::ParseError* error
) {
    const FeatureFile file{text, length};
    return load_catalog(std::span<const FeatureFile>(&file, 1), table, sources, error);
}

bool load_catalog(
    std::span<const FeatureFile> files,
    FeatureTable* table,
    const FeatureSources* sources,
    formats::tdf::ParseError* error
) {
    if (table == nullptr)
        return false;
    reset(table);
    FeatureFiles parsed;
    if (!parse_files(files, &parsed, error)) {
        reset(table);
        return false;
    }
    return load_parsed_catalog(table, parsed, sources);
}

bool load_names(
    std::span<const FeatureFile> files,
    std::span<const char* const> names,
    FeatureTable* table,
    const FeatureSources* sources,
    formats::tdf::ParseError* error
) {
    if (table == nullptr)
        return false;
    FeatureFiles parsed;
    if (!parse_files(files, &parsed, error)) {
        reset(table);
        return false;
    }
    return load_feature_names(parsed, names, table, sources);
}

uint16_t load_named_feature(
    const FeatureFiles& files, const char* name, FeatureTable& table, const FeatureSources* sources
) {
    if (name == nullptr)
        return kNone;
    Policy policy(table, files.documents, sources);
    return feature_defs::load(policy, name).index;
}

bool load_feature_names(
    const FeatureFiles& parsed,
    std::span<const char* const> names,
    FeatureTable* table,
    const FeatureSources* sources
) {
    if (table == nullptr)
        return false;
    reset(table);
    for (const char* name : names) {
        if (load_named_feature(parsed, name, *table, sources) == kNone) {
            reset(table);
            return false;
        }
    }
    link_wrecks(table, parsed, sources);
    clear_rotting(table);
    return true;
}

} // namespace oa::kingdoms::data::defs_features
