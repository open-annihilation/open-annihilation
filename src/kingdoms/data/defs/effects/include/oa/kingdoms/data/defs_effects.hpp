// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Effect, explosion and damage-flame definitions.
#pragma once

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/combat.h"

#include <cstddef>
#include <cstdint>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::defs_effects {

class AnimationCache;

/// Bytes of a picture or anim name, its terminating NUL included.
inline constexpr std::size_t picture_name_bytes = 0x104;

/// Which emitter a definition section names. The section name is matched
/// exactly: burst, line lightning, or spray.
enum class EmitterKind : uint8_t { burst = 0, lightning = 1, spray = 2 };

/// Packs the effect palette into 4-bit intensity, red, green and blue channels.
///
/// @param[in,out] effect effect whose packed colours to rebuild from the palette and
///     starting intensity in 8-bit fractional units
/// @quirk The intensity ramp wraps every sixteen levels. A zero whole starting
///     intensity leaves the table unchanged.
void pack_colours(KingdomsEffect* effect) noexcept;

/// One emitter beside an effect. The effect record's emitter list is a set of
/// references, and the three emitter records differ in size, so the values the
/// definition stores live here. The operation table stays empty.
struct EffectEmitter {
    EmitterKind kind{};
    char name[OA_KINGDOMS_EMITTER_NAME_BYTES]{};
    int32_t x{};
    int32_t y{};
    int32_t update_rate{};
    int32_t x1{};
    int32_t y1{};
    uint8_t fade{};
    int32_t dx_min{};
    int32_t dx_max{};
    int32_t dy_min{};
    int32_t dy_max{};
};

/// One effect and the emitters its definition named.
///
/// fields holds the effect record. Its name, surface, pitch, emitter-list and
/// palette-handle references stay empty: those point at pictures and at the
/// emitter objects, which this load does not build. The section name is name.
/// A section without a palette, without an emitter list, with an unknown
/// emitter, with an unknown palette entry, or with a ramp whose end index is
/// below its start, is left out. The next section is still read.
struct EffectRecord {
    oa::kingdoms::KingdomsEffect fields{};
    char* name{};
    EffectEmitter* emitters{};
    int32_t emitter_count{};
};

/// Effects in the order their sections were appended.
struct EffectTable {
    EffectRecord* effects{};
    int32_t count{};
};

/// A picture file and an anim name. Both are empty when the definition omitted
/// them. The sequence built from the pair has its marker byte cleared.
struct PictureSequence {
    char gaf[picture_name_bytes]{};
    char anim[picture_name_bytes]{};
};

/// One explosion class. fields.child_count is how many children were stored.
/// The name and sequence references in fields stay empty; name and pictures
/// hold that text.
struct ExplosionRecord {
    oa::kingdoms::KingdomsExplosionClass fields{};
    char* name{};
    PictureSequence* pictures{};
};

/// Explosion classes in the order their sections were appended.
struct ExplosionTable {
    ExplosionRecord* classes{};
    int32_t count{};
};

/// The three damage-flame lists. A section name other than smallflame,
/// mediumflame or largeflame is skipped, and the comparison is case-sensitive.
/// A pair with an empty picture or an empty anim is not appended. Each pool's
/// count is how many pairs were stored. Reading names alone leaves the
/// entry references empty. A match keeps only hits, with each pool starting
/// at its one-based slot in the shared list of sequences.
struct FlameTable {
    oa::kingdoms::KingdomsDamageFlamePool small{};
    oa::kingdoms::KingdomsDamageFlamePool medium{};
    oa::kingdoms::KingdomsDamageFlamePool large{};
    PictureSequence* small_pictures{};
    PictureSequence* medium_pictures{};
    PictureSequence* large_pictures{};
    KingdomsDamageFlame* sequences{};
};

/// Frees every effect and leaves the table empty.
///
/// @param[in,out] table table to clear; null is ignored
void reset(EffectTable* table) noexcept;

/// Frees every explosion class and leaves the table empty.
///
/// @param[in,out] table table to clear; null is ignored
void reset(ExplosionTable* table) noexcept;

/// Frees every damage-flame picture and leaves the three lists empty.
///
/// @param[in,out] table table to clear; null is ignored
void reset(FlameTable* table) noexcept;

/// Appends the effect sections of one definition.
///
/// Width, height and the anchors default to 0. The particle cap defaults to
/// 1024. The start intensity defaults to 16 and is then shifted left 8, so a
/// missing key stores 4096. Fade speed defaults to 1 and is multiplied by 256;
/// the product is truncated toward zero to 64 bits and the low 32 bits are
/// kept. Rise and translucent are 1 when the integer is not 0. A colour entry
/// writes one palette index. A ramp writes from the start index inclusive to
/// the end index exclusive, stepping each colour byte by the whole-number
/// quotient of the byte difference over the span, then writes the exact end
/// colour. A palette index outside 0 to 255 leaves the effect out. Packed
/// colours are filled from that palette. A start intensity whose high byte is
/// 0 leaves the packed colours at 0. Emitter positions are the integer keys
/// shifted left 8. A spray's speed limits are the file numbers times 256, then
/// the same 64-bit truncation as fade speed.
///
/// @param text definition text; need not be NUL-terminated
/// @param length bytes of text
/// @param[in,out] table table that receives the sections
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
[[nodiscard]] bool append_effects(
    const char* text, uint32_t length, EffectTable* table, formats::tdf::ParseError* error
) noexcept;

/// Appends every explosion class in one definition.
///
/// Each top-level section is one class. Each child stores its picture and anim
/// names, including a child that names neither. Names are kept up to 259
/// characters.
///
/// @param text definition text; need not be NUL-terminated
/// @param length bytes of text
/// @param[in,out] table table that receives the classes
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
[[nodiscard]] bool append_explosions(
    const char* text, uint32_t length, ExplosionTable* table, formats::tdf::ParseError* error
) noexcept;

/// Appends damage-flame pairs from one definition.
///
/// @param text definition text; need not be NUL-terminated
/// @param length bytes of text
/// @param[in,out] table table that receives the pairs
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
[[nodiscard]] bool append_flames(
    const char* text, uint32_t length, FlameTable* table, formats::tdf::ParseError* error
) noexcept;

/// Loads the mounted damage flames in directory and section order.
///
/// @param store active game files
/// @param[in,out] animations match pictures and their named sequences
/// @param palette effect picture sheet
/// @param[in,out] table empty table or lists already resolved in this match
void tdf_load_damage_flames(
    const AssetStore& store, AnimationCache& animations, oa_ref32 palette, FlameTable& table
);

/// Finds an effect by name, ignoring ASCII case.
///
/// @param table effects to search; null returns -1
/// @param name section name
/// @return the first matching index, or -1
[[nodiscard]] int find_effect(const EffectTable* table, const char* name) noexcept;

/// Finds an explosion class by name, ignoring ASCII case.
///
/// @param table classes to search; null returns -1
/// @param name section name
/// @return the first matching index, or -1
[[nodiscard]] int find_explosion(const ExplosionTable* table, const char* name) noexcept;

} // namespace oa::kingdoms::data::defs_effects
