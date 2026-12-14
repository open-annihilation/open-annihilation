// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece coordinates exposed to unit scripts.
#pragma once

#include <cstdint>

namespace oa::sim::script_vm {

/// Reads one signed translation component.
/// @param offset local translation of the piece
/// @param axis script axis, X through Z
/// @return the component, or zero for an unknown axis
template <class Vector>
[[nodiscard]] int32_t piece_position(const Vector& offset, uint32_t axis) noexcept {
    switch (axis) {
    case 0:
        return offset.x;
    case 1:
        return offset.y;
    case 2:
        return offset.z;
    default:
        return 0;
    }
}

/// Reads a rotation as an unsigned word in a script register.
/// @param axis script axis, X through Z
/// @param pitch rotation about X
/// @param heading rotation about Y
/// @param bank rotation about Z
/// @return the angle in turns of 65536, or zero for an unknown axis
[[nodiscard]] inline int32_t
piece_angle(uint32_t axis, int16_t pitch, int16_t heading, int16_t bank) noexcept {
    switch (axis) {
    case 0:
        return static_cast<uint16_t>(pitch);
    case 1:
        return static_cast<uint16_t>(heading);
    case 2:
        return static_cast<uint16_t>(bank);
    default:
        return 0;
    }
}

/// Changes a translation component only when its value differs.
/// @param[in,out] offset local translation of the piece
/// @param axis script axis, X through Z
/// @param value signed component to store
/// @return whether the host needs to clear the marker and refresh the pose
template <class Vector>
[[nodiscard]] bool set_piece_position(Vector& offset, uint32_t axis, int32_t value) noexcept {
    if (piece_position(offset, axis) == value)
        return false;
    switch (axis) {
    case 0:
        offset.x = value;
        break;
    case 1:
        offset.y = value;
        break;
    case 2:
        offset.z = value;
        break;
    default:
        return false;
    }
    return true;
}

} // namespace oa::sim::script_vm
