// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece coordinates exposed to unit scripts.
#pragma once

#include <array>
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

/// Changes one rotation word and reports whether to refresh the pose.
/// @param[in,out] angles pitch, heading and bank
/// @param axis script axis, X through Z
/// @param value binary angle, only the low word is stored
/// @return false for an unchanged angle or an unknown axis
[[nodiscard]] inline bool
set_piece_angle(std::array<int16_t, 3>& angles, uint32_t axis, uint32_t value) noexcept {
    if (axis >= angles.size() || angles[axis] == static_cast<int16_t>(value))
        return false;
    angles[axis] = static_cast<int16_t>(value);
    return true;
}

/// Extracts one piece property as a script value.
/// @param flags current piece flags
/// @param bit index of the flag to read, from 0 to 15
/// @return zero or one
[[nodiscard]] constexpr uint32_t piece_bit(uint16_t flags, uint32_t bit) noexcept {
    return (static_cast<uint32_t>(flags) >> bit) & 1U;
}

/// Replaces one flag with the low bit of a script value.
/// @param flags current piece flags
/// @param bit index of the flag to change, from 0 to 15
/// @param value property value supplied by the script
/// @return new piece flags
[[nodiscard]] constexpr uint16_t
with_piece_bit(uint16_t flags, uint32_t bit, uint32_t value) noexcept {
    return static_cast<uint16_t>((flags & ~(1U << bit)) | ((value & 1U) << bit));
}

/// Updates the visibility flag if the whole requested value differs.
/// @param[in,out] flags piece flags
/// @param value script visibility, only bit zero is stored
/// @return whether to clear the transform marker
[[nodiscard]] inline bool set_piece_visibility(uint16_t& flags, uint32_t value) noexcept {
    if (piece_bit(flags, 0) == value)
        return false;
    flags = with_piece_bit(flags, 0, value);
    return true;
}

} // namespace oa::sim::script_vm
