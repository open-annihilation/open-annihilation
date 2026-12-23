// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Presentation choices, the debug grid and menu sparks each start their own sequence.
#include "oa/app/app.hpp"
#include "oa/app/offline_services.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "presentation_interpolation.hpp"
#include "oa/test/check.hpp"

#include <cstdint>

namespace {

/// Advances the expected 32-bit state and takes bits 16 through 30.
int32_t draw(uint32_t& state) {
    state = state * 214013u + 2531011u;
    return static_cast<int32_t>((state >> 16) & 0x7fffu);
}

/// Checks the director, unit announcements, messages and grid in parallel.
void presentation_streams() {
    oa::app::PresentationRandom director{oa::app::kFixedRandomSeed};
    oa::app::PresentationRandom announcements;
    oa::app::PresentationRandom messages;
    oa::app::DebugGridRandom grid;
    uint32_t state = 1;
    for (int i = 0; i < 1000; ++i) {
        const auto expected = draw(state);
        OA_CHECK(director.next() == expected);
        OA_CHECK(announcements.next() == expected);
        OA_CHECK(messages.next() == expected);
        OA_CHECK(grid.generate() == expected);
        OA_CHECK(director.state == state);
        OA_CHECK(announcements.state == state);
        OA_CHECK(messages.state == state);
        OA_CHECK(grid.state == state);
    }
}

/// Checks five frames of 100 attempted spawns. Without contours each takes only x and y.
void menu_sparks() {
    namespace menu = oa::ui::frontend_renderer;
    oa::Image blank;
    menu::Surface surface;
    menu::MenuSparks sparks;
    menu::reset_menu_sparks(sparks, blank);
    uint32_t state = 1;
    for (int frame = 0; frame < 5; ++frame) {
        menu::step_menu_sparks(sparks, surface, blank);
        OA_CHECK(sparks.sparks.size() == 100);
        for (const auto& spark : sparks.sparks) {
            OA_CHECK(spark.x == draw(state) % 640);
            OA_CHECK(spark.y == draw(state) % 220);
        }
        OA_CHECK(sparks.rand_seed == state);
    }
}

} // namespace

int main() {
    presentation_streams();
    menu_sparks();
    return oa::test::check_exit_status();
}
