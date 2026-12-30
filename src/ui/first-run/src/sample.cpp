// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture well's sample: the Library's Games page, drawn live from the
// player's own games in the language the player chose. No picture file is shipped.

#include "oa/ui/first_run/first_run.hpp"

#include "oa/formats/oamod/package_keys.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/library/text.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace oa::ui::first_run {
namespace {

/// Fills the sample the picture well draws: the player's own games, on the
/// Library's Games page, in the version that is running.
///
/// @param model the games, the version, the language and how the Library looks its words up
/// @return the Library, on the Games page
library::Library games_library(const Model& model) {
    const auto slot = static_cast<std::size_t>(model.sample_game);
    library::Inputs inputs;
    inputs.games = model.sample_games;
    // The game whose menu is behind the picture is there, whatever the host said.
    library::GameRow& played = inputs.games.rows.at(slot);
    played.installed = true;
    played.playing = true;
    library::Registry registry;
    registry.id = "coreprime";
    registry.name = "Core Prime";
    registry.title = "Core Prime";
    registry.built_in = true;
    registry.downloads_on = true;
    registry.on = true;
    inputs.registries.push_back(std::move(registry));

    inputs.engine = model.sample_engine;
    if (inputs.engine != formats::oamod::EngineVersion{})
        inputs.version_text = "v" + formats::oamod::engine_version_text(inputs.engine);
    inputs.language.name = model.sample_own;
    if (model.sample_english != model.sample_own)
        inputs.language.english = model.sample_english;

    library::Library library;
    library.text = model.sample_text;
    library::refresh(library, std::move(inputs));
    library::set_tab(library, library::Tab::games);
    return library;
}

} // namespace

std::string sample_words(const Model& model) {
    const library::Library sample = games_library(model);
    std::string words;
    const auto add = [&](std::string_view text) {
        words.append(text);
        words.push_back('\n');
    };
    add(library::tab_text(library::Tab::games, false, sample.text));
    add(library::tab_text(library::Tab::mods, false, sample.text));
    add(library::state_text(library::State::playing, sample.text));
    add(library::active_content(sample).name);
    add(sample.inputs.version_text);
    return words;
}

void draw_sample(
    const kit::Canvas& canvas, const kit::Rect& inset, const Model& model, kit::SizeClass size_class
) {
    if (canvas.fonts == nullptr || inset.width < 8 || inset.height < 8)
        return;
    library::Library library = games_library(model);
    kit::Frame sample_frame;
    sample_frame.size_class = size_class;
    sample_frame.area = {0, 0, inset.width, inset.height};
    sample_frame.scale_percent = 100;
    const kit::Point window = library::window_size(sample_frame);
    if (window.x <= 0 || window.y <= 0)
        return;
    kit::Frame laid_frame = sample_frame;
    laid_frame.area = {0, 0, window.x, window.y};
    library::ScreenState state;
    const kit::DisplayList laid =
        library::library_layout(library, state, laid_frame, *canvas.fonts, *canvas.tones);
    const kit::Rect drawn{0, 0, window.x, window.y};
    // The same scale on both axes. A well that is the Library's own size is
    // copied straight across, so its text is not squeezed over itself.
    int32_t place_w = inset.width;
    int32_t place_h = inset.height;
    if (window.x != inset.width || window.y != inset.height) {
        const int64_t fit_w = static_cast<int64_t>(inset.height) * window.x;
        const int64_t fit_h = static_cast<int64_t>(inset.width) * window.y;
        if (fit_h <= fit_w) {
            place_w = inset.width;
            place_h = static_cast<int32_t>(fit_h / std::max(window.x, int32_t{1}));
        } else {
            place_h = inset.height;
            place_w = static_cast<int32_t>(fit_w / std::max(window.y, int32_t{1}));
        }
        place_w = std::max(place_w, int32_t{1});
        place_h = std::max(place_h, int32_t{1});
    }
    const kit::Rect place{
        inset.x + (inset.width - place_w) / 2,
        inset.y + (inset.height - place_h) / 2,
        place_w,
        place_h,
    };
    kit::scale_blit(canvas, drawn, place, [&](const kit::Canvas& into) {
        library::draw_library(into, laid);
    });
}

} // namespace oa::ui::first_run
