// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A counted string and its release, the wide and narrow node lists, and a copy
// of four counted strings.
#pragma once

#include "oa/base/layout.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::tdf::lists {

struct WideNode;
struct NarrowNode;

#pragma pack(push, 1)

/// Counted string: a leading byte, then the text, its length and its capacity.
///
/// The byte before the text is the share count. 0 means one owner. Each
/// further owner adds one. 254 and above are not shared: 255 is freed on
/// release the way a sole owner is. The three bytes after the leading byte
/// are not written by these routines. Length and capacity follow the text
/// pointer, so their positions follow the pointer width. The leading byte,
/// the gap and the text pointer do not.
struct CountedString {
    uint8_t lead{};
    uint8_t gap[3]{};
    char* text{};
    uint32_t length{};
    uint32_t capacity{};
};

/// Four counted strings, one after another.
struct FourCountedStrings {
    CountedString text[4]{};
};

/// The list part of a wide-node list: a byte, the head node and the count.
///
/// This part, not the whole list object, is what an unlink or a clear of the
/// list receives. `tag` is the high byte of the mark `make_wide_node_list`
/// stores beside it.
struct WideList {
    uint8_t tag{};
    uint8_t gap[3]{};
    WideNode* head{};
    uint32_t count{};
};

/// A counted string, a mark, the list part and the current node.
struct WideNodeList {
    CountedString name{};
    uint32_t mark{};
    WideList nodes{};
    WideNode* current{};
};

/// One node of a wide list: two links, then four counted strings.
struct WideNode {
    WideNode* next{};
    WideNode* previous{};
    FourCountedStrings texts{};
};

/// The list part of a narrow-node list: a byte, the head node and the count.
///
/// This part, not the whole list object, is what an unlink or a clear of the
/// list receives. `tag` is the high byte of the source string's capacity,
/// which `make_narrow_node_list` stores beside the string.
struct NarrowList {
    uint8_t tag{};
    uint8_t gap[3]{};
    NarrowNode* head{};
    uint32_t count{};
};

/// A counted string, the list part, the current node and a spare word.
///
/// `spare` is cleared when the list is built.
struct NarrowNodeList {
    CountedString name{};
    NarrowList nodes{};
    NarrowNode* current{};
    uint32_t spare{};
};

/// One node of a narrow list: two links, then a whole wide-node list.
struct NarrowNode {
    NarrowNode* next{};
    NarrowNode* previous{};
    WideNodeList group{};
};

#pragma pack(pop)

// Positions that do not depend on the pointer width.
OA_ASSERT_OFFSET(CountedString, lead, 0);
OA_ASSERT_OFFSET(CountedString, gap, 1);
OA_ASSERT_OFFSET(CountedString, text, 4);
OA_ASSERT_OFFSET(FourCountedStrings, text, 0);
OA_ASSERT_OFFSET(WideList, tag, 0);
OA_ASSERT_OFFSET(WideList, gap, 1);
OA_ASSERT_OFFSET(WideList, head, 4);
OA_ASSERT_OFFSET(NarrowList, tag, 0);
OA_ASSERT_OFFSET(NarrowList, gap, 1);
OA_ASSERT_OFFSET(NarrowList, head, 4);
OA_ASSERT_OFFSET(WideNodeList, name, 0);
OA_ASSERT_OFFSET(NarrowNodeList, name, 0);
OA_ASSERT_OFFSET(WideNode, next, 0);
OA_ASSERT_OFFSET(NarrowNode, next, 0);

#if UINTPTR_MAX == 0xffffffffu
// Where a pointer is four bytes the records are the game's own.
OA_ASSERT_SIZE(CountedString, 0x10);
OA_ASSERT_OFFSET(CountedString, length, 0x8);
OA_ASSERT_OFFSET(CountedString, capacity, 0xc);
OA_ASSERT_SIZE(FourCountedStrings, 0x40);
OA_ASSERT_SIZE(WideList, 0xc);
OA_ASSERT_OFFSET(WideList, count, 0x8);
OA_ASSERT_SIZE(NarrowList, 0xc);
OA_ASSERT_OFFSET(NarrowList, count, 0x8);
OA_ASSERT_SIZE(WideNodeList, 0x24);
OA_ASSERT_OFFSET(WideNodeList, mark, 0x10);
OA_ASSERT_OFFSET(WideNodeList, nodes, 0x14);
OA_ASSERT_OFFSET(WideNodeList, current, 0x20);
OA_ASSERT_SIZE(NarrowNodeList, 0x24);
OA_ASSERT_OFFSET(NarrowNodeList, nodes, 0x10);
OA_ASSERT_OFFSET(NarrowNodeList, current, 0x1c);
OA_ASSERT_OFFSET(NarrowNodeList, spare, 0x20);
OA_ASSERT_SIZE(WideNode, 0x48);
OA_ASSERT_OFFSET(WideNode, previous, 0x4);
OA_ASSERT_OFFSET(WideNode, texts, 0x8);
OA_ASSERT_SIZE(NarrowNode, 0x2c);
OA_ASSERT_OFFSET(NarrowNode, previous, 0x4);
OA_ASSERT_OFFSET(NarrowNode, group, 0x8);
#elif UINTPTR_MAX == 0xffffffffffffffffu
// Where a pointer is eight bytes each pointer takes four bytes more.
OA_ASSERT_SIZE(CountedString, 0x14);
OA_ASSERT_OFFSET(CountedString, length, 0xc);
OA_ASSERT_OFFSET(CountedString, capacity, 0x10);
OA_ASSERT_SIZE(FourCountedStrings, 0x50);
OA_ASSERT_SIZE(WideList, 0x10);
OA_ASSERT_OFFSET(WideList, count, 0xc);
OA_ASSERT_SIZE(NarrowList, 0x10);
OA_ASSERT_OFFSET(NarrowList, count, 0xc);
OA_ASSERT_SIZE(WideNodeList, 0x30);
OA_ASSERT_OFFSET(WideNodeList, mark, 0x14);
OA_ASSERT_OFFSET(WideNodeList, nodes, 0x18);
OA_ASSERT_OFFSET(WideNodeList, current, 0x28);
OA_ASSERT_SIZE(NarrowNodeList, 0x30);
OA_ASSERT_OFFSET(NarrowNodeList, nodes, 0x14);
OA_ASSERT_OFFSET(NarrowNodeList, current, 0x24);
OA_ASSERT_OFFSET(NarrowNodeList, spare, 0x2c);
OA_ASSERT_SIZE(WideNode, 0x60);
OA_ASSERT_OFFSET(WideNode, previous, 0x8);
OA_ASSERT_OFFSET(WideNode, texts, 0x10);
OA_ASSERT_SIZE(NarrowNode, 0x40);
OA_ASSERT_OFFSET(NarrowNode, previous, 0x8);
OA_ASSERT_OFFSET(NarrowNode, group, 0x10);
#endif

