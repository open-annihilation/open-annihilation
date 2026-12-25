// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Vertical sliders in the campaign chooser and the mission information dialog.
#include "oa/kingdoms/ui/screens_campaign/choice.hpp"

#include "controls.hpp"
#include "oa/kingdoms/ui/gui/button_edit.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace oa::kingdoms::ui::screens_campaign {
namespace {
using oa::formats::gui::Widget;
using oa::formats::gui::Kind;

constexpr int32_t pressed = 1;
constexpr int32_t ready = 2;
namespace ops = gui::toolkit_ops;
constexpr uint32_t left_held = 1;
constexpr size_t thumb_slot = 2;
constexpr uint32_t pulses_per_second = 30;

/// All references point into the same owner, including the names of the three buttons.
gui::ToolkitStore slider_store(ListPointer& pointer) {
    gui::ToolkitStore store{};
    store.context = &pointer;
    store.bytes = [](void* context, oa_ref32 reference) {
        return static_cast<uint8_t*>(context) + (reference - 1);
    };
    store.reference_of = [](void* context, const void* address) {
        const auto offset = static_cast<const uint8_t*>(address) - static_cast<uint8_t*>(context);
        return static_cast<oa_ref32>(offset + 1);
    };
    store.name_text = [](void* context, oa_ref32 reference) {
        return static_cast<char*>(context) + (reference - 1);
    };
    return store;
}

/// Includes the right and lower edges, just as the desktop does for ordinary buttons.
bool hit(const Widget& item, int32_t x, int32_t y) {
    KingdomsWindow window{};
    window.left = item.x;
    window.top = item.y;
    window.width = item.width;
    window.height = item.height;
    return gui::window_contains({}, window, x, y);
}

/// Finds a list in its own panel, skipping the information dialog's radio button.
Widget* list_control(Widget& root, std::string_view name) {
    return name == "Briefing" ? info_list(root) : find_control(root, name);
}

/// The rows are full-width hit areas, including the margin before each caption.
int32_t row_hit(Widget& list, int32_t y) {
    for (const auto& group : list.children) {
        if (group.kind != Kind::group_box || group.height <= 0)
            continue;
        const auto index = list.first_row + (int64_t(y) - list.y) / group.height;
        if (index <= list.last_row)
            return static_cast<int32_t>(index);
        break;
    }
    return -1;
}
} // namespace

bool ListPointer::bind_slider(Widget& slider, const gui::ToolkitAccess& access) {
    slider_ = {};
    auto& bar = slider_.window;
    bar.left = slider.x;
    bar.top = slider.y;
    bar.width = slider.width;
    bar.height = slider.height;
    bar.state_count = gui::toolkit_rules::slider_state_count;
    bar.state_index = ready;
    bar.children_begin = access.reference(children_);
    bar.children_cap = bar.children_end = bar.children_begin + sizeof children_;
    slider_.maximum = slider.maximum;
    slider_.value = slider.value;
    slider_.step = slider.step;
    slider_.repeat_delay = gui::toolkit_rules::slider_repeat_delay;
    for (size_t i = 0; i < std::size(buttons_); ++i) {
        auto* item = find_control(slider, names_[i]);
        if (!item)
            return false;
        auto& button = buttons_[i];
        button = {};
        button.left = item->x;
        button.top = item->y;
        button.width = item->width;
        button.height = item->height;
        button.name = access.reference(names_[i]);
        button.parent = access.reference(&bar);
        button.state_count = bar.state_count;
        button.state_index = item->state;
        for (size_t moment = 0; moment < std::size(sounds_[i]); ++moment)
            sounds_[i][moment] =
                moment < item->sounds.size() && !item->sounds[moment].name.text.empty()
                    ? static_cast<int32_t>(i * std::size(sounds_[i]) + moment + 1)
                    : 0;
        button.sound_begin = access.reference(sounds_[i]);
        button.sound_end = button.sound_cap =
            button.sound_begin + static_cast<oa_ref32>(sizeof sounds_[i]);
        children_[i] = access.reference(&button);
    }
    const auto track = ops::slider_track(&bar, access);
    return buttons_[thumb_slot].height > 0 && track.low < track.high;
}

