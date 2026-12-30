// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace oa::kingdoms::ui::gui::panel {
namespace ops = toolkit_ops;
using formats::gui::Kind;
using formats::gui::Widget;

namespace {

/// The shade under a menu's lines.
constexpr std::string_view kMenuShade = "MenuShade";

/// Returns the slider that follows a list.
std::span<Widget> bar_after(Widget& root, std::size_t place) {
    const auto items = slider_at(root, place + 1);
    if (items.data() != root.children.data() + place + 1)
        not_implemented("list without a slider");
    return items;
}

/// Returns the bytes that hold a list's records.
std::size_t list_bytes(const Widget& root, std::size_t place, std::size_t more) {
    constexpr std::size_t row = sizeof(KingdomsWindow) + sizeof(oa_ref32);
    return Records::usual + (root.children[place].children.size() + more) * row;
}

/// Makes windows the children of another, in their order.
void adopt(Records& form, KingdomsWindow& parent, std::span<const oa_ref32> children) {
    const auto size = static_cast<uint32_t>(children.size_bytes());
    parent.children_begin = Records::allocate(&form, size);
    parent.children_end = parent.children_cap = parent.children_begin + size;
    if (size != 0)
        std::memcpy(Records::at(&form, parent.children_begin), children.data(), size);
}

} // namespace

Widget* find(Widget& root, std::string_view name) {
    for (auto& w : root.children)
        if (w.name.text == name)
            return &w;
    return nullptr;
}

Widget* find_deep(Widget& root, std::string_view name) {
    if (root.name.text == name)
        return &root;
    for (auto& child : root.children)
        if (auto* found = find_deep(child, name))
            return found;
    return nullptr;
}

std::string typed(Widget& root, std::string_view name) {
    const Widget* entry = find(root, name);
    return entry != nullptr ? entry->edit_text.text : std::string{};
}

void hide(Widget& root, std::string_view name) {
    if (Widget* w = find(root, name)) {
        w->frames.clear();
        w->texts.clear();
        w->width = 0;
        w->state = 0;
    }
}

bool set_face(Widget& root, std::string_view name, int32_t face) {
    Widget* w = find(root, name);
    return w != nullptr && std::exchange(w->state, face) != face;
}

void caption(Widget& w, std::string_view text, std::optional<int32_t> alignment) {
    if (w.state < 0 || w.state >= formats::gui::limit::states)
        return;
    const auto slot = static_cast<std::size_t>(w.state);
    if (w.texts.size() <= slot)
        w.texts.resize(slot + 1);
    caption_existing(w, text, alignment);
}

void caption_existing(Widget& w, std::string_view text, std::optional<int32_t> alignment) {
    if (w.state < 0 || static_cast<std::size_t>(w.state) >= w.texts.size())
        return;
    const auto slot = static_cast<std::size_t>(w.state);
    w.texts[slot].text = {static_cast<int32_t>(text.size()), std::string(text)};
    if (alignment)
        w.texts[slot].alignment = *alignment;
}

bool recaption(Widget& root, std::string_view name, std::string_view text) {
    Widget* w = find(root, name);
    if (w == nullptr || w->state < 0)
        return false;
    const auto state = static_cast<std::size_t>(w->state);
    if (text == (state < w->texts.size() ? std::string_view(w->texts[state].text.text) : ""))
        return false;
    caption(*w, text);
    return true;
}

void word_captions(Widget& root, const std::function<const char*(const char*)>& wording) {
    for (auto& face : root.texts) {
        if (face.text.text.empty())
            continue;
        std::string words = wording(face.text.text.c_str());
        face.text.length = static_cast<int32_t>(words.size());
        face.text.text = std::move(words);
    }
    for (auto& child : root.children)
        word_captions(child, wording);
}

bool stands_at(const Widget& item, int32_t x, int32_t y) {
    return x >= item.x && y >= item.y && int64_t{x} - item.x < item.width &&
           int64_t{y} - item.y < item.height;
}

std::string_view help_at(std::span<const Widget> controls, int32_t x, int32_t y) {
    std::string_view help;
    for (const auto& w : controls)
        if (w.enabled && !w.help.text.text.empty() && stands_at(w, x, y))
            help = w.help.text.text;
    return help;
}

void append(Widget& root, Widget w) {
    auto children = std::exchange(w.children, {});
    root.children.push_back(std::move(w));
    for (auto& child : children)
        append(root, std::move(child));
}

void flatten(Widget& root) {
    for (auto& child : std::exchange(root.children, {}))
        append(root, std::move(child));
}

