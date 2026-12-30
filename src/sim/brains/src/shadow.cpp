// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/brains/shadow.hpp"
#include "oa/sim/brains/detail/shadow_names.hpp"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <exception>
#include <new>

namespace oa::sim::brains {
namespace {
constexpr uint32_t marker_limit = 32;

bool grow_entries(CallLog& log) noexcept {
    const uint32_t next = log.capacity == 0 ? 8u : log.capacity * 2u;
    if (next < log.capacity)
        return false;
    auto* items = new (std::nothrow) LogEntry[next];
    if (items == nullptr)
        return false;
    for (uint32_t index = 0; index < log.count; ++index)
        items[index] = log.items[index];
    delete[] log.items;
    log.items = items;
    log.capacity = next;
    return true;
}

uint32_t bit_of(const char* name, SectionNames names) noexcept {
    if (name == nullptr)
        return 0;
    for (uint32_t index = 0; index < names.size(); ++index) {
        if (same_name(name, names[index]))
            return 1u << index;
    }
    return 0;
}

bool masked(uint32_t mask, const char* name, SectionNames names) noexcept {
    return (mask & bit_of(name, names)) != 0;
}

bool same_entry(const LogEntry& left, const LogEntry& right) noexcept {
    if (left.kind != right.kind || left.slot != right.slot || left.extra != right.extra)
        return false;
    if (left.x != right.x || left.y != right.y || left.z != right.z)
        return false;
    if (left.count != right.count || left.bound != right.bound || left.value != right.value)
        return false;
    if (left.flag != right.flag || left.fire != right.fire)
        return false;
    return same_name(left.name, right.name);
}

bool skip_entry(LogKind kind) noexcept {
    return kind == LogKind::resync || kind == LogKind::stance || kind == LogKind::section;
}

uint32_t next_marker(const CallLog& log, uint32_t after) noexcept {
    for (uint32_t index = after; index < log.count; ++index) {
        if (log.items[index].kind == LogKind::section)
            return index;
    }
    return log.count;
}

bool range_equal(
    const CallLog& left,
    uint32_t left_at,
    uint32_t left_end,
    const CallLog& right,
    uint32_t right_at,
    uint32_t right_end
) noexcept {
    while (true) {
        while (left_at < left_end && skip_entry(left.items[left_at].kind))
            ++left_at;
        while (right_at < right_end && skip_entry(right.items[right_at].kind))
            ++right_at;
        if (left_at >= left_end && right_at >= right_end)
            return true;
        if (left_at >= left_end || right_at >= right_end)
            return false;
        if (!same_entry(left.items[left_at], right.items[right_at]))
            return false;
        ++left_at;
        ++right_at;
    }
}

bool find_nth(const CallLog& log, const char* name, uint32_t nth, uint32_t* index) noexcept {
    uint32_t seen = 0;
    for (uint32_t cursor = 0; cursor < log.count; ++cursor) {
        if (log.items[cursor].kind != LogKind::section || !same_name(log.items[cursor].name, name))
            continue;
        if (seen == nth) {
            *index = cursor;
            return true;
        }
        ++seen;
    }
    return false;
}

bool schedule_equal(
    const CallLog& builtin, const CallLog& brain, uint32_t mask, SectionNames names
) noexcept {
    uint32_t left = 0;
    uint32_t right = 0;
    while (true) {
        while (left < builtin.count && (builtin.items[left].kind != LogKind::section ||
                                        !masked(mask, builtin.items[left].name, names)))
            ++left;
        while (right < brain.count && (brain.items[right].kind != LogKind::section ||
                                       !masked(mask, brain.items[right].name, names)))
            ++right;
        if (left >= builtin.count && right >= brain.count)
            return true;
        if (left >= builtin.count || right >= brain.count)
            return false;
        if (!same_name(builtin.items[left].name, brain.items[right].name))
            return false;
        ++left;
        ++right;
    }
}

bool stances_equal(const CallLog& builtin, const CallLog& brain) noexcept {
    uint32_t left = 0;
    uint32_t right = 0;
    while (true) {
        while (left < builtin.count && builtin.items[left].kind != LogKind::stance)
            ++left;
        while (right < brain.count && brain.items[right].kind != LogKind::stance)
            ++right;
        if (left >= builtin.count && right >= brain.count)
            return true;
        if (left >= builtin.count || right >= brain.count)
            return false;
        if (!same_entry(builtin.items[left], brain.items[right]))
            return false;
        ++left;
        ++right;
    }
}

struct TextBuf {
    char* data{};
    uint32_t count{};
    uint32_t capacity{};

