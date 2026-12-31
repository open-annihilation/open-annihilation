// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.whiteboard in a running match: drawing, moving, writing and erasing
// marks while the draw action is held, the jump action to the newest
// received marker, drawing the marks, and the batches network play carries.

#include "oa/app/runtime.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/present/game_text.hpp"
#include "oa/sim/messages.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "oa/ui/hud/whiteboard.hpp"
#include "typed_line.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

namespace hud = oa::ui::hud;
namespace keys = oa::ui::key_bindings;

/// The rows a marker's text line takes where the game's label font has not
/// loaded.
constexpr int32_t kMarkerTextFallbackRows = 12;

} // namespace

bool Runtime::whiteboard_on() const {
    return match_ && ui_rules().whiteboard.enabled && !megamap_open_ && !local_player_watches();
}

std::array<int32_t, 2> Runtime::battlefield_map_point(float x, float y) const {
    const auto width = std::max(1, match_layout_.battlefield_width());
    const auto height = std::max(1, match_layout_.battlefield_height());
    // A view drawn between map pixels shows each map pixel that far before
    // the camera's, and the card's shift moves the picture on (view_shift);
    // with neither, adding zero leaves the quotient as it was.
    const auto offset = view_offset();
    const auto shift = view_shift();
    const auto shake = view_shake();
    const auto map_x =
        match_camera_x_ + shake[0] +
        static_cast<int32_t>(
            (x - static_cast<float>(match_layout_.left) - static_cast<float>(shift[0])) *
                static_cast<float>(visible_map_width()) / static_cast<float>(width) +
            static_cast<float>(offset.x)
        );
    const auto map_y =
        match_camera_z_ + shake[1] +
        static_cast<int32_t>(
            (y - static_cast<float>(match_layout_.top) - static_cast<float>(shift[1])) *
                static_cast<float>(visible_map_height()) / static_cast<float>(height) +
            static_cast<float>(offset.y)
        );
    return {map_x, map_y};
}

bool Runtime::whiteboard_pointer(const SDL_Event& event, float x, float y) {
    auto& input = whiteboard_input_;
    const bool busy = hud::whiteboard_busy(input);
    if (!whiteboard_on() || (!busy && !action_held("whiteboard.draw")))
        return false;
    // A stroke starts in the overlays' area (the battlefield, or with the
    // touch controls on, the part of it they leave clear), not on a touch
    // control or a placed part of the HUD; one under way goes on anywhere.
    const auto area = overlay_area();
    const bool in_area = x >= static_cast<float>(area.x) && y >= static_cast<float>(area.y) &&
                         x < static_cast<float>(area.x + area.width) &&
                         y < static_cast<float>(area.y + area.height) && !placed_hud_covers(x, y);
    if (!busy && event.type != SDL_EVENT_MOUSE_MOTION && !in_area)
        return false;
    const auto point = battlefield_map_point(x, y);
    const auto color = hud::stock_dot_color(match_->state(), match_local_player_);
    const auto button_of = [&](uint8_t button, bool doubled) {
        const auto is = [&](std::string_view action, keys::Gesture gesture) {
            return action_button_matches(action, button, gesture);
        };
        return hud::WhiteboardButton{
            .line = is("whiteboard.line", keys::Gesture::press),
            .move = is("whiteboard.move", keys::Gesture::press),
            .wipe = is("whiteboard.wipe", keys::Gesture::press),
            .dot = is("whiteboard.dot", keys::Gesture::press),
            .text = doubled && is("whiteboard.text", keys::Gesture::double_press),
            .erase = doubled && is("whiteboard.erase", keys::Gesture::double_press),
        };
    };
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        hud::whiteboard_follow(whiteboard_, input, point[0], point[1], color);
        return busy || action_held("whiteboard.draw");
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        const bool doubled = event.button.clicks >= 2 && event.button.clicks % 2 == 0;
        const auto button = button_of(event.button.button, doubled);
        const bool taken = hud::whiteboard_press(whiteboard_, input, button, point[0], point[1]);
        if (!button.text)
            return taken;
        // The marker's game text is edited as the characters it holds.
        input.edit_text = oa::present::decode_game_text(input.edit_text, game_text_utf8());
        // The marker's text box: from the dot's corner, a line of the label
        // font tall with the dot, across the rest of the overlays' area.
        const oa::formats::fnt::Font* font = match_label_font();
        const int32_t text_rows = font != nullptr
                                      ? static_cast<int32_t>(oa::formats::fnt::line_height(*font))
                                      : kMarkerTextFallbackRows;
        const int32_t half = hud::kWhiteboardDotSide / 2;
        const auto box_left = static_cast<int32_t>(x) - half;
        const auto box_top = static_cast<int32_t>(y) - half;
        start_text_input(
            oa::ui::display_layout::Rect{
                box_left,
                box_top,
                std::max(area.x + area.width - box_left, hud::kWhiteboardDotSide),
                text_rows + hud::kWhiteboardDotSide,
            }
        );
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return hud::whiteboard_release(
            whiteboard_, input, button_of(event.button.button, false), point[0], point[1], color
        );
    default:
        return false;
    }
}

