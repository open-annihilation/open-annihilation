// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop, picture and text requests. Each case is the program's own result.

#include "oa/kingdoms/ui/gui/gui_services.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <ios>
#include <iterator>
#include <span>
#include <sstream>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <cstring>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
namespace gui = oa::kingdoms::ui::gui;

// Reference cases, generated: set hmjtystjxy, 5 cases. Do not edit by hand.
enum SetDesktopWidthBuffer : int8_t { set_desktop_width_desktop };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetDesktopWidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetDesktopWidthCase {
    const char* name{};
    int32_t width{};
    SetDesktopWidthRef installed{};
    /// Index into set_desktop_width_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetDesktopWidthCase set_desktop_width_cases[] = {
    {"absent", 640, {-1, 0}, 0, 0},
    {"zero", 0, {set_desktop_width_desktop, 0}, 0, 1},
    {"ordinary", 640, {set_desktop_width_desktop, 0}, 1, 1},
    {"negative", -1, {set_desktop_width_desktop, 0}, 2, 1},
    {"high", 2147483647, {set_desktop_width_desktop, 0}, 3, 1},
};

enum SetDesktopWidthCalled : uint8_t { set_desktop_width_calls_store_width };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetDesktopWidthCall {
    SetDesktopWidthCalled called{};
    uint8_t argument_count{};
    SetDesktopWidthRef arguments[2]{};
    SetDesktopWidthRef result{};
};

inline constexpr SetDesktopWidthCall set_desktop_width_calls[] = {
    {set_desktop_width_calls_store_width, 2, {{set_desktop_width_desktop, 0}, {-1, 0}}, {-1, 0}},
    {set_desktop_width_calls_store_width, 2, {{set_desktop_width_desktop, 0}, {-1, 640}}, {-1, 0}},
    {set_desktop_width_calls_store_width,
     2,
     {{set_desktop_width_desktop, 0}, {-1, 4294967295}},
     {-1, 0}},
    {set_desktop_width_calls_store_width,
     2,
     {{set_desktop_width_desktop, 0}, {-1, 2147483647}},
     {-1, 0}},
};
// End of reference cases hmjtystjxy.

// Reference cases, generated: set jrtyytsvxj, 5 cases. Do not edit by hand.
enum SetDesktopHeightBuffer : int8_t { set_desktop_height_desktop };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetDesktopHeightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetDesktopHeightCase {
    const char* name{};
    int32_t height{};
    SetDesktopHeightRef installed{};
    /// Index into set_desktop_height_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetDesktopHeightCase set_desktop_height_cases[] = {
    {"absent", 640, {-1, 0}, 0, 0},
    {"zero", 0, {set_desktop_height_desktop, 0}, 0, 1},
    {"ordinary", 640, {set_desktop_height_desktop, 0}, 1, 1},
    {"negative", -1, {set_desktop_height_desktop, 0}, 2, 1},
    {"high", 2147483647, {set_desktop_height_desktop, 0}, 3, 1},
};

enum SetDesktopHeightCalled : uint8_t { set_desktop_height_calls_store_height };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetDesktopHeightCall {
    SetDesktopHeightCalled called{};
    uint8_t argument_count{};
    SetDesktopHeightRef arguments[2]{};
    SetDesktopHeightRef result{};
};

inline constexpr SetDesktopHeightCall set_desktop_height_calls[] = {
    {set_desktop_height_calls_store_height, 2, {{set_desktop_height_desktop, 0}, {-1, 0}}, {-1, 0}},
    {set_desktop_height_calls_store_height,
     2,
     {{set_desktop_height_desktop, 0}, {-1, 640}},
     {-1, 0}},
    {set_desktop_height_calls_store_height,
     2,
     {{set_desktop_height_desktop, 0}, {-1, 4294967295}},
     {-1, 0}},
    {set_desktop_height_calls_store_height,
     2,
     {{set_desktop_height_desktop, 0}, {-1, 2147483647}},
     {-1, 0}},
};
// End of reference cases jrtyytsvxj.

