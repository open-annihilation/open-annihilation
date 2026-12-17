// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop presses shared by the installed room and its dialogs.
#pragma once

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_skirmish {

/// Moves the pointer, presses, optionally drags a slider, and releases it.
/// @param[in,out] setup current room or dialog
/// @param expected_sender expected child name, empty for no activation
/// @param x press column
/// @param y press row
/// @param drag_y row to drag to, or -1 to keep the press row
/// @param drag_x column to drag to, or -1 to keep the press column
/// @return action delivered by the activated control
inline Outcome press_at(
    Setup& setup,
    std::string_view expected_sender,
    int32_t x,
    int32_t y,
    int32_t drag_y = -1,
    int32_t drag_x = -1
) {
    using Kind = app::MenuEvent::Kind;
    app::MenuInput input(setup.panel(), nullptr, nullptr, nullptr, false, {}, {}, true);
    std::string sender;
    Outcome result = Outcome::stay;
    const auto send = [&](Kind kind) {
        (void)input.handle({kind, x, y, 0});
        if (const auto id = input.take_setup_child()) {
            OA_CHECK(sender.empty());
            sender = setup.panel().children.at(*id).name.text;
            if (kind != Kind::press || !setup.press(*id, x, y))
                result = setup.click(*id, x, y);
        }
    };
    send(Kind::move);
    send(Kind::press);
    if (drag_y >= 0 || drag_x >= 0) {
        if (drag_y >= 0)
            y = drag_y;
        if (drag_x >= 0)
            x = drag_x;
        OA_CHECK(setup.move(x, y));
        OA_CHECK(setup.release());
        OA_CHECK(!setup.move(x, y));
    } else {
        (void)setup.release();
    }
    send(Kind::release);
    if (sender != expected_sender)
        std::fprintf(
            stderr,
            "At %d,%d expected '%s', got '%s'\n",
            x,
            y,
            std::string(expected_sender).c_str(),
            sender.c_str()
        );
    OA_CHECK(sender == expected_sender);
    return result;
}
} // namespace oa::kingdoms::ui::screens_skirmish
