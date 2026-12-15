// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Texture emitters and indexed effect pictures.
#pragma once

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/data/defs_effects.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::effects {

/// Operation table slots in a texture emitter. Slot zero is unassigned.
enum class TextureOperations : oa_ref32 { base = 1, burst, lightning, spray };

/// Copies the common texture emitter settings and restarts the update countdown.
///
/// @param[in,out] destination emitter whose name padding is preserved
/// @param source emitter of the same type, with positions in 8-bit fractional units
/// @return the destination emitter
template <typename Emitter>
Emitter* render_copy_texture_emitter(Emitter& destination, const Emitter& source) noexcept {
    destination.operations = static_cast<oa_ref32>(TextureOperations::base);
    for (std::size_t i = 0; i < sizeof source.name; ++i) {
        destination.name[i] = source.name[i];
        if (source.name[i] == '\0')
            break;
    }
    destination.x = source.x;
    destination.y = source.y;
    destination.update_rate = source.update_rate;
    destination.update_rate_copy = 0;
    return &destination;
}

namespace ParticleTextureSprayEmitter {
/// Copies a spray with its horizontal and vertical speed ranges.
///
/// @param[in,out] destination spray whose countdown to restart
/// @param source spray settings with speeds in 8-bit fractional units
/// @return the destination spray
KingdomsEmitterSpray*
construct(KingdomsEmitterSpray& destination, const KingdomsEmitterSpray& source) noexcept;
} // namespace ParticleTextureSprayEmitter

namespace ParticleTextureLineLightningEmitter {
/// Copies a line of lightning and attaches it to the new effect.
///
/// @param[in,out] destination lightning emitter whose countdown to restart
/// @param owner reference to the effect receiving the line
/// @param source lightning settings with endpoints in 8-bit fractional units
/// @return the destination lightning emitter
KingdomsEmitterLightning* construct(
    KingdomsEmitterLightning& destination, oa_ref32 owner, const KingdomsEmitterLightning& source
) noexcept;
} // namespace ParticleTextureLineLightningEmitter

/// Creates a burst, line lightning or spray emitter in the effect's storage.
///
/// @param[in,out] storage unused bytes, advanced by the record size on success
/// @param owner reference to the effect receiving the emitter
/// @param name case-sensitive, terminated emitter type name
/// @param source matching emitter record to copy, or null for a fresh emitter
/// @return the new record, or null for an unknown name or insufficient storage
/// @quirk A fresh emitter sets only its operations and the lightning owner.
[[nodiscard]] void* render_make_texture_emitter(
    std::span<std::byte>& storage, oa_ref32 owner, const char* name, const void* source
) noexcept;

using data::defs_effects::pack_colours;

/// Expands the indexed picture into the effect's 16-bit texture.
///
/// @param effect picture dimensions in pixels and packed colours, with surface
///     giving the destination row stride in pixels
/// @param[in,out] memory picture storage containing the indices at tail_b and
///     all destination rows starting at tail_c, both in bytes
void render_expand_effect_picture(const KingdomsEffect& effect, std::span<uint8_t> memory) noexcept;

/// Names this unit's routines that have no body yet.
///
/// @return those names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_03() noexcept;

} // namespace oa::kingdoms::present::effects
