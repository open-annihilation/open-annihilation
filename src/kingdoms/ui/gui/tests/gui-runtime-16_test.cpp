// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Font, brush, cursor and picture forwarding, anchor layers, panel loading,
// gadget and panel paints, and slider construction.

#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

// Reference cases, generated: set zrstrqzqmh, 3 cases. Do not edit by hand.
enum LoadFontStreamBuffer : int8_t { load_font_stream_handler, load_font_stream_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadFontStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadFontStreamCase {
    const char* name{};
    uint32_t stream{};
    LoadFontStreamRef handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_font_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadFontStreamCase load_font_stream_cases[] = {
    {"missing", 305419896u, {-1, 0}, 0u, 4294967295u, 0, 0},
    {"installed", 2271560481u, {load_font_stream_table, 0}, 8900624u, 42u, 0, 1},
    {"zero_stream", 0u, {load_font_stream_table, 0}, 8900624u, 4294967295u, 1, 1},
};

enum LoadFontStreamCalled : uint8_t { load_font_stream_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadFontStreamCall {
    LoadFontStreamCalled called{};
    uint8_t argument_count{};
    LoadFontStreamRef arguments[2]{};
    LoadFontStreamRef result{};
};

inline constexpr LoadFontStreamCall load_font_stream_calls[] = {
    {load_font_stream_calls_load, 2, {{load_font_stream_handler, 0}, {-1, 2271560481}}, {-1, 42}},
    {load_font_stream_calls_load, 2, {{load_font_stream_handler, 0}, {-1, 0}}, {-1, 4294967295}},
};
// End of reference cases zrstrqzqmh.

// Reference cases, generated: set ntxrxhwkzn, 3 cases. Do not edit by hand.
enum LoadColorStreamBuffer : int8_t { load_color_stream_handler, load_color_stream_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadColorStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadColorStreamCase {
    const char* name{};
    uint32_t stream{};
    LoadColorStreamRef handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_color_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadColorStreamCase load_color_stream_cases[] = {
    {"missing", 305419896u, {-1, 0}, 0u, 4294967295u, 0, 0},
    {"installed", 2271560481u, {load_color_stream_table, 0}, 15416336u, 99u, 0, 1},
    {"zero_stream", 0u, {load_color_stream_table, 0}, 15416336u, 7u, 1, 1},
};

enum LoadColorStreamCalled : uint8_t { load_color_stream_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadColorStreamCall {
    LoadColorStreamCalled called{};
    uint8_t argument_count{};
    LoadColorStreamRef arguments[2]{};
    LoadColorStreamRef result{};
};

inline constexpr LoadColorStreamCall load_color_stream_calls[] = {
    {load_color_stream_calls_load, 2, {{load_color_stream_handler, 0}, {-1, 2271560481}}, {-1, 99}},
    {load_color_stream_calls_load, 2, {{load_color_stream_handler, 0}, {-1, 0}}, {-1, 7}},
};
// End of reference cases ntxrxhwkzn.

// Reference cases, generated: set vwrrzwmggk, 3 cases. Do not edit by hand.
enum ForwardColorPairBuffer : int8_t { forward_color_pair_handler, forward_color_pair_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ForwardColorPairRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ForwardColorPairCase {
    const char* name{};
    uint32_t stream{};
    uint32_t brush{};
    ForwardColorPairRef handler_calls{};
    uint32_t table_write{};
    /// Index into forward_color_pair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ForwardColorPairCase forward_color_pair_cases[] = {
    {"missing", 305419896u, 17u, {-1, 0}, 0u, 0, 0},
    {"installed", 2271560481u, 17u, {forward_color_pair_table, 0}, 10342672u, 0, 1},
    {"zero_stream", 0u, 0u, {forward_color_pair_table, 0}, 10342672u, 1, 1},
};

enum ForwardColorPairCalled : uint8_t { forward_color_pair_calls_write };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ForwardColorPairCall {
    ForwardColorPairCalled called{};
    uint8_t argument_count{};
    ForwardColorPairRef arguments[3]{};
    ForwardColorPairRef result{};
};

inline constexpr ForwardColorPairCall forward_color_pair_calls[] = {
    {forward_color_pair_calls_write,
     3,
     {{forward_color_pair_handler, 0}, {-1, 2271560481}, {-1, 17}},
     {-1, 0}},
    {forward_color_pair_calls_write,
     3,
     {{forward_color_pair_handler, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases vwrrzwmggk.

// Reference cases, generated: set tnyjhyvqpr, 3 cases. Do not edit by hand.
enum LoadCursorByNameBuffer : int8_t { load_cursor_by_name_handler, load_cursor_by_name_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadCursorByNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadCursorByNameCase {
    const char* name{};
    uint32_t cursor_name{};
    LoadCursorByNameRef handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_cursor_by_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadCursorByNameCase load_cursor_by_name_cases[] = {
    {"missing", 305419896u, {-1, 0}, 0u, 4294967295u, 0, 0},
    {"installed", 2271560481u, {load_cursor_by_name_table, 0}, 10615824u, 64u, 0, 1},
    {"zero_name", 0u, {load_cursor_by_name_table, 0}, 10615824u, 1u, 1, 1},
};

enum LoadCursorByNameCalled : uint8_t { load_cursor_by_name_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadCursorByNameCall {
    LoadCursorByNameCalled called{};
    uint8_t argument_count{};
    LoadCursorByNameRef arguments[2]{};
    LoadCursorByNameRef result{};
};

inline constexpr LoadCursorByNameCall load_cursor_by_name_calls[] = {
    {load_cursor_by_name_calls_load,
     2,
     {{load_cursor_by_name_handler, 0}, {-1, 2271560481}},
     {-1, 64}},
    {load_cursor_by_name_calls_load, 2, {{load_cursor_by_name_handler, 0}, {-1, 0}}, {-1, 1}},
};
// End of reference cases tnyjhyvqpr.

// Reference cases, generated: set xpgmqhwghz, 3 cases. Do not edit by hand.
enum LoadCursorStreamBuffer : int8_t { load_cursor_stream_handler, load_cursor_stream_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadCursorStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadCursorStreamCase {
    const char* name{};
    uint32_t stream{};
    LoadCursorStreamRef handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_cursor_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadCursorStreamCase load_cursor_stream_cases[] = {
    {"missing", 305419896u, {-1, 0}, 0u, 4294967295u, 0, 0},
    {"installed", 2271560481u, {load_cursor_stream_table, 0}, 9348112u, 23u, 0, 1},
    {"zero_stream", 0u, {load_cursor_stream_table, 0}, 9348112u, 8u, 1, 1},
};

enum LoadCursorStreamCalled : uint8_t { load_cursor_stream_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadCursorStreamCall {
    LoadCursorStreamCalled called{};
    uint8_t argument_count{};
    LoadCursorStreamRef arguments[2]{};
    LoadCursorStreamRef result{};
};

inline constexpr LoadCursorStreamCall load_cursor_stream_calls[] = {
    {load_cursor_stream_calls_load,
     2,
     {{load_cursor_stream_handler, 0}, {-1, 2271560481}},
     {-1, 23}},
    {load_cursor_stream_calls_load, 2, {{load_cursor_stream_handler, 0}, {-1, 0}}, {-1, 8}},
};
// End of reference cases xpgmqhwghz.

// Reference cases, generated: set kwvwshvkxs, 3 cases. Do not edit by hand.
enum ForwardDrawBuffer : int8_t { forward_draw_handler, forward_draw_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ForwardDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ForwardDrawCase {
    const char* name{};
    uint32_t first{};
    uint32_t second{};
    uint32_t third{};
    uint32_t fourth{};
    ForwardDrawRef handler_calls{};
    uint32_t table_draw{};
    /// Index into forward_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ForwardDrawCase forward_draw_cases[] = {
    {"missing", 1u, 2u, 3u, 4u, {-1, 0}, 0u, 0, 0},
    {"installed", 11u, 22u, 33u, 44u, {forward_draw_table, 0}, 10551056u, 0, 1},
    {"zeros", 0u, 0u, 0u, 0u, {forward_draw_table, 0}, 10551056u, 1, 1},
};

enum ForwardDrawCalled : uint8_t { forward_draw_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ForwardDrawCall {
    ForwardDrawCalled called{};
    uint8_t argument_count{};
    ForwardDrawRef arguments[5]{};
    ForwardDrawRef result{};
};

inline constexpr ForwardDrawCall forward_draw_calls[] = {
    {forward_draw_calls_draw,
     5,
     {{forward_draw_handler, 0}, {-1, 11}, {-1, 22}, {-1, 33}, {-1, 44}},
     {-1, 0}},
    {forward_draw_calls_draw,
     5,
     {{forward_draw_handler, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases kwvwshvkxs.

// Reference cases, generated: set xvmhvxxpph, 3 cases. Do not edit by hand.
enum ForwardDrawNextBuffer : int8_t { forward_draw_next_handler, forward_draw_next_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ForwardDrawNextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ForwardDrawNextCase {
    const char* name{};
    uint32_t first{};
    uint32_t second{};
    uint32_t third{};
    uint32_t fourth{};
    ForwardDrawNextRef handler_calls{};
    uint32_t table_fill{};
    /// Index into forward_draw_next_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ForwardDrawNextCase forward_draw_next_cases[] = {
    {"missing", 5u, 6u, 7u, 8u, {-1, 0}, 0u, 0, 0},
    {"installed", 9u, 8u, 7u, 6u, {forward_draw_next_table, 0}, 11516176u, 0, 1},
    {"zeros", 0u, 0u, 0u, 0u, {forward_draw_next_table, 0}, 11516176u, 1, 1},
};

enum ForwardDrawNextCalled : uint8_t { forward_draw_next_calls_fill };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ForwardDrawNextCall {
    ForwardDrawNextCalled called{};
    uint8_t argument_count{};
    ForwardDrawNextRef arguments[5]{};
    ForwardDrawNextRef result{};
};

inline constexpr ForwardDrawNextCall forward_draw_next_calls[] = {
    {forward_draw_next_calls_fill,
     5,
     {{forward_draw_next_handler, 0}, {-1, 9}, {-1, 8}, {-1, 7}, {-1, 6}},
     {-1, 0}},
    {forward_draw_next_calls_fill,
     5,
     {{forward_draw_next_handler, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases xvmhvxxpph.

// Reference cases, generated: set tnxwkswsns, 2 cases. Do not edit by hand.
enum PanelLoadFromStreamBuffer : int8_t { panel_load_from_stream_panel_store };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelLoadFromStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanelLoadFromStreamCase {
    const char* name{};
    PanelLoadFromStreamRef panel{};
    uint32_t stream{};
    PanelLoadFromStreamRef result{};
    /// Index into panel_load_from_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanelLoadFromStreamCase panel_load_from_stream_cases[] = {
    {"empty_stream",
     {panel_load_from_stream_panel_store, 0},
     0u,
     {panel_load_from_stream_panel_store, 0},
     0,
     2},
    {"live_stream",
     {panel_load_from_stream_panel_store, 0},
     3735928559u,
     {panel_load_from_stream_panel_store, 0},
     2,
     2},
};

enum PanelLoadFromStreamCalled : uint8_t {
    panel_load_from_stream_calls_extract_int,
    panel_load_from_stream_calls_load_window
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelLoadFromStreamCall {
    PanelLoadFromStreamCalled called{};
    uint8_t argument_count{};
    PanelLoadFromStreamRef arguments[2]{};
    PanelLoadFromStreamRef result{};
};

inline constexpr PanelLoadFromStreamCall panel_load_from_stream_calls[] = {
    {panel_load_from_stream_calls_extract_int, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {panel_load_from_stream_calls_load_window,
     2,
     {{panel_load_from_stream_panel_store, 0}, {-1, 0}},
     {-1, 0}},
    {panel_load_from_stream_calls_extract_int, 2, {{-1, 3735928559}, {-2, 0}}, {-1, 0}},
    {panel_load_from_stream_calls_load_window,
     2,
     {{panel_load_from_stream_panel_store, 0}, {-1, 3735928559}},
     {-1, 0}},
};
// End of reference cases tnxwkswsns.

// Reference cases, generated: set mqkrkthpqk, 4 cases. Do not edit by hand.
enum ReadAnchorKeysBuffer : int8_t {
    read_anchor_keys_layer,
    read_anchor_keys_text,
    read_anchor_keys_block
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadAnchorKeysRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadAnchorKeysCase {
    const char* name{};
    ReadAnchorKeysRef record{};
    uint32_t section{};
    int32_t layer_anchor_x{};
    int32_t layer_anchor_y{};
    int32_t layer_color{};
    ReadAnchorKeysRef layer_characters{};
    uint32_t layer_length{};
    uint32_t layer_capacity{};
    /// Index into read_anchor_keys_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_anchor_keys_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadAnchorKeysCase read_anchor_keys_cases[] = {
    {"placed",
     {read_anchor_keys_layer, 0},
     286331153u,
     0,
     0,
     0,
     {read_anchor_keys_text, 1},
     2u,
     31u,
     0,
     10,
     0,
     4},
    {"empty_name", {read_anchor_keys_layer, 0}, 286331153u, 0, 0, 0, {-1, 0}, 0u, 0u, 10, 3, 4, 4},
    {"shared_cleared",
     {read_anchor_keys_layer, 0},
     286331153u,
     0,
     0,
     0,
     {read_anchor_keys_text, 1},
     4u,
     31u,
     13,
     7,
     8,
     4},
    {"fresh_none",
     {read_anchor_keys_layer, 0},
     286331153u,
     0,
     0,
     0,
     {-1, 0},
     0u,
     0u,
     20,
     10,
     12,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadAnchorKeysChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadAnchorKeysChange read_anchor_keys_changes[] = {
    {read_anchor_keys_layer, 0, 0x0c},  {read_anchor_keys_layer, 4, 0x22},
    {read_anchor_keys_layer, 8, 0x38},  {read_anchor_keys_layer, 20, 0x06},
    {read_anchor_keys_text, 1, 0x62},   {read_anchor_keys_text, 2, 0x61},
    {read_anchor_keys_text, 3, 0x6e},   {read_anchor_keys_text, 4, 0x6e},
    {read_anchor_keys_text, 5, 0x65},   {read_anchor_keys_text, 6, 0x72},
    {read_anchor_keys_layer, 0, 0x01},  {read_anchor_keys_layer, 4, 0x02},
    {read_anchor_keys_layer, 8, 0x03},  {read_anchor_keys_layer, 8, 0xf6},
    {read_anchor_keys_layer, 16, 0x00}, {read_anchor_keys_layer, 17, 0x00},
    {read_anchor_keys_layer, 19, 0x00}, {read_anchor_keys_layer, 20, 0x00},
    {read_anchor_keys_layer, 24, 0x00}, {read_anchor_keys_text, 0, 0x02},
    {read_anchor_keys_layer, 8, 0xf6},  {read_anchor_keys_layer, 16, 0x01},
    {read_anchor_keys_layer, 17, 0x12}, {read_anchor_keys_layer, 19, 0x38},
    {read_anchor_keys_layer, 20, 0x04}, {read_anchor_keys_layer, 24, 0x1f},
    {read_anchor_keys_block, 1, 0x6e},  {read_anchor_keys_block, 2, 0x6f},
    {read_anchor_keys_block, 3, 0x6e},  {read_anchor_keys_block, 4, 0x65},
};

enum ReadAnchorKeysCalled : uint8_t {
    read_anchor_keys_calls_read_int,
    read_anchor_keys_calls_read_text,
    read_anchor_keys_calls_alloc,
    read_anchor_keys_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadAnchorKeysCall {
    ReadAnchorKeysCalled called{};
    uint8_t argument_count{};
    ReadAnchorKeysRef arguments[5]{};
    ReadAnchorKeysRef result{};
};

inline constexpr ReadAnchorKeysCall read_anchor_keys_calls[] = {
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 12}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 34}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 246}}, {-1, 56}},
    {read_anchor_keys_calls_read_text,
     5,
     {{-1, 286331153}, {-2, 0}, {-3, 0}, {-1, 255}, {-3, 0}},
     {-1, 1}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 246}}, {-1, 3}},
    {read_anchor_keys_calls_read_text,
     5,
     {{-1, 286331153}, {-2, 0}, {-3, 0}, {-1, 255}, {-3, 0}},
     {-1, 0}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 246}}, {-1, 246}},
    {read_anchor_keys_calls_read_text,
     5,
     {{-1, 286331153}, {-2, 0}, {-3, 0}, {-1, 255}, {-3, 0}},
     {-1, 0}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_anchor_keys_calls_read_int, 3, {{-1, 286331153}, {-3, 0}, {-1, 246}}, {-1, 246}},
    {read_anchor_keys_calls_read_text,
     5,
     {{-1, 286331153}, {-2, 0}, {-3, 0}, {-1, 255}, {-3, 0}},
     {-1, 0}},
    {read_anchor_keys_calls_alloc, 1, {{-1, 33}}, {read_anchor_keys_block, 0}},
};
// End of reference cases mqkrkthpqk.

// Reference cases, generated: set wyysytmsqj, 2 cases. Do not edit by hand.
enum ReadDelayAndLayerBuffer : int8_t { read_delay_and_layer_list_store };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadDelayAndLayerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadDelayAndLayerCase {
    const char* name{};
    ReadDelayAndLayerRef list{};
    uint32_t document{};
    uint32_t list_store_head{};
    int32_t list_store_count{};
    int32_t list_store_delay{};
    /// Index into read_delay_and_layer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_delay_and_layer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadDelayAndLayerCase read_delay_and_layer_cases[] = {
    {"no_entries", {read_delay_and_layer_list_store, 0}, 572662306u, 0u, 0, 99, 0, 1, 0, 2},
    {"negative_count", {read_delay_and_layer_list_store, 0}, 572662306u, 0u, 4, 1, 1, 1, 2, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadDelayAndLayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadDelayAndLayerChange read_delay_and_layer_changes[] = {
    {read_delay_and_layer_list_store, 12, 0x07},
    {read_delay_and_layer_list_store, 12, 0x03},
};

enum ReadDelayAndLayerCalled : uint8_t {
    read_delay_and_layer_calls_read_int,
    read_delay_and_layer_calls_entry_count
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadDelayAndLayerCall {
    ReadDelayAndLayerCalled called{};
    uint8_t argument_count{};
    ReadDelayAndLayerRef arguments[3]{};
    ReadDelayAndLayerRef result{};
};

inline constexpr ReadDelayAndLayerCall read_delay_and_layer_calls[] = {
    {read_delay_and_layer_calls_read_int, 3, {{-1, 572662306}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_delay_and_layer_calls_entry_count, 1, {{-1, 572662306}}, {-1, 0}},
    {read_delay_and_layer_calls_read_int, 3, {{-1, 572662306}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {read_delay_and_layer_calls_entry_count, 1, {{-1, 572662306}}, {-1, 4294967295}},
};
// End of reference cases wyysytmsqj.

// Reference cases, generated: set mxpwmqzwjr, 3 cases. Do not edit by hand.
enum GadgetDrawBuffer : int8_t { gadget_draw_gadget, gadget_draw_pictures };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GadgetDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GadgetDrawCase {
    const char* name{};
    GadgetDrawRef window{};
    int32_t gadget_left{};
    int32_t gadget_top{};
    int32_t gadget_width{};
    int32_t gadget_height{};
    int32_t gadget_color{};
    int32_t gadget_state{};
    GadgetDrawRef gadget_frames{};
    int32_t pictures_image{};
    /// Index into gadget_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GadgetDrawCase gadget_draw_cases[] = {
    {"hidden", {gadget_draw_gadget, 0}, 0, 0, 0, 0, 0, 0, {-1, 0}, 0, 0, 2},
    {"image", {gadget_draw_gadget, 0}, 3, 4, 50, 60, 0, 0, {gadget_draw_pictures, 0}, 21, 2, 4},
    {"color", {gadget_draw_gadget, 0}, 3, 0, 50, 50, 4, 0, {gadget_draw_pictures, 0}, -1, 6, 4},
};

enum GadgetDrawCalled : uint8_t {
    gadget_draw_calls_shown,
    gadget_draw_calls_draw_image,
    gadget_draw_calls_fill,
    gadget_draw_calls_children,
    gadget_draw_calls_plain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GadgetDrawCall {
    GadgetDrawCalled called{};
    uint8_t argument_count{};
    GadgetDrawRef arguments[5]{};
    GadgetDrawRef result{};
};

inline constexpr GadgetDrawCall gadget_draw_calls[] = {
    {gadget_draw_calls_shown, 1, {{gadget_draw_gadget, 0}}, {-1, 0}},
    {gadget_draw_calls_plain, 1, {{gadget_draw_gadget, 0}}, {-1, 1}},
    {gadget_draw_calls_shown, 1, {{gadget_draw_gadget, 0}}, {-1, 1}},
    {gadget_draw_calls_draw_image, 5, {{-1, 3}, {-1, 4}, {-1, 50}, {-1, 60}, {-1, 21}}, {-1, 0}},
    {gadget_draw_calls_children, 1, {{gadget_draw_gadget, 0}}, {-1, 0}},
    {gadget_draw_calls_plain, 1, {{gadget_draw_gadget, 0}}, {-1, 1}},
    {gadget_draw_calls_shown, 1, {{gadget_draw_gadget, 0}}, {-1, 1}},
    {gadget_draw_calls_fill, 5, {{-1, 3}, {-1, 0}, {-1, 50}, {-1, 50}, {-1, 4}}, {-1, 0}},
    {gadget_draw_calls_children, 1, {{gadget_draw_gadget, 0}}, {-1, 0}},
    {gadget_draw_calls_plain, 1, {{gadget_draw_gadget, 0}}, {-1, 1}},
};
// End of reference cases mxpwmqzwjr.

// Reference cases, generated: set tmkhttymht, 3 cases. Do not edit by hand.
enum PanelDrawBuffer : int8_t { panel_draw_panel, panel_draw_pictures };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanelDrawCase {
    const char* name{};
    PanelDrawRef window{};
    int32_t panel_left{};
    int32_t panel_top{};
    int32_t panel_width{};
    int32_t panel_height{};
    int32_t panel_color{};
    int32_t panel_state{};
    PanelDrawRef panel_frames{};
    int32_t pictures_image{};
    /// Index into panel_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanelDrawCase panel_draw_cases[] = {
    {"hidden", {panel_draw_panel, 0}, 0, 0, 0, 0, 0, 0, {-1, 0}, 0, 0, 2},
    {"image", {panel_draw_panel, 0}, 8, 9, 20, 21, 0, 0, {panel_draw_pictures, 0}, 21, 2, 4},
    {"color", {panel_draw_panel, 0}, 8, 1, 20, 21, 4, 0, {panel_draw_pictures, 0}, -1, 6, 4},
};

enum PanelDrawCalled : uint8_t {
    panel_draw_calls_shown,
    panel_draw_calls_draw_image,
    panel_draw_calls_fill,
    panel_draw_calls_children,
    panel_draw_calls_plain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelDrawCall {
    PanelDrawCalled called{};
    uint8_t argument_count{};
    PanelDrawRef arguments[5]{};
    PanelDrawRef result{};
};

inline constexpr PanelDrawCall panel_draw_calls[] = {
    {panel_draw_calls_shown, 1, {{panel_draw_panel, 0}}, {-1, 0}},
    {panel_draw_calls_plain, 1, {{panel_draw_panel, 0}}, {-1, 1}},
    {panel_draw_calls_shown, 1, {{panel_draw_panel, 0}}, {-1, 1}},
    {panel_draw_calls_draw_image, 5, {{-1, 8}, {-1, 9}, {-1, 20}, {-1, 21}, {-1, 21}}, {-1, 0}},
    {panel_draw_calls_children, 1, {{panel_draw_panel, 0}}, {-1, 0}},
    {panel_draw_calls_plain, 1, {{panel_draw_panel, 0}}, {-1, 1}},
    {panel_draw_calls_shown, 1, {{panel_draw_panel, 0}}, {-1, 1}},
    {panel_draw_calls_fill, 5, {{-1, 8}, {-1, 1}, {-1, 20}, {-1, 21}, {-1, 4}}, {-1, 0}},
    {panel_draw_calls_children, 1, {{panel_draw_panel, 0}}, {-1, 0}},
    {panel_draw_calls_plain, 1, {{panel_draw_panel, 0}}, {-1, 1}},
};
// End of reference cases tmkhttymht.

// Reference cases, generated: set tthywtzkwx, 1 case. Do not edit by hand.
enum SliderConstructBuffer : int8_t { slider_construct_store };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SliderConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SliderConstructCase {
    const char* name{};
    SliderConstructRef slider{};
    int32_t store_maximum{};
    int32_t store_value{};
    int32_t store_step{};
    int32_t store_track_start{};
    int32_t store_track_end{};
    int32_t store_repeat_count{};
    int32_t store_repeat_delay{};
    uint32_t result{};
    /// Index into slider_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SliderConstructCase slider_construct_cases[] = {
    {"fresh", {slider_construct_store, 0}, 9, 9, 9, 9, 9, 9, 9, 939528192u, 0, 10, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SliderConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SliderConstructChange slider_construct_changes[] = {
    {slider_construct_store, 0, 0x10},
    {slider_construct_store, 1, 0xf7},
    {slider_construct_store, 2, 0xc2},
    {slider_construct_store, 121, 0x64},
    {slider_construct_store, 125, 0x32},
    {slider_construct_store, 129, 0x01},
    {slider_construct_store, 133, 0x00},
    {slider_construct_store, 137, 0x00},
    {slider_construct_store, 141, 0x00},
    {slider_construct_store, 145, 0x1e},
};

enum SliderConstructCalled : uint8_t {
    slider_construct_calls_base,
    slider_construct_calls_states,
    slider_construct_calls_index
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SliderConstructCall {
    SliderConstructCalled called{};
    uint8_t argument_count{};
    SliderConstructRef arguments[2]{};
    SliderConstructRef result{};
};

inline constexpr SliderConstructCall slider_construct_calls[] = {
    {slider_construct_calls_base, 1, {{slider_construct_store, 0}}, {-1, 0}},
    {slider_construct_calls_states, 2, {{slider_construct_store, 0}, {-1, 3}}, {-1, 0}},
    {slider_construct_calls_index, 2, {{slider_construct_store, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases tthywtzkwx.

// clang-format off
// Reference cases, generated: set mghrmnjzkx, 5 cases. Do not edit by hand.
enum GadgetDrawParentBuffer : int8_t { gadget_draw_parent_child, gadget_draw_parent_parent, gadget_draw_parent_grand, gadget_draw_parent_pictures };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GadgetDrawParentRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GadgetDrawParentCase {
    const char* name{};
    GadgetDrawParentRef window{};
    int32_t child_left{};
    int32_t child_top{};
    int32_t child_width{};
    int32_t child_height{};
    uint8_t child_visible{};
    int32_t child_color{};
    GadgetDrawParentRef child_parent{};
    int32_t child_state{};
    GadgetDrawParentRef child_frames{};
    uint8_t parent_visible{};
    GadgetDrawParentRef parent_parent{};
    uint8_t grand_visible{};
    int32_t pictures_image{};
    /// Index into gadget_draw_parent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GadgetDrawParentCase gadget_draw_parent_cases[] = {
    {"hidden parent, shown child", {gadget_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {gadget_draw_parent_parent, 0}, 0, {gadget_draw_parent_pictures, 0}, 0u, {-1, 0}, 0u, 21, 0, 1},
    {"shown parent, shown child", {gadget_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {gadget_draw_parent_parent, 0}, 0, {gadget_draw_parent_pictures, 0}, 1u, {-1, 0}, 0u, 21, 1, 3},
    {"shown parent, hidden child", {gadget_draw_parent_child, 0}, 3, 4, 50, 60, 0u, 4, {gadget_draw_parent_parent, 0}, 0, {gadget_draw_parent_pictures, 0}, 1u, {-1, 0}, 0u, 21, 4, 1},
    {"hidden grandparent, shown parent and child", {gadget_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {gadget_draw_parent_parent, 0}, 0, {gadget_draw_parent_pictures, 0}, 1u, {gadget_draw_parent_grand, 0}, 0u, 21, 5, 1},
    {"shown grandparent, no image, colour", {gadget_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {gadget_draw_parent_parent, 0}, 0, {gadget_draw_parent_pictures, 0}, 1u, {gadget_draw_parent_grand, 0}, 1u, -1, 6, 3},
};
enum GadgetDrawParentCalled : uint8_t { gadget_draw_parent_calls_draw_image, gadget_draw_parent_calls_fill, gadget_draw_parent_calls_children, gadget_draw_parent_calls_plain };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GadgetDrawParentCall {
    GadgetDrawParentCalled called{};
    uint8_t argument_count{};
    GadgetDrawParentRef arguments[5]{};
    GadgetDrawParentRef result{};
};
inline constexpr GadgetDrawParentCall gadget_draw_parent_calls[] = {
    {gadget_draw_parent_calls_plain, 1, {{gadget_draw_parent_child, 0}}, {-1, 1}},
    {gadget_draw_parent_calls_draw_image, 5, {{-1, 3}, {-1, 4}, {-1, 50}, {-1, 60}, {-1, 21}}, {-1, 0}},
    {gadget_draw_parent_calls_children, 1, {{gadget_draw_parent_child, 0}}, {-1, 0}},
    {gadget_draw_parent_calls_plain, 1, {{gadget_draw_parent_child, 0}}, {-1, 1}},
    {gadget_draw_parent_calls_plain, 1, {{gadget_draw_parent_child, 0}}, {-1, 1}},
    {gadget_draw_parent_calls_plain, 1, {{gadget_draw_parent_child, 0}}, {-1, 1}},
    {gadget_draw_parent_calls_fill, 5, {{-1, 3}, {-1, 4}, {-1, 50}, {-1, 60}, {-1, 4}}, {-1, 0}},
    {gadget_draw_parent_calls_children, 1, {{gadget_draw_parent_child, 0}}, {-1, 0}},
    {gadget_draw_parent_calls_plain, 1, {{gadget_draw_parent_child, 0}}, {-1, 1}},
};
// End of reference cases mghrmnjzkx.

// Reference cases, generated: set wyzkvsvtxr, 5 cases. Do not edit by hand.
enum PanelDrawParentBuffer : int8_t { panel_draw_parent_child, panel_draw_parent_parent, panel_draw_parent_grand, panel_draw_parent_pictures };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelDrawParentRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PanelDrawParentCase {
    const char* name{};
    PanelDrawParentRef window{};
    int32_t child_left{};
    int32_t child_top{};
    int32_t child_width{};
    int32_t child_height{};
    uint8_t child_visible{};
    int32_t child_color{};
    PanelDrawParentRef child_parent{};
    int32_t child_state{};
    PanelDrawParentRef child_frames{};
    uint8_t parent_visible{};
    PanelDrawParentRef parent_parent{};
    uint8_t grand_visible{};
    int32_t pictures_image{};
    /// Index into panel_draw_parent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PanelDrawParentCase panel_draw_parent_cases[] = {
    {"hidden parent, shown child", {panel_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {panel_draw_parent_parent, 0}, 0, {panel_draw_parent_pictures, 0}, 0u, {-1, 0}, 0u, 21, 0, 1},
    {"shown parent, shown child", {panel_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {panel_draw_parent_parent, 0}, 0, {panel_draw_parent_pictures, 0}, 1u, {-1, 0}, 0u, 21, 1, 3},
    {"shown parent, hidden child", {panel_draw_parent_child, 0}, 3, 4, 50, 60, 0u, 4, {panel_draw_parent_parent, 0}, 0, {panel_draw_parent_pictures, 0}, 1u, {-1, 0}, 0u, 21, 4, 1},
    {"hidden grandparent, shown parent and child", {panel_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {panel_draw_parent_parent, 0}, 0, {panel_draw_parent_pictures, 0}, 1u, {panel_draw_parent_grand, 0}, 0u, 21, 5, 1},
    {"shown grandparent, no image, colour", {panel_draw_parent_child, 0}, 3, 4, 50, 60, 1u, 4, {panel_draw_parent_parent, 0}, 0, {panel_draw_parent_pictures, 0}, 1u, {panel_draw_parent_grand, 0}, 1u, -1, 6, 3},
};
enum PanelDrawParentCalled : uint8_t { panel_draw_parent_calls_draw_image, panel_draw_parent_calls_fill, panel_draw_parent_calls_children, panel_draw_parent_calls_plain };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelDrawParentCall {
    PanelDrawParentCalled called{};
    uint8_t argument_count{};
    PanelDrawParentRef arguments[5]{};
    PanelDrawParentRef result{};
};
inline constexpr PanelDrawParentCall panel_draw_parent_calls[] = {
    {panel_draw_parent_calls_plain, 1, {{panel_draw_parent_child, 0}}, {-1, 1}},
    {panel_draw_parent_calls_draw_image, 5, {{-1, 3}, {-1, 4}, {-1, 50}, {-1, 60}, {-1, 21}}, {-1, 0}},
    {panel_draw_parent_calls_children, 1, {{panel_draw_parent_child, 0}}, {-1, 0}},
    {panel_draw_parent_calls_plain, 1, {{panel_draw_parent_child, 0}}, {-1, 1}},
    {panel_draw_parent_calls_plain, 1, {{panel_draw_parent_child, 0}}, {-1, 1}},
    {panel_draw_parent_calls_plain, 1, {{panel_draw_parent_child, 0}}, {-1, 1}},
    {panel_draw_parent_calls_fill, 5, {{-1, 3}, {-1, 4}, {-1, 50}, {-1, 60}, {-1, 4}}, {-1, 0}},
    {panel_draw_parent_calls_children, 1, {{panel_draw_parent_child, 0}}, {-1, 0}},
    {panel_draw_parent_calls_plain, 1, {{panel_draw_parent_child, 0}}, {-1, 1}},
};
// End of reference cases wyzkvsvtxr.

// Reference cases, generated: set mqxkxpwrts, 1 case. Do not edit by hand.
enum GadgetDrawChildrenBuffer : int8_t { gadget_draw_children_gadget, gadget_draw_children_kids, gadget_draw_children_first, gadget_draw_children_second, gadget_draw_children_pictures };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GadgetDrawChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GadgetDrawChildrenCase {
    const char* name{};
    GadgetDrawChildrenRef window{};
    int32_t gadget_left{};
    int32_t gadget_top{};
    int32_t gadget_width{};
    int32_t gadget_height{};
    uint8_t gadget_visible{};
    int32_t gadget_color{};
    GadgetDrawChildrenRef gadget_kids_begin{};
    GadgetDrawChildrenRef gadget_kids_end{};
    int32_t gadget_state{};
    GadgetDrawChildrenRef gadget_frames{};
    GadgetDrawChildrenRef kids_entries[3]{};
    int32_t pictures_image{};
    /// Index into gadget_draw_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GadgetDrawChildrenCase gadget_draw_children_cases[] = {
    {"two children and an empty entry", {gadget_draw_children_gadget, 0}, 3, 4, 50, 60, 1u, 4, {gadget_draw_children_kids, 0}, {-1, 939528460}, 0, {gadget_draw_children_pictures, 0}, {{gadget_draw_children_first, 0}, {-1, 0}, {gadget_draw_children_second, 0}}, 21, 0, 4},
};
enum GadgetDrawChildrenCalled : uint8_t { gadget_draw_children_calls_draw_image, gadget_draw_children_calls_fill, gadget_draw_children_calls_child_draw, gadget_draw_children_calls_plain };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GadgetDrawChildrenCall {
    GadgetDrawChildrenCalled called{};
    uint8_t argument_count{};
    GadgetDrawChildrenRef arguments[5]{};
    GadgetDrawChildrenRef result{};
};
inline constexpr GadgetDrawChildrenCall gadget_draw_children_calls[] = {
    {gadget_draw_children_calls_draw_image, 5, {{-1, 3}, {-1, 4}, {-1, 50}, {-1, 60}, {-1, 21}}, {-1, 0}},
    {gadget_draw_children_calls_child_draw, 2, {{gadget_draw_children_first, 0}, {-2, 0}}, {-1, 1}},
    {gadget_draw_children_calls_child_draw, 2, {{gadget_draw_children_second, 0}, {-2, 0}}, {-1, 1}},
    {gadget_draw_children_calls_plain, 1, {{gadget_draw_children_gadget, 0}}, {-1, 1}},
};
// End of reference cases mqxkxpwrts.
// clang-format on

namespace {

using oa::kingdoms::ui::gui::AnchorLayer;
using oa::kingdoms::ui::gui::AnchorSlot;
using oa::kingdoms::ui::gui::BrushCalls;
using oa::kingdoms::ui::gui::CursorCalls;
using oa::kingdoms::ui::gui::FontCalls;
using oa::kingdoms::ui::gui::GraphicsCalls;
using oa::kingdoms::ui::gui::LayerList;
using oa::kingdoms::ui::gui::LayerReadHooks;
using oa::kingdoms::ui::gui::PanelLoadHooks;
using oa::kingdoms::ui::gui::PanelLoadStream;

const char k_section_token[] = "section";
const char k_entry_token[] = "entry";

struct IdSeen {
    const void* handler = nullptr;
    uint64_t arg = 0;
    int calls = 0;
    int32_t result = 0;
};

IdSeen g_id{};

template <typename Handler, typename Arg>
int32_t id_body(Handler* handler, Arg arg) {
    g_id.handler = handler;
    g_id.arg = reinterpret_cast<uintptr_t>(arg);
    g_id.calls += 1;
    return g_id.result;
}

struct PairSeen {
    const void* handler = nullptr;
    uint64_t stream = 0;
    uint32_t brush = 0;
    int calls = 0;
};

PairSeen g_pair{};

void pair_body(BrushCalls* handler, const void* stream, uint32_t brush) {
    g_pair.handler = handler;
    g_pair.stream = reinterpret_cast<uintptr_t>(stream);
    g_pair.brush = brush;
    g_pair.calls += 1;
}

struct QuadSeen {
    const void* handler = nullptr;
    uint32_t word[4] = {};
    int calls = 0;
};

QuadSeen g_quad{};

void quad_body(
    GraphicsCalls* handler, uint32_t word0, uint32_t word1, uint32_t word2, uint32_t word3
) {
    g_quad.handler = handler;
    g_quad.word[0] = word0;
    g_quad.word[1] = word1;
    g_quad.word[2] = word2;
    g_quad.word[3] = word3;
    g_quad.calls += 1;
}

struct IntSeen {
    const void* section = nullptr;
    const char* key = nullptr;
    int32_t fallback = 0;
};

struct TextSeen {
    const void* section = nullptr;
    const char* key = nullptr;
    int32_t maxlen = 0;
    const char* fallback = nullptr;
};

IntSeen g_ints[8]{};
int g_int_count = 0;
int32_t g_int_results[8]{};
TextSeen g_text{};
int g_text_count = 0;
const char* g_text_value = "";
int g_count_calls = 0;
int32_t g_count_result = 0;
int32_t g_count_sequence[4]{};
int g_count_sequence_len = 0;
char g_found_text[16][16]{};
const char* g_found[16]{};
int g_found_count = 0;
const char* g_miss = nullptr;
PanelLoadStream* g_loaded = nullptr;
oa::kingdoms::KingdomsPanel* g_loaded_panel = nullptr;
int g_load_calls = 0;

int32_t read_int(void*, const void* section, const char* key, int32_t fallback) {
    const int slot = g_int_count;
    if (slot < 8) {
        g_ints[slot] = {section, key, fallback};
    }
    g_int_count += 1;
    if (slot < 8) {
        return g_int_results[slot];
    }
    return 0;
}

int32_t read_text(
    void*, const void* section, char* dest, const char* key, int32_t maxlen, const char* fallback
) {
    g_text = {section, key, maxlen, fallback};
    g_text_count += 1;
    std::size_t length = std::strlen(g_text_value);
    std::memcpy(dest, g_text_value, length + 1);
    if (maxlen > 0) {
        dest[maxlen - 1] = '\0';
    }
    return 0;
}

int32_t entry_count(void*, const void*) {
    const int slot = g_count_calls;
    g_count_calls += 1;
    if (g_count_sequence_len > 0) {
        const int index = slot < g_count_sequence_len ? slot : g_count_sequence_len - 1;
        return g_count_sequence[index];
    }
    return g_count_result;
}

struct StoredNode {
    oa::kingdoms::oa_ref32 back = 0;
    oa::kingdoms::oa_ref32 forward = 0;
    oa::kingdoms::ui::gui::AnchorLayer layer{};
    uint8_t storage[257]{};
};

StoredNode g_nodes[16]{};
int g_allocs = 0;

oa::kingdoms::oa_ref32 node_forward(void*, oa::kingdoms::oa_ref32 node) {
    return g_nodes[node].forward;
}

void set_node_forward(void*, oa::kingdoms::oa_ref32 node, oa::kingdoms::oa_ref32 value) {
    g_nodes[node].forward = value;
}

void set_node_back(void*, oa::kingdoms::oa_ref32 node, oa::kingdoms::oa_ref32 value) {
    g_nodes[node].back = value;
}

oa::kingdoms::oa_ref32
allocate_node(void*, oa::kingdoms::oa_ref32 head, oa::kingdoms::oa_ref32 next) {
    g_allocs += 1;
    const oa::kingdoms::oa_ref32 id = static_cast<oa::kingdoms::oa_ref32>(g_allocs + 1);
    g_nodes[id].back = head == 0 ? id : head;
    g_nodes[id].forward = next == 0 ? id : next;
    return id;
}

void copy_layer(void*, oa::kingdoms::oa_ref32 node, const oa::kingdoms::ui::gui::AnchorSlot* slot) {
    g_nodes[node].layer = slot->layer;
    std::memcpy(g_nodes[node].storage, slot->filename_storage, sizeof g_nodes[node].storage);
}

oa::kingdoms::oa_ref32 forward_zero(void*, oa::kingdoms::oa_ref32) {
    return 0;
}

void bind_nodes(oa::kingdoms::ui::gui::LayerReadHooks& hooks) {
    hooks.node_forward = node_forward;
    hooks.set_node_forward = set_node_forward;
    hooks.set_node_back = set_node_back;
    hooks.allocate_node = allocate_node;
    hooks.copy_layer = copy_layer;
}

void reset_nodes() {
    for (StoredNode& node : g_nodes) {
        node = {};
    }
    g_allocs = 0;
    g_nodes[1].back = 1;
    g_nodes[1].forward = 1;
}

const void* find_entry(void*, const void*, const char* name) {
    if (g_found_count < 16) {
        int index = 0;
        while (name[index] != '\0' && index < 15) {
            g_found_text[g_found_count][index] = name[index];
            index += 1;
        }
        g_found_text[g_found_count][index] = '\0';
        g_found[g_found_count] = g_found_text[g_found_count];
    }
    g_found_count += 1;
    if (g_miss != nullptr && std::strcmp(name, g_miss) == 0) {
        return nullptr;
    }
    return k_entry_token;
}

void load_window(void*, oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream) {
    g_loaded_panel = panel;
    g_loaded = stream;
    g_load_calls += 1;
}

void reset_reads() {
    g_int_count = 0;
    g_text_count = 0;
    g_text = {};
    g_count_calls = 0;
    g_count_sequence_len = 0;
    g_found_count = 0;
    g_miss = nullptr;
}

const void* word_pointer(int64_t word) {
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(word));
}

template <typename Case, typename Call, typename Invoke>
void check_id(const Case& item, const Call* calls, Invoke invoke) {
    g_id = {};
    if (item.call_count != 0) {
        g_id.result = static_cast<int32_t>(calls[item.first_call].result.offset);
    }
    const uint32_t got = static_cast<uint32_t>(invoke(item));
    OA_CHECK(got == item.result);
    OA_CHECK(g_id.calls == static_cast<int>(item.call_count));
    if (item.call_count != 0) {
        const Call& call = calls[item.first_call];
        OA_CHECK(g_id.arg == static_cast<uint64_t>(call.arguments[1].offset));
        OA_CHECK(g_id.handler != nullptr);
    }
}

void check_fonts() {
    for (const LoadFontStreamCase& item : load_font_stream_cases) {
        check_id(item, load_font_stream_calls, [&](const LoadFontStreamCase& row) {
            FontCalls fonts{};
            FontCalls* handler = nullptr;
            if (row.call_count != 0) {
                fonts.load_stream = id_body<FontCalls, const void*>;
                handler = &fonts;
            }
            return oa::kingdoms::ui::gui::gui_load_font_stream(handler, word_pointer(row.stream));
        });
    }
}

void check_colors() {
    for (const LoadColorStreamCase& item : load_color_stream_cases) {
        check_id(item, load_color_stream_calls, [&](const LoadColorStreamCase& row) {
            BrushCalls brushes{};
            BrushCalls* handler = nullptr;
            if (row.call_count != 0) {
                brushes.load_stream = id_body<BrushCalls, const void*>;
                handler = &brushes;
            }
            return oa::kingdoms::ui::gui::gui_load_color_stream(handler, word_pointer(row.stream));
        });
    }
}

void check_color_pairs() {
    for (const ForwardColorPairCase& item : forward_color_pair_cases) {
        g_pair = {};
        BrushCalls brushes{};
        BrushCalls* handler = nullptr;
        if (item.call_count != 0) {
            brushes.write_color = pair_body;
            handler = &brushes;
        }
        oa::kingdoms::ui::gui::gui_forward_color_pair(
            handler, word_pointer(item.stream), item.brush
        );
        OA_CHECK(g_pair.calls == static_cast<int>(item.call_count));
        if (item.call_count != 0) {
            const ForwardColorPairCall& call = forward_color_pair_calls[item.first_call];
            OA_CHECK(g_pair.handler == handler);
            OA_CHECK(g_pair.stream == static_cast<uint64_t>(call.arguments[1].offset));
            OA_CHECK(g_pair.brush == static_cast<uint32_t>(call.arguments[2].offset));
        }
    }
}

void check_cursor_names() {
    for (const LoadCursorByNameCase& item : load_cursor_by_name_cases) {
        check_id(item, load_cursor_by_name_calls, [&](const LoadCursorByNameCase& row) {
            CursorCalls cursors{};
            CursorCalls* handler = nullptr;
            if (row.call_count != 0) {
                cursors.load_name = id_body<CursorCalls, const char*>;
                handler = &cursors;
            }
            return oa::kingdoms::ui::gui::gui_load_cursor_by_name(
                handler, static_cast<const char*>(word_pointer(row.cursor_name))
            );
        });
    }
}

void check_cursor_streams() {
    for (const LoadCursorStreamCase& item : load_cursor_stream_cases) {
        check_id(item, load_cursor_stream_calls, [&](const LoadCursorStreamCase& row) {
            CursorCalls cursors{};
            CursorCalls* handler = nullptr;
            if (row.call_count != 0) {
                cursors.load_stream = id_body<CursorCalls, const void*>;
                handler = &cursors;
            }
            return oa::kingdoms::ui::gui::gui_load_cursor_stream(handler, word_pointer(row.stream));
        });
    }
}

void check_quads(const auto& cases, const auto* calls, bool fill) {
    for (const auto& item : cases) {
        g_quad = {};
        GraphicsCalls graphics{};
        GraphicsCalls* handler = nullptr;
        if (item.call_count != 0) {
            if (fill) {
                graphics.fill = quad_body;
            } else {
                graphics.draw = quad_body;
            }
            handler = &graphics;
        }
        if (fill) {
            oa::kingdoms::ui::gui::gui_forward_draw_next(
                handler, item.first, item.second, item.third, item.fourth
            );
        } else {
            oa::kingdoms::ui::gui::gui_forward_draw(
                handler, item.first, item.second, item.third, item.fourth
            );
        }
        OA_CHECK(g_quad.calls == static_cast<int>(item.call_count));
        if (item.call_count != 0) {
            const auto& call = calls[item.first_call];
            OA_CHECK(g_quad.handler == handler);
            for (int index = 0; index < 4; ++index) {
                const auto word = static_cast<uint32_t>(call.arguments[index + 1].offset);
                OA_CHECK(g_quad.word[index] == word);
            }
        }
    }
}

void prepare_anchor(const char* text, const ReadAnchorKeysCase& item) {
    reset_reads();
    g_text_value = text;
    for (int index = 0; index < 3; ++index) {
        g_int_results[index] =
            static_cast<int32_t>(read_anchor_keys_calls[item.first_call + index].result.offset);
    }
}

void check_anchor_calls(const void* section, const ReadAnchorKeysCase& item) {
    OA_CHECK(g_int_count == 3);
    OA_CHECK(g_text_count == 1);
    OA_CHECK(std::strcmp(g_ints[0].key, "AnchorX") == 0);
    OA_CHECK(std::strcmp(g_ints[1].key, "AnchorY") == 0);
    OA_CHECK(std::strcmp(g_ints[2].key, "XColor") == 0);
    OA_CHECK(std::strcmp(g_text.key, "Filename") == 0);
    OA_CHECK(std::strcmp(g_text.fallback, "none") == 0);
    OA_CHECK(g_ints[0].section == section);
    OA_CHECK(g_text.section == section);
    const ReadAnchorKeysCall* call = read_anchor_keys_calls + item.first_call;
    OA_CHECK(g_ints[0].fallback == call[0].arguments[2].offset);
    OA_CHECK(g_ints[1].fallback == call[1].arguments[2].offset);
    OA_CHECK(g_ints[2].fallback == call[2].arguments[2].offset);
    OA_CHECK(g_text.maxlen == call[3].arguments[3].offset);
}

void check_anchors() {
    LayerReadHooks hooks{};
    hooks.read_int = read_int;
    hooks.read_text = read_text;
    for (const ReadAnchorKeysCase& item : read_anchor_keys_cases) {
        AnchorSlot slot{};
        const char* text = "";
        if (std::strcmp(item.name, "placed") == 0) {
            slot.layer.filename.characters = 1;
            slot.layer.filename.length = item.layer_length;
            slot.layer.filename.capacity = item.layer_capacity;
            slot.filename_storage[1] = 'a';
            slot.filename_storage[2] = 'b';
            text = "banner";
        } else if (std::strcmp(item.name, "shared_cleared") == 0) {
            slot.layer.filename.characters = 1;
            slot.layer.filename.length = item.layer_length;
            slot.layer.filename.capacity = item.layer_capacity;
            slot.filename_storage[0] = 3;
            slot.filename_storage[1] = 'a';
            text = "";
        } else if (std::strcmp(item.name, "fresh_none") == 0) {
            text = "none";
        }
        prepare_anchor(text, item);
        oa::kingdoms::ui::gui::gui_read_anchor_keys(slot, k_section_token, hooks);
        check_anchor_calls(k_section_token, item);
        const ReadAnchorKeysChange* change = read_anchor_keys_changes + item.first_change;
        if (std::strcmp(item.name, "placed") == 0) {
            OA_CHECK(slot.layer.anchor_x == change[0].value);
            OA_CHECK(slot.layer.anchor_y == change[1].value);
            OA_CHECK(slot.layer.color == change[2].value);
            OA_CHECK(slot.layer.filename.length == change[3].value);
            OA_CHECK(slot.layer.filename.capacity == item.layer_capacity);
            OA_CHECK(slot.layer.filename.characters == 1);
            OA_CHECK(slot.filename_storage[0] == 0);
            for (uint32_t index = 0; index < slot.layer.filename.length; ++index) {
                OA_CHECK(slot.filename_storage[1 + index] == change[4 + index].value);
            }
            OA_CHECK(slot.filename_storage[1 + slot.layer.filename.length] == 0);
        } else if (std::strcmp(item.name, "empty_name") == 0) {
            OA_CHECK(slot.layer.anchor_x == change[0].value);
            OA_CHECK(slot.layer.anchor_y == change[1].value);
            OA_CHECK(slot.layer.color == change[2].value);
            OA_CHECK(slot.layer.filename.characters == 0);
            OA_CHECK(slot.layer.filename.length == item.layer_length);
            OA_CHECK(slot.layer.filename.capacity == item.layer_capacity);
        } else if (std::strcmp(item.name, "shared_cleared") == 0) {
            OA_CHECK(slot.layer.color == change[0].value);
            OA_CHECK(slot.layer.filename.characters == 0);
            OA_CHECK(slot.layer.filename.length == change[4].value);
            OA_CHECK(slot.layer.filename.capacity == change[5].value);
            OA_CHECK(slot.filename_storage[0] == change[6].value);
        } else if (std::strcmp(item.name, "fresh_none") == 0) {
            OA_CHECK(slot.layer.anchor_x == 0);
            OA_CHECK(slot.layer.anchor_y == 0);
            OA_CHECK(slot.layer.color == change[0].value);
            OA_CHECK(slot.layer.filename.characters != 0);
            OA_CHECK(slot.layer.filename.length == change[4].value);
            OA_CHECK(slot.layer.filename.capacity == change[5].value);
            OA_CHECK(slot.filename_storage[0] == 0);
            for (int index = 0; index < 4; ++index) {
                OA_CHECK(slot.filename_storage[1 + index] == change[6 + index].value);
            }
            OA_CHECK(slot.filename_storage[5] == 0);
        } else {
            OA_CHECK(false);
        }
    }

    AnchorLayer blank{};
    OA_CHECK(blank.anchor_x == 0);
    OA_CHECK(blank.anchor_y == 0);
    OA_CHECK(blank.color == 0);
    LayerList bare{};
    OA_CHECK(bare.leading == 0);
    OA_CHECK(bare.node_head == 0);
    OA_CHECK(bare.count == 0);
    OA_CHECK(bare.delay == 0);
    PanelLoadStream fresh{};
    OA_CHECK(fresh.count == 0);
    AnchorSlot room{};
    OA_CHECK(sizeof(room.filename_storage) == 257);
    OA_CHECK(oa::kingdoms::ui::gui::k_layer_name_bytes == 16);

    AnchorSlot owned{};
    owned.layer.filename.characters = 1;
    owned.layer.filename.length = 2;
    owned.layer.filename.capacity = 31;
    owned.filename_storage[0] = 0xff;
    owned.filename_storage[1] = 'a';
    owned.filename_storage[7] = 'X';
    ReadAnchorKeysCase sample = read_anchor_keys_cases[0];
    prepare_anchor("banner", sample);
    oa::kingdoms::ui::gui::gui_read_anchor_keys(owned, k_section_token, hooks);
    OA_CHECK(owned.filename_storage[0] == 0xff);
    OA_CHECK(owned.layer.filename.length == read_anchor_keys_changes[3].value);
    OA_CHECK(owned.layer.filename.capacity == sample.layer_capacity);
    OA_CHECK(owned.filename_storage[7] == 0);

    AnchorSlot zero_share{};
    zero_share.layer.filename.characters = 1;
    zero_share.layer.filename.length = 2;
    zero_share.layer.filename.capacity = 15;
    zero_share.filename_storage[0] = 0;
    prepare_anchor("banner", sample);
    oa::kingdoms::ui::gui::gui_read_anchor_keys(zero_share, k_section_token, hooks);
    OA_CHECK(zero_share.filename_storage[0] == 0);
    OA_CHECK(zero_share.layer.filename.capacity == 15);
    OA_CHECK(zero_share.layer.filename.length == read_anchor_keys_changes[3].value);

    AnchorSlot exact{};
    exact.layer.filename.characters = 1;
    exact.layer.filename.length = 1;
    exact.layer.filename.capacity = 4;
    exact.filename_storage[0] = 0xff;
    prepare_anchor("abcd", sample);
    oa::kingdoms::ui::gui::gui_read_anchor_keys(exact, k_section_token, hooks);
    OA_CHECK(exact.filename_storage[0] == 0xff);
    OA_CHECK(exact.layer.filename.length == 4);
    OA_CHECK(exact.layer.filename.capacity == 4);

    AnchorSlot wide{};
    wide.layer.filename.characters = 1;
    wide.layer.filename.length = 1;
    wide.layer.filename.capacity = 32;
    wide.filename_storage[0] = 0;
    prepare_anchor("ab", sample);
    oa::kingdoms::ui::gui::gui_read_anchor_keys(wide, k_section_token, hooks);
    OA_CHECK(wide.layer.filename.capacity == read_anchor_keys_changes[25].value);
    OA_CHECK(wide.layer.filename.length == 2);
    OA_CHECK(wide.filename_storage[1] == 'a');
    OA_CHECK(wide.filename_storage[2] == 'b');
}

void check_delay_cases() {
    LayerReadHooks hooks{};
    hooks.read_int = read_int;
    hooks.read_text = read_text;
    hooks.entry_count = entry_count;
    hooks.find_entry = find_entry;
    for (const ReadDelayAndLayerCase& item : read_delay_and_layer_cases) {
        reset_reads();
        g_count_result =
            static_cast<int32_t>(read_delay_and_layer_calls[item.first_call + 1].result.offset);
        g_int_results[0] =
            static_cast<int32_t>(read_delay_and_layer_calls[item.first_call].result.offset);
        LayerList list{};
        list.count = item.list_store_count;
        list.delay = item.list_store_delay;
        list.node_head = 1;
        oa::kingdoms::ui::gui::gui_read_delay_and_layer(list, k_section_token, hooks);
        const ReadDelayAndLayerChange& change = read_delay_and_layer_changes[item.first_change];
        OA_CHECK(list.delay == change.value);
        OA_CHECK(list.count == item.list_store_count);
        OA_CHECK(g_int_count == 1);
        OA_CHECK(g_count_calls == 1);
        OA_CHECK(g_found_count == 0);
        OA_CHECK(std::strcmp(g_ints[0].key, "Delay") == 0);
        const auto fallback = read_delay_and_layer_calls[item.first_call].arguments[2].offset;
        OA_CHECK(g_ints[0].fallback == fallback);
        OA_CHECK(g_ints[0].section == k_section_token);
    }
}

void check_layer_walk() {
    LayerReadHooks hooks{};
    hooks.read_int = read_int;
    hooks.read_text = read_text;
    hooks.entry_count = entry_count;
    hooks.find_entry = find_entry;
    bind_nodes(hooks);
    reset_reads();
    reset_nodes();
    g_text_value = "a";
    g_int_results[0] = 9;
    g_count_result = 11;
    LayerList list{};
    list.node_head = 1;
    oa::kingdoms::ui::gui::gui_read_delay_and_layer(list, k_section_token, hooks);
    OA_CHECK(list.delay == 9);
    OA_CHECK(list.count == 11);
    OA_CHECK(list.node_head == 1);
    // One count before the walk and one after each of the 11 layers.
    OA_CHECK(g_count_calls == 12);
    OA_CHECK(g_allocs == 11);
    OA_CHECK(g_nodes[1].forward == 12);
    OA_CHECK(g_nodes[1].back == 2);
    OA_CHECK(g_found_count == 11);
    OA_CHECK(std::strcmp(g_found[0], "Layer0") == 0);
    OA_CHECK(std::strcmp(g_found[10], "Layer10") == 0);
    OA_CHECK(g_nodes[2].layer.filename.length == 1);
    OA_CHECK(g_nodes[2].storage[1] == 'a');

    reset_reads();
    reset_nodes();
    g_text_value = "a";
    g_int_results[0] = 4;
    g_count_result = 3;
    g_miss = "Layer1";
    LayerList stopped{};
    stopped.node_head = 1;
    stopped.count = 4;
    oa::kingdoms::ui::gui::gui_read_delay_and_layer(stopped, k_section_token, hooks);
    OA_CHECK(stopped.delay == 4);
    OA_CHECK(stopped.count == 5);
    // The count is read again after the layer that was stored, then the miss stops.
    OA_CHECK(g_count_calls == 2);
    OA_CHECK(g_allocs == 1);
    OA_CHECK(g_found_count == 2);
    OA_CHECK(std::strcmp(g_found[0], "Layer0") == 0);
    OA_CHECK(std::strcmp(g_found[1], "Layer1") == 0);

    reset_reads();
    reset_nodes();
    g_text_value = "a";
    g_int_results[0] = 1;
    g_count_sequence[0] = 5;
    g_count_sequence[1] = 1;
    g_count_sequence_len = 2;
    LayerList shrinking{};
    shrinking.node_head = 1;
    oa::kingdoms::ui::gui::gui_read_delay_and_layer(shrinking, k_section_token, hooks);
    OA_CHECK(shrinking.count == 1);
    OA_CHECK(g_count_calls == 2);
    OA_CHECK(g_allocs == 1);
}

// ---------------------------------------------------------------------------
// The owner's records for the paints and the slider: one arena, a reference
// being a byte address in it.

using oa::kingdoms::KingdomsSlider;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::ui::gui::GadgetPanelHooks;
using oa::kingdoms::ui::gui::ToolkitHooks;
using oa::kingdoms::ui::gui::ToolkitStore;
using oa::kingdoms::ui::gui::WindowMessage;
using Ref = oa::kingdoms::oa_ref32;

constexpr Ref k_arena_base = 0x10000;
constexpr uint32_t k_arena_bytes = 0x2000;

struct Arena {
    alignas(16) uint8_t bytes[k_arena_bytes]{};
    uint32_t used = 16;
};

Arena g_arena;

void reset_arena() {
    std::memset(g_arena.bytes, 0, sizeof g_arena.bytes);
    g_arena.used = 16;
}

uint8_t* arena_byte(void*, Ref reference) {
    if (reference < k_arena_base || reference >= k_arena_base + k_arena_bytes) {
        std::fprintf(stderr, "a reference outside the arena: %08x\n", reference);
        std::abort();
    }
    return g_arena.bytes + (reference - k_arena_base);
}

Ref arena_reference(void*, const void* byte) {
    const auto* at = static_cast<const uint8_t*>(byte);
    if (at < g_arena.bytes || at >= g_arena.bytes + k_arena_bytes) {
        std::fprintf(stderr, "a record outside the arena\n");
        std::abort();
    }
    return k_arena_base + static_cast<Ref>(at - g_arena.bytes);
}

Ref arena_allocate(void*, uint32_t bytes) {
    const uint32_t start = (g_arena.used + 15u) & ~15u;
    if (start + bytes > k_arena_bytes) {
        return 0;
    }
    g_arena.used = start + bytes;
    return k_arena_base + start;
}

void arena_release(void*, Ref) {
}

Ref place(uint32_t bytes) {
    return arena_allocate(nullptr, bytes);
}

template <class R>
R& record(Ref reference) {
    return *reinterpret_cast<R*>(arena_byte(nullptr, reference));
}

void put_word(Ref at, int32_t value) {
    std::memcpy(arena_byte(nullptr, at), &value, sizeof value);
}

// The screen's routines: each call is noted, in order.
enum class Seen : uint8_t { draw_image, fill_color, child_draw, construct_window };

struct Note {
    Seen what{};
    int64_t words[5]{};
};

constexpr int32_t k_note_room = 8;

struct Notes {
    Note items[k_note_room]{};
    int32_t count = 0;
    bool overflow = false;
};

Notes g_notes;

// Answers kept so the calls that end the program are not discarded.
bool g_drew = false;
KingdomsSlider* g_built = nullptr;

void note(Seen what, int64_t a, int64_t b = 0, int64_t c = 0, int64_t d = 0, int64_t e = 0) {
    if (g_notes.count >= k_note_room) {
        g_notes.overflow = true;
        return;
    }
    g_notes.items[g_notes.count++] = Note{what, {a, b, c, d, e}};
}

ToolkitHooks screen_hooks() {
    ToolkitHooks h;
    h.draw_image = [](void*, int32_t x, int32_t y, int32_t w, int32_t ht, int32_t image) {
        note(Seen::draw_image, x, y, w, ht, image);
    };
    h.fill_color = [](void*, int32_t x, int32_t y, int32_t w, int32_t ht, int32_t brush) {
        note(Seen::fill_color, x, y, w, ht, brush);
    };
    h.handle = [](void*, Ref window, int32_t code, const WindowMessage*) {
        note(Seen::child_draw, window, code);
        return true;
    };
    h.construct_window = [](void*, Ref window) { note(Seen::construct_window, window); };
    return h;
}

GadgetPanelHooks arena_hooks(const ToolkitHooks& services) {
    GadgetPanelHooks hooks;
    hooks.records.bytes = arena_byte;
    hooks.records.reference_of = arena_reference;
    hooks.records.allocate = arena_allocate;
    hooks.records.release = arena_release;
    hooks.services = &services;
    return hooks;
}

/// One paint's inputs, by the fields a recorded case sets.
struct Paint {
    int32_t left = 0;
    int32_t top = 0;
    int32_t width = 0;
    int32_t height = 0;
    int32_t color = 0;
    int32_t state = 0;
    bool frames = false;
    int32_t image = 0;
    uint8_t visible = 0;
    int32_t ancestors = 0;
    uint8_t parent_visible = 0;
    uint8_t grand_visible = 0;
};

/// Paints a window built in the arena from `in` and returns the answer.
bool run_paint(const Paint& in, bool panel) {
    reset_arena();
    g_notes = Notes{};
    const Ref self = place(sizeof(KingdomsWindow));
    auto& window = record<KingdomsWindow>(self);
    window.left = in.left;
    window.top = in.top;
    window.width = in.width;
    window.height = in.height;
    window.brush_id = in.color;
    window.state_index = in.state;
    window.state_count = in.state + 1;
    window.enabled = in.visible;
    if (in.frames) {
        const auto states = static_cast<uint32_t>(in.state + 1);
        window.frame_begin = place(4 * states);
        window.frame_end = window.frame_begin + 4 * states;
        put_word(window.frame_begin + 4 * static_cast<Ref>(in.state), in.image);
    }
    if (in.ancestors >= 1) {
        window.parent = place(sizeof(KingdomsWindow));
        auto& parent = record<KingdomsWindow>(window.parent);
        parent.enabled = in.parent_visible;
        if (in.ancestors >= 2) {
            parent.parent = place(sizeof(KingdomsWindow));
            record<KingdomsWindow>(parent.parent).enabled = in.grand_visible;
        }
    }
    const ToolkitHooks services = screen_hooks();
    const GadgetPanelHooks hooks = arena_hooks(services);
    auto& painted = record<KingdomsWindow>(self);
    return panel ? oa::kingdoms::ui::gui::panel_draw(&painted, hooks)
                 : oa::kingdoms::ui::gui::gadget_draw(&painted, hooks);
}

/// Compares the noted paints with a case's recorded picture and fill calls,
/// and the answer with its plain draw. Its children's vector is empty, so no
/// child is drawn.
template <class Call, class Called>
void expect_paints(
    const Call* calls,
    uint32_t first,
    uint32_t count,
    Called image,
    Called fill,
    Called plain,
    bool drew
) {
    OA_CHECK(!g_notes.overflow);
    int32_t at = 0;
    int32_t plains = 0;
    for (uint32_t index = first; index < first + count; ++index) {
        const Call& call = calls[index];
        if (call.called == image || call.called == fill) {
            OA_CHECK(at < g_notes.count);
            if (at >= g_notes.count) {
                return;
            }
            const Note& seen = g_notes.items[at++];
            OA_CHECK(seen.what == (call.called == image ? Seen::draw_image : Seen::fill_color));
            for (int32_t word = 0; word < 5; ++word) {
                OA_CHECK(seen.words[word] == call.arguments[word].offset);
            }
        } else if (call.called == plain) {
            plains += 1;
            OA_CHECK(drew == (call.result.offset != 0));
        }
    }
    OA_CHECK(plains == 1);
    OA_CHECK(at == g_notes.count);
}

/// The cases recorded with the shown test answered for the routine: the
/// window is shown by its own byte and has no parent.
template <class Case, class Call, class Called>
void check_stubbed_paint(
    const Case& item,
    const Paint& in,
    const Call* calls,
    Called shown,
    Called image,
    Called fill,
    Called plain,
    bool panel
) {
    Paint paint = in;
    int32_t asked = 0;
    for (uint32_t index = item.first_call; index < item.first_call + item.call_count; ++index) {
        if (calls[index].called == shown) {
            paint.visible = calls[index].result.offset != 0 ? 1 : 0;
            asked += 1;
        }
    }
    OA_CHECK(asked == 1);
    const bool drew = run_paint(paint, panel);
    expect_paints(calls, item.first_call, item.call_count, image, fill, plain, drew);
}

void check_paint() {
    for (const GadgetDrawCase& item : gadget_draw_cases) {
        Paint in;
        in.left = item.gadget_left;
        in.top = item.gadget_top;
        in.width = item.gadget_width;
        in.height = item.gadget_height;
        in.color = item.gadget_color;
        in.state = item.gadget_state;
        in.frames = item.gadget_frames.buffer >= 0;
        in.image = item.pictures_image;
        check_stubbed_paint(
            item,
            in,
            gadget_draw_calls,
            gadget_draw_calls_shown,
            gadget_draw_calls_draw_image,
            gadget_draw_calls_fill,
            gadget_draw_calls_plain,
            false
        );
    }
    for (const PanelDrawCase& item : panel_draw_cases) {
        Paint in;
        in.left = item.panel_left;
        in.top = item.panel_top;
        in.width = item.panel_width;
        in.height = item.panel_height;
        in.color = item.panel_color;
        in.state = item.panel_state;
        in.frames = item.panel_frames.buffer >= 0;
        in.image = item.pictures_image;
        check_stubbed_paint(
            item,
            in,
            panel_draw_calls,
            panel_draw_calls_shown,
            panel_draw_calls_draw_image,
            panel_draw_calls_fill,
            panel_draw_calls_plain,
            true
        );
    }
}

/// The parent walk: the window, its parent and its grandparent in the arena.
template <class Case>
Paint parent_paint(const Case& item) {
    Paint in;
    in.left = item.child_left;
    in.top = item.child_top;
    in.width = item.child_width;
    in.height = item.child_height;
    in.color = item.child_color;
    in.state = item.child_state;
    in.frames = item.child_frames.buffer >= 0;
    in.image = item.pictures_image;
    in.visible = item.child_visible;
    in.ancestors = item.child_parent.buffer < 0 ? 0 : item.parent_parent.buffer < 0 ? 1 : 2;
    in.parent_visible = item.parent_visible;
    in.grand_visible = item.grand_visible;
    return in;
}

void check_parents() {
    for (const GadgetDrawParentCase& item : gadget_draw_parent_cases) {
        const bool drew = run_paint(parent_paint(item), false);
        expect_paints(
            gadget_draw_parent_calls,
            item.first_call,
            item.call_count,
            gadget_draw_parent_calls_draw_image,
            gadget_draw_parent_calls_fill,
            gadget_draw_parent_calls_plain,
            drew
        );
    }
    for (const PanelDrawParentCase& item : panel_draw_parent_cases) {
        const bool drew = run_paint(parent_paint(item), true);
        expect_paints(
            panel_draw_parent_calls,
            item.first_call,
            item.call_count,
            panel_draw_parent_calls_draw_image,
            panel_draw_parent_calls_fill,
            panel_draw_parent_calls_plain,
            drew
        );
    }
    // The first case is a shown gadget whose parent is hidden: nothing is painted.
    OA_CHECK(gadget_draw_parent_cases[0].child_visible == 1);
    OA_CHECK(gadget_draw_parent_cases[0].parent_visible == 0);
    OA_CHECK(gadget_draw_parent_cases[0].call_count == 1);
}

/// Each child in the vector gets the draw code; an empty entry is skipped.
void check_children() {
    for (const GadgetDrawChildrenCase& item : gadget_draw_children_cases) {
        reset_arena();
        g_notes = Notes{};
        // One block per buffer of the case, in the case's order.
        const uint32_t sizes[] = {
            sizeof(KingdomsWindow), 12, sizeof(KingdomsWindow), sizeof(KingdomsWindow), 8
        };
        Ref blocks[5] = {};
        for (int32_t index = 0; index < 5; ++index) {
            blocks[index] = place(sizes[index]);
        }
        const auto ref_of = [&](const GadgetDrawChildrenRef& ref) {
            return ref.buffer >= 0 ? static_cast<int64_t>(blocks[ref.buffer] + ref.offset)
                                   : ref.offset;
        };
        auto& gadget = record<KingdomsWindow>(blocks[gadget_draw_children_gadget]);
        gadget.left = item.gadget_left;
        gadget.top = item.gadget_top;
        gadget.width = item.gadget_width;
        gadget.height = item.gadget_height;
        gadget.enabled = item.gadget_visible;
        gadget.brush_id = item.gadget_color;
        gadget.state_index = item.gadget_state;
        gadget.state_count = item.gadget_state + 1;
        gadget.frame_begin = static_cast<Ref>(ref_of(item.gadget_frames));
        gadget.frame_end = gadget.frame_begin + 4;
        put_word(gadget.frame_begin, item.pictures_image);
        gadget.children_begin = static_cast<Ref>(ref_of(item.gadget_kids_begin));
        // The vector ends after its three entries.
        gadget.children_end = gadget.children_begin + 12;
        for (int32_t index = 0; index < 3; ++index) {
            put_word(
                gadget.children_begin + 4 * static_cast<Ref>(index),
                static_cast<int32_t>(ref_of(item.kids_entries[index]))
            );
        }
        const ToolkitHooks services = screen_hooks();
        const bool drew = oa::kingdoms::ui::gui::gadget_draw(&gadget, arena_hooks(services));
        OA_CHECK(!g_notes.overflow);
        int32_t at = 0;
        for (uint32_t index = item.first_call; index < item.first_call + item.call_count; ++index) {
            const GadgetDrawChildrenCall& call = gadget_draw_children_calls[index];
            if (call.called == gadget_draw_children_calls_plain) {
                OA_CHECK(drew == (call.result.offset != 0));
                continue;
            }
            OA_CHECK(at < g_notes.count);
            if (at >= g_notes.count) {
                return;
            }
            const Note& seen = g_notes.items[at++];
            if (call.called == gadget_draw_children_calls_child_draw) {
                OA_CHECK(seen.what == Seen::child_draw);
                OA_CHECK(seen.words[0] == ref_of(call.arguments[0]));
                // The message the program passed holds the draw code, 1.
                OA_CHECK(seen.words[1] == 1);
            } else {
                OA_CHECK(seen.what == Seen::draw_image);
                for (int32_t word = 0; word < 5; ++word) {
                    OA_CHECK(seen.words[word] == call.arguments[word].offset);
                }
            }
        }
        OA_CHECK(at == g_notes.count);
    }
}

void check_slider() {
    for (const SliderConstructCase& item : slider_construct_cases) {
        reset_arena();
        g_notes = Notes{};
        const Ref self = place(sizeof(KingdomsSlider));
        auto& slider = record<KingdomsSlider>(self);
        slider.maximum = item.store_maximum;
        slider.value = item.store_value;
        slider.step = item.store_step;
        slider.track_start = item.store_track_start;
        slider.track_end = item.store_track_end;
        slider.repeat_count = item.store_repeat_count;
        slider.repeat_delay = item.store_repeat_delay;
        uint8_t after[sizeof(KingdomsSlider)] = {};
        std::memcpy(after, &slider, sizeof after);
        for (uint32_t index = item.first_change; index < item.first_change + item.change_count;
             ++index) {
            const SliderConstructChange& change = slider_construct_changes[index];
            OA_CHECK(change.offset < sizeof after);
            if (change.offset < sizeof after) {
                after[change.offset] = change.value;
            }
        }
        const ToolkitHooks services = screen_hooks();
        GadgetPanelHooks hooks = arena_hooks(services);
        // The call table the program stored is the first word the case changed.
        std::memcpy(&hooks.slider_calls, after, sizeof hooks.slider_calls);
        KingdomsSlider* returned = oa::kingdoms::ui::gui::slider_construct(&slider, hooks);
        OA_CHECK(returned == &slider);

        // The gadget part is built first, on the slider itself; the state count
        // and the state are what the program passed to its own routines.
        int32_t states = -1;
        int32_t state = -1;
        int32_t bases = 0;
        for (uint32_t index = item.first_call; index < item.first_call + item.call_count; ++index) {
            const SliderConstructCall& call = slider_construct_calls[index];
            if (call.called == slider_construct_calls_base) {
                OA_CHECK(call.arguments[0].buffer == slider_construct_store);
                bases += 1;
            } else if (call.called == slider_construct_calls_states) {
                states = static_cast<int32_t>(call.arguments[1].offset);
            } else {
                state = static_cast<int32_t>(call.arguments[1].offset);
            }
        }
        OA_CHECK(bases == 1);
        OA_CHECK(g_notes.count == 1);
        OA_CHECK(g_notes.items[0].what == Seen::construct_window);
        OA_CHECK(g_notes.items[0].words[0] == self);
        OA_CHECK(slider.window.state_count == states);
        OA_CHECK(slider.window.state_index == state);
        // The rows hold three missing handles each, in blocks of this store.
        for (int32_t index = 0; index < states; ++index) {
            int32_t picture = 0;
            std::memcpy(
                &picture,
                arena_byte(nullptr, slider.window.frame_begin + 4 * static_cast<Ref>(index)),
                4
            );
            OA_CHECK(picture == -1);
        }

        // Every other byte is the program's: the call table, the slider's own
        // fields, and the window bytes the construction leaves alone.
        uint8_t now[sizeof(KingdomsSlider)] = {};
        std::memcpy(now, &slider, sizeof now);
        KingdomsSlider expected{};
        std::memcpy(&expected, after, sizeof expected);
        expected.window.state_count = slider.window.state_count;
        expected.window.state_index = slider.window.state_index;
        expected.window.frame_begin = slider.window.frame_begin;
        expected.window.frame_end = slider.window.frame_end;
        expected.window.frame_cap = slider.window.frame_cap;
        expected.window.text_begin = slider.window.text_begin;
        expected.window.text_end = slider.window.text_end;
        expected.window.text_cap = slider.window.text_cap;
        expected.window.sound_begin = slider.window.sound_begin;
        expected.window.sound_end = slider.window.sound_end;
        expected.window.sound_cap = slider.window.sound_cap;
        OA_CHECK(std::memcmp(now, &expected, sizeof now) == 0);
        OA_CHECK(std::memcmp(now, after, 4) == 0);
        OA_CHECK(slider.maximum == 100);
        OA_CHECK(slider.value == 50);
        OA_CHECK(slider.step == 1);
        OA_CHECK(slider.track_start == 0);
        OA_CHECK(slider.track_end == 0);
        OA_CHECK(slider.repeat_count == 0);
        OA_CHECK(slider.repeat_delay == 30);
        OA_CHECK(slider.window.state_count == 3);
        OA_CHECK(slider.window.state_index == 2);
    }
}

void check_panel() {
    PanelLoadHooks hooks{};
    hooks.load_window = load_window;
    oa::kingdoms::KingdomsPanel panel{};
    g_load_calls = 0;
    g_loaded = reinterpret_cast<PanelLoadStream*>(1);
    oa::kingdoms::KingdomsPanel* returned =
        oa::kingdoms::ui::gui::panel_load_from_stream(&panel, nullptr, hooks);
    OA_CHECK(returned == &panel);
    OA_CHECK(g_loaded_panel == &panel);
    OA_CHECK(g_loaded == nullptr);
    OA_CHECK(g_load_calls == 1);
    OA_CHECK(panel_load_from_stream_cases[0].stream == 0u);
    OA_CHECK(panel_load_from_stream_calls[1].arguments[1].offset == 0);

    int32_t values[] = {4, 5, 6};
    PanelLoadStream stream{values, 3, 0};
    returned = oa::kingdoms::ui::gui::panel_load_from_stream(&panel, &stream, hooks);
    OA_CHECK(returned == &panel);
    OA_CHECK(g_loaded == &stream);
    OA_CHECK(stream.index == 1);
    OA_CHECK(panel_load_from_stream_cases[1].stream == 3735928559u);
    OA_CHECK(panel_load_from_stream_calls[3].arguments[1].offset == 3735928559);

    PanelLoadStream done{values, 3, 3};
    returned = oa::kingdoms::ui::gui::panel_load_from_stream(&panel, &done, hooks);
    OA_CHECK(returned == &panel);
    OA_CHECK(done.index == 3);
}

#ifndef _WIN32
void expect_end(const char* name, void (*body)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        body();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[160];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void check_unset() {
#ifndef _WIN32
    expect_end("load font from stream", [] {
        FontCalls fonts;
        g_id.result = oa::kingdoms::ui::gui::gui_load_font_stream(&fonts, nullptr);
    });
    expect_end("load color from stream", [] {
        BrushCalls brushes;
        g_id.result = oa::kingdoms::ui::gui::gui_load_color_stream(&brushes, nullptr);
    });
    expect_end("write brush to stream", [] {
        BrushCalls brushes;
        oa::kingdoms::ui::gui::gui_forward_color_pair(&brushes, nullptr, 0);
    });
    expect_end("load cursor by name", [] {
        CursorCalls cursors;
        g_id.result = oa::kingdoms::ui::gui::gui_load_cursor_by_name(&cursors, nullptr);
    });
    expect_end("load cursor from stream", [] {
        CursorCalls cursors;
        g_id.result = oa::kingdoms::ui::gui::gui_load_cursor_stream(&cursors, nullptr);
    });
    expect_end("draw graphics", [] {
        GraphicsCalls graphics;
        oa::kingdoms::ui::gui::gui_forward_draw(&graphics, 0, 0, 0, 0);
    });
    expect_end("fill graphics", [] {
        GraphicsCalls graphics;
        oa::kingdoms::ui::gui::gui_forward_draw_next(&graphics, 0, 0, 0, 0);
    });
    expect_end("read anchor number", [] {
        AnchorSlot slot;
        oa::kingdoms::ui::gui::gui_read_anchor_keys(slot, k_section_token, {});
    });
    expect_end("read anchor text", [] {
        AnchorSlot slot;
        LayerReadHooks hooks;
        hooks.read_int = read_int;
        g_int_results[0] = 0;
        g_int_results[1] = 0;
        g_int_results[2] = 0;
        g_int_count = 0;
        oa::kingdoms::ui::gui::gui_read_anchor_keys(slot, k_section_token, hooks);
    });
    expect_end("count layer entries", [] {
        LayerList list;
        LayerReadHooks hooks;
        hooks.read_int = read_int;
        g_int_results[0] = 0;
        g_int_count = 0;
        oa::kingdoms::ui::gui::gui_read_delay_and_layer(list, k_section_token, hooks);
    });
    expect_end("find layer entry", [] {
        LayerList list;
        LayerReadHooks hooks;
        hooks.read_int = read_int;
        hooks.entry_count = entry_count;
        g_int_results[0] = 0;
        g_int_count = 0;
        g_count_result = 1;
        oa::kingdoms::ui::gui::gui_read_delay_and_layer(list, k_section_token, hooks);
    });
    expect_end("load window from stream", [] {
        oa::kingdoms::KingdomsPanel panel;
        g_loaded_panel = oa::kingdoms::ui::gui::panel_load_from_stream(&panel, nullptr, {});
    });
    expect_end("layer node link", [] {
        LayerReadHooks hooks;
        hooks.read_int = read_int;
        hooks.read_text = read_text;
        hooks.entry_count = entry_count;
        hooks.find_entry = find_entry;
        g_int_results[0] = 0;
        g_int_count = 0;
        g_count_result = 1;
        g_count_calls = 0;
        g_found_count = 0;
        g_miss = nullptr;
        g_text_value = "";
        LayerList list;
        list.node_head = 1;
        oa::kingdoms::ui::gui::gui_read_delay_and_layer(list, k_section_token, hooks);
    });
    expect_end("allocate layer node", [] {
        LayerReadHooks hooks;
        hooks.read_int = read_int;
        hooks.read_text = read_text;
        hooks.entry_count = entry_count;
        hooks.find_entry = find_entry;
        hooks.node_forward = forward_zero;
        g_int_results[0] = 0;
        g_int_count = 0;
        g_count_result = 1;
        g_count_calls = 0;
        g_found_count = 0;
        g_miss = nullptr;
        g_text_value = "";
        LayerList list;
        list.node_head = 1;
        oa::kingdoms::ui::gui::gui_read_delay_and_layer(list, k_section_token, hooks);
    });
    expect_end("gadget and panel services", [] {
        KingdomsWindow window{};
        g_drew = oa::kingdoms::ui::gui::gadget_draw(&window, GadgetPanelHooks{});
    });
    expect_end("construct_window", [] {
        reset_arena();
        const ToolkitHooks services{};
        const Ref self = place(sizeof(KingdomsSlider));
        g_built = oa::kingdoms::ui::gui::slider_construct(
            &record<KingdomsSlider>(self), arena_hooks(services)
        );
    });
#endif
}

} // namespace

int main() {
    check_fonts();
    check_colors();
    check_color_pairs();
    check_cursor_names();
    check_cursor_streams();
    check_quads(forward_draw_cases, forward_draw_calls, false);
    check_quads(forward_draw_next_cases, forward_draw_next_calls, true);
    check_anchors();
    check_delay_cases();
    check_layer_walk();
    check_paint();
    check_parents();
    check_children();
    check_slider();
    check_panel();
    check_unset();
    return oa::test::check_exit_status();
}
