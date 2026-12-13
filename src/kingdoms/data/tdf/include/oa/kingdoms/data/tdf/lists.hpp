// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A counted string, an empty list of wide nodes, an empty list of narrow
// nodes, and a copy of four counted strings.
#pragma once

#include "oa/base/layout.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::tdf::lists {

/// Counted string: a leading byte, then the text, its length and its capacity.
///
/// The byte before the text is the share count. 0 means one owner. Each
/// further owner adds one. 254 and above are not shared: 255 is freed on
/// release the way a sole owner is. The three bytes after the leading byte
/// are not written by these routines. Length and capacity follow the text
/// pointer, so their positions follow the pointer width. The leading byte,
/// the gap and the text pointer do not.
#pragma pack(push, 1)

struct CountedString {
    uint8_t lead{};
    uint8_t gap[3]{};
    char* text{};
    uint32_t length{};
    uint32_t capacity{};
};

#pragma pack(pop)

OA_ASSERT_OFFSET(CountedString, lead, 0);
OA_ASSERT_OFFSET(CountedString, gap, 1);
OA_ASSERT_OFFSET(CountedString, text, 4);

/// One node of a wide list. The block is 72 bytes on every host. Only the two
/// links are set. They are real pointers, so the carried tail absorbs the
/// pointer width and the block stays 72 bytes.
#pragma pack(push, 1)

struct WideNode {
    WideNode* next{};
    WideNode* previous{};
    uint8_t carried[0x48 - 2 * sizeof(void*)]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(WideNode, 0x48);
OA_ASSERT_OFFSET(WideNode, next, 0);
OA_ASSERT_OFFSET(WideNode, previous, sizeof(void*));

/// One node of a narrow list. The block is 44 bytes on every host. Only the
/// two links are set. Packing keeps that size where a pointer's alignment
/// would round 44 bytes up.
#pragma pack(push, 1)

struct NarrowNode {
    NarrowNode* next{};
    NarrowNode* previous{};
    uint8_t carried[0x2c - 2 * sizeof(void*)]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(NarrowNode, 0x2c);
OA_ASSERT_OFFSET(NarrowNode, next, 0);
OA_ASSERT_OFFSET(NarrowNode, previous, sizeof(void*));

/// A counted string, a mark, and an empty wide-node list.
#pragma pack(push, 1)

struct WideNodeList {
    CountedString name{};
    uint32_t mark{};
    uint8_t mark_high{};
    uint8_t gap_after_mark[3]{};
    WideNode* head{};
    uint32_t count{};
    WideNode* current{};
};

#pragma pack(pop)

/// A counted string and an empty narrow-node list.
///
/// `capacity_high` is the high byte of the source string's capacity.
/// `spare` is cleared when the list is built.
#pragma pack(push, 1)

struct NarrowNodeList {
    CountedString name{};
    uint8_t capacity_high{};
    uint8_t gap_after_capacity[3]{};
    NarrowNode* head{};
    uint32_t count{};
    NarrowNode* current{};
    uint32_t spare{};
};

#pragma pack(pop)

/// Four counted strings, one after another.
struct FourCountedStrings {
    CountedString text[4]{};
};

/// Hook for a wide node already on the list when the list is built.
///
/// `unlink_wide_node` runs only when the new list is not empty. It receives
/// the list, writes the node's former next pointer to `out_next`, unlinks the
/// node, releases what the node holds, frees the node, and decrements
/// `list->count`. The caller keeps the next pointer it saved and does not
/// walk through `out_next`. An unset hook ends the program naming
/// `unlink_wide_node`. The module that unlinks a wide node binds this hook.
struct WideListHooks {
    void* context = nullptr;
    void (*unlink_wide_node)(
        void* context, WideNodeList* list, WideNode** out_next, WideNode* node
    ) = nullptr;
};

/// Hook for a narrow node already on the list when the list is built.
///
/// `unlink_narrow_node` runs only when the new list is not empty. It receives
/// the list, writes the node's former next pointer to `out_next`, unlinks the
/// node, releases the node's nested list and its string, frees the node, and
/// decrements `list->count`. The caller keeps the next pointer it saved and
/// does not walk through `out_next`. An unset hook ends the program naming
/// `unlink_narrow_node`. The module that unlinks a narrow node binds this hook.
struct NarrowListHooks {
    void* context = nullptr;
    void (*unlink_narrow_node)(
        void* context, NarrowNodeList* list, NarrowNode** out_next, NarrowNode* node
    ) = nullptr;
};

/// Builds a counted string, a mark and an empty wide-node list, and releases the source.
///
/// A share count below 254 shares the source buffer and then drops the
/// source's hold, so one owner finishes still the only owner of that buffer.
/// A count of 254 or 255 is copied. Release then frees a buffer whose count
/// is 0 or 255. The mark is stored whole and its high byte is stored beside
/// it. The list head is one 72-byte node linked to itself. The count is 0
/// and the current node is that head. The bytes after the leading byte, and
/// the three bytes after the high mark byte, are left as they were.
///
/// @param[out] dest list to build
/// @param[in,out] source string to take; its buffer is released
/// @param mark value stored on the list
/// @param hooks unlink for a node already on the list
/// @return `dest`
WideNodeList* make_wide_node_list(
    WideNodeList& dest, CountedString& source, uint32_t mark, const WideListHooks& hooks
);

/// Builds a counted string and an empty narrow-node list, and releases the source.
///
/// The string is taken as `make_wide_node_list` takes one. The byte beside
/// the string is the high byte of the source capacity, read before the source
/// is released. The list head is one 44-byte node linked to itself. The count
/// is 0, the current node is that head, and `spare` is cleared. The bytes
/// after the leading byte, and the three bytes after the capacity byte, are
/// left as they were.
///
/// @param[out] dest list to build
/// @param[in,out] source string to take; its buffer is released
/// @param hooks unlink for a node already on the list
/// @return `dest`
NarrowNodeList*
make_narrow_node_list(NarrowNodeList& dest, CountedString& source, const NarrowListHooks& hooks);

/// Copies four counted strings onto `dest`.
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