void offset(Widget& w, int32_t dx, int32_t dy) {
    w.x += dx;
    w.y += dy;
    for (auto& child : w.children)
        offset(child, dx, dy);
}

void fill_menu(Widget& root, int32_t x, int32_t y, std::span<const std::string> captions) {
    constexpr int32_t screen_width = 640, screen_height = 480;
    offset(
        root,
        std::min(x, screen_width - root.width) - root.x,
        std::min(y, screen_height - root.height) - root.y
    );
    int number = 0;
    for (const std::string& words : captions) {
        Widget* line = find(root, std::to_string(++number));
        if (line == nullptr)
            continue;
        line->frames.clear();
        line->sounds.assign(ops::face::button_count, {});
        line->sounds[ops::face::press_sound].name.text = "menubutton.wav";
        Widget text;
        text.kind = Kind::static_widget;
        text.name.text = words;
        text.x = line->x;
        text.y = line->y;
        text.width = line->width;
        text.height = line->height;
        text.font.name.text = "Times New Roman (100).gaf";
        constexpr int32_t middle = 0;
        caption(text, words, middle);
        root.children.push_back(std::move(text));
    }
    Widget shade;
    shade.kind = Kind::framed_window;
    shade.name.text = kMenuShade;
    shade.fill_client = 1;
    constexpr int32_t plain_colour = 3; // red, green, blue and opacity
    shade.colour.kind = plain_colour;
    constexpr int32_t parts[] = {0x50, 100, 0x5a, 100};
    std::ranges::copy(parts, std::begin(shade.colour.component));
    root.children.insert(root.children.begin(), std::move(shade));
}

void point_at_line(Widget& root, std::string_view name) {
    Widget* shade = find(root, kMenuShade);
    const Widget* line = name.empty() ? nullptr : find(root, name);
    if (shade == nullptr)
        return;
    shade->x = line != nullptr ? line->x : root.x;
    shade->y = line != nullptr ? line->y : root.y;
    shade->width = line != nullptr ? line->width : 0;
    shade->height = line != nullptr ? line->height : 0;
}

void type(Widget& entry, int32_t key, std::size_t limit, Caret& caret) {
    auto& text = entry.edit_text;
    const std::size_t room = std::max(limit, text.text.size());
    Records form(sizeof(KingdomsSingleEdit) + room + 2);
    auto& edit = form.get<KingdomsSingleEdit>(Records::allocate(&form, sizeof(KingdomsSingleEdit)));
    edit.text.characters = Records::allocate(&form, static_cast<uint32_t>(room + 1));
    edit.length_limit = static_cast<int32_t>(room);
    set_edit_line(edit, text.text, form.desktop.store);
    edit.length_limit = static_cast<int32_t>(limit);
    if (const int32_t length = edit.text_length; caret.text == text.text)
        edit.caret = std::clamp(caret.at, 0, length);
    const WindowMessage press{ToolkitAccess::codes().key_down, key};
    if (edit_line_key(edit, press, form.desktop.store)) {
        const char* typed = form.desktop.store.name_text(&form, edit.text.characters);
        text = {edit.text_length, std::string(typed, static_cast<std::size_t>(edit.text_length))};
    }
    caret = {text.text, edit.caret};
}

void choose_radio(Widget& root, std::size_t place) {
    auto& controls = root.children;
    const auto grouped = [&](std::size_t i) { return controls[i].kind != Kind::group_box; };
    std::size_t first = place;
    while (first > 0 && grouped(first - 1))
        --first;
    std::size_t end = place + 1;
    while (end < controls.size() && grouped(end))
        ++end;

    Records form((end - first + 1) * (sizeof(KingdomsWindow) + sizeof(oa_ref32)) + 1);
    const auto group = Records::allocate(&form, sizeof(KingdomsWindow));
    std::vector<oa_ref32> buttons;
    std::vector<Widget*> shown;
    KingdomsWindow* chosen{};
    for (std::size_t i = first; i < end; ++i) {
        if (controls[i].kind != Kind::radio_button)
            continue;
        const auto ref = Records::allocate(&form, sizeof(KingdomsWindow));
        auto& button = form.get<KingdomsWindow>(ref);
        button.parent = group;
        button.state_count = controls[i].state_count;
        button.state_index = controls[i].state;
        if (i == place)
            chosen = &button;
        buttons.push_back(ref);
        shown.push_back(&controls[i]);
    }
    if (chosen == nullptr)
        return;
    adopt(form, form.get<KingdomsWindow>(group), buttons);
    auto& hooks = form.desktop.hooks;
    hooks.context = &form;
    hooks.notify = [](void* p, oa_ref32 ref, const WindowNotify* note) {
        auto& records = *static_cast<Records*>(p);
        auto& window = records.get<KingdomsWindow>(ref);
        // The group's own panel acts on the press.
        if (window.parent != 0)
            ops::radio_on_notify(
                &window,
                note,
                toolkit_rules::controls,
                ToolkitAccess(records.desktop.store, records.desktop.hooks)
            );
    };
    // The panel plays the button's sound.
    hooks.play_sound = [](void*, int32_t) {};
    const ToolkitAccess access(form.desktop.store, hooks);
    ops::window_set_state(chosen, ops::face::pressed, access);
    ops::radio_select(chosen, toolkit_rules::controls, access);
    for (std::size_t i = 0; i < buttons.size(); ++i)
        shown[i]->state = form.get<KingdomsWindow>(buttons[i]).state_index;
}

