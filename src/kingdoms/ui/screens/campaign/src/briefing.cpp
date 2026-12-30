// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/screens_campaign/choice.hpp"

#include <algorithm>
#include <deque>
#include <string>
#include <utility>

namespace oa::kingdoms::ui::screens_campaign {
namespace {

using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
constexpr std::string_view missing_text =
    "WARNING: This mission does not have any briefing text!!!\n";
namespace profiles = frontend::profiles;
constexpr int32_t campaign_mission = 1;
constexpr int32_t ordinary = 1;
constexpr int32_t centred = 0;
constexpr int32_t left_aligned = 1;

/// Finds a named control of the requested kind among the immediate children.
Widget* child(Widget& parent, Kind kind, std::string_view name) {
    for (auto& item : parent.children)
        if (item.kind == kind && item.name.text == name)
            return &item;
    return nullptr;
}

/// Writes the ordinary caption and leaves disabled text untouched.
void caption(Widget& label, std::string_view text, bool heading) {
    if (label.texts.size() <= ordinary)
        return;
    auto& target = label.texts[ordinary];
    target.text.text = text;
    target.text.length = static_cast<int32_t>(text.size());
    target.alignment = heading ? centred : left_aligned;
}

/// Wraps the copied text, including the warning when the mission has no orders.
std::string
wrap_orders(std::string_view orders, const Widget& label, WrapOrders wrap, void* context) {
    if (!wrap)
        gui::not_implemented("wrap briefing orders");
    if (!orders.data())
        orders = missing_text;
    std::string text(orders.substr(0, orders.find('\0')));
    wrap(context, label, text);
    return text;
}

/// Splits the font handler's output into nonempty lines.
template <typename Write>
void lines(std::string_view text, Write write) {
    text = text.substr(0, text.find('\0'));
    while (!text.empty()) {
        const auto end = text.find('\n');
        if (end && !write(text.substr(0, end)))
            break;
        if (end == std::string_view::npos)
            break;
        text.remove_prefix(end + 1);
    }
}

/// Moves a parsed panel and the absolute positions of its controls together.
void move_to(Widget& panel, int32_t x, int32_t y) {
    const auto dx = uint32_t(x) - uint32_t(panel.x);
    const auto dy = uint32_t(y) - uint32_t(panel.y);
    panel.x = x;
    panel.y = y;
    for (auto& item : panel.children)
        move_to(
            item,
            static_cast<int32_t>(uint32_t(item.x) + dx),
            static_cast<int32_t>(uint32_t(item.y) + dy)
        );
}

/// Places a dialog between the top left corner and the command bars.
void centre(Widget& panel, profiles::ViewSize display) {
    KingdomsWindow window{};
    window.width = panel.width;
    window.height = panel.height;
    profiles::WindowHooks hooks{};
    hooks.context = &panel;
    hooks.move = [](void* context, KingdomsWindow&, int32_t x, int32_t y) {
        move_to(*static_cast<Widget*>(context), x, y);
    };
    profiles::ui_center_in_play_area(window, display, hooks);
}

/// Fits an information page inside the active guide and replaces its previous page.
void attach(Widget& guide, Widget page) {
    KingdomsWindow bounds{};
    bounds.left = guide.x;
    bounds.top = guide.y;
    bounds.width = guide.width;
    bounds.height = guide.height;
    constexpr oa_ref32 guide_slot = 1;
    gui::DesktopRecords records{};
    records.store.context = &bounds;
    records.store.bytes = [](void* context, oa_ref32 slot) {
        return slot == guide_slot ? static_cast<uint8_t*>(context) : nullptr;
    };
    frontend::screens::HelpPrefix panel{};
    panel.window.width = page.width;
    panel.window.height = page.height;
    panel.window.parent = guide_slot;
    gui::gui_clamp_widget_in_parent(records, panel.window, guide.x, guide.y);
    move_to(page, panel.window.left, panel.window.top);
    guide.children.clear();
    guide.children.emplace_back(std::move(page));
}

} // namespace

bool briefing_line(BriefingDialog& dialog, Widget& root, std::string_view text, bool heading) {
    auto* label = child(
        root, Kind::static_widget, "Line" + std::to_string(static_cast<int32_t>(dialog.line))
    );
    if (!label)
        return false;
    caption(*label, text, heading);
    ++dialog.line;
    return true;
}

void fill_briefing(
    Widget& root,
    KingdomsGame& game,
    uint8_t& held,
    int32_t mission_kind,
    int32_t page,
    std::string_view chapter,
    std::string_view title,
    std::string_view orders,
    profiles::ViewSize display,
    WrapOrders wrap,
    void* context
) {
    BriefingDialog dialog{};
    pause_briefing(game, held);
    if (mission_kind == campaign_mission) {
        const auto number = static_cast<int32_t>(uint32_t(page) + 1);
        briefing_line(dialog, root, std::string(chapter) + " " + std::to_string(number), true);
    }
    briefing_line(dialog, root, title, true);
    if (auto* label = child(root, Kind::static_widget, "Line2")) {
        auto wrapped = wrap_orders(orders, *label, wrap, context);
        lines(wrapped, [&](std::string_view line) {
            return briefing_line(dialog, root, line, false);
        });
    }
    centre(root, display);
}

void pause_briefing(KingdomsGame& game, uint8_t& held) {
    game.pause_bit = static_cast<uint16_t>(game.pause_bit | OA_KINGDOMS_PAUSE_BIT);
    held = 1;
}

void dismiss_briefing(KingdomsGame& game, uint8_t& held) {
    if (held) {
        game.pause_bit = static_cast<uint16_t>(game.pause_bit & ~OA_KINGDOMS_PAUSE_BIT);
        held = 0;
    }
}

Widget* info_list(Widget& parent) {
    auto* guide = child(parent, Kind::group_box, "PanelPlacementGuide");
    if (!guide || guide->children.empty())
        return nullptr;
    return child(guide->children.front(), Kind::list_box, "Briefing");
}

void scroll_game_info(Widget& parent, int32_t first_row, KingdomsListBox& rows) {
    auto* list = info_list(parent);
    if (!list)
        return;
    auto* row = child(*list, Kind::group_box, "BriefingLineTemplate");
    if (!row || row->height <= 0 || list->height <= 0)
        return;
    // A line touching the lower edge is outside the visible page.
    const int32_t capacity = (list->height - 1) / row->height;
    const int32_t count = std::min(list->item_count, capacity);
    rows.first_visible = std::clamp(first_row, 0, list->item_count - count);
    rows.last_visible = rows.first_visible + count - 1;
    list->first_row = rows.first_visible;
    list->last_row = rows.last_visible;
    int32_t index = 0;
    int32_t top = list->y;
    for (auto& item : list->children) {
        if (item.kind == Kind::group_box) {
            item.enabled = index >= list->first_row && index <= list->last_row;
            move_to(item, list->x, top);
            if (item.enabled)
                top = static_cast<int32_t>(uint32_t(top) + uint32_t(item.height));
            ++index;
        }
    }
    layout_list_slider(*list);
}

bool fill_game_info(
    Widget& parent,
    Widget page,
    KingdomsListBox& rows,
    std::string_view orders,
    profiles::ViewSize display,
    WrapOrders wrap,
    void* context
) {
    auto* guide = child(parent, Kind::group_box, "PanelPlacementGuide");
    auto* list = child(page, Kind::list_box, "Briefing");
    if (!guide || !list)
        return false;
    auto* prototype = child(*list, Kind::group_box, "BriefingLineTemplate");
    if (!prototype || prototype->children.size() != 1)
        return false;
    auto* label = child(*prototype, Kind::static_widget, "BriefingText");
    if (!label || !label->children.empty())
        return false;
    centre(parent, display);
    attach(*guide, std::move(page));
    if (auto* group = child(parent, Kind::group_box, "GroupBox0")) {
        if (auto* radio = child(*group, Kind::radio_button, "Briefing"))
            radio->state = 1;
    }
    rows = {};
    // The loaded list holds 65,535 items. Its slider is a separate control.
    rows.item_limit = 0xffff;
    rows.hide_selection = 1;
    rows.selection = -1;
    rows.last_visible = -1;
    auto wrapped = wrap_orders(orders, *label, wrap, context);
    Widget pattern = std::move(*prototype);
    std::erase_if(list->children, [](const Widget& item) { return item.kind != Kind::slider; });

    // Reserve a slot for the slider and one for the incoming row before
    // the list releases the oldest. Only the surviving lines need pictures.
    struct Items {
        KingdomsListBox& box;
        KingdomsUiBlock desktop{};
        KingdomsSlider slider{};
        std::vector<KingdomsWindow> windows{};
        std::vector<oa_ref32> slots{};
        char name[7]{"slider"};
        const gui::ToolkitAccess* access{};
        KingdomsWindow* released{};
    } items{rows};

    size_t count = 0;
    lines(wrapped, [&](std::string_view) {
        ++count;
        return true;
    });
    const auto capacity = std::min(count, static_cast<size_t>(rows.item_limit) + 1);
    items.windows.resize(capacity);
    items.slots.resize(capacity + 1);
    items.desktop.leading[gui::toolkit_rules::desktop_width_word] = display.width;
    items.desktop.leading[gui::toolkit_rules::desktop_height_word] = display.height;
    gui::ToolkitStore store{};
    store.context = &items;

    enum Slot : oa_ref32 { box = 1, desktop, slider, slider_label, children };

    store.bytes = [](void* context, oa_ref32 slot) -> uint8_t* {
        auto& data = *static_cast<Items*>(context);
        if (slot == box)
            return reinterpret_cast<uint8_t*>(&data.box);
        if (slot == desktop)
            return reinterpret_cast<uint8_t*>(&data.desktop);
        if (slot == slider)
            return reinterpret_cast<uint8_t*>(&data.slider);
        const auto offset = slot - children;
        const auto bytes = data.slots.size() * sizeof(oa_ref32);
        return offset < bytes ? reinterpret_cast<uint8_t*>(data.slots.data()) + offset
                              : reinterpret_cast<uint8_t*>(data.windows.data()) + (offset - bytes);
    };
    store.reference_of = [](void* context, const void* address) -> oa_ref32 {
        auto& data = *static_cast<Items*>(context);
        if (address == &data.box)
            return box;
        if (address == &data.slider)
            return slider;
        const auto offset = static_cast<const uint8_t*>(address) -
                            reinterpret_cast<const uint8_t*>(data.windows.data());
        return children + static_cast<oa_ref32>(data.slots.size() * sizeof(oa_ref32) + offset);
    };
    store.name_text = [](void* context, oa_ref32) { return static_cast<Items*>(context)->name; };
    gui::ToolkitHooks handlers{};
    handlers.context = &items;
    handlers.is_class = [](void*, oa_ref32 slot, const char* type) {
        return slot == slider && std::string_view(type) == "Slider";
    };
    handlers.desktop_remove = [](void*, oa_ref32) {}; // New rows have no desktop entry.
    handlers.destroy_window = [](void* context, oa_ref32 slot) {
        auto& data = *static_cast<Items*>(context);
        data.released = data.access->resolve<KingdomsWindow>(slot);
        (void)data.access->remove_child(&data.box.window, data.released);
    };
    const gui::ToolkitAccess access(store, handlers, desktop);
    items.access = &access;
    rows.window.left = list->x;
    rows.window.top = list->y;
    rows.window.width = list->width;
    rows.window.height = list->height;
    rows.window.children_begin = children;
    rows.window.children_end = children;
    rows.window.children_cap =
        children + static_cast<oa_ref32>(items.slots.size() * sizeof(oa_ref32));
    if (!list->children.empty()) {
        items.slider.window.name = slider_label;
        items.slider.window.state_count = gui::toolkit_rules::slider_state_count;
        items.slider.maximum = gui::toolkit_rules::slider_initial_range;
        items.slots.front() = slider;
        rows.window.children_end += sizeof(oa_ref32);
    }
    std::deque<std::string_view> captions;
    size_t next = 0;
    lines(wrapped, [&](std::string_view line) {
        auto& window = items.released ? *items.released : items.windows.at(next++);
        items.released = nullptr;
        window = {};
        window.height = pattern.height;
        gui::toolkit_ops::list_box_insert(&rows, &window, gui::toolkit_rules::append_child, access);
        if (items.released)
            captions.pop_front();
        captions.push_back(line);
        return true;
    });
    rows.window.children_begin = rows.window.children_end = rows.window.children_cap = 0;
    list->children.reserve(list->children.size() + captions.size());
    for (const auto line : captions) {
        auto& row = list->children.emplace_back(pattern);
        caption(row.children.front(), line, false);
    }
    list->item_count = rows.item_count;
    list->selection = rows.selection;
    list->first_row = rows.first_visible;
    list->last_row = rows.last_visible;
    gui::ListSelectHooks hooks{};
    hooks.context = &parent;
    hooks.layout_slider = [](void* owner, KingdomsListBox& box) {
        scroll_game_info(*static_cast<Widget*>(owner), box.first_visible, box);
    };
    hooks.notice_selection = [](void* owner, KingdomsListBox& box) {
        info_list(*static_cast<Widget*>(owner))->selection = box.selection;
    };
    gui::gui_select_list_index(rows, 0, hooks);
    if (!rows.item_count)
        layout_list_slider(*list);
    // Keep the closed source outside the active list until the page is dismissed.
    pattern.close_byte = 1;
    pattern.enabled = 0;
    pattern.hittable = 0;
    guide->children.front().children.emplace_back(std::move(pattern));
    return true;
}

} // namespace oa::kingdoms::ui::screens_campaign