// Reference cases, generated: set gywqttjwgj, 56 cases. Do not edit by hand.
enum ReadFrameIdBuffer : int8_t { read_frame_id_pictures };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadFrameIdRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadFrameIdCase {
    const char* name{};
    int32_t stream{};
    uint32_t pictures_calls{};
    ReadFrameIdRef installed{};
    int32_t result{};
    /// Index into read_frame_id_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadFrameIdCase read_frame_id_cases[] = {
    {"absent", 1, 12055568u, {-1, 0}, -1, 0, 0},
    {"zero stream", 0, 12055568u, {read_frame_id_pictures, 0}, 7, 0, 1},
    {"closed", 12, 12055568u, {-1, 0}, -1, 1, 0},
    {"ordinary", 305419896, 12055568u, {read_frame_id_pictures, 0}, 42, 1, 1},
    {"no frame", 99, 12055568u, {read_frame_id_pictures, 0}, -1, 2, 1},
    {"high", (-2147483647 - 1), 12055568u, {read_frame_id_pictures, 0}, 2147483647, 3, 1},
    {"seed 15 case 0", 50056527, 12055568u, {read_frame_id_pictures, 0}, 7, 4, 1},
    {"seed 15 case 1", 255, 12055568u, {read_frame_id_pictures, 0}, 7, 5, 1},
    {"seed 15 case 2", 4, 12055568u, {read_frame_id_pictures, 0}, 7, 6, 1},
    {"seed 15 case 3", 32768, 12055568u, {read_frame_id_pictures, 0}, 7, 7, 1},
    {"seed 15 case 4", 1205089176, 12055568u, {read_frame_id_pictures, 0}, 7, 8, 1},
    {"seed 15 case 5", 255, 12055568u, {read_frame_id_pictures, 0}, 7, 9, 1},
    {"seed 15 case 6", -869232704, 12055568u, {read_frame_id_pictures, 0}, 7, 10, 1},
    {"seed 15 case 7", (-2147483647 - 1), 12055568u, {read_frame_id_pictures, 0}, 7, 11, 1},
    {"seed 15 case 8", 1073741824, 12055568u, {read_frame_id_pictures, 0}, 7, 12, 1},
    {"seed 15 case 9", 344, 12055568u, {read_frame_id_pictures, 0}, 7, 13, 1},
    {"seed 15 case 10", 45, 12055568u, {read_frame_id_pictures, 0}, 7, 14, 1},
    {"seed 15 case 11", -466, 12055568u, {read_frame_id_pictures, 0}, 7, 15, 1},
    {"seed 15 case 12", -692287372, 12055568u, {read_frame_id_pictures, 0}, 7, 16, 1},
    {"seed 15 case 13", -2147483647, 12055568u, {read_frame_id_pictures, 0}, 7, 17, 1},
    {"seed 15 case 14", -923529571, 12055568u, {read_frame_id_pictures, 0}, 7, 18, 1},
    {"seed 15 case 15", 2147483647, 12055568u, {read_frame_id_pictures, 0}, 7, 19, 1},
    {"seed 15 case 16", 428962598, 12055568u, {read_frame_id_pictures, 0}, 7, 20, 1},
    {"seed 15 case 17", -450, 12055568u, {read_frame_id_pictures, 0}, 7, 21, 1},
    {"seed 15 case 18", -337136523, 12055568u, {read_frame_id_pictures, 0}, 7, 22, 1},
    {"seed 15 case 19", 428, 12055568u, {read_frame_id_pictures, 0}, 7, 23, 1},
    {"seed 15 case 20", (-2147483647 - 1), 12055568u, {read_frame_id_pictures, 0}, 7, 24, 1},
    {"seed 15 case 21", 32767, 12055568u, {read_frame_id_pictures, 0}, 7, 25, 1},
    {"seed 15 case 22", -1, 12055568u, {read_frame_id_pictures, 0}, 7, 26, 1},
    {"seed 15 case 23", 375, 12055568u, {read_frame_id_pictures, 0}, 7, 27, 1},
    {"seed 15 case 24", -937036990, 12055568u, {read_frame_id_pictures, 0}, 7, 28, 1},
    {"seed 15 case 25", -697124497, 12055568u, {read_frame_id_pictures, 0}, 7, 29, 1},
    {"seed 15 case 26", -364, 12055568u, {read_frame_id_pictures, 0}, 7, 30, 1},
    {"seed 15 case 27", -569, 12055568u, {read_frame_id_pictures, 0}, 7, 31, 1},
    {"seed 15 case 28", -1111940509, 12055568u, {read_frame_id_pictures, 0}, 7, 32, 1},
    {"seed 15 case 29", 1, 12055568u, {read_frame_id_pictures, 0}, 7, 33, 1},
    {"seed 15 case 30", -238372849, 12055568u, {read_frame_id_pictures, 0}, 7, 34, 1},
    {"seed 15 case 31", 2147483647, 12055568u, {read_frame_id_pictures, 0}, 7, 35, 1},
    {"seed 15 case 32", 2140801141, 12055568u, {read_frame_id_pictures, 0}, 7, 36, 1},
    {"seed 15 case 33", 371, 12055568u, {read_frame_id_pictures, 0}, 7, 37, 1},
    {"seed 15 case 34", 346, 12055568u, {read_frame_id_pictures, 0}, 7, 38, 1},
    {"seed 15 case 35", -1746589381, 12055568u, {read_frame_id_pictures, 0}, 7, 39, 1},
    {"seed 15 case 36", 1097901178, 12055568u, {read_frame_id_pictures, 0}, 7, 40, 1},
    {"seed 15 case 37", 242276734, 12055568u, {read_frame_id_pictures, 0}, 7, 41, 1},
    {"seed 15 case 38", -707433763, 12055568u, {read_frame_id_pictures, 0}, 7, 42, 1},
    {"seed 15 case 39", -486, 12055568u, {read_frame_id_pictures, 0}, 7, 43, 1},
    {"seed 15 case 40", 38, 12055568u, {read_frame_id_pictures, 0}, 7, 44, 1},
    {"seed 15 case 41", -457424321, 12055568u, {read_frame_id_pictures, 0}, 7, 45, 1},
    {"seed 15 case 42", 65535, 12055568u, {read_frame_id_pictures, 0}, 7, 46, 1},
    {"seed 15 case 43", 12107864, 12055568u, {read_frame_id_pictures, 0}, 7, 47, 1},
    {"seed 15 case 44", 2147483647, 12055568u, {read_frame_id_pictures, 0}, 7, 48, 1},
    {"seed 15 case 45", -101, 12055568u, {read_frame_id_pictures, 0}, 7, 49, 1},
    {"seed 15 case 46", -595, 12055568u, {read_frame_id_pictures, 0}, 7, 50, 1},
    {"seed 15 case 47", 1460442377, 12055568u, {read_frame_id_pictures, 0}, 7, 51, 1},
    {"seed 15 case 48", -1540119949, 12055568u, {read_frame_id_pictures, 0}, 7, 52, 1},
    {"seed 15 case 49", -1186386779, 12055568u, {read_frame_id_pictures, 0}, 7, 53, 1},
};