void choose_radio(Widget& root, std::string_view name) {
    if (const Widget* button = find(root, name))
        choose_radio(root, static_cast<std::size_t>(button - root.children.data()));
}

namespace {

/// A console's way out, its face that turns, the first and last pictures of
/// the turn, and how long each stands.
constexpr std::string_view way_out_name = "Back";
constexpr std::size_t way_out_face = 2;
constexpr int32_t first_turn = 3;
constexpr int32_t last_turn = 0x15;
constexpr uint32_t turn_ms = 33;

/// Returns the picture of a console's way out, or null when it has none that turns.
int32_t* way_out_picture(Widget& root) {
    Widget* back = find(root, way_out_name);
    return back != nullptr && back->frames.size() > way_out_face ? &back->frames[way_out_face].frame
                                                                 : nullptr;
}

} // namespace

void WayOut::opened(Widget& root) {
    if (const int32_t* picture = way_out_picture(root))
        rest_ = *picture;
}

bool WayOut::show(Widget& root, bool waiting, uint32_t clock_ms) const {
    int32_t* picture = way_out_picture(root);
    if (picture == nullptr)
        return false;
    constexpr uint32_t turns = last_turn - first_turn + 1;
    const int32_t frame =
        waiting ? first_turn + static_cast<int32_t>(clock_ms / turn_ms % turns) : rest_;
    return std::exchange(*picture, frame) != frame;
}

bool AdBanner::show(Widget& root, int32_t pictures, uint32_t clock_ms) {
    // The game shows each picture for 900 ticks of a 30 Hz clock, and takes
    // turns among the first four.
    constexpr uint32_t picture_ms = 30'000;
    constexpr int32_t most_pictures = 4;
    Widget* strip = find(root, "AdBanner");
    if (strip == nullptr || pictures <= 0 || strip->state < 0)
        return false;
    if (!began_)
        began_ = clock_ms;
    const uint32_t turn = (clock_ms - *began_) / picture_ms;
    const auto shown = static_cast<uint32_t>(std::min(pictures, most_pictures));
    const auto picture = static_cast<int32_t>(turn == 0 ? 0 : (turn - 1) % shown);
    const auto face = static_cast<std::size_t>(strip->state);
    if (strip->frames.size() <= face)
        strip->frames.resize(face + 1);
    auto& frame = strip->frames[face];
    if (frame.gaf.text == file && frame.frame == picture)
        return false;
    frame.gaf = {static_cast<int32_t>(file.size()), std::string(file)};
    frame.sequence = {static_cast<int32_t>(sequence.size()), std::string(sequence)};
    frame.frame = picture;
    return true;
}

void label_tick(Widget& root, const Widget& tick, std::string_view name, std::string_view words) {
    constexpr int32_t gap = 19, left = 1;
    Widget label;
    label.kind = Kind::static_widget;
    label.name.text = name;
    label.x = tick.x + gap;
    label.y = tick.y;
    label.width = tick.width;
    label.height = tick.height;
    label.font.name.text = tick.font.name.text;
    caption(label, words, left);
    root.children.push_back(std::move(label));
}

void show_logo(Widget& cell, std::string_view side, int32_t colour) {
    constexpr int32_t colours = 10;
    // Each state shows the logo of its own number. The first two are no player's.
    constexpr int32_t first = 2;
    cell.state = first + (colour >= 0 && colour < colours ? colour : 0);
    cell.frames.resize(first + colours);
    auto& frame = cell.frames[static_cast<std::size_t>(cell.state)];
    frame.gaf.text = "teamlogos.gaf";
    frame.sequence.text = std::string(side) + "team";
    frame.frame = cell.state;
}

