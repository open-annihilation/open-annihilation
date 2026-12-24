// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/mutator_picker/picker_window.hpp"

#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/looks.hpp"

#include <algorithm>
#include <utility>

namespace oa::ui::mutator_picker {

PickerWindow picker_window(kit::SizeClass size_class, kit::Point size) noexcept {
    const kit::Metrics& metrics = kit::metrics_of(size_class);
    const bool compact = size_class == kit::SizeClass::compact;
    PickerWindow window;
    window.width = size.x;
    window.height = size.y;
    window.padding = metrics.window_padding;
    window.left = metrics.edge + window.padding;
    window.right = size.x - metrics.edge - window.padding;
    window.header_height = compact ? metrics.header_height : metrics.window_header_height;
    window.body_top = metrics.edge + window.header_height + 1;
    window.control_height = metrics.control_height;
    window.footer_height = metrics.window_footer_height;
    window.footer_rule = size.y - metrics.edge - window.footer_height - 1;
    window.footer_top = window.footer_rule + 1;
    window.button_top = window.footer_top + (window.footer_height - window.control_height) / 2;
    window.gap = compact ? metrics.space : metrics.row_gap;
    window.bottom_gap = metrics.space;
    return window;
}

int32_t picker_button_width(
    const kit::Fonts& fonts, const kit::Metrics& metrics, std::string_view caption
) {
    const int32_t words = kit::text_width(fonts, kit::FontRole::regular, caption);
    return std::max(words + 4 * metrics.space, 2 * metrics.control_height);
}

int32_t picker_choice_width(const kit::Metrics& metrics, int32_t widest, int32_t room) noexcept {
    const int32_t most = std::max(room, int32_t{0});
    return std::clamp(
        widest + metrics.choice_text_inset + metrics.choice_arrow_room,
        std::min(metrics.choice_width, most),
        most
    );
}

void add_picker_footer(
    kit::DisplayList& list, const kit::Metrics& metrics, const PickerWindow& window
) {
    kit::FooterBandLook look;
    look.width = window.width;
    look.rule_row = window.footer_rule;
    kit::Item band;
    band.role = kit::Role::footer_band;
    band.rect = {
        0,
        window.footer_rule,
        window.width,
        std::max(window.height - window.footer_rule, int32_t{0}),
    };
    band.look = look;
    list.items.push_back(std::move(band));
    // The kit's band is Compact's footer high; Kit 2's footer is taller.
    if (window.footer_height <= metrics.footer_height)
        return;
    kit::Item rest;
    rest.role = kit::Role::fill;
    rest.rect = {
        metrics.edge,
        window.footer_top + metrics.footer_height,
        window.width - 2 * metrics.edge,
        window.footer_height - metrics.footer_height,
    };
    rest.colour = kit::colour::band;
    list.items.push_back(std::move(rest));
}

} // namespace oa::ui::mutator_picker
