// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path marks, step octants, the open-list sift, held calls, bounded word
// lists, a clock-padded tail, a weighted named sound and moving a unit cell.

#include "oa/kingdoms/sim/map/paths.hpp"

#include "oa/base/game_math.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::map {
namespace {

/// Tight corner, used by the even classes.
constexpr int32_t octant_even = 0x0f;

/// Wide corner, used by the odd classes.
constexpr int32_t octant_odd = 0x32;

/// Middle corner, used by every class above the last numbered class.
constexpr int32_t octant_other = 0x18;

/// Last class that has its own corner. A larger class is read as unsigned.
constexpr uint32_t octant_class_last = 7;

/// Scale applied to a delta before it is compared with the corner.
constexpr uint32_t octant_scale = 10;

/// Added to a cell count before the group count is shifted out.
constexpr int32_t mark_round = 0xff;

/// Shift from a cell count to its group of 256.
constexpr int32_t mark_group_shift = 8;

/// Cells one mark bit covers, and the loop that clears them.
constexpr int32_t cells_per_mark_bit = 8;

/// Bytes from one cell's open byte to the next.
constexpr int32_t path_cell_bytes = 4;

/// Bytes from one mark bit's cells to the next bit's cells.
constexpr int32_t mark_bit_bytes = 0x20;

/// Shift from a node's index to its parent.
constexpr int32_t heap_parent_shift = 1;

/// Seconds to milliseconds.
constexpr double milliseconds_per_second = 1000.0;

/// Divisor that leaves the millisecond remainder.
constexpr uint32_t millisecond_modulus = 1000;

/// The remainder is multiplied by this before it is aligned.
constexpr uint32_t pad_scale = 7;

/// Clears the low two bits so the pad is a multiple of 4.
constexpr uint32_t pad_align_mask = 0xfffffffc;

/// A group index of this plays nothing.
constexpr int32_t no_sound_group = -1;

/// Selector passed when a clip name is resolved.
constexpr int32_t resolve_selector = 0;

/// Footprint cells, shifted up to 16.16 before they are subtracted.
constexpr int32_t footprint_cell_shift = 19;

/// Shift from a 16.16 position down to a cell index.
constexpr int32_t cell_index_shift = 20;

/// Half a cell, added before the position is shifted down to a cell.
constexpr uint32_t half_cell = 0x80000;

/// Low bits of the occupy code that are stored on the unit.
constexpr uint32_t occupy_low_bits = 3;

/// Set after the position is stored, whether or not the cell changed.
constexpr uint32_t position_written_bit = 0x4000;

/// Names `name` and ends the program.
[[noreturn]] void end_not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Names `name` and ends the program. Nothing past the store is written.
[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Low 32 bits of a product, read as signed.
[[nodiscard]] int32_t mul_low(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) * static_cast<uint32_t>(right));
}

/// Delta times the octant scale. The product keeps its low 32 bits.
[[nodiscard]] int32_t scale_delta(int32_t delta) noexcept {
    return mul_low(delta, static_cast<int32_t>(octant_scale));
}

/// Negates a delta. The most negative value stays most negative.
[[nodiscard]] int32_t negate_delta(int32_t delta) noexcept {
    return static_cast<int32_t>(-static_cast<uint32_t>(delta));
}

/// Corner width for a movement class.
[[nodiscard]] int32_t octant_threshold(uint32_t move_class) noexcept {
    if (move_class > octant_class_last) {
        return octant_other;
    }
    if ((move_class & 1u) == 0) {
        return octant_even;
    }
    return octant_odd;
}

/// Grows `store` to `count` or ends the program when the store cannot hold it.
template <typename Store, typename Value>
void grow_or_stop(Store& store, uint32_t count, Value fill, Value* values, const char* name) {
    if (store.count < 0 || store.capacity < store.count ||
        count > static_cast<uint32_t>(store.capacity)) {
        end_list_full(name);
    }
    for (uint32_t index = static_cast<uint32_t>(store.count); index < count; ++index) {
        values[index] = fill;
    }
    store.count = static_cast<int32_t>(count);
}

/// Shrinks to `count`, or grows within capacity. An equal count returns.
template <typename Store, typename Value>
void resize_store(Store& store, uint32_t count, Value fill, Value* values, const char* name) {
    if (store.count >= 0 && count == static_cast<uint32_t>(store.count)) {
        return;
    }
    if (store.count > 0 && count < static_cast<uint32_t>(store.count)) {
        store.count = static_cast<int32_t>(count);
        return;
    }
    grow_or_stop(store, count, fill, values, name);
}

/// Clears eight open bytes, one cell apart, with no count check.
void clear_bit_cells(uint8_t* slot) noexcept {
    for (int32_t left = cells_per_mark_bit; left != 0; --left) {
        *slot = 0;
        slot += path_cell_bytes;
    }
}

