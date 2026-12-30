// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The base games and expansions a package names. The function is
// oa::formats::content_needs::read_content_needs. This namespace publishes
// it so a mod, a map pack and a language pack keep calling one routine.
#pragma once

#include "oa/formats/content_needs.hpp"

namespace oa::data::content_bundles {

using oa::formats::content_needs::ContentNeeds;
using oa::formats::content_needs::games_when_omitted;
using oa::formats::content_needs::GamesWhenOmitted;
using oa::formats::content_needs::known_requires_base;
using oa::formats::content_needs::package_game_refusal;
using oa::formats::content_needs::read_content_needs;

} // namespace oa::data::content_bundles