Widget* control_at(Widget& root, int32_t x, int32_t y) {
    Records form((root.children.size() + 1) * (sizeof(KingdomsWindow) + sizeof(oa_ref32)) + 1);
    const auto add = [&](const Widget& w, oa_ref32 parent) {
        const auto ref = Records::allocate(&form, sizeof(KingdomsWindow));
        auto& window = form.get<KingdomsWindow>(ref);
        window.parent = parent;
        window.enabled = w.enabled != 0 ? 1 : 0;
        window.left = w.x;
        window.top = w.y;
        window.width = w.width;
        window.height = w.height;
        return ref;
    };
    const oa_ref32 panel = add(root, 0);
    std::vector<oa_ref32> children;
    for (const Widget& w : root.children)
        children.push_back(add(w, panel));
    adopt(form, form.get<KingdomsWindow>(panel), children);
    form.desktop.hooks.context = &form;
    form.desktop.hooks.contains = [](void* p, oa_ref32 ref, int32_t column, int32_t row) {
        auto& records = *static_cast<Records*>(p);
        return window_contains(records.desktop, records.get<KingdomsWindow>(ref), column, row);
    };
    const auto* hit = window_hit(form.desktop, form.get<KingdomsWindow>(panel), x, y);
    for (std::size_t i = 0; i < children.size(); ++i)
        if (hit == &form.get<KingdomsWindow>(children[i]))
            return &root.children[i];
    return nullptr;
}

uint8_t* Records::at(void* p, oa_ref32 slot) {
    return &static_cast<Records*>(p)->bytes.at(slot);
}

oa_ref32 Records::allocate(void* p, uint32_t n) {
    auto& form = *static_cast<Records*>(p);
    if (n > form.bytes.size() - form.used)
        not_implemented("dialog storage full");
    const auto slot = form.used;
    form.used += n;
    return slot;
}

Records::Records(std::size_t size) : bytes(size) {
    desktop.store.context = this;
    desktop.store.bytes = at;
    desktop.store.allocate = allocate;
    desktop.store.name_text = [](void* p, oa_ref32 ref) {
        return reinterpret_cast<char*>(at(p, ref));
    };
    desktop.store.reference_of = [](void* p, const void* data) {
        return static_cast<oa_ref32>(
            static_cast<const uint8_t*>(data) - static_cast<Records*>(p)->bytes.data()
        );
    };
    // A slider asks this of its own parts, and none of them is an edit.
    desktop.hooks.is_class = [](void*, oa_ref32, const char*) { return false; };
}

oa_ref32 Records::text(std::string_view s) {
    const auto slot = allocate(this, static_cast<uint32_t>(s.size() + 2)) + 1;
    if (!s.empty())
        std::memcpy(at(this, slot), s.data(), s.size());
    return slot;
}

oa_ref32 Records::button(std::string_view name) {
    const auto slot = allocate(this, sizeof(KingdomsWindow));
    get<KingdomsWindow>(slot).name = text(name);
    return slot;
}

ToolkitAccess ScrollBar::access() const {
    return ToolkitAccess(form.desktop.store, form.desktop.hooks, desk);
}

KingdomsWindow& ScrollBar::part(std::size_t i) {
    if (i == 0)
        return slider.window;
    return *access().child_at(&slider.window, static_cast<int32_t>(i - 1));
}