bool Runtime::take_whiteboard_chord(const SDL_KeyboardEvent& key) {
    if (!match_ || !ui_rules().whiteboard.enabled)
        return false;
    auto& input = whiteboard_input_;
    if (input.editing) {
        if (key.key == SDLK_RETURN || key.key == SDLK_ESCAPE) {
            stop_text_input();
            // The typed text is placed, and sent, as game text.
            hud::whiteboard_close_editor(
                whiteboard_,
                input,
                typed_game_text(input.edit_text),
                hud::stock_dot_color(match_->state(), match_local_player_)
            );
            return true;
        }
        return true;
    }
    if (!whiteboard_on() || key.repeat)
        return false;
    // The jump chord goes to the newest marker another player placed.
    if (action_key_matches("whiteboard.jump", key)) {
        if (whiteboard_.received_marker)
            set_camera_position(
                whiteboard_.received_x - visible_map_width() / 2,
                whiteboard_.received_y - visible_map_height() / 2,
                0
            );
        return true;
    }
    return action_key_matches("whiteboard.draw", key);
}

void Runtime::draw_whiteboard(const oa::present::world_renderer::BattlefieldViewport& viewport) {
    if (!match_ || !ui_rules().whiteboard.enabled || megamap_open_)
        return;
    // The marks go where the frame draws their map points: on the world
    // layer, from the battlefield's corner, and as far before it as a view
    // drawn between map pixels lies.
    const auto screen = [&](int32_t x, int32_t y) {
        return project_match_point(
            viewport, {static_cast<uint32_t>(x) << 16, 0, static_cast<uint32_t>(y) << 16}
        );
    };
    const int32_t left = viewport.source_x - hud::kWhiteboardMargin;
    const int32_t top = viewport.source_y - hud::kWhiteboardMargin;
    const int32_t right = viewport.source_x + visible_map_width() + hud::kWhiteboardMargin;
    const int32_t bottom = viewport.source_y + visible_map_height() + hud::kWhiteboardMargin;
    const auto inside = [&](int32_t x, int32_t y) {
        return x >= left && x < right && y >= top && y < bottom;
    };
    for (const auto& line : whiteboard_.lines) {
        if (!inside(line.x1, line.y1) && !inside(line.x2, line.y2))
            continue;
        const auto from = screen(line.x1, line.y1);
        const auto to = screen(line.x2, line.y2);
        hud::whiteboard_line_pixels(from.x, from.y, to.x, to.y, [&](int32_t x, int32_t y) {
            fill_hud_rect(x, y, 1, 1, hud::drawn_dot_color(line.color));
        });
    }
    const auto& input = whiteboard_input_;
    // The text being typed, the input method's composition and then the
    // cursor, an underscore, at its caret.
    const auto edited_text = [&] {
        const auto before = typed_line_before(input.edit_text, input.edit_after);
        return typed_game_text(std::string(before) + text_composition_) + '_' +
               typed_game_text(std::string_view(input.edit_text).substr(before.size()));
    };
    for (const auto& marker : whiteboard_.markers) {
        if (!inside(marker.x, marker.y))
            continue;
        const auto at = screen(marker.x, marker.y);
        const int32_t half = hud::kWhiteboardDotSide / 2;
        fill_hud_rect(
            at.x - half,
            at.y - half,
            hud::kWhiteboardDotSide,
            hud::kWhiteboardDotSide,
            hud::drawn_dot_color(marker.color)
        );
        const bool edited = input.editing && input.editing_marker && input.edit_x == marker.x &&
                            input.edit_y == marker.y;
        const auto text = edited ? edited_text() : marker.text;
        if (!text.empty())
            draw_match_label(
                at.x + half + 2, at.y - half, text, hud::drawn_dot_color(marker.color)
            );
    }
    if (input.editing && !input.editing_marker) {
        const auto at = screen(input.edit_x, input.edit_y);
        draw_match_label(
            at.x,
            at.y,
            edited_text(),
            hud::drawn_dot_color(hud::stock_dot_color(match_->state(), match_local_player_))
        );
    }
}

hud::Whiteboard& Runtime::match_whiteboard() {
    return whiteboard_;
}

std::vector<uint8_t> Runtime::take_whiteboard_batch() {
    return hud::whiteboard_take_batch(whiteboard_);
}

void Runtime::receive_whiteboard_batch(std::span<const uint8_t> batch, uint8_t sender) {
    if (ui_rules().player_mute.enabled && sender < player_mutes_.size() &&
        (player_mutes_[sender] & player_mutes::mute_drawings) != 0)
        return;
    if (!match_ || !ui_rules().whiteboard.enabled)
        return;
    hud::WhiteboardEcho echo{};
    echo.user = this;
    echo.marker = [](void* user, uint8_t color, const char* text) {
        auto& self = *static_cast<Runtime*>(user);
        const auto line = hud::whiteboard_echo_line(self.match_->state(), color, text);
        if (!line.empty())
            self.post_match_message(line, oa::sim::messages::kind_player_chat);
    };
    std::ignore = hud::whiteboard_apply_batch(whiteboard_, batch, echo);
}

} // namespace oa::app
