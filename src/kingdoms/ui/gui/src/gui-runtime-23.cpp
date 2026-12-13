// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Grid, dock, page and window load and save, the page list, and the pointer,
// key and focus handlers the toolkit's shared bodies give these controls.

#include "oa/kingdoms/ui/gui/grid_page.hpp"

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <ostream>

namespace oa::kingdoms::ui::gui {
namespace {

namespace ops = oa::boneyards::ops;

constexpr int32_t k_picture_kind = 9;
constexpr int32_t k_cell_state = 2;
constexpr int32_t k_sound_slots = 3;
constexpr int32_t k_stored_words = 8;
constexpr char k_space = ' ';
constexpr char k_line_end = '\n';
constexpr int32_t k_leading_count = 1;
constexpr int32_t k_empty_id = -1;
constexpr int32_t k_ignore_limit = 0x7fffffff;
constexpr uint32_t k_entry_bytes = 4;

/// Pixels of an open frame that stay on the desktop while it is dragged.
constexpr int32_t k_frame_move_margin = 5;

constexpr const char* k_minimize_button = "MINIMIZE_BUTTON";
constexpr const char* k_grid_box_class = "GridBox";
constexpr const char* k_page_control_class = "PageControl";
constexpr const char* k_iwnd_class = "IWnd";

constexpr const char* k_cells_list = "grid frames";
constexpr const char* k_names_list = "frame name";
constexpr const char* k_pages_list = "page pairs";
constexpr const char* k_children_list = "page child";

template <typename Function>
Function require_call(Function function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

// --- The owner's store ------------------------------------------------------

/// The bytes a nonzero reference names. A zero reference, an entry the program
/// would follow into nothing, ends the program.
uint8_t* bytes_at(oa_ref32 reference, const GridPageHooks& hooks, const char*) {
    if (reference == 0) {
        not_implemented("an empty list entry");
    }
    return require_call(hooks.records.bytes, "ToolkitStore::bytes")(
        hooks.records.context, reference
    );
}

oa_ref32 read_word(oa_ref32 at, const GridPageHooks& hooks, const char* list) {
    oa_ref32 value{};
    std::memcpy(&value, bytes_at(at, hooks, list), sizeof value);
    return value;
}

void write_word(oa_ref32 at, oa_ref32 value, const GridPageHooks& hooks, const char* list) {
    std::memcpy(bytes_at(at, hooks, list), &value, sizeof value);
}

/// A new block from the owner, or 0 when it has none.
oa_ref32 allocate(uint32_t size, const GridPageHooks& hooks) {
    return require_call(hooks.records.allocate, "ToolkitStore::allocate")(
        hooks.records.context, size
    );
}

/// A new block from the owner where the program has no path for none: a block
/// the owner will not give ends the program naming the list.
oa_ref32 allocate_or_end(uint32_t size, const GridPageHooks& hooks, const char* list) {
    const oa_ref32 block = allocate(size, hooks);
    if (block == 0) {
        not_implemented(list);
    }
    return block;
}

/// Gives a block back to the owner; 0 is passed as the program passes it.
void release(oa_ref32 block, const GridPageHooks& hooks) {
    require_call(hooks.records.release, "ToolkitStore::release")(hooks.records.context, block);
}

oa_ref32 entry_at(oa_ref32 begin, int32_t index) {
    return begin + static_cast<oa_ref32>(index) * k_entry_bytes;
}

int32_t entry_count(oa_ref32 begin, oa_ref32 end) {
    if (begin == 0) {
        return 0;
    }
    return static_cast<int32_t>(end - begin) >> 2;
}

bool span_empty(oa_ref32 begin, oa_ref32 end) {
    return entry_count(begin, end) == 0;
}

/// Appends one entry to a record's vector. A full vector moves to a new block one
/// entry larger when it held fewer than two entries, else twice as large; the old
/// block goes back to the owner. A block the owner will not give ends the program
/// naming the list.
/// A vector's begin, end and capacity, copied out of a packed record.
struct Vector {
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 cap{};
};

[[nodiscard]] Vector
append_entry(Vector vector, oa_ref32 value, const GridPageHooks& hooks, const char* list) {
    if (((vector.cap - vector.end) >> 2) != 0) {
        write_word(vector.end, value, hooks, list);
        vector.end += k_entry_bytes;
        return vector;
    }
    const int32_t count = entry_count(vector.begin, vector.end);
    const int32_t growth = (vector.begin == 0 || count < 2) ? 1 : count;
    const int32_t room = count + growth;
    const oa_ref32 block =
        allocate_or_end(static_cast<uint32_t>(room) * k_entry_bytes, hooks, list);
    for (int32_t index = 0; index < count; ++index) {
        const oa_ref32 kept = read_word(entry_at(vector.begin, index), hooks, list);
        write_word(entry_at(block, index), kept, hooks, list);
    }
    write_word(entry_at(block, count), value, hooks, list);
    release(vector.begin, hooks);
    return {block, entry_at(block, count + 1), entry_at(block, room)};
}

/// Appends a page pair to the control's vector.
void link_pair(KingdomsPageControl& page, oa_ref32 pair, const GridPageHooks& hooks) {
    const Vector grown =
        append_entry({page.pages_begin, page.pages_end, page.pages_cap}, pair, hooks, k_pages_list);
    page.pages_begin = grown.begin;
    page.pages_end = grown.end;
    page.pages_cap = grown.cap;
}

GridCell& cell_at(oa_ref32 cell, const GridPageHooks& hooks) {
    return *reinterpret_cast<GridCell*>(bytes_at(cell, hooks, k_cells_list));
}

PagePair& pair_at(oa_ref32 pair, const GridPageHooks& hooks) {
    return *reinterpret_cast<PagePair*>(bytes_at(pair, hooks, k_pages_list));
}

/// The text of a cell name; null for no name.
const char* name_text(oa_ref32 name, const GridPageHooks& hooks) {
    if (name == 0) {
        return nullptr;
    }
    return reinterpret_cast<const char*>(bytes_at(name, hooks, k_names_list));
}

/// Copies a name into a new block of its length plus the terminator. A block the
/// owner will not give leaves the cell without a name, as the program does.
oa_ref32 copy_name(const char* name, const GridPageHooks& hooks) {
    const std::size_t size = std::strlen(name) + 1;
    const oa_ref32 block = allocate(static_cast<uint32_t>(size), hooks);
    if (block != 0) {
        std::memcpy(bytes_at(block, hooks, k_names_list), name, size);
    }
    return block;
}

/// Two bytes at a time. Zero means the names match, including a shared terminator.
int name_difference(const char* left, const char* right) {
    for (;;) {
        const unsigned char first = static_cast<unsigned char>(*left);
        if (first != static_cast<unsigned char>(*right)) {
            return 1;
        }
        if (first == 0) {
            return 0;
        }
        const unsigned char second = static_cast<unsigned char>(left[1]);
        if (second != static_cast<unsigned char>(right[1])) {
            return 1;
        }
        left += 2;
        right += 2;
        if (second == 0) {
            return 0;
        }
    }
}

oa_ref32 child_at(const KingdomsWindow& window, int32_t index, const GridPageHooks& hooks) {
    return read_word(entry_at(window.children_begin, index), hooks, k_children_list);
}

// --- Text streams -----------------------------------------------------------

void write_number(std::ostream& stream, int32_t value) {
    stream << value << k_space;
}

/// A byte field is written as a number.
void write_byte_field(std::ostream& stream, uint8_t value) {
    stream << static_cast<int32_t>(value) << k_space;
}

/// The line end, then a flush: a flush that fails marks the stream bad.
void end_line(std::ostream& stream) {
    stream << k_line_end;
    stream.flush();
}

/// Reads a leading number the load does not keep.
void skip_number(std::istream& stream) {
    int32_t ignored{};
    stream >> ignored;
}

/// Reads a number. A failed read gives back `kept`, the value the field held.
int32_t read_number(std::istream& stream, int32_t kept) {
    int32_t value{};
    stream >> value;
    return stream.fail() ? kept : value;
}

/// Reads a byte field written as 0 or 1. A failed read gives back `kept`.
uint8_t read_byte_field(std::istream& stream, uint8_t kept) {
    bool value = false;
    stream >> value;
    if (stream.fail()) {
        return kept;
    }
    return static_cast<uint8_t>(value);
}

/// One of the grid's three cell sounds, read by value from the packed record.
int32_t sound_at(const KingdomsGridBox& grid, int32_t index) {
    int32_t value{};
    std::memcpy(
        &value,
        reinterpret_cast<const uint8_t*>(&grid) + offsetof(KingdomsGridBox, sound_first) +
            static_cast<std::size_t>(index) * sizeof value,
        sizeof value
    );
    return value;
}

/// Stores one of the grid's three cell sounds by value.
void set_sound(KingdomsGridBox& grid, int32_t index, int32_t value) {
    std::memcpy(
        reinterpret_cast<uint8_t*>(&grid) + offsetof(KingdomsGridBox, sound_first) +
            static_cast<std::size_t>(index) * sizeof value,
        &value,
        sizeof value
    );
}

/// Appends a new cell to the grid's vector.
void link_cell(KingdomsGridBox& grid, oa_ref32 cell, const GridPageHooks& hooks) {
    const Vector grown =
        append_entry({grid.cells_begin, grid.cells_end, grid.cells_cap}, cell, hooks, k_cells_list);
    grid.cells_begin = grown.begin;
    grid.cells_end = grown.end;
    grid.cells_cap = grown.cap;
}

/// Index of the last child equal to `wanted`, or -1.
int32_t
last_child_index(const KingdomsWindow& window, oa_ref32 wanted, const GridPageHooks& hooks) {
    int32_t found = k_empty_id;
    const int32_t count = entry_count(window.children_begin, window.children_end);
    for (int32_t index = 0; index < count; ++index) {
        if (child_at(window, index, hooks) == wanted) {
            found = index;
        }
    }
    return found;
}

/// A column of `count` child indexes, each -1, in a block from the owner. The
/// column starts empty, and the empty column's block (0) goes back once the new
/// one is taken. Count 0 takes no block.
oa_ref32 index_column(int32_t count, const GridPageHooks& hooks) {
    if (count < 0) {
        not_implemented(k_pages_list);
    }
    if (count == 0) {
        return 0;
    }
    const oa_ref32 block =
        allocate_or_end(static_cast<uint32_t>(count) * k_entry_bytes, hooks, k_pages_list);
    release(0, hooks);
    for (int32_t index = 0; index < count; ++index) {
        write_word(entry_at(block, index), static_cast<oa_ref32>(k_empty_id), hooks, k_pages_list);
    }
    return block;
}

int32_t column_at(oa_ref32 column, int32_t index, const GridPageHooks& hooks) {
    return static_cast<int32_t>(read_word(entry_at(column, index), hooks, k_pages_list));
}

void set_column(oa_ref32 column, int32_t index, int32_t value, const GridPageHooks& hooks) {
    write_word(entry_at(column, index), static_cast<oa_ref32>(value), hooks, k_pages_list);
}

} // namespace

// --- Dock bar ---------------------------------------------------------------

uint32_t
dock_bar_write_to_stream(KingdomsDockBar& bar, std::ostream& stream, const GridPageHooks& hooks) {
    write_number(stream, k_leading_count);
    write_number(stream, bar.spare_lead);
    write_number(stream, bar.place_sent);
    write_number(stream, bar.place_stored);
    write_byte_field(stream, bar.draw_frame);
    write_number(stream, bar.rect_left);
    write_number(stream, bar.rect_top);
    write_number(stream, bar.rect_width);
    write_number(stream, bar.rect_height);
    write_number(stream, bar.spare_first);
    write_number(stream, bar.spare_second);
    write_number(stream, bar.spare_third);
    write_number(stream, bar.spare_fourth);
    write_number(stream, bar.point_x);
    write_number(stream, bar.point_y);
    write_number(stream, bar.child_gap);
    end_line(stream);
    return require_call(hooks.write_panel, "write panel")(hooks.context, bar.window, stream);
}

bool dock_bar_right_down(
    KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_down(&bar, message, access);
}

bool dock_bar_right_up(
    KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_up(&bar, message, access);
}

bool dock_bar_middle_down(
    KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_down(&bar, message, access);
}

bool dock_bar_middle_up(
    KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_up(&bar, message, access);
}

// --- Grid box ---------------------------------------------------------------

bool grid_box_class_name_is(const char* name) {
    return ops::is_class_named(name, k_grid_box_class);
}

void gui_replace_frame_id(
    KingdomsGridBox& grid, const char* first, const char* second, const GridPageHooks& hooks
) {
    if (grid.frame >= 0) {
        require_call(hooks.release_frame, "release frame")(hooks.context, grid.frame);
    }
    if (first == nullptr || first[0] == '\0') {
        grid.frame = k_empty_id;
    } else if (second == nullptr || second[0] == '\0') {
        grid.frame = require_call(hooks.load_one_frame, "load one frame")(
            hooks.context, first, k_picture_kind
        );
    } else {
        grid.frame = require_call(hooks.load_indexed_frame, "load indexed frame")(
            hooks.context, first, second, 0, k_picture_kind
        );
    }
    require_call(hooks.note_grid, "note grid")(hooks.context, grid);
}

void gui_replace_page_child_id(
    KingdomsGridBox& grid, int32_t index, const char* name, const GridPageHooks& hooks
) {
    if (index < 0 || index >= k_sound_slots) {
        return;
    }
    const int32_t live = sound_at(grid, index);
    if (live >= 0) {
        require_call(hooks.release_sound, "release sound")(hooks.context, live);
    }
    if (name == nullptr) {
        set_sound(grid, index, k_empty_id);
    } else {
        set_sound(grid, index, require_call(hooks.load_sound, "load sound")(hooks.context, name));
    }
    if (span_empty(grid.window.children_begin, grid.window.children_end) ||
        grid.window.children_begin == grid.window.children_end) {
        return;
    }
    const int32_t count = entry_count(grid.window.children_begin, grid.window.children_end);
    for (int32_t child = 0; child < count; ++child) {
        const oa_ref32 id = child_at(grid.window, child, hooks);
        if (id == 0) {
            continue;
        }
        require_call(hooks.set_child_sample, "set child sample")(hooks.context, id, index, name);
    }
}

void gui_append_grid_node(
    KingdomsGridBox& grid,
    const char* name,
    const char* first,
    const char* second,
    const GridPageHooks& hooks
) {
    const oa_ref32 cell_ref = allocate(sizeof(GridCell), hooks);
    if (cell_ref == 0 || name == nullptr || first == nullptr || second == nullptr) {
        return;
    }
    GridCell& cell = cell_at(cell_ref, hooks);
    cell.name = copy_name(name, hooks);
    cell.state = k_cell_state;
    cell.images[0] = k_empty_id;
    cell.images[2] =
        require_call(hooks.load_one_frame, "load one frame")(hooks.context, first, k_picture_kind);
    cell.images[1] =
        require_call(hooks.load_one_frame, "load one frame")(hooks.context, second, k_picture_kind);
    link_cell(grid, cell_ref, hooks);
    require_call(hooks.note_grid, "note grid")(hooks.context, grid);
}

void gui_append_named_frames(
    KingdomsGridBox& grid,
    const char* name,
    const char* first,
    const char* second,
    int32_t extra,
    const GridPageHooks& hooks
) {
    const oa_ref32 cell_ref = allocate(sizeof(GridCell), hooks);
    if (cell_ref == 0 || name == nullptr || first == nullptr || second == nullptr) {
        return;
    }
    const int32_t count =
        require_call(hooks.frame_count, "frame count")(hooks.context, first, second, 0);
    GridCell& cell = cell_at(cell_ref, hooks);
    cell.name = copy_name(name, hooks);
    cell.state = k_cell_state;
    if (count > k_cell_state) {
        cell.images[0] = require_call(hooks.load_indexed_frame, "load indexed frame")(
            hooks.context, first, second, k_cell_state, extra
        );
    } else {
        cell.images[0] = k_empty_id;
    }
    cell.images[2] = require_call(hooks.load_indexed_frame, "load indexed frame")(
        hooks.context, first, second, 0, extra
    );
    cell.images[1] = require_call(hooks.load_indexed_frame, "load indexed frame")(
        hooks.context, first, second, 1, extra
    );
    link_cell(grid, cell_ref, hooks);
    require_call(hooks.note_grid, "note grid")(hooks.context, grid);
}

void gui_release_named_frame(
    const KingdomsGridBox& grid, const char* name, const GridPageHooks& hooks
) {
    if (name == nullptr) {
        not_implemented(k_names_list);
    }
    for (oa_ref32 cursor = grid.cells_begin; cursor != grid.cells_end; cursor += k_entry_bytes) {
        const oa_ref32 cell_ref = read_word(cursor, hooks, k_cells_list);
        if (cell_ref == 0) {
            continue;
        }
        const GridCell& cell = cell_at(cell_ref, hooks);
        const char* stored = name_text(cell.name, hooks);
        if (stored == nullptr) {
            not_implemented(k_names_list);
        }
        if (name_difference(name, stored) == 0) {
            require_call(hooks.release_frame, "release frame")(hooks.context, cell.images[0]);
            // A match does not come back: the walk keeps releasing the same picture.
            not_implemented("named frame");
        }
    }
}

KingdomsGridBox*
grid_box_load_from_stream(KingdomsGridBox& grid, std::istream& stream, const GridPageHooks& hooks) {
    skip_number(stream);
    grid.cell_width = read_number(stream, grid.cell_width);
    grid.cell_height = read_number(stream, grid.cell_height);
    int32_t count{};
    count = read_number(stream, count);
    for (int32_t index = 0; index < count; ++index) {
        const oa_ref32 cell_ref = allocate_or_end(sizeof(GridCell), hooks, k_cells_list);
        int32_t length{};
        length = read_number(stream, length);
        oa_ref32 name{};
        if (length != 0) {
            if (length < 0) {
                not_implemented(k_names_list);
            }
            name = allocate_or_end(static_cast<uint32_t>(length) + 1, hooks, k_names_list);
            char* text = reinterpret_cast<char*>(bytes_at(name, hooks, k_names_list));
            stream.ignore(k_ignore_limit, k_space);
            stream.read(text, length);
            text[length] = '\0';
        }
        GridCell& cell = cell_at(cell_ref, hooks);
        cell.name = name;
        cell.state = read_number(stream, cell.state);
        cell.images[0] = require_call(hooks.read_frame, "read frame")(hooks.context, stream);
        cell.images[1] = require_call(hooks.read_frame, "read frame")(hooks.context, stream);
        cell.images[2] = require_call(hooks.read_frame, "read frame")(hooks.context, stream);
        link_cell(grid, cell_ref, hooks);
    }
    grid.row_count = read_number(stream, grid.row_count);
    grid.column_count = read_number(stream, grid.column_count);
    grid.cell_spare = read_number(stream, grid.cell_spare);
    grid.frame = require_call(hooks.read_frame, "read frame")(hooks.context, stream);
    for (int32_t slot = 0; slot < k_sound_slots; ++slot) {
        set_sound(grid, slot, require_call(hooks.read_sound, "read sound")(hooks.context, stream));
    }
    require_call(hooks.load_gadget, "load gadget")(hooks.context, grid.window, stream);
    return &grid;
}

uint32_t grid_box_write_to_stream(
    const KingdomsGridBox& grid, std::ostream& stream, const GridPageHooks& hooks
) {
    write_number(stream, k_leading_count);
    write_number(stream, grid.cell_width);
    write_number(stream, grid.cell_height);
    write_number(stream, entry_count(grid.cells_begin, grid.cells_end));
    if (grid.cells_begin != 0) {
        for (oa_ref32 cursor = grid.cells_begin; cursor != grid.cells_end;
             cursor += k_entry_bytes) {
            const GridCell& cell = cell_at(read_word(cursor, hooks, k_cells_list), hooks);
            const char* text = name_text(cell.name, hooks);
            const int32_t length = text == nullptr ? 0 : static_cast<int32_t>(std::strlen(text));
            write_number(stream, length);
            if (length != 0) {
                stream << text << k_space;
            }
            write_number(stream, cell.state);
            require_call(hooks.write_frame, "write frame")(hooks.context, stream, cell.images[0]);
            require_call(hooks.write_frame, "write frame")(hooks.context, stream, cell.images[1]);
            require_call(hooks.write_frame, "write frame")(hooks.context, stream, cell.images[2]);
        }
    }
    write_number(stream, grid.row_count);
    write_number(stream, grid.column_count);
    write_number(stream, grid.cell_spare);
    require_call(hooks.write_frame, "write frame")(hooks.context, stream, grid.frame);
    require_call(hooks.write_sound, "write sound")(hooks.context, stream, grid.sound_first);
    require_call(hooks.write_sound, "write sound")(hooks.context, stream, grid.sound_second);
    require_call(hooks.write_sound, "write sound")(hooks.context, stream, grid.sound_third);
    end_line(stream);
    return require_call(hooks.write_gadget, "write gadget")(hooks.context, grid.window, stream);
}

// --- Page control -----------------------------------------------------------

KingdomsPageControl* page_control_construct(KingdomsPageControl& page, const GridPageHooks& hooks) {
    require_call(hooks.construct_panel, "construct panel")(hooks.context, page.window);
    page.pages_begin = 0;
    page.pages_cap = 0;
    page.window.calls = require_call(hooks.page_calls, "page calls")(hooks.context);
    page.current_page = 0;
    page.pages_vector = 0;
    page.pages_end = page.pages_begin;
    return &page;
}

uint32_t page_control_destroy(KingdomsPageControl& page, const GridPageHooks& hooks) {
    page.window.calls = require_call(hooks.page_calls, "page calls")(hooks.context);
    for (oa_ref32 cursor = page.pages_begin; cursor != page.pages_end; cursor += k_entry_bytes) {
        const oa_ref32 pair = read_word(cursor, hooks, k_pages_list);
        if (pair != 0) {
            release(pair, hooks);
        }
    }
    page.pages_end = page.pages_begin;
    page.current_page = 0;
    release(page.pages_begin, hooks);
    page.pages_begin = 0;
    page.pages_end = 0;
    page.pages_cap = 0;
    return require_call(hooks.destroy_panel, "destroy panel")(hooks.context, page.window);
}

bool page_control_class_name_is(const char* name) {
    return ops::is_class_named(name, k_page_control_class);
}

uint32_t
gui_contains_object(const KingdomsPageControl& page, oa_ref32 object, const GridPageHooks& hooks) {
    if (object == 0) {
        return 0;
    }
    for (oa_ref32 cursor = page.pages_begin; cursor != page.pages_end; cursor += k_entry_bytes) {
        const oa_ref32 pair = read_word(cursor, hooks, k_pages_list);
        if (pair != 0 && pair_at(pair, hooks).page == object) {
            return 1;
        }
    }
    return 0;
}

void gui_append_page_pair(
    KingdomsPageControl& page, oa_ref32 first, oa_ref32 second, const GridPageHooks& hooks
) {
    if (first == 0 || second == 0) {
        return;
    }
    const auto in_tree = require_call(hooks.in_child_tree, "child in tree");
    if (in_tree(hooks.context, page, first) == 0 || in_tree(hooks.context, page, second) == 0) {
        return;
    }
    if ((gui_contains_object(page, first, hooks) & 0xffU) != 0) {
        return;
    }
    const oa_ref32 pair_ref = allocate(sizeof(PagePair), hooks);
    if (pair_ref == 0) {
        return;
    }
    PagePair& pair = pair_at(pair_ref, hooks);
    pair.page = first;
    pair.tab = second;
    link_pair(page, pair_ref, hooks);
}

void gui_remove_page(KingdomsPageControl& page, oa_ref32 object, const GridPageHooks& hooks) {
    if (object == 0) {
        return;
    }
    for (oa_ref32 cursor = page.pages_begin; cursor != page.pages_end; cursor += k_entry_bytes) {
        const oa_ref32 pair = read_word(cursor, hooks, k_pages_list);
        if (pair != 0 && pair_at(pair, hooks).page == object) {
            // The copy that follows a match starts at the word after the argument,
            // so it never reaches the list's end; the release and the shorter
            // list come after that copy.
            not_implemented(k_pages_list);
        }
    }
}

void page_control_select_notified_page(
    KingdomsPageControl& page, const WindowNotify* notify, const ToolkitAccess& access
) {
    ops::page_control_on_notify(&page, notify, toolkit_rules::activated_code, access);
}

int32_t page_control_cycle_focus(
    KingdomsPageControl& page, oa_ref32 child, uint32_t flag, const GridPageHooks& hooks
) {
    const auto ask = require_call(hooks.focus, "cycle focus");
    const auto ask_parent = [&]() -> int32_t {
        if (page.window.parent == 0) {
            return 0;
        }
        return ask(hooks.context, page.window.parent, page, flag);
    };
    if (span_empty(page.window.children_begin, page.window.children_end)) {
        return ask_parent();
    }
    const bool forward = static_cast<uint8_t>(flag) == 0;
    const int32_t count = entry_count(page.window.children_begin, page.window.children_end);
    int32_t start = forward ? 0 : count - 1;
    for (int32_t index = 0; index < count; ++index) {
        if (child_at(page.window, index, hooks) == child) {
            start = forward ? index + 1 : index - 1;
            if (forward ? start > count - 1 : start < 0) {
                return ask_parent();
            }
            break;
        }
    }
    for (int32_t index = start;;) {
        const oa_ref32 id = child_at(page.window, index, hooks);
        if (id != 0) {
            const int32_t answer = ask(hooks.context, id, page, forward ? 0 : flag);
            if (answer != 0) {
                return answer;
            }
        }
        index += forward ? 1 : -1;
        if (index > count - 1 || index < 0 || index == start) {
            return ask_parent();
        }
    }
}

KingdomsPageControl* page_control_load_from_stream(
    KingdomsPageControl& page, std::istream& stream, const GridPageHooks& hooks
) {
    skip_number(stream);
    int32_t index{};
    index = read_number(stream, index);
    int32_t count{};
    count = read_number(stream, count);
    const oa_ref32 pages = index_column(count, hooks);
    const oa_ref32 tabs = index_column(count, hooks);
    for (int32_t slot = 0; slot < count; ++slot) {
        int32_t value = column_at(pages, slot, hooks);
        value = read_number(stream, value);
        set_column(pages, slot, value, hooks);
        value = column_at(tabs, slot, hooks);
        value = read_number(stream, value);
        set_column(tabs, slot, value, hooks);
    }
    require_call(hooks.load_panel, "load panel")(hooks.context, page.window, stream);
    page.current_page = index == k_empty_id ? 0 : child_at(page.window, index, hooks);
    for (int32_t slot = 0; slot < count; ++slot) {
        const oa_ref32 pair_ref = allocate_or_end(sizeof(PagePair), hooks, k_pages_list);
        PagePair& pair = pair_at(pair_ref, hooks);
        pair.page = child_at(page.window, column_at(pages, slot, hooks), hooks);
        pair.tab = child_at(page.window, column_at(tabs, slot, hooks), hooks);
        link_pair(page, pair_ref, hooks);
    }
    release(tabs, hooks);
    release(pages, hooks);
    return &page;
}

uint32_t page_control_write_to_stream(
    const KingdomsPageControl& page, std::ostream& stream, const GridPageHooks& hooks
) {
    write_number(stream, k_leading_count);
    const int32_t current = last_child_index(page.window, page.current_page, hooks);
    const int32_t count = entry_count(page.pages_begin, page.pages_end);
    const oa_ref32 pages = index_column(count, hooks);
    const oa_ref32 tabs = index_column(count, hooks);
    for (int32_t slot = 0; slot < count; ++slot) {
        const PagePair& pair =
            pair_at(read_word(entry_at(page.pages_begin, slot), hooks, k_pages_list), hooks);
        const int32_t children = entry_count(page.window.children_begin, page.window.children_end);
        for (int32_t child = 0; child < children; ++child) {
            const oa_ref32 id = child_at(page.window, child, hooks);
            if (id == pair.page) {
                set_column(pages, slot, child, hooks);
            }
            if (id == pair.tab) {
                set_column(tabs, slot, child, hooks);
            }
        }
    }
    write_number(stream, current);
    write_number(stream, count);
    for (int32_t slot = 0; slot < count; ++slot) {
        write_number(stream, column_at(pages, slot, hooks));
        write_number(stream, column_at(tabs, slot, hooks));
    }
    end_line(stream);
    require_call(hooks.write_panel, "write panel")(hooks.context, page.window, stream);
    release(tabs, hooks);
    release(pages, hooks);
    return 0;
}

// --- Frames -----------------------------------------------------------------

KingdomsIWindow* iwindow_load_from_stream(
    KingdomsIWindow& window, std::istream& stream, const GridPageHooks& hooks
) {
    skip_number(stream);
    for (int32_t index = 0; index < k_stored_words; ++index) {
        window.stored[index] = read_number(stream, window.stored[index]);
    }
    window.filled = read_byte_field(stream, window.filled);
    require_call(hooks.load_window, "load window")(hooks.context, window.window, stream);
    return &window;
}

bool iwnd_class_name_is(const char* name) {
    return ops::is_class_named(name, k_iwnd_class);
}

KingdomsIWnd* iwnd_cycle_focus(
    KingdomsIWnd& frame, KingdomsIWnd* from, bool backwards, const ToolkitAccess& access
) {
    return ops::iwnd_focus_target(&frame, from, backwards, toolkit_rules::focus_parent_ask, access);
}

void iwnd_minimize(
    KingdomsIWnd& frame, const WindowNotify* notify, const ToolkitFrameAccess& access
) {
    ops::iwnd_on_notify(
        &frame,
        notify,
        toolkit_rules::activated_code,
        k_minimize_button,
        toolkit_rules::frame_icon_state,
        access
    );
}

bool iwnd_begin_drag(
    KingdomsIWnd& frame, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::iwnd_left_down(&frame, message, access);
}

bool iwnd_drag(KingdomsIWnd& frame, const WindowMessage* message, const ToolkitAccess& access) {
    return ops::iwnd_mouse_move(&frame, message, k_frame_move_margin, access);
}

bool iwnd_handle_enter(
    KingdomsIWnd& frame, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::iwnd_key_down(
        &frame, message, toolkit_rules::keys(), toolkit_rules::frame_open_state, access
    );
}

KingdomsIWnd*
iwnd_load_from_stream(KingdomsIWnd& window, std::istream& stream, const GridPageHooks& hooks) {
    skip_number(stream);
    window.dragging = read_byte_field(stream, window.dragging);
    window.anchor_x = read_number(stream, window.anchor_x);
    window.anchor_y = read_number(stream, window.anchor_y);
    (void)iwindow_load_from_stream(window.window, stream, hooks);
    return &window;
}

uint32_t
iwnd_write_to_stream(const KingdomsIWnd& window, std::ostream& stream, const GridPageHooks& hooks) {
    write_number(stream, k_leading_count);
    write_byte_field(stream, window.dragging);
    write_number(stream, window.anchor_x);
    write_number(stream, window.anchor_y);
    end_line(stream);
    return require_call(hooks.write_window_base, "write window")(
        hooks.context, window.window.window, stream
    );
}

BlankMainFrame* gui_init_blank_mainframe(BlankMainFrame& frame) {
    frame.block = KingdomsUiBlock{};
    for (int32_t& word : frame.head) {
        word = 0;
    }
    for (int32_t& word : frame.tail) {
        word = 0;
    }
    return &frame;
}

} // namespace oa::kingdoms::ui::gui
