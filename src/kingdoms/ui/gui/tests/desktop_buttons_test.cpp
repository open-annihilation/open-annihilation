// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop routing and teardown, button events, state rows and stream boundaries.
#include "oa/kingdoms/ui/gui/desktop_buttons.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <sstream>
#include <string>
#include <type_traits>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set yxnswpvvpx, 3 cases. Do not edit by hand.
enum AnimUpBuffer : int8_t { anim_up_button, anim_up_table, anim_up_msg };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnimUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnimUpCase {
    const char* name{};
    AnimUpRef self{};
    AnimUpRef message{};
    AnimUpRef button_calls{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into anim_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AnimUpCase anim_up_cases[] = {
    {"handled", {anim_up_button, 0}, {anim_up_msg, 0}, {anim_up_table, 0}, 517, 17, 54, 1u, 0, 1},
    {"ignored", {anim_up_button, 0}, {anim_up_msg, 0}, {anim_up_table, 0}, 517, 17, 54, 0u, 1, 1},
    {"absent", {anim_up_button, 0}, {-1, 0}, {anim_up_table, 0}, 517, 17, 54, 1u, 2, 1},
};

enum AnimUpCalled : uint8_t { anim_up_calls_forward };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AnimUpCall {
    AnimUpCalled called{};
    uint8_t argument_count{};
    AnimUpRef arguments[2]{};
    AnimUpRef result{};
};

inline constexpr AnimUpCall anim_up_calls[] = {
    {anim_up_calls_forward, 2, {{anim_up_button, 0}, {anim_up_msg, 0}}, {-1, 1}},
    {anim_up_calls_forward, 2, {{anim_up_button, 0}, {anim_up_msg, 0}}, {-1, 256}},
    {anim_up_calls_forward, 2, {{anim_up_button, 0}, {-1, 0}}, {-1, 1}},
};

// End of reference cases yxnswpvvpx.
// Reference cases, generated: set ppnnmrjsvy, 5 cases. Do not edit by hand.
enum ButtonClassBuffer : int8_t { button_class_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonClassCase {
    const char* name{};
    ButtonClassRef label{};
    uint8_t result{};
};

inline constexpr ButtonClassCase button_class_cases[] = {
    {"Button", {button_class_text, 0}, 1u},
    {"button", {button_class_text, 0}, 0u},
    {"Buttons", {button_class_text, 0}, 0u},
    {"RadioButton", {button_class_text, 0}, 0u},
    {"absent", {-1, 0}, 0u},
};

// End of reference cases ppnnmrjsvy.
// Reference cases, generated: set swthrqjthj, 7 cases. Do not edit by hand.
enum ButtonIndexBuffer : int8_t { button_index_button, button_index_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonIndexCase {
    const char* name{};
    ButtonIndexRef self{};
    ButtonIndexRef label{};
    int32_t button_count{};
    int32_t result{};
};

inline constexpr ButtonIndexCase button_index_cases[] = {
    {"Disabled", {button_index_button, 0}, {button_index_text, 0}, 3, 0},
    {"Pressed", {button_index_button, 0}, {button_index_text, 0}, 3, 1},
    {"Unpressed", {button_index_button, 0}, {button_index_text, 0}, 3, 2},
    {"pressed", {button_index_button, 0}, {button_index_text, 0}, 3, -1},
    {"Unpressed", {button_index_button, 0}, {button_index_text, 0}, 2, -1},
    {"Disabled", {button_index_button, 0}, {button_index_text, 0}, 0, -1},
    {"absent", {button_index_button, 0}, {-1, 0}, 3, -1},
};

// End of reference cases swthrqjthj.
// Reference cases, generated: set ynkhjzmjww, 2 cases. Do not edit by hand.
enum ButtonLoadFromStreamBuffer : int8_t {
    button_load_from_stream_widget,
    button_load_from_stream_source,
    button_load_from_stream_other
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonLoadFromStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonLoadFromStreamCase {
    const char* name{};
    ButtonLoadFromStreamRef button{};
    ButtonLoadFromStreamRef stream{};
    ButtonLoadFromStreamRef result{};
    /// Index into button_load_from_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonLoadFromStreamCase button_load_from_stream_cases[] = {
    {"reads then loads the same stream",
     {button_load_from_stream_widget, 0},
     {button_load_from_stream_source, 0},
     {button_load_from_stream_widget, 0},
     0,
     2},
    {"read return is ignored",
     {button_load_from_stream_widget, 0},
     {button_load_from_stream_source, 0},
     {button_load_from_stream_widget, 0},
     2,
     2},
};

enum ButtonLoadFromStreamCalled : uint8_t {
    button_load_from_stream_calls_read_integer,
    button_load_from_stream_calls_load_gadget
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonLoadFromStreamCall {
    ButtonLoadFromStreamCalled called{};
    uint8_t argument_count{};
    ButtonLoadFromStreamRef arguments[2]{};
    ButtonLoadFromStreamRef result{};
};

inline constexpr ButtonLoadFromStreamCall button_load_from_stream_calls[] = {
    {button_load_from_stream_calls_read_integer,
     2,
     {{button_load_from_stream_source, 0}, {-2, 0}},
     {-1, 0}},
    {button_load_from_stream_calls_load_gadget,
     2,
     {{button_load_from_stream_widget, 0}, {button_load_from_stream_source, 0}},
     {-1, 99}},
    {button_load_from_stream_calls_read_integer,
     2,
     {{button_load_from_stream_source, 0}, {-2, 0}},
     {button_load_from_stream_other, 0}},
    {button_load_from_stream_calls_load_gadget,
     2,
     {{button_load_from_stream_widget, 0}, {button_load_from_stream_source, 0}},
     {-1, 99}},
};

// End of reference cases ynkhjzmjww.
// Reference cases, generated: set mnjqmhjqjg, 7 cases. Do not edit by hand.
enum ButtonNameBuffer : int8_t { button_name_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonNameCase {
    const char* name{};
    ButtonNameRef self{};
    int32_t index{};
    int32_t button_count{};
    ButtonNameRef result{};
};

inline constexpr ButtonNameCase button_name_cases[] = {
    {"-1", {button_name_button, 0}, -1, 3, {-1, 0}},
    {"0", {button_name_button, 0}, 0, 3, {-3, 0}},
    {"1", {button_name_button, 0}, 1, 3, {-3, 0}},
    {"2", {button_name_button, 0}, 2, 3, {-3, 0}},
    {"3", {button_name_button, 0}, 3, 3, {-1, 0}},
    {"2", {button_name_button, 0}, 2, 2, {-1, 0}},
    {"0", {button_name_button, 0}, 0, 0, {-1, 0}},
};

// End of reference cases mnjqmhjqjg.
// Reference cases, generated: set zptktvrrtm, 6 cases. Do not edit by hand.
enum ButtonReleaseBuffer : int8_t {
    button_release_button,
    button_release_table,
    button_release_parent,
    button_release_ptable,
    button_release_sounds,
    button_release_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonReleaseCase {
    const char* name{};
    ButtonReleaseRef self{};
    ButtonReleaseRef msg_ref{};
    ButtonReleaseRef button_calls{};
    ButtonReleaseRef button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    ButtonReleaseRef button_sounds{};
    ButtonReleaseRef parent_calls{};
    int32_t sounds_handles[4]{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into button_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonReleaseCase button_release_cases[] = {
    {"pressed 1, released inside",
     {button_release_button, 0},
     {button_release_msg, 0},
     {button_release_table, 0},
     {button_release_parent, 0},
     1,
     5,
     {button_release_sounds, 0},
     {button_release_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     1u,
     0,
     1,
     0,
     4},
    {"state 3 is not pressed",
     {button_release_button, 0},
     {button_release_msg, 0},
     {button_release_table, 0},
     {button_release_parent, 0},
     3,
     5,
     {button_release_sounds, 0},
     {button_release_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     1u,
     1,
     0,
     4,
     1},
    {"pressed 1, released outside",
     {button_release_button, 0},
     {button_release_msg, 0},
     {button_release_table, 0},
     {button_release_parent, 0},
     1,
     5,
     {button_release_sounds, 0},
     {button_release_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     1u,
     1,
     1,
     5,
     2},
    {"absent",
     {button_release_button, 0},
     {-1, 0},
     {button_release_table, 0},
     {button_release_parent, 0},
     1,
     5,
     {button_release_sounds, 0},
     {button_release_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     0u,
     2,
     0,
     7,
     0},
    {"disabled",
     {button_release_button, 0},
     {button_release_msg, 0},
     {button_release_table, 0},
     {button_release_parent, 0},
     0,
     5,
     {button_release_sounds, 0},
     {button_release_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     1u,
     2,
     0,
     7,
     1},
    {"low byte miss",
     {button_release_button, 0},
     {button_release_msg, 0},
     {button_release_table, 0},
     {button_release_parent, 0},
     1,
     5,
     {button_release_sounds, 0},
     {button_release_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     1u,
     2,
     1,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonReleaseChange button_release_changes[] = {
    {button_release_button, 60, 0x02},
    {button_release_button, 60, 0x02},
    {button_release_button, 60, 0x02},
};

enum ButtonReleaseCalled : uint8_t {
    button_release_calls_release_capture,
    button_release_calls_contains,
    button_release_calls_play_sound,
    button_release_calls_parent_notify
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonReleaseCall {
    ButtonReleaseCalled called{};
    uint8_t argument_count{};
    ButtonReleaseRef arguments[3]{};
    ButtonReleaseRef result{};
};

inline constexpr ButtonReleaseCall button_release_calls[] = {
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_contains, 3, {{button_release_button, 0}, {-1, 11}, {-1, 12}}, {-1, 1}},
    {button_release_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_release_calls_parent_notify, 2, {{button_release_parent, 0}, {-2, 0}}, {-1, 0}},
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_contains, 3, {{button_release_button, 0}, {-1, 11}, {-1, 12}}, {-1, 0}},
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_contains, 3, {{button_release_button, 0}, {-1, 11}, {-1, 12}}, {-1, 256}},
};

// End of reference cases zptktvrrtm.
// Reference cases, generated: set gsjqnntswq, 5 cases. Do not edit by hand.
enum ButtonWriteToStreamBuffer : int8_t {
    button_write_to_stream_widget,
    button_write_to_stream_source,
    button_write_to_stream_adjust,
    button_write_to_stream_buf,
    button_write_to_stream_bufcalls,
    button_write_to_stream_mark_stream
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonWriteToStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonWriteToStreamCase {
    const char* name{};
    ButtonWriteToStreamRef button{};
    ButtonWriteToStreamRef stream{};
    uint32_t source_state{};
    uint32_t result{};
    /// Index into button_write_to_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonWriteToStreamCase button_write_to_stream_cases[] = {
    {"state 0 position holds",
     {button_write_to_stream_widget, 0},
     {button_write_to_stream_source, 0},
     0u,
     60u,
     0,
     5},
    {"state 0 position full",
     {button_write_to_stream_widget, 0},
     {button_write_to_stream_source, 0},
     0u,
     60u,
     5,
     6},
    {"state 2 skips the buffer",
     {button_write_to_stream_widget, 0},
     {button_write_to_stream_source, 0},
     2u,
     60u,
     11,
     4},
    {"state 4 skips the buffer",
     {button_write_to_stream_widget, 0},
     {button_write_to_stream_source, 0},
     4u,
     60u,
     15,
     4},
    {"low byte 255 is not full",
     {button_write_to_stream_widget, 0},
     {button_write_to_stream_source, 0},
     0u,
     60u,
     19,
     5},
};

enum ButtonWriteToStreamCalled : uint8_t {
    button_write_to_stream_calls_write_integer,
    button_write_to_stream_calls_write_mark,
    button_write_to_stream_calls_write_byte,
    button_write_to_stream_calls_position,
    button_write_to_stream_calls_report_state,
    button_write_to_stream_calls_write_gadget
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonWriteToStreamCall {
    ButtonWriteToStreamCalled called{};
    uint8_t argument_count{};
    ButtonWriteToStreamRef arguments[3]{};
    ButtonWriteToStreamRef result{};
};

inline constexpr ButtonWriteToStreamCall button_write_to_stream_calls[] = {
    {button_write_to_stream_calls_write_integer,
     2,
     {{button_write_to_stream_source, 0}, {-1, 1}},
     {button_write_to_stream_source, 0}},
    {button_write_to_stream_calls_write_mark,
     2,
     {{button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {button_write_to_stream_calls_write_byte,
     2,
     {{button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {button_write_to_stream_calls_position, 1, {{button_write_to_stream_buf, 0}}, {-1, 0}},
    {button_write_to_stream_calls_write_gadget,
     2,
     {{button_write_to_stream_widget, 0}, {button_write_to_stream_source, 0}},
     {-1, 60}},
    {button_write_to_stream_calls_write_integer,
     2,
     {{button_write_to_stream_source, 0}, {-1, 1}},
     {button_write_to_stream_source, 0}},
    {button_write_to_stream_calls_write_mark,
     2,
     {{button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {button_write_to_stream_calls_write_byte,
     2,
     {{button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {button_write_to_stream_calls_position, 1, {{button_write_to_stream_buf, 0}}, {-1, 4294967295}},
    {button_write_to_stream_calls_report_state,
     3,
     {{button_write_to_stream_source, 0}, {-1, 4}, {-1, 0}},
     {-1, 0}},
    {button_write_to_stream_calls_write_gadget,
     2,
     {{button_write_to_stream_widget, 0}, {button_write_to_stream_source, 0}},
     {-1, 60}},
    {button_write_to_stream_calls_write_integer,
     2,
     {{button_write_to_stream_source, 0}, {-1, 1}},
     {button_write_to_stream_source, 0}},
    {button_write_to_stream_calls_write_mark,
     2,
     {{button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {button_write_to_stream_calls_write_byte,
     2,
     {{button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {button_write_to_stream_calls_write_gadget,
     2,
     {{button_write_to_stream_widget, 0}, {button_write_to_stream_source, 0}},
     {-1, 60}},
    {button_write_to_stream_calls_write_integer,
     2,
     {{button_write_to_stream_source, 0}, {-1, 1}},
     {button_write_to_stream_source, 0}},
    {button_write_to_stream_calls_write_mark,
     2,
     {{button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {button_write_to_stream_calls_write_byte,
     2,
     {{button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {button_write_to_stream_calls_write_gadget,
     2,
     {{button_write_to_stream_widget, 0}, {button_write_to_stream_source, 0}},
     {-1, 60}},
    {button_write_to_stream_calls_write_integer,
     2,
     {{button_write_to_stream_source, 0}, {-1, 1}},
     {button_write_to_stream_source, 0}},
    {button_write_to_stream_calls_write_mark,
     2,
     {{button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {button_write_to_stream_calls_write_byte,
     2,
     {{button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {button_write_to_stream_calls_position, 1, {{button_write_to_stream_buf, 0}}, {-1, 255}},
    {button_write_to_stream_calls_write_gadget,
     2,
     {{button_write_to_stream_widget, 0}, {button_write_to_stream_source, 0}},
     {-1, 60}},
};

// End of reference cases gsjqnntswq.
// Reference cases, generated: set krnxvrxwsk, 4 cases. Do not edit by hand.
enum CaptureBuffer : int8_t {
    capture_desk,
    capture_slots,
    capture_window_a,
    capture_window_b,
    capture_table,
    capture_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CaptureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CaptureCase {
    const char* name{};
    CaptureRef desktop{};
    CaptureRef target{};
    CaptureRef desk_focus{};
    CaptureRef desk_capture{};
    CaptureRef desk_hover{};
    CaptureRef desk_begin{};
    CaptureRef desk_end{};
    CaptureRef slots_items[3]{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    /// Index into capture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CaptureCase capture_cases[] = {
    {"swap",
     {capture_desk, 0},
     {capture_window_b, 0},
     {-1, 0},
     {capture_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     0,
     1},
    {"keep",
     {capture_desk, 0},
     {capture_window_b, 0},
     {-1, 0},
     {capture_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     1,
     0},
    {"clear",
     {capture_desk, 0},
     {-1, 0},
     {-1, 0},
     {capture_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     1,
     2},
    {"first",
     {capture_desk, 0},
     {capture_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     3,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CaptureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CaptureChange capture_changes[] = {
    {capture_desk, 21, 0x13},
    {capture_desk, 21, 0x00},
    {capture_desk, 23, 0x00},
    {capture_desk, 21, 0x13},
    {capture_desk, 23, 0x38},
};

// End of reference cases krnxvrxwsk.
// Reference cases, generated: set shmvmvgwhq, 5 cases. Do not edit by hand.
enum ChildAtBuffer : int8_t {
    child_at_desk,
    child_at_slots,
    child_at_window_a,
    child_at_window_b,
    child_at_table,
    child_at_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChildAtRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChildAtCase {
    const char* name{};
    ChildAtRef desktop{};
    int32_t x{};
    int32_t y{};
    ChildAtRef desk_focus{};
    ChildAtRef desk_capture{};
    ChildAtRef desk_hover{};
    ChildAtRef desk_begin{};
    ChildAtRef desk_end{};
    ChildAtRef slots_items[3]{};
    ChildAtRef window_a_calls{};
    ChildAtRef window_b_calls{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    ChildAtRef result{};
    /// Index into child_at_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChildAtCase child_at_cases[] = {
    {"none",
     {child_at_desk, 0},
     13,
     -7,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {child_at_table, 0},
     {child_at_table, 0},
     0,
     0,
     0,
     {-1, 0},
     0,
     0},
    {"hole",
     {child_at_desk, 0},
     13,
     -7,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {child_at_slots, 0},
     {child_at_slots, 4},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {child_at_table, 0},
     {child_at_table, 0},
     0,
     0,
     0,
     {-1, 0},
     0,
     0},
    {"miss",
     {child_at_desk, 0},
     13,
     -7,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {child_at_slots, 0},
     {child_at_slots, 4},
     {{child_at_window_a, 0}, {-1, 0}, {-1, 0}},
     {child_at_table, 0},
     {child_at_table, 0},
     0,
     0,
     0,
     {-1, 0},
     0,
     1},
    {"both",
     {child_at_desk, 0},
     13,
     -7,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {child_at_slots, 0},
     {child_at_slots, 12},
     {{child_at_window_a, 0}, {-1, 0}, {child_at_window_b, 0}},
     {child_at_table, 0},
     {child_at_table, 0},
     0,
     0,
     0,
     {child_at_window_a, 0},
     1,
     2},
    {"later miss",
     {child_at_desk, 0},
     13,
     -7,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {child_at_slots, 0},
     {child_at_slots, 8},
     {{child_at_window_a, 0}, {child_at_window_b, 0}, {-1, 0}},
     {child_at_table, 0},
     {child_at_table, 0},
     0,
     0,
     0,
     {child_at_window_a, 0},
     3,
     2},
};

enum ChildAtCalled : uint8_t { child_at_calls_child };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChildAtCall {
    ChildAtCalled called{};
    uint8_t argument_count{};
    ChildAtRef arguments[3]{};
    ChildAtRef result{};
};

inline constexpr ChildAtCall child_at_calls[] = {
    {child_at_calls_child, 3, {{child_at_window_a, 0}, {-1, 13}, {-1, 4294967289}}, {-1, 0}},
    {child_at_calls_child,
     3,
     {{child_at_window_a, 0}, {-1, 13}, {-1, 4294967289}},
     {child_at_window_b, 0}},
    {child_at_calls_child,
     3,
     {{child_at_window_b, 0}, {-1, 13}, {-1, 4294967289}},
     {child_at_window_a, 0}},
    {child_at_calls_child,
     3,
     {{child_at_window_a, 0}, {-1, 13}, {-1, 4294967289}},
     {child_at_window_a, 0}},
    {child_at_calls_child, 3, {{child_at_window_b, 0}, {-1, 13}, {-1, 4294967289}}, {-1, 0}},
};

// End of reference cases shmvmvgwhq.
// Reference cases, generated: set ztvkvjzrzt, 12 cases. Do not edit by hand.
enum DeleteOwnedObjectsBuffer : int8_t {
    delete_owned_objects_desk,
    delete_owned_objects_slots,
    delete_owned_objects_window_a,
    delete_owned_objects_window_b,
    delete_owned_objects_methods,
    delete_owned_objects_other_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DeleteOwnedObjectsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DeleteOwnedObjectsCase {
    const char* name{};
    DeleteOwnedObjectsRef desktop{};
    DeleteOwnedObjectsRef desk_begin{};
    DeleteOwnedObjectsRef desk_end{};
    DeleteOwnedObjectsRef slots_word0{};
    DeleteOwnedObjectsRef slots_word1{};
    DeleteOwnedObjectsRef slots_word2{};
    DeleteOwnedObjectsRef slots_word3{};
    DeleteOwnedObjectsRef window_a_calls{};
    DeleteOwnedObjectsRef window_b_calls{};
    /// Index into delete_owned_objects_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into delete_owned_objects_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DeleteOwnedObjectsCase delete_owned_objects_cases[] = {
    {"no list",
     {delete_owned_objects_desk, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"empty span",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"span of one byte",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 1},
     {delete_owned_objects_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"span of two bytes",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 2},
     {delete_owned_objects_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"span of three bytes",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 3},
     {delete_owned_objects_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"four empty slots",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 16},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"one window",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 4},
     {delete_owned_objects_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {-1, 0},
     0,
     2,
     0,
     3},
    {"window after an empty slot",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 12},
     {-1, 0},
     {delete_owned_objects_window_a, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {-1, 0},
     2,
     2,
     3,
     3},
    {"restart sees a cleared end",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 8},
     {delete_owned_objects_window_a, 0},
     {delete_owned_objects_window_b, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {delete_owned_objects_methods, 0},
     4,
     1,
     6,
     3},
    {"short tail",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 8},
     {delete_owned_objects_window_a, 0},
     {delete_owned_objects_window_b, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {delete_owned_objects_methods, 0},
     5,
     1,
     9,
     3},
    {"lost list",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 8},
     {delete_owned_objects_window_a, 0},
     {delete_owned_objects_window_b, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {delete_owned_objects_methods, 0},
     6,
     2,
     12,
     3},
    {"next window replaces first",
     {delete_owned_objects_desk, 0},
     {delete_owned_objects_slots, 0},
     {delete_owned_objects_slots, 8},
     {delete_owned_objects_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {delete_owned_objects_methods, 0},
     {delete_owned_objects_other_methods, 0},
     8,
     2,
     15,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DeleteOwnedObjectsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DeleteOwnedObjectsChange delete_owned_objects_changes[] = {
    {delete_owned_objects_slots, 1, 0x00},
    {delete_owned_objects_slots, 3, 0x00},
    {delete_owned_objects_slots, 5, 0x00},
    {delete_owned_objects_slots, 7, 0x00},
    {delete_owned_objects_desk, 36, 0x00},
    {delete_owned_objects_desk, 36, 0x03},
    {delete_owned_objects_desk, 33, 0x00},
    {delete_owned_objects_desk, 35, 0x00},
    {delete_owned_objects_slots, 1, 0x00},
    {delete_owned_objects_slots, 3, 0x00},
};

enum DeleteOwnedObjectsCalled : uint8_t {
    delete_owned_objects_calls_closing,
    delete_owned_objects_calls_remove,
    delete_owned_objects_calls_destroy,
    delete_owned_objects_calls_destroy_other
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DeleteOwnedObjectsCall {
    DeleteOwnedObjectsCalled called{};
    uint8_t argument_count{};
    DeleteOwnedObjectsRef arguments[2]{};
    DeleteOwnedObjectsRef result{};
};

inline constexpr DeleteOwnedObjectsCall delete_owned_objects_calls[] = {
    {delete_owned_objects_calls_closing, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_remove, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_destroy, 2, {{delete_owned_objects_window_a, 0}, {-1, 1}}, {-1, 0}},
    {delete_owned_objects_calls_closing, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_remove, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_destroy, 2, {{delete_owned_objects_window_a, 0}, {-1, 1}}, {-1, 0}},
    {delete_owned_objects_calls_closing, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_remove, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_destroy, 2, {{delete_owned_objects_window_a, 0}, {-1, 1}}, {-1, 0}},
    {delete_owned_objects_calls_closing, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_remove, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_destroy, 2, {{delete_owned_objects_window_a, 0}, {-1, 1}}, {-1, 0}},
    {delete_owned_objects_calls_closing, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_remove, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_destroy, 2, {{delete_owned_objects_window_a, 0}, {-1, 1}}, {-1, 0}},
    {delete_owned_objects_calls_closing, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_remove, 1, {{delete_owned_objects_window_a, 0}}, {-1, 0}},
    {delete_owned_objects_calls_destroy, 2, {{delete_owned_objects_window_a, 0}, {-1, 1}}, {-1, 0}},
    {delete_owned_objects_calls_closing, 1, {{delete_owned_objects_window_b, 0}}, {-1, 0}},
    {delete_owned_objects_calls_remove, 1, {{delete_owned_objects_window_b, 0}}, {-1, 0}},
    {delete_owned_objects_calls_destroy_other,
     2,
     {{delete_owned_objects_window_b, 0}, {-1, 1}},
     {-1, 0}},
};

// End of reference cases ztvkvjzrzt.
// Reference cases, generated: set xzqgzjsqkn, 3 cases. Do not edit by hand.
enum DrawAllBuffer : int8_t {
    draw_all_desk,
    draw_all_slots,
    draw_all_window_a,
    draw_all_window_b,
    draw_all_table,
    draw_all_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawAllRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawAllCase {
    const char* name{};
    DrawAllRef desktop{};
    DrawAllRef desk_focus{};
    DrawAllRef desk_capture{};
    DrawAllRef desk_hover{};
    DrawAllRef desk_begin{};
    DrawAllRef desk_end{};
    DrawAllRef slots_items[3]{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    /// Index into draw_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawAllCase draw_all_cases[] = {
    {"empty",
     {draw_all_desk, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     0,
     0},
    {"holes",
     {draw_all_desk, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {draw_all_slots, 0},
     {draw_all_slots, 12},
     {{draw_all_window_a, 0}, {-1, 0}, {draw_all_window_b, 0}},
     0,
     0,
     0,
     0,
     2},
    {"one",
     {draw_all_desk, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {draw_all_slots, 0},
     {draw_all_slots, 4},
     {{draw_all_window_b, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     2,
     1},
};

enum DrawAllCalled : uint8_t { draw_all_calls_dispatch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawAllCall {
    DrawAllCalled called{};
    uint8_t argument_count{};
    DrawAllRef arguments[2]{};
    DrawAllRef result{};
};

inline constexpr DrawAllCall draw_all_calls[] = {
    {draw_all_calls_dispatch, 2, {{draw_all_window_a, 0}, {-2, 0}}, {-1, 0}},
    {draw_all_calls_dispatch, 2, {{draw_all_window_b, 0}, {-2, 0}}, {-1, 1}},
    {draw_all_calls_dispatch, 2, {{draw_all_window_b, 0}, {-2, 0}}, {-1, 1}},
};

// End of reference cases xzqgzjsqkn.
// Reference cases, generated: set msmnjzmstt, 4 cases. Do not edit by hand.
enum FocusBuffer : int8_t {
    focus_desk,
    focus_slots,
    focus_window_a,
    focus_window_b,
    focus_table,
    focus_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FocusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FocusCase {
    const char* name{};
    FocusRef desktop{};
    FocusRef target{};
    FocusRef desk_focus{};
    FocusRef desk_capture{};
    FocusRef desk_hover{};
    FocusRef desk_begin{};
    FocusRef desk_end{};
    FocusRef slots_items[3]{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    /// Index into focus_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FocusCase focus_cases[] = {
    {"swap",
     {focus_desk, 0},
     {focus_window_b, 0},
     {focus_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     0,
     1,
     0,
     2},
    {"keep",
     {focus_desk, 0},
     {focus_window_b, 0},
     {focus_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     1,
     0,
     2,
     0},
    {"clear",
     {focus_desk, 0},
     {-1, 0},
     {focus_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     1,
     2,
     2,
     1},
    {"first",
     {focus_desk, 0},
     {focus_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     0,
     0,
     0,
     3,
     2,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FocusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FocusChange focus_changes[] = {
    {focus_desk, 17, 0x13},
    {focus_desk, 17, 0x00},
    {focus_desk, 19, 0x00},
    {focus_desk, 17, 0x13},
    {focus_desk, 19, 0x38},
};

enum FocusCalled : uint8_t { focus_calls_dispatch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FocusCall {
    FocusCalled called{};
    uint8_t argument_count{};
    FocusRef arguments[2]{};
    FocusRef result{};
};

inline constexpr FocusCall focus_calls[] = {
    {focus_calls_dispatch, 2, {{focus_window_a, 0}, {-2, 0}}, {-1, 1}},
    {focus_calls_dispatch, 2, {{focus_window_b, 0}, {-2, 0}}, {-1, 1}},
    {focus_calls_dispatch, 2, {{focus_window_a, 0}, {-2, 0}}, {-1, 1}},
    {focus_calls_dispatch, 2, {{focus_window_b, 0}, {-2, 0}}, {-1, 1}},
};

// End of reference cases msmnjzmstt.
// Reference cases, generated: set ynmhtzykww, 11 cases. Do not edit by hand.
enum LastWindowHitBuffer : int8_t {
    last_window_hit_desk,
    last_window_hit_slots,
    last_window_hit_window_a,
    last_window_hit_window_b,
    last_window_hit_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LastWindowHitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LastWindowHitCase {
    const char* name{};
    LastWindowHitRef desktop{};
    int32_t x{};
    int32_t y{};
    LastWindowHitRef desk_begin{};
    LastWindowHitRef desk_end{};
    LastWindowHitRef slots_word0{};
    LastWindowHitRef slots_word1{};
    LastWindowHitRef slots_word2{};
    LastWindowHitRef slots_word3{};
    LastWindowHitRef window_a_calls{};
    LastWindowHitRef window_b_calls{};
    uint32_t methods_destroy_entry{};
    LastWindowHitRef result{};
    /// Index into last_window_hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LastWindowHitCase last_window_hit_cases[] = {
    {"empty",
     {last_window_hit_desk, 0},
     11,
     37,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0},
    {"null window",
     {last_window_hit_desk, 0},
     11,
     37,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 4},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 37},
     0,
     0},
    {"null then miss",
     {last_window_hit_desk, 0},
     11,
     37,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 8},
     {-1, 0},
     {last_window_hit_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 37},
     0,
     1},
    {"one miss",
     {last_window_hit_desk, 0},
     11,
     37,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 4},
     {last_window_hit_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     1,
     1},
    {"null at another height",
     {last_window_hit_desk, 0},
     11,
     83,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 4},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 83},
     2,
     0},
    {"null at zero height",
     {last_window_hit_desk, 0},
     11,
     0,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 4},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     2,
     0},
    {"null then hit",
     {last_window_hit_desk, 0},
     11,
     37,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 8},
     {-1, 0},
     {last_window_hit_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {last_window_hit_window_b, 0},
     2,
     1},
    {"last hit wins",
     {last_window_hit_desk, 0},
     11,
     37,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 12},
     {last_window_hit_window_a, 0},
     {-1, 0},
     {last_window_hit_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {last_window_hit_window_b, 0},
     3,
     2},
    {"hit then miss",
     {last_window_hit_desk, 0},
     11,
     37,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 8},
     {last_window_hit_window_a, 0},
     {last_window_hit_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {last_window_hit_window_a, 0},
     5,
     2},
    {"first miss then hole",
     {last_window_hit_desk, 0},
     11,
     37,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 8},
     {last_window_hit_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     7,
     1},
    {"negative height",
     {last_window_hit_desk, 0},
     11,
     -3,
     {last_window_hit_slots, 0},
     {last_window_hit_slots, 4},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 4294967293},
     8,
     0},
};

enum LastWindowHitCalled : uint8_t { last_window_hit_calls_hit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LastWindowHitCall {
    LastWindowHitCalled called{};
    uint8_t argument_count{};
    LastWindowHitRef arguments[3]{};
    LastWindowHitRef result{};
};

inline constexpr LastWindowHitCall last_window_hit_calls[] = {
    {last_window_hit_calls_hit, 3, {{last_window_hit_window_b, 0}, {-1, 11}, {-1, 37}}, {-1, 0}},
    {last_window_hit_calls_hit, 3, {{last_window_hit_window_a, 0}, {-1, 11}, {-1, 37}}, {-1, 0}},
    {last_window_hit_calls_hit,
     3,
     {{last_window_hit_window_b, 0}, {-1, 11}, {-1, 37}},
     {last_window_hit_window_b, 0}},
    {last_window_hit_calls_hit,
     3,
     {{last_window_hit_window_a, 0}, {-1, 11}, {-1, 37}},
     {last_window_hit_window_a, 0}},
    {last_window_hit_calls_hit,
     3,
     {{last_window_hit_window_b, 0}, {-1, 11}, {-1, 37}},
     {last_window_hit_window_b, 0}},
    {last_window_hit_calls_hit,
     3,
     {{last_window_hit_window_a, 0}, {-1, 11}, {-1, 37}},
     {last_window_hit_window_a, 0}},
    {last_window_hit_calls_hit, 3, {{last_window_hit_window_b, 0}, {-1, 11}, {-1, 37}}, {-1, 0}},
    {last_window_hit_calls_hit, 3, {{last_window_hit_window_a, 0}, {-1, 11}, {-1, 37}}, {-1, 0}},
};

// End of reference cases ynmhtzykww.
// Reference cases, generated: set tsnvrtnwnw, 10 cases. Do not edit by hand.
enum MoveBuffer : int8_t { move_msg };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveCase {
    const char* name{};
    MoveRef message{};
    int32_t msg_code{};
    uint8_t result{};
};

inline constexpr MoveCase move_cases[] = {
    {"absent", {-1, 0}, 0, 0u},
    {"-1", {move_msg, 0}, -1, 0u},
    {"6", {move_msg, 0}, 6, 0u},
    {"511", {move_msg, 0}, 511, 0u},
    {"512", {move_msg, 0}, 512, 1u},
    {"513", {move_msg, 0}, 513, 0u},
    {"517", {move_msg, 0}, 517, 0u},
    {"521", {move_msg, 0}, 521, 0u},
    {"522", {move_msg, 0}, 522, 0u},
    {"65536", {move_msg, 0}, 65536, 0u},
};

// End of reference cases tsnvrtnwnw.
// Reference cases, generated: set krngtkgymk, 2 cases. Do not edit by hand.
enum NotifyClickBuffer : int8_t {
    notify_click_button,
    notify_click_table,
    notify_click_parent,
    notify_click_ptable,
    notify_click_sounds,
    notify_click_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NotifyClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NotifyClickCase {
    const char* name{};
    NotifyClickRef self{};
    NotifyClickRef button_calls{};
    NotifyClickRef button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    NotifyClickRef button_sounds{};
    NotifyClickRef parent_calls{};
    int32_t sounds_handles[4]{};
    int32_t msg_x{};
    int32_t msg_y{};
    /// Index into notify_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NotifyClickCase notify_click_cases[] = {
    {"parent",
     {notify_click_button, 0},
     {notify_click_table, 0},
     {notify_click_parent, 0},
     1,
     5,
     {notify_click_sounds, 0},
     {notify_click_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     0,
     2},
    {"no parent",
     {notify_click_button, 0},
     {notify_click_table, 0},
     {-1, 0},
     1,
     5,
     {notify_click_sounds, 0},
     {notify_click_ptable, 0},
     {70, 71, 72, 73},
     11,
     12,
     2,
     1},
};

enum NotifyClickCalled : uint8_t {
    notify_click_calls_play_sound,
    notify_click_calls_parent_notify
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NotifyClickCall {
    NotifyClickCalled called{};
    uint8_t argument_count{};
    NotifyClickRef arguments[2]{};
    NotifyClickRef result{};
};

inline constexpr NotifyClickCall notify_click_calls[] = {
    {notify_click_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {notify_click_calls_parent_notify, 2, {{notify_click_parent, 0}, {-2, 0}}, {-1, 0}},
    {notify_click_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
};

// End of reference cases krngtkgymk.
// Reference cases, generated: set ytqjpmhknx, 10 cases. Do not edit by hand.
enum PointerBuffer : int8_t { pointer_msg };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PointerCase {
    const char* name{};
    PointerRef message{};
    int32_t msg_code{};
    uint8_t result{};
};

inline constexpr PointerCase pointer_cases[] = {
    {"absent", {-1, 0}, 0, 0u},
    {"-1", {pointer_msg, 0}, -1, 0u},
    {"6", {pointer_msg, 0}, 6, 0u},
    {"511", {pointer_msg, 0}, 511, 0u},
    {"512", {pointer_msg, 0}, 512, 0u},
    {"513", {pointer_msg, 0}, 513, 1u},
    {"517", {pointer_msg, 0}, 517, 1u},
    {"521", {pointer_msg, 0}, 521, 1u},
    {"522", {pointer_msg, 0}, 522, 0u},
    {"65536", {pointer_msg, 0}, 65536, 0u},
};

// End of reference cases ytqjpmhknx.
// Reference cases, generated: set nytqywrnrn, 2 cases. Do not edit by hand.
enum RadioButtonLoadFromStreamBuffer : int8_t {
    radio_button_load_from_stream_widget,
    radio_button_load_from_stream_source,
    radio_button_load_from_stream_other
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioButtonLoadFromStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioButtonLoadFromStreamCase {
    const char* name{};
    RadioButtonLoadFromStreamRef button{};
    RadioButtonLoadFromStreamRef stream{};
    RadioButtonLoadFromStreamRef result{};
    /// Index into radio_button_load_from_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioButtonLoadFromStreamCase radio_button_load_from_stream_cases[] = {
    {"reads then loads the same stream",
     {radio_button_load_from_stream_widget, 0},
     {radio_button_load_from_stream_source, 0},
     {radio_button_load_from_stream_widget, 0},
     0,
     2},
    {"read return is ignored",
     {radio_button_load_from_stream_widget, 0},
     {radio_button_load_from_stream_source, 0},
     {radio_button_load_from_stream_widget, 0},
     2,
     2},
};

enum RadioButtonLoadFromStreamCalled : uint8_t {
    radio_button_load_from_stream_calls_read_integer,
    radio_button_load_from_stream_calls_load_gadget
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioButtonLoadFromStreamCall {
    RadioButtonLoadFromStreamCalled called{};
    uint8_t argument_count{};
    RadioButtonLoadFromStreamRef arguments[2]{};
    RadioButtonLoadFromStreamRef result{};
};

inline constexpr RadioButtonLoadFromStreamCall radio_button_load_from_stream_calls[] = {
    {radio_button_load_from_stream_calls_read_integer,
     2,
     {{radio_button_load_from_stream_source, 0}, {-2, 0}},
     {-1, 0}},
    {radio_button_load_from_stream_calls_load_gadget,
     2,
     {{radio_button_load_from_stream_widget, 0}, {radio_button_load_from_stream_source, 0}},
     {-1, 99}},
    {radio_button_load_from_stream_calls_read_integer,
     2,
     {{radio_button_load_from_stream_source, 0}, {-2, 0}},
     {radio_button_load_from_stream_other, 0}},
    {radio_button_load_from_stream_calls_load_gadget,
     2,
     {{radio_button_load_from_stream_widget, 0}, {radio_button_load_from_stream_source, 0}},
     {-1, 99}},
};

// End of reference cases nytqywrnrn.
// Reference cases, generated: set gpznshwwrr, 5 cases. Do not edit by hand.
enum RadioButtonWriteToStreamBuffer : int8_t {
    radio_button_write_to_stream_widget,
    radio_button_write_to_stream_source,
    radio_button_write_to_stream_adjust,
    radio_button_write_to_stream_buf,
    radio_button_write_to_stream_bufcalls,
    radio_button_write_to_stream_mark_stream
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioButtonWriteToStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioButtonWriteToStreamCase {
    const char* name{};
    RadioButtonWriteToStreamRef button{};
    RadioButtonWriteToStreamRef stream{};
    uint32_t source_state{};
    uint32_t result{};
    /// Index into radio_button_write_to_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioButtonWriteToStreamCase radio_button_write_to_stream_cases[] = {
    {"state 0 position holds",
     {radio_button_write_to_stream_widget, 0},
     {radio_button_write_to_stream_source, 0},
     0u,
     60u,
     0,
     5},
    {"state 0 position full",
     {radio_button_write_to_stream_widget, 0},
     {radio_button_write_to_stream_source, 0},
     0u,
     60u,
     5,
     6},
    {"state 2 skips the buffer",
     {radio_button_write_to_stream_widget, 0},
     {radio_button_write_to_stream_source, 0},
     2u,
     60u,
     11,
     4},
    {"state 4 skips the buffer",
     {radio_button_write_to_stream_widget, 0},
     {radio_button_write_to_stream_source, 0},
     4u,
     60u,
     15,
     4},
    {"low byte 255 is not full",
     {radio_button_write_to_stream_widget, 0},
     {radio_button_write_to_stream_source, 0},
     0u,
     60u,
     19,
     5},
};

enum RadioButtonWriteToStreamCalled : uint8_t {
    radio_button_write_to_stream_calls_write_integer,
    radio_button_write_to_stream_calls_write_mark,
    radio_button_write_to_stream_calls_write_byte,
    radio_button_write_to_stream_calls_position,
    radio_button_write_to_stream_calls_report_state,
    radio_button_write_to_stream_calls_write_gadget
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioButtonWriteToStreamCall {
    RadioButtonWriteToStreamCalled called{};
    uint8_t argument_count{};
    RadioButtonWriteToStreamRef arguments[3]{};
    RadioButtonWriteToStreamRef result{};
};

inline constexpr RadioButtonWriteToStreamCall radio_button_write_to_stream_calls[] = {
    {radio_button_write_to_stream_calls_write_integer,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 1}},
     {radio_button_write_to_stream_source, 0}},
    {radio_button_write_to_stream_calls_write_mark,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_byte,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_position,
     1,
     {{radio_button_write_to_stream_buf, 0}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_gadget,
     2,
     {{radio_button_write_to_stream_widget, 0}, {radio_button_write_to_stream_source, 0}},
     {-1, 60}},
    {radio_button_write_to_stream_calls_write_integer,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 1}},
     {radio_button_write_to_stream_source, 0}},
    {radio_button_write_to_stream_calls_write_mark,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_byte,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_position,
     1,
     {{radio_button_write_to_stream_buf, 0}},
     {-1, 4294967295}},
    {radio_button_write_to_stream_calls_report_state,
     3,
     {{radio_button_write_to_stream_source, 0}, {-1, 4}, {-1, 0}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_gadget,
     2,
     {{radio_button_write_to_stream_widget, 0}, {radio_button_write_to_stream_source, 0}},
     {-1, 60}},
    {radio_button_write_to_stream_calls_write_integer,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 1}},
     {radio_button_write_to_stream_source, 0}},
    {radio_button_write_to_stream_calls_write_mark,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_byte,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_gadget,
     2,
     {{radio_button_write_to_stream_widget, 0}, {radio_button_write_to_stream_source, 0}},
     {-1, 60}},
    {radio_button_write_to_stream_calls_write_integer,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 1}},
     {radio_button_write_to_stream_source, 0}},
    {radio_button_write_to_stream_calls_write_mark,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_byte,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_gadget,
     2,
     {{radio_button_write_to_stream_widget, 0}, {radio_button_write_to_stream_source, 0}},
     {-1, 60}},
    {radio_button_write_to_stream_calls_write_integer,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 1}},
     {radio_button_write_to_stream_source, 0}},
    {radio_button_write_to_stream_calls_write_mark,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 32}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_write_byte,
     2,
     {{radio_button_write_to_stream_source, 0}, {-1, 10}},
     {-1, 0}},
    {radio_button_write_to_stream_calls_position,
     1,
     {{radio_button_write_to_stream_buf, 0}},
     {-1, 255}},
    {radio_button_write_to_stream_calls_write_gadget,
     2,
     {{radio_button_write_to_stream_widget, 0}, {radio_button_write_to_stream_source, 0}},
     {-1, 60}},
};

// End of reference cases gpznshwwrr.
// Reference cases, generated: set ppkrzjswsm, 5 cases. Do not edit by hand.
enum RadioClassBuffer : int8_t { radio_class_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioClassCase {
    const char* name{};
    RadioClassRef label{};
    uint8_t result{};
};

inline constexpr RadioClassCase radio_class_cases[] = {
    {"RadioButton", {radio_class_text, 0}, 1u},
    {"radiobutton", {radio_class_text, 0}, 0u},
    {"RadioButtons", {radio_class_text, 0}, 0u},
    {"Button", {radio_class_text, 0}, 0u},
    {"absent", {-1, 0}, 0u},
};

// End of reference cases ppkrzjswsm.
// Reference cases, generated: set mnqzzxwztn, 3 cases. Do not edit by hand.
enum RadioDownBuffer : int8_t { radio_down_button, radio_down_table, radio_down_msg };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioDownCase {
    const char* name{};
    RadioDownRef self{};
    RadioDownRef message{};
    RadioDownRef button_calls{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into radio_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioDownCase radio_down_cases[] = {
    {"handled",
     {radio_down_button, 0},
     {radio_down_msg, 0},
     {radio_down_table, 0},
     517,
     17,
     54,
     1u,
     0,
     1},
    {"ignored",
     {radio_down_button, 0},
     {radio_down_msg, 0},
     {radio_down_table, 0},
     517,
     17,
     54,
     0u,
     1,
     1},
    {"absent", {radio_down_button, 0}, {-1, 0}, {radio_down_table, 0}, 517, 17, 54, 1u, 2, 1},
};

enum RadioDownCalled : uint8_t { radio_down_calls_forward };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioDownCall {
    RadioDownCalled called{};
    uint8_t argument_count{};
    RadioDownRef arguments[2]{};
    RadioDownRef result{};
};

inline constexpr RadioDownCall radio_down_calls[] = {
    {radio_down_calls_forward, 2, {{radio_down_button, 0}, {radio_down_msg, 0}}, {-1, 1}},
    {radio_down_calls_forward, 2, {{radio_down_button, 0}, {radio_down_msg, 0}}, {-1, 256}},
    {radio_down_calls_forward, 2, {{radio_down_button, 0}, {-1, 0}}, {-1, 1}},
};

// End of reference cases mnqzzxwztn.
// Reference cases, generated: set yxshvprzhx, 5 cases. Do not edit by hand.
enum RadioFramesBuffer : int8_t {
    radio_frames_widget,
    radio_frames_row,
    radio_frames_on,
    radio_frames_off,
    radio_frames_extra,
    radio_frames_empty,
    radio_frames_mark
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioFramesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioFramesCase {
    const char* name{};
    RadioFramesRef self{};
    RadioFramesRef first{};
    RadioFramesRef second{};
    RadioFramesRef third{};
    int32_t widget_count{};
    RadioFramesRef widget_handles{};
    int32_t row_items[3]{};
    /// Index into radio_frames_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_frames_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioFramesCase radio_frames_cases[] = {
    {"three",
     {radio_frames_widget, 0},
     {radio_frames_on, 0},
     {radio_frames_off, 0},
     {radio_frames_extra, 0},
     3,
     {radio_frames_row, 0},
     {21, 22, 23},
     0,
     3,
     0,
     6},
    {"absent",
     {radio_frames_widget, 0},
     {radio_frames_on, 0},
     {radio_frames_off, 0},
     {-1, 0},
     3,
     {radio_frames_row, 0},
     {21, 22, 23},
     3,
     2,
     6,
     4},
    {"empty",
     {radio_frames_widget, 0},
     {radio_frames_on, 0},
     {radio_frames_off, 0},
     {radio_frames_empty, 0},
     3,
     {radio_frames_row, 0},
     {21, 22, 23},
     5,
     2,
     10,
     4},
    {"one byte",
     {radio_frames_widget, 0},
     {radio_frames_on, 0},
     {radio_frames_off, 0},
     {radio_frames_mark, 0},
     3,
     {radio_frames_row, 0},
     {21, 22, 23},
     7,
     3,
     14,
     6},
    {"no first pair",
     {radio_frames_widget, 0},
     {-1, 0},
     {-1, 0},
     {radio_frames_extra, 0},
     3,
     {radio_frames_row, 0},
     {21, 22, 23},
     10,
     9,
     20,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioFramesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioFramesChange radio_frames_changes[] = {
    {radio_frames_row, 0, 0x2d},  {radio_frames_row, 4, 0x2c}, {radio_frames_row, 8, 0x2b},
    {radio_frames_row, 4, 0x2c},  {radio_frames_row, 8, 0x2b}, {radio_frames_row, 4, 0x2c},
    {radio_frames_row, 8, 0x2b},  {radio_frames_row, 0, 0x2d}, {radio_frames_row, 4, 0x2c},
    {radio_frames_row, 8, 0x2b},  {radio_frames_row, 0, 0x2b}, {radio_frames_row, 4, 0xff},
    {radio_frames_row, 5, 0xff},  {radio_frames_row, 6, 0xff}, {radio_frames_row, 7, 0xff},
    {radio_frames_row, 8, 0xff},  {radio_frames_row, 9, 0xff}, {radio_frames_row, 10, 0xff},
    {radio_frames_row, 11, 0xff},
};

enum RadioFramesCalled : uint8_t { radio_frames_calls_release, radio_frames_calls_create };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioFramesCall {
    RadioFramesCalled called{};
    uint8_t argument_count{};
    RadioFramesRef arguments[2]{};
    RadioFramesRef result{};
};

inline constexpr RadioFramesCall radio_frames_calls[] = {
    {radio_frames_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_on, 0}, {-1, 18}}, {-1, 43}},
    {radio_frames_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_off, 0}, {-1, 18}}, {-1, 44}},
    {radio_frames_calls_release, 1, {{-1, 21}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_extra, 0}, {-1, 18}}, {-1, 45}},
    {radio_frames_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_on, 0}, {-1, 18}}, {-1, 43}},
    {radio_frames_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_off, 0}, {-1, 18}}, {-1, 44}},
    {radio_frames_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_on, 0}, {-1, 18}}, {-1, 43}},
    {radio_frames_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_off, 0}, {-1, 18}}, {-1, 44}},
    {radio_frames_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_on, 0}, {-1, 18}}, {-1, 43}},
    {radio_frames_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_off, 0}, {-1, 18}}, {-1, 44}},
    {radio_frames_calls_release, 1, {{-1, 21}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_mark, 0}, {-1, 18}}, {-1, 45}},
    {radio_frames_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_frames_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_frames_calls_release, 1, {{-1, 21}}, {-1, 0}},
    {radio_frames_calls_create, 2, {{radio_frames_extra, 0}, {-1, 18}}, {-1, 43}},
};

// End of reference cases yxshvprzhx.
// Reference cases, generated: set rwqkkvktjr, 7 cases. Do not edit by hand.
enum RadioIndexBuffer : int8_t { radio_index_button, radio_index_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioIndexCase {
    const char* name{};
    RadioIndexRef self{};
    RadioIndexRef label{};
    int32_t button_count{};
    int32_t result{};
};

inline constexpr RadioIndexCase radio_index_cases[] = {
    {"Disabled", {radio_index_button, 0}, {radio_index_text, 0}, 3, 0},
    {"Pressed", {radio_index_button, 0}, {radio_index_text, 0}, 3, 1},
    {"Unpressed", {radio_index_button, 0}, {radio_index_text, 0}, 3, 2},
    {"pressed", {radio_index_button, 0}, {radio_index_text, 0}, 3, -1},
    {"Unpressed", {radio_index_button, 0}, {radio_index_text, 0}, 2, -1},
    {"Disabled", {radio_index_button, 0}, {radio_index_text, 0}, 0, -1},
    {"absent", {radio_index_button, 0}, {-1, 0}, 3, -1},
};

// End of reference cases rwqkkvktjr.
// Reference cases, generated: set ppmmrmhtkm, 7 cases. Do not edit by hand.
enum RadioNameBuffer : int8_t { radio_name_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioNameCase {
    const char* name{};
    RadioNameRef self{};
    int32_t index{};
    int32_t button_count{};
    RadioNameRef result{};
};

inline constexpr RadioNameCase radio_name_cases[] = {
    {"-1", {radio_name_button, 0}, -1, 3, {-1, 0}},
    {"0", {radio_name_button, 0}, 0, 3, {-3, 0}},
    {"1", {radio_name_button, 0}, 1, 3, {-3, 0}},
    {"2", {radio_name_button, 0}, 2, 3, {-3, 0}},
    {"3", {radio_name_button, 0}, 3, 3, {-1, 0}},
    {"2", {radio_name_button, 0}, 2, 2, {-1, 0}},
    {"0", {radio_name_button, 0}, 0, 0, {-1, 0}},
};

// End of reference cases ppmmrmhtkm.
// Reference cases, generated: set kypnsspzrz, 4 cases. Do not edit by hand.
enum RadioTextBuffer : int8_t {
    radio_text_widget,
    radio_text_row,
    radio_text_on,
    radio_text_off,
    radio_text_extra,
    radio_text_empty,
    radio_text_mark
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioTextCase {
    const char* name{};
    RadioTextRef self{};
    RadioTextRef text{};
    int32_t style{};
    int32_t widget_count{};
    RadioTextRef widget_handles{};
    int32_t row_items[3]{};
    /// Index into radio_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioTextCase radio_text_cases[] = {
    {"caption",
     {radio_text_widget, 0},
     {radio_text_on, 0},
     7,
     3,
     {radio_text_row, 0},
     {21, 22, 23},
     0,
     2,
     0,
     4},
    {"empty",
     {radio_text_widget, 0},
     {radio_text_empty, 0},
     -5,
     3,
     {radio_text_row, 0},
     {21, 22, 23},
     2,
     8,
     4,
     2},
    {"absent",
     {radio_text_widget, 0},
     {-1, 0},
     0,
     3,
     {radio_text_row, 0},
     {21, 22, 23},
     10,
     8,
     6,
     2},
    {"negative style",
     {radio_text_widget, 0},
     {radio_text_off, 0},
     -3,
     3,
     {radio_text_row, 0},
     {21, 22, 23},
     18,
     2,
     8,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioTextChange radio_text_changes[] = {
    {radio_text_row, 4, 0x2c},  {radio_text_row, 8, 0x2b},  {radio_text_row, 4, 0xff},
    {radio_text_row, 5, 0xff},  {radio_text_row, 6, 0xff},  {radio_text_row, 7, 0xff},
    {radio_text_row, 8, 0xff},  {radio_text_row, 9, 0xff},  {radio_text_row, 10, 0xff},
    {radio_text_row, 11, 0xff}, {radio_text_row, 4, 0xff},  {radio_text_row, 5, 0xff},
    {radio_text_row, 6, 0xff},  {radio_text_row, 7, 0xff},  {radio_text_row, 8, 0xff},
    {radio_text_row, 9, 0xff},  {radio_text_row, 10, 0xff}, {radio_text_row, 11, 0xff},
    {radio_text_row, 4, 0x2c},  {radio_text_row, 8, 0x2b},
};

enum RadioTextCalled : uint8_t { radio_text_calls_release, radio_text_calls_create };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioTextCall {
    RadioTextCalled called{};
    uint8_t argument_count{};
    RadioTextRef arguments[2]{};
    RadioTextRef result{};
};

inline constexpr RadioTextCall radio_text_calls[] = {
    {radio_text_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_text_calls_create, 2, {{radio_text_on, 0}, {-1, 7}}, {-1, 43}},
    {radio_text_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_text_calls_create, 2, {{radio_text_on, 0}, {-1, 7}}, {-1, 44}},
    {radio_text_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_text_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_text_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_text_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_text_calls_release, 1, {{-1, 23}}, {-1, 0}},
    {radio_text_calls_create, 2, {{radio_text_off, 0}, {-1, 4294967293}}, {-1, 43}},
    {radio_text_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {radio_text_calls_create, 2, {{radio_text_off, 0}, {-1, 4294967293}}, {-1, 44}},
};

// End of reference cases kypnsspzrz.
// Reference cases, generated: set vrzqxvxzmy, 3 cases. Do not edit by hand.
enum RadioUpBuffer : int8_t { radio_up_button, radio_up_table, radio_up_msg };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioUpCase {
    const char* name{};
    RadioUpRef self{};
    RadioUpRef message{};
    RadioUpRef button_calls{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into radio_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioUpCase radio_up_cases[] = {
    {"handled",
     {radio_up_button, 0},
     {radio_up_msg, 0},
     {radio_up_table, 0},
     517,
     17,
     54,
     1u,
     0,
     1},
    {"ignored",
     {radio_up_button, 0},
     {radio_up_msg, 0},
     {radio_up_table, 0},
     517,
     17,
     54,
     0u,
     1,
     1},
    {"absent", {radio_up_button, 0}, {-1, 0}, {radio_up_table, 0}, 517, 17, 54, 1u, 2, 1},
};

enum RadioUpCalled : uint8_t { radio_up_calls_forward };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioUpCall {
    RadioUpCalled called{};
    uint8_t argument_count{};
    RadioUpRef arguments[2]{};
    RadioUpRef result{};
};

inline constexpr RadioUpCall radio_up_calls[] = {
    {radio_up_calls_forward, 2, {{radio_up_button, 0}, {radio_up_msg, 0}}, {-1, 1}},
    {radio_up_calls_forward, 2, {{radio_up_button, 0}, {radio_up_msg, 0}}, {-1, 256}},
    {radio_up_calls_forward, 2, {{radio_up_button, 0}, {-1, 0}}, {-1, 1}},
};

// End of reference cases vrzqxvxzmy.
// Reference cases, generated: set jxgzpgkhvq, 16 cases. Do not edit by hand.
enum RouteBuffer : int8_t {
    route_desk,
    route_slots,
    route_window_a,
    route_window_b,
    route_table,
    route_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RouteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RouteCase {
    const char* name{};
    RouteRef desktop{};
    RouteRef message{};
    RouteRef desk_focus{};
    RouteRef desk_capture{};
    RouteRef desk_hover{};
    RouteRef desk_begin{};
    RouteRef desk_end{};
    RouteRef slots_items[3]{};
    RouteRef window_a_calls{};
    RouteRef window_b_calls{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into route_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into route_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RouteCase route_cases[] = {
    {"null",
     {route_desk, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0},
    {"key",
     {route_desk, 0},
     {route_msg, 0},
     {route_window_a, 0},
     {route_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     6,
     11,
     37,
     1u,
     0,
     0,
     0,
     1},
    {"release",
     {route_desk, 0},
     {route_msg, 0},
     {route_window_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     7,
     11,
     37,
     0u,
     0,
     0,
     1,
     1},
    {"no focus",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {route_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     6,
     11,
     37,
     0u,
     0,
     0,
     2,
     0},
    {"capture",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {route_window_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     512,
     11,
     37,
     1u,
     0,
     0,
     2,
     1},
    {"other",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     522,
     11,
     37,
     0u,
     0,
     0,
     3,
     0},
    {"new hover",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {route_window_a, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_b, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     512,
     11,
     37,
     1u,
     0,
     1,
     3,
     4},
    {"same hover",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {route_window_b, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_b, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     512,
     11,
     37,
     1u,
     1,
     0,
     7,
     2},
    {"miss",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {route_window_a, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_a, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     512,
     11,
     37,
     0u,
     1,
     2,
     9,
     2},
    {"ignored move",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_a, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     512,
     11,
     37,
     0u,
     3,
     0,
     11,
     2},
    {"move after capture",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {route_window_a, 0},
     {-1, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_b, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     512,
     11,
     37,
     1u,
     3,
     2,
     13,
     4},
    {"focus follows click",
     {route_desk, 0},
     {route_msg, 0},
     {route_window_a, 0},
     {-1, 0},
     {-1, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_b, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     513,
     11,
     37,
     1u,
     5,
     1,
     17,
     5},
    {"other focus",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_a, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     521,
     11,
     37,
     0u,
     6,
     2,
     22,
     4},
    {"already focused",
     {route_desk, 0},
     {route_msg, 0},
     {route_window_a, 0},
     {-1, 0},
     {-1, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_a, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     514,
     11,
     37,
     1u,
     8,
     0,
     26,
     2},
    {"no child",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_a, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     515,
     11,
     37,
     0u,
     8,
     0,
     28,
     1},
    {"no focus target",
     {route_desk, 0},
     {route_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {route_slots, 0},
     {route_slots, 4},
     {{route_window_a, 0}, {-1, 0}, {-1, 0}},
     {route_table, 0},
     {route_table, 0},
     513,
     11,
     37,
     1u,
     8,
     0,
     29,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RouteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RouteChange route_changes[] = {
    {route_desk, 25, 0x13},
    {route_desk, 25, 0x00},
    {route_desk, 27, 0x00},
    {route_desk, 25, 0x13},
    {route_desk, 27, 0x38},
    {route_desk, 17, 0x13},
    {route_desk, 17, 0x13},
    {route_desk, 19, 0x38},
};

enum RouteCalled : uint8_t {
    route_calls_dispatch,
    route_calls_hit,
    route_calls_child,
    route_calls_focus,
    route_calls_enter,
    route_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RouteCall {
    RouteCalled called{};
    uint8_t argument_count{};
    RouteRef arguments[3]{};
    RouteRef result{};
};

inline constexpr RouteCall route_calls[] = {
    {route_calls_dispatch, 2, {{route_window_a, 0}, {route_msg, 0}}, {-1, 1}},
    {route_calls_dispatch, 2, {{route_window_b, 0}, {route_msg, 0}}, {-1, 256}},
    {route_calls_dispatch, 2, {{route_window_a, 0}, {route_msg, 0}}, {-1, 1}},
    {route_calls_hit, 3, {{route_window_b, 0}, {-1, 11}, {-1, 37}}, {route_window_b, 0}},
    {route_calls_leave, 1, {{route_window_a, 0}}, {-1, 0}},
    {route_calls_dispatch, 2, {{route_window_b, 0}, {route_msg, 0}}, {-1, 1}},
    {route_calls_enter, 1, {{route_window_b, 0}}, {-1, 0}},
    {route_calls_hit, 3, {{route_window_b, 0}, {-1, 11}, {-1, 37}}, {route_window_b, 0}},
    {route_calls_dispatch, 2, {{route_window_b, 0}, {route_msg, 0}}, {-1, 1}},
    {route_calls_hit, 3, {{route_window_a, 0}, {-1, 11}, {-1, 37}}, {-1, 0}},
    {route_calls_leave, 1, {{route_window_a, 0}}, {-1, 0}},
    {route_calls_hit, 3, {{route_window_a, 0}, {-1, 11}, {-1, 37}}, {route_window_a, 0}},
    {route_calls_dispatch, 2, {{route_window_a, 0}, {route_msg, 0}}, {-1, 0}},
    {route_calls_dispatch, 2, {{route_window_a, 0}, {route_msg, 0}}, {-1, 0}},
    {route_calls_hit, 3, {{route_window_b, 0}, {-1, 11}, {-1, 37}}, {route_window_b, 0}},
    {route_calls_dispatch, 2, {{route_window_b, 0}, {route_msg, 0}}, {-1, 1}},
    {route_calls_enter, 1, {{route_window_b, 0}}, {-1, 0}},
    {route_calls_child, 3, {{route_window_b, 0}, {-1, 11}, {-1, 37}}, {route_window_b, 0}},
    {route_calls_focus, 3, {{route_window_b, 0}, {-1, 0}, {-1, 0}}, {route_window_b, 0}},
    {route_calls_dispatch, 2, {{route_window_a, 0}, {-2, 0}}, {-1, 1}},
    {route_calls_dispatch, 2, {{route_window_b, 0}, {-2, 0}}, {-1, 1}},
    {route_calls_dispatch, 2, {{route_window_b, 0}, {route_msg, 0}}, {-1, 1}},
    {route_calls_child, 3, {{route_window_a, 0}, {-1, 11}, {-1, 37}}, {route_window_a, 0}},
    {route_calls_focus, 3, {{route_window_a, 0}, {-1, 0}, {-1, 0}}, {route_window_b, 0}},
    {route_calls_dispatch, 2, {{route_window_b, 0}, {-2, 0}}, {-1, 1}},
    {route_calls_dispatch, 2, {{route_window_a, 0}, {route_msg, 0}}, {-1, 0}},
    {route_calls_child, 3, {{route_window_a, 0}, {-1, 11}, {-1, 37}}, {route_window_a, 0}},
    {route_calls_dispatch, 2, {{route_window_a, 0}, {route_msg, 0}}, {-1, 1}},
    {route_calls_child, 3, {{route_window_a, 0}, {-1, 11}, {-1, 37}}, {-1, 0}},
    {route_calls_child, 3, {{route_window_a, 0}, {-1, 11}, {-1, 37}}, {route_window_a, 0}},
    {route_calls_focus, 3, {{route_window_a, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {route_calls_dispatch, 2, {{route_window_a, 0}, {route_msg, 0}}, {-1, 1}},
};

// End of reference cases jxgzpgkhvq.
// Reference cases, generated: set wqwzmjstrj, 1 case. Do not edit by hand.
enum RouteHoleBuffer : int8_t {
    route_hole_desk,
    route_hole_slots,
    route_hole_window_a,
    route_hole_window_b,
    route_hole_table,
    route_hole_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RouteHoleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RouteHoleCase {
    const char* name{};
    RouteHoleRef desktop{};
    RouteHoleRef message{};
    RouteHoleRef desk_focus{};
    RouteHoleRef desk_capture{};
    RouteHoleRef desk_hover{};
    RouteHoleRef desk_begin{};
    RouteHoleRef desk_end{};
    RouteHoleRef slots_items[3]{};
    RouteHoleRef window_a_calls{};
    RouteHoleRef window_b_calls{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into route_hole_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RouteHoleCase route_hole_cases[] = {
    {"leading hole with no hit",
     {route_hole_desk, 0},
     {route_hole_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {route_hole_slots, 0},
     {route_hole_slots, 4},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {route_hole_table, 0},
     {route_hole_table, 0},
     512,
     11,
     37,
     0u,
     0,
     1},
};

enum RouteHoleCalled : uint8_t {
    route_hole_calls_dispatch,
    route_hole_calls_hit,
    route_hole_calls_child,
    route_hole_calls_focus,
    route_hole_calls_enter,
    route_hole_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RouteHoleCall {
    RouteHoleCalled called{};
    uint8_t argument_count{};
    RouteHoleRef arguments[2]{};
    RouteHoleRef result{};
};

inline constexpr RouteHoleCall route_hole_calls[] = {
    {route_hole_calls_dispatch, 2, {{-1, 37}, {route_hole_msg, 0}}, {-1, 0}},
};
// End of reference cases wqwzmjstrj.

/// Each case gives its buffers consecutive 256-byte slots in the test store.
constexpr oa_ref32 buffer_start(int index) {
    return 0x38001000u + 256u * static_cast<uint32_t>(index);
}

/// Keeps numeric results such as a miss at a vacant first slot intact.
oa_ref32 value(auto ref) {
    return (ref.buffer < 0 ? 0 : buffer_start(ref.buffer)) + static_cast<oa_ref32>(ref.offset);
}

/// Compares the whole object, including bytes that should have stayed untouched.
template <typename T>
void changed(const auto& c, const auto& changes, int buffer, T before, const T& after) {
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof(T));
            if (change.offset < sizeof(T)) {
                reinterpret_cast<uint8_t*>(&before)[change.offset] = change.value;
            }
        }
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof(T)) == 0);
}

/// Resolves the case's record references and checks the order and arguments of calls.
template <class Call>
struct Scene {
    KingdomsUiBlock desk{};
    KingdomsWindow a{}, b{};
    std::array<oa_ref32, 4> slots{};
    WindowMessage message{};
    std::array<uint8_t*, 8> blocks{};
    ToolkitStore store{};
    ToolkitHooks hooks{};
    const Call* calls{};
    uint32_t next{}, end{};
    oa_ref32 old_focus{};
    int32_t expected_slot{};

    void bind(int index, auto& block) { blocks[index] = reinterpret_cast<uint8_t*>(&block); }

    Scene(const auto& c, const Call* sequence)
        : calls(sequence), next(c.first_call), end(next + c.call_count) {
        store.context = this;
        store.bytes = [](void* ctx, oa_ref32 ref) -> uint8_t* {
            auto& s = *static_cast<Scene*>(ctx);
            const auto index = (ref - buffer_start(0)) / 256;
            if (index >= s.blocks.size() || !s.blocks[index]) {
                OA_CHECK(false);
                return nullptr;
            }
            return s.blocks[index] + ref % 256;
        };
        store.reference_of = [](void* ctx, const void* record) -> oa_ref32 {
            auto& s = *static_cast<Scene*>(ctx);
            for (size_t i = 0; i < s.blocks.size(); ++i) {
                if (s.blocks[i] == record) {
                    return buffer_start(static_cast<int>(i));
                }
            }
            OA_CHECK(false);
            return 0;
        };
        hooks.context = this;
    }

    const Call& take(int kind, std::initializer_list<oa_ref32> args) {
        if (next >= end) {
            OA_CHECK(next < end);
            return calls[0];
        }
        const auto& call = calls[next++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == args.size());
        size_t index = 0;
        for (const auto v : args) {
            if (index < call.argument_count) {
                OA_CHECK(value(call.arguments[index]) == v);
            }
            ++index;
        }
        return call;
    }

    void desktop(const auto& c) {
        bind(0, desk);
        bind(1, slots);
        bind(2, a);
        bind(3, b);
        desk.begin = value(c.desk_begin);
        desk.end = value(c.desk_end);
        if constexpr (requires { c.window_a_calls; }) {
            a.calls = value(c.window_a_calls);
            b.calls = value(c.window_b_calls);
        }
        if constexpr (requires { c.slots_items; }) {
            for (int i = 0; i < 3; ++i) {
                slots[i] = value(c.slots_items[i]);
            }
            old_focus = value(c.desk_focus);
            desk.leading[4] = static_cast<int32_t>(old_focus);
            desk.leading[5] = static_cast<int32_t>(value(c.desk_capture));
            desk.leading[6] = static_cast<int32_t>(value(c.desk_hover));
            message = {c.msg_code, 0, c.msg_x, c.msg_y, 0};
        } else {
            slots = {
                value(c.slots_word0),
                value(c.slots_word1),
                value(c.slots_word2),
                value(c.slots_word3)
            };
        }
    }

    static oa_ref32 hit(void* ctx, oa_ref32 window, int32_t x, int32_t y) {
        auto& s = *static_cast<Scene*>(ctx);
        constexpr int kind =
            std::is_same_v<Call, RouteCall> ? static_cast<int>(route_calls_hit) : 0;
        return value(
            s.take(kind, {window, static_cast<uint32_t>(x), static_cast<uint32_t>(y)}).result
        );
    }

    static oa_ref32 child(void* ctx, oa_ref32 window, int32_t x, int32_t y) {
        auto& s = *static_cast<Scene*>(ctx);
        constexpr int kind =
            std::is_same_v<Call, RouteCall> ? static_cast<int>(route_calls_child) : 0;
        return value(
            s.take(kind, {window, static_cast<uint32_t>(x), static_cast<uint32_t>(y)}).result
        );
    }

    static bool dispatch(void* ctx, oa_ref32 window, const WindowMessage* msg) {
        auto& s = *static_cast<Scene*>(ctx);
        const bool original = msg == &s.message;
        const auto& call = s.take(0, {window, original ? buffer_start(5) : 0});
        OA_CHECK((call.arguments[1].buffer == -2) == !original);
        if (!original) {
            if constexpr (std::is_same_v<Call, DrawAllCall>) {
                OA_CHECK(msg->code == 1);
            } else {
                OA_CHECK(msg->code == (window == s.old_focus ? 5 : 4));
                OA_CHECK(static_cast<oa_ref32>(s.desk.leading[4]) == window);
            }
        }
        return static_cast<uint8_t>(call.result.offset) != 0;
    }
};

/// Checks that a destruction can replace the first slot or invalidate the entire span.
void check_delete() {
    using Run = Scene<DeleteOwnedObjectsCall>;
    for (const auto& c : delete_owned_objects_cases) {
        Run run(c, delete_owned_objects_calls);
        run.desktop(c);
        const auto before = run.desk;
        const auto slots = run.slots;

        struct Teardown {
            Run& run;
            std::string_view name;
        } state{run, c.name};

        auto& hooks = run.hooks;
        hooks.context = &state;
        hooks.on_destroy = [](void* ctx, oa_ref32 id) {
            static_cast<Teardown*>(ctx)->run.take(delete_owned_objects_calls_closing, {id});
        };
        hooks.desktop_remove = [](void* ctx, oa_ref32 id) {
            auto& [s, name] = *static_cast<Teardown*>(ctx);
            s.take(delete_owned_objects_calls_remove, {id});
            if (name == "one window" || name == "window after an empty slot") {
                std::replace(s.slots.begin(), s.slots.end(), id, oa_ref32{});
            } else if (name == "restart sees a cleared end") {
                s.desk.end = s.desk.begin;
            }
        };
        hooks.delete_window = [](void* ctx, oa_ref32 id, int32_t flag) {
            auto& [s, name] = *static_cast<Teardown*>(ctx);
            const bool first = id == buffer_start(delete_owned_objects_window_a);
            s.take(
                first ? delete_owned_objects_calls_destroy
                      : delete_owned_objects_calls_destroy_other,
                {id, static_cast<uint32_t>(flag)}
            );
            if (name == "short tail") {
                s.desk.end = s.desk.begin + 3;
            } else if (name == "lost list") {
                s.desk.begin = 0;
            } else if (name == "next window replaces first") {
                s.slots[0] = first ? buffer_start(delete_owned_objects_window_b) : 0;
            }
        };
        gui_delete_owned_objects(run.desk, {run.store, hooks, value(c.desktop)});
        OA_CHECK(run.next == run.end);
        changed(c, delete_owned_objects_changes, delete_owned_objects_desk, before, run.desk);
        changed(c, delete_owned_objects_changes, delete_owned_objects_slots, slots, run.slots);
    }
}

/// Checks both searches, including an empty first slot before a miss.
void check_hits() {
    for (const auto& c : last_window_hit_cases) {
        Scene run(c, last_window_hit_calls);
        run.desktop(c);
        run.hooks.hit_test = decltype(run)::hit;
        const ToolkitAccess access(run.store, run.hooks, value(c.desktop));
        OA_CHECK(gui_last_window_hit(run.desk, c.x, c.y, access) == value(c.result));
        OA_CHECK(run.next == run.end);
    }
    for (const auto& c : child_at_cases) {
        Scene run(c, child_at_calls);
        run.desktop(c);
        run.hooks.child_hit = decltype(run)::child;
        const ToolkitAccess access(run.store, run.hooks, value(c.desktop));
        OA_CHECK(gui_last_child_at_point(run.desk, c.x, c.y, access) == value(c.result));
        OA_CHECK(run.next == run.end);
    }
}

/// Checks dispatch order, message identity and the focus and capture words.
void check_desktop() {
    for (const auto& c : draw_all_cases) {
        Scene run(c, draw_all_calls);
        run.desktop(c);
        run.hooks.dispatch = decltype(run)::dispatch;
        const auto before = run.desk;
        core_dispatch_all_entries(run.desk, ToolkitAccess(run.store, run.hooks, value(c.desktop)));
        OA_CHECK(run.next == run.end);
        OA_CHECK(std::memcmp(&before, &run.desk, sizeof before) == 0);
    }
    for (const auto& c : focus_cases) {
        Scene run(c, focus_calls);
        run.desktop(c);
        run.hooks.dispatch = decltype(run)::dispatch;
        const ToolkitAccess access(run.store, run.hooks, value(c.desktop));
        const auto before = run.desk;
        gui_swap_focus_owner(run.desk, access.resolve<KingdomsWindow>(value(c.target)), access);
        OA_CHECK(run.next == run.end);
        changed(c, focus_changes, focus_desk, before, run.desk);
    }
    for (const auto& c : capture_cases) {
        Scene run(DrawAllCase{}, draw_all_calls);
        run.desktop(c);
        const ToolkitAccess access(run.store, run.hooks, value(c.desktop));
        const auto before = run.desk;
        gui_desktop_set_capture(run.desk, access.resolve<KingdomsWindow>(value(c.target)), access);
        changed(c, capture_changes, capture_desk, before, run.desk);
    }
}

/// Checks key, capture, hover and click routing, including ignored messages.
void check_routes() {
    using Run = Scene<RouteCall>;
    for (const auto& c : route_cases) {
        Run run(c, route_calls);
        run.desktop(c);
        run.hooks.hit_test = Run::hit;
        run.hooks.child_hit = Run::child;
        run.hooks.dispatch = Run::dispatch;
        run.hooks.focus_target = [](void* ctx, oa_ref32 window, oa_ref32 from, bool backwards) {
            auto& s = *static_cast<Run*>(ctx);
            return value(s.take(route_calls_focus, {window, from, backwards}).result);
        };
        run.hooks.mouse_enter = [](void* ctx, oa_ref32 window) {
            static_cast<Run*>(ctx)->take(route_calls_enter, {window});
        };
        run.hooks.mouse_leave = [](void* ctx, oa_ref32 window) {
            static_cast<Run*>(ctx)->take(route_calls_leave, {window});
        };
        const auto before = run.desk;
        const ToolkitAccess access(run.store, run.hooks, value(c.desktop));
        OA_CHECK(
            static_cast<uint8_t>(
                gui_dispatch_mouse(run.desk, value(c.message) ? &run.message : nullptr, access)
            ) == c.result
        );
        OA_CHECK(run.next == run.end);
        changed(c, route_changes, route_desk, before, run.desk);
    }

    // A vacant first slot leaves a numeric target. The shared router skips it.
    for (const auto& c : route_hole_cases) {
        Scene run(c, route_hole_calls);
        run.desktop(c);
        run.hooks.dispatch = decltype(run)::dispatch;
        const ToolkitAccess access(run.store, run.hooks, value(c.desktop));
        const auto& expected = route_hole_calls[c.first_call];
        OA_CHECK(expected.called == route_hole_calls_dispatch);
        OA_CHECK(
            gui_last_window_hit(run.desk, c.msg_x, c.msg_y, access) == value(expected.arguments[0])
        );
        OA_CHECK(
            static_cast<uint8_t>(gui_dispatch_mouse(run.desk, &run.message, access)) == c.result
        );
        OA_CHECK(c.call_count == 1 && run.next == c.first_call);
    }
}

/// Exercises the two message predicates at and around the button range.
void check_messages() {
    const ToolkitStore store{};
    const ToolkitHooks hooks{};
    const ToolkitAccess access(store, hooks);
    for (const auto& c : move_cases) {
        const WindowMessage msg{c.msg_code};
        OA_CHECK(
            static_cast<uint8_t>(gui_is_mouse_move(value(c.message) ? &msg : nullptr, access)) ==
            c.result
        );
    }
    for (const auto& c : pointer_cases) {
        const WindowMessage msg{c.msg_code};
        OA_CHECK(
            static_cast<uint8_t>(gui_is_mouse_button(value(c.message) ? &msg : nullptr, access)) ==
            c.result
        );
    }
}

/// Uses the successful name lookups to check the contents of the returned strings.
void check_names(
    const auto& classes, const auto& indices, const auto& names, auto match, auto lookup, auto label
) {
    const ToolkitStore store{};
    const ToolkitHooks hooks{};
    const ToolkitAccess access(store, hooks);
    KingdomsButton button{};
    for (const auto& c : classes) {
        OA_CHECK(static_cast<uint8_t>(match(value(c.label) ? c.name : nullptr)) == c.result);
    }
    for (const auto& c : indices) {
        button.state_count = c.button_count;
        OA_CHECK(lookup(button, value(c.label) ? c.name : nullptr, access) == c.result);
    }
    for (const auto& c : names) {
        button.state_count = c.button_count;
        const auto* text = label(button, c.index, access);
        OA_CHECK((text != nullptr) == (c.result.buffer == -3));
        if (text) {
            const auto* found =
                std::find_if(std::begin(indices), std::end(indices), [&](const auto& entry) {
                    return entry.result == c.index;
                });
            OA_CHECK(found != std::end(indices) && std::string_view(text) == found->name);
        }
    }
}

/// Checks each right-button event goes to the matching left slot, even for a null event.
template <class Call>
void check_forward(const auto& cases, const Call* calls, auto forward, int32_t code) {
    using Run = Scene<Call>;
    for (const auto& c : cases) {
        Run run(c, calls);
        run.bind(c.self.buffer, run.a);
        run.a.calls = value(c.button_calls);
        run.message = {c.msg_code, 0, c.msg_x, c.msg_y, 0};
        run.bind(2, run.message);
        run.expected_slot = code;
        run.hooks.handle = [](void* ctx, oa_ref32 window, int32_t slot, const WindowMessage* msg) {
            auto& s = *static_cast<Run*>(ctx);
            OA_CHECK(slot == s.expected_slot);
            const auto& call = s.take(0, {window, ToolkitAccess(s.store, s.hooks).reference(msg)});
            return static_cast<uint8_t>(call.result.offset) != 0;
        };
        const auto* msg = value(c.message) ? &run.message : nullptr;
        OA_CHECK(
            static_cast<uint8_t>(forward(run.a, msg, ToolkitAccess(run.store, run.hooks))) ==
            c.result
        );
        OA_CHECK(run.next == run.end);
    }
}

/// Checks the click sound and notice, including their order relative to capture and state.
template <class Call>
void check_activation(const auto& cases, const Call* calls) {
    using Run = Scene<Call>;
    constexpr bool release = std::is_same_v<Call, ButtonReleaseCall>;
    for (const auto& c : cases) {
        Run run(c, calls);
        run.bind(c.self.buffer, run.a);
        run.bind(2, run.b);
        run.bind(6, run.desk);
        auto sounds = std::to_array(c.sounds_handles);
        run.bind(c.button_sounds.buffer, sounds);
        run.a.calls = value(c.button_calls);
        run.a.state_index = c.button_state;
        run.a.state_count = c.button_count;
        run.a.sound_begin = value(c.button_sounds);
        run.a.parent = value(c.button_parent);
        run.b.calls = value(c.parent_calls);
        run.desk.leading[5] = static_cast<int32_t>(value(c.self));
        const auto before = run.a;
        run.hooks.play_sound = [](void* ctx, int32_t sound) {
            auto& s = *static_cast<Run*>(ctx);
            constexpr int which = release ? static_cast<int>(button_release_calls_play_sound)
                                          : static_cast<int>(notify_click_calls_play_sound);
            s.take(which, {static_cast<uint32_t>(sound)});
        };
        run.hooks.notify = [](void* ctx, oa_ref32 parent, const WindowNotify* note) {
            auto& s = *static_cast<Run*>(ctx);
            constexpr int which = release ? static_cast<int>(button_release_calls_parent_notify)
                                          : static_cast<int>(notify_click_calls_parent_notify);
            const auto& call = s.take(which, {parent, 0});
            OA_CHECK(call.arguments[1].buffer == -2);
            OA_CHECK(note->code == 1 && note->source == buffer_start(0) && note->value == 0);
        };
        if constexpr (release) {
            run.hooks.contains = [](void* ctx, oa_ref32 window, int32_t x, int32_t y) {
                auto& s = *static_cast<Run*>(ctx);
                OA_CHECK(s.desk.leading[5] == 0 && s.a.state_index == 2);
                const auto& call = s.take(
                    button_release_calls_contains,
                    {window, static_cast<uint32_t>(x), static_cast<uint32_t>(y)}
                );
                return static_cast<uint8_t>(call.result.offset) != 0;
            };
            run.message = {0, 0, c.msg_x, c.msg_y, 0};
            const auto* msg = value(c.msg_ref) ? &run.message : nullptr;
            if (c.call_count) {
                run.take(button_release_calls_release_capture, {});
            }
            OA_CHECK(
                static_cast<uint8_t>(button_handle_release(
                    run.a, msg, ToolkitAccess(run.store, run.hooks, buffer_start(6))
                )) == c.result
            );
            OA_CHECK(
                static_cast<oa_ref32>(run.desk.leading[5]) == (c.call_count ? 0 : value(c.self))
            );
            changed(c, button_release_changes, button_release_button, before, run.a);
        } else {
            gui_notify_button_click(run.a, ToolkitAccess(run.store, run.hooks));
            OA_CHECK(std::memcmp(&before, &run.a, sizeof before) == 0);
        }
        OA_CHECK(run.next == run.end);
    }
}

/// Maps the picture and caption inputs to their case buffers.
const char* row_text(auto ref) {
    constexpr const char* strings[] = {"on", "off", "extra", "", "\x01"};
    return ref.buffer < 0 ? nullptr : strings[ref.buffer - 2];
}

/// Checks the actual state setters, including releases of existing handles.
template <class Call>
void check_rows(const auto& cases, const Call* calls, const auto& changes) {
    using Run = Scene<Call>;
    for (const auto& c : cases) {
        Run run(c, calls);
        run.a.state_count = c.widget_count;
        auto row = std::to_array(c.row_items);
        const auto before = row;
        run.bind(c.widget_handles.buffer, row);
        auto release = [](void* ctx, int32_t id) {
            static_cast<Run*>(ctx)->take(0, {static_cast<uint32_t>(id)});
        };
        auto create = [](void* ctx, const char* text, int32_t option) -> int32_t {
            auto& s = *static_cast<Run*>(ctx);
            if (s.next >= s.end) {
                OA_CHECK(s.next < s.end);
                return -1;
            }
            const auto& call = s.calls[s.next++];
            OA_CHECK(call.called == 1 && call.argument_count == 2);
            OA_CHECK(text && std::string_view(text) == row_text(call.arguments[0]));
            OA_CHECK(static_cast<uint32_t>(option) == value(call.arguments[1]));
            return static_cast<int32_t>(call.result.offset);
        };
        if constexpr (std::is_same_v<Call, RadioFramesCall>) {
            run.a.frame_begin = value(c.widget_handles);
            WindowHooks hooks{};
            hooks.context = &run;
            hooks.frames = [](void* ctx, oa_ref32 begin) {
                auto& s = *static_cast<Run*>(ctx);
                return ToolkitAccess(s.store, s.hooks).template resolve<int32_t>(begin);
            };
            hooks.release_frame = release;
            hooks.load_frame = create;
            gui_set_radio_frames(
                run.a, row_text(c.first), row_text(c.second), row_text(c.third), hooks
            );
        } else {
            run.a.text_begin = value(c.widget_handles);
            run.hooks.release_text = release;
            run.hooks.create_text = create;
            gui_set_radio_text(
                run.a, row_text(c.text), c.style, ToolkitAccess(run.store, run.hooks)
            );
        }
        OA_CHECK(run.next == run.end);
        changed(c, changes, c.widget_handles.buffer, before, row);
    }
}

/// Verifies one integer is consumed and the gadget sees the same stream and button.
void check_load(const auto& cases, const auto& calls, auto load) {
    for (const auto& c : cases) {
        const auto& read = calls[c.first_call];
        const auto& gadget = calls[c.first_call + 1];
        OA_CHECK(c.call_count == 2 && read.called == 0 && gadget.called == 1);
        OA_CHECK(value(read.arguments[0]) == value(c.stream) && read.arguments[1].buffer == -2);
        OA_CHECK(
            value(gadget.arguments[0]) == value(c.button) &&
            value(gadget.arguments[1]) == value(c.stream)
        );

        struct Reader {
            KingdomsButton button{};
            std::istringstream input{"42 91"};
            int count{};
        } reader;

        DesktopButtonHooks hooks{};
        hooks.context = &reader;
        hooks.load_gadget = [](void* ctx, KingdomsGadget& button, std::istream& input) {
            auto& r = *static_cast<Reader*>(ctx);
            OA_CHECK(&button == &r.button && &input == &r.input);
            int32_t next{};
            input >> next;
            OA_CHECK(next == 91);
            ++r.count;
        };
        OA_CHECK(load(reader.button, reader.input, hooks) == &reader.button);
        OA_CHECK(value(c.result) == value(c.button) && reader.count == 1);
    }
}

/// Counts flushes and supplies the recorded result of each buffer sync.
struct OutputBuffer : std::stringbuf {
    int count{};
    int answer{};

    int sync() override {
        ++count;
        return answer;
    }
};

/// Verifies the line and stream status when the gadget receives the write.
void check_write(const auto& cases, const auto& calls, auto write) {
    for (const auto& c : cases) {
        const auto* first = calls + c.first_call;
        const auto& gadget = first[c.call_count - 1];
        OA_CHECK(gadget.called == 5 && value(gadget.arguments[0]) == value(c.button));
        OA_CHECK(value(gadget.arguments[1]) == value(c.stream));

        struct Writer {
            KingdomsButton button{};
            OutputBuffer buffer{};
            std::ostream stream{&buffer};
            std::string line{};
            uint32_t result{};
            int flushes{};
            bool bad{};
            int count{};
        } w;

        w.result = value(gadget.result);
        for (int i = 0; i < 3; ++i) {
            OA_CHECK(first[i].called == i && value(first[i].arguments[0]) == value(c.stream));
        }
        if (c.source_state == 0) {
            w.line = std::to_string(first[0].arguments[1].offset);
            w.line += static_cast<char>(first[1].arguments[1].offset);
            w.line += static_cast<char>(first[2].arguments[1].offset);
        } else {
            w.stream.setstate(c.source_state == 2 ? std::ios::failbit : std::ios::badbit);
        }
        w.flushes = first[3].called == 3 ? 1 : 0;
        if (w.flushes) {
            w.buffer.answer = static_cast<int32_t>(value(first[3].result));
        }
        w.bad = c.source_state == 4 || (w.flushes && first[4].called == 4);
        DesktopButtonHooks hooks{};
        hooks.context = &w;
        hooks.write_gadget = [](void* ctx, KingdomsGadget& button, std::ostream& output) {
            auto& state = *static_cast<Writer*>(ctx);
            OA_CHECK(&button == &state.button && &output == &state.stream);
            OA_CHECK(state.buffer.str() == state.line);
            OA_CHECK(state.buffer.count == state.flushes && output.bad() == state.bad);
            ++state.count;
            return state.result;
        };
        OA_CHECK(write(w.button, w.stream, hooks) == c.result);
        OA_CHECK(w.count == 1);
    }
}

} // namespace

void check_desktop_buttons() {
    check_load(
        button_load_from_stream_cases, button_load_from_stream_calls, button_load_from_stream
    );
    check_load(
        radio_button_load_from_stream_cases,
        radio_button_load_from_stream_calls,
        radio_button_load_from_stream
    );
    check_write(button_write_to_stream_cases, button_write_to_stream_calls, button_write_to_stream);
    check_write(
        radio_button_write_to_stream_cases,
        radio_button_write_to_stream_calls,
        radio_button_write_to_stream
    );
    check_rows(radio_frames_cases, radio_frames_calls, radio_frames_changes);
    check_rows(radio_text_cases, radio_text_calls, radio_text_changes);
    check_names(
        button_class_cases,
        button_index_cases,
        button_name_cases,
        button_class_name_is,
        button_state_index_for_name,
        button_state_name
    );
    check_names(
        radio_class_cases,
        radio_index_cases,
        radio_name_cases,
        radio_button_class_name_is,
        radio_button_state_index_for_name,
        radio_button_state_name
    );
    check_activation(button_release_cases, button_release_calls);
    check_activation(notify_click_cases, notify_click_calls);
    check_forward(anim_up_cases, anim_up_calls, anim_button_right_up, 514);
    check_forward(radio_down_cases, radio_down_calls, active_radio_button_right_down, 513);
    check_forward(radio_up_cases, radio_up_calls, active_radio_button_right_up, 514);
    check_messages();
    check_desktop();
    check_delete();
    check_hits();
    check_routes();
    OA_CHECK(not_implemented_desktop_buttons().size() == 9);
}