/// Releases a counted string.
///
/// A null text frees nothing. Otherwise a share count of 0 or 255 frees the
/// block that starts at the share byte, and any other count goes down by one.
/// Then the text, the length and the capacity are cleared. The leading byte
/// and the three bytes after it are left as they were.
///
/// @param[in,out] string string to release
void release_counted_string(CountedString& string);

/// Hook for a wide node already on the list when the list is built.
///
/// `unlink_wide_node` runs only when the new list is not empty. It receives
/// the list part, writes the node's former next pointer to `out_next`, unlinks
/// the node, releases its four strings, frees the node, and decrements
/// `list->count`. The caller keeps the next pointer it saved and does not walk
/// through `out_next`. An unset hook ends the program naming
/// `unlink_wide_node`. The module that unlinks a wide node binds this hook.
struct WideListHooks {
    void* context = nullptr;
    void (*unlink_wide_node)(void* context, WideList* list, WideNode** out_next, WideNode* node) =
        nullptr;
};

/// Hook for a narrow node already on the list when the list is built.
///
/// `unlink_narrow_node` runs only when the new list is not empty. It receives
/// the list part, writes the node's former next pointer to `out_next`, unlinks
/// the node, releases the wide list inside it and that list's string, frees
/// the node, and decrements `list->count`. The caller keeps the next pointer
/// it saved and does not walk through `out_next`. An unset hook ends the
/// program naming `unlink_narrow_node`. The module that unlinks a narrow node
/// binds this hook.
struct NarrowListHooks {
    void* context = nullptr;
    void (*unlink_narrow_node)(
        void* context, NarrowList* list, NarrowNode** out_next, NarrowNode* node
    ) = nullptr;
};

/// Builds a counted string, a mark and an empty wide-node list, and releases the source.
///
/// A share count below 254 shares the source buffer and then drops the
/// source's hold, so one owner finishes still the only owner of that buffer.
/// A count of 254 or 255 is copied. A text whose length is 0 leaves the
/// string empty. The mark is stored whole and its high byte is the list
/// part's `tag`. The head is one block of `sizeof(WideNode)` bytes whose two
/// links point at itself; nothing else of it is written. The count is 0 and
/// the current node is that head. Last, the source is released as
/// `release_counted_string` releases a string, but the caller's `source`
/// keeps its fields. The three bytes after the leading byte, and the three
/// after `tag`, are left as they were.
///
/// @param[out] dest list to build
/// @param[in] source string to take; its buffer is released, its fields are kept
/// @param mark value stored on the list
/// @param hooks unlink for a node already on the list
/// @return `dest`
WideNodeList* make_wide_node_list(
    WideNodeList& dest, CountedString& source, uint32_t mark, const WideListHooks& hooks
);

/// Builds a counted string and an empty narrow-node list, and releases the source.
///
/// The string is taken as `make_wide_node_list` takes one. The list part's
/// `tag` is the high byte of the source's capacity, not of the string's own.
/// The head is one block of `sizeof(NarrowNode)` bytes whose two links point
/// at itself; nothing else of it is written. The count is 0, `spare` is
/// cleared, and the current node is that head. Last, the source is released
/// as `make_wide_node_list` releases it, and the caller's `source` keeps its
/// fields. The three bytes after the leading byte, and the three after `tag`,
/// are left as they were.
///
/// @param[out] dest list to build
/// @param[in] source string to take; its buffer is released, its fields are kept
/// @param hooks unlink for a node already on the list
/// @return `dest`
NarrowNodeList*
make_narrow_node_list(NarrowNodeList& dest, CountedString& source, const NarrowListHooks& hooks);

/// Copies four counted strings onto `dest`, first to last.
///
/// Each leading byte is copied. A share count below 254 shares that buffer,
/// so the source keeps its hold and gains one. A count of 254 or 255 is
/// copied and the source count is left as it was. The source is not released.
/// The three bytes after each leading byte are left as they were.
///
/// @param[out] dest four strings to fill
/// @param source four strings to copy
/// @return `dest`
FourCountedStrings*
tdf_copy_four_strings(FourCountedStrings& dest, const FourCountedStrings& source);

/// Names the routines of this unit that have no body yet.
///
/// @return the names; each routine of this unit has a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::tdf::lists
