// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared window operations on two records whose fields sit at different
// offsets, and on a toolkit window that still uses its own span and keys.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "oa/boneyards/toolkit.hpp"

namespace {

namespace by = oa::boneyards;

int g_failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

/// A packed window: rectangle, flag, parent, name, state, slider delay, grid.
struct Packed {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    uint8_t shown{};
    Packed* parent{};
    char* name{};
    int32_t state{};
    int32_t state_count{};
    int32_t repeat_delay{};
    int32_t cell_width{};
    int32_t cell_height{};
    int32_t rows{};
    int32_t columns{};
    int32_t length{};
    int32_t text_width{};
    Packed* children[4]{};
    int32_t child_count{};
};

/// The same fields in another order, with gaps, so the stride and every
/// offset differ from Packed.
struct Spread {
    int32_t columns{};
    uint8_t before_rows[9]{};
    int32_t rows{};
    int32_t text_width{};
    uint8_t before_length[3]{};
    int32_t length{};
    int32_t cell_height{};
    uint8_t before_cell_width[6]{};
    int32_t cell_width{};
    uint8_t before_delay[4]{};
    int32_t repeat_delay{};
    uint8_t before_count[5]{};
    int32_t state_count{};
    int32_t state{};
    char* name{};
    uint8_t before_parent[7]{};
    Spread* parent{};
    uint8_t shown{};
    uint8_t before_height[4]{};
    int32_t height{};
    int32_t width{};
    uint8_t before_y[8]{};
    int32_t y{};
    int32_t x{};
    Spread* children[2]{};
    int32_t child_count{};
};

template <class Record>
by::WindowGeometry<Record> geometry_of() {
    return {&Record::x, &Record::y, &Record::width, &Record::height};
}

template <class Record>
by::GridShape<Record> grid_of() {
    return {&Record::cell_width, &Record::cell_height, &Record::rows, &Record::columns};
}

by::KeyCodes shifted_keys(int32_t delta) {
    const by::KeyCodes base = by::toolkit_keys();
    by::KeyCodes keys = base;
    keys.backspace += delta;
    keys.tab += delta;
    keys.enter += delta;
    keys.escape += delta;
    keys.del += delta;
    keys.home += delta;
    keys.end += delta;
    keys.page_up += delta;
    keys.page_down += delta;
    keys.left += delta;
    keys.up += delta;
    keys.right += delta;
    keys.down += delta;
    keys.f6 += delta;
    keys.shift += delta;
    keys.control += delta;
    keys.alt += delta;
    keys.system += delta;
    return keys;
}

template <class Record>
void check_geometry(int32_t span) {
    Record record{};
    by::store_rect(record, geometry_of<Record>(), 10, 20, 14, 23, span);
    check(record.x == 10 && record.y == 20, "rect origin");
    check(record.width == 14 - 10 + span && record.height == 23 - 20 + span, "rect span");
    by::store_width(record, geometry_of<Record>(), 7);
    by::store_height(record, geometry_of<Record>(), 8);
    check(record.width == 7 && record.height == 8, "width and height");
    by::store_size(record, geometry_of<Record>(), 3, 4);
    check(record.width == 3 && record.height == 4, "size");
    check(by::contains_rect(record, geometry_of<Record>(), 0, 0) == false, "outside");
    record.x = 0;
    record.y = 0;
    record.width = 10;
    record.height = 10;
    check(by::contains_rect(record, geometry_of<Record>(), 10, 10), "far edge is inside");
    check(!by::contains_rect(record, geometry_of<Record>(), 11, 10), "past the far edge");
}

template <class Record>
void check_shown_and_name() {
    Record root{};
    Record child{};
    root.shown = 1;
    child.shown = 1;
    child.parent = &root;
    check(by::shown_with_ancestors(&child, &Record::shown, &Record::parent), "shown child");
    root.shown = 0;
    check(!by::shown_with_ancestors(&child, &Record::shown, &Record::parent), "hidden parent");
    root.shown = 1;
    child.shown = 0;
    check(!by::shown_with_ancestors(&child, &Record::shown, &Record::parent), "hidden child");
    by::replace_name(child, &Record::name, "gate");
    check(child.name != nullptr && std::strcmp(child.name, "gate") == 0, "name copied");
    by::replace_name(child, &Record::name, nullptr);
    check(std::strcmp(child.name, "gate") == 0, "null name keeps the current one");
    std::free(child.name);
    child.name = nullptr;
}

template <class Record>
void check_state_delay_and_move() {
    Record record{};
    record.state_count = 3;
    record.state = 1;
    by::store_state_index(record, &Record::state, &Record::state_count, 2);
    check(record.state == 2, "state in range");
    by::store_state_index(record, &Record::state, &Record::state_count, 3);
    check(record.state == 2, "state past the count stays");
    by::store_repeat_delay(record, &Record::repeat_delay, 30);
    check(record.repeat_delay == 30, "repeat delay is the caller's");
    record.x = 0;
    record.y = 0;
    record.width = 20;
    record.height = 10;
    int32_t x1 = 0;
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    by::top_level_limits(record, geometry_of<Record>(), 100, 80, 5, &x1, &y1, &x2, &y2);
    check(x1 == 5 - 20 && y1 == 5 - 10, "top-level margin uses the record's size");
    check(x2 == 100 - 5 + 20 && y2 == 80 - 5 + 10, "top-level far limit");
    int32_t dx = -100;
    int32_t dy = 200;
    by::clamp_move_delta(record, geometry_of<Record>(), dx, dy, x1, y1, x2, y2);
    check(dx == x1 - record.x && dy == (y2 - record.y) - record.height, "clamped delta");
    by::place_clamped(record, geometry_of<Record>(), -40, 90, 0, 0, 30, 40);
    check(record.x == 0 && record.y == 40 - record.height, "clamped place");
}

template <class Record, class Gate, class Count, class Nth>
Record* ask_last(
    Record* child, int32_t x, int32_t y, const Gate& gate, const Count& count, const Nth& nth
) {
    const auto ask = [&](Record* next, int32_t nx, int32_t ny) {
        return ask_last(next, nx, ny, gate, count, nth);
    };
    return by::child_at_over(
        child, x, y, gate, by::ChildMiss::self, by::HitOrder::last, count, nth, ask
    );
}

template <class Record>
void check_hit(Record* root, Record* early, Record* late) {
    root->shown = 1;
    root->x = 0;
    root->y = 0;
    root->width = 40;
    root->height = 40;
    root->child_count = 2;
    root->children[0] = early;
    root->children[1] = late;
    early->shown = 1;
    early->x = 0;
    early->y = 0;
    early->width = 10;
    early->height = 10;
    early->child_count = 0;
    late->shown = 1;
    late->x = 0;
    late->y = 0;
    late->width = 10;
    late->height = 10;
    late->child_count = 0;
    auto shown = [](const Record* record) {
        return by::shown_with_ancestors(record, &Record::shown, &Record::parent);
    };
    auto contains = [](Record* record, int32_t x, int32_t y) {
        return by::contains_rect(*record, geometry_of<Record>(), x, y);
    };
    auto count = [](const Record* record) { return record->child_count; };
    auto nth = [](Record* record, int32_t index) { return record->children[index]; };
    Record* deep = by::deepest_hit(root, 1, 1, shown, contains, count, nth);
    check(deep == late, "the later child wins a deep hit");
    auto gate = [&](Record* record, int32_t x, int32_t y) {
        return shown(record) && contains(record, x, y);
    };
    auto ask = [&](Record* child, int32_t x, int32_t y) {
        return ask_last(child, x, y, gate, count, nth);
    };
    Record* first = by::child_at_over(
        root, 1, 1, gate, by::ChildMiss::null, by::HitOrder::first, count, nth, ask
    );
    Record* last = by::child_at_over(
        root, 1, 1, gate, by::ChildMiss::self, by::HitOrder::last, count, nth, ask
    );
    check(first == early, "the first child hit can win");
    check(last == late, "the last child hit can win");
    Record* miss = by::child_at_over(
        root, 100, 100, gate, by::ChildMiss::null, by::HitOrder::first, count, nth, ask
    );
    check(miss == nullptr, "a miss can return null");
}

void check_keys_and_press() {
    const by::KeyCodes toolkit = by::toolkit_keys();
    const by::KeyCodes shifted = shifted_keys(1);
    check(by::nav_command(toolkit.left, toolkit) == by::NavCommand::left, "toolkit left");
    check(
        by::nav_command(toolkit.left, shifted) == by::NavCommand::page_down,
        "a shifted table reads the old left as its page down"
    );
    check(by::nav_command(shifted.left, shifted) == by::NavCommand::left, "shifted left");
    check(
        shifted.del == toolkit.del + 1 && shifted.system == toolkit.system + 1, "span moved by one"
    );
    check(by::key_in_nav_span(shifted.f6, shifted), "shifted f6 is still in the span");
    check(!by::key_in_nav_span(toolkit.del, shifted), "the old del is outside the shifted span");
    check(by::focus_axis(shifted.down, shifted) == by::FocusAxis::down, "shifted down");
    const by::TextKeyOptions hold{
        .skip_when_disabled = true, .hold_composition = true, .disabled = false, .composing = true
    };
    check(
        by::text_key_gate(shifted.left, shifted, hold) == by::TextKeyGate::hold, "composition holds"
    );
    check(
        by::text_key_gate(shifted.escape, shifted, hold) == by::TextKeyGate::handle,
        "escape leaves a composition"
    );
    const by::TextKeyOptions disabled{
        .skip_when_disabled = true, .hold_composition = true, .disabled = true, .composing = true
    };
    check(
        by::text_key_gate(shifted.left, shifted, disabled) == by::TextKeyGate::pass,
        "disabled passes"
    );
    const by::TextKeyOptions open{
        .skip_when_disabled = false, .hold_composition = false, .disabled = true, .composing = true
    };
    check(
        by::text_key_gate(shifted.left, shifted, open) == by::TextKeyGate::handle,
        "gates can be off"
    );
    const by::EncodedKey byte = by::encode_key_byte(0x141);
    check(byte.count == 1 && byte.bytes[0] == 'A', "a byte key keeps the low eight bits");

    Spread spread{};
    spread.state = 3;
    static constexpr int32_t pressed[] = {1, 3};
    const by::PressRule rule{pressed, 2, 4};
    int32_t release = 0;
    check(by::take_press_release(spread, &Spread::state, rule, release), "state 3 is pressed");
    check(release == 4, "release state is the caller's");
    spread.state = 2;
    check(!by::take_press_release(spread, &Spread::state, rule, release), "state 2 is not pressed");
}

template <class Record>
void check_grid_and_trim() {
    Record grid{};
    grid.rows = 2;
    grid.columns = 3;
    grid.cell_width = 10;
    grid.cell_height = 5;
    int32_t placed = 0;
    int32_t last_x = -1;
    int32_t last_y = -1;
    by::place_grid_cells(grid, grid_of<Record>(), 100, 200, [&](const by::CellPlace& place) {
        if (placed == 0) {
            check(
                place.x == 100 && place.y == 200 && place.width == 10 && place.height == 5,
                "first cell"
            );
        }
        last_x = place.x;
        last_y = place.y;
        ++placed;
    });
    check(placed == 6, "columns are the outer loop");
    check(last_x == 100 + 20 && last_y == 200 + 5, "last cell is the bottom of the last column");
    grid.rows = 0;
    int32_t skipped = 0;
    by::place_grid_cells(grid, grid_of<Record>(), 0, 0, [&](const by::CellPlace&) { ++skipped; });
    check(skipped == 0, "no cells when a count is zero");

    Record text{};
    text.length = 4;
    text.text_width = 9;
    int32_t shrinks = 0;
    by::trim_while(
        [&] { return text.text_width > 5 && text.length > 0; },
        [&] {
            --text.length;
            text.text_width -= 2;
            ++shrinks;
        }
    );
    check(text.length == 2 && shrinks == 2, "a guarded trim stops when the text fits");
    text.length = 2;
    text.text_width = 8;
    shrinks = 0;
    by::trim_while(
        [&] { return text.text_width > 5; },
        [&] {
            if (text.length > 0) {
                --text.length;
            }
            text.text_width = 5;
            ++shrinks;
        }
    );
    check(shrinks == 1 && text.length == 1, "an unguarded trim is the caller's test");
}

void check_toolkit_window() {
    by::Window window{};
    window.ops = &by::k_window_ops;
    window.visible = 1;
    by::window_set_rect(&window, by::Rect32{10, 20, 14, 23});
    check(window.x == 10 && window.y == 20, "toolkit rect origin");
    check(window.width == 5 && window.height == 4, "toolkit rect adds one");
    by::store_rect(window, by::boneyards_window_geometry(), 10, 20, 14, 23, 0);
    check(window.width == 4 && window.height == 3, "the same window can store a raw difference");
    check(by::window_hit_test(&window, 10, 20) == &window, "toolkit hit uses the window");
    check(by::window_hit_test(&window, 20, 20) == nullptr, "toolkit hit misses past the edge");
    by::window_set_name(&window, "kept");
    check(window.name != nullptr && std::strcmp(window.name, "kept") == 0, "toolkit name");
    std::free(window.name);
    window.name = nullptr;
}

} // namespace

