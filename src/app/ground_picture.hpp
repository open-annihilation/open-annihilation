// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/shell/ground_picture.hpp"

namespace oa::app {

struct Options;

/// Supplies the selected picture for a terrain snapshot or a running battle.
/// @param[in,out] options kept until the game returns, with the handled switches removed
/// @return the terrain presenter, empty for a bounded match without a picture
[[nodiscard]] GroundPresenter ground_presenter(Options& options);

} // namespace oa::app
