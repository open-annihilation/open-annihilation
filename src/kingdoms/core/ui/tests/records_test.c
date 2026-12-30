// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Compiled as C11. Both games' core headers are included together. The
 * Kingdoms tags are prefixed, so they do not collide with the other game.
 * The match header comes first. */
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
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/ui.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void check_size(const char* name, size_t actual, size_t expected) {
    if (actual != expected) {
        fprintf(stderr, "%s: size %zu, expected %zu\n", name, actual, expected);
        ++failures;
    }
}

static void check_byte(const char* name, const void* base, size_t at, unsigned expected) {
    const unsigned char* bytes = base;
    if (bytes[at] != expected) {
        fprintf(stderr, "%s: byte %zu is %u, expected %u\n", name, at, bytes[at], expected);
        ++failures;
    }
}

int main(void) {
    KingdomsWindow window;
    KingdomsDialog dialog;
    KingdomsGraphicsHandler graphics;
    KingdomsHapiNode node;
    KingdomsMoviePlayer movie;
    KingdomsUi interface_object;
    KingdomsGafFile image_file;
    KingdomsRendererFactory factory;
    Game game;
    Player player;
    int32_t spare;
    int32_t marker;

    check_size("KingdomsWindow", sizeof(KingdomsWindow), 0x79);
    check_size("KingdomsDialog", sizeof(KingdomsDialog), 0x79);
    check_size("KingdomsPanel", sizeof(KingdomsPanel), 0x79);
    check_size("KingdomsGadget", sizeof(KingdomsGadget), 0x79);
    check_size("KingdomsButton", sizeof(KingdomsButton), 0x79);
    check_size("KingdomsGroupBox", sizeof(KingdomsGroupBox), 0x79);
    check_size("KingdomsNoFocusButton", sizeof(KingdomsNoFocusButton), 0x79);
    check_size("KingdomsSButton", sizeof(KingdomsSButton), 0x79);
    check_size("KingdomsRadioButton", sizeof(KingdomsRadioButton), 0x79);
    check_size("KingdomsStatic", sizeof(KingdomsStatic), 0x79);
    check_size("KingdomsCheckBox", sizeof(KingdomsCheckBox), 0x7d);
    check_size("KingdomsDockBar", sizeof(KingdomsDockBar), 0xb2);
    check_size("KingdomsEditBox", sizeof(KingdomsEditBox), 0x8d);
    check_size("KingdomsGridBox", sizeof(KingdomsGridBox), 0xad);
    check_size("KingdomsIWindow", sizeof(KingdomsIWindow), 0x9a);
    check_size("KingdomsIWnd", sizeof(KingdomsIWnd), 0xa3);
    check_size("KingdomsSlider", sizeof(KingdomsSlider), 0x95);
    check_size("KingdomsListBox", sizeof(KingdomsListBox), 0x98);
    check_size("KingdomsProgress", sizeof(KingdomsProgress), 0x86);
    check_size("KingdomsStageButton", sizeof(KingdomsStageButton), 0x81);
    check_size("KingdomsPageControl", sizeof(KingdomsPageControl), 0x8d);
    check_size("KingdomsSingleEdit", sizeof(KingdomsSingleEdit), 0xc6);
    check_size("KingdomsStringObject", sizeof(KingdomsStringObject), 0x10);
    check_size("KingdomsUi", sizeof(KingdomsUi), 0x38);
    check_size("KingdomsUiBlock", sizeof(KingdomsUiBlock), 0x30);
    check_size("KingdomsGraphicsHandler", sizeof(KingdomsGraphicsHandler), 9);
    check_size("KingdomsFireNode", sizeof(KingdomsFireNode), 0x1c);
    check_size("KingdomsFireTail", sizeof(KingdomsFireTail), 4);
    check_size("KingdomsFireSurface", sizeof(KingdomsFireSurface), 0x1e011);
    check_size("KingdomsImageSlot", sizeof(KingdomsImageSlot), 0x118);
    check_size("KingdomsImageHandler", sizeof(KingdomsImageHandler), 0x4600c);
    check_size("KingdomsGafFile", sizeof(KingdomsGafFile), 0x18);
    check_size("KingdomsGafPalette", sizeof(KingdomsGafPalette), 0x400);
    check_size("KingdomsGafImage", sizeof(KingdomsGafImage), 0x10);
    check_size("KingdomsGafSequence", sizeof(KingdomsGafSequence), 0x30);
    check_size("KingdomsGafFrameEntry", sizeof(KingdomsGafFrameEntry), 8);
    check_size("KingdomsGafFrame", sizeof(KingdomsGafFrame), 0x14);
    check_size("KingdomsGafLayer", sizeof(KingdomsGafLayer), 8);
    check_size("KingdomsHapiNode", sizeof(KingdomsHapiNode), 0x0d);
    check_size("KingdomsHapiGroup", sizeof(KingdomsHapiGroup), 12);
    check_size("KingdomsHapiSurface", sizeof(KingdomsHapiSurface), 0x1a50);
    check_size("KingdomsSoundChannel", sizeof(KingdomsSoundChannel), 12);
    check_size("KingdomsSoundHandler", sizeof(KingdomsSoundHandler), 0x60c);
    check_size("KingdomsMoviePlayer", sizeof(KingdomsMoviePlayer), 0x1c);
    check_size("KingdomsDrawHolder", sizeof(KingdomsDrawHolder), 0x0c);
    check_size("KingdomsDrawPrefix", sizeof(KingdomsDrawPrefix), 0x3c);
    check_size("KingdomsSoftwareBackend", sizeof(KingdomsSoftwareBackend), 0x23c);
    check_size("KingdomsSoftwareMmxBackend", sizeof(KingdomsSoftwareMmxBackend), 0x23c);
    check_size("KingdomsCardBackend", sizeof(KingdomsCardBackend), 0x8b);
    check_size("KingdomsFullScreenBackend", sizeof(KingdomsFullScreenBackend), 0x1fc);
    check_size("KingdomsRendererFactory", sizeof(KingdomsRendererFactory), 0x24);
    check_size("KingdomsTextHandler", sizeof(KingdomsTextHandler), 0x4658);
    check_size("KingdomsFontHandler", sizeof(KingdomsFontHandler), 0xf1f0);
    check_size("KingdomsInputHandler", sizeof(KingdomsInputHandler), 0x10);
    check_size("KingdomsBrushHandler", sizeof(KingdomsBrushHandler), 0x14);
    check_size("KingdomsCursorHandler", sizeof(KingdomsCursorHandler), 0x415);
    check_size("KingdomsPictureFile", sizeof(KingdomsPictureFile), 0x14);
    check_size("KingdomsPngFile", sizeof(KingdomsPngFile), 0x1c);
    check_size("Game", sizeof(Game), 0x3924d);
    check_size("Player", sizeof(Player), 0x14b);

    if (offsetof(KingdomsWindow, left) != 4 || offsetof(KingdomsWindow, write_children) != 0x78 ||
        offsetof(KingdomsWindow, hittable) != 0x15 || offsetof(KingdomsWindow, active) != 0x16 ||
        offsetof(KingdomsWindow, close) != 0x17 || offsetof(KingdomsWindow, help_text) != 0x74 ||
        offsetof(KingdomsSoundHandler, loader) != 0x608 ||
        offsetof(KingdomsUi, sound_handler) != 0x28 || offsetof(KingdomsGafFile, palette) != 0x14 ||
        offsetof(KingdomsGafSequence, frame_entry) != 0x28 ||
        offsetof(KingdomsMoviePlayer, result) != 0x18 ||
        offsetof(KingdomsGraphicsHandler, spare) != 5 || offsetof(KingdomsHapiNode, marker) != 9 ||
        offsetof(KingdomsHapiSurface, closing_value) != 0x1a4c ||
        offsetof(KingdomsImageHandler, tail) != 0x46008 ||
        offsetof(KingdomsFireSurface, stored_limit) != 0x1e004 ||
        offsetof(KingdomsDrawPrefix, argument_byte) != 0x1c ||
        offsetof(KingdomsDrawPrefix, draw_mark) != 0x1f ||
        offsetof(KingdomsDrawPrefix, stored_words) != 0x20 ||
        offsetof(KingdomsRendererFactory, mode_index) != 0x1c ||
        offsetof(KingdomsCheckBox, caption_inset) != 0x79 ||
        offsetof(KingdomsStageButton, latched_state) != 0x79 ||
        offsetof(KingdomsStageButton, latched_text) != 0x7d ||
        offsetof(KingdomsSlider, maximum) != 0x79 ||
        offsetof(KingdomsSlider, repeat_delay) != 0x91 ||
        offsetof(KingdomsProgress, value) != 0x79 || offsetof(KingdomsProgress, reverse) != 0x85 ||
        offsetof(KingdomsListBox, item_count) != 0x7d ||
        offsetof(KingdomsListBox, hide_slider_only) != 0x97 ||
        offsetof(KingdomsEditBox, text) != 0x79 || offsetof(KingdomsEditBox, inset) != 0x89 ||
        offsetof(KingdomsGridBox, cell_width) != 0x79 ||
        offsetof(KingdomsGridBox, cells_vector) != 0x81 ||
        offsetof(KingdomsGridBox, cells_begin) != 0x85 ||
        offsetof(KingdomsPageControl, current_page) != 0x79 ||
        offsetof(KingdomsPageControl, pages_vector) != 0x7d ||
        offsetof(KingdomsPageControl, pages_begin) != 0x81 ||
        offsetof(KingdomsSingleEdit, text) != 0x79 ||
        offsetof(KingdomsSingleEdit, selection_start) != 0x8d ||
        offsetof(KingdomsSingleEdit, repeat_period) != 0xb5 ||
        offsetof(KingdomsDockBar, spare_lead) != 0x79 ||
        offsetof(KingdomsDockBar, rect_left) != 0x86 ||
        offsetof(KingdomsDockBar, point_x) != 0xa6 || offsetof(KingdomsIWindow, stored) != 0x79 ||
        offsetof(KingdomsIWindow, filled) != 0x99 || offsetof(KingdomsIWnd, dragging) != 0x9a ||
        offsetof(KingdomsIWnd, anchor_x) != 0x9b ||
        offsetof(KingdomsStringObject, characters) != 0x4 ||
        offsetof(KingdomsStringObject, length) != 0x8 ||
        offsetof(KingdomsStringObject, capacity) != 0xc ||
        offsetof(KingdomsWindow, children_vector) != 0x2c ||
        offsetof(KingdomsTextHandler, calls) != 0 || offsetof(KingdomsFontHandler, calls) != 0 ||
        offsetof(KingdomsInputHandler, calls) != 0 || offsetof(KingdomsBrushHandler, calls) != 0 ||
        offsetof(KingdomsCursorHandler, calls) != 0) {
        fprintf(stderr, "Kingdoms interface offsets\n");
        ++failures;
    }

    memset(&window, 0, sizeof window);
    window.left = 0x04030201;
    window.hittable = 1;
    window.active = 1;
    window.write_children = 1;
    check_byte("window.left", &window, 4, 0x01);
    check_byte("window.left high", &window, 7, 0x04);
    check_byte("window.hittable", &window, 0x15, 1);
    check_byte("window.active", &window, 0x16, 1);
    check_byte("window.write_children", &window, 0x78, 1);

    memset(&dialog, 0, sizeof dialog);
    dialog.top = 9;
    check_byte("dialog.top", &dialog, 8, 9);

    memset(&graphics, 0, sizeof graphics);
    graphics.open_flag = 1;
    spare = 0x04030201;
    memcpy((unsigned char*)&graphics + 5, &spare, sizeof spare);
    check_byte("graphics.open_flag", &graphics, 4, 1);
    check_byte("graphics.spare", &graphics, 5, 0x01);
    check_byte("graphics.spare high", &graphics, 8, 0x04);

    memset(&node, 0, sizeof node);
    marker = -1;
    memcpy((unsigned char*)&node + 9, &marker, sizeof marker);
    check_byte("hapi.marker", &node, 9, 0xff);
    check_byte("hapi.marker high", &node, 12, 0xff);

    memset(&movie, 0, sizeof movie);
    movie.result = OA_KINGDOMS_MOVIE_INTERRUPTED;
    check_byte("movie.result", &movie, 0x18, 2);

    memset(&interface_object, 0, sizeof interface_object);
    interface_object.marker = -1;
    interface_object.sound_handler = 0x04030201;
    check_byte("ui.marker", &interface_object, 4, 0xff);
    check_byte("ui.sound_handler", &interface_object, 0x28, 0x01);

    memset(&image_file, 0, sizeof image_file);
    image_file.palette = 0x04030201;
    check_byte("gaf.palette", &image_file, 0x14, 0x01);

    memset(&factory, 0, sizeof factory);
    factory.mode_index = -1;
    factory.mask = 3;
    check_byte("factory.mask", &factory, 4, 3);
    check_byte("factory.mode_index", &factory, 0x1c, 0xff);

    memset(&game, 0, sizeof game);
    game.local_player_index = 6;
    check_byte("Game.local_player_index", &game, 0x2a42, 6);

    memset(&player, 0, sizeof player);
    player.index = 3;
    check_byte("Player.index", &player, 0x146, 3);

    if (OA_KINGDOMS_WINDOW_STATES != 2 || OA_KINGDOMS_WIDGET_TYPE_COUNT != 22 ||
        OA_KINGDOMS_WIDGET_WINDOW != 0 || OA_KINGDOMS_WIDGET_SINGLE_EDIT != 21 ||
        OA_KINGDOMS_RENDERER_SOFTWARE != 1 || OA_KINGDOMS_RENDERER_SOFTWARE_MMX != 2 ||
        OA_KINGDOMS_RENDERER_CARD != 3 || OA_KINGDOMS_RENDERER_FULL_SCREEN != 4 ||
        OA_KINGDOMS_MOVIE_NOT_PLAYED != -1 || OA_KINGDOMS_MOVIE_PLAYED != 1 ||
        OA_KINGDOMS_MOVIE_INTERRUPTED != 2 || OA_KINGDOMS_EDIT_TEXT_BYTES != 0x80 ||
        OA_KINGDOMS_GRID_CELL_BYTES != 0x14 || OA_KINGDOMS_STRING_OBJECT_BYTES != 0x10 ||
        OA_KINGDOMS_FIRE_NODES != 0x1100 || OA_KINGDOMS_FIRE_STORED_LIMIT != 0x4000 ||
        OA_KINGDOMS_IMAGE_SLOTS != 0x400 || OA_KINGDOMS_SOUND_CHANNELS != 0x80 ||
        OA_KINGDOMS_DRAW_WORDS != 7) {
        fprintf(stderr, "Kingdoms interface constants\n");
        ++failures;
    }
    return failures == 0 ? 0 : 1;
}
