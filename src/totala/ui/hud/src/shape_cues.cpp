// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/shape_cues.hpp"

namespace oa::ui::hud {

BarNotches health_bar_notches(const HealthBar& bar) noexcept {
    BarNotches notches;
    const int32_t inside_left = bar.trough.x1 + 1;
    const int32_t inside_right = bar.trough.x2 - 1;
    const int32_t inside_width = inside_right - inside_left + 1;
    const int32_t inside_top = bar.trough.y1 + 1;
    const int32_t inside_bottom = bar.trough.y2 - 1;
    const int32_t inside_height = inside_bottom - inside_top + 1;
    if (inside_width < 3 || inside_height <= 0)
        return notches;
    const auto place = [&](int32_t third) {
        BarNotch notch;
        notch.x = inside_left + (inside_width * third) / 3;
        notch.y = inside_top;
        notch.width = 1;
        notch.height = inside_height;
        return notch;
    };
    notches.one_third = place(1);
    notches.two_thirds = place(2);
    return notches;
}

} // namespace oa::ui::hud