ScrollBar::ScrollBar(std::span<Widget> items, std::size_t size) : form(size), widgets(items) {
    auto& h = form.desktop.hooks;
    h.context = this;
    h.track_pressed = [](void* p, oa_ref32 ref) {
        return static_cast<ScrollBar*>(p)->form.get<KingdomsWindow>(ref).state_index ==
               ops::face::pressed;
    };
    h.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
        const auto& w = static_cast<ScrollBar*>(p)->form.get<KingdomsWindow>(ref);
        return x >= w.left && y >= w.top && int64_t(x) - w.left < w.width &&
               int64_t(y) - w.top < w.height;
    };
    h.slider_set_value = [](void* p, oa_ref32 ref, int32_t index) {
        auto& b = *static_cast<ScrollBar*>(p);
        ops::slider_set_value(&b.form.get<KingdomsSlider>(ref), index, b.access());
    };
    h.notify = [](void* p, oa_ref32 ref, const WindowNotify* note) {
        static_cast<ScrollBar*>(p)->notify(ref, *note);
    };
    h.play_sound = [](void* p, int32_t id) {
        const auto& b = *static_cast<ScrollBar*>(p);
        if (id <= 0 || !b.sound)
            return;
        const auto handle = static_cast<std::size_t>(id);
        const auto& sounds = b.widgets[handle / ops::face::button_count].sounds;
        b.sound(b.sound_context, sounds[handle % ops::face::button_count].name.text);
    };
    auto& window = slider.window;
    std::array<oa_ref32, parts - 1> buttons{};
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        const auto ref = form.button(items[i + 1].name.text);
        auto& button = form.get<KingdomsWindow>(ref);
        button.parent = bar;
        // A handle names the control and the moment. Zero is no sound.
        const auto& sounds = items[i + 1].sounds;
        std::array<int32_t, ops::face::button_count> handles{};
        for (std::size_t slot = 0; slot < std::min(handles.size(), sounds.size()); ++slot)
            if (!sounds[slot].name.text.empty())
                handles[slot] = static_cast<int32_t>((i + 1) * handles.size() + slot);
        button.sound_begin = Records::allocate(&form, sizeof handles);
        std::memcpy(Records::at(&form, button.sound_begin), handles.data(), sizeof handles);
        buttons[i] = ref;
    }
    const auto begin = Records::allocate(&form, sizeof buttons);
    std::memcpy(Records::at(&form, begin), buttons.data(), sizeof buttons);
    window.children_begin = begin;
    window.children_end = window.children_cap = begin + sizeof buttons;
    for (std::size_t i = 0; i < parts; ++i) {
        auto& w = part(i);
        w.left = items[i].x;
        w.top = items[i].y;
        w.width = items[i].width;
        w.height = items[i].height;
        w.state_count = items[i].state_count;
        w.state_index = items[i].state;
    }
    slider.maximum = items.front().maximum;
    slider.value = items.front().value;
    slider.step = items.front().step;
    slider.repeat_delay = toolkit_rules::slider_repeat_delay;
}

void ScrollBar::notify(oa_ref32 window, const WindowNotify& note) {
    auto& target = form.get<KingdomsSlider>(window);
    const auto a = access();
    if (wrap_arrows_ && note.code == rules.activated &&
        target.window.state_index != ops::face::disabled) {
        auto* source = a.notify_source(&note);
        if (target.value == 0 && ops::window_is_named(source, "decbutton", a))
            return ops::slider_arrow(&target, target.maximum, a);
        if (target.value == target.maximum && ops::window_is_named(source, "incbutton", a))
            return ops::slider_arrow(&target, -target.maximum, a);
    }
    auto event = note;
    if (event.code == rules.dragged)
        event.value = static_cast<int32_t>(message);
    ops::slider_on_notify(&target, &event, a);
}

void ScrollBar::display() {
    widgets.front().value = slider.value;
    for (std::size_t i = 0; i < parts; ++i) {
        auto& w = part(i);
        widgets[i].x = w.left;
        widgets[i].y = w.top;
        widgets[i].state = w.state_index;
    }
}

void ScrollBar::press(std::size_t i, int x, int y, bool wrap_arrows) {
    wrap_arrows_ = wrap_arrows;
    const auto a = access();
    if (i == 0) {
        const WindowMessage msg{a.codes().left_down, 0, x, y, rules.buttons};
        ops::slider_left_down(&slider, &msg, a);
    } else
        ops::scroll_button_left_down(&part(i), toolkit_rules::controls, a);
}

void ScrollBar::move(int x, int y) {
    const auto a = access();
    auto& msg = form.get<WindowMessage>(message);
    msg = {a.codes().mouse_move, 0, x, y, rules.buttons};
    if (auto* w = a.captured()) {
        if (w == &slider.window)
            ops::slider_mouse_move(&slider, &msg, a);
        else
            (void)ops::scroll_button_mouse_move(
                w,
                &msg,
                ops::face::disabled,
                ops::face::pressed,
                ops::face::unpressed,
                rules.dragged,
                rules.buttons,
                a
            );
    }
}

uint32_t HeldPulses::due(uint32_t now_ms) {
    constexpr uint32_t pulses_per_second = 30;
    const uint64_t pulse = uint64_t{now_ms} * pulses_per_second / 1000;
    const uint64_t passed = pulse - std::exchange(pulse_, pulse);
    return static_cast<uint32_t>(std::min<uint64_t>(passed, 2));
}

