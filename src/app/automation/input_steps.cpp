// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "input_steps.hpp"

#include <cstdint>
#include <utility>

namespace oa::app::automation {

namespace {

/// Returns the list of steps of an input file, or null where it has none.
const Json* steps_of(const Json& file) {
    const Json* steps = file.type() == JsonType::object ? file.find("steps") : nullptr;
    return steps != nullptr && steps->type() == JsonType::array ? steps : nullptr;
}

} // namespace

std::optional<Json> open_input_file(std::string_view text, std::string& problem) {
    JsonError error;
    auto file = parse_json(text, error);
    if (!file)
        problem = "The input file is not JSON: " + error.message + ".";
    else if (steps_of(*file) == nullptr)
        problem = "The input file has no list of steps.";
    else
        return file;
    return std::nullopt;
}

InputSteps read_input_steps(const Json& file) {
    InputSteps read;
    const Json* steps = steps_of(file);
    if (steps == nullptr) {
        read.problem = "The input file has no list of steps.";
        return read;
    }
    std::size_t last = 0;
    for (const Json& each : steps->elements()) {
        const std::string place = "Step " + std::to_string(read.steps.size() + 1);
        const Json* frame = each.type() == JsonType::object ? each.find("frame") : nullptr;
        const std::optional<int64_t> number = frame != nullptr ? frame->integer() : std::nullopt;
        if (!number || *number < 1 || static_cast<uint64_t>(*number) <= last)
            return {
                {}, place + " of the input file needs a frame from 1, after the step before it."
            };
        InputError wrong;
        auto events = decode_input_events(each.find("events"), wrong);
        if (!events)
            return {{}, place + " of the input file: " + wrong.message + "."};
        last = static_cast<std::size_t>(*number);
        read.steps.push_back({last, std::move(*events)});
    }
    return read;
}

} // namespace oa::app::automation
