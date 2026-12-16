// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The device events a run reads from the file --input-events names, and the
// frames they are given at. Each event is one of an input request's
// (oa/app/automation input_events.hpp), so a file holds what the automation
// endpoint's client would send, step by step.
#pragma once

#include "input_events.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

/// The events given just before one frame is drawn.
struct InputStep {
    /// The frame, counted from 1, before which the events are taken.
    std::size_t frame{};
    /// The events, in order.
    std::vector<oa::app::automation::InputEvent> events{};
};

/// The steps of a file, or why it cannot be read.
struct InputScript {
    /// Which of the two installed main menus opens.
    bool earlier_menu{false};
    /// Unit slot at the centre of a battle snapshot, viewed by its owner.
    std::optional<std::size_t> view_unit{};
    /// The steps, their frames rising.
    std::vector<InputStep> steps{};
    /// Empty when the file was read; otherwise what is wrong with it.
    std::string problem{};
};

/// Reads the steps of an input file.
///
/// The file is one JSON object whose member `steps` is a list of objects,
/// each with `frame`, a whole number from 1, larger than the frame before
/// it, and `events`, a list of an input request's events
/// (oa::app::automation::decode_input_events). A `menu` of `mainmenu` opens
/// the earlier screen instead of the usual `mainmenu1`.
///
/// @param text the file's text
/// @return the steps, or the reason they cannot be read
[[nodiscard]] InputScript read_input_script(std::string_view text);

} // namespace oa::kingdoms::app