int main() {
    static_assert(sizeof(Packed) != sizeof(Spread));
    static_assert(offsetof(Packed, x) != offsetof(Spread, x));
    static_assert(offsetof(Packed, y) != offsetof(Spread, y));
    static_assert(offsetof(Packed, width) != offsetof(Spread, width));
    static_assert(offsetof(Packed, height) != offsetof(Spread, height));
    static_assert(offsetof(Packed, shown) != offsetof(Spread, shown));
    static_assert(offsetof(Packed, parent) != offsetof(Spread, parent));
    static_assert(offsetof(Packed, name) != offsetof(Spread, name));
    static_assert(offsetof(Packed, state) != offsetof(Spread, state));
    static_assert(offsetof(Packed, rows) != offsetof(Spread, rows));
    static_assert(offsetof(Packed, columns) != offsetof(Spread, columns));
    static_assert(offsetof(Packed, repeat_delay) != offsetof(Spread, repeat_delay));

    check_geometry<Packed>(1);
    check_geometry<Spread>(0);
    check_shown_and_name<Packed>();
    check_shown_and_name<Spread>();
    check_state_delay_and_move<Packed>();
    check_state_delay_and_move<Spread>();
    Packed packed_root{};
    Packed packed_early{};
    Packed packed_late{};
    check_hit(&packed_root, &packed_early, &packed_late);
    Spread spread_root{};
    Spread spread_early{};
    Spread spread_late{};
    check_hit(&spread_root, &spread_early, &spread_late);
    check_keys_and_press();
    check_grid_and_trim<Packed>();
    check_grid_and_trim<Spread>();
    check_toolkit_window();

    if (g_failures != 0) {
        std::fprintf(stderr, "%d checks failed\n", g_failures);
        return 1;
    }
    return 0;
}
