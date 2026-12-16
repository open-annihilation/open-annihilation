// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound-class definitions and the sound-name registry they fill.
#pragma once

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <cstdint>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::defs_sounds {

/// Names registered while sound classes are read. Comparison uses the first
/// 32 bytes, folding A–Z, and stops at a NUL. The registry holds at most 1023
/// names. A name that does not fit returns 0 and is not stored. Index 0 is a
/// real entry, and it is also what a full registry returns.
struct SoundNameTable {
    int32_t count{};
    char names[OA_KINGDOMS_SOUND_SLOT_COUNT][OA_KINGDOMS_SOUND_NAME_BYTES]{};
};

/// One weighted choice. weight is the priority. sound_id is the registry
/// index when names are registered now. deferred_name is set only when the
/// caller asks to keep the file name instead of registering it, and sound_id
/// is then 0.
struct SoundChoice {
    float weight{};
    uint32_t sound_id{};
    char* deferred_name{};
};

/// One event pool. The name comparison at play time is case-sensitive, so the
/// section name is stored as written. weight_total is the float sum of the
/// weights, starting from 0. choices follow case-insensitive field order.
struct SoundPool {
    char* name{};
    int32_t count{};
    float weight_total{};
    SoundChoice* choices{};
};

/// One sound class. Lookup ignores ASCII case and returns the first match.
struct SoundClass {
    char* name{};
    int32_t pool_count{};
    SoundPool* pools{};
};

/// Classes in the order their sections were appended.
struct SoundClassTable {
    SoundClass* classes{};
    int32_t count{};
};

/// Frees every class and leaves the table empty.
///
/// @param[in,out] table table to clear; null is ignored
void reset(SoundClassTable* table) noexcept;

/// Clears every registered name.
///
/// @param[in,out] names registry to clear; null is ignored
void reset(SoundNameTable* names) noexcept;

/// Returns the index of a name, registering it when it is new.
///
/// @param[in,out] names registry; null returns 0
/// @param text sound name; null is treated as empty
/// @return the existing or new index, or 0 when the registry already holds 1023
[[nodiscard]] uint32_t sound_names_take(SoundNameTable* names, const char* text) noexcept;

/// Appends the sound classes of one definition.
///
/// prioritized is read once on the class. Only the values 0 and 1 are kept;
/// any other text, and a missing key, leave the class unprioritized. An
/// unprioritized pool stores each field's value as the sound name with weight
/// 1. A prioritized pool stores each field's key as the sound name and the
/// field's number as the weight, defaulting to 0. defer_sounds keeps those
/// names on the choices instead of registering them.
///
/// @param text definition text; need not be NUL-terminated
/// @param length bytes of text
/// @param[in,out] table table that receives the classes
/// @param[in,out] names registry the classes draw ids from; null registers nothing
/// @param defer_sounds true to keep file names instead of registry ids
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
[[nodiscard]] bool append_classes(
    const char* text,
    uint32_t length,
    SoundClassTable* table,
    SoundNameTable* names,
    bool defer_sounds,
    formats::tdf::ParseError* error
) noexcept;

/// Sound loading policy for the active match.
struct MatchSounds {
    KingdomsGame& game;
    bool defer_sounds{};
    bool disabled{};
    void* context{};
    /// Loads a bare file name on the first registration, returning its sample
    /// handle or zero on failure. Required when sound is enabled.
    oa_ref32 (*load)(void* context, const char* file){};
};

/// Registers an unkeyed sound in the active match, even when muted.
///
/// @param match live sample registry and device
/// @param file name to look up or register
/// @return existing or new slot, or zero if the registry is full
[[nodiscard]] uint32_t register_sound_file(const MatchSounds& match, const char* file);

/// Appends the mounted sound classes and resolves the choices in file order.
/// Empty files contribute no classes. Deferred choices keep the file name
/// until the first time the sound is played.
///
/// @param store mounted game data
/// @param[in,out] table sound classes of this match
/// @param match active registry and sound device
void load_sound_classes(const AssetStore& store, SoundClassTable& table, const MatchSounds& match);

/// Finds a class by name, ignoring ASCII case.
///
/// @param table classes to search; null returns -1
/// @param name class name
/// @return the first matching index, or -1
[[nodiscard]] int find_class(const SoundClassTable* table, const char* name) noexcept;

} // namespace oa::kingdoms::data::defs_sounds
