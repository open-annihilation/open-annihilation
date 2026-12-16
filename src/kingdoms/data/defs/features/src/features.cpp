// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature definitions from feature files. Pictures and models stay closed
// unless a host opens them. A repeated picture name reuses the earlier one.

#include "oa/kingdoms/data/defs_features.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"

#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::data::defs_features {
namespace {

using formats::tdf::Block;
using formats::tdf::Document;
using formats::tdf::OwnedDocument;

constexpr uint16_t kNone = OA_KINGDOMS_NO_FEATURE;
constexpr std::size_t kNameBytes = OA_KINGDOMS_FEATURE_NAME_BYTES;
constexpr std::size_t kFilenameBytes = OA_KINGDOMS_FEATURE_FILENAME_BYTES;

void write_bit(uint32_t* flags, uint32_t mask, int32_t value) noexcept {
    if ((value & 1) != 0)
        *flags |= mask;
    else
        *flags &= ~mask;
}

void copy_text(char* field, const char* text) noexcept {
    oa::base::text::copy_padded(field, text != nullptr ? text : "", feature_text_capacity);
    field[feature_text_capacity - 1] = '\0';
}

void terminated_name(const char* field, char* out) noexcept {
    std::memcpy(out, field, kNameBytes);
    out[kNameBytes] = '\0';
}

const FeatureHost* host_of(const FeatureSources* sources) noexcept {
    return sources != nullptr ? sources->host : nullptr;
}

const Block* find_section(const FeatureFiles& files, const char* name) noexcept {
    for (const OwnedDocument& document : files.documents) {
        if (const Block* found = formats::tdf::find_child(document.root(), name))
            return found;
    }
    return nullptr;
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

uint32_t
open_named_sequence(const FeatureHost* host, uint32_t picture, const char* name, bool mark_closed) {
    uint32_t sequence = 0;
    if (host != nullptr && host->open_sequence != nullptr)
        sequence = host->open_sequence(host->user, picture, name);
    if (mark_closed && sequence != 0 && host != nullptr && host->mark_sequence != nullptr)
        host->mark_sequence(host->user, sequence, 0);
    return sequence;
}

bool read_sequence_key(
    const Block* section,
    const char* key,
    char* saved,
    uint32_t bit,
    FeatureText* text,
    uint32_t picture,
    const FeatureHost* host,
    bool mark_closed,
    uint32_t* stored
) {
    char buffer[feature_text_capacity];
    if (!formats::tdf::get_string(section, key, buffer, sizeof buffer, nullptr))
        return false;
    text->present |= bit;
    copy_text(saved, buffer);
    *stored = open_named_sequence(host, picture, buffer, mark_closed);
    return true;
}

void read_flame(
    const Block* section,
    const char* key,
    char* saved,
    uint32_t bit,
    FeatureText* text,
    oa::kingdoms::KingdomsFeature* feature,
    const FeatureHost* host,
    uint32_t* stored
) {
    char buffer[feature_text_capacity];
    if (!formats::tdf::get_string(section, key, buffer, sizeof buffer, nullptr))
        return;
    text->present |= bit;
    copy_text(saved, buffer);
    uint32_t sequence = 0;
    if (host != nullptr && host->open_flame != nullptr)
        sequence = host->open_flame(host->user, buffer);
    *stored = sequence;
    if (sequence != 0 && host != nullptr && host->mark_sequence != nullptr)
        host->mark_sequence(host->user, sequence, 0);
    if (feature->seq_name_burn != 0 && host != nullptr && host->mark_sequence != nullptr)
        host->mark_sequence(host->user, feature->seq_name_burn, 1);
}

void read_picture(
    oa::kingdoms::KingdomsFeature* feature,
    FeatureText* text,
    const Block* section,
    const FeatureTable* earlier,
    const FeatureHost* host
) {
    feature->flags |= OA_KINGDOMS_FEATURE_PICTURE;
    char filename[feature_text_capacity];
    const bool named = formats::tdf::get_string(section, "filename", filename, sizeof filename, "");
    if (named) {
        text->present |= key_filename;
        copy_text(text->filename, filename);
    } else {
        filename[0] = '\0';
    }

    uint32_t picture = 0;
    bool reused = false;
    for (const oa::kingdoms::KingdomsFeature& previous : earlier->features) {
        if (std::strncmp(previous.filename, filename, kFilenameBytes) == 0) {
            feature->gaf = 0;
            std::memcpy(feature->filename, "REUSE", 6);
            picture = previous.gaf;
            reused = true;
            break;
        }
    }
    if (!reused) {
        if (host != nullptr && host->open_picture != nullptr)
            feature->gaf = host->open_picture(host->user, filename);
        oa::base::text::copy_padded(feature->filename, filename, kFilenameBytes);
        picture = feature->gaf;
    }

    read_sequence_key(
        section,
        "seqname",
        text->sequence,
        key_sequence,
        text,
        picture,
        host,
        false,
        &feature->seq_name
    );
    read_sequence_key(
        section,
        "seqnameshad",
        text->shadow,
        key_shadow,
        text,
        picture,
        host,
        false,
        &feature->seq_name_shadow
    );
    read_sequence_key(
        section,
        "seqnameburn",
        text->burn,
        key_burn,
        text,
        picture,
        host,
        true,
        &feature->seq_name_burn
    );
    read_sequence_key(
        section,
        "seqnameburnshad",
        text->burn_shadow,
        key_burn_shadow,
        text,
        picture,
        host,
        true,
        &feature->seq_name_burn_shadow
    );
    read_sequence_key(
        section, "seqnamedie", text->die, key_die, text, picture, host, true, &feature->seq_name_die
    );
    read_sequence_key(
        section,
        "seqnamedieshad",
        text->die_shadow,
        key_die_shadow,
        text,
        picture,
        host,
        true,
        &feature->seq_name_die_shadow
    );
    read_flame(
        section,
        "seqnamefrontflame",
        text->front_flame,
        key_front_flame,
        text,
        feature,
        host,
        &feature->seq_name_front_flame
    );
    read_flame(
        section,
        "seqnamebackflame",
        text->back_flame,
        key_back_flame,
        text,
        feature,
        host,
        &feature->seq_name_back_flame
    );
}

void read_object(
    oa::kingdoms::KingdomsFeature* feature,
    FeatureText* text,
    const Block* section,
    const FeatureSources* sources
) {
    char object_name[feature_text_capacity];
    formats::tdf::get_string(section, "object", object_name, sizeof object_name, "");
    text->present |= key_object;
    copy_text(text->object, object_name);
    feature->flags &= ~OA_KINGDOMS_FEATURE_PICTURE;
    const FeatureHost* host = host_of(sources);
    if (host != nullptr && host->open_model != nullptr)
        feature->model = host->open_model(host->user, object_name);
    match_side(feature, object_name, sources);
}

void read_numbers(
    oa::kingdoms::KingdomsFeature* feature, const Block* section, const FeatureHost* host
) {
    feature->spread_chance =
        static_cast<uint8_t>(formats::tdf::get_int(section, "spreadchance", 0));
    feature->energy = static_cast<float>(formats::tdf::get_double(section, "energy", 0.0));
    feature->damage = static_cast<uint16_t>(formats::tdf::get_int(section, "damage", 0));
    feature->sacred_site = static_cast<float>(formats::tdf::get_double(section, "sacredsite", 0.0));

    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_ANIMATING,
        formats::tdf::get_int(section, "animating", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_ANIM_TRANS,
        formats::tdf::get_int(section, "animtrans", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_SHAD_TRANS,
        formats::tdf::get_int(section, "shadtrans", 0)
    );
    write_bit(
        &feature->flags, OA_KINGDOMS_FEATURE_FLAMABLE, formats::tdf::get_int(section, "flamable", 0)
    );
    write_bit(
        &feature->flags, OA_KINGDOMS_FEATURE_BLOCKING, formats::tdf::get_int(section, "blocking", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_RECLAIMABLE,
        formats::tdf::get_int(section, "reclaimable", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE,
        formats::tdf::get_int(section, "autoreclaimable", 1)
    );
    const int32_t indestructible = formats::tdf::get_int(section, "indestructible", 0);
    if ((indestructible & 1) == 0) {
        feature->flags &= ~OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
        feature->flags |= OA_KINGDOMS_FEATURE_DECAYS;
    } else {
        feature->flags |= OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
        feature->flags &= ~OA_KINGDOMS_FEATURE_DECAYS;
    }
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_NO_DISPLAY_INFO,
        formats::tdf::get_int(section, "nodisplayinfo", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_NO_DRAW_UNDER_GRAY,
        formats::tdf::get_int(section, "nodrawundergray", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_RESURRECTABLE,
        formats::tdf::get_int(section, "resurrectable", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_ANIMATABLE,
        formats::tdf::get_int(section, "animatable", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_NO_SHADOW,
        formats::tdf::get_int(section, "noshadow", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_BUILDING,
        formats::tdf::get_int(section, "isbuilding", 0)
    );
    write_bit(
        &feature->flags, OA_KINGDOMS_FEATURE_STONE, formats::tdf::get_int(section, "isstone", 0)
    );
    write_bit(
        &feature->flags, OA_KINGDOMS_FEATURE_FROZEN, formats::tdf::get_int(section, "isfrozen", 0)
    );
    write_bit(
        &feature->flags,
        OA_KINGDOMS_FEATURE_RANDOM_ORIENTATION,
        formats::tdf::get_int(section, "RandomOrientation", 0)
    );

    feature->spark_time =
        static_cast<uint16_t>(ticks_of(formats::tdf::get_double(section, "sparktime", 0.0)));
    feature->decompose_time =
        static_cast<uint32_t>(ticks_of(formats::tdf::get_double(section, "decomposetime", 0.0))) &
        0xffffu;

    const Block* burn = formats::tdf::find_child(section, "BurnWeapon");
    if (burn == nullptr) {
        feature->burn_weapon = 0;
    } else {
        // The bit is recorded by the caller through the text the caller owns.
        if (host != nullptr && host->open_burn_weapon != nullptr)
            feature->burn_weapon = host->open_burn_weapon(host->user, burn);
    }
}

void finish_cursors(oa::kingdoms::KingdomsFeature* feature, const FeatureHost* host) {
    feature->animation_cursor.frame = 0;
    feature->animation_cursor.remaining = 0;
    feature->animation_cursor.repeat = 0;
    feature->animation_cursor.sequence = 0;
    feature->shadow_cursor.frame = 0;
    feature->shadow_cursor.remaining = 0;
    feature->shadow_cursor.repeat = 0;
    feature->shadow_cursor.sequence = 0;
    if ((feature->flags & OA_KINGDOMS_FEATURE_ANIMATING) == 0 || host == nullptr ||
        host->start_cursor == nullptr)
        return;
    if (feature->seq_name != 0)
        host->start_cursor(host->user, &feature->animation_cursor, feature->seq_name);
    if (feature->seq_name_shadow != 0)
        host->start_cursor(host->user, &feature->shadow_cursor, feature->seq_name_shadow);
}

uint16_t append_section(
    FeatureTable* table,
    const Block* section,
    const char* requested_name,
    const FeatureSources* sources
) {
    if (table->features.size() >= feature_table_limit)
        return kNone;
    oa::kingdoms::KingdomsFeature feature{};
    FeatureText text{};
    oa::base::text::copy_padded(feature.name, requested_name, kNameBytes);
    formats::tdf::get_string(
        section, "description", feature.description, OA_KINGDOMS_FEATURE_DESCRIPTION_BYTES, ""
    );
    feature.footprint_x = static_cast<uint16_t>(formats::tdf::get_int(section, "footprintx", 0));
    feature.footprint_z = static_cast<uint16_t>(formats::tdf::get_int(section, "footprintz", 0));
    feature.height = static_cast<uint8_t>(formats::tdf::get_int(section, "height", 0));

    char category[feature_text_capacity];
    if (formats::tdf::get_string(section, "damagecategory", category, sizeof category, nullptr)) {
        text.present |= key_damage_category;
        copy_text(text.damage_category, category);
        feature.damage_category = category_hash(category);
    }
    feature.sound_class = -1;
    char sound_name[feature_text_capacity];
    if (formats::tdf::get_string(section, "soundclass", sound_name, sizeof sound_name, nullptr)) {
        text.present |= key_sound_class;
        copy_text(text.sound_class, sound_name);
        feature.sound_class = lookup_sound(sources, sound_name);
    }
    if (feature.sound_class >= 0) {
        const int32_t delay = ticks_of(formats::tdf::get_double(section, "sounddelay", -1.0));
        feature.sound_delay = delay;
        if (delay < 1)
            feature.sound_class = -1;
        feature.sound_variance = ticks_of(formats::tdf::get_double(section, "soundvariance", 0.0));
    }

    const FeatureHost* host = host_of(sources);
    if (formats::tdf::find_value(section, "object") != nullptr)
        read_object(&feature, &text, section, sources);
    else
        read_picture(&feature, &text, section, table, host);

    read_numbers(&feature, section, host);
    if (formats::tdf::find_child(section, "BurnWeapon") != nullptr)
        text.present |= key_burn_weapon;
    feature.dead_feature = kNone;
    feature.burnt_feature = kNone;
    finish_cursors(&feature, host);

    const auto index = static_cast<uint16_t>(table->features.size());
    table->features.push_back(feature);
    table->text.push_back(text);
    return index;
}

uint16_t resolve_name(
    FeatureTable* table, const FeatureFiles& files, const char* name, const FeatureSources* sources
) {
    const uint16_t existing = find(table, name);
    if (existing != kNone)
        return existing;
    return load_named_feature(files, name, *table, sources);
}

void link_wrecks(FeatureTable* table, const FeatureFiles& files, const FeatureSources* sources) {
    for (uint32_t index = 0; index < table->features.size(); ++index) {
        const Block* section = feature_section(files, table->features[index]);
        char dead_name[feature_text_capacity];
        char burnt_name[feature_text_capacity];
        const bool has_dead =
            section != nullptr &&
            formats::tdf::get_string(section, "featuredead", dead_name, sizeof dead_name, nullptr);
        const bool has_burnt = section != nullptr &&
                               formats::tdf::get_string(
                                   section, "featureburnt", burnt_name, sizeof burnt_name, nullptr
                               );
        const uint16_t dead = has_dead ? resolve_name(table, files, dead_name, sources) : kNone;
        const uint16_t burnt = has_burnt ? resolve_name(table, files, burnt_name, sources) : kNone;
        table->features[index].dead_feature = dead;
        table->features[index].burnt_feature = burnt;
        if (has_dead) {
            table->text[index].present |= key_dead;
            copy_text(table->text[index].dead, dead_name);
        }
        if (has_burnt) {
            table->text[index].present |= key_burnt;
            copy_text(table->text[index].burnt, burnt_name);
        }
    }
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
            if (formats::tdf::parse_text(
                    document.get(),
                    reinterpret_cast<const char*>(bytes.data()),
                    static_cast<uint32_t>(bytes.size()),
                    data->archived,
                    nullptr
                ))
                files.documents.push_back(std::move(document));
        }
    };
    visit(visit, "features");
}

const Block* feature_section(const FeatureFiles& files, const KingdomsFeature& feature) noexcept {
    char stored[kNameBytes + 1];
    terminated_name(feature.name, stored);
    return find_section(files, stored);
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
    char stored[kNameBytes + 1];
    for (uint32_t index = 0; index < table->features.size(); ++index) {
        terminated_name(table->features[index].name, stored);
        if (formats::tdf::compare_nocase(stored, name) == 0)
            return static_cast<uint16_t>(index);
    }
    return kNone;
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
    const Block* section = name != nullptr ? find_section(files, name) : nullptr;
    if (section == nullptr)
        return kNone;
    return append_section(&table, section, name, sources);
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
