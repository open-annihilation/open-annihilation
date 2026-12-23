// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The players' build menus and the HUD read a build page through one loader.
#pragma once

#include "oa/data/defs/unit_catalog.hpp"

namespace oa::app {

/// Opens one build page with the HUD's page loader.
///
/// A missing page is the builder's own side download page. A page that is
/// present and cannot be read is left unshown, and is not replaced. Download
/// entries are linked as the HUD links them. The root panel is the first
/// gadget.
///
/// The gadgets keep the width and height written in the page file. The HUD,
/// after parsing, replaces a button's size with its frame, or with the shared
/// BUTTONS0 frame when the button has none of its own. No unit button in the
/// base game, and none of the builders this programme checks, is written at
/// zero size, so the file's sizes and the frame sizes name the same units. A
/// button written at zero size stays off the menu.
///
/// @param context reader context; ignored
/// @param query the page; null, or a query with no unit or no files, is missing
/// @param[out] gadgets the loaded gadgets on ready, allocated with malloc;
///     null otherwise
/// @param[out] count how many gadgets on ready; 0 otherwise
/// @return how the page opened
[[nodiscard]] oa::data::defs::BuildMenuPageStatus read_players_menu_page(
    void* context,
    const oa::data::defs::BuildMenuPageQuery* query,
    oa::data::defs::BuildMenuGadget** gadgets,
    uint32_t* count
) noexcept;

/// The page reader load_build_menus uses for a match.
///
/// It is read_players_menu_page, the HUD's parser and page loader.
///
/// @return the reader
[[nodiscard]] inline oa::data::defs::BuildMenuPageReader players_menu_reader() noexcept {
    return {nullptr, read_players_menu_page};
}

} // namespace oa::app
