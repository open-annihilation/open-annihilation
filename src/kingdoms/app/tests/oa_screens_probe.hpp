// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Works Open Annihilation's screens over a run of Kingdoms by the names of
// their controls: turns the wheel until one is in view, and clicks it. The
// events are those the run's own input gives them.
#pragma once

#include "input_events.hpp"
#include "runtime_game_surface.hpp"

#include "oa/app/shell/automation_control.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/oa_layer.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace oa::kingdoms::app {

/// Presses the controls of the top screen.
struct OaScreensProbe {
    using Kind = MenuEvent::Kind;

    OaScreens& screens;
    /// Told of each click and turn of the wheel, in the window's pixels. A
    /// test that plays them again into the running game sets it.
    std::function<void(int32_t x, int32_t y, int32_t notches)> record{};

    /// Returns the layer that hosts the open screens.
    ///
    /// @return the run's layer
    [[nodiscard]] oa::ui::oa_layer::OaLayer& layer() const { return *screens.layer_; }

    /// Returns what the top screen shows.
    ///
    /// @return its display list; empty while none is open
    [[nodiscard]] oa::ui::kit::DisplayList list() const {
        const auto* top = screens.layer_->top();
        return top != nullptr ? top->display_list() : oa::ui::kit::DisplayList{};
    }

    /// Returns where the top screen stands.
    ///
    /// @return its place; empty while none is open
    [[nodiscard]] oa::ui::oa_layer::LayerPlacement place() const {
        const auto* top = screens.layer_->top();
        return top != nullptr ? screens.layer_->placement_of(top->name())
                              : oa::ui::oa_layer::LayerPlacement{};
    }

    /// Returns the words of the main menu's Library button, which count the
    /// packages.
    ///
    /// @return the words; empty while the button does not show
    [[nodiscard]] std::string library_words() const {
        std::vector<oa::app::AutomationControl> controls;
        screens.layer_->automation_controls(controls);
        for (const auto& one : controls)
            if (one.name == "oa.button")
                return one.text;
        return {};
    }

    /// Finds a control, in view or scrolled out of it.
    ///
    /// @param name the control's name
    /// @return the control; empty when the screen has none
    [[nodiscard]] std::optional<oa::ui::kit::Control> control(std::string_view name) const {
        for (const auto& one : list().controls)
            if (one.name == name)
                return one;
        return std::nullopt;
    }

    /// Tells whether the screen shows some words.
    ///
    /// @param words the words
    /// @return true when an item or a control holds them
    [[nodiscard]] bool shows(std::string_view words) const {
        const auto holds = [&](const std::string& text) {
            return text.find(words) != std::string::npos;
        };
        const auto drawn = list();
        return std::ranges::any_of(
                   drawn.items,
                   [&](const auto& item) {
                       const auto* row = std::get_if<oa::ui::kit::RowFrame>(&item.look);
                       return holds(item.text) || std::ranges::any_of(item.lines, holds) ||
                              (row != nullptr && std::ranges::any_of(row->hint_texts, holds));
                   }
               ) ||
               std::ranges::any_of(drawn.controls, [&](const auto& one) {
                   return holds(one.text) || holds(one.label) || holds(one.description);
               });
    }

    /// Returns where a point of the top screen shows.
    ///
    /// @param at the point, in the screen's own points
    /// @return the point in the window's pixels
    [[nodiscard]] oa::ui::kit::Point shown_at(oa::ui::kit::Point at) const {
        const auto placed = place();
        if (placed.points_width <= 0)
            return at;
        return {
            placed.shown.x + at.x * placed.shown.width / placed.points_width,
            placed.shown.y + at.y * placed.shown.width / placed.points_width
        };
    }

    /// Gives an event to the screens as the run does: the open screen first,
    /// then the menu's buttons.
    ///
    /// @param event the event
    /// @return true when one of them took it
    bool send(MenuEvent event) const {
        event.window_x = event.x;
        event.window_y = event.y;
        if (screens.take_first(event))
            return true;
        return event.kind == Kind::move ? screens.hover(event) : screens.take(event);
    }

    /// Presses and lets go a key.
    ///
    /// @param code the key's SDL code
    /// @param shift Shift is held
    /// @return true when the screens took it
    bool key(int32_t code, bool shift = false) const {
        MenuEvent event{Kind::key, 0, 0, code};
        event.shift = shift;
        const bool taken = send(event);
        event.kind = Kind::key_up;
        (void)send(event);
        return taken;
    }

