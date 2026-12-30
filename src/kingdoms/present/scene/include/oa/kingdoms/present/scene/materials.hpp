// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The names a graphics pack gives this game's pictures by. A unit's texture
// goes by its sequence's name, which its model carries already.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/present/scene/frame.hpp"

#include <string>
#include <string_view>

namespace oa::kingdoms::present::scene {

/// Returns the name the game's archives give a map's ground, `maps/NAME.tnt`.
///
/// @param path the map file's path, or its name alone, with or without its
///     ending
/// @return the archive name, in the spelling of the path; empty for no map
[[nodiscard]] std::string map_archive_name(std::string_view path);

/// Returns the name of one frame of a feature's or an effect's sequence.
///
/// @param sequence the sequence, which outlives the name
/// @param frame one of its frames
/// @return the name; empty for a frame of another sequence
[[nodiscard]] oa::present::scene::PictureName
picture_name(const formats::gaf::Sequence& sequence, const formats::gaf::Frame& frame) noexcept;

} // namespace oa::kingdoms::present::scene
