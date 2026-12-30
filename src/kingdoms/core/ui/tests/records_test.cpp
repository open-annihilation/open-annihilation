// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Compiled as C++20. Both games' core headers are included together. Kingdoms
// records live in namespace oa::kingdoms and keep their prefixed tags. The
// match header comes first.
#include "oa/base/layout/types.h"
#include "oa/core/cob.h"
#include "oa/core/feature_def.h"
#include "oa/core/game_state.h"
#include "oa/core/map_plot.h"
#include "oa/core/move_class.h"
#include "oa/core/player.h"
#include "oa/core/player_setup.h"
#include "oa/core/projectile.h"
#include "oa/core/side.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"
#include "oa/core/world.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

static_assert(!std::is_same_v<oa::Game, oa::kingdoms::KingdomsWindow>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsWindow>);
static_assert(std::is_trivially_copyable_v<oa::kingdoms::KingdomsWindow>);
static_assert(std::is_standard_layout_v<oa::kingdoms::KingdomsGraphicsHandler>);
static_assert(std::is_trivially_copyable_v<oa::kingdoms::KingdomsMoviePlayer>);
static_assert(sizeof(oa::kingdoms::KingdomsWindow) == 0x79);
static_assert(sizeof(oa::kingdoms::KingdomsSingleEdit) == 0xc6);
static_assert(sizeof(oa::kingdoms::KingdomsFireSurface) == 0x1e011);
static_assert(sizeof(oa::kingdoms::KingdomsImageHandler) == 0x4600c);
static_assert(sizeof(oa::kingdoms::KingdomsHapiSurface) == 0x1a50);
static_assert(sizeof(oa::kingdoms::KingdomsSoftwareBackend) == 0x23c);
static_assert(sizeof(oa::kingdoms::KingdomsCardBackend) == 0x8b);
static_assert(sizeof(oa::kingdoms::KingdomsFullScreenBackend) == 0x1fc);
static_assert(sizeof(oa::Game) == 0x3924d);
static_assert(sizeof(oa::Player) == 0x14b);
static_assert(offsetof(oa::kingdoms::KingdomsWindow, left) == 4);
static_assert(offsetof(oa::kingdoms::KingdomsWindow, hittable) == 0x15);
static_assert(offsetof(oa::kingdoms::KingdomsWindow, active) == 0x16);
static_assert(offsetof(oa::kingdoms::KingdomsWindow, close) == 0x17);
static_assert(offsetof(oa::kingdoms::KingdomsWindow, help_text) == 0x74);
static_assert(offsetof(oa::kingdoms::KingdomsWindow, write_children) == 0x78);
static_assert(offsetof(oa::kingdoms::KingdomsWindow, children_vector) == 0x2c);
static_assert(sizeof(oa::kingdoms::KingdomsStringObject) == 0x10);
static_assert(offsetof(oa::kingdoms::KingdomsCheckBox, caption_inset) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsStageButton, latched_state) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsStageButton, latched_text) == 0x7d);
static_assert(offsetof(oa::kingdoms::KingdomsSlider, maximum) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsSlider, repeat_delay) == 0x91);
static_assert(offsetof(oa::kingdoms::KingdomsProgress, value) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsProgress, reverse) == 0x85);
static_assert(offsetof(oa::kingdoms::KingdomsListBox, item_count) == 0x7d);
static_assert(offsetof(oa::kingdoms::KingdomsListBox, hide_slider_only) == 0x97);
static_assert(offsetof(oa::kingdoms::KingdomsEditBox, text) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsEditBox, inset) == 0x89);
static_assert(offsetof(oa::kingdoms::KingdomsGridBox, cell_width) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsGridBox, cells_vector) == 0x81);
static_assert(offsetof(oa::kingdoms::KingdomsGridBox, cells_begin) == 0x85);
static_assert(offsetof(oa::kingdoms::KingdomsPageControl, current_page) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsPageControl, pages_vector) == 0x7d);
static_assert(offsetof(oa::kingdoms::KingdomsPageControl, pages_begin) == 0x81);
static_assert(offsetof(oa::kingdoms::KingdomsSingleEdit, text) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsSingleEdit, selection_start) == 0x8d);
static_assert(offsetof(oa::kingdoms::KingdomsSingleEdit, repeat_period) == 0xb5);
static_assert(offsetof(oa::kingdoms::KingdomsDockBar, spare_lead) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsDockBar, rect_left) == 0x86);
static_assert(offsetof(oa::kingdoms::KingdomsDockBar, point_x) == 0xa6);
static_assert(offsetof(oa::kingdoms::KingdomsIWindow, stored) == 0x79);
static_assert(offsetof(oa::kingdoms::KingdomsIWindow, filled) == 0x99);
static_assert(offsetof(oa::kingdoms::KingdomsIWnd, dragging) == 0x9a);
static_assert(offsetof(oa::kingdoms::KingdomsIWnd, anchor_x) == 0x9b);
static_assert(offsetof(oa::kingdoms::KingdomsStringObject, characters) == 4);
static_assert(offsetof(oa::kingdoms::KingdomsStringObject, length) == 8);
static_assert(offsetof(oa::kingdoms::KingdomsStringObject, capacity) == 0xc);
static_assert(offsetof(oa::kingdoms::KingdomsTextHandler, calls) == 0);
static_assert(offsetof(oa::kingdoms::KingdomsFontHandler, calls) == 0);
static_assert(offsetof(oa::kingdoms::KingdomsInputHandler, calls) == 0);
static_assert(offsetof(oa::kingdoms::KingdomsBrushHandler, calls) == 0);
static_assert(offsetof(oa::kingdoms::KingdomsCursorHandler, calls) == 0);
static_assert(offsetof(oa::kingdoms::KingdomsSoundHandler, loader) == 0x608);
static_assert(offsetof(oa::kingdoms::KingdomsUi, sound_handler) == 0x28);
static_assert(offsetof(oa::kingdoms::KingdomsGafFile, palette) == 0x14);
static_assert(offsetof(oa::kingdoms::KingdomsGafImage, sequences) == 0xc);
static_assert(offsetof(oa::kingdoms::KingdomsGafSequence, frame_entry) == 0x28);
static_assert(offsetof(oa::kingdoms::KingdomsMoviePlayer, result) == 0x18);
static_assert(offsetof(oa::kingdoms::KingdomsGraphicsHandler, spare) == 5);
static_assert(offsetof(oa::kingdoms::KingdomsHapiNode, marker) == 9);
static_assert(offsetof(oa::kingdoms::KingdomsHapiSurface, closing_value) == 0x1a4c);
static_assert(offsetof(oa::kingdoms::KingdomsImageHandler, tail) == 0x46008);
static_assert(offsetof(oa::kingdoms::KingdomsFireSurface, stored_limit) == 0x1e004);
static_assert(offsetof(oa::kingdoms::KingdomsDrawPrefix, stored_words) == 0x20);
static_assert(offsetof(oa::kingdoms::KingdomsRendererFactory, mode_index) == 0x1c);
static_assert(offsetof(oa::Game, local_player_index) == 0x2a42);
static_assert(offsetof(oa::Player, index) == 0x146);

int main() {
    oa::kingdoms::KingdomsWindow window{};
    oa::Game game{};
    int failures = 0;

    window.left = 0x04030201;
    window.write_children = 1;
    const auto* raw = reinterpret_cast<const unsigned char*>(&window);
    if (raw[4] != 0x01 || raw[7] != 0x04 || raw[0x78] != 1) {
        std::fprintf(stderr, "KingdomsWindow field bytes misplaced\n");
        ++failures;
    }
    game.local_player_index = 6;
    const auto* game_bytes = reinterpret_cast<const unsigned char*>(&game);
    if (game_bytes[0x2a42] != 6) {
        std::fprintf(stderr, "Game.local_player_index misplaced\n");
        ++failures;
    }
    return failures == 0 ? 0 : 1;
}