void ScrollBar::pulse() {
    const auto a = access();
    if (auto* w = a.captured()) {
        if (w == &slider.window)
            ops::slider_pulse(&slider, a);
        else if (w->state_index == ops::face::pressed)
            ops::window_notify_parent(w, rules.activated, 0, a);
    }
}

void ScrollBar::release() {
    const auto a = access();
    if (auto* w = a.captured()) {
        if (w == &slider.window)
            ops::slider_left_up(&slider, a);
        else {
            const WindowMessage msg{a.codes().left_up};
            (void)ops::scroll_button_left_up(
                w, &msg, ops::face::pressed, ops::face::unpressed, rules.released, a
            );
        }
    }
    display();
}

bool ScrollBar::step(int32_t code) {
    constexpr auto keys = toolkit_rules::keys();
    if (code < keys.page_up || code > keys.down)
        return false;
    const auto a = access();
    const WindowMessage msg{a.codes().key_down, code};
    const bool taken = ops::slider_key_down(
        &slider, &msg, keys, toolkit_rules::slider_disabled_state, a.codes().key_down, a
    );
    display();
    return taken;
}

RowList::RowList(Widget& root, std::size_t place, std::size_t more, int32_t limit)
    : ScrollBar(bar_after(root, place), list_bytes(root, place, more)), box(root.children[place]),
      owner(Records::allocate(&form, sizeof(KingdomsListBox))),
      list(form.get<KingdomsListBox>(owner)) {
    auto& h = form.desktop.hooks;
    // The list asks for its slider alone.
    h.is_class = [](void* p, oa_ref32 ref, const char*) { return ref == self(p).bar; };
    h.hit_test = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
        auto& rows = self(p);
        const auto a = rows.access();
        return a.reference(ops::window_hit_test(&rows.form.get<KingdomsWindow>(ref), x, y, a));
    };
    h.list_select = [](void* p, oa_ref32, int32_t index) { self(p).select(index); };
    // A row has no place on the desktop before it joins the list.
    h.desktop_remove = [](void*, oa_ref32) {};
    h.destroy_window = [](void* p, oa_ref32 ref) {
        auto& rows = self(p);
        (void)rows.access().remove_child(&rows.list.window, &rows.form.get<KingdomsWindow>(ref));
        auto& shown = rows.box.children;
        if (!shown.empty())
            shown.erase(shown.begin(), shown.begin() + static_cast<std::ptrdiff_t>(rows.cells));
    };

    auto& window = list.window;
    window.left = box.x;
    window.top = box.y;
    window.width = box.width;
    window.height = box.height;
    window.enabled = window.hittable = true;
    const auto count = static_cast<std::size_t>(box.item_count);
    if (count != 0)
        cells = box.children.size() / count;
    const auto slots = static_cast<uint32_t>((count + more + 1) * sizeof(oa_ref32));
    window.children_begin = window.children_end = Records::allocate(&form, slots);
    window.children_cap = window.children_begin + slots;
    slider.window.name = form.text("slider");
    slider.window.parent = owner;
    slider.window.enabled = 1;
    if (slider.maximum <= 0)
        slider.maximum = toolkit_rules::slider_initial_range;
    const auto a = access();
    a.add_child(&window, &slider.window);
    for (std::size_t i = 0; i < count; ++i) {
        const Widget& cell = box.children[i * cells];
        auto& line = form.get<KingdomsWindow>(Records::allocate(&form, sizeof(KingdomsWindow)));
        line.left = box.x;
        line.top = cell.y;
        line.width = box.width;
        line.height = cell.height;
        line.enabled = cell.enabled != 0;
        line.hittable = true;
        line.parent = owner;
        a.add_child(&window, &line);
    }
    list.item_limit = limit;
    list.item_count = static_cast<int32_t>(count);
    list.first_visible = box.first_row;
    list.selection = box.selection;
    list.last_visible = box.last_row;
    list.rows_at_bottom = static_cast<uint8_t>(box.rows_at_bottom != 0);
}

KingdomsWindow& RowList::row(int32_t index) {
    return *ops::list_box_item(&list, index, access());
}

void RowList::clear() {
    box.children.clear();
    ops::list_box_clear(&list, access());
}

void RowList::insert(std::vector<Widget> row) {
    cells = row.size();
    auto& line = form.get<KingdomsWindow>(Records::allocate(&form, sizeof(KingdomsWindow)));
    line.width = box.width;
    line.height = row.front().height;
    line.hittable = true;
    for (auto& cell : row)
        box.children.push_back(std::move(cell));
    ops::list_box_insert(&list, &line, toolkit_rules::append_child, access());
}

