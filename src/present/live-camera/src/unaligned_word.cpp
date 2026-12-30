// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/live_camera.hpp"

#include <cstring>

namespace oa::app::renderer_live_camera {

uint32_t read_unaligned_u32(const uint32_t* source) noexcept {
    const auto* bytes = reinterpret_cast<const volatile unsigned char*>(source);
    unsigned char local[sizeof(uint32_t)];
    local[0] = bytes[0];
    local[1] = bytes[1];
    local[2] = bytes[2];
    local[3] = bytes[3];
    uint32_t value = 0;
    std::memcpy(&value, local, sizeof(value));
    return value;
}

void write_unaligned_u32(uint32_t* destination, uint32_t value) noexcept {
    unsigned char local[sizeof(value)];
    std::memcpy(local, &value, sizeof(value));
    auto* bytes = reinterpret_cast<volatile unsigned char*>(destination);
    bytes[0] = local[0];
    bytes[1] = local[1];
    bytes[2] = local[2];
    bytes[3] = local[3];
}

} // namespace oa::app::renderer_live_camera
