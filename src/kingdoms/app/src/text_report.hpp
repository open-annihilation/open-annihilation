// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The list of texts a run draws, for those who write a language pack: what a
// screen shows that the pack does not hold, and which wording is too long.
#pragma once

#include "oa/kingdoms/ui/text/modern_text.hpp"

namespace oa::kingdoms::app {

/// Writes every text the modern fonts draw to the output from now on, each once.
///
/// A line drawn is `Text drawn:` and the text as a JSON string. A caption that is
/// drawn smaller than asked, in more rows or with an end missing is also told as
/// `Text fitted:` with its width, its box and what became of it. The installed
/// fonts draw a text only where no letter needs the modern ones, so with a pack
/// that needs those fonts nothing with a letter in it is left out.
void list_drawn_texts();

/// Returns what list_drawn_texts tells of captions in boxes.
/// @return the report for the game's text hooks; null while no texts are listed
[[nodiscard]] void (*boxed_text_report() noexcept)(const ui::text::modern::BoxedCaption& caption);

} // namespace oa::kingdoms::app