void RowList::add_line(Widget line, std::string_view text) {
    struct Line {
        RowList& rows;
        Widget& shown;
        std::string_view text;
    } adding{*this, line, text};

    SliderChildHooks h{};
    h.context = &adding;
    h.allocate = [](void* p, uint32_t size) {
        auto& records = static_cast<Line*>(p)->rows.form;
        return &records.get<KingdomsStatic>(Records::allocate(&records, size));
    };
    h.construct = [](void*, KingdomsStatic& window) { return &window; };
    h.place = [](void* p,
                 KingdomsStatic* window,
                 int32_t left,
                 int32_t top,
                 int32_t width,
                 int32_t height,
                 int32_t,
                 uint8_t enabled) {
        auto& cell = static_cast<Line*>(p)->shown;
        window->left = cell.x = left;
        window->top = cell.y = top;
        window->width = cell.width = width;
        window->height = cell.height = height;
        window->enabled = enabled;
        window->hittable = true;
    };
    h.bind = [](void* p, KingdomsStatic&, uint32_t, int32_t alignment) {
        auto& added = *static_cast<Line*>(p);
        caption(added.shown, added.text, alignment);
    };
    h.attach = [](void* p, KingdomsListBox& owner, KingdomsStatic& window) {
        auto& added = *static_cast<Line*>(p);
        added.rows.cells = 1;
        added.rows.box.children.push_back(std::move(added.shown));
        ops::list_box_insert(&owner, &window, toolkit_rules::append_child, added.rows.access());
    };
    h.set_range = [](void* p, KingdomsListBox&, int32_t index) {
        static_cast<Line*>(p)->rows.select(index);
    };
    h.clamp = [](void* p, KingdomsListBox& owner) {
        ops::list_reveal_selection(&owner, static_cast<Line*>(p)->rows.access());
    };
    gui_add_slider_child(0, list, h);
}

void RowList::select(int32_t index) {
    ops::list_box_select(&list, index, access());
}

void RowList::show_from(int32_t index) {
    const auto a = access();
    a.set_list_top(&list, std::clamp(index, 0, std::max(0, list.item_count - 1)));
    ops::list_layout(&list, a);
    // Earlier rows may have come back into view, which the slider's range has not counted.
    ops::list_layout(&list, a);
}

int32_t RowList::row_at(int32_t x, int32_t y) {
    const auto hit = gui_first_child_hit(list, x, y, form.desktop);
    if (hit == 0)
        return -1;
    const auto* window = &form.get<KingdomsWindow>(hit);
    for (int32_t i = 0; i < list.item_count; ++i)
        if (&row(i) == window)
            return i;
    return -1;
}

void RowList::click(int32_t index) {
    const WindowNotify note{toolkit_rules::activated_code, access().reference(&row(index))};
    notify(owner, note);
}

void RowList::key(int32_t key) {
    ListSelectHooks h{};
    h.context = static_cast<ScrollBar*>(this);
    h.layout_slider = [](void* p, KingdomsListBox& rows) {
        ops::list_layout(&rows, self(p).access());
    };
    h.notice_selection = [](void*, KingdomsListBox&) {};
    h.choose = [](void* p, KingdomsListBox&, int32_t index) { self(p).select(index); };
    const WindowMessage press{ToolkitAccess::codes().key_down, key};
    (void)list_box_on_key(list, &press, h, form.desktop);
}

void RowList::display() {
    ScrollBar::display();
    widgets.front().maximum = slider.maximum;
    box.item_count = list.item_count;
    box.first_row = list.first_visible;
    box.selection = list.selection;
    box.last_row = list.last_visible;
    for (std::size_t first = 0; first < box.children.size(); first += cells) {
        const auto& line = row(static_cast<int32_t>(first / cells));
        const int32_t top = box.children[first].y;
        for (auto& cell : std::span(box.children).subspan(first, cells)) {
            cell.enabled = line.enabled;
            cell.y += (line.enabled ? line.top : box.y - line.height) - top;
        }
    }
}

void RowList::notify(oa_ref32 window, const WindowNotify& note) {
    if (window == owner)
        ops::list_on_notify(&list, &note, access());
    else
        ScrollBar::notify(window, note);
}