void layout_list_slider(Widget& list) {
    auto* slider = find_control(list, "slider");
    if (!slider)
        return;
    const auto visible = list.last_row - list.first_row + 1;
    const auto hidden = list.item_count - visible;
    slider->enabled = hidden > 0;
    if (slider->enabled) {
        ListPointer controls;
        const gui::ToolkitAccess access(slider_store(controls), {});
        auto* thumb = find_control(*slider, "sbutton");
        if (controls.bind_slider(*slider, access)) {
            auto& bar = controls.slider_;
            if (bar.maximum <= 0)
                bar.maximum = gui::toolkit_rules::slider_initial_range;
            access.set_list_range(&bar, hidden);
            ops::slider_set_index(&bar, ops::wrap_sub(hidden, list.first_row), access);
            slider->maximum = bar.maximum;
            slider->value = bar.value;
            thumb->y = controls.buttons_[thumb_slot].top;
        } else {
            slider->enabled = 0;
            if (thumb)
                thumb->y = 0;
        }
    }
    if (!slider->enabled)
        slider->maximum = slider->value = 0;
    slider->state = slider->enabled ? ready : 0;
    slider->hittable = slider->enabled;
    for (auto& button : slider->children) {
        button.state = slider->state;
        button.hittable = slider->enabled;
    }
}

uint32_t ListPointer::pulses_due(uint32_t now_ms) {
    const uint64_t pulse = uint64_t{now_ms} * pulses_per_second / 1000;
    const uint64_t passed = pulse - std::exchange(pulse_, pulse);
    return static_cast<uint32_t>(std::min<uint64_t>(passed, 2));
}