    ~TextBuf() { delete[] data; }

    TextBuf() = default;
    TextBuf(const TextBuf&) = delete;
    TextBuf& operator=(const TextBuf&) = delete;
};

bool text_reserve(TextBuf& buffer, uint32_t extra) noexcept {
    const uint32_t need = buffer.count + extra + 1u;
    if (need < buffer.count)
        return false;
    if (need <= buffer.capacity)
        return true;
    uint32_t next = buffer.capacity == 0 ? 256u : buffer.capacity;
    while (next < need) {
        if (next > 0x7fffffffu)
            return false;
        next *= 2u;
    }
    auto* fresh = new (std::nothrow) char[next];
    if (fresh == nullptr)
        return false;
    if (buffer.data != nullptr && buffer.count > 0)
        std::memcpy(fresh, buffer.data, buffer.count);
    delete[] buffer.data;
    buffer.data = fresh;
    buffer.capacity = next;
    return true;
}

bool text_add(TextBuf& buffer, const char* text, uint32_t length) noexcept {
    if (!text_reserve(buffer, length))
        return false;
    if (length > 0)
        std::memcpy(buffer.data + buffer.count, text, length);
    buffer.count += length;
    buffer.data[buffer.count] = '\0';
    return true;
}

int write_heading(
    char* storage, std::size_t size, uint32_t tick, uint8_t player, bool brain
) noexcept {
    if (storage == nullptr || size == 0)
        return -1;
    return std::snprintf(
        storage,
        size,
        "tick %u seat %u %s\n",
        tick,
        static_cast<unsigned>(player),
        brain ? "brain" : "builtin"
    );
}

bool text_heading(TextBuf& buffer, uint32_t tick, uint8_t player, bool brain) noexcept {
    char storage[128];
    const int wrote = write_heading(storage, sizeof storage, tick, player, brain);
    if (wrote < 0)
        return false;
    return text_add(buffer, storage, static_cast<uint32_t>(wrote));
}

int write_entry_line(char* storage, std::size_t size, const LogEntry& entry) noexcept {
    if (storage == nullptr || size == 0)
        return -1;
    int wrote = 0;
    switch (entry.kind) {
    case LogKind::section:
        wrote = std::snprintf(storage, size, "section %s\n", entry.name);
        break;
    case LogKind::draw:
        wrote = std::snprintf(storage, size, "draw %u %u\n", entry.bound, entry.value);
        break;
    case LogKind::assign:
        wrote = std::snprintf(
            storage,
            size,
            "assign %u %u\n",
            static_cast<unsigned>(entry.slot),
            static_cast<unsigned>(entry.extra)
        );
        break;
    case LogKind::move:
        wrote = std::snprintf(
            storage,
            size,
            "move %u %d %d %d %u\n",
            static_cast<unsigned>(entry.slot),
            entry.x,
            entry.y,
            entry.z,
            static_cast<unsigned>(entry.flag)
        );
        break;
    case LogKind::patrol:
        wrote = std::snprintf(
            storage,
            size,
            "patrol %u %d %d %d %u\n",
            static_cast<unsigned>(entry.slot),
            entry.x,
            entry.y,
            entry.z,
            static_cast<unsigned>(entry.flag)
        );
        break;
    case LogKind::attack:
        wrote = std::snprintf(
            storage,
            size,
            "attack %u %u\n",
            static_cast<unsigned>(entry.slot),
            static_cast<unsigned>(entry.extra)
        );
        break;
    case LogKind::build:
        wrote = std::snprintf(
            storage,
            size,
            "build %u %u %d %d %d\n",
            static_cast<unsigned>(entry.slot),
            static_cast<unsigned>(entry.extra),
            entry.x,
            entry.y,
            entry.z
        );
        break;
    case LogKind::queue_order:
        wrote = std::snprintf(
            storage,
            size,
            "queue %u %u %d\n",
            static_cast<unsigned>(entry.slot),
            static_cast<unsigned>(entry.extra),
            entry.count
        );
        break;
    case LogKind::on:
        wrote = std::snprintf(
            storage,
            size,
            "on %u %u\n",
            static_cast<unsigned>(entry.slot),
            static_cast<unsigned>(entry.flag)
        );
        break;
    case LogKind::attack_point:
        wrote = std::snprintf(
            storage,
            size,
            "attack_point %u %d %d %d\n",
            static_cast<unsigned>(entry.slot),
            entry.x,
            entry.y,
            entry.z
        );
        break;
    case LogKind::stance:
        wrote = std::snprintf(
            storage,
            size,
            "stance %u %d %d\n",
            static_cast<unsigned>(entry.slot),
            entry.count,
            entry.fire
        );
        break;
    case LogKind::refused:
        wrote = std::snprintf(
            storage, size, "refused %s %u\n", entry.name, static_cast<unsigned>(entry.slot)
        );
        break;
    case LogKind::resync:
        wrote = std::snprintf(storage, size, "resync %u\n", entry.state_before);
        break;
    case LogKind::order:
        wrote = std::snprintf(
            storage,
            size,
            "order %u %s %u %d %d %d %d %d %u\n",
            static_cast<unsigned>(entry.slot),
            entry.name,
            static_cast<unsigned>(entry.extra),
            entry.x,
            entry.y,
            entry.z,
            entry.count,
            static_cast<int32_t>(entry.value),
            static_cast<unsigned>(entry.flag)
        );
        break;
    case LogKind::target:
        wrote = std::snprintf(
            storage,
            size,
            "target %u %u %u\n",
            static_cast<unsigned>(entry.slot),
            static_cast<unsigned>(entry.flag),
            static_cast<unsigned>(entry.extra)
        );
        break;
    case LogKind::draws:
        wrote = std::snprintf(storage, size, "draws %d %u\n", entry.count, entry.state_after);
        break;
    case LogKind::record:
        wrote = std::snprintf(
            storage,
            size,
            "record %s %u %08x\n",
            entry.name,
            static_cast<unsigned>(entry.slot),
            entry.value
        );
        break;
    }
    return wrote;
}

bool render_entry(TextBuf& buffer, const LogEntry& entry) noexcept {
    char storage[192];
    const int wrote = write_entry_line(storage, sizeof storage, entry);
    if (wrote < 0)
        return false;
    return text_add(buffer, storage, static_cast<uint32_t>(wrote));
}

char* render_log(const CallLog& log, uint32_t tick, uint8_t player, bool brain) noexcept {
    TextBuf buffer;
    if (!text_heading(buffer, tick, player, brain))
        return nullptr;
    for (uint32_t index = 0; index < log.count; ++index) {
        if (!render_entry(buffer, log.items[index]))
            return nullptr;
    }
    char* taken = buffer.data;
    buffer.data = nullptr;
    buffer.count = 0;
    buffer.capacity = 0;
    return taken;
}

void free_text(TickText& text) noexcept {
    delete[] text.builtin;
    delete[] text.brain;
    text = {};
}

void drop_oldest(ShadowTicks& ticks) noexcept {
    if (ticks.ring_count == 0)
        return;
    free_text(ticks.ring[0]);
    for (uint8_t index = 1; index < ticks.ring_count; ++index)
        ticks.ring[index - 1] = ticks.ring[index];
    --ticks.ring_count;
    ticks.ring[ticks.ring_count] = {};
}

void remember_tick(ShadowTicks& ticks, uint32_t tick, uint8_t player) noexcept {
    if (ticks.frozen)
        return;
    if (ticks.ring_count == shadow_kept_ticks)
        drop_oldest(ticks);
    TickText& slot = ticks.ring[ticks.ring_count];
    slot.tick = tick;
    slot.builtin = render_log(ticks.builtin_log, tick, player, false);
    slot.brain = render_log(ticks.brain_log, tick, player, true);
    ++ticks.ring_count;
}

void freeze_ring(ShadowTicks& ticks) noexcept {
    ticks.frozen_count = ticks.ring_count;
    for (uint8_t index = 0; index < ticks.ring_count; ++index) {
        ticks.frozen_ticks[index] = ticks.ring[index];
        ticks.ring[index] = {};
    }
    ticks.ring_count = 0;
    ticks.frozen = true;
}

void store_difference(
    ShadowTicks& ticks, uint32_t tick, const TickDifference& difference
) noexcept {
    ++ticks.differ_count;
    if (ticks.frozen)
        return;
    ticks.first_tick = tick;
    copy_name(ticks.section, difference.section);
    freeze_ring(ticks);
}

} // namespace

int format_call_log_entry(const LogEntry& entry, char* storage, uint32_t storage_size) noexcept {
    return write_entry_line(storage, storage_size, entry);
}

int format_tick_heading(
    uint32_t tick, uint8_t player, bool brain, char* storage, uint32_t storage_size
) noexcept {
    return write_heading(storage, storage_size, tick, player, brain);
}

char* render_call_log(const CallLog& log, uint32_t tick, uint8_t player, bool brain) noexcept {
    return render_log(log, tick, player, brain);
}

CallLog::~CallLog() {
    delete[] items;
}

ShadowTicks::~ShadowTicks() {
    for (TickText& text : ring)
        free_text(text);
    for (TickText& text : frozen_ticks)
        free_text(text);
}

void shadow_compare_tick(ShadowTicks& ticks, uint32_t tick, uint8_t player) noexcept {
    ++ticks.ticks;
    remember_tick(ticks, tick, player);
    const TickDifference difference =
        compare_logs(ticks.builtin_log, ticks.brain_log, ticks.mask, ticks.names);
    if (difference.different)
        store_difference(ticks, tick, difference);
}

void shadow_report_ticks(const ShadowTicks& ticks, ShadowReport& report) noexcept {
    report.ticks = ticks.ticks;
    report.differ_count = ticks.differ_count;
    report.first_tick = ticks.first_tick;
    copy_name(report.section, ticks.section);
    report.tick_files = ticks.frozen_count;
    for (uint8_t index = 0; index < ticks.frozen_count; ++index) {
        report.tick_builtin[index] = ticks.frozen_ticks[index].builtin;
        report.tick_brain[index] = ticks.frozen_ticks[index].brain;
        report.tick_numbers[index] = ticks.frozen_ticks[index].tick;
    }
}

bool log_push(CallLog& log, const LogEntry& entry) noexcept {
    if (log.count == log.capacity && !grow_entries(log))
        return false;
    log.items[log.count] = entry;
    ++log.count;
    return true;
}

void log_clear(CallLog& log) noexcept {
    log.count = 0;
}

TickDifference compare_logs(
    const CallLog& builtin, const CallLog& brain, uint32_t mask, SectionNames names
) noexcept {
    TickDifference difference{};
    if ((mask & shadow_bit_schedule) != 0 && !schedule_equal(builtin, brain, mask, names)) {
        difference.different = true;
        copy_name(difference.section, "schedule");
        return difference;
    }
    uint32_t seen_names = 0;
    char seen[marker_limit][name_limit]{};
    uint8_t seen_count[marker_limit]{};
    for (uint32_t index = 0; index < builtin.count; ++index) {
        if (builtin.items == nullptr || builtin.items[index].kind != LogKind::section)
            continue;
        const char* name = builtin.items[index].name;
        if (!masked(mask, name, names) || same_name(name, "start"))
            continue;
        uint32_t slot = seen_names;
        for (uint32_t prior = 0; prior < seen_names; ++prior) {
            if (same_name(seen[prior], name)) {
                slot = prior;
                break;
            }
        }
        if (slot == seen_names && seen_names < marker_limit) {
            copy_name(seen[seen_names], name);
            ++seen_names;
        }
        if (slot >= marker_limit)
            continue;
        const uint32_t nth = seen_count[slot];
        ++seen_count[slot];
        uint32_t brain_at = 0;
        if (!find_nth(brain, name, nth, &brain_at)) {
            difference.different = true;
            copy_name(difference.section, name);
            return difference;
        }
        const uint32_t left_end = next_marker(builtin, index + 1);
        const uint32_t right_end = next_marker(brain, brain_at + 1);
        if (!range_equal(builtin, index + 1, left_end, brain, brain_at + 1, right_end)) {
            difference.different = true;
            copy_name(difference.section, name);
            return difference;
        }
    }
    uint32_t brain_seen = 0;
    char brain_names[marker_limit][name_limit]{};
    uint8_t brain_counts[marker_limit]{};
    for (uint32_t index = 0; index < brain.count; ++index) {
        if (brain.items == nullptr || brain.items[index].kind != LogKind::section)
            continue;
        const char* name = brain.items[index].name;
        if (!masked(mask, name, names) || same_name(name, "start"))
            continue;
        uint32_t slot = brain_seen;
        for (uint32_t prior = 0; prior < brain_seen; ++prior) {
            if (same_name(brain_names[prior], name)) {
                slot = prior;
                break;
            }
        }
        if (slot == brain_seen && brain_seen < marker_limit) {
            copy_name(brain_names[brain_seen], name);
            ++brain_seen;
        }
        if (slot >= marker_limit)
            continue;
        const uint32_t nth = brain_counts[slot];
        ++brain_counts[slot];
        uint32_t builtin_at = 0;
        if (!find_nth(builtin, name, nth, &builtin_at)) {
            difference.different = true;
            copy_name(difference.section, name);
            return difference;
        }
    }
    if ((mask & shadow_bit_sort) != 0 && !stances_equal(builtin, brain)) {
        difference.different = true;
        copy_name(difference.section, "sort");
        return difference;
    }
    return difference;
}

SectionNames shadow_sections() noexcept {
    static constexpr const char* names[] = {
        "start",
        "schedule",
        "sort",
        "task1",
        "task2",
        "task3",
        "task4",
        "task5",
        "task6",
        "task7",
        "task8",
        "task9",
    };
    return names;
}

uint32_t shadow_section_mask(const char* list, SectionNames names) noexcept {
    if (list == nullptr || list[0] == '\0')
        return (1u << names.size()) - 1u;
    uint32_t mask = 0;
    const char* cursor = list;
    while (*cursor != '\0') {
        while (*cursor == ' ' || *cursor == ',')
            ++cursor;
        if (*cursor == '\0')
            break;
        char token[name_limit]{};
        uint32_t length = 0;
        while (*cursor != '\0' && *cursor != ',' && *cursor != ' ' && length + 1 < name_limit) {
            token[length] = *cursor;
            ++length;
            ++cursor;
        }
        token[length] = '\0';
        while (*cursor != '\0' && *cursor != ',')
            ++cursor;
        mask |= bit_of(token, names);
    }
    return mask;
}

const char* shadow_section_name(uint8_t section) noexcept {
    static const char* names[] = {
        "sort",
        "task1",
        "task2",
        "task3",
        "task4",
        "task5",
        "task6",
        "task7",
        "task8",
        "task9",
        "start",
    };
    if (section < sizeof names / sizeof names[0])
        return names[section];
    return "section";
}

} // namespace oa::sim::brains
