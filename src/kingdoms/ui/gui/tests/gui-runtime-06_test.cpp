// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window construction, pointer events, descendants and per-state images.
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/test/check.hpp"

#if OA_GUI_TOOLKIT_TESTS
#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#endif

#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace gui = oa::kingdoms::ui::gui;

// Reference cases, generated: set zxzzspzggm, 2 cases. Do not edit by hand.
enum ImageInfoBuffer : int8_t { image_info_ui, image_info_handler, image_info_outputs };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ImageInfoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ImageInfoCase {
    ImageInfoRef self{};
    int32_t index{};
    ImageInfoRef file{};
    ImageInfoRef label{};
    ImageInfoRef tag{};
    ImageInfoRef kind{};
    ImageInfoRef ui_images{};
    uint32_t outputs_words[4]{};
    /// Index into image_info_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into image_info_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ImageInfoCase image_info_cases[] = {
    {{image_info_ui, 0},
     -1,
     {image_info_outputs, 0},
     {image_info_outputs, 4},
     {image_info_outputs, 8},
     {image_info_outputs, 12},
     {image_info_handler, 0},
     {10u, 20u, 30u, 40u},
     0,
     2,
     0,
     1},
    {{image_info_ui, 0},
     7,
     {image_info_outputs, 0},
     {image_info_outputs, 4},
     {image_info_outputs, 8},
     {image_info_outputs, 12},
     {image_info_handler, 0},
     {10u, 20u, 30u, 40u},
     2,
     4,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ImageInfoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ImageInfoChange image_info_changes[] = {
    {image_info_outputs, 0, 0x1f},
    {image_info_outputs, 4, 0x20},
    {image_info_outputs, 0, 0x21},
    {image_info_outputs, 4, 0x22},
    {image_info_outputs, 8, 0x23},
    {image_info_outputs, 12, 0x24},
};

enum ImageInfoCalled : uint8_t { image_info_calls_copy };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ImageInfoCall {
    ImageInfoCalled called{};
    uint8_t argument_count{};
    ImageInfoRef arguments[6]{};
    ImageInfoRef result{};
};

inline constexpr ImageInfoCall image_info_calls[] = {
    {image_info_calls_copy,
     6,
     {{image_info_handler, 0},
      {-1, 4294967295},
      {image_info_outputs, 0},
      {image_info_outputs, 4},
      {image_info_outputs, 8},
      {image_info_outputs, 12}},
     {-1, 0}},
    {image_info_calls_copy,
     6,
     {{image_info_handler, 0},
      {-1, 7},
      {image_info_outputs, 0},
      {image_info_outputs, 4},
      {image_info_outputs, 8},
      {image_info_outputs, 12}},
     {-1, 0}},
};
// End of reference cases zxzzspzggm.

// Reference cases, generated: set knjgqysxzm, 1 case. Do not edit by hand.
enum DialogBuffer : int8_t { dialog_window, dialog_images, dialog_labels, dialog_sounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogCase {
    const char* name{};
    DialogRef self{};
    DialogRef result{};
    /// Index into dialog_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dialog_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DialogCase dialog_cases[] = {
    {"complete base", {dialog_window, 0}, {dialog_window, 0}, 0, 129, 0, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DialogChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DialogChange dialog_changes[] = {
    {dialog_window, 4, 0x00},   {dialog_window, 5, 0x00},   {dialog_window, 6, 0x00},
    {dialog_window, 7, 0x00},   {dialog_window, 8, 0x00},   {dialog_window, 9, 0x00},
    {dialog_window, 10, 0x00},  {dialog_window, 11, 0x00},  {dialog_window, 12, 0x00},
    {dialog_window, 13, 0x00},  {dialog_window, 14, 0x00},  {dialog_window, 15, 0x00},
    {dialog_window, 16, 0x00},  {dialog_window, 17, 0x00},  {dialog_window, 18, 0x00},
    {dialog_window, 19, 0x00},  {dialog_window, 20, 0x00},  {dialog_window, 21, 0x01},
    {dialog_window, 22, 0x00},  {dialog_window, 23, 0x00},  {dialog_window, 24, 0x11},
    {dialog_window, 25, 0x00},  {dialog_window, 26, 0x00},  {dialog_window, 27, 0x00},
    {dialog_window, 28, 0xff},  {dialog_window, 29, 0xff},  {dialog_window, 30, 0xff},
    {dialog_window, 31, 0xff},  {dialog_window, 32, 0xff},  {dialog_window, 33, 0xff},
    {dialog_window, 34, 0xff},  {dialog_window, 35, 0xff},  {dialog_window, 36, 0x00},
    {dialog_window, 37, 0x00},  {dialog_window, 38, 0x00},  {dialog_window, 39, 0x00},
    {dialog_window, 40, 0x00},  {dialog_window, 41, 0x00},  {dialog_window, 42, 0x00},
    {dialog_window, 43, 0x00},  {dialog_window, 44, 0x00},  {dialog_window, 48, 0x00},
    {dialog_window, 49, 0x00},  {dialog_window, 50, 0x00},  {dialog_window, 51, 0x00},
    {dialog_window, 52, 0x00},  {dialog_window, 53, 0x00},  {dialog_window, 54, 0x00},
    {dialog_window, 55, 0x00},  {dialog_window, 56, 0x00},  {dialog_window, 57, 0x00},
    {dialog_window, 58, 0x00},  {dialog_window, 59, 0x00},  {dialog_window, 60, 0x01},
    {dialog_window, 61, 0x00},  {dialog_window, 62, 0x00},  {dialog_window, 63, 0x00},
    {dialog_window, 64, 0x02},  {dialog_window, 65, 0x00},  {dialog_window, 66, 0x00},
    {dialog_window, 67, 0x00},  {dialog_window, 68, 0x00},  {dialog_window, 72, 0x00},
    {dialog_window, 73, 0x11},  {dialog_window, 74, 0x00},  {dialog_window, 75, 0x38},
    {dialog_window, 76, 0x08},  {dialog_window, 77, 0x11},  {dialog_window, 78, 0x00},
    {dialog_window, 79, 0x38},  {dialog_window, 80, 0x08},  {dialog_window, 81, 0x11},
    {dialog_window, 82, 0x00},  {dialog_window, 83, 0x38},  {dialog_window, 84, 0x00},
    {dialog_window, 88, 0x00},  {dialog_window, 89, 0x12},  {dialog_window, 90, 0x00},
    {dialog_window, 91, 0x38},  {dialog_window, 92, 0x08},  {dialog_window, 93, 0x12},
    {dialog_window, 94, 0x00},  {dialog_window, 95, 0x38},  {dialog_window, 96, 0x08},
    {dialog_window, 97, 0x12},  {dialog_window, 98, 0x00},  {dialog_window, 99, 0x38},
    {dialog_window, 100, 0x00}, {dialog_window, 104, 0x00}, {dialog_window, 105, 0x13},
    {dialog_window, 106, 0x00}, {dialog_window, 107, 0x38}, {dialog_window, 108, 0x08},
    {dialog_window, 109, 0x13}, {dialog_window, 110, 0x00}, {dialog_window, 111, 0x38},
    {dialog_window, 112, 0x08}, {dialog_window, 113, 0x13}, {dialog_window, 114, 0x00},
    {dialog_window, 115, 0x38}, {dialog_window, 116, 0xff}, {dialog_window, 117, 0xff},
    {dialog_window, 118, 0xff}, {dialog_window, 119, 0xff}, {dialog_window, 120, 0x01},
    {dialog_images, 0, 0xff},   {dialog_images, 1, 0xff},   {dialog_images, 2, 0xff},
    {dialog_images, 3, 0xff},   {dialog_images, 4, 0xff},   {dialog_images, 5, 0xff},
    {dialog_images, 6, 0xff},   {dialog_images, 7, 0xff},   {dialog_labels, 0, 0xff},
    {dialog_labels, 1, 0xff},   {dialog_labels, 2, 0xff},   {dialog_labels, 3, 0xff},
    {dialog_labels, 4, 0xff},   {dialog_labels, 5, 0xff},   {dialog_labels, 6, 0xff},
    {dialog_labels, 7, 0xff},   {dialog_sounds, 0, 0xff},   {dialog_sounds, 1, 0xff},
    {dialog_sounds, 2, 0xff},   {dialog_sounds, 3, 0xff},   {dialog_sounds, 4, 0xff},
    {dialog_sounds, 5, 0xff},   {dialog_sounds, 6, 0xff},   {dialog_sounds, 7, 0xff},
};

enum DialogCalled : uint8_t { dialog_calls_allocate, dialog_calls_free, dialog_calls_color };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogCall {
    DialogCalled called{};
    uint8_t argument_count{};
    DialogRef arguments[4]{};
    DialogRef result{};
};

inline constexpr DialogCall dialog_calls[] = {
    {dialog_calls_allocate, 1, {{-1, 8}}, {dialog_images, 0}},
    {dialog_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {dialog_calls_allocate, 1, {{-1, 8}}, {dialog_labels, 0}},
    {dialog_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {dialog_calls_allocate, 1, {{-1, 8}}, {dialog_sounds, 0}},
    {dialog_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {dialog_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 17}},
};
// End of reference cases knjgqysxzm.

// Reference cases, generated: set sjrpwxwrhr, 9 cases. Do not edit by hand.
enum DescendantBuffer : int8_t {
    descendant_window,
    descendant_branch,
    descendant_leaf,
    descendant_other,
    descendant_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DescendantRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DescendantCase {
    DescendantRef self{};
    DescendantRef target{};
    DescendantRef window_begin{};
    DescendantRef window_end{};
    DescendantRef branch_begin{};
    DescendantRef branch_end{};
    DescendantRef slots_items[6]{};
    uint8_t result{};
};

inline constexpr DescendantCase descendant_cases[] = {
    {{descendant_window, 0},
     {-1, 0},
     {descendant_slots, 0},
     {descendant_slots, 12},
     {descendant_slots, 12},
     {descendant_slots, 20},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     0u},
    {{descendant_window, 0},
     {descendant_leaf, 0},
     {descendant_slots, 0},
     {descendant_slots, 0},
     {descendant_slots, 12},
     {descendant_slots, 20},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     0u},
    {{descendant_window, 0},
     {descendant_window, 0},
     {descendant_slots, 0},
     {descendant_slots, 12},
     {descendant_slots, 12},
     {descendant_slots, 20},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     0u},
    {{descendant_window, 0},
     {descendant_branch, 0},
     {descendant_slots, 0},
     {descendant_slots, 8},
     {descendant_slots, 12},
     {descendant_slots, 12},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     1u},
    {{descendant_window, 0},
     {descendant_leaf, 0},
     {descendant_slots, 0},
     {descendant_slots, 8},
     {descendant_slots, 12},
     {descendant_slots, 20},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     1u},
    {{descendant_window, 0},
     {descendant_leaf, 0},
     {descendant_slots, 0},
     {descendant_slots, 12},
     {descendant_slots, 12},
     {descendant_slots, 16},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     0u},
    {{descendant_window, 0},
     {descendant_other, 0},
     {descendant_slots, 0},
     {descendant_slots, 12},
     {descendant_slots, 12},
     {descendant_slots, 20},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     1u},
    {{descendant_window, 0},
     {descendant_other, 0},
     {descendant_slots, 0},
     {descendant_slots, 8},
     {descendant_slots, 12},
     {descendant_slots, 20},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     0u},
    {{descendant_window, 0},
     {descendant_branch, 0},
     {descendant_slots, 0},
     {descendant_slots, 4},
     {descendant_slots, 12},
     {descendant_slots, 16},
     {{-1, 0},
      {descendant_branch, 0},
      {descendant_other, 0},
      {-1, 0},
      {descendant_leaf, 0},
      {descendant_other, 0}},
     0u},
};
// End of reference cases sjrpwxwrhr.

// Reference cases, generated: set qhqskkxsgy, 5 cases. Do not edit by hand.
enum MotionBuffer : int8_t { motion_window, motion_message, motion_ops, motion_other };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MotionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MotionCase {
    MotionRef self{};
    MotionRef event{};
    MotionRef window_table{};
    int32_t window_cursor{};
    int32_t message_x{};
    int32_t message_y{};
    uint8_t result{};
    /// Index into motion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MotionCase motion_cases[] = {
    {{motion_window, 0}, {-1, 0}, {motion_ops, 0}, 6, -21, 501, 0u, 0, 0},
    {{motion_window, 0}, {motion_message, 0}, {motion_ops, 0}, -1, -21, 501, 1u, 0, 2},
    {{motion_window, 0}, {motion_message, 0}, {motion_ops, 0}, 5, -21, 501, 1u, 2, 2},
    {{motion_window, 0}, {motion_message, 0}, {motion_ops, 0}, 72, -21, 501, 1u, 4, 3},
    {{motion_window, 0}, {motion_message, 0}, {motion_ops, 0}, 0, -21, 501, 1u, 7, 3},
};

enum MotionCalled : uint8_t { motion_calls_captured, motion_calls_hit, motion_calls_cursor };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MotionCall {
    MotionCalled called{};
    uint8_t argument_count{};
    MotionRef arguments[3]{};
    MotionRef result{};
};

inline constexpr MotionCall motion_calls[] = {
    {motion_calls_captured, 0, {}, {motion_window, 0}},
    {motion_calls_cursor, 1, {{-1, 4294967295}}, {-1, 0}},
    {motion_calls_captured, 0, {}, {-1, 0}},
    {motion_calls_hit, 3, {{motion_window, 0}, {-1, 4294967275}, {-1, 501}}, {-1, 256}},
    {motion_calls_captured, 0, {}, {motion_other, 0}},
    {motion_calls_hit, 3, {{motion_window, 0}, {-1, 4294967275}, {-1, 501}}, {-1, 1}},
    {motion_calls_cursor, 1, {{-1, 72}}, {-1, 0}},
    {motion_calls_captured, 0, {}, {-1, 0}},
    {motion_calls_hit, 3, {{motion_window, 0}, {-1, 4294967275}, {-1, 501}}, {-1, 255}},
    {motion_calls_cursor, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases qhqskkxsgy.

// Reference cases, generated: set nhkvmyrjhm, 9 cases. Do not edit by hand.
enum FrameBuffer : int8_t { frame_window, frame_images, frame_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FrameCase {
    FrameRef self{};
    int32_t index{};
    FrameRef path{};
    int32_t option{};
    int32_t window_count{};
    FrameRef window_frames{};
    int32_t images_ids[4]{};
    uint8_t file_text[4]{};
    /// Index into frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FrameCase frame_cases[] = {
    {{frame_window, 0},
     -1,
     {frame_file, 0},
     37,
     3,
     {frame_images, 0},
     {1, 2, 3, 4},
     {97u, 98u, 99u, 0u},
     0,
     0,
     0,
     0},
    {{frame_window, 0},
     3,
     {frame_file, 0},
     37,
     3,
     {frame_images, 0},
     {1, 2, 3, 4},
     {97u, 98u, 99u, 0u},
     0,
     0,
     0,
     0},
    {{frame_window, 0},
     0,
     {frame_file, 0},
     37,
     0,
     {frame_images, 0},
     {1, 2, 3, 4},
     {97u, 98u, 99u, 0u},
     0,
     0,
     0,
     0},
    {{frame_window, 0},
     0,
     {frame_file, 0},
     37,
     3,
     {frame_images, 0},
     {0, 2, 3, 4},
     {97u, 98u, 99u, 0u},
     0,
     1,
     0,
     2},
    {{frame_window, 0},
     2,
     {frame_file, 0},
     37,
     3,
     {frame_images, 0},
     {1, 2, -1, 4},
     {120u, 0u, 0u, 0u},
     1,
     4,
     2,
     1},
    {{frame_window, 0},
     1,
     {-1, 0},
     37,
     3,
     {frame_images, 0},
     {1, 2, 3, 4},
     {0u, 0u, 0u, 0u},
     5,
     4,
     3,
     1},
    {{frame_window, 0},
     0,
     {frame_file, 0},
     37,
     3,
     {frame_images, 0},
     {8, 2, 3, 4},
     {0u, 0u, 0u, 0u},
     9,
     4,
     4,
     1},
    {{frame_window, 0},
     2,
     {frame_file, 0},
     37,
     3,
     {frame_images, 0},
     {1, 2, -3, 4},
     {0u, 0u, 0u, 0u},
     13,
     1,
     5,
     0},
    {{frame_window, 0},
     1,
     {frame_file, 0},
     37,
     3,
     {frame_images, 0},
     {1, 5, 3, 4},
     {122u, 0u, 0u, 0u},
     14,
     4,
     5,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FrameChange frame_changes[] = {
    {frame_images, 0, 0x2a},
    {frame_images, 8, 0x01},
    {frame_images, 9, 0x01},
    {frame_images, 10, 0x00},
    {frame_images, 11, 0x00},
    {frame_images, 4, 0xff},
    {frame_images, 5, 0xff},
    {frame_images, 6, 0xff},
    {frame_images, 7, 0xff},
    {frame_images, 0, 0xff},
    {frame_images, 1, 0xff},
    {frame_images, 2, 0xff},
    {frame_images, 3, 0xff},
    {frame_images, 8, 0xff},
    {frame_images, 4, 0xff},
    {frame_images, 5, 0xff},
    {frame_images, 6, 0xff},
    {frame_images, 7, 0xff},
};

enum FrameCalled : uint8_t { frame_calls_release, frame_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameCall {
    FrameCalled called{};
    uint8_t argument_count{};
    FrameRef arguments[2]{};
    FrameRef result{};
};

inline constexpr FrameCall frame_calls[] = {
    {frame_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {frame_calls_load, 2, {{frame_file, 0}, {-1, 37}}, {-1, 42}},
    {frame_calls_load, 2, {{frame_file, 0}, {-1, 37}}, {-1, 257}},
    {frame_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {frame_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {frame_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {frame_calls_load, 2, {{frame_file, 0}, {-1, 37}}, {-1, 4294967295}},
};
// End of reference cases nhkvmyrjhm.

/// Gives each case buffer a distinct nonzero reference.
oa_ref32 token(auto ref) {
    return ref.buffer < 0 ? 0 : static_cast<oa_ref32>((ref.buffer + 1) * 256 + ref.offset);
}

/// Applies the recorded byte changes to a copy, leaving every other byte intact.
template <class T>
T changed(T before, const auto& c, const auto& changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& edit : std::span(changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(edit.buffer == buffer);
        bytes[edit.offset] = static_cast<std::byte>(edit.value);
    }
    return before;
}

void check_image_info() {
    for (const auto& c : image_info_cases) {
        KingdomsUi ui{};
        ui.image_handler = token(c.ui_images);

        struct Copy {
            const ImageInfoCase& input;
            std::array<uint32_t, 4> outputs;
            unsigned calls{};
        } copy{c, std::to_array(c.outputs_words)};

        const auto expected = changed(copy.outputs, c, image_info_changes, image_info_outputs);
        gui::ImageInfoHooks hooks{&copy};
        hooks.copy_indexed_strings = [](void* context,
                                        oa_ref32 handler,
                                        int32_t index,
                                        oa_ref32& file,
                                        oa_ref32& label,
                                        uint32_t& tag,
                                        uint32_t& kind) {
            auto& state = *static_cast<Copy*>(context);
            const auto& call = image_info_calls[state.input.first_call];
            ++state.calls;
            OA_CHECK(call.called == image_info_calls_copy && call.argument_count == 6);
            OA_CHECK(handler == token(call.arguments[0]));
            OA_CHECK(static_cast<uint32_t>(index) == call.arguments[1].offset);
            uint32_t* outputs[]{&file, &label, &tag, &kind};
            for (int i = 0; i < 4; ++i) {
                const auto ref = call.arguments[i + 2];
                OA_CHECK(ref.buffer == image_info_outputs);
                OA_CHECK(outputs[i] == state.outputs.data() + ref.offset / 4);
            }
            if (index == -1) {
                file = 31;
                label = 32;
            } else {
                file = 33;
                label = 34;
                tag = 35;
                kind = 36;
            }
        };
        auto output = [&](ImageInfoRef ref) -> uint32_t& {
            return copy.outputs.at(static_cast<size_t>(ref.offset) / 4);
        };
        gui::gui_copy_image_info(
            ui, c.index, output(c.file), output(c.label), output(c.tag), output(c.kind), hooks
        );
        OA_CHECK(copy.calls == c.call_count);
        OA_CHECK(copy.outputs == expected);
    }
}

void check_descendants() {
    for (const auto& c : descendant_cases) {
        struct Tree {
            KingdomsWindow windows[4]{};
            const DescendantCase& input;
        } tree{{}, c};

        auto& root = tree.windows[c.self.buffer];
        root.children_begin = token(c.window_begin);
        root.children_end = token(c.window_end);
        auto& branch = tree.windows[descendant_branch];
        branch.children_begin = token(c.branch_begin);
        branch.children_end = token(c.branch_end);
        gui::WindowHooks hooks{&tree};
        hooks.child_at = [](void* context, oa_ref32 slot) {
            const auto& input = static_cast<Tree*>(context)->input;
            OA_CHECK(input.target.buffer != -1);
            const auto offset = slot - token(input.window_begin);
            OA_CHECK(offset % 4 == 0 && offset < 24);
            if (offset >= 24 || offset % 4 != 0) {
                std::exit(oa::test::check_exit_status());
            }
            return token(input.slots_items[offset / 4]);
        };
        hooks.window = [](void* context, oa_ref32 child) -> const KingdomsWindow& {
            const auto& store = *static_cast<Tree*>(context);
            OA_CHECK(child && child != token(store.input.target));
            return store.windows[child / 256 - 1];
        };
        OA_CHECK(
            static_cast<int>(gui::gui_has_descendant(root, token(c.target), hooks)) == c.result
        );
    }
}

/// Matches calls in order and returns the answer supplied for each one.
template <class Call>
struct Calls {
    std::span<const Call> remaining{};

    const Call& take(decltype(Call::called) kind) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty()) {
            static const Call missing{};
            return missing;
        }
        const auto& call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

// Reference cases, generated: set wkgzkkjtpz, 3 cases. Do not edit by hand.
enum PlainWindowBuffer : int8_t {
    plain_window_window,
    plain_window_images,
    plain_window_labels,
    plain_window_sounds
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlainWindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlainWindowCase {
    const char* name{};
    PlainWindowRef self{};
    PlainWindowRef result{};
    /// Index into plain_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into plain_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlainWindowCase plain_window_cases[] = {
    {"ordinary brush", {plain_window_window, 0}, {plain_window_window, 0}, 0, 129, 0, 7},
    {"first brush", {plain_window_window, 0}, {plain_window_window, 0}, 129, 129, 7, 7},
    {"unavailable brush", {plain_window_window, 0}, {plain_window_window, 0}, 258, 129, 14, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlainWindowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlainWindowChange plain_window_changes[] = {
    {plain_window_window, 4, 0x00},   {plain_window_window, 5, 0x00},
    {plain_window_window, 6, 0x00},   {plain_window_window, 7, 0x00},
    {plain_window_window, 8, 0x00},   {plain_window_window, 9, 0x00},
    {plain_window_window, 10, 0x00},  {plain_window_window, 11, 0x00},
    {plain_window_window, 12, 0x00},  {plain_window_window, 13, 0x00},
    {plain_window_window, 14, 0x00},  {plain_window_window, 15, 0x00},
    {plain_window_window, 16, 0x00},  {plain_window_window, 17, 0x00},
    {plain_window_window, 18, 0x00},  {plain_window_window, 19, 0x00},
    {plain_window_window, 20, 0x00},  {plain_window_window, 21, 0x01},
    {plain_window_window, 22, 0x00},  {plain_window_window, 23, 0x00},
    {plain_window_window, 24, 0x11},  {plain_window_window, 25, 0x00},
    {plain_window_window, 26, 0x00},  {plain_window_window, 27, 0x00},
    {plain_window_window, 28, 0xff},  {plain_window_window, 29, 0xff},
    {plain_window_window, 30, 0xff},  {plain_window_window, 31, 0xff},
    {plain_window_window, 32, 0xff},  {plain_window_window, 33, 0xff},
    {plain_window_window, 34, 0xff},  {plain_window_window, 35, 0xff},
    {plain_window_window, 36, 0x00},  {plain_window_window, 37, 0x00},
    {plain_window_window, 38, 0x00},  {plain_window_window, 39, 0x00},
    {plain_window_window, 40, 0x00},  {plain_window_window, 41, 0x00},
    {plain_window_window, 42, 0x00},  {plain_window_window, 43, 0x00},
    {plain_window_window, 44, 0x00},  {plain_window_window, 48, 0x00},
    {plain_window_window, 49, 0x00},  {plain_window_window, 50, 0x00},
    {plain_window_window, 51, 0x00},  {plain_window_window, 52, 0x00},
    {plain_window_window, 53, 0x00},  {plain_window_window, 54, 0x00},
    {plain_window_window, 55, 0x00},  {plain_window_window, 56, 0x00},
    {plain_window_window, 57, 0x00},  {plain_window_window, 58, 0x00},
    {plain_window_window, 59, 0x00},  {plain_window_window, 60, 0x01},
    {plain_window_window, 61, 0x00},  {plain_window_window, 62, 0x00},
    {plain_window_window, 63, 0x00},  {plain_window_window, 64, 0x02},
    {plain_window_window, 65, 0x00},  {plain_window_window, 66, 0x00},
    {plain_window_window, 67, 0x00},  {plain_window_window, 68, 0x00},
    {plain_window_window, 72, 0x00},  {plain_window_window, 73, 0x11},
    {plain_window_window, 74, 0x00},  {plain_window_window, 75, 0x38},
    {plain_window_window, 76, 0x08},  {plain_window_window, 77, 0x11},
    {plain_window_window, 78, 0x00},  {plain_window_window, 79, 0x38},
    {plain_window_window, 80, 0x08},  {plain_window_window, 81, 0x11},
    {plain_window_window, 82, 0x00},  {plain_window_window, 83, 0x38},
    {plain_window_window, 84, 0x00},  {plain_window_window, 88, 0x00},
    {plain_window_window, 89, 0x12},  {plain_window_window, 90, 0x00},
    {plain_window_window, 91, 0x38},  {plain_window_window, 92, 0x08},
    {plain_window_window, 93, 0x12},  {plain_window_window, 94, 0x00},
    {plain_window_window, 95, 0x38},  {plain_window_window, 96, 0x08},
    {plain_window_window, 97, 0x12},  {plain_window_window, 98, 0x00},
    {plain_window_window, 99, 0x38},  {plain_window_window, 100, 0x00},
    {plain_window_window, 104, 0x00}, {plain_window_window, 105, 0x13},
    {plain_window_window, 106, 0x00}, {plain_window_window, 107, 0x38},
    {plain_window_window, 108, 0x08}, {plain_window_window, 109, 0x13},
    {plain_window_window, 110, 0x00}, {plain_window_window, 111, 0x38},
    {plain_window_window, 112, 0x08}, {plain_window_window, 113, 0x13},
    {plain_window_window, 114, 0x00}, {plain_window_window, 115, 0x38},
    {plain_window_window, 116, 0xff}, {plain_window_window, 117, 0xff},
    {plain_window_window, 118, 0xff}, {plain_window_window, 119, 0xff},
    {plain_window_window, 120, 0x01}, {plain_window_images, 0, 0xff},
    {plain_window_images, 1, 0xff},   {plain_window_images, 2, 0xff},
    {plain_window_images, 3, 0xff},   {plain_window_images, 4, 0xff},
    {plain_window_images, 5, 0xff},   {plain_window_images, 6, 0xff},
    {plain_window_images, 7, 0xff},   {plain_window_labels, 0, 0xff},
    {plain_window_labels, 1, 0xff},   {plain_window_labels, 2, 0xff},
    {plain_window_labels, 3, 0xff},   {plain_window_labels, 4, 0xff},
    {plain_window_labels, 5, 0xff},   {plain_window_labels, 6, 0xff},
    {plain_window_labels, 7, 0xff},   {plain_window_sounds, 0, 0xff},
    {plain_window_sounds, 1, 0xff},   {plain_window_sounds, 2, 0xff},
    {plain_window_sounds, 3, 0xff},   {plain_window_sounds, 4, 0xff},
    {plain_window_sounds, 5, 0xff},   {plain_window_sounds, 6, 0xff},
    {plain_window_sounds, 7, 0xff},   {plain_window_window, 4, 0x00},
    {plain_window_window, 5, 0x00},   {plain_window_window, 6, 0x00},
    {plain_window_window, 7, 0x00},   {plain_window_window, 8, 0x00},
    {plain_window_window, 9, 0x00},   {plain_window_window, 10, 0x00},
    {plain_window_window, 11, 0x00},  {plain_window_window, 12, 0x00},
    {plain_window_window, 13, 0x00},  {plain_window_window, 14, 0x00},
    {plain_window_window, 15, 0x00},  {plain_window_window, 16, 0x00},
    {plain_window_window, 17, 0x00},  {plain_window_window, 18, 0x00},
    {plain_window_window, 19, 0x00},  {plain_window_window, 20, 0x00},
    {plain_window_window, 21, 0x01},  {plain_window_window, 22, 0x00},
    {plain_window_window, 23, 0x00},  {plain_window_window, 24, 0x00},
    {plain_window_window, 25, 0x00},  {plain_window_window, 26, 0x00},
    {plain_window_window, 27, 0x00},  {plain_window_window, 28, 0xff},
    {plain_window_window, 29, 0xff},  {plain_window_window, 30, 0xff},
    {plain_window_window, 31, 0xff},  {plain_window_window, 32, 0xff},
    {plain_window_window, 33, 0xff},  {plain_window_window, 34, 0xff},
    {plain_window_window, 35, 0xff},  {plain_window_window, 36, 0x00},
    {plain_window_window, 37, 0x00},  {plain_window_window, 38, 0x00},
    {plain_window_window, 39, 0x00},  {plain_window_window, 40, 0x00},
    {plain_window_window, 41, 0x00},  {plain_window_window, 42, 0x00},
    {plain_window_window, 43, 0x00},  {plain_window_window, 44, 0x00},
    {plain_window_window, 48, 0x00},  {plain_window_window, 49, 0x00},
    {plain_window_window, 50, 0x00},  {plain_window_window, 51, 0x00},
    {plain_window_window, 52, 0x00},  {plain_window_window, 53, 0x00},
    {plain_window_window, 54, 0x00},  {plain_window_window, 55, 0x00},
    {plain_window_window, 56, 0x00},  {plain_window_window, 57, 0x00},
    {plain_window_window, 58, 0x00},  {plain_window_window, 59, 0x00},
    {plain_window_window, 60, 0x01},  {plain_window_window, 61, 0x00},
    {plain_window_window, 62, 0x00},  {plain_window_window, 63, 0x00},
    {plain_window_window, 64, 0x02},  {plain_window_window, 65, 0x00},
    {plain_window_window, 66, 0x00},  {plain_window_window, 67, 0x00},
    {plain_window_window, 68, 0x00},  {plain_window_window, 72, 0x00},
    {plain_window_window, 73, 0x11},  {plain_window_window, 74, 0x00},
    {plain_window_window, 75, 0x38},  {plain_window_window, 76, 0x08},
    {plain_window_window, 77, 0x11},  {plain_window_window, 78, 0x00},
    {plain_window_window, 79, 0x38},  {plain_window_window, 80, 0x08},
    {plain_window_window, 81, 0x11},  {plain_window_window, 82, 0x00},
    {plain_window_window, 83, 0x38},  {plain_window_window, 84, 0x00},
    {plain_window_window, 88, 0x00},  {plain_window_window, 89, 0x12},
    {plain_window_window, 90, 0x00},  {plain_window_window, 91, 0x38},
    {plain_window_window, 92, 0x08},  {plain_window_window, 93, 0x12},
    {plain_window_window, 94, 0x00},  {plain_window_window, 95, 0x38},
    {plain_window_window, 96, 0x08},  {plain_window_window, 97, 0x12},
    {plain_window_window, 98, 0x00},  {plain_window_window, 99, 0x38},
    {plain_window_window, 100, 0x00}, {plain_window_window, 104, 0x00},
    {plain_window_window, 105, 0x13}, {plain_window_window, 106, 0x00},
    {plain_window_window, 107, 0x38}, {plain_window_window, 108, 0x08},
    {plain_window_window, 109, 0x13}, {plain_window_window, 110, 0x00},
    {plain_window_window, 111, 0x38}, {plain_window_window, 112, 0x08},
    {plain_window_window, 113, 0x13}, {plain_window_window, 114, 0x00},
    {plain_window_window, 115, 0x38}, {plain_window_window, 116, 0xff},
    {plain_window_window, 117, 0xff}, {plain_window_window, 118, 0xff},
    {plain_window_window, 119, 0xff}, {plain_window_window, 120, 0x01},
    {plain_window_images, 0, 0xff},   {plain_window_images, 1, 0xff},
    {plain_window_images, 2, 0xff},   {plain_window_images, 3, 0xff},
    {plain_window_images, 4, 0xff},   {plain_window_images, 5, 0xff},
    {plain_window_images, 6, 0xff},   {plain_window_images, 7, 0xff},
    {plain_window_labels, 0, 0xff},   {plain_window_labels, 1, 0xff},
    {plain_window_labels, 2, 0xff},   {plain_window_labels, 3, 0xff},
    {plain_window_labels, 4, 0xff},   {plain_window_labels, 5, 0xff},
    {plain_window_labels, 6, 0xff},   {plain_window_labels, 7, 0xff},
    {plain_window_sounds, 0, 0xff},   {plain_window_sounds, 1, 0xff},
    {plain_window_sounds, 2, 0xff},   {plain_window_sounds, 3, 0xff},
    {plain_window_sounds, 4, 0xff},   {plain_window_sounds, 5, 0xff},
    {plain_window_sounds, 6, 0xff},   {plain_window_sounds, 7, 0xff},
    {plain_window_window, 4, 0x00},   {plain_window_window, 5, 0x00},
    {plain_window_window, 6, 0x00},   {plain_window_window, 7, 0x00},
    {plain_window_window, 8, 0x00},   {plain_window_window, 9, 0x00},
    {plain_window_window, 10, 0x00},  {plain_window_window, 11, 0x00},
    {plain_window_window, 12, 0x00},  {plain_window_window, 13, 0x00},
    {plain_window_window, 14, 0x00},  {plain_window_window, 15, 0x00},
    {plain_window_window, 16, 0x00},  {plain_window_window, 17, 0x00},
    {plain_window_window, 18, 0x00},  {plain_window_window, 19, 0x00},
    {plain_window_window, 20, 0x00},  {plain_window_window, 21, 0x01},
    {plain_window_window, 22, 0x00},  {plain_window_window, 23, 0x00},
    {plain_window_window, 24, 0xff},  {plain_window_window, 25, 0xff},
    {plain_window_window, 26, 0xff},  {plain_window_window, 27, 0xff},
    {plain_window_window, 28, 0xff},  {plain_window_window, 29, 0xff},
    {plain_window_window, 30, 0xff},  {plain_window_window, 31, 0xff},
    {plain_window_window, 32, 0xff},  {plain_window_window, 33, 0xff},
    {plain_window_window, 34, 0xff},  {plain_window_window, 35, 0xff},
    {plain_window_window, 36, 0x00},  {plain_window_window, 37, 0x00},
    {plain_window_window, 38, 0x00},  {plain_window_window, 39, 0x00},
    {plain_window_window, 40, 0x00},  {plain_window_window, 41, 0x00},
    {plain_window_window, 42, 0x00},  {plain_window_window, 43, 0x00},
    {plain_window_window, 44, 0x00},  {plain_window_window, 48, 0x00},
    {plain_window_window, 49, 0x00},  {plain_window_window, 50, 0x00},
    {plain_window_window, 51, 0x00},  {plain_window_window, 52, 0x00},
    {plain_window_window, 53, 0x00},  {plain_window_window, 54, 0x00},
    {plain_window_window, 55, 0x00},  {plain_window_window, 56, 0x00},
    {plain_window_window, 57, 0x00},  {plain_window_window, 58, 0x00},
    {plain_window_window, 59, 0x00},  {plain_window_window, 60, 0x01},
    {plain_window_window, 61, 0x00},  {plain_window_window, 62, 0x00},
    {plain_window_window, 63, 0x00},  {plain_window_window, 64, 0x02},
    {plain_window_window, 65, 0x00},  {plain_window_window, 66, 0x00},
    {plain_window_window, 67, 0x00},  {plain_window_window, 68, 0x00},
    {plain_window_window, 72, 0x00},  {plain_window_window, 73, 0x11},
    {plain_window_window, 74, 0x00},  {plain_window_window, 75, 0x38},
    {plain_window_window, 76, 0x08},  {plain_window_window, 77, 0x11},
    {plain_window_window, 78, 0x00},  {plain_window_window, 79, 0x38},
    {plain_window_window, 80, 0x08},  {plain_window_window, 81, 0x11},
    {plain_window_window, 82, 0x00},  {plain_window_window, 83, 0x38},
    {plain_window_window, 84, 0x00},  {plain_window_window, 88, 0x00},
    {plain_window_window, 89, 0x12},  {plain_window_window, 90, 0x00},
    {plain_window_window, 91, 0x38},  {plain_window_window, 92, 0x08},
    {plain_window_window, 93, 0x12},  {plain_window_window, 94, 0x00},
    {plain_window_window, 95, 0x38},  {plain_window_window, 96, 0x08},
    {plain_window_window, 97, 0x12},  {plain_window_window, 98, 0x00},
    {plain_window_window, 99, 0x38},  {plain_window_window, 100, 0x00},
    {plain_window_window, 104, 0x00}, {plain_window_window, 105, 0x13},
    {plain_window_window, 106, 0x00}, {plain_window_window, 107, 0x38},
    {plain_window_window, 108, 0x08}, {plain_window_window, 109, 0x13},
    {plain_window_window, 110, 0x00}, {plain_window_window, 111, 0x38},
    {plain_window_window, 112, 0x08}, {plain_window_window, 113, 0x13},
    {plain_window_window, 114, 0x00}, {plain_window_window, 115, 0x38},
    {plain_window_window, 116, 0xff}, {plain_window_window, 117, 0xff},
    {plain_window_window, 118, 0xff}, {plain_window_window, 119, 0xff},
    {plain_window_window, 120, 0x01}, {plain_window_images, 0, 0xff},
    {plain_window_images, 1, 0xff},   {plain_window_images, 2, 0xff},
    {plain_window_images, 3, 0xff},   {plain_window_images, 4, 0xff},
    {plain_window_images, 5, 0xff},   {plain_window_images, 6, 0xff},
    {plain_window_images, 7, 0xff},   {plain_window_labels, 0, 0xff},
    {plain_window_labels, 1, 0xff},   {plain_window_labels, 2, 0xff},
    {plain_window_labels, 3, 0xff},   {plain_window_labels, 4, 0xff},
    {plain_window_labels, 5, 0xff},   {plain_window_labels, 6, 0xff},
    {plain_window_labels, 7, 0xff},   {plain_window_sounds, 0, 0xff},
    {plain_window_sounds, 1, 0xff},   {plain_window_sounds, 2, 0xff},
    {plain_window_sounds, 3, 0xff},   {plain_window_sounds, 4, 0xff},
    {plain_window_sounds, 5, 0xff},   {plain_window_sounds, 6, 0xff},
    {plain_window_sounds, 7, 0xff},
};

enum PlainWindowCalled : uint8_t {
    plain_window_calls_allocate,
    plain_window_calls_free,
    plain_window_calls_color
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlainWindowCall {
    PlainWindowCalled called{};
    uint8_t argument_count{};
    PlainWindowRef arguments[4]{};
    PlainWindowRef result{};
};

inline constexpr PlainWindowCall plain_window_calls[] = {
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_images, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_labels, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_sounds, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 17}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_images, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_labels, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_sounds, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 0}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_images, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_labels, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_allocate, 1, {{-1, 8}}, {plain_window_sounds, 0}},
    {plain_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {plain_window_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 4294967295}},
};

// End of reference cases wkgzkkjtpz.

/// Checks every state row and the window bytes, including padding left between the rows.
template <auto first_row, auto allocate, auto free_row, auto color, class Call, size_t N>
void check_construction(
    const auto& cases, const auto& changes, const Call (&calls)[N], auto construct
) {
    using Rows = std::array<std::array<uint8_t, 12>, 3>;

    struct Storage {
        Calls<Call> calls;
        std::array<oa_ref32, 3> blocks{};
        Rows rows{};
    };

    for (const auto& c : cases) {
        KingdomsWindow window;
        std::memset(&window, 0xa5, sizeof window);
        constexpr oa_ref32 window_calls = 93;
        auto expected = window;
        expected.calls = window_calls;
        Rows rows{};
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (const auto& edit : std::span(changes).subspan(c.first_change, c.change_count)) {
            if (edit.buffer == c.self.buffer)
                bytes[edit.offset] = static_cast<std::byte>(edit.value);
            else
                rows.at(static_cast<size_t>(edit.buffer - first_row)).at(edit.offset) = edit.value;
        }
        // Issue the same storage references so the entire record can be compared.
        Storage storage{
            {std::span(calls).subspan(c.first_call, c.call_count)},
            {expected.frame_begin, expected.text_begin, expected.sound_begin}
        };
        gui::DesktopRecords records{};
        records.store.context = &storage;
        records.store.allocate = [](void* context, uint32_t size) {
            auto& s = *static_cast<Storage*>(context);
            const auto& allocation = s.calls.take(allocate);
            OA_CHECK(size == allocation.arguments[0].offset);
            // All three rows start empty. The store ignores a release of null.
            const auto& release = s.calls.take(free_row);
            OA_CHECK(release.arguments[0].buffer == -1 && release.arguments[0].offset == 0);
            return s.blocks.at(static_cast<size_t>(allocation.result.buffer - first_row));
        };
        records.store.bytes = [](void* context, oa_ref32 address) -> uint8_t* {
            auto& s = *static_cast<Storage*>(context);
            for (size_t i = 0; i < s.blocks.size(); ++i) {
                const auto offset = address - s.blocks[i];
                if (offset < s.rows[i].size())
                    return s.rows[i].data() + offset;
            }
            std::abort();
        };
        records.hooks.context = &storage;
        records.hooks.create_color = [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            const auto& call = static_cast<Storage*>(context)->calls.take(color);
            OA_CHECK(r == call.arguments[0].offset && g == call.arguments[1].offset);
            OA_CHECK(b == call.arguments[2].offset && a == call.arguments[3].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        auto& result = construct(window, window_calls, records);
        OA_CHECK(c.result.buffer == c.self.buffer && c.result.offset == 0);
        OA_CHECK(&result == &window);
        OA_CHECK(storage.calls.remaining.empty());
        OA_CHECK(storage.rows == rows);
        OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
    }
}

void check_windows() {
    check_construction<
        plain_window_images,
        plain_window_calls_allocate,
        plain_window_calls_free,
        plain_window_calls_color>(
        plain_window_cases, plain_window_changes, plain_window_calls, gui::Window::construct
    );
    check_construction<dialog_images, dialog_calls_allocate, dialog_calls_free, dialog_calls_color>(
        dialog_cases,
        dialog_changes,
        dialog_calls,
        [](KingdomsDialog& dialog, oa_ref32 calls, const gui::DesktopRecords& records)
            -> KingdomsDialog& { return gui::Dialog::construct(dialog, calls, 72, records); }
    );
}

// Reference cases, generated: set wjnzsysjgn, 6 cases. Do not edit by hand.
enum UnlinkWindowBuffer : int8_t {
    unlink_window_window,
    unlink_window_table,
    unlink_window_first,
    unlink_window_last,
    unlink_window_children,
    unlink_window_owner,
    unlink_window_siblings,
    unlink_window_desk
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnlinkWindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnlinkWindowCase {
    const char* name{};
    UnlinkWindowRef self{};
    UnlinkWindowRef window_ops{};
    uint8_t window_active{};
    UnlinkWindowRef window_parent{};
    UnlinkWindowRef window_kids[3]{};
    UnlinkWindowRef first_ops{};
    UnlinkWindowRef first_parent{};
    UnlinkWindowRef last_ops{};
    UnlinkWindowRef last_parent{};
    UnlinkWindowRef children_entries[3]{};
    UnlinkWindowRef owner_kids[3]{};
    UnlinkWindowRef siblings_entries[3]{};
    UnlinkWindowRef desk_holders[3]{};
    UnlinkWindowRef desktop{};
    /// Index into unlink_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unlink_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UnlinkWindowCase unlink_window_cases[] = {
    {"no desktop",
     {unlink_window_window, 0},
     {unlink_window_table, 0},
     0u,
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0},
     0,
     0,
     0,
     2},
    {"focused with both pointer holds",
     {unlink_window_window, 0},
     {unlink_window_table, 0},
     1u,
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{unlink_window_window, 0}, {unlink_window_window, 0}, {unlink_window_window, 0}},
     {unlink_window_desk, 0},
     0,
     6,
     2,
     3},
    {"sibling with capture",
     {unlink_window_window, 0},
     {unlink_window_table, 0},
     0u,
     {unlink_window_owner, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{unlink_window_siblings, 0}, {unlink_window_siblings, 12}, {unlink_window_siblings, 12}},
     {{-1, 0}, {unlink_window_window, 0}, {unlink_window_last, 0}},
     {{unlink_window_first, 0}, {unlink_window_window, 0}, {unlink_window_first, 0}},
     {unlink_window_desk, 0},
     6,
     4,
     5,
     1},
    {"hovered with two children",
     {unlink_window_window, 0},
     {unlink_window_table, 0},
     0u,
     {unlink_window_owner, 0},
     {{unlink_window_children, 0}, {unlink_window_children, 8}, {unlink_window_children, 12}},
     {unlink_window_table, 0},
     {unlink_window_window, 0},
     {unlink_window_table, 0},
     {unlink_window_window, 0},
     {{unlink_window_first, 0}, {unlink_window_last, 0}, {-1, 0}},
     {{unlink_window_siblings, 0}, {unlink_window_siblings, 12}, {unlink_window_siblings, 12}},
     {{-1, 0}, {unlink_window_window, 0}, {unlink_window_last, 0}},
     {{-1, 0}, {-1, 0}, {unlink_window_window, 0}},
     {unlink_window_desk, 0},
     10,
     6,
     6,
     5},
    {"child has the focus",
     {unlink_window_window, 0},
     {unlink_window_table, 0},
     0u,
     {-1, 0},
     {{unlink_window_children, 0}, {unlink_window_children, 4}, {unlink_window_children, 12}},
     {unlink_window_table, 0},
     {unlink_window_window, 0},
     {-1, 0},
     {-1, 0},
     {{unlink_window_first, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{unlink_window_first, 0}, {unlink_window_first, 0}, {unlink_window_first, 0}},
     {unlink_window_desk, 0},
     16,
     5,
     11,
     4},
    {"active bit alone",
     {unlink_window_window, 0},
     {unlink_window_table, 0},
     2u,
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {unlink_window_desk, 0},
     21,
     0,
     15,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnlinkWindowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UnlinkWindowChange unlink_window_changes[] = {
    {unlink_window_desk, 17, 0x00},   {unlink_window_desk, 19, 0x00},
    {unlink_window_desk, 21, 0x00},   {unlink_window_desk, 23, 0x00},
    {unlink_window_desk, 25, 0x00},   {unlink_window_desk, 27, 0x00},
    {unlink_window_owner, 52, 0x08},  {unlink_window_siblings, 5, 0x13},
    {unlink_window_desk, 21, 0x00},   {unlink_window_desk, 23, 0x00},
    {unlink_window_window, 52, 0x00}, {unlink_window_children, 1, 0x13},
    {unlink_window_owner, 52, 0x08},  {unlink_window_siblings, 5, 0x13},
    {unlink_window_desk, 25, 0x00},   {unlink_window_desk, 27, 0x00},
    {unlink_window_window, 52, 0x00}, {unlink_window_desk, 21, 0x00},
    {unlink_window_desk, 23, 0x00},   {unlink_window_desk, 25, 0x00},
    {unlink_window_desk, 27, 0x00},
};

enum UnlinkWindowCalled : uint8_t {
    unlink_window_calls_notify,
    unlink_window_calls_remove,
    unlink_window_calls_destroy,
    unlink_window_calls_lost
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnlinkWindowCall {
    UnlinkWindowCalled called{};
    uint8_t argument_count{};
    UnlinkWindowRef arguments[2]{};
    UnlinkWindowRef result{};
};

inline constexpr UnlinkWindowCall unlink_window_calls[] = {
    {unlink_window_calls_notify, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_remove, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_lost, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_remove, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_first, 0}}, {-1, 0}},
    {unlink_window_calls_destroy, 2, {{unlink_window_first, 0}, {-1, 1}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_last, 0}}, {-1, 0}},
    {unlink_window_calls_destroy, 2, {{unlink_window_last, 0}, {-1, 1}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_first, 0}}, {-1, 0}},
    {unlink_window_calls_destroy, 2, {{unlink_window_first, 0}, {-1, 1}}, {-1, 0}},
    {unlink_window_calls_remove, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_notify, 1, {{unlink_window_window, 0}}, {-1, 0}},
    {unlink_window_calls_remove, 1, {{unlink_window_window, 0}}, {-1, 0}},
};
// End of reference cases wjnzsysjgn.

/// Keep the recorded spacing so changes to individual reference bytes can be checked.
oa_ref32 window_block(int buffer) {
    return static_cast<oa_ref32>(4096 + buffer * 256);
}

oa_ref32 window_ref(auto ref) {
    return ref.buffer < 0 ? static_cast<oa_ref32>(ref.offset)
                          : window_block(ref.buffer) + static_cast<oa_ref32>(ref.offset);
}

/// Binds the test's records and arrays to their buffer numbers and checks all their bytes.
template <class Call>
struct WindowStorage {
    Calls<Call> calls;
    std::array<std::span<uint8_t>, 9> blocks{};
    std::array<std::vector<uint8_t>, 9> expected{};

    char* title{};

    void bind(size_t buffer, auto& object) {
        auto* start = reinterpret_cast<uint8_t*>(&object);
        blocks.at(buffer) = {start, sizeof object};
        expected.at(buffer).assign(start, start + sizeof object);
    }

    void check(const auto& c, const auto& changes) {
        for (const auto& edit : std::span(changes).subspan(c.first_change, c.change_count))
            expected.at(static_cast<size_t>(edit.buffer)).at(edit.offset) = edit.value;
        for (size_t i = 0; i < blocks.size(); ++i)
            if (!blocks[i].empty())
                OA_CHECK(std::memcmp(blocks[i].data(), expected[i].data(), blocks[i].size()) == 0);
        OA_CHECK(calls.remaining.empty());
    }

    const Call& receive(decltype(Call::called) kind, oa_ref32 ref) {
        const auto& call = calls.take(kind);
        OA_CHECK(window_ref(call.arguments[0]) == ref);
        return call;
    }

    template <auto notify, auto remove, auto destroy>
    gui::DesktopRecords services() {
        gui::DesktopRecords records{};
        records.store.context = this;
        records.store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& s = *static_cast<WindowStorage*>(context);
            for (size_t i = 0; i < s.blocks.size(); ++i) {
                const auto offset = ref - window_block(static_cast<int>(i));
                if (offset < s.blocks[i].size())
                    return s.blocks[i].data() + offset;
            }
            std::abort();
        };
        records.store.reference_of = [](void* context, const void* record) {
            auto& s = *static_cast<WindowStorage*>(context);
            for (size_t i = 0; i < s.blocks.size(); ++i)
                if (record == s.blocks[i].data())
                    return window_block(static_cast<int>(i));
            std::abort();
        };
        records.hooks.context = this;
        records.hooks.on_destroy = [](void* context, oa_ref32 ref) {
            static_cast<WindowStorage*>(context)->receive(notify, ref);
        };
        records.hooks.desktop_remove = [](void* context, oa_ref32 ref) {
            static_cast<WindowStorage*>(context)->receive(remove, ref);
        };
        records.hooks.delete_window = [](void* context, oa_ref32 ref, int32_t flag) {
            const auto& call = static_cast<WindowStorage*>(context)->receive(destroy, ref);
            OA_CHECK(flag == call.arguments[1].offset);
        };
        return records;
    }
};

void set_children(KingdomsWindow& window, const auto& kids) {
    window.children_begin = window_ref(kids[0]);
    window.children_end = window_ref(kids[1]);
    window.children_cap = window_ref(kids[2]);
}

void check_detach() {
    for (const auto& c : unlink_window_cases) {
        KingdomsWindow window{}, first{}, last{}, owner{};
        KingdomsUiBlock desktop{};
        window.calls = window_ref(c.window_ops);
        window.active = c.window_active;
        window.parent = window_ref(c.window_parent);
        first.calls = window_ref(c.first_ops);
        first.parent = window_ref(c.first_parent);
        last.calls = window_ref(c.last_ops);
        last.parent = window_ref(c.last_parent);
        set_children(window, c.window_kids);
        set_children(owner, c.owner_kids);
        std::array<oa_ref32, 3> children{}, siblings{};
        for (size_t i = 0; i < children.size(); ++i) {
            children[i] = window_ref(c.children_entries[i]);
            siblings[i] = window_ref(c.siblings_entries[i]);
            desktop.leading[4 + i] = static_cast<int32_t>(window_ref(c.desk_holders[i]));
        }
        WindowStorage<UnlinkWindowCall> storage{
            {std::span(unlink_window_calls).subspan(c.first_call, c.call_count)}
        };
        storage.bind(unlink_window_window, window);
        storage.bind(unlink_window_first, first);
        storage.bind(unlink_window_last, last);
        storage.bind(unlink_window_owner, owner);
        storage.bind(unlink_window_children, children);
        storage.bind(unlink_window_siblings, siblings);
        storage.bind(unlink_window_desk, desktop);
        auto records = storage.services<
            unlink_window_calls_notify,
            unlink_window_calls_remove,
            unlink_window_calls_destroy>();
        records.desktop = window_ref(c.desktop);
        records.hooks.dispatch = [](void* context, oa_ref32 ref, const gui::WindowMessage* msg) {
            OA_CHECK(msg && msg->code == 5);
            return static_cast<WindowStorage<UnlinkWindowCall>*>(context)
                       ->receive(unlink_window_calls_lost, ref)
                       .result.offset != 0;
        };
        gui::util_destroy_node(window, records);
        storage.check(c, unlink_window_changes);
    }
}

// Reference cases, generated: set xpjnvhwkpx, 4 cases. Do not edit by hand.
enum ReleaseWindowBuffer : int8_t {
    release_window_window,
    release_window_images,
    release_window_labels,
    release_window_sounds,
    release_window_children,
    release_window_first,
    release_window_last,
    release_window_table,
    release_window_title
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseWindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseWindowCase {
    const char* name{};
    ReleaseWindowRef self{};
    int32_t window_color{};
    int32_t window_font{};
    int32_t window_help{};
    ReleaseWindowRef window_name_ref{};
    ReleaseWindowRef window_kids[3]{};
    int32_t window_state{};
    int32_t window_states{};
    ReleaseWindowRef window_frames[3]{};
    ReleaseWindowRef window_texts[3]{};
    ReleaseWindowRef window_audio[3]{};
    int32_t images_handles[3]{};
    int32_t labels_handles[3]{};
    int32_t sounds_handles[3]{};
    ReleaseWindowRef children_elements[3]{};
    /// Index into release_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseWindowCase release_window_cases[] = {
    {"populated",
     {release_window_window, 0},
     0,
     9,
     18,
     {release_window_title, 0},
     {{release_window_children, 0}, {release_window_children, 12}, {release_window_children, 12}},
     2,
     3,
     {{release_window_images, 0}, {release_window_images, 12}, {release_window_images, 12}},
     {{release_window_labels, 0}, {release_window_labels, 12}, {release_window_labels, 12}},
     {{release_window_sounds, 0}, {release_window_sounds, 12}, {release_window_sounds, 12}},
     {41, -1, 0},
     {-8, 0, 13},
     {6, 17, -5},
     {{release_window_first, 0}, {-1, 0}, {release_window_last, 0}},
     0,
     70,
     0,
     20},
    {"one active state",
     {release_window_window, 0},
     0,
     -3,
     18,
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     1,
     {{release_window_images, 0}, {release_window_images, 4}, {release_window_images, 12}},
     {{release_window_labels, 0}, {release_window_labels, 4}, {release_window_labels, 12}},
     {{release_window_sounds, 0}, {release_window_sounds, 4}, {release_window_sounds, 12}},
     {41, -1, 0},
     {-8, 0, 13},
     {6, 17, -5},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     70,
     40,
     20,
     8},
    {"no allocated rows",
     {release_window_window, 0},
     -2,
     -3,
     -4,
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {41, -1, 0},
     {-8, 0, 13},
     {6, 17, -5},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     110,
     0,
     28,
     4},
    {"reserved with no states",
     {release_window_window, 0},
     -2,
     9,
     -4,
     {release_window_title, 0},
     {{release_window_children, 0}, {release_window_children, 12}, {release_window_children, 12}},
     0,
     0,
     {{release_window_images, 0}, {release_window_images, 0}, {release_window_images, 12}},
     {{release_window_labels, 0}, {release_window_labels, 0}, {release_window_labels, 12}},
     {{release_window_sounds, 0}, {release_window_sounds, 0}, {release_window_sounds, 12}},
     {41, -1, 0},
     {-8, 0, 13},
     {6, 17, -5},
     {{release_window_first, 0}, {-1, 0}, {release_window_last, 0}},
     110,
     35,
     32,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseWindowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseWindowChange release_window_changes[] = {
    {release_window_window, 24, 0xff},  {release_window_window, 25, 0xff},
    {release_window_window, 26, 0xff},  {release_window_window, 27, 0xff},
    {release_window_window, 32, 0xff},  {release_window_window, 33, 0xff},
    {release_window_window, 34, 0xff},  {release_window_window, 35, 0xff},
    {release_window_window, 37, 0x00},  {release_window_window, 39, 0x00},
    {release_window_window, 49, 0x00},  {release_window_window, 51, 0x00},
    {release_window_window, 52, 0x00},  {release_window_window, 53, 0x00},
    {release_window_window, 55, 0x00},  {release_window_window, 56, 0x00},
    {release_window_window, 57, 0x00},  {release_window_window, 59, 0x00},
    {release_window_window, 73, 0x00},  {release_window_window, 75, 0x00},
    {release_window_window, 76, 0x00},  {release_window_window, 77, 0x00},
    {release_window_window, 79, 0x00},  {release_window_window, 80, 0x00},
    {release_window_window, 81, 0x00},  {release_window_window, 83, 0x00},
    {release_window_window, 89, 0x00},  {release_window_window, 91, 0x00},
    {release_window_window, 92, 0x00},  {release_window_window, 93, 0x00},
    {release_window_window, 95, 0x00},  {release_window_window, 96, 0x00},
    {release_window_window, 97, 0x00},  {release_window_window, 99, 0x00},
    {release_window_window, 105, 0x00}, {release_window_window, 107, 0x00},
    {release_window_window, 108, 0x00}, {release_window_window, 109, 0x00},
    {release_window_window, 111, 0x00}, {release_window_window, 112, 0x00},
    {release_window_window, 113, 0x00}, {release_window_window, 115, 0x00},
    {release_window_window, 116, 0xff}, {release_window_window, 117, 0xff},
    {release_window_window, 118, 0xff}, {release_window_window, 119, 0xff},
    {release_window_images, 0, 0xff},   {release_window_images, 1, 0xff},
    {release_window_images, 2, 0xff},   {release_window_images, 3, 0xff},
    {release_window_images, 8, 0xff},   {release_window_images, 9, 0xff},
    {release_window_images, 10, 0xff},  {release_window_images, 11, 0xff},
    {release_window_labels, 4, 0xff},   {release_window_labels, 5, 0xff},
    {release_window_labels, 6, 0xff},   {release_window_labels, 7, 0xff},
    {release_window_labels, 8, 0xff},   {release_window_labels, 9, 0xff},
    {release_window_labels, 10, 0xff},  {release_window_labels, 11, 0xff},
    {release_window_sounds, 0, 0xff},   {release_window_sounds, 1, 0xff},
    {release_window_sounds, 2, 0xff},   {release_window_sounds, 3, 0xff},
    {release_window_sounds, 4, 0xff},   {release_window_sounds, 5, 0xff},
    {release_window_sounds, 6, 0xff},   {release_window_sounds, 7, 0xff},
    {release_window_window, 24, 0xff},  {release_window_window, 25, 0xff},
    {release_window_window, 26, 0xff},  {release_window_window, 27, 0xff},
    {release_window_window, 73, 0x00},  {release_window_window, 75, 0x00},
    {release_window_window, 76, 0x00},  {release_window_window, 77, 0x00},
    {release_window_window, 79, 0x00},  {release_window_window, 80, 0x00},
    {release_window_window, 81, 0x00},  {release_window_window, 83, 0x00},
    {release_window_window, 89, 0x00},  {release_window_window, 91, 0x00},
    {release_window_window, 92, 0x00},  {release_window_window, 93, 0x00},
    {release_window_window, 95, 0x00},  {release_window_window, 96, 0x00},
    {release_window_window, 97, 0x00},  {release_window_window, 99, 0x00},
    {release_window_window, 105, 0x00}, {release_window_window, 107, 0x00},
    {release_window_window, 108, 0x00}, {release_window_window, 109, 0x00},
    {release_window_window, 111, 0x00}, {release_window_window, 112, 0x00},
    {release_window_window, 113, 0x00}, {release_window_window, 115, 0x00},
    {release_window_window, 116, 0xff}, {release_window_window, 117, 0xff},
    {release_window_window, 118, 0xff}, {release_window_window, 119, 0xff},
    {release_window_images, 0, 0xff},   {release_window_images, 1, 0xff},
    {release_window_images, 2, 0xff},   {release_window_images, 3, 0xff},
    {release_window_sounds, 0, 0xff},   {release_window_sounds, 1, 0xff},
    {release_window_sounds, 2, 0xff},   {release_window_sounds, 3, 0xff},
    {release_window_window, 32, 0xff},  {release_window_window, 33, 0xff},
    {release_window_window, 34, 0xff},  {release_window_window, 35, 0xff},
    {release_window_window, 37, 0x00},  {release_window_window, 39, 0x00},
    {release_window_window, 49, 0x00},  {release_window_window, 51, 0x00},
    {release_window_window, 52, 0x00},  {release_window_window, 53, 0x00},
    {release_window_window, 55, 0x00},  {release_window_window, 56, 0x00},
    {release_window_window, 57, 0x00},  {release_window_window, 59, 0x00},
    {release_window_window, 73, 0x00},  {release_window_window, 75, 0x00},
    {release_window_window, 77, 0x00},  {release_window_window, 79, 0x00},
    {release_window_window, 80, 0x00},  {release_window_window, 81, 0x00},
    {release_window_window, 83, 0x00},  {release_window_window, 89, 0x00},
    {release_window_window, 91, 0x00},  {release_window_window, 93, 0x00},
    {release_window_window, 95, 0x00},  {release_window_window, 96, 0x00},
    {release_window_window, 97, 0x00},  {release_window_window, 99, 0x00},
    {release_window_window, 105, 0x00}, {release_window_window, 107, 0x00},
    {release_window_window, 109, 0x00}, {release_window_window, 111, 0x00},
    {release_window_window, 112, 0x00}, {release_window_window, 113, 0x00},
    {release_window_window, 115, 0x00},
};

enum ReleaseWindowCalled : uint8_t {
    release_window_calls_color,
    release_window_calls_font,
    release_window_calls_help,
    release_window_calls_free,
    release_window_calls_frame,
    release_window_calls_sound,
    release_window_calls_free_name,
    release_window_calls_destroy,
    release_window_calls_notify,
    release_window_calls_remove
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseWindowCall {
    ReleaseWindowCalled called{};
    uint8_t argument_count{};
    ReleaseWindowRef arguments[2]{};
    ReleaseWindowRef result{};
};

inline constexpr ReleaseWindowCall release_window_calls[] = {
    {release_window_calls_notify, 1, {{release_window_first, 0}}, {-1, 0}},
    {release_window_calls_remove, 1, {{release_window_first, 0}}, {-1, 0}},
    {release_window_calls_destroy, 2, {{release_window_first, 0}, {-1, 1}}, {-1, 0}},
    {release_window_calls_notify, 1, {{release_window_last, 0}}, {-1, 0}},
    {release_window_calls_remove, 1, {{release_window_last, 0}}, {-1, 0}},
    {release_window_calls_destroy, 2, {{release_window_last, 0}, {-1, 1}}, {-1, 0}},
    {release_window_calls_free_name, 1, {{release_window_title, 0}}, {-1, 0}},
    {release_window_calls_color, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_font, 1, {{-1, 9}}, {-1, 0}},
    {release_window_calls_frame, 1, {{-1, 41}}, {-1, 0}},
    {release_window_calls_sound, 1, {{-1, 6}}, {-1, 0}},
    {release_window_calls_help, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_sound, 1, {{-1, 17}}, {-1, 0}},
    {release_window_calls_frame, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_help, 1, {{-1, 13}}, {-1, 0}},
    {release_window_calls_help, 1, {{-1, 18}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_sounds, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_labels, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_images, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_children, 0}}, {-1, 0}},
    {release_window_calls_color, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_frame, 1, {{-1, 41}}, {-1, 0}},
    {release_window_calls_sound, 1, {{-1, 6}}, {-1, 0}},
    {release_window_calls_help, 1, {{-1, 18}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_sounds, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_labels, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_images, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_window_calls_notify, 1, {{release_window_first, 0}}, {-1, 0}},
    {release_window_calls_remove, 1, {{release_window_first, 0}}, {-1, 0}},
    {release_window_calls_destroy, 2, {{release_window_first, 0}, {-1, 1}}, {-1, 0}},
    {release_window_calls_notify, 1, {{release_window_last, 0}}, {-1, 0}},
    {release_window_calls_remove, 1, {{release_window_last, 0}}, {-1, 0}},
    {release_window_calls_destroy, 2, {{release_window_last, 0}, {-1, 1}}, {-1, 0}},
    {release_window_calls_free_name, 1, {{release_window_title, 0}}, {-1, 0}},
    {release_window_calls_font, 1, {{-1, 9}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_sounds, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_labels, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_images, 0}}, {-1, 0}},
    {release_window_calls_free, 1, {{release_window_children, 0}}, {-1, 0}},
};
// End of reference cases xpjnvhwkpx.

template <ReleaseWindowCalled kind>
void drop_handle(void* context, int32_t handle) {
    static_cast<WindowStorage<ReleaseWindowCall>*>(context)->receive(
        kind, static_cast<oa_ref32>(handle)
    );
}

void check_release() {
    using Storage = WindowStorage<ReleaseWindowCall>;
    for (const auto& c : release_window_cases) {
        KingdomsWindow window{}, first{}, last{};
        constexpr oa_ref32 object_calls = 71;
        constexpr oa_ref32 window_calls = 93;
        window.calls = object_calls;
        window.brush_id = c.window_color;
        window.font_id = c.window_font;
        window.help_text = c.window_help;
        window.name = window_ref(c.window_name_ref);
        window.state_index = c.window_state;
        window.state_count = c.window_states;
        set_children(window, c.window_kids);
        window.frame_begin = window_ref(c.window_frames[0]);
        window.frame_end = window_ref(c.window_frames[1]);
        window.frame_cap = window_ref(c.window_frames[2]);
        window.text_begin = window_ref(c.window_texts[0]);
        window.text_end = window_ref(c.window_texts[1]);
        window.text_cap = window_ref(c.window_texts[2]);
        window.sound_begin = window_ref(c.window_audio[0]);
        window.sound_end = window_ref(c.window_audio[1]);
        window.sound_cap = window_ref(c.window_audio[2]);
        auto images = std::to_array(c.images_handles);
        auto labels = std::to_array(c.labels_handles);
        auto sounds = std::to_array(c.sounds_handles);
        std::array<oa_ref32, 3> children{};
        for (size_t i = 0; i < children.size(); ++i)
            children[i] = window_ref(c.children_elements[i]);
        // The record store receives only non-null block releases.
        std::vector<ReleaseWindowCall> calls;
        for (const auto& call :
             std::span(release_window_calls).subspan(c.first_call, c.call_count)) {
            if (call.called != release_window_calls_free || window_ref(call.arguments[0]) != 0)
                calls.push_back(call);
        }
        Storage storage{{calls}};
        storage.bind(release_window_window, window);
        storage.bind(release_window_first, first);
        storage.bind(release_window_last, last);
        storage.bind(release_window_children, children);
        storage.bind(release_window_images, images);
        storage.bind(release_window_labels, labels);
        storage.bind(release_window_sounds, sounds);
        auto records = storage.services<
            release_window_calls_notify,
            release_window_calls_remove,
            release_window_calls_destroy>();
        if (window.name)
            storage.title = static_cast<char*>(std::calloc(4, 1));
        records.store.name_text = [](void* context, oa_ref32 name) {
            auto& s = *static_cast<Storage*>(context);
            const auto& current =
                *reinterpret_cast<const KingdomsWindow*>(s.blocks[release_window_window].data());
            OA_CHECK(
                current.calls == window_calls && current.children_begin == current.children_end
            );
            s.receive(release_window_calls_free_name, name);
            return s.title;
        };
        records.store.adopt_name = [](void* context, char* name, oa_ref32 previous) -> oa_ref32 {
            OA_CHECK(!name && previous == window_block(release_window_title));
            static_cast<Storage*>(context)->title = nullptr;
            return 0;
        };
        records.store.release = [](void* context, oa_ref32 block) {
            static_cast<Storage*>(context)->receive(release_window_calls_free, block);
        };
        records.hooks.release_color = drop_handle<release_window_calls_color>;
        records.hooks.release_font = drop_handle<release_window_calls_font>;
        records.hooks.release_image = drop_handle<release_window_calls_frame>;
        records.hooks.release_text = drop_handle<release_window_calls_help>;
        records.hooks.release_sound = drop_handle<release_window_calls_sound>;
        gui::Window::destroy(window, window_calls, object_calls, records);
        OA_CHECK(storage.title == nullptr);
        storage.check(c, release_window_changes);
    }
}

void check_motion() {
    for (const auto& c : motion_cases) {
        struct Desktop {
            Calls<MotionCall> calls;
            KingdomsWindow window{};
            KingdomsWindow other{};
        } desktop{{std::span(motion_calls).subspan(c.first_call, c.call_count)}};

        desktop.window.calls = token(c.window_table);
        desktop.window.cursor_id = c.window_cursor;
        const auto before = desktop.window;
        gui::WindowHooks hooks{&desktop};
        hooks.captured = [](void* context) -> const KingdomsWindow* {
            auto& d = *static_cast<Desktop*>(context);
            const auto& call = d.calls.take(motion_calls_captured);
            OA_CHECK(call.argument_count == 0);
            if (call.result.buffer == motion_window)
                return &d.window;
            return call.result.buffer == motion_other ? &d.other : nullptr;
        };
        hooks.hit = [](void* context, KingdomsWindow& window, int32_t x, int32_t y) {
            auto& d = *static_cast<Desktop*>(context);
            const auto& call = d.calls.take(motion_calls_hit);
            OA_CHECK(call.arguments[0].buffer == motion_window && &window == &d.window);
            OA_CHECK(static_cast<uint32_t>(x) == call.arguments[1].offset);
            OA_CHECK(static_cast<uint32_t>(y) == call.arguments[2].offset);
            return static_cast<uint8_t>(call.result.offset);
        };
        hooks.set_cursor = [](void* context, int32_t id) {
            const auto& call = static_cast<Desktop*>(context)->calls.take(motion_calls_cursor);
            OA_CHECK(static_cast<uint32_t>(id) == call.arguments[0].offset);
        };
        const gui::WindowMessage event{0, 0, c.message_x, c.message_y, 0};
        const auto* message = c.event.buffer == motion_message ? &event : nullptr;
        OA_CHECK(
            static_cast<int>(gui::gui_is_hit_or_manager(desktop.window, message, hooks)) == c.result
        );
        OA_CHECK(desktop.calls.remaining.empty());
        OA_CHECK(std::memcmp(&before, &desktop.window, sizeof before) == 0);
    }
}

void check_frames() {
    for (const auto& c : frame_cases) {
        struct Images {
            Calls<FrameCall> calls;
            std::array<int32_t, 4> ids;
            const FrameCase& input;
        } images{
            {std::span(frame_calls).subspan(c.first_call, c.call_count)},
            std::to_array(c.images_ids),
            c
        };

        const auto expected = changed(images.ids, c, frame_changes, frame_images);
        KingdomsWindow window{};
        window.state_count = c.window_count;
        window.frame_begin = token(c.window_frames);
        const auto before = window;
        gui::WindowHooks hooks{&images};
        hooks.frames = [](void* context, oa_ref32 begin) {
            auto& store = *static_cast<Images*>(context);
            OA_CHECK(begin == token(store.input.window_frames));
            OA_CHECK(store.input.index >= 0 && store.input.index < store.input.window_count);
            return store.ids.data();
        };
        hooks.release_frame = [](void* context, int32_t id) {
            auto& store = *static_cast<Images*>(context);
            const auto& call = store.calls.take(frame_calls_release);
            OA_CHECK(id == call.arguments[0].offset);
            OA_CHECK(store.ids == std::to_array(store.input.images_ids));
        };
        hooks.load_frame = [](void* context, const char* path, int32_t option) {
            auto& store = *static_cast<Images*>(context);
            const auto& call = store.calls.take(frame_calls_load);
            OA_CHECK(call.arguments[0].buffer == frame_file);
            OA_CHECK(path == reinterpret_cast<const char*>(store.input.file_text));
            OA_CHECK(option == call.arguments[1].offset);
            OA_CHECK(store.ids == std::to_array(store.input.images_ids));
            return static_cast<int32_t>(call.result.offset);
        };
        const auto* path =
            c.path.buffer == frame_file ? reinterpret_cast<const char*>(c.file_text) : nullptr;
        gui::gui_set_slot_string(window, c.index, path, c.option, hooks);
        OA_CHECK(images.ids == expected);
        OA_CHECK(images.calls.remaining.empty());
        OA_CHECK(std::memcmp(&window, &before, sizeof window) == 0);
    }
}

#if OA_GUI_TOOLKIT_TESTS
namespace kit = oa::boneyards;

// Reference cases, generated: set mpphpgwxqm, 12 cases. Do not edit by hand.
enum EqualBuffer : int8_t { equal_first, equal_second };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EqualRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EqualCase {
    EqualRef left{};
    EqualRef right{};
    uint8_t first_text[4]{};
    uint8_t second_text[4]{};
    uint8_t result{};
};

inline constexpr EqualCase equal_cases[] = {
    {{-1, 0}, {-1, 0}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, 0u},
    {{equal_first, 0}, {-1, 0}, {88u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, 0u},
    {{-1, 0}, {equal_second, 0}, {0u, 0u, 0u, 0u}, {88u, 0u, 0u, 0u}, 0u},
    {{equal_first, 0}, {equal_second, 0}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, 1u},
    {{equal_first, 0}, {equal_second, 0}, {65u, 0u, 0u, 0u}, {65u, 0u, 0u, 0u}, 1u},
    {{equal_first, 0}, {equal_second, 0}, {65u, 66u, 0u, 0u}, {65u, 66u, 0u, 0u}, 1u},
    {{equal_first, 0}, {equal_second, 0}, {65u, 66u, 67u, 0u}, {65u, 66u, 67u, 0u}, 1u},
    {{equal_first, 0}, {equal_second, 0}, {65u, 66u, 67u, 0u}, {65u, 66u, 0u, 0u}, 0u},
    {{equal_first, 0}, {equal_second, 0}, {97u, 98u, 0u, 0u}, {65u, 98u, 0u, 0u}, 0u},
    {{equal_first, 0}, {equal_second, 0}, {65u, 67u, 0u, 0u}, {65u, 66u, 0u, 0u}, 0u},
    {{equal_first, 0}, {equal_second, 0}, {65u, 0u, 120u, 0u}, {65u, 0u, 121u, 0u}, 1u},
    {{equal_first, 0}, {equal_second, 0}, {97u, 255u, 0u, 0u}, {97u, 255u, 0u, 0u}, 1u},
};
// End of reference cases mpphpgwxqm.

// Reference cases, generated: set ntzgwyxmwz, 12 cases. Do not edit by hand.
enum NamedBuffer : int8_t { named_window, named_first, named_second };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NamedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NamedCase {
    NamedRef self{};
    NamedRef right{};
    NamedRef window_label{};
    uint8_t first_text[4]{};
    uint8_t second_text[4]{};
    uint8_t result{};
};

inline constexpr NamedCase named_cases[] = {
    {{named_window, 0}, {-1, 0}, {-1, 0}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, 0u},
    {{named_window, 0}, {-1, 0}, {named_first, 0}, {88u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, 0u},
    {{named_window, 0}, {named_second, 0}, {-1, 0}, {0u, 0u, 0u, 0u}, {88u, 0u, 0u, 0u}, 0u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u},
     1u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {65u, 0u, 0u, 0u},
     {65u, 0u, 0u, 0u},
     1u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {65u, 66u, 0u, 0u},
     {65u, 66u, 0u, 0u},
     1u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {65u, 66u, 67u, 0u},
     {65u, 66u, 67u, 0u},
     1u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {65u, 66u, 67u, 0u},
     {65u, 66u, 0u, 0u},
     0u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {97u, 98u, 0u, 0u},
     {65u, 98u, 0u, 0u},
     0u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {65u, 67u, 0u, 0u},
     {65u, 66u, 0u, 0u},
     0u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {65u, 0u, 120u, 0u},
     {65u, 0u, 121u, 0u},
     1u},
    {{named_window, 0},
     {named_second, 0},
     {named_first, 0},
     {97u, 255u, 0u, 0u},
     {97u, 255u, 0u, 0u},
     1u},
};
// End of reference cases ntzgwyxmwz.

// Reference cases, generated: set kvyktyxxzm, 8 cases. Do not edit by hand.
enum ShownBuffer : int8_t { shown_window, shown_parent, shown_root };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShownCase {
    ShownRef self{};
    uint8_t window_visible{};
    ShownRef window_parent{};
    uint8_t parent_visible{};
    ShownRef parent_parent{};
    uint8_t root_visible{};
    uint8_t result{};
};

inline constexpr ShownCase shown_cases[] = {
    {{shown_window, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {-1, 0}, 0u, {-1, 0}, 0u, 1u},
    {{shown_window, 0}, 2u, {-1, 0}, 0u, {-1, 0}, 0u, 2u},
    {{shown_window, 0}, 0u, {shown_parent, 0}, 1u, {-1, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {shown_parent, 0}, 0u, {-1, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {shown_parent, 0}, 1u, {shown_root, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {shown_parent, 0}, 1u, {shown_root, 0}, 1u, 1u},
    {{shown_window, 0}, 2u, {shown_parent, 0}, 2u, {shown_root, 0}, 1u, 1u},
};
// End of reference cases kvyktyxxzm.

// Reference cases, generated: set qynmqywtzz, 6 cases. Do not edit by hand.
enum StateIndexBuffer : int8_t { state_index_window, state_index_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StateIndexCase {
    StateIndexRef self{};
    StateIndexRef label{};
    int32_t window_count{};
    uint8_t text_text[9]{};
    int32_t result{};
};

inline constexpr StateIndexCase state_index_cases[] = {
    {{state_index_window, 0},
     {state_index_text, 0},
     2,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u},
     0},
    {{state_index_window, 0},
     {state_index_text, 0},
     2,
     {78u, 111u, 114u, 109u, 97u, 108u, 0u, 0u, 0u},
     1},
    {{state_index_window, 0},
     {state_index_text, 0},
     1,
     {78u, 111u, 114u, 109u, 97u, 108u, 0u, 0u, 0u},
     -1},
    {{state_index_window, 0},
     {state_index_text, 0},
     2,
     {110u, 111u, 114u, 109u, 97u, 108u, 0u, 0u, 0u},
     -1},
    {{state_index_window, 0},
     {state_index_text, 0},
     0,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u},
     -1},
    {{state_index_window, 0}, {-1, 0}, 2, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, -1},
};
// End of reference cases qynmqywtzz.

// Reference cases, generated: set hzwzqvjzpy, 6 cases. Do not edit by hand.
enum StateNameBuffer : int8_t { state_name_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StateNameCase {
    StateNameRef self{};
    int32_t index{};
    int32_t window_count{};
    StateNameRef result{};
};

inline constexpr StateNameCase state_name_cases[] = {
    {{state_name_window, 0}, -1, 2, {-1, 0}},
    {{state_name_window, 0}, 0, 2, {-3, 0}},
    {{state_name_window, 0}, 1, 2, {-3, 0}},
    {{state_name_window, 0}, 1, 1, {-1, 0}},
    {{state_name_window, 0}, 2, 2, {-1, 0}},
    {{state_name_window, 0}, 0, 0, {-1, 0}},
};
// End of reference cases hzwzqvjzpy.

// Reference cases, generated: set jphyxpnjjy, 1 case. Do not edit by hand.
struct PlainDrawCase {
    uint8_t result{};
};

inline constexpr PlainDrawCase plain_draw_cases[] = {
    {1u},
};
// End of reference cases jphyxpnjjy.

// Reference cases, generated: set kgywmwtxhv, 6 cases. Do not edit by hand.
enum SelectStateBuffer : int8_t { select_state_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectStateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectStateCase {
    SelectStateRef self{};
    int32_t index{};
    int32_t window_current{};
    int32_t window_count{};
    /// Index into select_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SelectStateCase select_state_cases[] = {
    {{select_state_window, 0}, -1, 7, 3, 0, 0},
    {{select_state_window, 0}, 0, 7, 3, 0, 1},
    {{select_state_window, 0}, 2, 7, 3, 1, 1},
    {{select_state_window, 0}, 3, 7, 3, 2, 0},
    {{select_state_window, 0}, 0, 7, 0, 2, 0},
    {{select_state_window, 0}, 1, 7, -1, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectStateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectStateChange select_state_changes[] = {
    {select_state_window, 60, 0x00},
    {select_state_window, 60, 0x02},
};
// End of reference cases kgywmwtxhv.

// Reference cases, generated: set znqsvsvszt, 2 cases. Do not edit by hand.
enum WidthBuffer : int8_t { width_window, width_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WidthCase {
    WidthRef self{};
    int32_t wide{};
    WidthRef window_table{};
    /// Index into width_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into width_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WidthCase width_cases[] = {
    {{width_window, 0}, 73, {width_ops, 0}, 0, 1, 0, 1},
    {{width_window, 0}, -2, {width_ops, 0}, 1, 4, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WidthChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WidthChange width_changes[] = {
    {width_window, 12, 0x49},
    {width_window, 12, 0xfe},
    {width_window, 13, 0xff},
    {width_window, 14, 0xff},
    {width_window, 15, 0xff},
};

enum WidthCalled : uint8_t { width_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WidthCall {
    WidthCalled called{};
    uint8_t argument_count{};
    WidthRef arguments[1]{};
    WidthRef result{};
};

inline constexpr WidthCall width_calls[] = {
    {width_calls_refresh, 1, {{width_window, 0}}, {-1, 1}},
    {width_calls_refresh, 1, {{width_window, 0}}, {-1, 1}},
};
// End of reference cases znqsvsvszt.

// Reference cases, generated: set rnkjkgrjtn, 2 cases. Do not edit by hand.
enum HeightBuffer : int8_t { height_window, height_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HeightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HeightCase {
    HeightRef self{};
    int32_t high{};
    HeightRef window_table{};
    /// Index into height_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into height_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HeightCase height_cases[] = {
    {{height_window, 0}, 54, {height_ops, 0}, 0, 1, 0, 1},
    {{height_window, 0}, 0, {height_ops, 0}, 1, 0, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HeightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HeightChange height_changes[] = {
    {height_window, 16, 0x36},
};

enum HeightCalled : uint8_t { height_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HeightCall {
    HeightCalled called{};
    uint8_t argument_count{};
    HeightRef arguments[1]{};
    HeightRef result{};
};

inline constexpr HeightCall height_calls[] = {
    {height_calls_refresh, 1, {{height_window, 0}}, {-1, 1}},
    {height_calls_refresh, 1, {{height_window, 0}}, {-1, 1}},
};
// End of reference cases rnkjkgrjtn.

// Reference cases, generated: set vgkzmgwmkt, 2 cases. Do not edit by hand.
enum SizeBuffer : int8_t { size_window, size_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SizeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SizeCase {
    SizeRef self{};
    int32_t wide{};
    int32_t high{};
    SizeRef window_table{};
    /// Index into size_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into size_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SizeCase size_cases[] = {
    {{size_window, 0}, 73, 54, {size_ops, 0}, 0, 2, 0, 1},
    {{size_window, 0}, -2, 0, {size_ops, 0}, 2, 4, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SizeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SizeChange size_changes[] = {
    {size_window, 12, 0x49},
    {size_window, 16, 0x36},
    {size_window, 12, 0xfe},
    {size_window, 13, 0xff},
    {size_window, 14, 0xff},
    {size_window, 15, 0xff},
};

enum SizeCalled : uint8_t { size_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SizeCall {
    SizeCalled called{};
    uint8_t argument_count{};
    SizeRef arguments[1]{};
    SizeRef result{};
};

inline constexpr SizeCall size_calls[] = {
    {size_calls_refresh, 1, {{size_window, 0}}, {-1, 1}},
    {size_calls_refresh, 1, {{size_window, 0}}, {-1, 1}},
};
// End of reference cases vgkzmgwmkt.

// Reference cases, generated: set rnvjsvyqps, 2 cases. Do not edit by hand.
enum RectBuffer : int8_t { rect_window, rect_ops, rect_edges };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RectCase {
    RectRef self{};
    RectRef bounds{};
    RectRef window_table{};
    int32_t edges_xy[4]{};
    /// Index into rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RectCase rect_cases[] = {
    {{rect_window, 0}, {rect_edges, 0}, {rect_ops, 0}, {9, 11, 73, 54}, 0, 4, 0, 1},
    {{rect_window, 0}, {rect_edges, 0}, {rect_ops, 0}, {9, 11, -2, 0}, 4, 10, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RectChange rect_changes[] = {
    {rect_window, 4, 0x09},
    {rect_window, 8, 0x0b},
    {rect_window, 12, 0x40},
    {rect_window, 16, 0x2b},
    {rect_window, 4, 0x09},
    {rect_window, 8, 0x0b},
    {rect_window, 12, 0xf5},
    {rect_window, 13, 0xff},
    {rect_window, 14, 0xff},
    {rect_window, 15, 0xff},
    {rect_window, 16, 0xf5},
    {rect_window, 17, 0xff},
    {rect_window, 18, 0xff},
    {rect_window, 19, 0xff},
};

enum RectCalled : uint8_t { rect_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RectCall {
    RectCalled called{};
    uint8_t argument_count{};
    RectRef arguments[1]{};
    RectRef result{};
};

inline constexpr RectCall rect_calls[] = {
    {rect_calls_refresh, 1, {{rect_window, 0}}, {-1, 1}},
    {rect_calls_refresh, 1, {{rect_window, 0}}, {-1, 1}},
};
// End of reference cases rnvjsvyqps.

// Reference cases, generated: set wxjhzkykxs, 6 cases. Do not edit by hand.
enum MoveBuffer : int8_t { move_window, move_parent };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveCase {
    MoveRef self{};
    int32_t dx{};
    int32_t dy{};
    int32_t window_box[4]{};
    MoveRef window_parent{};
    int32_t parent_box[4]{};
    /// Index into move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveCase move_cases[] = {
    {{move_window, 0}, -500, -600, {30, 50, 20, 15}, {-1, 0}, {10, 20, 110, 190}, 0, 8, 0, 2},
    {{move_window, 0}, 900, 800, {30, 50, 20, 15}, {-1, 0}, {10, 20, 110, 190}, 8, 4, 2, 2},
    {{move_window, 0}, -5, 13, {30, 50, 20, 15}, {-1, 0}, {10, 20, 110, 190}, 12, 2, 4, 2},
    {{move_window, 0},
     -500,
     -600,
     {30, 50, 20, 15},
     {move_parent, 0},
     {10, 20, 110, 190},
     14,
     2,
     6,
     0},
    {{move_window, 0},
     900,
     800,
     {30, 50, 20, 15},
     {move_parent, 0},
     {10, 20, 110, 190},
     16,
     2,
     6,
     0},
    {{move_window, 0}, -5, 13, {30, 50, 20, 15}, {move_parent, 0}, {10, 20, 110, 190}, 18, 2, 6, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveChange move_changes[] = {
    {move_window, 4, 0xf1},  {move_window, 5, 0xff},  {move_window, 6, 0xff},
    {move_window, 7, 0xff},  {move_window, 8, 0xf6},  {move_window, 9, 0xff},
    {move_window, 10, 0xff}, {move_window, 11, 0xff}, {move_window, 4, 0x7b},
    {move_window, 5, 0x02},  {move_window, 8, 0xdb},  {move_window, 9, 0x01},
    {move_window, 4, 0x19},  {move_window, 8, 0x3f},  {move_window, 4, 0x0a},
    {move_window, 8, 0x14},  {move_window, 4, 0x64},  {move_window, 8, 0xc3},
    {move_window, 4, 0x19},  {move_window, 8, 0x3f},
};

enum MoveCalled : uint8_t { move_calls_wide, move_calls_high };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveCall {
    MoveCalled called{};
    uint8_t argument_count{};
    MoveRef arguments[1]{};
    MoveRef result{};
};

inline constexpr MoveCall move_calls[] = {
    {move_calls_wide, 0, {}, {-1, 640}},
    {move_calls_high, 0, {}, {-1, 480}},
    {move_calls_wide, 0, {}, {-1, 640}},
    {move_calls_high, 0, {}, {-1, 480}},
    {move_calls_wide, 0, {}, {-1, 640}},
    {move_calls_high, 0, {}, {-1, 480}},
};
// End of reference cases wxjhzkykxs.

// Reference cases, generated: set rsypstxnnr, 1 case. Do not edit by hand.
enum ClearFlagBuffer : int8_t { clear_flag_ui, clear_flag_draw };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearFlagRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearFlagCase {
    ClearFlagRef self{};
    ClearFlagRef ui_handler{};
    uint8_t draw_flag{};
    /// Index into clear_flag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearFlagCase clear_flag_cases[] = {
    {{clear_flag_ui, 0}, {clear_flag_draw, 0}, 1u, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearFlagChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearFlagChange clear_flag_changes[] = {
    {clear_flag_draw, 4, 0x00},
};
// End of reference cases rsypstxnnr.

// Reference cases, generated: set hphqhpzqns, 1 case. Do not edit by hand.
enum SetFlagBuffer : int8_t { set_flag_ui, set_flag_draw };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetFlagRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetFlagCase {
    SetFlagRef self{};
    SetFlagRef ui_handler{};
    uint8_t draw_flag{};
    /// Index into set_flag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetFlagCase set_flag_cases[] = {
    {{set_flag_ui, 0}, {set_flag_draw, 0}, 0u, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetFlagChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetFlagChange set_flag_changes[] = {
    {set_flag_draw, 4, 0x01},
};
// End of reference cases hphqhpzqns.

// Reference cases, generated: set vjnhvhtwnv, 4 cases. Do not edit by hand.
enum ImageBuffer : int8_t { image_window, image_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ImageCase {
    ImageRef self{};
    int32_t index{};
    int32_t handle{};
    int32_t window_count{};
    ImageRef window_begin{};
    int32_t slots_ids[2]{};
    /// Index into image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ImageCase image_cases[] = {
    {{image_window, 0}, -1, 4, 2, {image_slots, 0}, {0, -1}, 0, 0, 0, 0},
    {{image_window, 0}, 2, 5, 2, {image_slots, 0}, {0, -1}, 0, 0, 0, 0},
    {{image_window, 0}, 0, 37, 2, {image_slots, 0}, {0, -1}, 0, 1, 0, 2},
    {{image_window, 0}, 1, 39, 2, {image_slots, 0}, {0, -1}, 1, 4, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ImageChange image_changes[] = {
    {image_slots, 0, 0x25},
    {image_slots, 4, 0x27},
    {image_slots, 5, 0x00},
    {image_slots, 6, 0x00},
    {image_slots, 7, 0x00},
};

enum ImageCalled : uint8_t { image_calls_release, image_calls_add };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ImageCall {
    ImageCalled called{};
    uint8_t argument_count{};
    ImageRef arguments[1]{};
    ImageRef result{};
};

inline constexpr ImageCall image_calls[] = {
    {image_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {image_calls_add, 1, {{-1, 37}}, {-1, 0}},
    {image_calls_add, 1, {{-1, 39}}, {-1, 0}},
};
// End of reference cases vjnhvhtwnv.

// Reference cases, generated: set wnnghkwpyt, 4 cases. Do not edit by hand.
enum SoundBuffer : int8_t { sound_window, sound_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SoundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SoundCase {
    SoundRef self{};
    int32_t index{};
    int32_t handle{};
    int32_t window_count{};
    SoundRef window_begin{};
    int32_t slots_ids[2]{};
    /// Index into sound_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SoundCase sound_cases[] = {
    {{sound_window, 0}, -1, 4, 2, {sound_slots, 0}, {0, -1}, 0, 0, 0, 0},
    {{sound_window, 0}, 2, 5, 2, {sound_slots, 0}, {0, -1}, 0, 0, 0, 0},
    {{sound_window, 0}, 0, 37, 2, {sound_slots, 0}, {0, -1}, 0, 1, 0, 1},
    {{sound_window, 0}, 1, 39, 2, {sound_slots, 0}, {0, -1}, 1, 4, 1, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SoundChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SoundChange sound_changes[] = {
    {sound_slots, 0, 0x25},
    {sound_slots, 4, 0x27},
    {sound_slots, 5, 0x00},
    {sound_slots, 6, 0x00},
    {sound_slots, 7, 0x00},
};

enum SoundCalled : uint8_t { sound_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SoundCall {
    SoundCalled called{};
    uint8_t argument_count{};
    SoundRef arguments[1]{};
    SoundRef result{};
};

inline constexpr SoundCall sound_calls[] = {
    {sound_calls_release, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases wnnghkwpyt.

// Reference cases, generated: set ttvpqjmrhq, 4 cases. Do not edit by hand.
enum BackgroundBuffer : int8_t { background_window, background_frames };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BackgroundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BackgroundCase {
    BackgroundRef self{};
    uint8_t window_visible{};
    int32_t window_brush{};
    int32_t window_count{};
    BackgroundRef window_images{};
    int32_t frames_id{};
    uint8_t result{};
    /// Index into background_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BackgroundCase background_cases[] = {
    {{background_window, 0}, 0u, 7, 1, {background_frames, 0}, 4, 1u, 0, 0},
    {{background_window, 0}, 1u, 7, 1, {background_frames, 0}, 4, 1u, 0, 1},
    {{background_window, 0}, 1u, 7, 1, {background_frames, 0}, -1, 1u, 1, 1},
    {{background_window, 0}, 1u, -1, 1, {background_frames, 0}, -1, 1u, 2, 0},
};

enum BackgroundCalled : uint8_t { background_calls_draw, background_calls_fill };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BackgroundCall {
    BackgroundCalled called{};
    uint8_t argument_count{};
    BackgroundRef arguments[5]{};
    BackgroundRef result{};
};

inline constexpr BackgroundCall background_calls[] = {
    {background_calls_draw, 5, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {background_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 7}}, {-1, 0}},
};
// End of reference cases ttvpqjmrhq.

// Reference cases, generated: set khptnjwttx, 1 case. Do not edit by hand.
enum PulseBuffer : int8_t { pulse_window, pulse_child, pulse_sibling, pulse_slots, pulse_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PulseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PulseCase {
    PulseRef self{};
    PulseRef window_table{};
    PulseRef window_begin{};
    PulseRef window_end{};
    PulseRef child_table{};
    PulseRef sibling_table{};
    PulseRef slots_items[3]{};
    /// Index into pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PulseCase pulse_cases[] = {
    {{pulse_window, 0},
     {pulse_ops, 0},
     {pulse_slots, 0},
     {pulse_slots, 12},
     {pulse_ops, 0},
     {pulse_ops, 0},
     {{pulse_child, 0}, {-1, 0}, {pulse_sibling, 0}},
     0,
     3},
};

enum PulseCalled : uint8_t { pulse_calls_visit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PulseCall {
    PulseCalled called{};
    uint8_t argument_count{};
    PulseRef arguments[1]{};
    PulseRef result{};
};

inline constexpr PulseCall pulse_calls[] = {
    {pulse_calls_visit, 1, {{pulse_window, 0}}, {-1, 1}},
    {pulse_calls_visit, 1, {{pulse_child, 0}}, {-1, 1}},
    {pulse_calls_visit, 1, {{pulse_sibling, 0}}, {-1, 1}},
};
// End of reference cases khptnjwttx.

// Reference cases, generated: set rmvrwqxzkm, 1 case. Do not edit by hand.
enum DrawChildrenBuffer : int8_t {
    draw_children_window,
    draw_children_child,
    draw_children_sibling,
    draw_children_slots,
    draw_children_ops
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawChildrenCase {
    DrawChildrenRef self{};
    DrawChildrenRef window_table{};
    DrawChildrenRef window_begin{};
    DrawChildrenRef window_end{};
    DrawChildrenRef child_table{};
    DrawChildrenRef sibling_table{};
    DrawChildrenRef slots_items[3]{};
    /// Index into draw_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawChildrenCase draw_children_cases[] = {
    {{draw_children_window, 0},
     {draw_children_ops, 0},
     {draw_children_slots, 0},
     {draw_children_slots, 12},
     {draw_children_ops, 0},
     {draw_children_ops, 0},
     {{draw_children_child, 0}, {-1, 0}, {draw_children_sibling, 0}},
     0,
     2},
};

enum DrawChildrenCalled : uint8_t { draw_children_calls_visit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawChildrenCall {
    DrawChildrenCalled called{};
    uint8_t argument_count{};
    DrawChildrenRef arguments[1]{};
    DrawChildrenRef result{};
};

inline constexpr DrawChildrenCall draw_children_calls[] = {
    {draw_children_calls_visit, 1, {{draw_children_child, 0}}, {-1, 1}},
    {draw_children_calls_visit, 1, {{draw_children_sibling, 0}}, {-1, 1}},
};
// End of reference cases rmvrwqxzkm.

// Reference cases, generated: set hpwstmjqsx, 5 cases. Do not edit by hand.
enum DispatchBuffer : int8_t { dispatch_window, dispatch_message, dispatch_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DispatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DispatchCase {
    DispatchRef self{};
    DispatchRef event{};
    DispatchRef window_table{};
    int32_t message_code{};
    uint8_t result{};
    /// Index into dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DispatchCase dispatch_cases[] = {
    {{dispatch_window, 0}, {dispatch_message, 0}, {dispatch_ops, 0}, 0, 0u, 0, 0},
    {{dispatch_window, 0}, {dispatch_message, 0}, {dispatch_ops, 0}, 1, 1u, 0, 1},
    {{dispatch_window, 0}, {dispatch_message, 0}, {dispatch_ops, 0}, 8, 0u, 1, 0},
    {{dispatch_window, 0}, {dispatch_message, 0}, {dispatch_ops, 0}, 511, 0u, 1, 0},
    {{dispatch_window, 0}, {dispatch_message, 0}, {dispatch_ops, 0}, 523, 0u, 1, 0},
};

enum DispatchCalled : uint8_t { dispatch_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DispatchCall {
    DispatchCalled called{};
    uint8_t argument_count{};
    DispatchRef arguments[1]{};
    DispatchRef result{};
};

inline constexpr DispatchCall dispatch_calls[] = {
    {dispatch_calls_draw, 1, {{dispatch_window, 0}}, {-1, 1}},
};
// End of reference cases hpwstmjqsx.

// Reference cases, generated: set zxgjwwrnjv, 1 case. Do not edit by hand.
enum InitializeBuffer : int8_t { initialize_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitializeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InitializeCase {
    InitializeRef self{};
    InitializeRef result{};
    /// Index into initialize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into initialize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InitializeCase initialize_cases[] = {
    {{initialize_window, 0}, {initialize_window, 0}, 0, 17, 0, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitializeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InitializeChange initialize_changes[] = {
    {initialize_window, 21, 0x01},
    {initialize_window, 24, 0x11},
    {initialize_window, 28, 0xff},
    {initialize_window, 29, 0xff},
    {initialize_window, 30, 0xff},
    {initialize_window, 31, 0xff},
    {initialize_window, 32, 0xff},
    {initialize_window, 33, 0xff},
    {initialize_window, 34, 0xff},
    {initialize_window, 35, 0xff},
    {initialize_window, 60, 0x01},
    {initialize_window, 64, 0x02},
    {initialize_window, 116, 0xff},
    {initialize_window, 117, 0xff},
    {initialize_window, 118, 0xff},
    {initialize_window, 119, 0xff},
    {initialize_window, 120, 0x01},
};

enum InitializeCalled : uint8_t { initialize_calls_grow, initialize_calls_color };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitializeCall {
    InitializeCalled called{};
    uint8_t argument_count{};
    InitializeRef arguments[4]{};
    InitializeRef result{};
};

inline constexpr InitializeCall initialize_calls[] = {
    {initialize_calls_grow, 4, {{initialize_window, 68}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {initialize_calls_grow, 4, {{initialize_window, 84}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {initialize_calls_grow, 4, {{initialize_window, 100}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {initialize_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 17}},
};
// End of reference cases zxgjwwrnjv.

// Reference cases, generated: set yytkrpsmwn, 3 cases. Do not edit by hand.
enum ResizeBuffer : int8_t { resize_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResizeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ResizeCase {
    ResizeRef self{};
    int32_t count{};
    int32_t window_count{};
    /// Index into resize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into resize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ResizeCase resize_cases[] = {
    {{resize_window, 0}, 0, 0, 0, 0, 0, 0},
    {{resize_window, 0}, 2, 0, 0, 1, 0, 3},
    {{resize_window, 0}, 5, 0, 1, 1, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResizeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ResizeChange resize_changes[] = {
    {resize_window, 64, 0x02},
    {resize_window, 64, 0x05},
};

enum ResizeCalled : uint8_t { resize_calls_grow };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ResizeCall {
    ResizeCalled called{};
    uint8_t argument_count{};
    ResizeRef arguments[4]{};
    ResizeRef result{};
};

inline constexpr ResizeCall resize_calls[] = {
    {resize_calls_grow, 4, {{resize_window, 68}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {resize_calls_grow, 4, {{resize_window, 84}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {resize_calls_grow, 4, {{resize_window, 100}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {resize_calls_grow, 4, {{resize_window, 68}, {-1, 0}, {-1, 5}, {-2, 0}}, {-1, 0}},
    {resize_calls_grow, 4, {{resize_window, 84}, {-1, 0}, {-1, 5}, {-2, 0}}, {-1, 0}},
    {resize_calls_grow, 4, {{resize_window, 100}, {-1, 0}, {-1, 5}, {-2, 0}}, {-1, 0}},
};
// End of reference cases yytkrpsmwn.

// Reference cases, generated: set wzstygmnrj, 1 case. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    ReleaseRef self{};
    int32_t window_color{};
    int32_t window_font{};
    int32_t window_help{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {{release_window, 0}, 3, 4, 5, 0, 12, 0, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseChange release_changes[] = {
    {release_window, 24, 0xff},
    {release_window, 25, 0xff},
    {release_window, 26, 0xff},
    {release_window, 27, 0xff},
    {release_window, 32, 0xff},
    {release_window, 33, 0xff},
    {release_window, 34, 0xff},
    {release_window, 35, 0xff},
    {release_window, 116, 0xff},
    {release_window, 117, 0xff},
    {release_window, 118, 0xff},
    {release_window, 119, 0xff},
};

enum ReleaseCalled : uint8_t {
    release_calls_color,
    release_calls_font,
    release_calls_help,
    release_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[1]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_color, 1, {{-1, 3}}, {-1, 0}},
    {release_calls_font, 1, {{-1, 4}}, {-1, 0}},
    {release_calls_help, 1, {{-1, 5}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases wzstygmnrj.

// Reference cases, generated: set ynvpwwzqgg, 1 case. Do not edit by hand.
enum DetachBuffer : int8_t { detach_window, detach_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DetachRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DetachCase {
    DetachRef self{};
    DetachRef window_table{};
    /// Index into detach_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DetachCase detach_cases[] = {
    {{detach_window, 0}, {detach_ops, 0}, 0, 2},
};

enum DetachCalled : uint8_t { detach_calls_notify, detach_calls_remove };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DetachCall {
    DetachCalled called{};
    uint8_t argument_count{};
    DetachRef arguments[1]{};
    DetachRef result{};
};

inline constexpr DetachCall detach_calls[] = {
    {detach_calls_notify, 1, {{detach_window, 0}}, {-1, 0}},
    {detach_calls_remove, 1, {{detach_window, 0}}, {-1, 0}},
};
// End of reference cases ynvpwwzqgg.

// Reference cases, generated: set vtjmrzmrtk, 2 cases. Do not edit by hand.
enum CloseOwnedBuffer : int8_t {
    close_owned_window,
    close_owned_slots,
    close_owned_child,
    close_owned_ops
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseOwnedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseOwnedCase {
    CloseOwnedRef self{};
    CloseOwnedRef window_begin{};
    CloseOwnedRef window_end{};
    CloseOwnedRef slots_first{};
    CloseOwnedRef child_table{};
    uint8_t child_close{};
    /// Index into close_owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseOwnedCase close_owned_cases[] = {
    {{close_owned_window, 0},
     {close_owned_slots, 0},
     {close_owned_slots, 4},
     {close_owned_child, 0},
     {close_owned_ops, 0},
     0u,
     0,
     0},
    {{close_owned_window, 0},
     {close_owned_slots, 0},
     {close_owned_slots, 4},
     {close_owned_child, 0},
     {close_owned_ops, 0},
     1u,
     0,
     2},
};

enum CloseOwnedCalled : uint8_t { close_owned_calls_detach, close_owned_calls_destroy };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseOwnedCall {
    CloseOwnedCalled called{};
    uint8_t argument_count{};
    CloseOwnedRef arguments[2]{};
    CloseOwnedRef result{};
};

inline constexpr CloseOwnedCall close_owned_calls[] = {
    {close_owned_calls_detach, 1, {{close_owned_child, 0}}, {-1, 0}},
    {close_owned_calls_destroy, 2, {{close_owned_child, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases vtjmrzmrtk.

// Reference cases, generated: set zzwmnsxzhj, 3 cases. Do not edit by hand.
enum RenameBuffer : int8_t { rename_window, rename_text, rename_copy };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RenameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RenameCase {
    RenameRef self{};
    RenameRef label{};
    RenameRef window_label{};
    uint8_t text_text[4]{};
    uint8_t copy_text[4]{};
    /// Index into rename_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rename_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RenameCase rename_cases[] = {
    {{rename_window, 0},
     {rename_text, 0},
     {rename_copy, 0},
     {97u, 98u, 99u, 0u},
     {111u, 108u, 100u, 0u},
     0,
     3,
     0,
     2},
    {{rename_window, 0},
     {rename_text, 0},
     {rename_copy, 0},
     {0u, 0u, 0u, 0u},
     {111u, 108u, 100u, 0u},
     3,
     1,
     2,
     2},
    {{rename_window, 0},
     {-1, 0},
     {rename_copy, 0},
     {0u, 0u, 0u, 0u},
     {111u, 108u, 100u, 0u},
     4,
     0,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RenameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RenameChange rename_changes[] = {
    {rename_copy, 0, 0x61},
    {rename_copy, 1, 0x62},
    {rename_copy, 2, 0x63},
    {rename_copy, 0, 0x00},
};

enum RenameCalled : uint8_t { rename_calls_release, rename_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RenameCall {
    RenameCalled called{};
    uint8_t argument_count{};
    RenameRef arguments[1]{};
    RenameRef result{};
};

inline constexpr RenameCall rename_calls[] = {
    {rename_calls_release, 1, {{rename_copy, 0}}, {-1, 0}},
    {rename_calls_allocate, 1, {{-1, 4}}, {rename_copy, 0}},
    {rename_calls_release, 1, {{rename_copy, 0}}, {-1, 0}},
    {rename_calls_allocate, 1, {{-1, 1}}, {rename_copy, 0}},
};
// End of reference cases zzwmnsxzhj.

const char* text(auto ref, const uint8_t* bytes) {
    return ref.buffer < 0 ? nullptr : reinterpret_cast<const char*>(bytes);
}

/// Menu names share the lifetime of their store, including after a rename or close.
void check_menu_names() {
    for (const auto& c : rename_cases) {
        struct Arena {
            std::array<char, 1 + sizeof(c.copy_text) + sizeof(c.text_text)> bytes{};
            oa_ref32 next{1};
        } arena;

        gui::DesktopRecords records{};
        records.store.context = &arena;
        records.store.copy_name = [](void* context, const char* value) {
            auto& storage = *static_cast<Arena*>(context);
            const auto start = storage.next;
            const auto length = std::strlen(value) + 1;
            if (start + length > storage.bytes.size())
                std::abort();
            std::memcpy(storage.bytes.data() + start, value, length);
            storage.next += static_cast<oa_ref32>(length);
            return start;
        };
        records.store.name_text = [](void* context, oa_ref32 slot) {
            return &static_cast<Arena*>(context)->bytes.at(slot);
        };
        const gui::ToolkitAccess access(records.store, records.hooks);
        KingdomsWindow window{};
        window.brush_id = window.font_id = window.help_text = -1;
        const auto* original = reinterpret_cast<const char*>(c.copy_text);
        kit::ops::window_set_name(&window, original, access);
        const char* previous = access.name(window);
        kit::ops::window_set_name(&window, text(c.label, c.text_text), access);
        const auto expected = changed(std::to_array(c.copy_text), c, rename_changes, rename_copy);
        const char* current = access.name(window);
        OA_CHECK(
            current && std::strcmp(current, reinterpret_cast<const char*>(expected.data())) == 0
        );
        OA_CHECK((current != previous) == (c.call_count != 0));
        const auto before = arena.bytes;
        gui::Window::destroy(window, 93, 71, records);
        OA_CHECK(window.name == 0 && before == arena.bytes);
        OA_CHECK(previous && std::strcmp(previous, original) == 0);
    }
}

void check_names() {
    char* stored = nullptr;
    gui::ToolkitStore store{};
    store.context = &stored;
    store.name_text = [](void* context, oa_ref32 slot) {
        OA_CHECK(slot == 1);
        return *static_cast<char**>(context);
    };
    store.adopt_name = [](void* context, char* value, oa_ref32) -> oa_ref32 {
        *static_cast<char**>(context) = value;
        return value ? 1u : 0u;
    };
    const gui::ToolkitAccess access(store, {});
    for (const auto& c : equal_cases) {
        const int equal =
            kit::names_equal(text(c.left, c.first_text), text(c.right, c.second_text));
        OA_CHECK(equal == c.result);
        OA_CHECK(
            kit::ops::names_equal(text(c.left, c.first_text), text(c.right, c.second_text)) ==
            (c.result != 0)
        );
    }
    for (const auto& c : named_cases) {
        kit::Window w{};
        auto name = std::to_array(c.first_text);
        w.name =
            c.window_label.buffer == named_first ? reinterpret_cast<char*>(name.data()) : nullptr;
        KingdomsWindow window{};
        stored = w.name;
        window.name = stored ? 1u : 0u;
        OA_CHECK(
            kit::ops::window_is_named(&window, text(c.right, c.second_text), access) ==
            (c.result != 0)
        );
        stored = nullptr;
        OA_CHECK(
            static_cast<int>(kit::window_is_named(&w, text(c.right, c.second_text))) == c.result
        );
    }
    for (const auto& c : rename_cases) {
        kit::Window w{};
        kit::window_set_name(&w, reinterpret_cast<const char*>(c.copy_text));
        auto* old = w.name;
        const auto* label = text(c.label, c.text_text);
        kit::window_set_name(&w, label);
        const auto expected = changed(std::to_array(c.copy_text), c, rename_changes, rename_copy);
        KingdomsWindow window{};
        kit::ops::window_set_name(&window, reinterpret_cast<const char*>(c.copy_text), access);
        kit::ops::window_set_name(&window, label, access);
        OA_CHECK(
            stored != nullptr && stored != label &&
            std::strcmp(stored, reinterpret_cast<const char*>(expected.data())) == 0
        );
        std::free(stored);
        stored = nullptr;
        OA_CHECK(std::strcmp(w.name, reinterpret_cast<const char*>(expected.data())) == 0);
        if (c.call_count) {
            OA_CHECK(w.name != label && rename_calls[c.first_call].called == rename_calls_release);
            const auto& allocation = rename_calls[c.first_call + 1];
            OA_CHECK(allocation.called == rename_calls_allocate);
            OA_CHECK(
                std::strlen(w.name) + 1 == static_cast<size_t>(allocation.arguments[0].offset)
            );
        } else {
            OA_CHECK(w.name == old);
        }
        std::free(w.name);
    }
    for (const auto& c : shown_cases) {
        kit::Window w{}, parent{}, root{};
        w.visible = c.window_visible;
        parent.visible = c.parent_visible;
        root.visible = c.root_visible;
        w.parent = c.window_parent.buffer == shown_parent ? &parent : nullptr;
        parent.parent = c.parent_parent.buffer == shown_root ? &root : nullptr;
        const bool shown = kit::window_is_shown(&w);
        OA_CHECK(shown == (c.result != 0));
        if (c.result == 2) {
            // A root can return its flag verbatim. The toolkit exposes a boolean.
            OA_CHECK(static_cast<uint8_t>(shown) != c.result);
        }
    }
}

/// Reads the state count and sets the current state of the Kingdoms window record.
struct StateAccess {
    int32_t state_count(const KingdomsWindow& window) const { return window.state_count; }

    void set_state(KingdomsWindow& window, int32_t state) const { window.state_index = state; }
};

constexpr StateAccess state_access{};

void check_states() {
    const gui::ToolkitAccess access({}, {});
    const char* names[] = {"Disabled", "Normal"};
    for (const auto& c : select_state_cases) {
        KingdomsWindow w{};
        w.state_count = c.window_count;
        w.state_index = c.window_current;
        const auto expected = changed(w, c, select_state_changes, select_state_window);
        KingdomsWindow routed = w;
        kit::ops::window_set_state(&routed, c.index, access);
        OA_CHECK(std::memcmp(&routed, &expected, sizeof routed) == 0);
        kit::store_state_index(w, c.index, state_access);
        OA_CHECK(std::memcmp(&w, &expected, sizeof w) == 0);
    }
    for (const auto& c : state_index_cases) {
        KingdomsWindow window{};
        window.state_count = c.window_count;
        OA_CHECK(
            kit::ops::window_plain_state_index(
                &window, text(c.label, c.text_text), names, 2, access
            ) == c.result
        );
        kit::Window w{};
        w.states.count = c.window_count;
        OA_CHECK(kit::k_window_ops.state_index(&w, text(c.label, c.text_text)) == c.result);
    }
    for (const auto& c : state_name_cases) {
        KingdomsWindow window{};
        window.state_count = c.window_count;
        const auto* label = kit::ops::window_plain_state_name(&window, c.index, names, 2, access);
        OA_CHECK(label == (c.result.buffer == -3 ? names[c.index] : nullptr));
        kit::Window w{};
        w.states.count = c.window_count;
        const char* name = kit::k_window_ops.state_name(&w, c.index);
        OA_CHECK((name != nullptr) == (c.result.buffer == -3));
        if (name)
            OA_CHECK(kit::k_window_ops.state_index(&w, name) == c.index);
    }
}

/// Stores the position and size fields of the Kingdoms window record.
struct GeometryAccess {
    void set_x(KingdomsWindow& window, int32_t value) const { window.left = value; }

    void set_y(KingdomsWindow& window, int32_t value) const { window.top = value; }

    void set_width(KingdomsWindow& window, int32_t value) const { window.width = value; }

    void set_height(KingdomsWindow& window, int32_t value) const { window.height = value; }
};

constexpr GeometryAccess geometry{};

/// Tracks the geometry seen by the refresh handler.
struct ResizedWindow : kit::Window {
    unsigned refreshes{};

    static bool refresh(kit::Window* self) {
        ++static_cast<ResizedWindow*>(self)->refreshes;
        return true;
    }
};

// The refresh hook must see all four updated fields on the requested window.
void check_record_geometry() {
    const auto resize = [](const auto& cases, const auto& changes, const auto& calls, auto apply) {
        for (const auto& c : cases) {
            KingdomsWindow window{};
            window.calls = token(c.window_table);
            const auto expected = changed(window, c, changes, c.self.buffer);
            struct Refresh {
                const KingdomsWindow* actual;
                const KingdomsWindow* expected;
                oa_ref32 self;
                oa_ref32 target;
                unsigned count{};
            };
            Refresh refresh{
                &window, &expected, token(c.self), token(calls[c.first_call].arguments[0])
            };
            gui::ToolkitStore store{};
            store.context = &refresh;
            store.reference_of = [](void* context, const void* byte) {
                const auto& r = *static_cast<Refresh*>(context);
                OA_CHECK(byte == r.actual);
                return r.self;
            };
            gui::ToolkitHooks hooks{};
            hooks.context = &refresh;
            hooks.refresh = [](void* context, oa_ref32 target) {
                auto& r = *static_cast<Refresh*>(context);
                OA_CHECK(target == r.target);
                OA_CHECK(std::memcmp(r.actual, r.expected, sizeof(KingdomsWindow)) == 0);
                ++r.count;
            };
            apply(window, c, gui::ToolkitAccess(store, hooks));
            OA_CHECK(refresh.count == c.call_count);
            OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
        }
    };
    resize(width_cases, width_changes, width_calls, [](auto& w, const auto& c, const auto& access) {
        kit::ops::window_set_width(&w, c.wide, access);
    });
    resize(
        height_cases, height_changes, height_calls, [](auto& w, const auto& c, const auto& access) {
            kit::ops::window_set_height(&w, c.high, access);
        }
    );
    resize(size_cases, size_changes, size_calls, [](auto& w, const auto& c, const auto& access) {
        kit::ops::window_set_size(&w, c.wide, c.high, access);
    });
    resize(rect_cases, rect_changes, rect_calls, [](auto& w, const auto& c, const auto& access) {
        const auto& e = c.edges_xy;
        kit::ops::window_set_rect(
            &w, e[0], e[1], e[2], e[3], gui::toolkit_rules::rect_span, access
        );
    });
}

void check_geometry() {
    kit::WindowOps ops{};
    ops.refresh = ResizedWindow::refresh;
    auto check =
        [&](const auto& c, const auto& changes, const auto& calls, auto store, auto resize) {
            KingdomsWindow w{};
            w.calls = token(c.window_table);
            const auto expected = changed(w, c, changes, c.self.buffer);
            store(w);
            OA_CHECK(std::memcmp(&w, &expected, sizeof w) == 0);
            ResizedWindow native{};
            native.ops = &ops;
            resize(&native);
            OA_CHECK(native.refreshes == c.call_count);
            OA_CHECK(token(calls[c.first_call].arguments[0]) == token(c.self));
            OA_CHECK(native.width == expected.width && native.height == expected.height);
        };
    for (const auto& c : width_cases) {
        check(
            c,
            width_changes,
            width_calls,
            [&](auto& w) { kit::store_width(w, c.wide, geometry); },
            [&](auto* w) { kit::window_set_width(w, c.wide); }
        );
    }
    for (const auto& c : height_cases) {
        check(
            c,
            height_changes,
            height_calls,
            [&](auto& w) { kit::store_height(w, c.high, geometry); },
            [&](auto* w) { kit::window_set_height(w, c.high); }
        );
    }
    for (const auto& c : size_cases) {
        check(
            c,
            size_changes,
            size_calls,
            [&](auto& w) { kit::store_size(w, c.wide, c.high, geometry); },
            [&](auto* w) { kit::window_set_size(w, c.wide, c.high); }
        );
    }
    for (const auto& c : rect_cases) {
        KingdomsWindow w{};
        w.calls = token(c.window_table);
        const auto expected = changed(w, c, rect_changes, rect_window);
        const auto& e = c.edges_xy;
        kit::store_rect(w, e[0], e[1], e[2], e[3], 0, geometry);
        OA_CHECK(std::memcmp(&w, &expected, sizeof w) == 0);
        ResizedWindow native{};
        native.ops = &ops;
        kit::window_set_rect(&native, {e[0], e[1], e[2], e[3]});
        OA_CHECK(native.refreshes == c.call_count);
        OA_CHECK(rect_calls[c.first_call].called == rect_calls_refresh);
        OA_CHECK(native.x == expected.left && native.y == expected.top);
        OA_CHECK(native.width == expected.width + 1 && native.height == expected.height + 1);
    }
    for (const auto& c : move_cases) {
        kit::Desktop desktop{};
        kit::Services services{};
        services.desktop = &desktop;
        const auto saved = kit::services_install(services);
        kit::Window w{}, parent{};
        auto place = [](kit::Window& window, const auto& box) {
            window.x = box[0];
            window.y = box[1];
            window.width = box[2];
            window.height = box[3];
        };
        place(w, c.window_box);
        place(parent, c.parent_box);
        if (c.window_parent.buffer == move_parent) {
            OA_CHECK(c.call_count == 0);
            w.parent = &parent;
        } else {
            OA_CHECK(c.call_count == 2);
            desktop.width = static_cast<int32_t>(move_calls[c.first_call].result.offset);
            desktop.height = static_cast<int32_t>(move_calls[c.first_call + 1].result.offset);
        }
        KingdomsWindow before{};
        before.left = w.x;
        before.top = w.y;
        const auto expected = changed(before, c, move_changes, move_window);
        KingdomsUiBlock screen{};
        screen.leading[2] = desktop.width;
        screen.leading[3] = desktop.height;
        KingdomsWindow bounds{};
        bounds.left = parent.x;
        bounds.top = parent.y;
        bounds.width = parent.width;
        bounds.height = parent.height;

        struct Scene {
            KingdomsUiBlock* screen;
            KingdomsWindow* parent;
        } scene{&screen, &bounds};

        gui::ToolkitStore store{};
        store.context = &scene;
        store.bytes = [](void* opaque, oa_ref32 id) {
            auto& data = *static_cast<Scene*>(opaque);
            OA_CHECK(id == 1 || id == 2);
            return id == 1 ? reinterpret_cast<uint8_t*>(data.screen)
                           : reinterpret_cast<uint8_t*>(data.parent);
        };
        KingdomsWindow moved = before;
        moved.width = w.width;
        moved.height = w.height;
        moved.parent = w.parent ? 2u : 0u;
        kit::ops::window_move_by(
            &moved, c.dx, c.dy, gui::toolkit_rules::desktop_margin, gui::ToolkitAccess(store, {}, 1)
        );
        OA_CHECK(moved.left == expected.left && moved.top == expected.top);
        kit::window_move_by(&w, c.dx, c.dy);
        OA_CHECK(w.x == expected.left && w.y == expected.top);
        kit::services_install(saved);
    }
}

// A row has two four-byte handles. A reference may name either one.
gui::ToolkitStore handle_store(std::array<int32_t, 2>& handles) {
    gui::ToolkitStore store{};
    store.context = handles.data();
    store.bytes = [](void* context, oa_ref32 slot) {
        OA_CHECK(slot == 1 || slot == 5);
        return static_cast<uint8_t*>(context) + (slot == 5 ? 4 : 0);
    };
    return store;
}

void check_services() {
    kit::DrawService draw{};
    kit::ImageService images{};
    kit::SoundService sounds{};
    kit::ColorService colors{};
    kit::Services services{};
    services.draw = &draw;
    services.images = &images;
    services.sounds = &sounds;
    services.colors = &colors;
    const auto saved = kit::services_install(services);
    for (const auto& c : clear_flag_cases) {
        draw.box_close_flag = c.draw_flag;
        kit::services_clear_draw_flag();
        OA_CHECK(draw.box_close_flag == clear_flag_changes[c.first_change].value);
    }
    for (const auto& c : set_flag_cases) {
        draw.box_close_flag = c.draw_flag;
        kit::services_set_draw_flag();
        OA_CHECK(draw.box_close_flag == set_flag_changes[c.first_change].value);
    }
    images.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ImageCall>*>(context)
                ->take(image_calls_release)
                .arguments[0]
                .offset == id
        );
    };
    images.add_ref = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ImageCall>*>(context)->take(image_calls_add).arguments[0].offset == id
        );
    };
    for (const auto& c : image_cases) {
        Calls<ImageCall> calls{std::span(image_calls).subspan(c.first_call, c.call_count)};
        images.self = &calls;
        auto ids = std::to_array(c.slots_ids);
        const auto expected = changed(ids, c, image_changes, image_slots);
        kit::Window w{};
        w.states.count = c.window_count;
        w.states.images = ids.data();
        kit::window_set_state_image(&w, c.index, c.handle);
        OA_CHECK(ids == expected && calls.remaining.empty());
        calls.remaining = std::span(image_calls).subspan(c.first_call, c.call_count);
        ids = std::to_array(c.slots_ids);
        KingdomsWindow window{};
        window.state_count = c.window_count;
        window.frame_begin = 1;
        gui::ToolkitHooks hooks{};
        hooks.context = &calls;
        hooks.release_image = images.release;
        hooks.add_image = images.add_ref;
        kit::ops::window_set_state_image(
            &window, c.index, c.handle, gui::ToolkitAccess(handle_store(ids), hooks)
        );
        OA_CHECK(ids == expected && calls.remaining.empty());
    }
    sounds.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<SoundCall>*>(context)
                ->take(sound_calls_release)
                .arguments[0]
                .offset == id
        );
    };
    for (const auto& c : sound_cases) {
        Calls<SoundCall> calls{std::span(sound_calls).subspan(c.first_call, c.call_count)};
        sounds.self = &calls;
        auto ids = std::to_array(c.slots_ids);
        const auto expected = changed(ids, c, sound_changes, sound_slots);
        kit::Window w{};
        w.states.count = c.window_count;
        w.states.sounds = ids.data();
        kit::window_set_state_sound(&w, c.index, c.handle);
        OA_CHECK(ids == expected && calls.remaining.empty());
        calls.remaining = std::span(sound_calls).subspan(c.first_call, c.call_count);
        ids = std::to_array(c.slots_ids);
        KingdomsWindow window{};
        window.state_count = c.window_count;
        window.sound_begin = 1;
        gui::ToolkitHooks hooks{};
        hooks.context = &calls;
        hooks.release_sound = sounds.release;
        kit::ops::window_set_state_sound(
            &window, c.index, c.handle, gui::ToolkitAccess(handle_store(ids), hooks)
        );
        OA_CHECK(ids == expected && calls.remaining.empty());
    }
    images.draw =
        [](void* context, int32_t x, int32_t y, int32_t width, int32_t height, int32_t id) {
            const auto& call =
                static_cast<Calls<BackgroundCall>*>(context)->take(background_calls_draw);
            OA_CHECK(x == call.arguments[0].offset && y == call.arguments[1].offset);
            OA_CHECK(width == call.arguments[2].offset && height == call.arguments[3].offset);
            OA_CHECK(id == call.arguments[4].offset);
        };
    colors.fill =
        [](void* context, int32_t x, int32_t y, int32_t width, int32_t height, int32_t id) {
            const auto& call =
                static_cast<Calls<BackgroundCall>*>(context)->take(background_calls_fill);
            OA_CHECK(x == call.arguments[0].offset && y == call.arguments[1].offset);
            OA_CHECK(width == call.arguments[2].offset && height == call.arguments[3].offset);
            OA_CHECK(id == call.arguments[4].offset);
        };
    for (const auto& c : background_cases) {
        Calls<BackgroundCall> calls{
            std::span(background_calls).subspan(c.first_call, c.call_count)
        };
        images.self = colors.self = &calls;
        kit::Window w{};
        w.visible = c.window_visible;
        w.color = c.window_brush;
        w.states.count = c.window_count;
        auto frame = c.frames_id;
        w.states.images = &frame;
        OA_CHECK(static_cast<int>(kit::window_draw_background(&w)) == c.result);
        OA_CHECK(calls.remaining.empty());
    }
    kit::services_install(saved);
}

struct VisitedWindow : kit::Window {
    std::vector<kit::Window*>* visited{};

    static void visit(kit::Window* self) {
        static_cast<VisitedWindow*>(self)->visited->push_back(self);
    }

    static bool draw(kit::Window* self) {
        visit(self);
        return true;
    }
};

// The child walk uses a three-slot list. Destruction removes its child
// before the next visit, as the window owner does.
void check_record_children() {
    struct Family {
        KingdomsWindow root{};
        KingdomsWindow first{};
        KingdomsWindow last{};
        oa_ref32 slots[3]{};
        oa_ref32 first_ref{};
        oa_ref32 last_ref{};
        std::span<const DrawChildrenCall> draws{};
        std::span<const CloseOwnedCall> closes{};
    } family;

    gui::ToolkitStore store{};
    store.context = &family;
    store.bytes = [](void* context, oa_ref32 id) -> uint8_t* {
        auto& f = *static_cast<Family*>(context);
        if (id == f.first_ref)
            return reinterpret_cast<uint8_t*>(&f.first);
        if (id == f.last_ref)
            return reinterpret_cast<uint8_t*>(&f.last);
        const auto offset = id - f.root.children_begin;
        OA_CHECK(offset < sizeof f.slots);
        return reinterpret_cast<uint8_t*>(f.slots) + offset;
    };
    store.reference_of = [](void* context, const void* record) {
        auto& f = *static_cast<Family*>(context);
        OA_CHECK(record == &f.first || record == &f.last);
        return record == &f.first ? f.first_ref : f.last_ref;
    };
    gui::ToolkitHooks hooks{};
    hooks.context = &family;
    hooks.handle = [](void* context, oa_ref32 ref, int32_t code, const gui::WindowMessage*) {
        auto& f = *static_cast<Family*>(context);
        OA_CHECK(!f.draws.empty());
        if (f.draws.empty())
            return false;
        const auto& call = f.draws.front();
        OA_CHECK(code == 1 && ref == token(call.arguments[0]));
        f.draws = f.draws.subspan(1);
        return call.result.offset != 0;
    };
    hooks.destroy_window = [](void* context, oa_ref32 ref) {
        auto& f = *static_cast<Family*>(context);
        OA_CHECK(f.closes.size() == 2);
        for (const auto& call : f.closes)
            OA_CHECK(ref == token(call.arguments[0]));
        f.closes = {};
        f.root.children_end = f.root.children_begin;
    };
    const gui::ToolkitAccess access(store, hooks);
    for (const auto& c : draw_children_cases) {
        family.root.children_begin = token(c.window_begin);
        family.root.children_end = token(c.window_end);
        family.first_ref = token(c.slots_items[0]);
        family.last_ref = token(c.slots_items[2]);
        for (size_t index = 0; index < 3; ++index)
            family.slots[index] = token(c.slots_items[index]);
        family.draws = std::span(draw_children_calls).subspan(c.first_call, c.call_count);
        kit::ops::window_draw_children(&family.root, gui::ToolkitAccess::codes(), access);
        OA_CHECK(family.draws.empty());
    }
    for (const auto& c : close_owned_cases) {
        family = {};
        family.root.children_begin = token(c.window_begin);
        family.root.children_end = token(c.window_end);
        family.slots[0] = family.first_ref = token(c.slots_first);
        family.first.close = c.child_close;
        family.closes = std::span(close_owned_calls).subspan(c.first_call, c.call_count);
        kit::ops::destroy_owned_children(&family.root, access);
        OA_CHECK(family.closes.empty());
        OA_CHECK(access.child_count(&family.root) == (c.call_count ? 0 : 1));
    }
}

void check_record_rows() {
    for (const auto& c : resize_cases) {
        struct Rows {
            uint8_t data[3 * 5 * sizeof(int32_t)]{};
            uint32_t used{};
            std::span<const ResizeCall> requests{};
        } rows;

        rows.requests = std::span(resize_calls).subspan(c.first_call, c.call_count);
        gui::ToolkitStore store{};
        store.context = &rows;
        store.allocate = [](void* context, uint32_t bytes) -> oa_ref32 {
            auto& state = *static_cast<Rows*>(context);
            OA_CHECK(!state.requests.empty() && bytes <= sizeof state.data - state.used);
            if (state.requests.empty() || bytes > sizeof state.data - state.used)
                return 0;
            OA_CHECK(bytes == 4 * state.requests.front().arguments[2].offset);
            state.requests = state.requests.subspan(1);
            const auto start = state.used;
            state.used += bytes;
            return start + 1;
        };
        store.bytes = [](void* context, oa_ref32 ref) {
            auto& state = *static_cast<Rows*>(context);
            OA_CHECK(ref > 0 && ref <= state.used);
            return state.data + (ref - 1);
        };
        KingdomsWindow window{};
        window.state_count = c.window_count;
        const auto expected = changed(window, c, resize_changes, resize_window);
        kit::ops::window_set_state_count(&window, c.count, gui::ToolkitAccess(store, {}));
        OA_CHECK(window.state_count == expected.state_count);
        OA_CHECK(rows.requests.empty());
    }
}

void check_walks() {
    kit::WindowOps ops{};
    ops.draw = VisitedWindow::draw;
    ops.pulse = VisitedWindow::visit;
    std::vector<kit::Window*> visited;
    VisitedWindow windows[3]{};
    for (auto& w : windows) {
        w.ops = &ops;
        w.visited = &visited;
    }
    auto& root = windows[0];
    for (const auto& c : plain_draw_cases) {
        KingdomsWindow window{};
        OA_CHECK(static_cast<int>(kit::ops::window_plain_draw(&window)) == c.result);
        OA_CHECK(static_cast<int>(kit::k_window_ops.draw(&root)) == c.result);
    }
    for (const auto& c : dispatch_cases) {
        visited.clear();
        kit::Message event{};
        event.code = static_cast<kit::MessageCode>(c.message_code);
        OA_CHECK(static_cast<int>(kit::window_dispatch(&root, &event)) == c.result);
        OA_CHECK(visited.size() == c.call_count);
        if (c.call_count) {
            OA_CHECK(visited.at(0) == &windows[dispatch_calls[c.first_call].arguments[0].buffer]);
        }
    }
    auto walk = [&](const auto& c, const auto& calls, auto run) {
        visited.clear();
        kit::Window* items[3]{};
        for (size_t i = 0; i < 3; ++i) {
            const auto index = c.slots_items[i].buffer;
            items[i] = index < 0 ? nullptr : &windows[index];
        }
        root.children = {items, 3, 3};
        run(&root);
        root.children = {};
        OA_CHECK(visited.size() == c.call_count);
        for (size_t i = 0; i < c.call_count; ++i) {
            OA_CHECK(visited.at(i) == &windows[calls[c.first_call + i].arguments[0].buffer]);
        }
    };
    for (const auto& c : pulse_cases)
        walk(c, pulse_calls, kit::window_pulse_tree);
    for (const auto& c : draw_children_cases)
        walk(c, draw_children_calls, kit::window_draw_children);
}

void check_unlink() {
    kit::Desktop desktop{};
    kit::Services services{};
    services.desktop = &desktop;
    const auto saved = kit::services_install(services);
    kit::WindowOps ops{};
    ops.on_destroy = VisitedWindow::visit;
    ops.destroy = VisitedWindow::visit;
    std::vector<kit::Window*> visited;
    VisitedWindow root{}, child{};
    root.ops = child.ops = &ops;
    root.visited = child.visited = &visited;
    kit::Window* top = &root;
    kit::Window* item = &child;
    for (const auto& c : close_owned_cases) {
        visited.clear();
        desktop.windows = {&top, 1, 1};
        root.children = {&item, 1, 1};
        child.parent = &root;
        child.owned = c.child_close;
        kit::desktop_destroy_owned(&desktop);
        OA_CHECK(visited.size() == c.call_count);
        for (const auto& call : std::span(close_owned_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.arguments[0].buffer == close_owned_child);
            OA_CHECK(visited.at(call.called == close_owned_calls_detach ? 0 : 1) == &child);
        }
        OA_CHECK(root.children.count == (c.call_count ? 0 : 1));
    }
    root.children = {};
    for (const auto& c : detach_cases) {
        visited.clear();
        desktop.windows = {&top, 1, 1};
        kit::window_destroy(&root);
        OA_CHECK(detach_calls[c.first_call].called == detach_calls_notify);
        OA_CHECK(detach_calls[c.first_call + 1].called == detach_calls_remove);
        OA_CHECK(desktop.windows.count == 0);
        // The toolkit also invokes destruction after unlinking.
        OA_CHECK(visited.size() == 2 && visited.front() == &root && visited.back() == &root);
    }
    // The toolkit's combined release also visits each live child in list order.
    // Compare the closing and delete events, including children on both sides of a gap.
    for (const auto& c : release_window_cases) {
        if (c.window_kids[0].buffer < 0)
            continue;
        visited.clear();
        VisitedWindow first{}, last{};
        first.ops = last.ops = &ops;
        first.visited = last.visited = &visited;
        first.parent = last.parent = &root;
        root.color = root.font = root.text_handle = -1;
        const auto slots = std::size(c.children_elements);
        auto** items = static_cast<kit::Window**>(std::calloc(slots, sizeof(kit::Window*)));
        if (!items)
            std::abort();
        const auto count = static_cast<int32_t>(slots);
        root.children = {items, count, count};
        auto child_for = [&](int buffer) -> kit::Window* {
            if (buffer == release_window_first)
                return &first;
            if (buffer == release_window_last)
                return &last;
            return nullptr;
        };
        for (size_t i = 0; i < slots; ++i)
            items[i] = child_for(c.children_elements[i].buffer);
        kit::window_release(&root);
        std::vector<kit::Window*> expected;
        for (const auto& call :
             std::span(release_window_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == release_window_calls_notify ||
                call.called == release_window_calls_destroy)
                expected.push_back(child_for(call.arguments[0].buffer));
        }
        OA_CHECK(visited == expected);
        OA_CHECK(!root.children.items && !root.children.count && !root.children.capacity);
    }
    kit::services_install(saved);
}

void check_lifetime() {
    kit::ColorService colors{};
    kit::FontService fonts{};
    kit::TextService texts{};
    kit::Services services{};
    services.colors = &colors;
    services.fonts = &fonts;
    services.texts = &texts;
    const auto saved = kit::services_install(services);
    colors.create = [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        const auto& call =
            static_cast<Calls<InitializeCall>*>(context)->take(initialize_calls_color);
        OA_CHECK(r == call.arguments[0].offset && g == call.arguments[1].offset);
        OA_CHECK(b == call.arguments[2].offset && a == call.arguments[3].offset);
        return static_cast<int32_t>(call.result.offset);
    };
    for (const auto& c : initialize_cases) {
        const auto expected = changed(KingdomsWindow{}, c, initialize_changes, initialize_window);
        Calls<InitializeCall> calls{
            std::span(initialize_calls).subspan(c.first_call, c.call_count)
        };
        for (int i = 0; i < 3; ++i) {
            OA_CHECK(calls.take(initialize_calls_grow).arguments[2].offset == expected.state_count);
        }
        colors.self = &calls;
        kit::Window w{};
        kit::window_init(&w, &kit::k_window_ops);
        OA_CHECK(calls.remaining.empty());
        OA_CHECK(w.visible == expected.enabled && w.focusable == expected.hittable);
        OA_CHECK(
            w.color == expected.brush_id && w.cursor == expected.cursor_id &&
            w.font == expected.font_id
        );
        OA_CHECK(
            w.states.count == expected.state_count && w.states.current == expected.state_index
        );
        OA_CHECK(
            w.text_handle == expected.help_text &&
            w.reserved_after_text_handle == expected.write_children
        );
        kit::window_release(&w);
        OA_CHECK(!w.states.images && !w.states.texts && !w.states.sounds);
    }
    for (const auto& c : resize_cases) {
        kit::Window w{};
        w.states.count = c.window_count;
        const auto expected = changed(KingdomsWindow{}, c, resize_changes, resize_window);
        kit::window_set_state_count(&w, c.count);
        OA_CHECK(w.states.count == expected.state_count);
        const int32_t* lists[] = {w.states.images, w.states.texts, w.states.sounds};
        for (size_t i = 0; i < c.call_count; ++i) {
            const auto& call = resize_calls[c.first_call + i];
            OA_CHECK(lists[i] != nullptr && call.arguments[2].offset == w.states.count);
        }
        kit::window_release(&w);
    }
    colors.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ReleaseCall>*>(context)
                ->take(release_calls_color)
                .arguments[0]
                .offset == id
        );
    };
    fonts.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ReleaseCall>*>(context)
                ->take(release_calls_font)
                .arguments[0]
                .offset == id
        );
    };
    texts.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ReleaseCall>*>(context)
                ->take(release_calls_help)
                .arguments[0]
                .offset == id
        );
    };
    for (const auto& c : release_cases) {
        Calls<ReleaseCall> calls{std::span(release_calls).subspan(c.first_call, c.call_count)};
        colors.self = fonts.self = texts.self = &calls;
        kit::Window w{};
        KingdomsWindow before{};
        w.color = before.brush_id = c.window_color;
        w.font = before.font_id = c.window_font;
        w.text_handle = before.help_text = c.window_help;
        const auto expected = changed(before, c, release_changes, release_window);
        kit::window_release(&w);
        OA_CHECK(
            w.color == expected.brush_id && w.font == expected.font_id &&
            w.text_handle == expected.help_text
        );
        for (const auto& call : calls.remaining) {
            OA_CHECK(call.called == release_calls_free && call.arguments[0].offset == 0);
        }
        OA_CHECK(
            w.states.images == nullptr && w.states.texts == nullptr && w.states.sounds == nullptr &&
            w.children.items == nullptr
        );
    }
    kit::services_install(saved);
}
#endif
} // namespace

int main() {
    check_image_info();
    check_windows();
    check_detach();
    check_release();
    check_descendants();
    check_motion();
    check_frames();
#if OA_GUI_TOOLKIT_TESTS
    check_names();
    check_menu_names();
    check_states();
    check_record_geometry();
    check_geometry();
    check_services();
    check_record_children();
    check_record_rows();
    check_walks();
    check_unlink();
    check_lifetime();
#endif
    return oa::test::check_exit_status();
}
