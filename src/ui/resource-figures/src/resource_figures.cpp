// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/resource_figures.hpp"

#include <cmath>
#include <cstdio>

namespace oa::ui::resource_figures {
namespace {

/// Below this a stored amount is shown whole.
constexpr float kAmountThousandsFrom = 10000.0F;
/// From this on a stored amount is shown in whole thousands.
constexpr float kAmountWholeThousandsFrom = 100000.0F;
constexpr float kThousand = 1000.0F;
constexpr float kBarScale = 100.0F;
constexpr int32_t kBarFullest = bar_width - 1;

} // namespace

void format_panel_amount(char* out, std::size_t size, float amount) {
    if (kAmountThousandsFrom > amount)
        std::snprintf(out, size, "%.0f", static_cast<double>(amount));
    else if (kAmountWholeThousandsFrom > amount)
        std::snprintf(out, size, "%.1fK", static_cast<double>(amount / kThousand));
    else
        std::snprintf(out, size, "%.0fK", static_cast<double>(amount / kThousand));
}

int32_t panel_bar_pixels(float stored, float capacity) noexcept {
    if (capacity == 0.0F || std::isnan(capacity))
        return 0;
    const float share = stored / capacity * kBarScale;
    if (!(share >= 0.0F))
        return 0;
    if (share >= static_cast<float>(kBarFullest))
        return kBarFullest;
    return static_cast<int32_t>(share);
}

void format_panel_income(char* out, std::size_t size, float income, bool metal) {
    std::snprintf(out, size, metal ? "+%.1f" : "+%.0f", static_cast<double>(income));
}

} // namespace oa::ui::resource_figures
