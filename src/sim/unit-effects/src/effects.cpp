// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/unit_effects/effects.hpp"
#include "oa/sim/particles_shared/emit_sfx.hpp"

namespace oa::sim::unit_effects {
namespace {
constexpr uint32_t no_debris = 0x20U;
// Explode-type bits that each draw one explosion sprite: the first of six
// consecutive bits, and all six.
constexpr uint32_t explosion_sprite_first = 0x100U;
constexpr uint32_t explosion_sprite_count = 6;
constexpr uint32_t explosion_sprite_bits = 0x3f00U;
static_assert(
    explosion_sprite_bits ==
    ((explosion_sprite_first << explosion_sprite_count) - explosion_sprite_first)
);

} // namespace

Runtime::Runtime(Host& h, Sink& s) : host_(h), sink_(s) {
}

void Runtime::emit_sfx(sim::unit_spawn::Slot& slot, uint32_t piece, int32_t raw) {
    particles_shared::emit_sfx<Event>(host_, sink_, slot, piece, raw);
}

void Runtime::explode_piece(sim::unit_spawn::Slot& slot, uint32_t piece, int32_t raw) {
    const auto flags = static_cast<uint32_t>(raw);
    if (!slot.unit)
        return;
    if ((flags & no_debris) == 0) {
        Event e{};
        e.kind = EventKind::debris_piece;
        e.unit = slot.unit_index;
        e.piece = piece;
        e.flags = flags;
        e.first = {
            static_cast<int32_t>(host_.random_bounded(3000)),
            static_cast<int32_t>(host_.random_bounded(3000)),
            static_cast<int32_t>(host_.random_bounded(3000))
        };
        e.velocity = {
            static_cast<int32_t>((20 - host_.random_bounded(40)) * 0x4000),
            static_cast<int32_t>(host_.random_bounded(10) << 16),
            static_cast<int32_t>((20 - host_.random_bounded(40)) * 0x4000)
        };
        e.descriptor_flags = static_cast<uint8_t>(
            ((flags >> 4U) & 1U) | ((flags >> 2U) & 2U) | ((flags & 1U) << 2U) |
            ((flags & 4U) << 1U) | ((flags & 2U) << ((flags & 1U) ? 4U : 3U))
        );
        e.lifetime = 900;
        host_.set_piece_visible(slot, piece, false);
        sink_.effect(e);
    }
    if ((flags & explosion_sprite_bits) != 0) {
        const auto pos = host_.piece_world(slot, piece);
        for (uint32_t i = 0; i < explosion_sprite_count; ++i)
            if ((flags & (explosion_sprite_first << i)) != 0) {
                Event e{};
                e.kind = EventKind::explosion_sprite;
                e.unit = slot.unit_index;
                e.piece = piece;
                e.code = i;
                e.flags = explosion_sprite_first << i;
                e.first = pos;
                sink_.effect(e);
            }
    }
}

} // namespace oa::sim::unit_effects