enum ReadFrameIdCalled : uint8_t { read_frame_id_calls_read_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadFrameIdCall {
    ReadFrameIdCalled called{};
    uint8_t argument_count{};
    ReadFrameIdRef arguments[2]{};
    ReadFrameIdRef result{};
};

inline constexpr ReadFrameIdCall read_frame_id_calls[] = {
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 0}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 305419896}}, {-1, 42}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 99}}, {-1, 4294967295}},
    {read_frame_id_calls_read_slot,
     2,
     {{read_frame_id_pictures, 0}, {-1, 2147483648}},
     {-1, 2147483647}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 50056527}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 255}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 32768}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 1205089176}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 255}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3425734592}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2147483648}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 1073741824}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 344}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 45}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294966830}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3602679924}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2147483649}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3371437725}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2147483647}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 428962598}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294966846}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3957830773}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 428}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2147483648}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 32767}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294967295}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 375}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3357930306}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3597842799}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294966932}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294966727}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3183026787}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 1}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4056594447}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2147483647}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2140801141}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 371}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 346}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2548377915}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 1097901178}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 242276734}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3587533533}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294966810}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 38}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3837542975}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 65535}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 12107864}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2147483647}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294967195}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 4294966701}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 1460442377}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 2754847347}}, {-1, 7}},
    {read_frame_id_calls_read_slot, 2, {{read_frame_id_pictures, 0}, {-1, 3108580517}}, {-1, 7}},
};
// End of reference cases gywqttjwgj.

