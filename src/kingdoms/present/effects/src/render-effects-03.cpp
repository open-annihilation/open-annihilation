// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Texture emitters: building one by name, copying a spray or a line of lightning, and the effect
// picture's colours. These routines have no body yet.

#include "oa/kingdoms/present/effects/render_effects_03.hpp"

namespace oa::kingdoms::present::effects {
namespace {

constexpr std::string_view k_pending[] = {
    "ParticleTextureSprayEmitter::construct",
    "ParticleTextureLineLightningEmitter::construct",
    "render_make_texture_emitter",
};

} // namespace

std::span<const std::string_view> not_implemented_render_effects_03() noexcept {
    return std::span<const std::string_view>(k_pending, 3);
}

} // namespace oa::kingdoms::present::effects
