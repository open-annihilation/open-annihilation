// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's pages about the Darien Crusades: which installed page tells
// of the war or of a territory, and the fields the Crusades' answers give it.
// The profile dialogues show the page.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/formats/hpi.hpp"

namespace oa::boneyards::kingdoms_ui_screens_by_misc {

using kingdoms_ui_screens_by_profile::PageFields;

/// Returns what a territory's page reads before any answer about it comes: its
/// name, description and map type.
///
/// @param territory the territory
[[nodiscard]] PageFields territory_fields(const kingdoms_crusades::Territory& territory);

/// Returns the page the meta console asks for, ready for the profile dialogues.
///
/// @param page which page
/// @param territory the territory it is about
[[nodiscard]] kingdoms_ui_screens_by_profile::PageRequest territory_page(
    kingdoms_ui_screens_by_meta::TerritoryPage page, const kingdoms_crusades::Territory& territory
);

/// Returns the fields an answer of the Crusades gives the page that is open.
///
/// They are the texts made from the answer, then each of its own fields under
/// its own name, a number in decimal. A field that has the name of a made text
/// replaces it.
///
/// @quirk The page takes the answer about any territory, and not only the one
/// it was opened for.
///
/// @param data the territory map, with the answer applied to it
/// @param answer the overview, status, history, map or reconnaissance answer
/// @return the fields; none for any other answer, or one about a territory the
///     map does not hold
[[nodiscard]] PageFields
answer_fields(const kingdoms_crusades::CrusadesData& data, const TerritoryAnswer& answer);

/// Adds the words that come with a territory's map, once after each answer
/// that names the map.
///
/// They are the text beside the first map in the package of that name, or
/// `maps/<name>.txt` when no package has it. Spaces and line ends after the
/// words are cut off. A map without words adds nothing.
///
/// @param files the installed game files
/// @param[in,out] fields the page's fields
void add_map_briefing(const oa::AssetStore& files, PageFields& fields);

/// Draws a game picture a territory's page names.
///
/// A rank or a metarank is the picture the profile page draws. A minimap is
/// the map's stored picture in the kingdom's colours, from the top left, one
/// sample for one. Colour index 9, and every sample the picture does not
/// cover, stays the page's clear sample, as does a map that cannot be read
/// and a picture asked for before a map is named. Any other kind is left as
/// it was.
///
/// @param files the installed game files
/// @param kind the page's picture kind
/// @param param the page's numbers, or the map's name
/// @param[in,out] samples `width` by `height` samples, top row first
/// @param width columns
/// @param height rows
void fill_page_picture(
    const oa::AssetStore& files,
    const char* kind,
    const char* param,
    uint16_t* samples,
    int32_t width,
    int32_t height
);

} // namespace oa::boneyards::kingdoms_ui_screens_by_misc
