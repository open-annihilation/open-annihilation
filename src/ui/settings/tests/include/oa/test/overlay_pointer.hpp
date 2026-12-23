// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Works the Settings dialog of the game switch's overlay by the names of its
// controls: turns the wheel until one is in view, and clicks it. A shell for
// the dialog keeps what it accepts in a profile.
#pragma once

#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/settings/profile.hpp"
#include "oa/ui/settings/settings.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace oa::test {

/// A shell for Kingdoms that stores what Settings accepts in a profile, as the
/// game's own does.
///
/// @param profile the profile's file, which outlives the shell
/// @return the shell's table
[[nodiscard]] inline oa::ui::game_switch::SwitchHooks
storing_shell(const std::filesystem::path& profile) {
    oa::ui::game_switch::SwitchHooks hooks;
    hooks.request.playing = oa::ui::game_switch::GameShown::kingdoms;
    hooks.request.profile = &profile;
    hooks.context = const_cast<std::filesystem::path*>(&profile);
    hooks.accept_settings =
        [](void* context, const oa::ui::engine_settings::EngineSettings& chosen, bool restored) {
            const auto& file = *static_cast<const std::filesystem::path*>(context);
            auto stored =
                oa::ui::settings::read_kingdoms_settings(oa::platform::preferences::load(file), {});
            (void)oa::ui::settings::accept_kingdoms_settings(file, stored, chosen, restored, {});
        };
    return hooks;
}

/// The control with a name, in view or scrolled out of it.
///
/// @param overlay the overlay
/// @param name the control's name
/// @return the control; empty when the dialog has none
[[nodiscard]] inline std::optional<oa::ui::kit::Control>
overlay_control(const oa::ui::settings::Overlay& overlay, std::string_view name) {
    for (const auto& control : overlay.controls().controls)
        if (control.name == name)
            return control;
    return std::nullopt;
}

/// Presses the Settings dialog's controls.
struct OverlayPointer {
    oa::ui::settings::Overlay& overlay;
    /// Told of each click and turn of the wheel, in window pixels. A test that
    /// plays them again into the running game sets it.
    std::function<void(int x, int y, int notches)> record{};
    /// The scale the dialogs are drawn at, as a percentage.
    int32_t scale_percent{100};

    /// Where a point of the open dialog shows.
    ///
    /// @param x the point's column, in the dialog's own points
    /// @param y its row there
    /// @return the point the overlay's pointer methods take
    [[nodiscard]] oa::ui::kit::Point shown_at(int x, int y) const {
        const auto& place = overlay.place();
        return {place.x + x * scale_percent / 100, place.y + y * scale_percent / 100};
    }

    /// Clicks a point the overlay's pointer methods take.
    void click(int x, int y) const {
        if (record)
            record(x, y, 0);
        (void)overlay.touch(x, y);
        (void)overlay.release(x, y);
    }

    /// Scrolls a control into view.
    ///
    /// @param name the control's name
    /// @return the control where it now lies; empty when the dialog has none
    std::optional<oa::ui::kit::Control> reveal(std::string_view name) const {
        auto control = overlay_control(overlay, name);
        for (int turn = 0; control && turn < 200; ++turn) {
            const auto& rect = control->rect;
            const auto& clip = control->clip;
            const bool above = clip.height > 0 && rect.y < clip.y;
            const bool below = clip.height > 0 && rect.y + rect.height > clip.y + clip.height;
            if (!above && !below)
                break;
            const auto [x, y] = shown_at(clip.x + clip.width / 2, clip.y + clip.height / 2);
            const int notches = above ? 1 : -1;
            if (record)
                record(x, y, notches);
            (void)overlay.wheel(x, y, static_cast<float>(notches));
            const auto next = overlay_control(overlay, name);
            if (!next || next->rect.y == rect.y)
                break;
            control = next;
        }
        return control;
    }

    /// Scrolls to a control and clicks it. A switch is clicked on the side it
    /// is not on, and anything else in the middle of the part that shows.
    ///
    /// @param name the control's name
    /// @param part which of a row's equal buttons, from the left
    /// @param parts how many buttons the control holds
    /// @return true when the dialog has the control
    bool press(std::string_view name, int part = 0, int parts = 1) const {
        const auto control = reveal(name);
        if (!control || control->rect.width <= 0) {
            std::fprintf(stderr, "Missing control %s\n", std::string(name).c_str());
            OA_CHECK(false);
            return false;
        }
        const auto& rect = control->rect;
        const auto& clip = control->clip;
        int left = rect.x;
        int right = rect.x + rect.width;
        if (clip.width > 0) {
            left = std::max(left, clip.x);
            right = std::min(right, clip.x + clip.width);
        }
        const bool toggle = control->kind == oa::ui::kit::ControlKind::toggle;
        const int x = left + (toggle ? (right - left) * (control->checked ? 1 : 3) / 4
                                     : (right - left) * (2 * part + 1) / (2 * parts));
        const auto at = shown_at(x, rect.y + rect.height / 2);
        click(at.x, at.y);
        return true;
    }

    /// Takes one of a row's choices, from its drop-down or along its buttons.
    ///
    /// @param row the row's name
    /// @param item the choice's own word
    /// @return true when the row has the choice
    bool choose(std::string_view row, std::string_view item) const {
        using oa::ui::settings::Key;
        // A click moves the keyboard's focus once a key has shown it.
        (void)overlay.key(Key::tab);
        if (!press(row))
            return false;
        const std::string name = std::string(row) + "." + std::string(item);
        const bool listed = std::ranges::any_of(overlay.controls().controls, [](const auto& one) {
            return one.kind == oa::ui::kit::ControlKind::list_item;
        });
        if (listed) {
            // A long list shows a few items at a time, and Down brings the rest.
            for (int step = 0; step < 100 && !overlay_control(overlay, name); ++step)
                if (!overlay.key(Key::down))
                    break;
            return press(name);
        }
        const auto control = overlay_control(overlay, row).value_or(oa::ui::kit::Control{});
        // A drop-down's press opens its list. A strip of buttons has none.
        OA_CHECK(control.kind != oa::ui::kit::ControlKind::choice);
        const auto& parts = control.parts;
        const auto place = std::ranges::find(parts, item);
        if (place == parts.end()) {
            std::fprintf(stderr, "Missing choice %s\n", name.c_str());
            for (const auto& part : parts)
                std::fprintf(stderr, "  %s\n", part.c_str());
            OA_CHECK(false);
            return false;
        }
        for (std::size_t step = 0; step < parts.size(); ++step)
            (void)overlay.key(Key::left);
        for (auto step = parts.begin(); step != place; ++step)
            (void)overlay.key(Key::right);
        return true;
    }
};

} // namespace oa::test