/// Clears a full group. Every set bit clears its eight cells.
void clear_full_group(MarkedCells& path, int32_t group) noexcept {
    uint32_t mask = path.marks[group];
    if (mask == 0) {
        return;
    }
    path.marks[group] = 0;
    const int32_t group_bytes = (1 << mark_group_shift) * path_cell_bytes;
    uint8_t* window = reinterpret_cast<uint8_t*>(path.cells) + group * group_bytes;
    while (mask != 0) {
        if ((mask & 1u) != 0) {
            clear_bit_cells(window);
        }
        mask >>= 1;
        window += mark_bit_bytes;
    }
}

/// Clears the last group. Each set bit is judged by the group's first indexes.
void clear_last_group(MarkedCells& path, int32_t group) noexcept {
    uint32_t mask = path.marks[group];
    if (mask == 0) {
        return;
    }
    path.marks[group] = 0;
    const int32_t group_bytes = (1 << mark_group_shift) * path_cell_bytes;
    uint8_t* window = reinterpret_cast<uint8_t*>(path.cells) + group * group_bytes;
    while (mask != 0) {
        if ((mask & 1u) != 0) {
            int32_t index = group << mark_group_shift;
            uint8_t* slot = window;
            for (int32_t left = cells_per_mark_bit; left != 0; --left) {
                if (index < path.count) {
                    *slot = 0;
                }
                ++index;
                slot += path_cell_bytes;
            }
        }
        mask >>= 1;
        window += mark_bit_bytes;
    }
}

/// True when the two names are the same, compared two bytes at a time.
[[nodiscard]] bool same_name(const char* left, const char* right) noexcept {
    const auto* a = reinterpret_cast<const uint8_t*>(left);
    const auto* b = reinterpret_cast<const uint8_t*>(right);
    for (;;) {
        const uint8_t first = *a;
        if (first != *b) {
            return false;
        }
        if (first == 0) {
            return true;
        }
        const uint8_t second = a[1];
        if (second != b[1]) {
            return false;
        }
        a += 2;
        b += 2;
        if (second == 0) {
            return true;
        }
    }
}

/// Cell index of one axis. The footprint shift wraps, and the low half is kept.
[[nodiscard]] int16_t cell_on_axis(int32_t position, int16_t footprint) noexcept {
    const uint32_t scaled = static_cast<uint32_t>(static_cast<int32_t>(footprint))
                            << footprint_cell_shift;
    const uint32_t sum = static_cast<uint32_t>(position) - scaled + half_cell;
    return static_cast<int16_t>(static_cast<int32_t>(sum) >> cell_index_shift);
}

/// Octant once both deltas are known non-negative. `dx` is already absolute.
[[nodiscard]] uint32_t octant_positive(int32_t dx, int32_t dy, int32_t threshold) noexcept {
    if (scale_delta(dx) > mul_low(threshold, dy)) {
        return 6;
    }
    if (scale_delta(dy) <= mul_low(threshold, dx)) {
        return 5;
    }
    return 4;
}

} // namespace

void util_resize_dword_vector(DwordWords& store, uint32_t count, uint32_t fill) {
    resize_store(store, count, fill, store.words, "dword words");
}

void util_resize_byte_vector(ByteWords& store, uint32_t count, uint8_t fill) {
    resize_store(store, count, fill, store.bytes, "byte words");
}

void util_erase_byte_span(ByteWords& store, uint8_t* dest, uint8_t* src) {
    uint8_t* const end = store.bytes + store.count;
    for (; src != end; ++src) {
        *dest = *src;
        ++dest;
    }
    store.count = static_cast<int32_t>(dest - store.bytes);
}

void path_clear_marked_cells(MarkedCells& path) {
    const int32_t summed =
        static_cast<int32_t>(static_cast<uint32_t>(path.count) + static_cast<uint32_t>(mark_round));
    const int32_t groups = (summed >> mark_group_shift) - 1;
    int32_t group = 0;
    if (groups > 0) {
        for (; group < groups; ++group) {
            clear_full_group(path, group);
        }
    }
    clear_last_group(path, group);
}

uint32_t
forward_held_call(void* held, uint32_t first, uint32_t second, const HeldCallHooks& hooks) {
    if (hooks.held_call == nullptr) {
        end_not_implemented("held call");
    }
    return hooks.held_call(hooks.context, held, first, second);
}

