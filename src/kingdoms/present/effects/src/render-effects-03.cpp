// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/effects/render_effects_03.hpp"

#include "oa/base/bytes.hpp"

#include <cstring>
#include <new>

namespace oa::kingdoms::present::effects {
namespace {

/// Takes one packed record without clearing the settings the effect will supply.
template <typename Emitter>
Emitter* allocate_emitter(std::span<std::byte>& storage) noexcept {
    if (storage.size() < sizeof(Emitter))
        return nullptr;
    auto* emitter = ::new (storage.data()) Emitter;
    storage = storage.subspan(sizeof(Emitter));
    return emitter;
}

/// Attaches a lightning emitter to the effect that will draw it.
void set_owner(KingdomsEmitterLightning& emitter, oa_ref32 owner) noexcept {
    static_assert(sizeof emitter.block_after_fade == sizeof owner);
    std::memcpy(emitter.block_after_fade, &owner, sizeof owner);
}

} // namespace

KingdomsEmitterSpray* ParticleTextureSprayEmitter::construct(
    KingdomsEmitterSpray& destination, const KingdomsEmitterSpray& source
) noexcept {
    render_copy_texture_emitter(destination, source);
    destination.operations = static_cast<oa_ref32>(TextureOperations::spray);
    destination.dx_min = source.dx_min;
    destination.dx_max = source.dx_max;
    destination.dy_min = source.dy_min;
    destination.dy_max = source.dy_max;
    return &destination;
}

KingdomsEmitterLightning* ParticleTextureLineLightningEmitter::construct(
    KingdomsEmitterLightning& destination, oa_ref32 owner, const KingdomsEmitterLightning& source
) noexcept {
    render_copy_texture_emitter(destination, source);
    destination.operations = static_cast<oa_ref32>(TextureOperations::lightning);
    destination.x1 = source.x1;
    destination.y1 = source.y1;
    const uint8_t fade = source.fade;
    set_owner(destination, owner);
    destination.fade = fade;
    return &destination;
}

void* render_make_texture_emitter(
    std::span<std::byte>& storage, oa_ref32 owner, const char* name, const void* source
) noexcept {
    if (std::strcmp(name, "burst") == 0) {
        auto* burst = allocate_emitter<KingdomsEmitterBurst>(storage);
        if (!burst)
            return nullptr;
        if (source)
            render_copy_texture_emitter(*burst, *static_cast<const KingdomsEmitterBurst*>(source));
        burst->operations = static_cast<oa_ref32>(TextureOperations::burst);
        return burst;
    }
    if (std::strcmp(name, "line lightning") == 0) {
        auto* line = allocate_emitter<KingdomsEmitterLightning>(storage);
        if (!line)
            return nullptr;
        if (source)
            return ParticleTextureLineLightningEmitter::construct(
                *line, owner, *static_cast<const KingdomsEmitterLightning*>(source)
            );
        line->operations = static_cast<oa_ref32>(TextureOperations::lightning);
        set_owner(*line, owner);
        return line;
    }
    if (std::strcmp(name, "spray") == 0) {
        auto* spray = allocate_emitter<KingdomsEmitterSpray>(storage);
        if (!spray)
            return nullptr;
        if (source)
            return ParticleTextureSprayEmitter::construct(
                *spray, *static_cast<const KingdomsEmitterSpray*>(source)
            );
        spray->operations = static_cast<oa_ref32>(TextureOperations::spray);
        return spray;
    }
    return nullptr;
}

void render_expand_effect_picture(
    const KingdomsEffect& effect, std::span<uint8_t> memory
) noexcept {
    constexpr uint32_t pixel_bytes = sizeof(uint16_t);
    uint32_t index = effect.tail_b;
    for (int32_t row = 0; row < effect.height; ++row) {
        uint32_t pixel = effect.tail_c + effect.surface * static_cast<uint32_t>(row) * pixel_bytes;
        for (int32_t column = 0; column < effect.width; ++column) {
            const uint8_t colour = memory[index++];
            base::bytes::store_le16(memory.data() + pixel, effect.packed[colour]);
            pixel += pixel_bytes;
        }
    }
}

std::span<const std::string_view> not_implemented_render_effects_03() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::effects
