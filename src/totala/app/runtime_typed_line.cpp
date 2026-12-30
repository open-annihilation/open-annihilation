// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lines a player types over a match or in the save dialog (typed_line.hpp):
// the keys that edit them, typing and pasting.
#include "typed_line.hpp"

#include "oa/app/runtime.hpp"
#include "oa/ui/hud/chat_panel.hpp"
#include "oa/ui/oa_layer/key_services.hpp"

#include <algorithm>
#include <limits>
#include <tuple>
#include <utility>

namespace oa::app {
namespace {

/// Bytes a whiteboard marker's game text holds.
constexpr std::size_t kMarkerTextLimit = 64;

} // namespace

std::string_view typed_line_before(std::string_view text, std::size_t after) noexcept {
    return text.substr(0, text.size() - std::min(after, text.size()));
}

std::optional<oa::ui::kit::Key> typed_line_key(SDL_Keycode key) noexcept {
    using oa::ui::kit::Key;
    switch (key) {
    case SDLK_BACKSPACE:
        return Key::backspace;
    case SDLK_DELETE:
        return Key::delete_forward;
    case SDLK_LEFT:
        return Key::left;
    case SDLK_RIGHT:
        return Key::right;
    case SDLK_HOME:
        return Key::home;
    case SDLK_END:
        return Key::end;
    default:
        return std::nullopt;
    }
}

void edit_typed_line(std::string& text, std::size_t& after, oa::ui::kit::Key key) {
    oa::ui::kit::TextField line{text, typed_line_before(text, after).size()};
    std::ignore = oa::ui::kit::edit_text(line, key);
    after = line.text.size() - line.caret;
    text = std::move(line.text);
}

oa::present::TypedLimits game_text_limits(std::size_t bytes, bool utf8) noexcept {
    if (utf8)
        return {bytes, 0};
    return {std::numeric_limits<std::size_t>::max(), bytes};
}

std::optional<std::string> Runtime::pasted_line(uint32_t key, uint16_t sdl_mods) const {
    if (screen_action_for_key(key, sdl_mods) != "ui.screen-paste")
        return std::nullopt;
    return oa::ui::oa_layer::clipboard_line();
}

bool Runtime::typing_match_line() const {
    return whiteboard_input_.editing || chat_composing_;
}

void Runtime::type_match_line(std::string_view text) {
    using oa::present::TypedCharacters;
    if (whiteboard_input_.editing) {
        std::ignore = oa::present::take_typed_text(
            whiteboard_input_.edit_text,
            whiteboard_input_.edit_after,
            text,
            TypedCharacters::text,
            game_text_limits(kMarkerTextLimit, game_text_utf8())
        );
        return;
    }
    // The line holds what submit_chat_line sends whole.
    std::ignore = oa::present::take_typed_text(
        chat_buffer_,
        chat_after_caret_,
        text,
        TypedCharacters::text,
        game_text_limits(oa::ui::hud::typed_text_bytes - 1, game_text_utf8())
    );
    chat_composition_.clear();
}

bool Runtime::edit_match_line(const SDL_KeyboardEvent& key) {
    if (const auto edit = typed_line_key(key.key)) {
        if (whiteboard_input_.editing)
            edit_typed_line(whiteboard_input_.edit_text, whiteboard_input_.edit_after, *edit);
        else
            edit_typed_line(chat_buffer_, chat_after_caret_, *edit);
        return true;
    }
    if (const auto line = pasted_line(key.key, key.mod)) {
        type_match_line(*line);
        return true;
    }
    return false;
}

} // namespace oa::app