    /// Presses a gamepad's button.
    ///
    /// @param button the button
    /// @return true when the screens took it
    bool pad(oa::app::automation::PadButton button) const {
        return send({Kind::pad, 0, 0, static_cast<int32_t>(button)});
    }

    /// Clicks a point of the window.
    ///
    /// @param x its column
    /// @param y its row
    void click(int32_t x, int32_t y) const {
        if (record)
            record(x, y, 0);
        (void)send({Kind::move, x, y});
        (void)send({Kind::press, x, y});
        (void)send({Kind::release, x, y});
    }

    /// Scrolls a control into view.
    ///
    /// @param name the control's name
    /// @return the control where it now lies; empty when the screen has none
    std::optional<oa::ui::kit::Control> reveal(std::string_view name) const {
        auto found = control(name);
        for (int turn = 0; found && turn < 200; ++turn) {
            const auto& rect = found->rect;
            const auto& clip = found->clip;
            // A row's button has the whole row's place, and shows as the button.
            const bool scrolls = clip.height > 0 && rect.height <= clip.height;
            const bool above = scrolls && rect.y < clip.y;
            const bool below = scrolls && rect.y + rect.height > clip.y + clip.height;
            if (!above && !below)
                break;
            const auto at = shown_at({clip.x + clip.width / 2, clip.y + clip.height / 2});
            const int notches = above ? 1 : -1;
            if (record)
                record(at.x, at.y, notches);
            MenuEvent wheel{Kind::wheel, at.x, at.y};
            wheel.notches = static_cast<float>(notches);
            (void)send(wheel);
            const auto next = control(name);
            if (!next || next->rect.y == rect.y)
                break;
            found = next;
        }
        return found;
    }

    /// Scrolls to a control and clicks it. A switch is clicked on the side it
    /// is not on, and anything else in the middle of the part that shows.
    ///
    /// @param name the control's name
    /// @param part which of a row's equal buttons, from the left
    /// @param parts how many buttons the control holds
    /// @return true when the screen has the control
    bool press(std::string_view name, int part = 0, int parts = 1) const {
        const auto found = reveal(name);
        if (!found || found->rect.width <= 0) {
            std::fprintf(stderr, "Missing control %s\n", std::string(name).c_str());
            OA_CHECK(false);
            return false;
        }
        const auto& rect = found->rect;
        const auto& clip = found->clip;
        int left = rect.x;
        int right = rect.x + rect.width;
        int top = rect.y;
        int bottom = rect.y + rect.height;
        if (clip.width > 0) {
            left = std::max(left, clip.x);
            right = std::min(right, clip.x + clip.width);
            top = std::max(top, clip.y);
            bottom = std::min(bottom, clip.y + clip.height);
        }
        const bool toggle = found->kind == oa::ui::kit::ControlKind::toggle;
        const int x = left + (toggle ? (right - left) * (found->checked ? 1 : 3) / 4
                                     : (right - left) * (2 * part + 1) / (2 * parts));
        const auto at = shown_at({x, (top + bottom) / 2});
        click(at.x, at.y);
        return true;
    }

    /// Takes one of a row's choices, from its drop-down or along its buttons.
    ///
    /// @param row the row's name
    /// @param item the choice's own word
    /// @return true when the row has the choice
    bool choose(std::string_view row, std::string_view item) const {
        // A click moves the keyboard's focus once a key has shown it.
        (void)key(menu_keys::tab);
        if (!press(row))
            return false;
        const std::string name = std::string(row) + "." + std::string(item);
        const auto opened = list();
        if (std::ranges::any_of(opened.controls, [](const auto& one) {
                return one.kind == oa::ui::kit::ControlKind::list_item;
            })) {
            // A long list shows a few items at a time, and Down brings the rest.
            for (int step = 0; step < 100 && !control(name); ++step)
                if (!key(menu_keys::down))
                    break;
            return press(name);
        }
        const auto strip = control(row).value_or(oa::ui::kit::Control{});
        // A drop-down's press opens its list. A strip of buttons has none.
        OA_CHECK(strip.kind != oa::ui::kit::ControlKind::choice);
        const auto place = std::ranges::find(strip.parts, item);
        if (place == strip.parts.end()) {
            std::fprintf(stderr, "Missing choice %s\n", name.c_str());
            for (const auto& part : strip.parts)
                std::fprintf(stderr, "  %s\n", part.c_str());
            OA_CHECK(false);
            return false;
        }
        for (std::size_t step = 0; step < strip.parts.size(); ++step)
            (void)key(menu_keys::left);
        for (auto step = strip.parts.begin(); step != place; ++step)
            (void)key(menu_keys::right);
        return true;
    }
};

} // namespace oa::kingdoms::app
