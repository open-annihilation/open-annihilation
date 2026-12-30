// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The steps of the file --input-events names, as every game reads them: the
// frames of the run, and the device events (input_events.hpp) given just
// before each is drawn. A game whose file holds members of its own reads
// those from the same object.
#pragma once

#include "input_events.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::automation {

/// The events given just before one frame is drawn.
struct InputStep {
    /// The frame, counted from 1, before which the events are taken.
    std::size_t frame{};
    /// The events, in order.
    std::vector<InputEvent> events{};
};

/// The steps of a file, or why they cannot be read.
struct InputSteps {
    std::vector<InputStep> steps{}; ///< the steps, their frames rising
    std::string problem{};          ///< empty when they were read
};

/// Opens an input file: one JSON object whose member `steps` is a list.
///
/// @param text the file's text
/// @param[out] problem what is wrong, when it is no such object
/// @return the object, or nothing
[[nodiscard]] std::optional<Json> open_input_file(std::string_view text, std::string& problem);

/// Reads the member `steps` of an input file: a list of objects, each with
/// `frame`, a whole number from 1, larger than the frame before it, and
/// `events`, a list decode_input_events reads.
///
/// @param file the object open_input_file gave
/// @return the steps, or the reason they cannot be read
[[nodiscard]] InputSteps read_input_steps(const Json& file);

} // namespace oa::app::automation
