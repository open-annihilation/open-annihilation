// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "text_report.hpp"

#include "oa/formats/json.hpp"
#include "oa/platform/text_font.hpp"

#include <iostream>
#include <mutex>
#include <set>
#include <string>
#include <string_view>

namespace oa::kingdoms::app {
namespace {

bool listing = false;

/// Writes a line of the report unless the run has written it before.
void tell(std::string line, std::string_view text) {
    static std::mutex guard;
    static std::set<std::string> told;
    oa::formats::json::append_json_string(line, text);
    const std::scoped_lock lock(guard);
    if (told.insert(line).second)
        std::cout << line << '\n';
}

void tell_line(std::string_view line) {
    tell("Text drawn: ", line);
}

void tell_boxed(const ui::text::modern::BoxedCaption& caption) {
    if (!caption.cut && caption.size == caption.nominal_size &&
        (caption.rows == 1 || caption.width <= caption.box_width))
        return;
    tell(
        "Text fitted: " + std::to_string(caption.width) + " wide in " +
            std::to_string(caption.box_width) + "x" + std::to_string(caption.box_height) +
            ", size " + std::to_string(caption.size) + " of " +
            std::to_string(caption.nominal_size) + ", " + std::to_string(caption.rows) + " rows, " +
            (caption.cut ? "cut " : "whole "),
        caption.text
    );
}

} // namespace

void list_drawn_texts() {
    listing = true;
    oa::platform::text_font::observe_lines(tell_line);
}

void (*boxed_text_report() noexcept)(const ui::text::modern::BoxedCaption& caption) {
    return listing ? tell_boxed : nullptr;
}

} // namespace oa::kingdoms::app
