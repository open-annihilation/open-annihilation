// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check box states and desktop frame order.

#include "oa/kingdoms/ui/gui/controls.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstring>

namespace {

namespace gui = oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/controls_test.txt"
};

enum CheckedUpBuffer : int8_t { checked_up_box };

struct CheckedUpCase {
    oa::test::Ref self{};
    int32_t box_state{};
    uint32_t result{};
};

inline const auto& checked_up_cases = reference_file.cases<CheckedUpCase, 10>("checked_up");

void check_checked_up() {
    for (const auto& item : checked_up_cases) {
        oa::kingdoms::KingdomsCheckBox box{};
        box.window.state_index = item.box_state;
        const auto before = box;
        OA_CHECK(static_cast<uint32_t>(gui::gui_is_checked_up(box)) == item.result);
        OA_CHECK(std::memcmp(&box, &before, sizeof box) == 0);
    }
}

} // namespace

int main() {
    check_checked_up();
    return oa::test::check_exit_status();
}
