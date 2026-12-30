// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared window operations on two record shapes. One keeps native pointers.
// The other is packed, its integers are unaligned, and its parent, name and
// children are 32-bit slots. Neither shape is a toolkit window.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "oa/ui/toolkit/records.hpp"

namespace {

namespace by = oa::ui::toolkit;

int g_failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

/// Native pointers, with gaps so no offset matches the packed record.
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
    Spread* children[4]{};
    int32_t child_count{};
};

/// Packed like a caller that stores slots. The leading byte puts every
/// integer off a 4-byte boundary.
#pragma pack(push, 1)

struct Slots {
    uint8_t lead{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    uint8_t shown{};
    uint32_t parent_slot{};
    uint32_t name_slot{};
    int32_t state{};
    int32_t state_count{};
    int32_t repeat_delay{};
    int32_t cell_width{};
    int32_t cell_height{};
    int32_t rows{};
    int32_t columns{};
    int32_t length{};
    int32_t text_width{};
    uint32_t child_slots[4]{};
    int32_t child_count{};
};

#pragma pack(pop)

Slots* g_slots[8]{};
char* g_names[8]{};
uint32_t g_next_slot = 0;

uint32_t enroll(Slots* record) {
    const uint32_t id = ++g_next_slot;
    g_slots[id] = record;
    return id;
}

struct SpreadAccess {
    int32_t x(const Spread& self) const { return self.x; }

    int32_t y(const Spread& self) const { return self.y; }

    int32_t width(const Spread& self) const { return self.width; }

    int32_t height(const Spread& self) const { return self.height; }

    void set_x(Spread& self, int32_t value) const { self.x = value; }

    void set_y(Spread& self, int32_t value) const { self.y = value; }

    void set_width(Spread& self, int32_t value) const { self.width = value; }

    void set_height(Spread& self, int32_t value) const { self.height = value; }

    Spread* parent(const Spread* self) const { return self->parent; }

    uint8_t shown(const Spread* self) const { return self->shown; }

    char* name(const Spread& self) const { return self.name; }

    void set_name(Spread& self, char* value) const { self.name = value; }

    int32_t state(const Spread& self) const { return self.state; }

    int32_t state_count(const Spread& self) const { return self.state_count; }

    void set_state(Spread& self, int32_t value) const { self.state = value; }

    void set_repeat_delay(Spread& self, int32_t value) const { self.repeat_delay = value; }

    int32_t rows(const Spread& self) const { return self.rows; }

    int32_t columns(const Spread& self) const { return self.columns; }

    int32_t cell_width(const Spread& self) const { return self.cell_width; }

    int32_t cell_height(const Spread& self) const { return self.cell_height; }
};

struct SlotAccess {
    int32_t x(const Slots& self) const { return self.x; }

    int32_t y(const Slots& self) const { return self.y; }

    int32_t width(const Slots& self) const { return self.width; }

    int32_t height(const Slots& self) const { return self.height; }

    void set_x(Slots& self, int32_t value) const { self.x = value; }

    void set_y(Slots& self, int32_t value) const { self.y = value; }

    void set_width(Slots& self, int32_t value) const { self.width = value; }

    void set_height(Slots& self, int32_t value) const { self.height = value; }

    Slots* parent(const Slots* self) const {
        return self->parent_slot == 0 ? nullptr : g_slots[self->parent_slot];
    }

    uint8_t shown(const Slots* self) const { return self->shown; }

    char* name(const Slots& self) const {
        return self.name_slot == 0 ? nullptr : g_names[self.name_slot];
    }

    void set_name(Slots& self, char* value) const {
        if (self.name_slot == 0) {
            self.name_slot = ++g_next_slot;
        }
        g_names[self.name_slot] = value;
    }

    int32_t state(const Slots& self) const { return self.state; }

    int32_t state_count(const Slots& self) const { return self.state_count; }

    void set_state(Slots& self, int32_t value) const { self.state = value; }

    void set_repeat_delay(Slots& self, int32_t value) const { self.repeat_delay = value; }

    int32_t rows(const Slots& self) const { return self.rows; }