std::optional<int32_t> wheel_row(const Widget& box, int x, int y, int rows) {
    if (box.kind != Kind::list_box || x < box.x || y < box.y || x - box.x >= box.width ||
        y - box.y >= box.height)
        return std::nullopt;
    const int32_t page = box.last_row - box.first_row + 1;
    const int32_t last = std::max(0, box.item_count - page);
    return std::clamp(box.first_row + rows, 0, last);
}

bool wheel(Widget& panel, int x, int y, int rows) {
    for (std::size_t i = 0; i < panel.children.size(); ++i) {
        const auto first = wheel_row(panel.children[i], x, y, rows);
        if (!first)
            continue;
        RowList list(panel, i);
        list.show_from(*first);
        list.display();
        return true;
    }
    return false;
}

std::span<Widget> slider_at(Widget& root, std::size_t hit) {
    const auto items = std::span(root.children);
    for (std::size_t back = 0; back < ScrollBar::parts && back <= hit; ++back)
        if (const auto first = hit - back; items[first].kind == formats::gui::Kind::slider)
            return items.size() - first < ScrollBar::parts ? std::span<Widget>{}
                                                           : items.subspan(first, ScrollBar::parts);
    return {};
}

void place_slider(Widget& root, int maximum, int position, std::string_view name, bool enabled) {
    auto* track = find(root, name);
    if (!track)
        return;
    auto items = std::span(root.children).subspan(track - root.children.data());
    if (items.size() < ScrollBar::parts)
        return;
    track->maximum = maximum;
    ScrollBar b(items.first(ScrollBar::parts));
    const auto a = b.access();
    if (enabled && maximum > 0)
        ops::slider_enable(&b.slider.window, a);
    else
        ops::slider_disable(&b.slider.window, a);
    const bool reversed = ops::slider_reversed(&b.slider.window, a);
    // When a list fits there is no travel and its thumb rests at the top.
    if (maximum > 0)
        ops::slider_set_index(&b.slider, reversed ? maximum - position : position, a);
    else {
        b.slider.value = 0;
        auto* thumb = ops::window_find_named(&b.slider.window, "sbutton", nullptr, a);
        if (thumb)
            thumb->top = ops::slider_track(&b.slider.window, a).low - thumb->height / 2;
    }
    b.display();
}

std::vector<uint16_t>
progress_fill(const Widget& bar, int32_t value, int32_t range, Brush brush, uint16_t clear) {
    struct Picture {
        int32_t columns{}, rows{};
        std::vector<uint16_t> samples;
    } picture{bar.width, bar.height, {}};

    picture.samples.assign(
        static_cast<std::size_t>(std::max(0, bar.width)) *
            static_cast<std::size_t>(std::max(0, bar.height)),
        clear
    );
    DesktopRecords records{};
    records.hooks.context = &picture;
    records.hooks.create_color = [](void*, uint8_t r, uint8_t g, uint8_t b, uint8_t) -> int32_t {
        return present::palette::pack_sample(r, g, b);
    };
    records.hooks.release_color = [](void*, int32_t) {};
    records.hooks.fill_color =
        [](void* p, int32_t x, int32_t y, int32_t width, int32_t height, int32_t sample) {
            auto& shown = *static_cast<Picture*>(p);
            const int32_t right = std::min(shown.columns, x + width);
            const int32_t bottom = std::min(shown.rows, y + height);
            for (int32_t row = std::max(0, y); row < bottom; ++row)
                for (int32_t column = std::max(0, x); column < right; ++column)
                    shown.samples[static_cast<std::size_t>(row * shown.columns + column)] =
                        static_cast<uint16_t>(sample);
        };
    KingdomsProgress record{};
    record.window.width = bar.width;
    record.window.height = bar.height;
    record.window.enabled = 1;
    record.window.brush_id = -1;
    record.value = value;
    record.range = range;
    record.reverse = bar.reverse != 0 ? 1 : 0;
    gui_set_brush(records, record.window, brush.red, brush.green, brush.blue, brush.opacity);
    (void)ops::progress_draw(&record, ToolkitAccess(records.store, records.hooks, records.desktop));
    return std::move(picture.samples);
}

int32_t line_room(const Widget& control, const std::string& text, const TextMeasure& measure) {
    return control.width - 2 * control.inset - measure(control, text);
}

std::string shortened_line(const Widget& control, std::string text, const TextMeasure& measure) {
    while (measure && !text.empty() && line_room(control, text, measure) <= 0)
        text.resize(oa::base::text::whole_characters(text, text.size() - 1));
    return text;
}

} // namespace oa::kingdoms::ui::gui::panel