bool ListPointer::handle(
    Widget& root, Choice& choice, KingdomsListBox& rows, Action action, int32_t x, int32_t y
) {
    row.clear();
    sound.clear();
    if (action == Action::press) {
        list_name_ = {};
        for (std::string_view name : {"PlayerList", "CampaignList", "Briefing"}) {
            auto* list = list_control(root, name);
            if (!list || !list->enabled || !list->hittable)
                continue;
            auto* slider = find_control(*list, "slider");
            const bool on_bar = slider && hit(*slider, x, y);
            if (!on_bar && !hit(*list, x, y))
                continue;
            if (!choice.confirmation.empty())
                return true;
            const auto index = on_bar ? -1 : row_hit(*list, y);
            // The label of a row takes the press, so the keys stay where they were.
            if (index < 0 && name == "CampaignList")
                choice.focus_ = Choice::Focus::campaigns;
            else if (index < 0 && name == "PlayerList")
                choice.focus_ = Choice::Focus::players;
            if (on_bar) {
                if (!slider->enabled || !slider->hittable)
                    return true;
                list_name_ = name;
                break;
            }
            if (name == "Briefing") {
                if (index >= 0)
                    rows.selection = list->selection = index;
            } else if (index >= 0) {
                row = name == "PlayerList" ? "PlayerName" + std::to_string(index)
                                           : choice.campaigns[static_cast<size_t>(index)].control;
                const auto* label = find_control(root, row);
                if (!label || !label->enabled)
                    row.clear();
            }
            return true;
        }
    }
    if (list_name_.empty())
        return false;
    auto* list = list_control(root, list_name_);
    auto* slider = list ? find_control(*list, "slider") : nullptr;
    auto* thumb = slider ? find_control(*slider, "sbutton") : nullptr;
    if (!thumb || !slider->enabled) {
        list_name_ = {};
        return false;
    }

    // The captured button, its parent and message live together across redraws.
    const auto store = slider_store(*this);
    gui::ToolkitHooks hooks{};

    struct Delivery {
        ListPointer& pointer;
        Widget& slider;
        const gui::ToolkitAccess* access{};
    } delivery{*this, *slider};

    hooks.context = &delivery;
    hooks.track_pressed = [](void* context, oa_ref32) {
        return static_cast<Delivery*>(context)->pointer.slider_.window.state_index == pressed;
    };
    hooks.play_sound = [](void* context, int32_t handle) {
        if (handle <= 0)
            return;
        auto& d = *static_cast<Delivery*>(context);
        const auto place = static_cast<size_t>(handle) - 1;
        constexpr size_t moments = std::size(ListPointer{}.sounds_[0]);
        const auto* button = find_control(d.slider, d.pointer.names_[place / moments]);
        d.pointer.sound = button->sounds[place % moments].name.text;
    };
    hooks.contains = [](void* context, oa_ref32 slot, int32_t px, int32_t py) {
        const auto& a = *static_cast<Delivery*>(context)->access;
        return gui::window_contains({}, *a.resolve<KingdomsWindow>(slot), px, py);
    };
    hooks.notify = [](void* context, oa_ref32, const gui::WindowNotify* notice) {
        auto& d = *static_cast<Delivery*>(context);
        ops::slider_on_notify(&d.pointer.slider_, notice, *d.access);
    };
    const gui::ToolkitAccess access(store, hooks, store.reference_of(this, &desktop_));
    delivery.access = &access;
    // The bar counts how long it is held, and only an arrow or the thumb clears
    // the count when let go. After a held track the next press on an arrow
    // therefore counts as a repeat that is not yet due, and moves nothing.
    auto* ticks = list_name_ == "PlayerList"     ? &choice.player_bar_ticks_
                  : list_name_ == "CampaignList" ? &choice.campaign_bar_ticks_
                                                 : nullptr;
    if (action == Action::press) {
        if (!bind_slider(*slider, access)) {
            list_name_ = {};
            return true;
        }
        if (ticks)
            slider_.repeat_count = *ticks;
        part_ = "slider";
        for (const auto& name : names_) {
            const auto* item = find_control(*slider, name);
            if (item->hittable && hit(*item, x, y))
                part_ = name;
        }
    }
    const auto codes = gui::toolkit_rules::dispatch_codes();
    message_ = {codes.mouse_move, 0, x, y, left_held};
    if (part_ == "slider") {
        if (action == Action::press) {
            message_.code = codes.left_down;
            ops::slider_left_down(&slider_, &message_, access);
        } else if (action == Action::move) {
            ops::slider_mouse_move(&slider_, &message_, access);
        } else if (action == Action::pulse) {
            ops::slider_pulse(&slider_, access);
        } else {
            ops::slider_left_up(&slider_, access);
        }
        slider->track_start = slider_.track_start;
        slider->track_end = slider_.track_end;
    } else {
        auto& button = buttons_[part_ == "incbutton" ? 0 : part_ == "decbutton" ? 1 : thumb_slot];
        if (action == Action::press) {
            ops::scroll_button_left_down(&button, gui::toolkit_rules::controls, access);
        } else if (action == Action::release) {
            message_ = {codes.left_up, 0, x, y, 0};
            if (!gui::sbutton_handle_release(&button, &message_, access))
                return false;
        } else if (action == Action::move) {
            if (!gui::sbutton_track_pointer(&button, &message_, access))
                return false;
        } else if (button.state_index == pressed && part_ != "sbutton") {
            ops::window_notify_parent(&button, gui::toolkit_rules::activated_code, 0, access);
        }
    }
    if (ticks)
        *ticks = slider_.repeat_count;
    const auto first = slider->maximum - slider_.value;
    if (list->first_row != first) {
        if (list_name_ == "Briefing") {
            scroll_game_info(root, first, rows);
        } else {
            auto& box = list_name_ == "PlayerList" ? choice.players_ : choice.books_;
            box.first_visible = first;
            choice.refresh(root);
        }
        slider = find_control(*list_control(root, list_name_), "slider");
    }
    slider->state = slider_.window.state_index;
    for (size_t i = 0; i < std::size(buttons_); ++i) {
        auto* item = find_control(*slider, names_[i]);
        item->state = buttons_[i].state_index;
        item->y = buttons_[i].top;
    }
    if (action == Action::release)
        list_name_ = {};
    return true;
}

} // namespace oa::kingdoms::ui::screens_campaign
