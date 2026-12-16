// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound-class definitions and the sound-name registry they fill.

#include "oa/kingdoms/data/defs_sounds.hpp"

#include "oa/formats/hpi.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <cstdlib>

namespace oa::kingdoms::data::defs_sounds {
namespace {

namespace tdf = formats::tdf;

constexpr int32_t name_limit = 1023;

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

void store_name(char* dest, const char* text) {
    std::memset(dest, 0, OA_KINGDOMS_SOUND_NAME_BYTES);
    if (text == nullptr)
        return;
    for (int index = 0; index < OA_KINGDOMS_SOUND_NAME_BYTES && text[index] != '\0'; ++index)
        dest[index] = text[index];
}

bool same_registered_name(const char* stored, const char* text) {
    for (int index = 0; index < OA_KINGDOMS_SOUND_NAME_BYTES; ++index) {
        const auto left = static_cast<unsigned char>(stored[index]);
        const auto right = static_cast<unsigned char>(text == nullptr ? '\0' : text[index]);
        if (left == 0 || right == 0)
            return left == right;
        unsigned char folded_left = left;
        unsigned char folded_right = right;
        if (folded_left > 0x40 && folded_left < 0x5b)
            folded_left = static_cast<unsigned char>(folded_left + 0x20);
        if (folded_right > 0x40 && folded_right < 0x5b)
            folded_right = static_cast<unsigned char>(folded_right + 0x20);
        if (folded_left != folded_right)
            return false;
    }
    return true;
}

void free_pool(SoundPool* pool) {
    if (pool == nullptr)
        return;
    std::free(pool->name);
    if (pool->choices != nullptr) {
        for (int32_t index = 0; index < pool->count; ++index)
            std::free(pool->choices[index].deferred_name);
    }
    std::free(pool->choices);
    pool->name = nullptr;
    pool->choices = nullptr;
    pool->count = 0;
}

void free_class(SoundClass* sound_class) {
    if (sound_class == nullptr)
        return;
    std::free(sound_class->name);
    for (int32_t index = 0; index < sound_class->pool_count; ++index)
        free_pool(&sound_class->pools[index]);
    std::free(sound_class->pools);
    sound_class->name = nullptr;
    sound_class->pools = nullptr;
    sound_class->pool_count = 0;
}

bool prioritized_class(const tdf::Block* section) {
    const char* text = tdf::find_value(section, "prioritized");
    if (text == nullptr)
        return false;
    const int32_t value = tdf::parse_int(text);
    return value == 1;
}

bool fill_class(
    SoundClass* sound_class,
    const tdf::Block* section,
    SoundNameTable* names,
    bool defer,
    const MatchSounds* match
) {
    sound_class->name = heap_copy(section->name);
    if (sound_class->name == nullptr)
        return false;
    const bool prioritized = prioritized_class(section);
    const uint32_t pools = tdf::child_count(section);
    if (pools > 0) {
        sound_class->pools = static_cast<SoundPool*>(std::calloc(pools, sizeof(SoundPool)));
        if (sound_class->pools == nullptr)
            return false;
    }
    sound_class->pool_count = static_cast<int32_t>(pools);
    for (uint32_t index = 0; index < pools; ++index) {
        SoundPool* pool = &sound_class->pools[index];
        const tdf::Block* child = tdf::child_at(section, index);
        pool->name = heap_copy(child == nullptr ? nullptr : child->name);
        if (pool->name == nullptr)
            return false;
        const int32_t choices = static_cast<int32_t>(tdf::property_count(child));
        if (choices > 0) {
            pool->choices = static_cast<SoundChoice*>(
                std::calloc(static_cast<std::size_t>(choices), sizeof(SoundChoice))
            );
            if (pool->choices == nullptr)
                return false;
        }
        pool->count = choices;
        for (int32_t choice_index = 0; choice_index < choices; ++choice_index) {
            const char* key = tdf::property_key_at(child, choice_index);
            const char* value = key == nullptr ? nullptr : tdf::find_value(child, key);
            SoundChoice* choice = &pool->choices[choice_index];
            const char* sound_name = prioritized ? key : value;
            if (prioritized) {
                const char* number = value == nullptr ? "" : value;
                choice->weight = static_cast<float>(tdf::parse_double(number));
            } else {
                choice->weight = 1.0f;
            }
            if (defer) {
                choice->deferred_name = heap_copy(sound_name);
                if (choice->deferred_name == nullptr)
                    return false;
            } else if (match != nullptr) {
                choice->sound_id = register_sound_file(*match, sound_name);
            } else if (names != nullptr) {
                choice->sound_id = sound_names_take(names, sound_name);
            }
            pool->weight_total = pool->weight_total + choice->weight;
        }
    }
    return true;
}

} // namespace

void reset(SoundClassTable* table) noexcept {
    if (table == nullptr)
        return;
    for (int32_t index = 0; index < table->count; ++index)
        free_class(&table->classes[index]);
    std::free(table->classes);
    table->classes = nullptr;
    table->count = 0;
}

void reset(SoundNameTable* names) noexcept {
    if (names == nullptr)
        return;
    std::memset(static_cast<void*>(names), 0, sizeof(*names));
}

uint32_t sound_names_take(SoundNameTable* names, const char* text) noexcept {
    if (names == nullptr)
        return 0;
    for (int32_t index = 0; index < names->count; ++index) {
        if (same_registered_name(names->names[index], text))
            return static_cast<uint32_t>(index);
    }
    if (names->count >= name_limit)
        return 0;
    const int32_t index = names->count;
    store_name(names->names[index], text);
    names->count += 1;
    return static_cast<uint32_t>(index);
}

namespace {

bool append_file(
    const char* text,
    uint32_t length,
    SoundClassTable* table,
    SoundNameTable* names,
    bool defer_sounds,
    tdf::ParseError* error,
    const MatchSounds* match
) noexcept {
    if (table == nullptr || text == nullptr || length == 0)
        return false;
    tdf::Document document;
    tdf::document_init(&document);
    if (!tdf::parse_text(&document, text, length, true, error) || document.root == nullptr) {
        tdf::document_free(&document);
        return false;
    }
    bool stored = true;
    const uint32_t count = tdf::child_count(document.root);
    for (uint32_t index = 0; stored && index < count; ++index) {
        const tdf::Block* section = tdf::child_at(document.root, index);
        if (section == nullptr)
            continue;
        SoundClass* grown = grow_by_one(table->classes, table->count);
        if (grown == nullptr) {
            stored = false;
            break;
        }
        table->classes = grown;
        SoundClass* sound_class = &table->classes[table->count];
        if (!fill_class(sound_class, section, names, defer_sounds, match)) {
            free_class(sound_class);
            stored = false;
            break;
        }
        table->count += 1;
    }
    tdf::document_free(&document);
    return stored;
}

[[noreturn]] void missing(const char* name) {
    std::fprintf(stderr, "missing sound service: %s\n", name);
    std::abort();
}

} // namespace

bool append_classes(
    const char* text,
    uint32_t length,
    SoundClassTable* table,
    SoundNameTable* names,
    bool defer_sounds,
    tdf::ParseError* error
) noexcept {
    return append_file(text, length, table, names, defer_sounds, error, nullptr);
}

uint32_t register_sound_file(const MatchSounds& match, const char* file) {
    auto& game = match.game;
    const int32_t count = game.sound_count;
    if (count < 0 || count > OA_KINGDOMS_SOUND_SLOT_COUNT)
        missing("valid sound slot count");
    for (int32_t index = 0; index < count; ++index) {
        if (same_registered_name(game.sound_name[index], file))
            return static_cast<uint32_t>(index);
    }
    if (count >= name_limit)
        return 0;
    if (!match.disabled && !match.load)
        missing("load sample");
    game.sound_handle[count] = match.disabled ? 0 : match.load(match.context, file);
    store_name(game.sound_name[count], file);
    game.sound_key[count][0] = 0;
    game.sound_count = count + 1;
    return static_cast<uint32_t>(count);
}

void load_sound_classes(const AssetStore& store, SoundClassTable& table, const MatchSounds& match) {
    for (const auto& entry : store.find("gamedata\\soundclasses\\*.tdf")) {
        if (entry.directory)
            continue;
        const auto data = store.read_if_present("gamedata/soundclasses/" + entry.name);
        if (!data || data->bytes.empty())
            continue;
        const auto& bytes = data->bytes;
        if (bytes.size() > tdf::max_input_bytes || !append_file(
                                                       reinterpret_cast<const char*>(bytes.data()),
                                                       static_cast<uint32_t>(bytes.size()),
                                                       &table,
                                                       nullptr,
                                                       match.defer_sounds,
                                                       nullptr,
                                                       &match
                                                   ))
            missing("read sound classes");
    }
}

int find_class(const SoundClassTable* table, const char* name) noexcept {
    if (table == nullptr || name == nullptr)
        return -1;
    for (int32_t index = 0; index < table->count; ++index) {
        const char* stored = table->classes[index].name;
        if (stored != nullptr && tdf::compare_nocase(stored, name) == 0)
            return index;
    }
    return -1;
}

} // namespace oa::kingdoms::data::defs_sounds
