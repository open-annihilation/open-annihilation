// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A stored amount in each of its forms, an income in both, and the bar's ends.
#include "oa/test/check.hpp"
#include "oa/ui/resource_figures.hpp"

#include <string>

namespace figures = oa::ui::resource_figures;

namespace {

std::string amount(float value) {
    char text[32];
    figures::format_panel_amount(text, sizeof text, value);
    return text;
}

std::string income(float value, bool decimal) {
    char text[32];
    figures::format_panel_income(text, sizeof text, value, decimal);
    return text;
}

} // namespace

int main() {
    OA_CHECK(amount(9999.0F) == "9999");
    OA_CHECK(amount(10000.0F) == "10.0K");
    OA_CHECK(amount(250000.0F) == "250K");
    OA_CHECK(income(12.5F, true) == "+12.5");
    OA_CHECK(income(40.0F, false) == "+40");
    OA_CHECK(figures::panel_bar_pixels(5.0F, 0.0F) == 0);
    OA_CHECK(figures::panel_bar_pixels(500.0F, 1000.0F) == figures::bar_width / 2);
    OA_CHECK(figures::panel_bar_pixels(1000.0F, 1000.0F) == figures::bar_width - 1);
    return oa::test::check_exit_status();
}
