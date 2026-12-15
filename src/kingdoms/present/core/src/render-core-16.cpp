// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/render_core_16.hpp"

#include "oa/kingdoms/present/palette.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr int32_t copy_state = 4;
constexpr int32_t average_state = 5;
constexpr int32_t weighted_state = 6;
constexpr int32_t ignore_keys = 7;
constexpr int32_t use_keys = 8;

constexpr int red_shift = 16;
constexpr int green_shift = 8;

} // namespace

std::span<const std::string_view> pending_render_core_16() noexcept {
    return {};
}

void SoftwareBackend::set_state(int32_t state) noexcept {
    switch (state) {
    case copy_state:
        record.blend_enabled = 0;
        record.weighted_blend = 0;
        return;
    case average_state:
        record.blend_enabled = 1;
        record.weighted_blend = 0;
        return;
    case weighted_state:
        record.blend_enabled = 1;
        record.weighted_blend = 1;
        return;
    case ignore_keys:
        record.key_enabled = 0;
        return;
    case use_keys:
        record.key_enabled = 1;
        return;
    }
}

void SoftwareBackend::set_color16(uint32_t rgb) noexcept {
    record.sample_key = palette::pack_sample(
        static_cast<uint8_t>(rgb >> red_shift),
        static_cast<uint8_t>(rgb >> green_shift),
        static_cast<uint8_t>(rgb)
    );
}

void SoftwareBackend::set_color8(uint32_t index) noexcept {
    record.index_key = static_cast<uint8_t>(index);
}

} // namespace oa::kingdoms::present::core
