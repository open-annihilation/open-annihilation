// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// SINGLE.GUI when a side has a campaign, and when neither side has one.
#include "oa/app/runtime.hpp"
#include "oa/ui/frontend/single_player_menu.hpp"
#include "oa/ui/frontend_dialogs.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace oa::app {

namespace {

namespace dialogs = oa::ui::frontend_dialogs;

void expect(bool condition, std::string_view what) {
    if (!condition)
        throw std::runtime_error("single player offers check: " + std::string(what));
}

} // namespace

void Runtime::check_single_player_offers() {
    const auto grayed = [this](std::string_view name) {
        const auto* gadget = widget(name);
        const auto* button = gadget != nullptr
                                 ? std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget->fields)
                                 : nullptr;
        return button != nullptr && button->grayed_out;
    };
    const auto shown = [this](std::string_view name) {
        const auto* gadget = widget(name);
        return gadget != nullptr && gadget->common.active != 0;
    };
    const auto press = [this](std::string_view name) {
        const auto* gadget = widget(name);
        expect(gadget != nullptr, "the screen lacks " + std::string(name));
        bool running = true;
        SDL_Event event{};
        event.button.x = static_cast<float>(gadget->common.x + gadget->common.width / 2);
        event.button.y = static_cast<float>(gadget->common.y + gadget->common.height / 2);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = 1;
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        handle_sdl_event(event, running);
        event.type = SDL_EVENT_MOUSE_BUTTON_UP;
        handle_sdl_event(event, running);
    };

    // Any Mission's picture, the bone, as the menu draws it: on no other
    // shown record, and without the square of SINGLEBG it was cut with,
    // which drawn as 3.1c draws it is a copy of the menu's background cut 3
    // pixels left of and 2 under its place, and over anything else a box.
    // At least half of the square shows the menu's own background, as the
    // bone itself covers less than a fifth of it; what it does not show is
    // one run of pixels joined through their eight neighbours, the bone,
    // with no strip or speck of the square apart from it. The square meets
    // no other shown record, nor the frame painted round it
    // (frontend::kButtonFrameReach).
    const auto any_mission_bone = [this]() -> std::string {
        const auto& gadgets = resources_.layout.gadgets;
        const auto* any = widget("AnyMsn");
        expect(any != nullptr, "Any Mission is shown but the layout has no AnyMsn");
        int32_t width = any->common.width;
        int32_t height = any->common.height;
        for (const auto& sequence : resources_.sprites.sequences) {
            if (sequence.frames.empty() || !tdf_names_equal(sequence.name, "AnyMsn"))
                continue;
            width = std::max<int32_t>(width, sequence.frames.front().width);
            height = std::max<int32_t>(height, sequence.frames.front().height);
        }
        const int32_t left = any->common.x;
        const int32_t top = any->common.y;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const auto& other = gadgets[index].common;
            if (&gadgets[index] == any || other.active == 0 || other.width <= 0 ||
                other.height <= 0)
                continue;
            const bool meets = left < other.x + other.width && other.x < left + width &&
                               top < other.y + other.height && other.y < top + height;
            expect(!meets, "the bone is drawn over " + other.name);
            const auto& reach = oa::ui::frontend::kButtonFrameReach;
            const bool on_frame =
                left < other.x + other.width + reach.right && other.x - reach.left < left + width &&
                top < other.y + other.height + reach.bottom && other.y - reach.top < top + height;
            expect(!on_frame, "the bone is drawn over the frame round " + other.name);
        }
        rebuild_surface();
        const auto& picture = surface_;
        const auto& background = resources_.background;
        expect(
            picture.width == background.width && picture.height == background.height &&
                background.rgb.size() >= std::size_t{picture.width} * picture.height * 3U &&
                picture.rgb.size() >= std::size_t{picture.width} * picture.height * 3U,
            "the menu and its background are not the same size"
        );
        std::size_t square = 0;
        std::size_t own = 0;
        // The square's pixels that do not show the background, row by row.
        std::vector<uint8_t> drawn(
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0
        );
        for (int32_t row = std::max(top, 0);
             row < std::min<int32_t>(top + height, static_cast<int32_t>(picture.height));
             ++row) {
            for (int32_t column = std::max(left, 0);
                 column < std::min<int32_t>(left + width, static_cast<int32_t>(picture.width));
                 ++column) {
                const std::size_t at = (static_cast<std::size_t>(row) * picture.width +
                                        static_cast<std::size_t>(column)) *
                                       3U;
                ++square;
                const uint8_t* under = background.rgb.data() + at;
                if (std::memcmp(picture.rgb.data() + at, under, 3U) == 0)
                    ++own;
                else
                    drawn
                        [static_cast<std::size_t>(row - top) * static_cast<std::size_t>(width) +
                         static_cast<std::size_t>(column - left)] = 1;
            }
        }
        expect(
            square > 0 && own * 2U >= square,
            "the bone is drawn with its backdrop: " + std::to_string(own) + " of its " +
                std::to_string(square) + " pixels show the menu's background"
        );
        // The runs of drawn pixels, joined through their eight neighbours.
        std::size_t runs = 0;
        std::vector<std::size_t> pending;
        const auto columns = static_cast<std::size_t>(width);
        const auto rows = static_cast<std::size_t>(height);
        for (std::size_t start = 0; start < drawn.size(); ++start) {
            if (drawn[start] != 1)
                continue;
            ++runs;
            drawn[start] = 2;
            pending.assign(1, start);
            while (!pending.empty()) {
                const std::size_t at = pending.back();
                pending.pop_back();
                const std::size_t row = at / columns;
                const std::size_t column = at % columns;
                for (std::size_t next_row = row == 0 ? 0 : row - 1;
                     next_row <= row + 1 && next_row < rows;
                     ++next_row) {
                    for (std::size_t next_column = column == 0 ? 0 : column - 1;
                         next_column <= column + 1 && next_column < columns;
                         ++next_column) {
                        const std::size_t next = next_row * columns + next_column;
                        if (drawn[next] == 1) {
                            drawn[next] = 2;
                            pending.push_back(next);
                        }
                    }
                }
            }
        }
        expect(
            runs == 1,
            "the bone's square draws " + std::to_string(runs) +
                " separate runs over the background, where the bone is one"
        );
        return "at " + std::to_string(left) + ',' + std::to_string(top) +
               " meets no record or frame, draws one run, and " + std::to_string(own) + " of its " +
               std::to_string(square) + " pixels show the menu's background";
    };

    exercise_click(menu::resource_name(menu::Button::single_player));
    expect(screen_ == Screen::single_player, "SINGLE did not open SINGLE.GUI");

    const bool arm = side_has_campaign(0);
    const bool core = side_has_campaign(1);
    // A remembered answer for another mount must not stand in for this one.
    // A mod switch is that change: its folders are not this key.
    side_campaign_arm_ = !arm;
    side_campaign_core_ = !core;
    side_campaign_key_ = "not-this-mount";
    expect(
        side_has_campaign(0) == arm && side_has_campaign(1) == core,
        "a remembered campaign answer survived a change of mounted content"
    );
    const bool campaigns = arm || core;
    const bool new_greyed = grayed("NewCamp");
    const bool new_shown = shown("NewCamp");
    const bool any_shown = shown("AnyMsn");
    expect(new_shown, "New Campaign is not shown");
    expect(
        new_greyed == !campaigns, "New Campaign is not greyed exactly when there is no campaign"
    );
    if (!campaigns)
        expect(!any_shown, "Any Mission is shown when there is no campaign");
    else
        expect(!any_shown || offers_any_mission(), "Any Mission shows without its screen");
    const std::string bone = any_shown ? any_mission_bone() : std::string("hidden");

    if (!campaigns) {
        press("NewCamp");
        expect(
            screen_ == Screen::single_player && dialogs::dialog_count() == 0,
            "a greyed New Campaign took a press"
        );
        const auto* gadget = widget("NewCamp");
        const auto* button = gadget != nullptr
                                 ? std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget->fields)
                                 : nullptr;
        expect(button != nullptr && button->quick_key != 0, "New Campaign has no key");
        bool running = true;
        SDL_Event key{};
        key.type = SDL_EVENT_KEY_DOWN;
        key.key.key = static_cast<SDL_Keycode>(static_cast<unsigned char>(button->quick_key));
        handle_sdl_event(key, running);
        expect(
            screen_ == Screen::single_player && dialogs::dialog_count() == 0,
            "New Campaign's key opened something while it was greyed"
        );
    } else {
        exercise_click(entry::resource_name(entry::Button::new_campaign));
        expect(screen_ == new_campaign_screen(), "New Campaign did not open NEWGAME.GUI");
        exercise_click(entry::resource_name(entry::Button::previous_menu));
        expect(screen_ == Screen::single_player, "Previous Menu did not return to SINGLE.GUI");
    }

    std::cout << "single player offers check: the bone " << bone << '\n';
    std::cout << "single player offers check: campaigns " << (campaigns ? "yes" : "no")
              << ", new campaign " << (new_greyed ? "greyed" : "offered") << ", any mission "
              << (any_shown ? "shown" : "hidden") << '\n';
}

} // namespace oa::app