uint32_t path_octant_from_delta(int32_t dx, int32_t dy, uint32_t move_class) noexcept {
    const int32_t threshold = octant_threshold(move_class);
    if (dx >= 0) {
        if (dy >= 0) {
            return octant_positive(dx, dy, threshold);
        }
        const int32_t north = negate_delta(dy);
        if (scale_delta(dx) > mul_low(threshold, north)) {
            return 6;
        }
        if (scale_delta(north) <= mul_low(threshold, dx)) {
            return 7;
        }
        return 0;
    }
    const int32_t west = negate_delta(dx);
    if (dy >= 0) {
        if (scale_delta(west) > mul_low(threshold, dy)) {
            return 2;
        }
        if (scale_delta(dy) > mul_low(threshold, west)) {
            return 4;
        }
        return 3;
    }
    const int32_t north = negate_delta(dy);
    if (scale_delta(west) > mul_low(threshold, north)) {
        return 2;
    }
    if (scale_delta(north) <= mul_low(threshold, west)) {
        return 1;
    }
    return 0;
}

void path_sift_heap_up(PathHeapNode** heap, int32_t index) noexcept {
    if (index == 0) {
        return;
    }
    int32_t parent = (index - 1) >> heap_parent_shift;
    PathHeapNode* const node = heap[index];
    PathHeapNode* parent_node = heap[parent];
    if (node->key >= parent_node->key) {
        return;
    }
    heap[index] = parent_node;
    parent_node->index = index;
    while (parent != 0) {
        const int32_t grand = (parent - 1) >> heap_parent_shift;
        parent_node = heap[grand];
        if (node->key >= parent_node->key) {
            break;
        }
        heap[parent] = parent_node;
        parent_node->index = parent;
        parent = grand;
    }
    heap[parent] = node;
    node->index = parent;
}

uint8_t* util_alloc_zeroed_tail(TailStore& store, uint32_t size, const TailClockHooks& hooks) {
    if (hooks.seconds == nullptr) {
        end_not_implemented("high resolution clock");
    }
    const double seconds = hooks.seconds(hooks.context);
    const uint32_t millis = static_cast<uint32_t>(
        oa::base::game_math::truncate_low32(seconds * milliseconds_per_second)
    );
    const uint32_t remainder = millis % millisecond_modulus;
    const uint32_t pad = (remainder * pad_scale) & pad_align_mask;
    const uint32_t span = pad + size;
    if (span < pad || store.bytes == nullptr || span > store.capacity) {
        end_list_full("zeroed tail");
    }
    uint8_t* const tail = store.bytes + pad;
    std::memset(tail, 0, size);
    return tail;
}

void sim_play_weighted_named_sound(
    int32_t group,
    const char* name,
    uint32_t place_a,
    uint32_t place_b,
    const SoundGroup* groups,
    const WeightedSoundHooks& hooks
) {
    if (group == no_sound_group) {
        return;
    }
    const SoundGroup& table = groups[group];
    int32_t row_index = 0;
    if (name != nullptr) {
        const int32_t row_count = table.row_count;
        if (row_count > 0) {
            while (row_index < row_count && !same_name(name, table.rows[row_index].name)) {
                ++row_index;
            }
        }
        if (row_count == row_index) {
            row_index = 0;
        }
    }
    const SoundRow& row = table.rows[row_index];
    if (hooks.pick == nullptr) {
        end_not_implemented("weighted pick");
    }
    const int32_t choice = hooks.pick(hooks.context, &row);
    SoundChoice& picked = row.choices[choice];
    if (picked.clip != nullptr) {
        if (hooks.resolve_clip == nullptr) {
            end_not_implemented("resolve clip");
        }
        picked.handle = hooks.resolve_clip(hooks.context, resolve_selector, picked.clip);
        picked.clip = nullptr;
    }
    if (hooks.play_at == nullptr) {
        end_not_implemented("positional play");
    }
    hooks.play_at(hooks.context, picked.handle, place_a, place_b);
}

void sim_move_unit_cell(
    KingdomsUnit& unit,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    uint32_t occupy,
    const CellMoveHooks& hooks
) {
    const int16_t cell_x = cell_on_axis(pos_x, unit.footprint_x);
    const int16_t cell_z = cell_on_axis(pos_z, unit.footprint_z);
    const uint32_t occupy_now = unit.flags & occupy_low_bits;
    if (cell_x == unit.cell[0] && cell_z == unit.cell[1] && occupy == occupy_now) {
        unit.pos_x = pos_x;
        unit.pos_y = pos_y;
        unit.pos_z = pos_z;
    } else {
        if (hooks.clear_footprint == nullptr) {
            end_not_implemented("clear footprint");
        }
        hooks.clear_footprint(hooks.context, &unit);
        unit.pos_x = pos_x;
        unit.pos_y = pos_y;
        unit.pos_z = pos_z;
        unit.cell[0] = cell_x;
        unit.cell[1] = cell_z;
        unit.flags = (occupy & occupy_low_bits) | (unit.flags & ~occupy_low_bits);
        if (hooks.link_unit == nullptr) {
            end_not_implemented("link unit");
        }
        hooks.link_unit(hooks.context, &unit);
    }
    unit.flags |= position_written_bit;
}

std::span<const std::string_view> path_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::map
