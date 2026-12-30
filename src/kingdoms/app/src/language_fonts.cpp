// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "language_fonts.hpp"

#include "oa/present/picture_captions/caption_pictures.hpp"

#include <memory>
#include <utility>

namespace oa::kingdoms::app {
namespace {

namespace text_font = oa::platform::text_font;

/// The faces in effect, and the stack the game's own texts are drawn from.
struct Fonts {
    oa::app::LanguageFonts shown{};
    ui::text::modern::Language writing{};
    uint64_t generation{1};
    bool opened{};
    std::unique_ptr<text_font::FontStack> stack{};
    std::optional<uint64_t> held{};
    oa::data::languages::PictureCaptions pictures{};
    uint64_t pictures_generation{1};
    oa::present::CaptionFonts caption_fonts{};
};

Fonts& fonts() {
    static Fonts state;
    return state;
}

} // namespace

void show_language_fonts(oa::app::LanguageFonts shown, const ui::text::modern::Language& writing) {
    auto& state = fonts();
    state.writing = writing;
    if (oa::app::same_fonts(shown, state.shown))
        return;
    state.shown = std::move(shown);
    ++state.generation;
}

const ui::text::modern::Language& shown_writing() noexcept {
    return fonts().writing;
}

text_font::FontStack* language_fonts() {
    auto& state = fonts();
    if (!state.opened) {
        state.opened = true;
        state.stack = text_font::FontStack::open(text_font::bundled_font_directory());
    }
    if (follow_language_fonts(state.stack.get(), state.held) && state.stack &&
        !state.shown.warmup.empty()) {
        // The pack's commonest characters are ready before its first screen.
        text_font::Style style;
        style.pixel_size = text_font::label_pixel_size;
        style.rendering = text_font::Rendering::antialiased;
        style.least_cjk_pixel_size = state.writing.least_ideograph_size;
        static_cast<void>(state.stack->layout(state.shown.warmup, style));
    }
    return state.stack.get();
}

bool follow_language_fonts(text_font::FontStack* stack, std::optional<uint64_t>& generation) {
    const auto& state = fonts();
    if (generation == state.generation)
        return false;
    generation = state.generation;
    if (stack != nullptr)
        oa::app::put_language_fonts(*stack, state.shown);
    return true;
}

void show_language_pictures(oa::data::languages::PictureCaptions captions) {
    auto& state = fonts();
    if (captions.all().empty() && state.pictures.all().empty())
        return;
    state.pictures = std::move(captions);
    ++state.pictures_generation;
}

uint64_t language_pictures_generation() noexcept {
    return fonts().pictures_generation;
}

void caption_language_pictures(
    std::string_view file, oa::formats::gaf::Archive& archive, std::span<const uint8_t> colours
) {
    auto& state = fonts();
    if (state.pictures.all().empty())
        return;
    oa::present::caption_sequences(
        file,
        archive,
        0,
        colours,
        [&state](const std::string& name) { return state.pictures.find(name); },
        [&state] {
            return state.caption_fonts.open(follow_language_fonts) ? state.caption_fonts.pen()
                                                                   : oa::present::CaptionDraw{};
        }
    );
}

} // namespace oa::kingdoms::app
