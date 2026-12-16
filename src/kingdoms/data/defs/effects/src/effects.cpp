// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Effect, explosion and damage-flame definitions.

#include "oa/kingdoms/data/defs_effects.hpp"

#include "oa/base/game_math.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"

#include <cstdio>
#include <memory>

#include <cstring>
#include <cstdlib>

namespace oa::kingdoms::data::defs_effects {
namespace {

namespace tdf = formats::tdf;

char* heap_copy(const char* text) {
    if (text == nullptr)
        text = "";
    const std::size_t length = std::strlen(text);
    char* copy = static_cast<char*>(std::malloc(length + 1));
    if (copy == nullptr)
        return nullptr;
    std::memcpy(copy, text, length + 1);
    return copy;
}

template <typename T>
T* grow_by_one(T* items, int32_t count) {
    if (count < 0)
        return nullptr;
    const std::size_t bytes = static_cast<std::size_t>(count + 1) * sizeof(T);
    void* grown = std::realloc(items, bytes);
    if (grown == nullptr)
        return nullptr;
    T* typed = static_cast<T*>(grown);
    std::memset(static_cast<void*>(&typed[count]), 0, sizeof(T));
    return typed;
}

void copy_emitter_name(char* dest, const char* text) {
    std::memset(dest, 0, OA_KINGDOMS_EMITTER_NAME_BYTES);
    if (text == nullptr)
        return;
    std::size_t index = 0;
    for (; index + 1 < OA_KINGDOMS_EMITTER_NAME_BYTES && text[index] != '\0'; ++index)
        dest[index] = text[index];
    dest[index] = '\0';
}

uint32_t colour_of(const char* text) {
    uint32_t colour = 0;
    if (text == nullptr)
        return colour;
    const char* at = text;
    for (int byte = 0; byte < 3; ++byte) {
        while (*at == ' ' || *at == '\t' || *at == '\n' || *at == '\r' || *at == '\f' ||
               *at == '\v')
            ++at;
        char* end = nullptr;
        const long value = std::strtol(at, &end, 10);
        if (end == at)
            break;
        colour |= static_cast<uint32_t>(static_cast<uint8_t>(value)) << (8 * byte);
        at = end;
    }
    return colour;
}

bool index_in_palette(int32_t index) {
    return index >= 0 && index < OA_KINGDOMS_PALETTE_COUNT;
}

bool write_ramp(
    oa::kingdoms::KingdomsEffect* effect,
    int32_t start,
    int32_t end,
    uint32_t start_colour,
    uint32_t end_colour
) {
    if (end < start)
        return false;
    if (!index_in_palette(start) || !index_in_palette(end))
        return false;
    if (end == start)
        return true;
    const int32_t span = end - start;
    uint8_t current[3];
    uint8_t step[3];
    for (int byte = 0; byte < 3; ++byte) {
        current[byte] = static_cast<uint8_t>(start_colour >> (8 * byte));
        const auto end_byte = static_cast<uint8_t>(end_colour >> (8 * byte));
        const auto end_value = static_cast<unsigned>(end_byte);
        const auto start_value = static_cast<unsigned>(current[byte]);
        const auto difference = static_cast<int>(end_value - start_value);
        step[byte] = static_cast<uint8_t>(difference / span);
    }
    for (int32_t index = start; index < end; ++index) {
        effect->palette[index] = static_cast<uint32_t>(current[0]) |
                                 (static_cast<uint32_t>(current[1]) << 8) |
                                 (static_cast<uint32_t>(current[2]) << 16);
        current[0] = static_cast<uint8_t>(current[0] + step[0]);
        current[1] = static_cast<uint8_t>(current[1] + step[1]);
        current[2] = static_cast<uint8_t>(current[2] + step[2]);
    }
    effect->palette[end] = end_colour & 0x00ffffffu;
    return true;
}

bool fill_palette(oa::kingdoms::KingdomsEffect* effect, const tdf::Block* palette) {
    if (palette == nullptr)
        return false;
    const uint32_t count = tdf::child_count(palette);
    for (uint32_t index = 0; index < count; ++index) {
        const tdf::Block* entry = tdf::child_at(palette, index);
        if (entry == nullptr || entry->name == nullptr)
            return false;
        if (tdf::compare_nocase(entry->name, "color") == 0) {
            const int32_t slot = tdf::get_int(entry, "index", 0);
            if (!index_in_palette(slot))
                return false;
            effect->palette[slot] = colour_of(tdf::find_value(entry, "color"));
            continue;
        }
        if (tdf::compare_nocase(entry->name, "ramp") != 0)
            return false;
        const int32_t start = tdf::get_int(entry, "startindex", 0);
        const int32_t end = tdf::get_int(entry, "endindex", 0);
        if (!write_ramp(
                effect,
                start,
                end,
                colour_of(tdf::find_value(entry, "startcolor")),
                colour_of(tdf::find_value(entry, "endcolor"))
            ))
            return false;
    }
    return true;
}

} // namespace

void pack_colours(KingdomsEffect* effect) noexcept {
    const int32_t divisor = effect->start_intensity >> 8;
    if (divisor == 0)
        return;
    int32_t cursor = 0;
    for (int index = 0; index < OA_KINGDOMS_PALETTE_COUNT; ++index) {
        const auto intensity = static_cast<uint32_t>(cursor / divisor);
        const uint32_t colour = effect->palette[index];
        const uint32_t byte0 = colour & 0xffu;
        const uint32_t byte1 = (colour >> 8) & 0xffu;
        const uint32_t byte2 = (colour >> 16) & 0xffu;
        const uint32_t packed = ((((intensity & 0xfff0u) << 4) | (byte0 & 0xfffffff0u)) << 4) |
                                static_cast<uint8_t>((byte1 & 0xf0u) | (byte2 >> 4));
        effect->packed[index] = static_cast<uint16_t>(packed);
        cursor += 0xff;
    }
}

namespace {

void fill_shared_emitter(EffectEmitter* emitter, const tdf::Block* section) {
    copy_emitter_name(emitter->name, section->name);
    emitter->x = tdf::get_int(section, "x", 0) << 8;
    emitter->y = tdf::get_int(section, "y", 0) << 8;
    emitter->update_rate = tdf::get_int(section, "updaterate", 0);
}

bool fill_emitter(EffectEmitter* emitter, const tdf::Block* section) {
    if (section == nullptr || section->name == nullptr)
        return false;
    if (std::strcmp(section->name, "burst") == 0) {
        emitter->kind = EmitterKind::burst;
        fill_shared_emitter(emitter, section);
        return true;
    }
    if (std::strcmp(section->name, "line lightning") == 0) {
        emitter->kind = EmitterKind::lightning;
        fill_shared_emitter(emitter, section);
        emitter->x1 = tdf::get_int(section, "x1", 0) << 8;
        emitter->y1 = tdf::get_int(section, "y1", 0) << 8;
        emitter->fade = tdf::get_int(section, "fade", 0) != 0 ? 1 : 0;
        return true;
    }
    if (std::strcmp(section->name, "spray") == 0) {
        emitter->kind = EmitterKind::spray;
        fill_shared_emitter(emitter, section);
        emitter->dx_min =
            oa::base::game_math::truncate_low32(tdf::get_double(section, "dxmin", 0.0) * 256.0);
        emitter->dx_max =
            oa::base::game_math::truncate_low32(tdf::get_double(section, "dxmax", 0.0) * 256.0);
        emitter->dy_min =
            oa::base::game_math::truncate_low32(tdf::get_double(section, "dymin", 0.0) * 256.0);
        emitter->dy_max =
            oa::base::game_math::truncate_low32(tdf::get_double(section, "dymax", 0.0) * 256.0);
        return true;
    }
    return false;
}

void free_effect(EffectRecord* effect) {
    if (effect == nullptr)
        return;
    std::free(effect->name);
    std::free(effect->emitters);
    effect->name = nullptr;
    effect->emitters = nullptr;
    effect->emitter_count = 0;
}

bool build_effect(const tdf::Block* section, EffectRecord* effect) {
    std::memset(static_cast<void*>(effect), 0, sizeof(*effect));
    effect->name = heap_copy(section->name);
    if (effect->name == nullptr)
        return false;
    effect->fields.width = tdf::get_int(section, "width", 0);
    effect->fields.height = tdf::get_int(section, "height", 0);
    effect->fields.anchor_x = tdf::get_int(section, "anchorx", 0);
    effect->fields.anchor_y = tdf::get_int(section, "anchory", 0);
    effect->fields.max_particles = tdf::get_int(section, "maxparticles", 0x400);
    effect->fields.start_intensity = tdf::get_int(section, "startintensity", 0x10) << 8;
    effect->fields.fade_speed =
        oa::base::game_math::truncate_low32(tdf::get_double(section, "fadespeed", 1.0) * 256.0);
    effect->fields.rise = tdf::get_int(section, "rise", 0) != 0 ? 1 : 0;
    effect->fields.translucent = tdf::get_int(section, "translucent", 0) != 0 ? 1 : 0;
    if (!fill_palette(&effect->fields, tdf::find_child(section, "palette"))) {
        free_effect(effect);
        return false;
    }
    pack_colours(&effect->fields);
    const tdf::Block* emitters = tdf::find_child(section, "emitters");
    if (emitters == nullptr) {
        free_effect(effect);
        return false;
    }
    const uint32_t count = tdf::child_count(emitters);
    if (count > 0) {
        effect->emitters = static_cast<EffectEmitter*>(std::calloc(count, sizeof(EffectEmitter)));
        if (effect->emitters == nullptr) {
            free_effect(effect);
            return false;
        }
    }
    effect->emitter_count = static_cast<int32_t>(count);
    for (uint32_t index = 0; index < count; ++index) {
        if (!fill_emitter(&effect->emitters[index], tdf::child_at(emitters, index))) {
            free_effect(effect);
            return false;
        }
    }
    return true;
}

void read_picture(const tdf::Block* section, PictureSequence* picture) {
    std::memset(static_cast<void*>(picture), 0, sizeof(*picture));
    tdf::get_string(section, "gaf", picture->gaf, picture_name_bytes, "");
    tdf::get_string(section, "anim", picture->anim, picture_name_bytes, "");
}

bool append_record(EffectTable* table, const EffectRecord& effect) {
    EffectRecord* grown = grow_by_one(table->effects, table->count);
    if (grown == nullptr)
        return false;
    table->effects = grown;
    table->effects[table->count] = effect;
    table->count += 1;
    return true;
}

const tdf::Block*
parsed_root(const char* text, uint32_t length, tdf::Document* document, tdf::ParseError* error) {
    if (text == nullptr || length == 0)
        return nullptr;
    tdf::document_init(document);
    if (!tdf::parse_text(document, text, length, true, error) || document->root == nullptr) {
        tdf::document_free(document);
        return nullptr;
    }
    return document->root;
}

/// Extends one of the three adjacent ranges, leaving the others in order.
void insert_sequence(FlameTable& table, const KingdomsDamageFlamePool& pool, oa_ref32 sequence) {
    const uint32_t small = static_cast<uint32_t>(table.small.count);
    const uint32_t medium = static_cast<uint32_t>(table.medium.count);
    const uint32_t large = static_cast<uint32_t>(table.large.count);
    const uint64_t total = uint64_t{small} + medium + large;
    if (total >= INT32_MAX || total >= SIZE_MAX / sizeof(KingdomsDamageFlame) ||
        (total && !table.sequences)) {
        std::fputs("invalid damage flame list\n", stderr);
        std::abort();
    }
    const auto count = static_cast<uint32_t>(total);
    auto* entries = grow_by_one(table.sequences, static_cast<int32_t>(count));
    if (!entries) {
        std::fputs("full damage flame list\n", stderr);
        std::abort();
    }
    const uint32_t position = &pool == &table.small    ? small
                              : &pool == &table.medium ? small + medium
                                                       : count;
    if (position < count)
        std::memmove(
            entries + position + 1,
            entries + position,
            (count - position) * sizeof(KingdomsDamageFlame)
        );
    entries[position].sequence = sequence;
    table.sequences = entries;
}

} // namespace

void reset(EffectTable* table) noexcept {
    if (table == nullptr)
        return;
    for (int32_t index = 0; index < table->count; ++index)
        free_effect(&table->effects[index]);
    std::free(table->effects);
    table->effects = nullptr;
    table->count = 0;
}

void reset(ExplosionTable* table) noexcept {
    if (table == nullptr)
        return;
    for (int32_t index = 0; index < table->count; ++index) {
        std::free(table->classes[index].name);
        std::free(table->classes[index].pictures);
    }
    std::free(table->classes);
    table->classes = nullptr;
    table->count = 0;
}

void reset(FlameTable* table) noexcept {
    if (table == nullptr)
        return;
    std::free(table->small_pictures);
    std::free(table->medium_pictures);
    std::free(table->large_pictures);
    std::free(table->sequences);
    std::memset(static_cast<void*>(table), 0, sizeof(*table));
}

bool append_effects(
    const char* text, uint32_t length, EffectTable* table, tdf::ParseError* error
) noexcept {
    if (table == nullptr)
        return false;
    tdf::Document document;
    const tdf::Block* root = parsed_root(text, length, &document, error);
    if (root == nullptr)
        return false;
    bool stored = true;
    const uint32_t count = tdf::child_count(root);
    for (uint32_t index = 0; index < count; ++index) {
        const tdf::Block* section = tdf::child_at(root, index);
        EffectRecord effect;
        if (section == nullptr || !build_effect(section, &effect))
            continue;
        if (!append_record(table, effect)) {
            free_effect(&effect);
            stored = false;
            break;
        }
    }
    tdf::document_free(&document);
    return stored;
}

bool append_explosions(
    const char* text, uint32_t length, ExplosionTable* table, tdf::ParseError* error
) noexcept {
    if (table == nullptr)
        return false;
    tdf::Document document;
    const tdf::Block* root = parsed_root(text, length, &document, error);
    if (root == nullptr)
        return false;
    bool stored = true;
    const uint32_t count = tdf::child_count(root);
    for (uint32_t index = 0; stored && index < count; ++index) {
        const tdf::Block* section = tdf::child_at(root, index);
        if (section == nullptr)
            continue;
        ExplosionRecord* grown = grow_by_one(table->classes, table->count);
        if (grown == nullptr) {
            stored = false;
            break;
        }
        table->classes = grown;
        ExplosionRecord* record = &table->classes[table->count];
        record->name = heap_copy(section->name);
        const uint32_t children = tdf::child_count(section);
        record->fields.child_count = static_cast<int32_t>(children);
        if (children > 0) {
            record->pictures =
                static_cast<PictureSequence*>(std::calloc(children, sizeof(PictureSequence)));
            if (record->pictures == nullptr || record->name == nullptr) {
                std::free(record->name);
                std::free(record->pictures);
                record->name = nullptr;
                record->pictures = nullptr;
                stored = false;
                break;
            }
            for (uint32_t child = 0; child < children; ++child)
                read_picture(tdf::child_at(section, child), &record->pictures[child]);
        } else if (record->name == nullptr) {
            stored = false;
            break;
        }
        table->count += 1;
    }
    tdf::document_free(&document);
    return stored;
}

namespace {

/// Both the names-only reader and the match use the same case-sensitive sections.
template <class Append>
bool read_flames(
    const char* text, uint32_t length, FlameTable* table, tdf::ParseError* error, Append append
) {
    tdf::Document document;
    const tdf::Block* root = parsed_root(text, length, &document, error);
    if (root == nullptr)
        return false;
    const std::unique_ptr<tdf::Document, decltype(&tdf::document_free)> cleanup(
        &document, tdf::document_free
    );
    bool stored = true;
    const uint32_t count = tdf::child_count(root);
    for (uint32_t index = 0; stored && index < count; ++index) {
        const tdf::Block* section = tdf::child_at(root, index);
        if (section == nullptr || section->name == nullptr)
            continue;
        PictureSequence** pictures = nullptr;
        oa::kingdoms::KingdomsDamageFlamePool* pool = nullptr;
        if (std::strcmp(section->name, "smallflame") == 0) {
            pictures = &table->small_pictures;
            pool = &table->small;
        } else if (std::strcmp(section->name, "mediumflame") == 0) {
            pictures = &table->medium_pictures;
            pool = &table->medium;
        } else if (std::strcmp(section->name, "largeflame") == 0) {
            pictures = &table->large_pictures;
            pool = &table->large;
        } else {
            continue;
        }
        PictureSequence picture;
        read_picture(section, &picture);
        stored = append(*pool, *pictures, picture);
    }
    return stored;
}

} // namespace

bool append_flames(
    const char* text, uint32_t length, FlameTable* table, tdf::ParseError* error
) noexcept {
    if (!table || table->sequences)
        return false;
    return read_flames(
        text,
        length,
        table,
        error,
        [](KingdomsDamageFlamePool& pool,
           PictureSequence*& pictures,
           const PictureSequence& picture) {
            if (!picture.gaf[0] || !picture.anim[0])
                return true;
            const int32_t count = pool.count;
            auto* grown = grow_by_one(pictures, count);
            if (!grown)
                return false;
            pictures = grown;
            pictures[count] = picture;
            pool.count = count + 1;
            return true;
        }
    );
}

void tdf_load_damage_flames(
    const AssetStore& store, AnimationCache& animations, oa_ref32 palette, FlameTable& table
) {
    const auto resolve =
        [&](KingdomsDamageFlamePool& pool, PictureSequence*&, const PictureSequence& picture) {
            const auto file = animations.open_gaf(store, picture.gaf, palette);
            const auto sequence = animations.find(file, picture.anim);
            if (sequence) {
                insert_sequence(table, pool, sequence);
                pool.count += 1;
            }
            return true;
        };
    for (const auto& entry : store.find("gamedata\\damageflames\\*.tdf")) {
        if (entry.directory)
            continue;
        const auto path = "gamedata/damageflames/" + entry.name;
        const auto file = store.read_if_present(path);
        if (!file || file->bytes.size() > tdf::max_input_bytes ||
            !read_flames(
                reinterpret_cast<const char*>(file->bytes.data()),
                static_cast<uint32_t>(file->bytes.size()),
                &table,
                nullptr,
                resolve
            ))
            std::fprintf(stderr, "Error processing damage flame file %s\n", path.c_str());
    }
    table.small.entries = table.small.count ? 1u : 0u;
    const auto medium_start = 1u + static_cast<oa_ref32>(table.small.count);
    table.medium.entries = table.medium.count ? medium_start : 0u;
    table.large.entries =
        table.large.count ? medium_start + static_cast<oa_ref32>(table.medium.count) : 0u;
}

int find_effect(const EffectTable* table, const char* name) noexcept {
    if (table == nullptr)
        return -1;
    for (int32_t index = 0; index < table->count; ++index) {
        const char* stored = table->effects[index].name;
        if (stored != nullptr && name != nullptr && tdf::compare_nocase(stored, name) == 0)
            return index;
    }
    return -1;
}

namespace {
/// The definition reader and the live class list retain names in different stores.
int explosion_index(int32_t count, const char* name, const auto& name_at) noexcept {
    if (name)
        for (int32_t index = 0; index < count; ++index) {
            const char* stored = name_at(index);
            if (stored && tdf::compare_nocase(stored, name) == 0)
                return index;
        }
    return OA_KINGDOMS_NO_EXPLOSION;
}
} // namespace

int find_explosion(const ExplosionTable* table, const char* name) noexcept {
    if (table == nullptr)
        return OA_KINGDOMS_NO_EXPLOSION;
    return explosion_index(table->count, name, [table](int32_t i) {
        return table->classes[i].name;
    });
}

int find_explosion(const ExplosionClasses& classes, const char* name) noexcept {
    return explosion_index(classes.count, name, [&](int32_t i) {
        const oa_ref32 key = classes.rows[static_cast<std::size_t>(i)].name;
        const auto it = classes.names.find(key);
        return it == classes.names.end() ? nullptr : it->second.get();
    });
}

} // namespace oa::kingdoms::data::defs_effects
