// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bundled fonts in place of a game's own (stand_in_text.hpp).
#include "oa/ui/engine_settings/stand_in_text.hpp"

#include "oa/present/game_text/text_style.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

namespace oa::ui::engine_settings {

namespace {

namespace text_font = oa::platform::text_font;

/// The most drawn lines the dialog's text hooks keep before they start again.
constexpr std::size_t kept_lines = 512;
/// The size the dialog's text is drawn at, as the Language setting's sizes go: the
/// modern fonts at the game fonts' own size stand wider than the game's fonts the dialog is
/// laid out for, so they are drawn at the setting's default size.
constexpr int32_t dialog_text_size = oa::present::default_text_size;

/// The pixel size and weight each face of the game's fonts is drawn in at a scale of 1 and
/// the game fonts' size, as the game's own text in the modern fonts is.
struct FaceSize {
    int32_t pixel_size{};       ///< pixels per em
    text_font::Weight weight{}; ///< the weight
};

constexpr FaceSize message_face{14, text_font::Weight::bold};
constexpr FaceSize status_face{11, text_font::Weight::bold};
constexpr FaceSize label_face{11, text_font::Weight::regular};

/// Draws a line in the stack as a game text mask; null when it cannot.
///
/// @param stack the fonts
/// @param text UTF-8 text
/// @param style the style
/// @return the mask
std::shared_ptr<const oa::present::TextMask>
draw_mask(text_font::FontStack& stack, std::string_view text, const text_font::Style& style) {
    const auto drawn = stack.draw(text, style);
    const auto placements = stack.layout(text, style);
    const auto characters = text_font::decode_utf8(text);
    if (!drawn || !placements || !characters)
        return nullptr;
    auto mask = std::make_shared<oa::present::TextMask>();
    mask->width = drawn->width;
    mask->height = drawn->height;
    mask->baseline = drawn->baseline;
    mask->origin = drawn->origin;
    mask->advance = drawn->advance;
    mask->alpha = drawn->alpha;
    // The placements are the visible characters'; the others leave the pen.
    std::size_t placed = 0;
    int32_t pen = 0;
    for (const char32_t character : *characters) {
        if (!text_font::is_invisible(character) && placed < placements->size()) {
            const auto& placement = (*placements)[placed++];
            pen = placement.pen + placement.advance;
        }
        mask->character_ends.push_back(pen);
    }
    return mask;
}

} // namespace

StandInText::StandInText(text_font::FontStack* fonts)
    : previous_(oa::present::game_text_hooks()), fonts_(fonts) {
    oa::present::GameTextHooks hooks{};
    hooks.context = this;
    // Modern fonts on, plain letters: the dialog's panel needs no outline or shadow.
    hooks.settings = [](void*) {
        oa::present::TextSettings settings;
        settings.style.modern_fonts = true;
        settings.style.outline = false;
        settings.style.shadow = false;
        settings.style.background = false;
        settings.style.size = oa::present::game_font_text_size;
        settings.utf8 = true;
        return settings;
    };
    hooks.draw = [](void* context,
                    std::string_view line,
                    oa::present::TextFace face,
                    int32_t scale,
                    int32_t size) -> std::shared_ptr<const oa::present::TextMask> {
        auto& owner = *static_cast<StandInText*>(context);
        if (owner.fonts_ == nullptr || line.empty() || line.size() > text_font::max_text_bytes)
            return nullptr;
        const FaceSize face_size = face == oa::present::TextFace::message  ? message_face
                                   : face == oa::present::TextFace::status ? status_face
                                                                           : label_face;
        text_font::Style style;
        style.pixel_size = std::clamp(
            oa::present::face_pixel_size(
                face_size.pixel_size,
                scale,
                size * dialog_text_size / oa::present::game_font_text_size
            ),
            1,
            text_font::max_pixel_size
        );
        style.weight = face_size.weight;
        style.rendering = text_font::Rendering::mono;
        std::string key;
        key.push_back(static_cast<char>(face));
        key += std::to_string(style.pixel_size);
        key.push_back('\0');
        key.append(line);
        if (const auto found = owner.lines_.find(key); found != owner.lines_.end())
            return found->second;
        auto mask = draw_mask(*owner.fonts_, line, style);
        if (owner.lines_.size() >= kept_lines)
            owner.lines_.clear();
        owner.lines_.emplace(std::move(key), mask);
        return mask;
    };
    // The dialog draws on a surface of red, green and blue: no palette.
    hooks.palette = [](void*) { return std::span<const uint8_t>{}; };
    oa::present::set_game_text_hooks(hooks);
}

StandInText::~StandInText() {
    oa::present::set_game_text_hooks(previous_);
}

} // namespace oa::ui::engine_settings
