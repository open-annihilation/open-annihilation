// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/model_runtime/model_host.hpp"

#include "oa/sim/script_vm/piece.hpp"

#include <array>
#include <cstdint>

namespace oa::sim::model_runtime {
namespace {

/// Reads the flags of a live piece or zeros for a missing piece.
uint16_t piece_flags(const Instance& instance, uint32_t piece) noexcept {
    const auto* state = instance.find_piece(piece);
    return state ? state->flags : 0;
}
} // namespace

int32_t ModelHost::piece_position(uint32_t piece, uint32_t axis) const {
    auto* state = instance_.find_piece(piece);
    return state ? script_vm::piece_position(state->translation, axis) : 0;
}

int32_t ModelHost::piece_angle(uint32_t piece, uint32_t axis) const {
    const auto* state = instance_.find_piece(piece);
    return state ? script_vm::piece_angle(
                       axis, state->rotation.yz, state->rotation.xz, state->rotation.xy
                   )
                 : 0;
}

uint32_t ModelHost::piece_visible(uint32_t piece) const {
    return script_vm::piece_bit(piece_flags(instance_, piece), 0);
}

uint32_t ModelHost::piece_cached(uint32_t piece) const {
    return script_vm::piece_bit(piece_flags(instance_, piece), 1);
}

uint32_t ModelHost::piece_shaded(uint32_t piece) const {
    return script_vm::piece_bit(piece_flags(instance_, piece), 2);
}

void ModelHost::set_piece_position(uint32_t piece, uint32_t axis, int32_t value) {
    auto* state = instance_.find_piece(piece);
    if (state && script_vm::set_piece_position(state->translation, axis, value)) {
        state->transform_marker = 0;
        instance_.transforms_dirty_ = true;
        instance_.pose_revision_.note_change();
    }
}

void ModelHost::set_piece_angle(uint32_t piece, uint32_t axis, uint32_t value) {
    auto* state = instance_.find_piece(piece);
    if (!state)
        return;
    auto& rotation = state->rotation;
    std::array<int16_t, 3> angles{rotation.yz, rotation.xz, rotation.xy};
    if (script_vm::set_piece_angle(angles, axis, value)) {
        rotation.yz = angles[0];
        rotation.xz = angles[1];
        rotation.xy = angles[2];
        state->transform_marker = 0;
        instance_.transforms_dirty_ = true;
        instance_.pose_revision_.note_change();
    }
}

void ModelHost::set_piece_visible(uint32_t piece, uint32_t visible) {
    auto* state = instance_.find_piece(piece);
    if (!state)
        return;
    auto flags = state->flags;
    if (script_vm::set_piece_visibility(flags, visible)) {
        state->flags = flags;
        state->transform_marker = 0;
    }
}

void ModelHost::set_piece_cached(uint32_t piece, uint32_t cached) {
    auto* state = instance_.find_piece(piece);
    if (!state)
        return;
    state->flags = script_vm::with_piece_bit(state->flags, 1, cached);
}

void ModelHost::set_piece_shaded(uint32_t piece, uint32_t shaded) {
    auto* state = instance_.find_piece(piece);
    if (!state)
        return;
    state->flags = script_vm::with_piece_bit(state->flags, 2, shaded);
}

} // namespace oa::sim::model_runtime