// Reference cases, generated: set vwgjjpvsnx, 5 cases. Do not edit by hand.
enum WriteFrameBuffer : int8_t { write_frame_pictures };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteFrameCase {
    const char* name{};
    int32_t stream{};
    int32_t frame{};
    uint32_t pictures_calls{};
    WriteFrameRef installed{};
    /// Index into write_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteFrameCase write_frame_cases[] = {
    {"absent", 11, 3, 12055568u, {-1, 0}, 0, 0},
    {"zeroes", 0, 0, 12055568u, {write_frame_pictures, 0}, 0, 1},
    {"ordinary", 11, 3, 12055568u, {write_frame_pictures, 0}, 1, 1},
    {"swapped", 3, 11, 12055568u, {write_frame_pictures, 0}, 2, 1},
    {"other answer", 8, 2, 12055568u, {write_frame_pictures, 0}, 3, 1},
};

enum WriteFrameCalled : uint8_t { write_frame_calls_write_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteFrameCall {
    WriteFrameCalled called{};
    uint8_t argument_count{};
    WriteFrameRef arguments[3]{};
    WriteFrameRef result{};
};

inline constexpr WriteFrameCall write_frame_calls[] = {
    {write_frame_calls_write_slot, 3, {{write_frame_pictures, 0}, {-1, 0}, {-1, 0}}, {-1, 99}},
    {write_frame_calls_write_slot, 3, {{write_frame_pictures, 0}, {-1, 11}, {-1, 3}}, {-1, 99}},
    {write_frame_calls_write_slot, 3, {{write_frame_pictures, 0}, {-1, 3}, {-1, 11}}, {-1, 99}},
    {write_frame_calls_write_slot, 3, {{write_frame_pictures, 0}, {-1, 8}, {-1, 2}}, {-1, 17}},
};
// End of reference cases vwgjjpvsnx.

// Reference cases, generated: set txgrgjnrzn, 4 cases. Do not edit by hand.
enum ReadTextIdBuffer : int8_t { read_text_id_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadTextIdRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadTextIdCase {
    const char* name{};
    int32_t stream{};
    uint32_t text_calls{};
    ReadTextIdRef installed{};
    int32_t result{};
    /// Index into read_text_id_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadTextIdCase read_text_id_cases[] = {
    {"absent", 1, 12245264u, {-1, 0}, -1, 0, 0},
    {"zero stream", 0, 12245264u, {read_text_id_text, 0}, 5, 0, 1},
    {"ordinary", 305419896, 12245264u, {read_text_id_text, 0}, 8, 1, 1},
    {"no text", 4, 12245264u, {read_text_id_text, 0}, -1, 2, 1},
};

enum ReadTextIdCalled : uint8_t { read_text_id_calls_read_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadTextIdCall {
    ReadTextIdCalled called{};
    uint8_t argument_count{};
    ReadTextIdRef arguments[2]{};
    ReadTextIdRef result{};
};

inline constexpr ReadTextIdCall read_text_id_calls[] = {
    {read_text_id_calls_read_slot, 2, {{read_text_id_text, 0}, {-1, 0}}, {-1, 5}},
    {read_text_id_calls_read_slot, 2, {{read_text_id_text, 0}, {-1, 305419896}}, {-1, 8}},
    {read_text_id_calls_read_slot, 2, {{read_text_id_text, 0}, {-1, 4}}, {-1, 4294967295}},
};
// End of reference cases txgrgjnrzn.

// Reference cases, generated: set wpmrhzqznv, 4 cases. Do not edit by hand.
enum TextPrefixWidthBuffer : int8_t { text_prefix_width_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TextPrefixWidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TextPrefixWidthCase {
    const char* name{};
    int32_t font{};
    int32_t text{};
    int32_t last{};
    uint32_t handler_calls{};
    TextPrefixWidthRef installed{};
    int32_t result{};
    /// Index into text_prefix_width_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TextPrefixWidthCase text_prefix_width_cases[] = {
    {"absent", 1, 2, 3, 12245264u, {-1, 0}, 0, 0, 0},
    {"zeroes", 0, 0, 0, 12245264u, {text_prefix_width_handler, 0}, 0, 0, 1},
    {"ordinary", 4, 100, 3, 12245264u, {text_prefix_width_handler, 0}, 18, 1, 1},
    {"order", 3, 4, 100, 12245264u, {text_prefix_width_handler, 0}, -1, 2, 1},
};

enum TextPrefixWidthCalled : uint8_t { text_prefix_width_calls_measure_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TextPrefixWidthCall {
    TextPrefixWidthCalled called{};
    uint8_t argument_count{};
    TextPrefixWidthRef arguments[4]{};
    TextPrefixWidthRef result{};
};

inline constexpr TextPrefixWidthCall text_prefix_width_calls[] = {
    {text_prefix_width_calls_measure_slot,
     4,
     {{text_prefix_width_handler, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {text_prefix_width_calls_measure_slot,
     4,
     {{text_prefix_width_handler, 0}, {-1, 4}, {-1, 100}, {-1, 3}},
     {-1, 18}},
    {text_prefix_width_calls_measure_slot,
     4,
     {{text_prefix_width_handler, 0}, {-1, 3}, {-1, 4}, {-1, 100}},
     {-1, 4294967295}},
};
// End of reference cases wpmrhzqznv.

enum class Which : uint8_t {
    none,
    width,
    height,
    read_frame,
    write_frame,
    read_text,
    prefix,
};

struct Seen {
    const void* object = nullptr;
    const void* stream = nullptr;
    int32_t words[3]{};
    int count{};
    int calls{};
    int32_t answer{};
    Which which = Which::none;
};

Seen seen{};
const void* expected_handler = nullptr;
bool expect_text = false;
oa::kingdoms::oa_ref32 expected_text = 0;
oa::kingdoms::KingdomsUiBlock desktop_block{};
oa::kingdoms::KingdomsImageHandler picture_block{};
oa::kingdoms::KingdomsTextHandler text_block{};
std::stringstream forwarded_stream;
gui::GuiServiceHooks hooks{};

/// The signed word for a number that may be wider than 32 bits.
int32_t word_of(int64_t offset) {
    return static_cast<int32_t>(static_cast<uint32_t>(offset));
}

/// One address for a stream, whichever side of the stream was forwarded.
const void* stream_object(const std::ios& stream) {
    return &stream;
}

/// The text reference carried by a recorded word.
oa::kingdoms::oa_ref32 text_of(int32_t word) {
    return static_cast<oa::kingdoms::oa_ref32>(static_cast<uint32_t>(word));
}

/// Stores the desktop width when the handler is the one that was supplied.
void on_width(void* context, oa::kingdoms::KingdomsUiBlock& desktop, int32_t width) {
    OA_CHECK(static_cast<const void*>(&desktop) == expected_handler);
    if (static_cast<const void*>(&desktop) != expected_handler) {
        return;
    }
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::width;
    record.object = &desktop;
    record.words[0] = width;
    record.count = 1;
    record.calls += 1;
}

/// Stores the desktop height when the handler is the one that was supplied.
void on_height(void* context, oa::kingdoms::KingdomsUiBlock& desktop, int32_t height) {
    OA_CHECK(static_cast<const void*>(&desktop) == expected_handler);
    if (static_cast<const void*>(&desktop) != expected_handler) {
        return;
    }
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::height;
    record.object = &desktop;
    record.words[0] = height;
    record.count = 1;
    record.calls += 1;
}

/// Stores the stream the picture read forwarded and returns the prepared result.
int32_t
on_read_frame(void* context, oa::kingdoms::KingdomsImageHandler& pictures, std::istream& stream) {
    OA_CHECK(static_cast<const void*>(&pictures) == expected_handler);
    if (static_cast<const void*>(&pictures) != expected_handler) {
        return seen.answer;
    }
    OA_CHECK(&stream == &forwarded_stream);
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::read_frame;
    record.object = &pictures;
    record.stream = stream_object(stream);
    record.calls += 1;
    return record.answer;
}

/// Stores the stream and frame the picture write forwarded.
void on_write_frame(
    void* context, oa::kingdoms::KingdomsImageHandler& pictures, std::ostream& stream, int32_t frame
) {
    OA_CHECK(static_cast<const void*>(&pictures) == expected_handler);
    if (static_cast<const void*>(&pictures) != expected_handler) {
        return;
    }
    OA_CHECK(&stream == &forwarded_stream);
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::write_frame;
    record.object = &pictures;
    record.stream = stream_object(stream);
    record.words[0] = frame;
    record.count = 1;
    record.calls += 1;
}

/// Stores the stream the text read forwarded and returns the prepared result.
int32_t
on_read_text(void* context, oa::kingdoms::KingdomsTextHandler& texts, std::istream& stream) {
    OA_CHECK(static_cast<const void*>(&texts) == expected_handler);
    if (static_cast<const void*>(&texts) != expected_handler) {
        return seen.answer;
    }
    OA_CHECK(&stream == &forwarded_stream);
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::read_text;
    record.object = &texts;
    record.stream = stream_object(stream);
    record.calls += 1;
    return record.answer;
}

/// Stores the font, text reference and last index the width request forwarded.
int32_t on_prefix(
    void* context,
    oa::kingdoms::KingdomsTextHandler& texts,
    int32_t font,
    oa::kingdoms::oa_ref32 text,
    int32_t last
) {
    OA_CHECK(static_cast<const void*>(&texts) == expected_handler);
    if (static_cast<const void*>(&texts) != expected_handler) {
        return seen.answer;
    }
    OA_CHECK(expect_text);
    OA_CHECK(text == expected_text);
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::prefix;
    record.object = &texts;
    record.words[0] = font;
    record.words[1] = static_cast<int32_t>(text);
    record.words[2] = last;
    record.count = 3;
    record.calls += 1;
    return record.answer;
}

/// Points every call at the records above.
void bind_hooks() {
    hooks = {};
    hooks.context = &seen;
    hooks.set_width = on_width;
    hooks.set_height = on_height;
    hooks.read_frame = on_read_frame;
    hooks.write_frame = on_write_frame;
    hooks.read_text = on_read_text;
    hooks.prefix_width = on_prefix;
}

/// Checks the object, the forwarded words and the result of one call.
template <typename Call>
void check_call(
    const Call& call,
    const Seen& record,
    const void* marker,
    int8_t object_buffer,
    int32_t stub_result,
    Which which,
    bool has_stream
) {
    OA_CHECK(record.which == which);
    OA_CHECK(record.calls == 1);
    OA_CHECK(record.object == marker);
    OA_CHECK(std::size(call.arguments) == call.argument_count);
    const int stack_words = record.count + (has_stream ? 1 : 0);
    OA_CHECK(call.argument_count == static_cast<uint8_t>(stack_words + 1));
    if (call.argument_count != static_cast<uint8_t>(stack_words + 1) ||
        std::size(call.arguments) != call.argument_count) {
        return;
    }
    OA_CHECK(call.arguments[0].buffer == object_buffer);
    OA_CHECK(call.arguments[0].offset == 0);
    int word = 0;
    for (int index = 0; index < stack_words; ++index) {
        const auto& argument = call.arguments[index + 1];
        OA_CHECK(argument.buffer == -1);
        if (has_stream && index == 0) {
            OA_CHECK(record.stream == stream_object(forwarded_stream));
            continue;
        }
        OA_CHECK(word_of(argument.offset) == record.words[word]);
        word += 1;
    }
    OA_CHECK(word == record.count);
    OA_CHECK(call.result.buffer == -1);
    OA_CHECK(word_of(call.result.offset) == stub_result);
}

/// Runs every case. The handler comes from the case's installed input.
template <
    bool HasCalls,
    bool HasStream,
    typename Case,
    std::size_t CaseCount,
    typename Call,
    std::size_t CallCount,
    typename Handler,
    typename Installed,
    typename Calls,
    typename Invoke>
void drive(
    std::span<const Case, CaseCount> cases,
    std::span<const Call, CallCount> calls,
    int8_t object_buffer,
    Which which,
    Handler* handler,
    Installed installed_of,
    Calls calls_of,
    Invoke invoke
) {
    if constexpr (!HasCalls) {
        (void)calls_of;
    }
    OA_CHECK(!cases.empty());
    uint32_t next_call = 0;
    for (const Case& item : cases) {
        seen = {};
        expect_text = false;
        const auto slot = installed_of(item);
        OA_CHECK(slot.offset == 0);
        const bool present = slot.buffer != -1;
        if (present) {
            OA_CHECK(slot.buffer == object_buffer);
        } else {
            OA_CHECK(slot.buffer == -1);
        }
        if constexpr (HasCalls) {
            OA_CHECK(calls_of(item) == calls_of(cases.front()));
        }
        OA_CHECK(item.first_call == next_call);
        next_call += item.call_count;
        Handler* installed = present ? handler : nullptr;
        expected_handler = installed;
        const Call* call = nullptr;
        if (present) {
            OA_CHECK(item.call_count == 1);
            OA_CHECK(item.first_call < calls.size());
            if (item.call_count == 1 && item.first_call < calls.size()) {
                call = &calls[item.first_call];
                seen.answer = word_of(call->result.offset);
            }
        } else {
            OA_CHECK(item.call_count == 0);
        }
        if constexpr (requires { invoke(item, installed) == item.result; }) {
            OA_CHECK(invoke(item, installed) == item.result);
        } else {
            invoke(item, installed);
        }
        OA_CHECK(seen.calls == static_cast<int>(item.call_count));
        if (!present) {
            OA_CHECK(seen.which == Which::none);
            OA_CHECK(seen.object == nullptr);
            continue;
        }
        if (call == nullptr) {
            continue;
        }
        OA_CHECK(call->called == calls.front().called);
        const int32_t stub = [&]() -> int32_t {
            if constexpr (requires { item.result; }) {
                return item.result;
            } else {
                return word_of(call->result.offset);
            }
        }();
        check_call(*call, seen, handler, object_buffer, stub, which, HasStream);
    }
}

#ifndef _WIN32
/// The child ends the program, and the message names the unset call.
void expect_end(const char* name, void (*call)()) {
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
        call();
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

void end_on_width() {
    const gui::GuiServiceHooks unset{};
    gui::gui_set_top_and_notify(&desktop_block, 1, unset);
}

void end_on_height() {
    const gui::GuiServiceHooks unset{};
    gui::gui_set_width_and_notify(&desktop_block, 1, unset);
}

void end_on_read_frame() {
    const gui::GuiServiceHooks unset{};
    (void)gui::gui_read_frame_id(&picture_block, forwarded_stream, unset);
}

void end_on_write_frame() {
    const gui::GuiServiceHooks unset{};
    gui::gui_forward_frame_pair(&picture_block, forwarded_stream, 2, unset);
}

void end_on_read_text() {
    const gui::GuiServiceHooks unset{};
    (void)gui::gui_read_text_id(&text_block, forwarded_stream, unset);
}

void end_on_prefix() {
    const gui::GuiServiceHooks unset{};
    (void)gui::gui_forward_text_three(&text_block, 1, text_of(2), 3, unset);
}

/// An open handler whose call is unset ends the program and names that call.
void check_unset() {
    expect_end("desktop set width", end_on_width);
    expect_end("desktop set height", end_on_height);
    expect_end("picture read frame", end_on_read_frame);
    expect_end("picture write frame", end_on_write_frame);
    expect_end("text read id", end_on_read_text);
    expect_end("text prefix width", end_on_prefix);
}
#endif

void run_gui_service_checks() {
    const auto pending = gui::not_implemented_gui_services();
    OA_CHECK(pending.empty());
    bind_hooks();
    drive<false, false>(
        std::span(set_desktop_width_cases),
        std::span(set_desktop_width_calls),
        set_desktop_width_desktop,
        Which::width,
        &desktop_block,
        [](const auto& item) { return item.installed; },
        nullptr,
        [](const auto& item, auto* desktop) {
            gui::gui_set_top_and_notify(desktop, item.width, hooks);
        }
    );
    drive<false, false>(
        std::span(set_desktop_height_cases),
        std::span(set_desktop_height_calls),
        set_desktop_height_desktop,
        Which::height,
        &desktop_block,
        [](const auto& item) { return item.installed; },
        nullptr,
        [](const auto& item, auto* desktop) {
            gui::gui_set_width_and_notify(desktop, item.height, hooks);
        }
    );
    drive<true, true>(
        std::span(read_frame_id_cases),
        std::span(read_frame_id_calls),
        read_frame_id_pictures,
        Which::read_frame,
        &picture_block,
        [](const auto& item) { return item.installed; },
        [](const auto& item) { return item.pictures_calls; },
        [](const auto& item, auto* pictures) {
            (void)item;
            return gui::gui_read_frame_id(pictures, forwarded_stream, hooks);
        }
    );
    drive<true, true>(
        std::span(write_frame_cases),
        std::span(write_frame_calls),
        write_frame_pictures,
        Which::write_frame,
        &picture_block,
        [](const auto& item) { return item.installed; },
        [](const auto& item) { return item.pictures_calls; },
        [](const auto& item, auto* pictures) {
            gui::gui_forward_frame_pair(pictures, forwarded_stream, item.frame, hooks);
        }
    );
    drive<true, true>(
        std::span(read_text_id_cases),
        std::span(read_text_id_calls),
        read_text_id_text,
        Which::read_text,
        &text_block,
        [](const auto& item) { return item.installed; },
        [](const auto& item) { return item.text_calls; },
        [](const auto& item, auto* texts) {
            (void)item;
            return gui::gui_read_text_id(texts, forwarded_stream, hooks);
        }
    );
    drive<true, false>(
        std::span(text_prefix_width_cases),
        std::span(text_prefix_width_calls),
        text_prefix_width_handler,
        Which::prefix,
        &text_block,
        [](const auto& item) { return item.installed; },
        [](const auto& item) { return item.handler_calls; },
        [](const auto& item, auto* texts) {
            expected_text = text_of(item.text);
            expect_text = true;
            return gui::gui_forward_text_three(texts, item.font, expected_text, item.last, hooks);
        }
    );
#ifndef _WIN32
    check_unset();
#endif
}

} // namespace

void check_gui_services() {
    run_gui_service_checks();
}