    int32_t columns(const Slots& self) const { return self.columns; }

    int32_t cell_width(const Slots& self) const { return self.cell_width; }

    int32_t cell_height(const Slots& self) const { return self.cell_height; }
};

/// A made-up key table whose del through system are one contiguous span.
constexpr by::KeyCodes sample_keys() {
    return {
        .backspace = 8,
        .tab = 9,
        .enter = 13,
        .escape = 27,
        .del = 0x18D,
        .home = 0x18E,
        .end = 0x18F,
        .page_up = 0x190,
        .page_down = 0x191,
        .left = 0x192,
        .up = 0x193,
        .right = 0x194,
        .down = 0x195,
        .f6 = 0x196,
        .shift = 0x197,
        .control = 0x198,
        .alt = 0x199,
        .system = 0x19A,
    };
}

by::KeyCodes shifted_keys(int32_t delta) {
    by::KeyCodes keys = sample_keys();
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

template <class Record, class Access>
void check_geometry(Record& record, int32_t span, const Access& access) {
    by::store_rect(record, 10, 20, 14, 23, span, access);
    check(access.x(record) == 10 && access.y(record) == 20, "rect origin");
    check(
        access.width(record) == 14 - 10 + span && access.height(record) == 23 - 20 + span,
        "rect span"
    );
    by::store_width(record, 7, access);
    by::store_height(record, 8, access);
    check(access.width(record) == 7 && access.height(record) == 8, "width and height");
    by::store_size(record, 3, 4, access);
    check(access.width(record) == 3 && access.height(record) == 4, "size");
    check(by::contains_rect(record, 0, 0, access) == false, "outside");
    access.set_x(record, 0);
    access.set_y(record, 0);
    access.set_width(record, 10);
    access.set_height(record, 10);
    check(by::contains_rect(record, 10, 10, access), "far edge is inside");
    check(!by::contains_rect(record, 11, 10, access), "past the far edge");
}

template <class Record, class Access, class Link>
void check_shown_and_name(const Access& access, Link link) {
    Record root{};
    Record child{};
    root.shown = 1;
    child.shown = 1;
    link(root, child);
    check(by::shown_with_ancestors(&child, access), "shown child");
    root.shown = 0;
    check(!by::shown_with_ancestors(&child, access), "hidden parent");
    root.shown = 1;
    child.shown = 0;
    check(!by::shown_with_ancestors(&child, access), "hidden child");
    by::replace_name(child, "gate", access);
    check(
        access.name(child) != nullptr && std::strcmp(access.name(child), "gate") == 0, "name copied"
    );
    by::replace_name(child, nullptr, access);
    check(std::strcmp(access.name(child), "gate") == 0, "null name keeps the current one");
    std::free(access.name(child));
    access.set_name(child, nullptr);
}

template <class Record, class Access>
void check_state_delay_and_move(Record& record, const Access& access) {
    access.set_x(record, 0);
    record.state_count = 3;
    record.state = 1;
    by::store_state_index(record, 0, access);
    check(record.state == 0, "state 0 is stored");
    by::store_state_index(record, 2, access);
    check(record.state == 2, "state in range");
    by::store_state_index(record, 3, access);
    check(record.state == 2, "state past the count stays");
    by::store_state_index(record, -1, access);
    check(record.state == 2, "a negative state stays");
    by::store_repeat_delay(record, 30, access);
    check(record.repeat_delay == 30, "repeat delay is the caller's");
    record.x = 10;
    record.y = 10;
    record.width = 20;
    record.height = 10;
    int32_t x1 = 0;
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    by::top_level_limits(record, 100, 80, 5, &x1, &y1, &x2, &y2, access);
    check(x1 == 5 - 20 && y1 == 5 - 10, "top-level margin uses the record's size");
    check(x2 == 100 - 5 + 20 && y2 == 80 - 5 + 10, "top-level far limit");
    int32_t dx = -100;
    int32_t dy = -100;
    by::clamp_move_delta(record, dx, dy, x1, y1, x2, y2, access);
    check(dx == x1 - record.x, "horizontal clamp subtracts the record's x");
    check(dy == y1 - record.y, "vertical clamp subtracts the record's y");
    dx = 1000;
    dy = 1000;
    by::clamp_move_delta(record, dx, dy, x1, y1, x2, y2, access);
    check(dx == (x2 - record.x) - record.width, "horizontal clamp subtracts the width");
    check(dy == (y2 - record.y) - record.height, "vertical clamp subtracts the height");
    record.width = 10;
    record.height = 8;
    by::place_clamped(record, 40, 90, 0, 0, 30, 40, access);
    check(record.x == 30 - record.width, "clamped place keeps the width inside the right limit");
    check(record.y == 40 - record.height, "clamped place keeps the height inside the bottom limit");
    by::parent_limits(10, 20, 30, 40, &x1, &y1, &x2, &y2);
    check(x1 == 10 && y1 == 20, "parent limits start at the parent's origin");
    check(x2 == 10 + 30, "parent right limit adds the parent's x");
    check(y2 == 20 + 40, "parent bottom limit adds the parent's y");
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

template <class Record, class Access, class Count, class Nth>
void check_hit(
    Record* root, Record* early, Record* late, const Access& access, Count count, Nth nth
) {
    root->shown = 1;
    root->x = 0;
    root->y = 0;
    root->width = 40;
    root->height = 40;
    early->shown = 1;
    early->x = 0;
    early->y = 0;
    early->width = 10;
    early->height = 10;
    late->shown = 0;
    late->x = 0;
    late->y = 0;
    late->width = 10;
    late->height = 10;
    auto shown = [&](const Record* record) { return by::shown_with_ancestors(record, access); };
    auto contains = [&](Record* record, int32_t x, int32_t y) {
        return by::contains_rect(*record, x, y, access);
    };
    Record* deep = by::deepest_hit(root, 1, 1, shown, contains, count, nth);
    check(deep == early, "a hidden later child does not win");
    root->shown = 0;
    check(
        by::deepest_hit(root, 1, 1, shown, contains, count, nth) == nullptr, "a hidden root misses"
    );
    root->shown = 1;
    late->shown = 1;
    deep = by::deepest_hit(root, 1, 1, shown, contains, count, nth);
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
    const by::KeyCodes sample = sample_keys();
    const by::KeyCodes shifted = shifted_keys(1);
    check(by::nav_command(sample.tab, sample) == by::NavCommand::tab, "tab");
    check(by::nav_command(sample.home, sample) == by::NavCommand::home, "home");
    check(by::nav_command(sample.end, sample) == by::NavCommand::end, "end");
    check(by::nav_command(sample.page_up, sample) == by::NavCommand::page_up, "page up");
    check(by::nav_command(sample.page_down, sample) == by::NavCommand::page_down, "page down");
    check(by::nav_command(sample.left, sample) == by::NavCommand::left, "left");
    check(
        by::nav_command(sample.left, shifted) == by::NavCommand::page_down,
        "a shifted table reads the old left as its page down"
    );
    check(by::nav_command(shifted.left, shifted) == by::NavCommand::left, "shifted left");
    check(by::key_in_nav_span(sample.del, sample), "del is inside the span");
    check(by::key_in_nav_span(sample.system, sample), "system is inside the span");
    check(!by::key_in_nav_span(sample.del - 1, sample), "before del is outside");
    check(!by::key_in_nav_span(sample.system + 1, sample), "after system is outside");
    check(by::focus_axis(sample.up, sample) == by::FocusAxis::up, "up");
    check(by::focus_axis(sample.down, sample) == by::FocusAxis::down, "down");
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
    const by::EncodedKey byte = by::encode_key_byte(0x141);
    check(byte.count == 1 && byte.bytes[0] == 'A', "a byte key keeps the low eight bits");

    Spread spread{};
    spread.state = 3;
    static constexpr int32_t pressed[] = {1, 3};
    const by::PressRule rule{pressed, 2, 4};
    int32_t release = 0;
    check(by::take_press_release(spread.state, rule, release), "state 3 is pressed");
    check(release == 4, "release state is the caller's");
    spread.state = 2;
    check(!by::take_press_release(spread.state, rule, release), "state 2 is not pressed");
    spread.state = 1;
    check(by::take_press_release(spread.state, rule, release), "state 1 is pressed");
}

template <class Record, class Access>
void check_grid_and_trim(Record& grid, const Access& access) {
    grid.rows = 2;
    grid.columns = 3;
    grid.cell_width = 10;
    grid.cell_height = 5;
    int32_t placed = 0;
    int32_t second_x = -1;
    int32_t second_y = -1;
    const bool ran = by::place_grid_cells(grid, 100, 200, access, [&](const by::CellPlace& place) {
        if (placed == 1) {
            second_x = place.x;
            second_y = place.y;
        }
        ++placed;
    });
    check(ran, "a full grid is placed");
    check(placed == 6, "six cells");
    check(
        second_x == 100 && second_y == 200 + 5,
        "the second cell is the next row of the first column"
    );
    grid.rows = 0;
    int32_t skipped = 0;
    const bool rows_refused =
        by::place_grid_cells(grid, 0, 0, access, [&](const by::CellPlace&) { ++skipped; });
    check(!rows_refused && skipped == 0, "zero rows are refused");
    grid.rows = 2;
    grid.cell_width = 0;
    skipped = 0;
    const bool width_refused =
        by::place_grid_cells(grid, 0, 0, access, [&](const by::CellPlace&) { ++skipped; });
    check(!width_refused && skipped == 0, "zero cell width is refused");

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
}

void check_spread_hit() {
    Spread root{};
    Spread early{};
    Spread late{};
    root.child_count = 2;
    root.children[0] = &early;
    root.children[1] = &late;
    early.parent = &root;
    late.parent = &root;
    check_hit(
        &root,
        &early,
        &late,
        SpreadAccess{},
        [](const Spread* record) { return record->child_count; },
        [](Spread* record, int32_t index) { return record->children[index]; }
    );
}

void check_slot_hit() {
    g_next_slot = 0;
    Slots root{};
    Slots early{};
    Slots late{};
    const uint32_t root_id = enroll(&root);
    const uint32_t early_id = enroll(&early);
    const uint32_t late_id = enroll(&late);
    root.child_count = 2;
    root.child_slots[0] = early_id;
    root.child_slots[1] = late_id;
    early.parent_slot = root_id;
    late.parent_slot = root_id;
    check_hit(
        &root,
        &early,
        &late,
        SlotAccess{},
        [](const Slots* record) { return record->child_count; },
        [](Slots* record, int32_t index) { return g_slots[record->child_slots[index]]; }
    );
}

} // namespace

int main() {
    static_assert(sizeof(Spread) != sizeof(Slots));
    static_assert(offsetof(Slots, x) % 4 != 0);
    static_assert(offsetof(Slots, y) % 4 != 0);
    static_assert(offsetof(Slots, state) % 4 != 0);
    static_assert(offsetof(Slots, parent_slot) % 4 != 0);
    static_assert(offsetof(Spread, parent) != offsetof(Slots, parent_slot));
    static_assert(offsetof(Spread, x) != offsetof(Slots, x));

    Spread spread{};
    Slots slots{};
    check_geometry(spread, 0, SpreadAccess{});
    check_geometry(slots, 1, SlotAccess{});
    check_shown_and_name<Spread>(SpreadAccess{}, [](Spread& root, Spread& child) {
        child.parent = &root;
    });
    g_next_slot = 0;
    check_shown_and_name<Slots>(SlotAccess{}, [](Slots& root, Slots& child) {
        const uint32_t root_id = enroll(&root);
        enroll(&child);
        child.parent_slot = root_id;
    });
    check_state_delay_and_move(spread, SpreadAccess{});
    check_state_delay_and_move(slots, SlotAccess{});
    check_spread_hit();
    check_slot_hit();
    check_keys_and_press();
    check_grid_and_trim(spread, SpreadAccess{});
    check_grid_and_trim(slots, SlotAccess{});

    if (g_failures != 0) {
        std::fprintf(stderr, "%d checks failed\n", g_failures);
        return 1;
    }
    return 0;
}
