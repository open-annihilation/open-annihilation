// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <array>
#include <cstdint>
#include <utility>

namespace oa::sim::particles_shared {

/// Dispatches a visible unit's script effect in world coordinates.
/// A sink may handle additional codes in other_effect(slot, event), with
/// the points already resolved. Otherwise these codes emit nothing.
///
/// @param[in,out] host visibility, piece transforms and sea level
/// @param[in,out] sink receives the event
/// @param[in,out] slot unit and model to refresh
/// @param piece script piece index
/// @param raw effect code
template <class Event, class Host, class Sink, class Slot>
void emit_sfx(Host& host, Sink& sink, Slot& slot, uint32_t piece, int32_t raw) {
    if (!slot.unit || !host.visible(slot))
        return;
    host.refresh_transform(slot);
    Event e{};
    using EventKind = decltype(e.kind);
    e.unit = slot.unit_index;
    e.piece = piece;
    e.code = static_cast<uint32_t>(raw);
    constexpr uint32_t use_origin = 0x100U;
    if ((e.code & use_origin) != 0) {
        e.first = host.piece_origin(slot, piece);
    } else {
        e.first = host.piece_start(slot, piece);
        e.second = host.piece_end(slot, piece);
    }
    // Model Z points opposite to world Z. Coordinates wrap at 32 bits.
    const auto to_world = [&](auto& point) {
        point[0] = static_cast<int32_t>(
            static_cast<uint32_t>(slot.unit->position[0]) + static_cast<uint32_t>(point[0])
        );
        point[1] = static_cast<int32_t>(
            static_cast<uint32_t>(slot.unit->position[1]) + static_cast<uint32_t>(point[1])
        );
        point[2] = static_cast<int32_t>(
            static_cast<uint32_t>(slot.unit->position[2]) - static_cast<uint32_t>(point[2])
        );
    };
    to_world(e.first);
    if ((e.code & use_origin) == 0)
        to_world(e.second);
    switch (raw) {
    case 0:
        e.kind = EventKind::thrust_flame;
        e.flags = 6;
        break;
    case 1:
        e.kind = EventKind::thrust_flame;
        e.flags = 7;
        break;
    case 2:
        e.kind = EventKind::wake;
        e.flags = 16;
        break;
    case 3:
        e.kind = EventKind::wake;
        e.flags = 8;
        break;
    case 4:
        e.kind = EventKind::wake;
        e.flags = 16;
        std::swap(e.first, e.second);
        break;
    case 5:
        e.kind = EventKind::wake;
        e.flags = 8;
        std::swap(e.first, e.second);
        break;
    case 0x101:
        e.kind = EventKind::white_smoke;
        break;
    case 0x102:
        e.kind = EventKind::black_smoke;
        break;
    case 0x103:
        e.kind = EventKind::sub_bubbles;
        e.second = e.first;
        e.second[1] = host.sea_level_fixed();
        break;
    default:
        if constexpr (requires { sink.other_effect(slot, e); })
            sink.other_effect(slot, e);
        return;
    }
    sink.effect(e);
}

} // namespace oa::sim::particles_shared
